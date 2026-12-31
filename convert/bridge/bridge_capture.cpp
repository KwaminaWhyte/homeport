// DirectSound's recording side: kit/src/dsound/capture.cpp. Its buffer lies in the program's memory.
#include "bridge_dsound.h"

#include <cstring>

COM_INTERFACE(IDirectSoundCapture)
COM_INTERFACE(IDirectSoundCaptureBuffer)
COM_INTERFACE(IDirectSoundCaptureBuffer8)
SAME_LAYOUT(DSCCAPS, 16);
SAME_LAYOUT(DSCBCAPS, 16);

namespace {

uint32_t number(HRESULT result) { return static_cast<uint32_t>(result); }

void create(Cpu *c)
{
    const uint32_t out = argument(c, 1);
    IDirectSoundCapture *made = nullptr;
    const HRESULT result = DirectSoundCaptureCreate(argument(c, 0) ? pointer<GUID>(argument(c, 0)) : nullptr, out ? &made : nullptr, argument(c, 2) ? com_any_object(argument(c, 2)) : nullptr);
    if (out) M32(out) = made ? com_number(made, "IDirectSoundCapture") : 0;
    finish(c, number(result), 3);
}

struct Asked { uint32_t callback, context; };
template <class Letter, class Pointer> BOOL CALLBACK tell(LPGUID device, Pointer name, Pointer module, void *user)
{
    const auto copy = [](Pointer text) {
        size_t length = 1;
        while (text[length - 1]) ++length;
        return guest_copy(text, length * sizeof(Letter));
    };
    const Asked &asked = *static_cast<Asked *>(user);
    const uint32_t values[] = {device ? guest_copy(device, sizeof *device) : 0, copy(name), copy(module), asked.context};
    const uint32_t more = guest_callback(asked.callback, values, 4);
    for (int i = 0; i < 3; ++i) if (values[i]) guest_free(values[i]);
    return more != 0;
}
void list_names(Cpu *c)
{
    Asked asked = {argument(c, 0), argument(c, 1)};
    finish(c, number(DirectSoundCaptureEnumerateA(asked.callback ? tell<char, LPCSTR> : nullptr, &asked)), 2);
}
void list_wide_names(Cpu *c)
{
    Asked asked = {argument(c, 0), argument(c, 1)};
    finish(c, number(DirectSoundCaptureEnumerateW(asked.callback ? tell<WCHAR, LPCWSTR> : nullptr, &asked)), 2);
}

void create_buffer(Cpu *c)
{
    const uint32_t from = argument(c, 1), out = argument(c, 2);
    DSCBUFFERDESC desc = {};
    if (from) {
        desc.dwSize = M32(from) >= 20 ? static_cast<DWORD>(sizeof desc) : 0; // the first version ends after the format
        desc.dwFlags = M32(from + 4), desc.dwBufferBytes = M32(from + 8), desc.dwReserved = M32(from + 12);
        desc.lpwfxFormat = M32(from + 16) ? pointer<WAVEFORMATEX>(M32(from + 16)) : nullptr;
    }
    IDirectSoundCaptureBuffer *made = nullptr;
    const HRESULT result = static_cast<IDirectSoundCapture *>(com_object(argument(c, 0)))->CreateCaptureBuffer(from ? &desc : nullptr, out ? &made : nullptr, argument(c, 3) ? com_any_object(argument(c, 3)) : nullptr);
    if (out) M32(out) = made ? com_number(made, "IDirectSoundCaptureBuffer8") : 0;
    finish(c, number(result), 4);
}
void lock(Cpu *c)
{
    void *parts[2] = {};
    DWORD sizes[2] = {};
    const HRESULT result = static_cast<IDirectSoundCaptureBuffer *>(com_object(argument(c, 0)))->Lock(argument(c, 1), argument(c, 2), argument(c, 3) ? &parts[0] : nullptr,
        argument(c, 4) ? &sizes[0] : nullptr, argument(c, 5) ? &parts[1] : nullptr, argument(c, 6) ? &sizes[1] : nullptr, argument(c, 7));
    for (int i = 0; i < 2; ++i) {
        if (argument(c, 3 + 2 * i)) M32(argument(c, 3 + 2 * i)) = parts[i] ? guest_address(parts[i]) : 0;
        if (argument(c, 4 + 2 * i)) M32(argument(c, 4 + 2 * i)) = sizes[i];
    }
    finish(c, number(result), 8);
}
void unlock(Cpu *c)
{
    const auto part = [c](int i) { return argument(c, i) ? pointer<void>(argument(c, i)) : nullptr; };
    finish(c, number(static_cast<IDirectSoundCaptureBuffer *>(com_object(argument(c, 0)))->Unlock(part(1), argument(c, 2), part(3), argument(c, 4))), 5);
}
void object_in_path(Cpu *c)
{
    if (argument(c, 4)) M32(argument(c, 4)) = 0;
    finish(c, number(DSERR_OBJECTNOTFOUND), 5);
}

} // namespace

#define UNKNOWN(I) {#I "::QueryInterface", com_query}, METHOD(I, AddRef), {#I "::Release", com_release}
#define CAPTURE_BUFFER(I) UNKNOWN(I), METHOD(I, GetCaps), METHOD(I, GetCurrentPosition), METHOD(I, GetFormat), METHOD(I, GetStatus), \
    {#I "::Initialize", [](Cpu *c) { finish(c, number(DSERR_ALREADYINITIALIZED), 3); }}, {#I "::Lock", lock}, METHOD(I, Start), METHOD(I, Stop), {#I "::Unlock", unlock}

BRIDGE_TABLE(guest_bridge_capture) {
    {"DirectSoundCaptureCreate", create}, {"DirectSoundCaptureCreate8", create}, {"DSOUND#6", create}, {"DSOUND#12", create},
    {"DirectSoundCaptureEnumerateA", list_names}, {"DSOUND#7", list_names}, {"DirectSoundCaptureEnumerateW", list_wide_names}, {"DSOUND#8", list_wide_names},
    UNKNOWN(IDirectSoundCapture), {"IDirectSoundCapture::CreateCaptureBuffer", create_buffer}, METHOD(IDirectSoundCapture, GetCaps), METHOD(IDirectSoundCapture, Initialize),
    CAPTURE_BUFFER(IDirectSoundCaptureBuffer),
    CAPTURE_BUFFER(IDirectSoundCaptureBuffer8), {"IDirectSoundCaptureBuffer8::GetObjectInPath", object_in_path}, METHOD(IDirectSoundCaptureBuffer8, GetFXStatus),
    {nullptr, nullptr}};
