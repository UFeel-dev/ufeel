#include "HeartRate/BleHeartRateSource.hpp"

#include "HeartRate/HeartRateMeasurement.hpp"
#include "HeartRate/HeartRateSource.hpp"
#include "HeartRate/UFeelHeartRateStatus.hpp"
#include "Utils/Log.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <dbus/dbus-protocol.h>
#include <dbus/dbus-shared.h>
#include <dbus/dbus.h>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace
{

constexpr const char* kBluez = "org.bluez";
constexpr const char* kProperties = "org.freedesktop.DBus.Properties";
constexpr std::string_view kHeartRateService = "0000180d-0000-1000-8000-00805f9b34fb";
constexpr std::string_view kHeartRateMeasurement = "00002a37-0000-1000-8000-00805f9b34fb";

struct ConnectionDeleter
{
    void operator()(
        DBusConnection* connection
    ) const
    {
        dbus_connection_close(connection);
        dbus_connection_unref(connection);
    }
};

struct MessageDeleter
{
    void operator()(
        DBusMessage* message
    ) const
    {
        dbus_message_unref(message);
    }
};

struct PendingCallDeleter
{
    void operator()(
        DBusPendingCall* pending
    ) const
    {
        if (dbus_pending_call_get_completed(pending) == 0)
        {
            dbus_pending_call_cancel(pending);
        }
        dbus_pending_call_unref(pending);
    }
};

using Connection = std::unique_ptr<DBusConnection, ConnectionDeleter>;
using Message = std::unique_ptr<DBusMessage, MessageDeleter>;
using PendingCall = std::unique_ptr<DBusPendingCall, PendingCallDeleter>;

struct Device
{
    std::string path;
    std::string name;
    bool connected = false;
    bool resolved = false;
};

struct BluezObjects
{
    std::string adapter;
    std::optional<Device> device;
    std::string characteristic;
};

class Error
{
public:

    Error()
    {
        dbus_error_init(&error_);
    }

    ~Error()
    {
        dbus_error_free(&error_);
    }

    Error(const Error&) = delete;
    auto operator=(const Error&) -> Error& = delete;
    Error(Error&&) = delete;
    auto operator=(Error&&) -> Error& = delete;

    [[nodiscard]] auto get() -> DBusError*
    {
        return &error_;
    }

    [[nodiscard]] auto message() const -> std::string
    {
        return error_.message != nullptr ? error_.message : "unknown D-Bus error";
    }

private:

    DBusError error_{};
};

auto call(
    DBusConnection* bus,
    const BleTimings& timings,
    const std::stop_token& stop,
    const std::string& path,
    const char* interface,
    const char* method,
    std::string& failure
) -> Message
{
    const Message request(dbus_message_new_method_call(kBluez, path.c_str(), interface, method));
    DBusPendingCall* sent = nullptr;
    if (!request ||
        dbus_connection_send_with_reply(bus, request.get(), &sent, DBUS_TIMEOUT_INFINITE) == 0 ||
        sent == nullptr)
    {
        failure = "the system bus is disconnected";
        return nullptr;
    }

    const PendingCall pending(sent);
    const auto deadline = std::chrono::steady_clock::now() + timings.callTimeout;
    const auto pollMs = static_cast<int>(timings.poll.count());
    while (dbus_pending_call_get_completed(pending.get()) == 0)
    {
        if (stop.stop_requested() || std::chrono::steady_clock::now() > deadline ||
            dbus_connection_read_write_dispatch(bus, pollMs) == 0)
        {
            failure = std::string(method) + " got no reply";
            return nullptr;
        }
    }

    Message reply(dbus_pending_call_steal_reply(pending.get()));
    Error error;
    if (!reply || dbus_set_error_from_message(error.get(), reply.get()) != 0)
    {
        failure = error.message();
        return nullptr;
    }
    return reply;
}

void send(
    DBusConnection* bus, const std::string& path, const char* interface, const char* method
)
{
    const Message request(dbus_message_new_method_call(kBluez, path.c_str(), interface, method));
    if (request)
    {
        dbus_message_set_no_reply(request.get(), 1);
        dbus_connection_send(bus, request.get(), nullptr);
        dbus_connection_flush(bus);
    }
}

auto readString(
    DBusMessageIter& variant
) -> std::string
{
    if (dbus_message_iter_get_arg_type(&variant) != DBUS_TYPE_STRING)
    {
        return {};
    }

    const char* text = nullptr;
    dbus_message_iter_get_basic(&variant, static_cast<void*>(&text));
    return text != nullptr ? text : "";
}

auto readBool(
    DBusMessageIter& variant
) -> bool
{
    if (dbus_message_iter_get_arg_type(&variant) != DBUS_TYPE_BOOLEAN)
    {
        return false;
    }

    dbus_bool_t value = 0;
    dbus_message_iter_get_basic(&variant, &value);
    return value != 0;
}

auto hasUuid(
    DBusMessageIter& variant, std::string_view uuid
) -> bool
{
    if (dbus_message_iter_get_arg_type(&variant) != DBUS_TYPE_ARRAY)
    {
        return false;
    }

    DBusMessageIter item;
    dbus_message_iter_recurse(&variant, &item);
    while (dbus_message_iter_get_arg_type(&item) == DBUS_TYPE_STRING)
    {
        if (readString(item) == uuid)
        {
            return true;
        }
        dbus_message_iter_next(&item);
    }
    return false;
}

template <typename Visit>
void forEachProperty(
    DBusMessageIter& properties, const Visit& visit
)
{
    DBusMessageIter entry;
    dbus_message_iter_recurse(&properties, &entry);
    while (dbus_message_iter_get_arg_type(&entry) == DBUS_TYPE_DICT_ENTRY)
    {
        DBusMessageIter pair;
        dbus_message_iter_recurse(&entry, &pair);
        const std::string name = readString(pair);
        dbus_message_iter_next(&pair);
        DBusMessageIter variant;
        dbus_message_iter_recurse(&pair, &variant);
        visit(name, variant);
        dbus_message_iter_next(&entry);
    }
}

void readObject(
    const std::string& path, DBusMessageIter& interfaces, BluezObjects& objects
)
{
    DBusMessageIter entry;
    dbus_message_iter_recurse(&interfaces, &entry);
    while (dbus_message_iter_get_arg_type(&entry) == DBUS_TYPE_DICT_ENTRY)
    {
        DBusMessageIter pair;
        dbus_message_iter_recurse(&entry, &pair);
        const std::string interface = readString(pair);
        dbus_message_iter_next(&pair);

        if (interface == "org.bluez.Adapter1" && objects.adapter.empty())
        {
            objects.adapter = path;
        }
        else if (interface == "org.bluez.Device1")
        {
            Device device{.path = path};
            bool heartRate = false;
            forEachProperty(
                pair,
                [&device, &heartRate](const std::string& name, DBusMessageIter& value) -> void {
                    if (name == "UUIDs")
                    {
                        heartRate = hasUuid(value, kHeartRateService);
                    }
                    else if (name == "Connected")
                    {
                        device.connected = readBool(value);
                    }
                    else if (name == "ServicesResolved")
                    {
                        device.resolved = readBool(value);
                    }
                    else if (name == "Alias")
                    {
                        device.name = readString(value);
                    }
                }
            );
            if (heartRate && (!objects.device || (device.connected && !objects.device->connected)))
            {
                objects.device = device;
            }
        }
        else if (interface == "org.bluez.GattCharacteristic1")
        {
            forEachProperty(
                pair, [&path, &objects](const std::string& name, DBusMessageIter& value) -> void {
                    if (name == "UUID" && readString(value) == kHeartRateMeasurement)
                    {
                        objects.characteristic =
                            objects.characteristic.empty() ? path : objects.characteristic;
                    }
                }
            );
        }
        dbus_message_iter_next(&entry);
    }
}

auto findObjects(
    DBusConnection* bus,
    const BleTimings& timings,
    const std::stop_token& stop,
    std::string& failure
) -> std::optional<BluezObjects>
{
    const Message reply = call(
        bus, timings, stop, "/", "org.freedesktop.DBus.ObjectManager", "GetManagedObjects", failure
    );
    if (!reply)
    {
        return std::nullopt;
    }
    if (dbus_message_has_signature(reply.get(), "a{oa{sa{sv}}}") == 0)
    {
        failure = "unexpected reply from BlueZ";
        return std::nullopt;
    }

    BluezObjects objects;
    std::vector<std::string> characteristics;
    DBusMessageIter root;
    dbus_message_iter_init(reply.get(), &root);
    DBusMessageIter object;
    dbus_message_iter_recurse(&root, &object);
    while (dbus_message_iter_get_arg_type(&object) == DBUS_TYPE_DICT_ENTRY)
    {
        DBusMessageIter pair;
        dbus_message_iter_recurse(&object, &pair);
        const char* path = nullptr;
        dbus_message_iter_get_basic(&pair, static_cast<void*>(&path));
        dbus_message_iter_next(&pair);

        BluezObjects found;
        readObject(path, pair, found);
        if (!found.adapter.empty() && objects.adapter.empty())
        {
            objects.adapter = found.adapter;
        }
        if (found.device &&
            (!objects.device || (found.device->connected && !objects.device->connected)))
        {
            objects.device = found.device;
        }
        if (!found.characteristic.empty())
        {
            characteristics.push_back(found.characteristic);
        }
        dbus_message_iter_next(&object);
    }

    if (objects.device)
    {
        for (const auto& characteristic : characteristics)
        {
            if (characteristic.starts_with(objects.device->path + "/"))
            {
                objects.characteristic = characteristic;
                break;
            }
        }
    }
    return objects;
}

auto valueBytes(
    DBusMessageIter& variant
) -> std::vector<std::uint8_t>
{
    if (dbus_message_iter_get_arg_type(&variant) != DBUS_TYPE_ARRAY ||
        dbus_message_iter_get_element_type(&variant) != DBUS_TYPE_BYTE)
    {
        return {};
    }

    DBusMessageIter bytes;
    dbus_message_iter_recurse(&variant, &bytes);
    const std::uint8_t* data = nullptr;
    int count = 0;
    dbus_message_iter_get_fixed_array(&bytes, static_cast<void*>(&data), &count);
    return data != nullptr && count > 0 ? std::vector<std::uint8_t>(data, data + count)
                                        : std::vector<std::uint8_t>{};
}

// ! a match rule does not filter the signals another program sends straight to this connection
auto isValueChange(
    DBusMessage* message, const std::string& sender, const std::string& characteristic
) -> bool
{
    const char* from = dbus_message_get_sender(message);
    return dbus_message_is_signal(message, kProperties, "PropertiesChanged") != 0 &&
           dbus_message_has_signature(message, "sa{sv}as") != 0 &&
           dbus_message_has_path(message, characteristic.c_str()) != 0 && from != nullptr &&
           sender == from;
}

void waitForAny(
    const std::stop_token& stop,
    std::chrono::steady_clock::duration duration,
    std::chrono::milliseconds poll
)
{
    const auto end = std::chrono::steady_clock::now() + duration;
    while (!stop.stop_requested() && std::chrono::steady_clock::now() < end)
    {
        std::this_thread::sleep_for(poll);
    }
}

} // namespace

BleHeartRateSource::BleHeartRateSource(
    BleTimings timings
)
    : timings_(timings)
    , worker_([this](const std::stop_token& stop) -> void { run(stop); })
{
}

BleHeartRateSource::~BleHeartRateSource()
{
    worker_.request_stop();
    if (worker_.joinable())
    {
        worker_.join();
    }
}

auto BleHeartRateSource::read() const -> HeartRateResult
{
    return latest_.get();
}

auto BleHeartRateSource::variability() const -> std::optional<double>
{
    if (latest_.get().status != HeartRateStatus::Valid)
    {
        return std::nullopt;
    }
    const std::scoped_lock lock(variabilityMutex_);
    return variability_.rmssdMilliseconds();
}

void BleHeartRateSource::receive(
    const HeartRateMeasurement& measurement
)
{
    if (measurement.bpm >= MINIMUM_BPM && measurement.bpm <= MAXIMUM_BPM)
    {
        latest_.set({.bpm = measurement.bpm, .status = HeartRateStatus::Valid});
    }

    const std::scoped_lock lock(variabilityMutex_);
    for (const double interval : measurement.rrIntervals)
    {
        variability_.add(interval);
    }
}

void BleHeartRateSource::run(
    const std::stop_token& stop
)
{
    Connection bus;
    std::string lastFailure;
    auto connectWait = std::chrono::steady_clock::duration(timings_.retryWait);
    while (!stop.stop_requested())
    {
        std::string failure;
        if (!bus || dbus_connection_get_is_connected(bus.get()) == 0)
        {
            Error error;
            bus.reset(dbus_bus_get_private(DBUS_BUS_SYSTEM, error.get()));
            if (!bus)
            {
                failure = error.message();
                if (failure != lastFailure)
                {
                    logMessage(LogLevel::Info, "Bluetooth heart rate unavailable: ", failure);
                    lastFailure = failure;
                }
                waitForAny(stop, timings_.retryWait, timings_.poll);
                continue;
            }
            dbus_connection_set_exit_on_disconnect(bus.get(), 0);
        }

        const auto objects = findObjects(bus.get(), timings_, stop, failure);
        if (!objects || objects->adapter.empty())
        {
            if (failure.empty())
            {
                failure = "no adapter";
            }
            if (failure != lastFailure)
            {
                logMessage(LogLevel::Info, "Bluetooth heart rate unavailable: ", failure);
                lastFailure = failure;
            }
            waitForAny(stop, timings_.retryWait, timings_.poll);
            continue;
        }

        if (!objects->device)
        {
            waitForAny(stop, timings_.retryWait, timings_.poll);
            continue;
        }

        const Device& device = *objects->device;
        if (!device.connected &&
            !call(bus.get(), timings_, stop, device.path, "org.bluez.Device1", "Connect", failure))
        {
            if (failure != lastFailure && !stop.stop_requested())
            {
                logMessage(LogLevel::Info, "Bluetooth heart rate: ", device.name, ": ", failure);
                lastFailure = failure;
            }
            waitForAny(stop, connectWait, timings_.poll);
            connectWait = std::min<std::chrono::steady_clock::duration>(
                connectWait * 2, timings_.maxConnectWait
            );
            continue;
        }

        std::string characteristic = objects->characteristic;
        const auto resolveEnd = std::chrono::steady_clock::now() + timings_.resolveTime;
        while (characteristic.empty() && !stop.stop_requested() &&
               std::chrono::steady_clock::now() < resolveEnd)
        {
            waitForAny(stop, timings_.resolvePoll, timings_.poll);
            const auto refreshed = findObjects(bus.get(), timings_, stop, failure);
            characteristic = refreshed ? refreshed->characteristic : std::string();
        }
        const Message started = characteristic.empty() ? Message()
                                                       : call(
                                                             bus.get(),
                                                             timings_,
                                                             stop,
                                                             characteristic,
                                                             "org.bluez.GattCharacteristic1",
                                                             "StartNotify",
                                                             failure
                                                         );
        const char* owner = started ? dbus_message_get_sender(started.get()) : nullptr;
        if (owner == nullptr)
        {
            waitForAny(stop, timings_.retryWait, timings_.poll);
            continue;
        }

        const std::string bluez = owner;
        logMessage(LogLevel::Info, "Bluetooth heart rate connected: ", device.name);
        lastFailure.clear();
        connectWait = timings_.retryWait;
        const std::string rule = std::string("type='signal',sender='org.bluez',interface='") +
                                 kProperties + "',member='PropertiesChanged',path='" +
                                 characteristic + "'";
        dbus_bus_add_match(bus.get(), rule.c_str(), nullptr);

        auto lastValue = std::chrono::steady_clock::now();
        while (!stop.stop_requested() &&
               std::chrono::steady_clock::now() - lastValue < timings_.silenceLimit &&
               dbus_connection_read_write(bus.get(), static_cast<int>(timings_.poll.count())) != 0)
        {
            while (const Message message{dbus_connection_pop_message(bus.get())})
            {
                if (!isValueChange(message.get(), bluez, characteristic))
                {
                    continue;
                }
                DBusMessageIter arguments;
                dbus_message_iter_init(message.get(), &arguments);
                dbus_message_iter_next(&arguments);
                forEachProperty(
                    arguments,
                    [this, &lastValue](const std::string& name, DBusMessageIter& value) -> void {
                        if (name != "Value")
                        {
                            return;
                        }
                        const auto bytes = valueBytes(value);
                        if (const auto measurement = parseHeartRateMeasurement(bytes))
                        {
                            receive(*measurement);
                            lastValue = std::chrono::steady_clock::now();
                        }
                    }
                );
            }
        }

        dbus_bus_remove_match(bus.get(), rule.c_str(), nullptr);
        send(bus.get(), characteristic, "org.bluez.GattCharacteristic1", "StopNotify");
        {
            const std::scoped_lock lock(variabilityMutex_);
            variability_.clear();
        }
        if (!stop.stop_requested())
        {
            logMessage(LogLevel::Info, "Bluetooth heart rate lost: ", device.name);
        }
    }
}
