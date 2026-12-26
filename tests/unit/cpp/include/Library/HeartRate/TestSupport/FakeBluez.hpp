#ifndef LIBRARY_HEARTRATE_TESTSUPPORT_FAKEBLUEZ_HPP
#define LIBRARY_HEARTRATE_TESTSUPPORT_FAKEBLUEZ_HPP

#include <atomic>
#include <cstdint>
#include <dbus/dbus.h>
#include <deque>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

class FakeBluez
{
public:

    using Value =
        std::variant<std::string, bool, std::vector<std::string>, std::vector<std::uint8_t>>;
    using Properties = std::map<std::string, Value>;

    static constexpr const char* kHeartRateService = "0000180d-0000-1000-8000-00805f9b34fb";
    static constexpr const char* kHeartRateMeasurement = "00002a37-0000-1000-8000-00805f9b34fb";
    static constexpr const char* kAdapter = "org.bluez.Adapter1";
    static constexpr const char* kDevice = "org.bluez.Device1";
    static constexpr const char* kCharacteristic = "org.bluez.GattCharacteristic1";
    static constexpr const char* kProperties = "org.freedesktop.DBus.Properties";

    explicit FakeBluez(
        const std::string& address
    )
    {
        DBusError error;
        dbus_error_init(&error);
        connection_ = dbus_connection_open_private(address.c_str(), &error);
        if (connection_ == nullptr || dbus_bus_register(connection_, &error) == 0 ||
            dbus_bus_request_name(connection_, "org.bluez", DBUS_NAME_FLAG_DO_NOT_QUEUE, &error) !=
                DBUS_REQUEST_NAME_REPLY_PRIMARY_OWNER)
        {
            dbus_error_free(&error);
            return;
        }
        ready_ = true;
        worker_ = std::jthread([this](const std::stop_token& stop) -> void { serve(stop); });
    }

    FakeBluez(const FakeBluez&) = delete;
    FakeBluez(FakeBluez&&) = delete;
    auto operator=(const FakeBluez&) -> FakeBluez& = delete;
    auto operator=(FakeBluez&&) -> FakeBluez& = delete;

    ~FakeBluez()
    {
        if (worker_.joinable())
        {
            worker_.request_stop();
            worker_.join();
        }
        if (connection_ != nullptr)
        {
            dbus_connection_close(connection_);
            dbus_connection_unref(connection_);
        }
    }

    [[nodiscard]] auto ready() const -> bool
    {
        return ready_;
    }

    void setObject(
        const std::string& path, const std::string& interface, Properties properties = {}
    )
    {
        const std::scoped_lock lock(mutex_);
        objects_[path][interface] = std::move(properties);
    }

    void addAdapter(
        const std::string& path = "/org/bluez/hci0"
    )
    {
        setObject(path, kAdapter);
    }

    void addHeartRateDevice(
        const std::string& path, const std::string& alias, bool connected
    )
    {
        setObject(
            path,
            kDevice,
            {
                {"UUIDs",
                 std::vector<std::string>{
                     "0000180f-0000-1000-8000-00805f9b34fb", kHeartRateService}},
                {"Connected", connected},
                {"ServicesResolved", connected},
                {"Alias", alias},
            }
        );
    }

    void addMeasurement(
        const std::string& path
    )
    {
        setObject(path, kCharacteristic, {{"UUID", std::string(kHeartRateMeasurement)}});
    }

    void addMeasurementOnConnect(
        const std::string& path
    )
    {
        const std::scoped_lock lock(mutex_);
        onConnect_.push_back(path);
    }

    void failMethod(
        const std::string& method, const std::string& message
    )
    {
        const std::scoped_lock lock(mutex_);
        failures_[method] = message;
    }

    void succeedMethod(
        const std::string& method
    )
    {
        const std::scoped_lock lock(mutex_);
        failures_.erase(method);
    }

    void ignoreMethod(
        const std::string& method
    )
    {
        const std::scoped_lock lock(mutex_);
        ignored_.insert(method);
    }

    void sendValue(
        const std::string& path, std::vector<std::uint8_t> value
    )
    {
        sendProperties(path, {{"Value", std::move(value)}});
    }

    void sendProperties(
        const std::string& path,
        Properties properties,
        const std::string& member = "PropertiesChanged"
    )
    {
        const std::scoped_lock lock(mutex_);
        signals_.push_back({.path = path, .member = member, .properties = std::move(properties)});
    }

    [[nodiscard]] auto calls(
        const std::string& method
    ) const -> int
    {
        const std::scoped_lock lock(mutex_);
        const auto found = calls_.find(method);
        return found != calls_.end() ? found->second : 0;
    }

    [[nodiscard]] auto client() const -> std::string
    {
        const std::scoped_lock lock(mutex_);
        return client_;
    }

private:

    struct Signal
    {
        std::string path;
        std::string member;
        Properties properties;
    };

    static void appendValue(
        DBusMessageIter& parent, const Value& value
    )
    {
        DBusMessageIter variant;
        if (const auto* text = std::get_if<std::string>(&value))
        {
            const char* data = text->c_str();
            dbus_message_iter_open_container(&parent, DBUS_TYPE_VARIANT, "s", &variant);
            dbus_message_iter_append_basic(
                &variant, DBUS_TYPE_STRING, static_cast<const void*>(&data)
            );
        }
        else if (const auto* flag = std::get_if<bool>(&value))
        {
            const dbus_bool_t data = *flag ? 1 : 0;
            dbus_message_iter_open_container(&parent, DBUS_TYPE_VARIANT, "b", &variant);
            dbus_message_iter_append_basic(&variant, DBUS_TYPE_BOOLEAN, &data);
        }
        else if (const auto* texts = std::get_if<std::vector<std::string>>(&value))
        {
            dbus_message_iter_open_container(&parent, DBUS_TYPE_VARIANT, "as", &variant);
            DBusMessageIter array;
            dbus_message_iter_open_container(&variant, DBUS_TYPE_ARRAY, "s", &array);
            for (const auto& item : *texts)
            {
                const char* data = item.c_str();
                dbus_message_iter_append_basic(
                    &array, DBUS_TYPE_STRING, static_cast<const void*>(&data)
                );
            }
            dbus_message_iter_close_container(&variant, &array);
        }
        else
        {
            const auto& bytes = std::get<std::vector<std::uint8_t>>(value);
            dbus_message_iter_open_container(&parent, DBUS_TYPE_VARIANT, "ay", &variant);
            DBusMessageIter array;
            dbus_message_iter_open_container(&variant, DBUS_TYPE_ARRAY, "y", &array);
            const std::uint8_t* data = bytes.data();
            dbus_message_iter_append_fixed_array(
                &array,
                DBUS_TYPE_BYTE,
                static_cast<const void*>(&data),
                static_cast<int>(bytes.size())
            );
            dbus_message_iter_close_container(&variant, &array);
        }
        dbus_message_iter_close_container(&parent, &variant);
    }

    static void appendProperties(
        DBusMessageIter& parent, const Properties& properties
    )
    {
        DBusMessageIter dictionary;
        dbus_message_iter_open_container(&parent, DBUS_TYPE_ARRAY, "{sv}", &dictionary);
        for (const auto& [name, value] : properties)
        {
            DBusMessageIter entry;
            dbus_message_iter_open_container(&dictionary, DBUS_TYPE_DICT_ENTRY, nullptr, &entry);
            const char* key = name.c_str();
            dbus_message_iter_append_basic(
                &entry, DBUS_TYPE_STRING, static_cast<const void*>(&key)
            );
            appendValue(entry, value);
            dbus_message_iter_close_container(&dictionary, &entry);
        }
        dbus_message_iter_close_container(&parent, &dictionary);
    }

    auto managedObjects(
        DBusMessage* call
    ) -> DBusMessage*
    {
        DBusMessage* reply = dbus_message_new_method_return(call);
        DBusMessageIter root;
        dbus_message_iter_init_append(reply, &root);
        DBusMessageIter objects;
        dbus_message_iter_open_container(&root, DBUS_TYPE_ARRAY, "{oa{sa{sv}}}", &objects);
        for (const auto& [path, interfaces] : objects_)
        {
            DBusMessageIter object;
            dbus_message_iter_open_container(&objects, DBUS_TYPE_DICT_ENTRY, nullptr, &object);
            const char* objectPath = path.c_str();
            dbus_message_iter_append_basic(
                &object, DBUS_TYPE_OBJECT_PATH, static_cast<const void*>(&objectPath)
            );
            DBusMessageIter interfaceArray;
            dbus_message_iter_open_container(&object, DBUS_TYPE_ARRAY, "{sa{sv}}", &interfaceArray);
            for (const auto& [name, properties] : interfaces)
            {
                DBusMessageIter interface;
                dbus_message_iter_open_container(
                    &interfaceArray, DBUS_TYPE_DICT_ENTRY, nullptr, &interface
                );
                const char* interfaceName = name.c_str();
                dbus_message_iter_append_basic(
                    &interface, DBUS_TYPE_STRING, static_cast<const void*>(&interfaceName)
                );
                appendProperties(interface, properties);
                dbus_message_iter_close_container(&interfaceArray, &interface);
            }
            dbus_message_iter_close_container(&object, &interfaceArray);
            dbus_message_iter_close_container(&objects, &object);
        }
        dbus_message_iter_close_container(&root, &objects);
        return reply;
    }

    auto answer(
        DBusMessage* call
    ) -> DBusMessage*
    {
        const std::string method = dbus_message_get_member(call);
        const std::string path = dbus_message_get_path(call);
        const std::scoped_lock lock(mutex_);
        ++calls_[method];
        client_ = dbus_message_get_sender(call);
        if (ignored_.contains(method))
        {
            return nullptr;
        }
        if (const auto failure = failures_.find(method); failure != failures_.end())
        {
            return dbus_message_new_error(call, "org.bluez.Error.Failed", failure->second.c_str());
        }
        if (method == "GetManagedObjects")
        {
            return managedObjects(call);
        }
        if (method == "Connect")
        {
            objects_[path][kDevice]["Connected"] = true;
            for (const auto& measurement : onConnect_)
            {
                objects_[measurement][kCharacteristic] = {
                    {"UUID", std::string(kHeartRateMeasurement)}};
            }
            onConnect_.clear();
        }
        return dbus_message_new_method_return(call);
    }

    void emitSignals()
    {
        std::deque<Signal> pending;
        {
            const std::scoped_lock lock(mutex_);
            pending.swap(signals_);
        }
        for (const auto& signal : pending)
        {
            DBusMessage* message =
                dbus_message_new_signal(signal.path.c_str(), kProperties, signal.member.c_str());
            DBusMessageIter arguments;
            dbus_message_iter_init_append(message, &arguments);
            const char* interface = kCharacteristic;
            dbus_message_iter_append_basic(
                &arguments, DBUS_TYPE_STRING, static_cast<const void*>(&interface)
            );
            appendProperties(arguments, signal.properties);
            DBusMessageIter invalidated;
            dbus_message_iter_open_container(&arguments, DBUS_TYPE_ARRAY, "s", &invalidated);
            dbus_message_iter_close_container(&arguments, &invalidated);
            dbus_connection_send(connection_, message, nullptr);
            dbus_message_unref(message);
        }
        dbus_connection_flush(connection_);
    }

    void serve(
        const std::stop_token& stop
    )
    {
        while (!stop.stop_requested() && dbus_connection_read_write(connection_, 5) != 0)
        {
            while (DBusMessage* message = dbus_connection_pop_message(connection_))
            {
                if (dbus_message_get_type(message) == DBUS_MESSAGE_TYPE_METHOD_CALL)
                {
                    if (DBusMessage* reply = answer(message))
                    {
                        dbus_connection_send(connection_, reply, nullptr);
                        dbus_message_unref(reply);
                    }
                }
                dbus_message_unref(message);
            }
            emitSignals();
        }
    }

    DBusConnection* connection_ = nullptr;
    std::atomic<bool> ready_{false};
    mutable std::mutex mutex_;
    std::map<std::string, std::map<std::string, Properties>> objects_;
    std::vector<std::string> onConnect_;
    std::map<std::string, std::string> failures_;
    std::set<std::string> ignored_;
    std::map<std::string, int> calls_;
    std::string client_;
    std::deque<Signal> signals_;
    std::jthread worker_;
};

#endif // LIBRARY_HEARTRATE_TESTSUPPORT_FAKEBLUEZ_HPP
