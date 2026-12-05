#include "Utils/CameraList.hpp"

#include <basetsd.h>
#include <combaseapi.h>
#include <cstddef>
#include <guiddef.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfobjects.h>
#include <objbase.h>
#include <string>
#include <stringapiset.h>
#include <vector>
#include <winerror.h>
#include <winnls.h>

namespace
{

class ComApartment
{
public:

    ComApartment()
        : initialized_(SUCCEEDED(::CoInitializeEx(nullptr, COINIT_MULTITHREADED)))
    {
    }

    ~ComApartment()
    {
        if (initialized_)
        {
            ::CoUninitialize();
        }
    }

    ComApartment(const ComApartment&) = delete;
    auto operator=(const ComApartment&) -> ComApartment& = delete;
    ComApartment(ComApartment&&) = delete;
    auto operator=(ComApartment&&) -> ComApartment& = delete;

private:

    bool initialized_;
};

class Devices
{
public:

    Devices() = default;

    ~Devices()
    {
        for (UINT32 index = 0; index < count_; ++index)
        {
            devices_[index]->Release();
        }
        ::CoTaskMemFree(static_cast<void*>(devices_));
    }

    Devices(const Devices&) = delete;
    auto operator=(const Devices&) -> Devices& = delete;
    Devices(Devices&&) = delete;
    auto operator=(Devices&&) -> Devices& = delete;

    [[nodiscard]] auto enumerate(
        IMFAttributes* attributes
    ) -> bool
    {
        return SUCCEEDED(::MFEnumDeviceSources(attributes, &devices_, &count_));
    }

    [[nodiscard]] auto count() const -> UINT32
    {
        return count_;
    }

    [[nodiscard]] auto at(
        UINT32 index
    ) const -> IMFActivate*
    {
        return devices_[index];
    }

private:

    IMFActivate** devices_ = nullptr;
    UINT32 count_ = 0;
};

auto toUtf8(
    const wchar_t* text, UINT32 length
) -> std::string
{
    const int wideLength = static_cast<int>(length);
    const int size =
        ::WideCharToMultiByte(CP_UTF8, 0, text, wideLength, nullptr, 0, nullptr, nullptr);
    std::string utf8(static_cast<std::size_t>(size), '\0');
    ::WideCharToMultiByte(CP_UTF8, 0, text, wideLength, utf8.data(), size, nullptr, nullptr);
    return utf8;
}

auto stringAttribute(
    IMFActivate* device, const GUID& key
) -> std::string
{
    wchar_t* value = nullptr;
    UINT32 length = 0;
    if (FAILED(device->GetAllocatedString(key, &value, &length)))
    {
        return {};
    }
    std::string text = toUtf8(value, length);
    ::CoTaskMemFree(value);
    return text;
}

} // namespace

auto cameraIndexPath(
    int index
) -> std::string
{
    return std::to_string(index);
}

auto listCameras() -> std::vector<CameraInfo>
{
    const ComApartment apartment;

    IMFAttributes* attributes = nullptr;
    if (FAILED(::MFCreateAttributes(&attributes, 1)))
    {
        return {};
    }
    const bool configured = SUCCEEDED(attributes->SetGUID(
        MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE, MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID
    ));
    Devices devices;
    const bool enumerated = configured && devices.enumerate(attributes);
    attributes->Release();
    if (!enumerated)
    {
        return {};
    }

    std::vector<CameraInfo> cameras;
    for (UINT32 index = 0; index < devices.count(); ++index)
    {
        const std::string path = cameraIndexPath(static_cast<int>(index));
        const std::string link = stringAttribute(
            devices.at(index), MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_SYMBOLIC_LINK
        );
        const std::string name =
            stringAttribute(devices.at(index), MF_DEVSOURCE_ATTRIBUTE_FRIENDLY_NAME);
        cameras.push_back({
            .id = link.empty() ? path : link,
            .name = name.empty() ? path : name,
            .path = path,
        });
    }
    return cameras;
}
