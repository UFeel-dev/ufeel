#include "SpeechToText/WasapiEndpoints.hpp"

#include "Utils/Log.hpp"

#include <atomic>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mmdeviceapi.h>
#include <mutex>
#include <stop_token>
#include <thread>
#include <utility>
#include <windows.h>
#include <wrl/client.h>

namespace
{

using Microsoft::WRL::ComPtr;

class EndpointNotifications final : public IMMNotificationClient
{
public:

    void watch(
        ComPtr<IMMDeviceEnumerator> enumerator
    )
    {
        const std::scoped_lock lock(mutex_);
        enumerator_ = std::move(enumerator);
    }

    auto takeChanged() -> bool
    {
        return changed_.exchange(false);
    }

    auto STDMETHODCALLTYPE QueryInterface(
        REFIID iid, void** object
    ) -> HRESULT override
    {
        if (iid == __uuidof(IUnknown) || iid == __uuidof(IMMNotificationClient))
        {
            *object = static_cast<IMMNotificationClient*>(this);
            AddRef();
            return S_OK;
        }

        *object = nullptr;
        return E_NOINTERFACE;
    }

    auto STDMETHODCALLTYPE AddRef() -> ULONG override
    {
        return ++references_;
    }

    auto STDMETHODCALLTYPE Release() -> ULONG override
    {
        const ULONG references = --references_;

        if (references == 0)
        {
            delete this;
        }

        return references;
    }

    auto STDMETHODCALLTYPE OnDeviceStateChanged(
        LPCWSTR id, DWORD
    ) -> HRESULT override
    {
        markIfCapture(id);
        return S_OK;
    }

    auto STDMETHODCALLTYPE OnDeviceAdded(
        LPCWSTR id
    ) -> HRESULT override
    {
        markIfCapture(id);
        return S_OK;
    }

    auto STDMETHODCALLTYPE OnDeviceRemoved(
        LPCWSTR id
    ) -> HRESULT override
    {
        markIfCapture(id);
        return S_OK;
    }

    auto STDMETHODCALLTYPE OnDefaultDeviceChanged(
        EDataFlow flow, ERole, LPCWSTR
    ) -> HRESULT override
    {
        if (flow == eCapture)
        {
            changed_ = true;
        }

        return S_OK;
    }

    auto STDMETHODCALLTYPE OnPropertyValueChanged(
        LPCWSTR, const PROPERTYKEY
    ) -> HRESULT override
    {
        return S_OK;
    }

private:

    void markIfCapture(
        LPCWSTR id
    )
    {
        if (isCapture(id))
        {
            changed_ = true;
        }
    }

    auto isCapture(
        LPCWSTR id
    ) -> bool
    {
        ComPtr<IMMDeviceEnumerator> enumerator;
        {
            const std::scoped_lock lock(mutex_);
            enumerator = enumerator_;
        }

        ComPtr<IMMDevice> device;
        ComPtr<IMMEndpoint> endpoint;
        EDataFlow flow = eAll;

        if (enumerator == nullptr || FAILED(enumerator->GetDevice(id, &device)) ||
            FAILED(device.As(&endpoint)) || FAILED(endpoint->GetDataFlow(&flow)))
        {
            return true;
        }

        return flow == eCapture;
    }

    std::atomic<ULONG> references_ = 1;
    std::atomic<bool> changed_ = false;
    std::mutex mutex_;
    ComPtr<IMMDeviceEnumerator> enumerator_;
};

auto makeNotifications() -> ComPtr<EndpointNotifications>
{
    ComPtr<EndpointNotifications> notifications;
    notifications.Attach(new EndpointNotifications());
    return notifications;
}

class EndpointMonitor final
{
public:

    EndpointMonitor()
        : notifications_(makeNotifications())
        , thread_([this](const std::stop_token& stop) -> void { run(stop); })
    {
    }

    auto takeChanged() -> bool
    {
        return notifications_->takeChanged();
    }

private:

    void run(
        const std::stop_token& stop
    )
    {
        if (FAILED(::CoInitializeEx(nullptr, COINIT_MULTITHREADED)))
        {
            logMessage(LogLevel::Warning, "Microphone changes are not watched: COM unavailable");
            return;
        }

        watchUntil(stop);
        ::CoUninitialize();
    }

    void watchUntil(
        const std::stop_token& stop
    )
    {
        ComPtr<IMMDeviceEnumerator> enumerator;

        if (FAILED(
                ::CoCreateInstance(
                    __uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&enumerator)
                )
            ))
        {
            logMessage(
                LogLevel::Warning, "Microphone changes are not watched: no device enumerator"
            );
            return;
        }

        notifications_->watch(enumerator);

        if (FAILED(enumerator->RegisterEndpointNotificationCallback(notifications_.Get())))
        {
            logMessage(
                LogLevel::Warning, "Microphone changes are not watched: registration failed"
            );
        }
        else
        {
            std::mutex mutex;
            std::condition_variable_any stopped;
            std::unique_lock lock(mutex);
            stopped.wait(lock, stop, [] -> bool { return false; });
            enumerator->UnregisterEndpointNotificationCallback(notifications_.Get());
        }

        notifications_->watch(nullptr);
    }

    ComPtr<EndpointNotifications> notifications_;
    std::jthread thread_;
};

} // namespace

auto watchWasapiEndpoints() -> std::function<bool()>
{
    auto monitor = std::make_shared<EndpointMonitor>();
    return [monitor] -> bool { return monitor->takeChanged(); };
}
