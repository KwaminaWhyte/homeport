// WASAPI for 32-bit programs: the methods of kit/src/wasapi, in the order Windows has them. What it hands over to be freed with
// CoTaskMemFree is copied into the program's memory.
#include "bridge.h"

#include <audioclient.h>
#include <mmdeviceapi.h>

COM_INTERFACE(IMMDevice)
COM_INTERFACE(IMMDeviceCollection)
COM_INTERFACE(IPropertyStore)
SAME_LAYOUT(WAVEFORMATEX, 18);
SAME_LAYOUT(PROPERTYKEY, 20);

namespace {

template <class T> T *self(Cpu *c) { return static_cast<T *>(com_object(argument(c, 0))); }
void done(Cpu *c, HRESULT result, size_t arguments) { finish(c, static_cast<uint32_t>(result), 1 + arguments); }

uint32_t handed_over(void *data, size_t size) // and lets go of the kit's
{
    const uint32_t at = data ? guest_task_alloc(static_cast<uint32_t>(size)) : 0;
    if (at) std::memcpy(pointer(at), data, size);
    CoTaskMemFree(data);
    return at;
}
uint32_t handed_over(WAVEFORMATEX *format) { return handed_over(format, format ? sizeof *format + format->cbSize : 0); }
uint32_t handed_over(WCHAR *text)
{
    size_t letters = 0;
    while (text && text[letters++]) {}
    return handed_over(text, letters * sizeof *text);
}

// (iid, ..., where the object goes): a part of the object it is asked of may share its count.
void give_object(IUnknown *owner, uint32_t iid, uint32_t out, HRESULT &result, void *object, bool same)
{
    const char *type = com_iid_type(*pointer<GUID>(iid));
    if (object && same) com_same_object(owner, static_cast<IUnknown *>(object));
    if (out) M32(out) = object ? com_number(static_cast<IUnknown *>(object), type ? type : "IUnknown") : 0;
    if (!out && object) static_cast<IUnknown *>(object)->Release(), result = E_POINTER;
}
void device_activate(Cpu *c)
{
    void *object = nullptr;
    IMMDevice *device = self<IMMDevice>(c);
    HRESULT result = device->Activate(*pointer<GUID>(argument(c, 1)), argument(c, 2), nullptr, &object);
    give_object(device, argument(c, 1), argument(c, 4), result, object, false);
    done(c, result, 4);
}
template <class T> void client_service(Cpu *c)
{
    void *object = nullptr;
    T *client = self<T>(c);
    HRESULT result = client->GetService(*pointer<GUID>(argument(c, 1)), &object);
    give_object(client, argument(c, 1), argument(c, 2), result, object, true);
    done(c, result, 2);
}
void device_id(Cpu *c)
{
    WCHAR *id = nullptr;
    const HRESULT result = self<IMMDevice>(c)->GetId(argument(c, 1) ? &id : nullptr);
    if (argument(c, 1)) M32(argument(c, 1)) = handed_over(id);
    done(c, result, 1);
}
void endpoint_flow(Cpu *c)
{
    done(c, self<IMMEndpoint>(c)->GetDataFlow(pointer<EDataFlow>(argument(c, 1))), 1);
}
void devices_told(Cpu *c) { done(c, argument(c, 1) ? S_OK : E_POINTER, 1); } // the one device never changes, so nothing is told
void property_value(Cpu *c)
{
    const uint32_t out = argument(c, 2);
    PROPVARIANT value = {};
    const HRESULT result = self<IPropertyStore>(c)->GetValue(*pointer<PROPERTYKEY>(argument(c, 1)), out ? &value : nullptr);
    if (out) {
        std::memset(pointer(out), 0, 16);
        M16(out) = value.vt;
        if (value.vt == 31) M32(out + 8) = handed_over(value.pwszVal);
        else if (value.vt == 65) M32(out + 8) = value.blob.cbSize, M32(out + 12) = handed_over(value.blob.pBlobData, value.blob.cbSize);
        else M32(out + 8) = value.ulVal;
    }
    done(c, result, 2);
}
void property_set(Cpu *c) { done(c, E_ACCESSDENIED, 2); }

int64_t time_at(const Cpu *c, size_t i) { return static_cast<int64_t>(argument(c, i) | static_cast<uint64_t>(argument(c, i + 1)) << 32); }
template <class T> void client_initialize(Cpu *c) // each time takes two places
{
    done(c, self<T>(c)->Initialize(static_cast<AUDCLNT_SHAREMODE>(argument(c, 1)), argument(c, 2), time_at(c, 3), time_at(c, 5), pointer<WAVEFORMATEX>(argument(c, 7)),
                                   pointer<GUID>(argument(c, 8))), 8);
}
template <class T> void client_supported(Cpu *c)
{
    WAVEFORMATEX *closest = nullptr;
    const uint32_t out = argument(c, 3);
    const HRESULT result = self<T>(c)->IsFormatSupported(static_cast<AUDCLNT_SHAREMODE>(argument(c, 1)), pointer<WAVEFORMATEX>(argument(c, 2)), out ? &closest : nullptr);
    if (out) M32(out) = handed_over(closest);
    done(c, result, 3);
}
template <class T> void client_mix_format(Cpu *c)
{
    WAVEFORMATEX *format = nullptr;
    const HRESULT result = self<T>(c)->GetMixFormat(argument(c, 1) ? &format : nullptr);
    if (argument(c, 1)) M32(argument(c, 1)) = handed_over(format);
    done(c, result, 1);
}
void client_engine_period(Cpu *c)
{
    WAVEFORMATEX *format = nullptr;
    const HRESULT result = self<IAudioClient3>(c)->GetCurrentSharedModeEnginePeriod(argument(c, 1) ? &format : nullptr, pointer<UINT32>(argument(c, 2)));
    if (argument(c, 1)) M32(argument(c, 1)) = handed_over(format);
    done(c, result, 2);
}
void render_buffer(Cpu *c)
{
    BYTE *data = nullptr;
    IAudioRenderClient *render = self<IAudioRenderClient>(c);
    HRESULT result = render->GetBuffer(argument(c, 1), argument(c, 2) ? &data : nullptr);
    if (data && !in_guest(data)) render->ReleaseBuffer(0, 0), data = nullptr, result = E_OUTOFMEMORY; // the program has no memory left to write to
    if (argument(c, 2)) M32(argument(c, 2)) = data ? guest_address(data) : 0;
    done(c, result, 2);
}

} // namespace

#define UNKNOWN(I) {#I "::QueryInterface", com_query}, {#I "::AddRef", com_addref}, {#I "::Release", com_release}
#define CLIENT(I) \
    UNKNOWN(I), {#I "::Initialize", client_initialize<I>}, METHOD(I, GetBufferSize), METHOD(I, GetStreamLatency), METHOD(I, GetCurrentPadding), \
    {#I "::IsFormatSupported", client_supported<I>}, {#I "::GetMixFormat", client_mix_format<I>}, METHOD(I, GetDevicePeriod), METHOD(I, Start), METHOD(I, Stop), \
    METHOD(I, Reset), METHOD(I, SetEventHandle), {#I "::GetService", client_service<I>}
#define CLIENT_2(I) METHOD(I, IsOffloadCapable), METHOD(I, SetClientProperties), METHOD(I, GetBufferSizeLimits)

BRIDGE_TABLE(guest_bridge_wasapi) {
    UNKNOWN(IMMDeviceEnumerator),
    METHOD(IMMDeviceEnumerator, EnumAudioEndpoints), METHOD(IMMDeviceEnumerator, GetDefaultAudioEndpoint), METHOD(IMMDeviceEnumerator, GetDevice),
    {"IMMDeviceEnumerator::RegisterEndpointNotificationCallback", devices_told}, {"IMMDeviceEnumerator::UnregisterEndpointNotificationCallback", devices_told},
    UNKNOWN(IMMDeviceCollection), METHOD(IMMDeviceCollection, GetCount), METHOD(IMMDeviceCollection, Item),
    UNKNOWN(IMMDevice), {"IMMDevice::Activate", device_activate}, METHOD(IMMDevice, OpenPropertyStore), {"IMMDevice::GetId", device_id}, METHOD(IMMDevice, GetState),
    UNKNOWN(IMMEndpoint), {"IMMEndpoint::GetDataFlow", endpoint_flow},
    UNKNOWN(IPropertyStore), METHOD(IPropertyStore, GetCount), METHOD(IPropertyStore, GetAt), {"IPropertyStore::GetValue", property_value},
    {"IPropertyStore::SetValue", property_set}, METHOD(IPropertyStore, Commit),
    CLIENT(IAudioClient),
    CLIENT(IAudioClient2), CLIENT_2(IAudioClient2),
    CLIENT(IAudioClient3), CLIENT_2(IAudioClient3), METHOD(IAudioClient3, GetSharedModeEnginePeriod),
    {"IAudioClient3::GetCurrentSharedModeEnginePeriod", client_engine_period}, METHOD(IAudioClient3, InitializeSharedAudioStream),
    UNKNOWN(IAudioRenderClient), {"IAudioRenderClient::GetBuffer", render_buffer}, METHOD(IAudioRenderClient, ReleaseBuffer),
    UNKNOWN(IAudioClock), METHOD(IAudioClock, GetFrequency), METHOD(IAudioClock, GetPosition), METHOD(IAudioClock, GetCharacteristics),
    UNKNOWN(ISimpleAudioVolume), METHOD(ISimpleAudioVolume, SetMasterVolume), METHOD(ISimpleAudioVolume, GetMasterVolume), METHOD(ISimpleAudioVolume, SetMute),
    METHOD(ISimpleAudioVolume, GetMute),
    {nullptr, nullptr}};
