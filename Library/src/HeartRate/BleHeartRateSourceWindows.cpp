#include "HeartRate/BleHeartRateSource.hpp"
#include "HeartRate/HeartRateMeasurement.hpp"
#include "HeartRate/HeartRateSource.hpp"
#include "HeartRate/UFeelHeartRateStatus.hpp"
#include "Utils/Log.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <stop_token>
#include <string>
#include <thread>
#include <winrt/Windows.Devices.Bluetooth.GenericAttributeProfile.h>
#include <winrt/Windows.Devices.Bluetooth.h>
#include <winrt/Windows.Devices.Enumeration.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Storage.Streams.h>

namespace
{

using winrt::Windows::Devices::Bluetooth::BluetoothAdapter;
using winrt::Windows::Devices::Bluetooth::BluetoothCacheMode;
using winrt::Windows::Devices::Bluetooth::BluetoothLEDevice;
using winrt::Windows::Devices::Bluetooth::GenericAttributeProfile::GattCharacteristic;
using winrt::Windows::Devices::Bluetooth::GenericAttributeProfile::GattCharacteristicUuids;
using winrt::Windows::Devices::Bluetooth::GenericAttributeProfile::
    GattClientCharacteristicConfigurationDescriptorValue;
using winrt::Windows::Devices::Bluetooth::GenericAttributeProfile::GattCommunicationStatus;
using winrt::Windows::Devices::Bluetooth::GenericAttributeProfile::GattDeviceService;
using winrt::Windows::Devices::Bluetooth::GenericAttributeProfile::GattServiceUuids;
using winrt::Windows::Devices::Bluetooth::GenericAttributeProfile::GattValueChangedEventArgs;
using winrt::Windows::Devices::Enumeration::DeviceInformation;

using Clock = std::chrono::steady_clock;

constexpr int kPollMs = 200;
constexpr auto kRetryWait = std::chrono::seconds(5);
constexpr auto kMaxConnectWait = std::chrono::seconds(30);
constexpr auto kSilenceLimit = std::chrono::seconds(10);

struct HeartRateDevice
{
    BluetoothLEDevice device{nullptr};
    GattDeviceService service{nullptr};
    std::string name;
};

struct Subscription
{
    std::mutex mutex;
    bool active = true;
    Clock::time_point lastValue = Clock::now();
};

void waitForAny(
    const std::stop_token& stop, Clock::duration duration
)
{
    const auto end = Clock::now() + duration;
    while (!stop.stop_requested() && Clock::now() < end)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(kPollMs));
    }
}

auto describe(
    GattCommunicationStatus status
) -> std::string
{
    switch (status)
    {
    case GattCommunicationStatus::Success:
        return "success";
    case GattCommunicationStatus::Unreachable:
        return "unreachable";
    case GattCommunicationStatus::ProtocolError:
        return "protocol error";
    case GattCommunicationStatus::AccessDenied:
        return "access denied";
    }
    return "unknown error";
}

auto findDevice() -> std::optional<HeartRateDevice>
{
    const auto paired =
        DeviceInformation::FindAllAsync(BluetoothLEDevice::GetDeviceSelectorFromPairingState(true))
            .get();
    for (const auto& information : paired)
    {
        BluetoothLEDevice device = BluetoothLEDevice::FromIdAsync(information.Id()).get();
        if (device == nullptr)
        {
            continue;
        }
        const auto services = device
                                  .GetGattServicesForUuidAsync(
                                      GattServiceUuids::HeartRate(), BluetoothCacheMode::Cached
                                  )
                                  .get();
        if (services.Status() == GattCommunicationStatus::Success && services.Services().Size() > 0)
        {
            return HeartRateDevice{
                .device = device,
                .service = services.Services().GetAt(0),
                .name = winrt::to_string(device.Name()),
            };
        }
        device.Close();
    }
    return std::nullopt;
}

auto findMeasurement(
    const GattDeviceService& service, std::string& failure
) -> GattCharacteristic
{
    const auto result =
        service
            .GetCharacteristicsForUuidAsync(
                GattCharacteristicUuids::HeartRateMeasurement(), BluetoothCacheMode::Uncached
            )
            .get();
    if (result.Status() != GattCommunicationStatus::Success)
    {
        failure = describe(result.Status());
        return nullptr;
    }
    if (result.Characteristics().Size() == 0)
    {
        failure = "no heart-rate measurement characteristic";
        return nullptr;
    }
    return result.Characteristics().GetAt(0);
}

auto setNotifications(
    const GattCharacteristic& characteristic,
    GattClientCharacteristicConfigurationDescriptorValue value
) -> GattCommunicationStatus
{
    return characteristic.WriteClientCharacteristicConfigurationDescriptorAsync(value).get();
}

} // namespace

BleHeartRateSource::BleHeartRateSource()
    : worker_([this](const std::stop_token& stop) -> void { run(stop); })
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
    if (measurement.bpm > 0)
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
    winrt::init_apartment(winrt::apartment_type::multi_threaded);

    std::string lastFailure;
    auto connectWait = Clock::duration(kRetryWait);
    while (!stop.stop_requested())
    {
        std::string failure;
        std::optional<HeartRateDevice> device;
        try
        {
            if (BluetoothAdapter::GetDefaultAsync().get() == nullptr)
            {
                failure = "no adapter";
            }
            else
            {
                device = findDevice();
            }
        }
        catch (const winrt::hresult_error& error)
        {
            failure = winrt::to_string(error.message());
        }

        if (!failure.empty())
        {
            if (failure != lastFailure)
            {
                logMessage(LogLevel::Info, "Bluetooth heart rate unavailable: ", failure);
                lastFailure = failure;
            }
            waitForAny(stop, kRetryWait);
            continue;
        }

        if (!device)
        {
            waitForAny(stop, kRetryWait);
            continue;
        }

        const auto subscription = std::make_shared<Subscription>();
        GattCharacteristic characteristic{nullptr};
        winrt::event_token token{};
        try
        {
            characteristic = findMeasurement(device->service, failure);
            if (characteristic != nullptr)
            {
                token = characteristic.ValueChanged(
                    [this, subscription](
                        const GattCharacteristic&, const GattValueChangedEventArgs& arguments
                    ) -> void {
                        const auto buffer = arguments.CharacteristicValue();
                        const auto measurement = parseHeartRateMeasurement(
                            std::span<const std::uint8_t>(buffer.data(), buffer.Length())
                        );
                        const std::scoped_lock lock(subscription->mutex);
                        if (!subscription->active || !measurement)
                        {
                            return;
                        }
                        receive(*measurement);
                        subscription->lastValue = Clock::now();
                    }
                );
                const auto status = setNotifications(
                    characteristic, GattClientCharacteristicConfigurationDescriptorValue::Notify
                );
                if (status != GattCommunicationStatus::Success)
                {
                    failure = describe(status);
                }
            }
        }
        catch (const winrt::hresult_error& error)
        {
            failure = winrt::to_string(error.message());
        }

        if (failure.empty())
        {
            logMessage(LogLevel::Info, "Bluetooth heart rate connected: ", device->name);
            lastFailure.clear();
            connectWait = kRetryWait;
            {
                const std::scoped_lock lock(subscription->mutex);
                subscription->lastValue = Clock::now();
            }
            while (!stop.stop_requested())
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(kPollMs));
                const std::scoped_lock lock(subscription->mutex);
                if (Clock::now() - subscription->lastValue >= kSilenceLimit)
                {
                    break;
                }
            }
        }
        else if (failure != lastFailure && !stop.stop_requested())
        {
            logMessage(LogLevel::Info, "Bluetooth heart rate: ", device->name, ": ", failure);
            lastFailure = failure;
        }

        {
            const std::scoped_lock lock(subscription->mutex);
            subscription->active = false;
        }
        if (characteristic != nullptr)
        {
            characteristic.ValueChanged(token);
            try
            {
                static_cast<void>(setNotifications(
                    characteristic, GattClientCharacteristicConfigurationDescriptorValue::None
                ));
            }
            catch (const winrt::hresult_error&)
            {
            }
        }
        device->service.Close();
        device->device.Close();
        {
            const std::scoped_lock lock(variabilityMutex_);
            variability_.clear();
        }

        if (!failure.empty())
        {
            waitForAny(stop, connectWait);
            connectWait = std::min<Clock::duration>(connectWait * 2, kMaxConnectWait);
        }
        else if (!stop.stop_requested())
        {
            logMessage(LogLevel::Info, "Bluetooth heart rate lost: ", device->name);
        }
    }

    winrt::uninit_apartment();
}
