/* The devices for sound: one, which is whatever the Mac plays to. Nothing records here, so a program finds no microphone. */
#include "wasapi.h"

#include "../window/sound_shared.h"

#include <SDL3/SDL.h>
#include <cstring>
#include <string>

using namespace wasapi;

static const HRESULT NOT_FOUND = static_cast<HRESULT>(0x80070490); /* HRESULT_FROM_WIN32(ERROR_NOT_FOUND) */
static const char ID[] = "{0.0.0.00000000}.{5d0a6f52-7a3c-4c0e-9c58-6b6974000001}", INTERFACE_ID[] = "{5d0a6f52-7a3c-4c0e-9c58-6b6974000001}";

static LPWSTR wide(const std::string &text)
{
    std::u16string out;
    for (const char *at = text.c_str(); const Uint32 letter = SDL_StepUTF8(&at, nullptr);) {
        if (letter > 0xffff) out += static_cast<char16_t>(0xd7c0 + (letter >> 10)), out += static_cast<char16_t>(0xdc00 | (letter & 0x3ff));
        else out += static_cast<char16_t>(letter);
    }
    const size_t bytes = (out.size() + 1) * 2;
    auto copy = static_cast<LPWSTR>(CoTaskMemAlloc(bytes));
    if (copy) std::memcpy(copy, out.c_str(), bytes);
    return copy;
}

bool wasapi::any_device()
{
    if (kit_sound_by_clock()) return true;
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) return false;
    int count = 0;
    SDL_free(SDL_GetAudioPlaybackDevices(&count));
    return count > 0;
}
Mix wasapi::mix()
{
    SDL_AudioSpec real = {};
    if (kit_sound_by_clock() || !any_device() || !SDL_GetAudioDeviceFormat(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &real, nullptr) || real.freq < 8000) return {48000, 2};
    return {real.freq, 2}; /* SDL spreads two channels over more */
}
WAVEFORMATEXTENSIBLE wasapi::mix_format()
{
    const Mix now = mix();
    WAVEFORMATEXTENSIBLE format = {};
    const WORD frame = static_cast<WORD>(now.channels * 4);
    format.Format = {WAVE_FORMAT_EXTENSIBLE, static_cast<WORD>(now.channels), static_cast<DWORD>(now.rate), static_cast<DWORD>(now.rate * frame), frame, 32,
                     static_cast<WORD>(sizeof format - sizeof format.Format)};
    format.Samples.wValidBitsPerSample = 32;
    format.dwChannelMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT;
    format.SubFormat = KSDATAFORMAT_SUBTYPE_IEEE_FLOAT;
    return format;
}
WAVEFORMATEX *wasapi::lasting(const WAVEFORMATEXTENSIBLE &format)
{
    void *copy = CoTaskMemAlloc(sizeof format);
    if (copy) std::memcpy(copy, &format, sizeof format);
    return static_cast<WAVEFORMATEX *>(copy);
}

namespace {

const GUID NAMES = {0xa45c254e, 0xdf1c, 0x4efd, {0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}};
const GUID ADAPTER = {0x026e516e, 0xb814, 0x414b, {0x83, 0xcd, 0x85, 0x6d, 0x6f, 0xef, 0x48, 0x22}};
const GUID ENGINE = {0xf19f064d, 0x082c, 0x4e27, {0xbc, 0x73, 0x68, 0x82, 0xa1, 0xbb, 0x8e, 0x4c}};
const GUID ENDPOINT = {0x1da5d803, 0xd492, 0x4edd, {0x8c, 0x23, 0xe0, 0xc0, 0xff, 0xee, 0x7f, 0x0e}};
enum Kind { WHOLE_NAME, SHORT_NAME, ADAPTER_NAME, FORMAT, FORM, OWN_ID };
const struct { PROPERTYKEY key; Kind kind; } PROPERTIES[] = {
    {{NAMES, 14}, WHOLE_NAME}, {{NAMES, 2}, SHORT_NAME}, {{ADAPTER, 2}, ADAPTER_NAME}, {{ENGINE, 0}, FORMAT}, {{ENDPOINT, 0}, FORM}, {{ENDPOINT, 4}, OWN_ID},
};
enum { KIND_NUMBER = 19, KIND_TEXT = 31, KIND_BLOCK = 65, SPEAKERS = 1 }; /* VT_UI4, VT_LPWSTR, VT_BLOB; the form of an endpoint */

class Properties final : public IPropertyStore, public Counted {
  public:
    COUNTED(Properties)
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        const bool known = iid == IID_IUnknown || iid == IID_IPropertyStore;
        *out = known ? this : nullptr;
        return known ? (AddRef(), S_OK) : E_NOINTERFACE;
    }
    STDMETHODIMP GetCount(DWORD *count) override { return count ? *count = sizeof PROPERTIES / sizeof *PROPERTIES, S_OK : E_POINTER; }
    STDMETHODIMP GetAt(DWORD index, PROPERTYKEY *key) override
    {
        if (!key || index >= sizeof PROPERTIES / sizeof *PROPERTIES) return E_INVALIDARG;
        return *key = PROPERTIES[index].key, S_OK;
    }
    STDMETHODIMP GetValue(REFPROPERTYKEY key, PROPVARIANT *value) override
    {
        if (!value) return E_POINTER;
        *value = {};
        for (const auto &one : PROPERTIES) {
            if (one.key.pid != key.pid || !(one.key.fmtid == key.fmtid)) continue;
            const char *name = kit_sound_by_clock() ? nullptr : SDL_GetAudioDeviceName(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK);
            const std::string adapter = name && *name ? name : "Mac";
            if (one.kind == FORM) return value->vt = KIND_NUMBER, value->ulVal = SPEAKERS, S_OK;
            if (one.kind == FORMAT) {
                value->blob.pBlobData = reinterpret_cast<BYTE *>(lasting(mix_format())), value->blob.cbSize = sizeof(WAVEFORMATEXTENSIBLE);
                return value->blob.pBlobData ? value->vt = KIND_BLOCK, S_OK : E_OUTOFMEMORY;
            }
            value->pwszVal = wide(one.kind == WHOLE_NAME ? "Speakers (" + adapter + ")" : one.kind == SHORT_NAME ? "Speakers" : one.kind == OWN_ID ? INTERFACE_ID : adapter);
            return value->pwszVal ? value->vt = KIND_TEXT, S_OK : E_OUTOFMEMORY;
        }
        return S_OK; /* a property that is not there is VT_EMPTY */
    }
    STDMETHODIMP SetValue(REFPROPERTYKEY, REFPROPVARIANT) override { return E_ACCESSDENIED; }
    STDMETHODIMP Commit() override { return S_OK; }
};

class Device final : public IMMDevice, public IMMEndpoint, public Counted {
  public:
    COUNTED(Device)
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (iid == IID_IUnknown || iid == IID_IMMDevice) *out = static_cast<IMMDevice *>(this);
        else if (iid == IID_IMMEndpoint) *out = static_cast<IMMEndpoint *>(this);
        return *out ? (AddRef(), S_OK) : E_NOINTERFACE;
    }
    STDMETHODIMP Activate(REFIID iid, DWORD, PROPVARIANT *, void **out) override
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        return make_client(iid, out);
    }
    STDMETHODIMP OpenPropertyStore(DWORD access, IPropertyStore **out) override
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (access) return E_ACCESSDENIED; /* only STGM_READ */
        return *out = new Properties, S_OK;
    }
    STDMETHODIMP GetId(LPWSTR *id) override { return !id ? E_POINTER : (*id = wide(ID)) ? S_OK : E_OUTOFMEMORY; }
    STDMETHODIMP GetState(DWORD *state) override { return state ? *state = DEVICE_STATE_ACTIVE, S_OK : E_POINTER; }
    STDMETHODIMP GetDataFlow(EDataFlow *flow) override { return flow ? *flow = eRender, S_OK : E_POINTER; }
};

class Collection final : public IMMDeviceCollection, public Counted {
  public:
    explicit Collection(UINT count) : count_(count) {}
    COUNTED(Collection)
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        const bool known = iid == IID_IUnknown || iid == IID_IMMDeviceCollection;
        *out = known ? this : nullptr;
        return known ? (AddRef(), S_OK) : E_NOINTERFACE;
    }
    STDMETHODIMP GetCount(UINT *count) override { return count ? *count = count_, S_OK : E_POINTER; }
    STDMETHODIMP Item(UINT index, IMMDevice **out) override
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        return index < count_ ? *out = new Device, S_OK : E_INVALIDARG;
    }

  private:
    const UINT count_;
};

class Enumerator final : public IMMDeviceEnumerator, public Counted {
  public:
    COUNTED(Enumerator)
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        const bool known = iid == IID_IUnknown || iid == IID_IMMDeviceEnumerator;
        *out = known ? this : nullptr;
        return known ? (AddRef(), S_OK) : E_NOINTERFACE;
    }
    STDMETHODIMP EnumAudioEndpoints(EDataFlow flow, DWORD states, IMMDeviceCollection **out) override
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (flow > eAll || !(states & DEVICE_STATEMASK_ALL) || states & ~static_cast<DWORD>(DEVICE_STATEMASK_ALL)) return E_INVALIDARG;
        return *out = new Collection(flow != eCapture && states & DEVICE_STATE_ACTIVE && any_device()), S_OK;
    }
    STDMETHODIMP GetDefaultAudioEndpoint(EDataFlow flow, ERole role, IMMDevice **out) override
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (flow >= eAll || role > eCommunications) return E_INVALIDARG;
        return flow == eRender && any_device() ? *out = new Device, S_OK : NOT_FOUND;
    }
    STDMETHODIMP GetDevice(LPCWSTR id, IMMDevice **out) override
    {
        if (!id || !out) return E_POINTER;
        *out = nullptr;
        size_t i = 0;
        while (i < sizeof ID && id[i] == static_cast<WCHAR>(ID[i])) if (!ID[i++]) return any_device() ? *out = new Device, S_OK : NOT_FOUND;
        return NOT_FOUND;
    }
    /* The one device stays: when the Mac plays to another, the sound goes there by itself. */
    STDMETHODIMP RegisterEndpointNotificationCallback(void *client) override { return client ? S_OK : E_POINTER; }
    STDMETHODIMP UnregisterEndpointNotificationCallback(void *client) override { return client ? S_OK : E_POINTER; }
};

}

/* For CoCreateInstance (com.c). type is the name of the table, for the converted programs' bridge. */
extern "C" HRESULT kit_make_sound_devices(const GUID *iid, IUnknown *outer, LPVOID *out, const char **type)
{
    if (outer) return CLASS_E_NOAGGREGATION;
    auto made = new Enumerator;
    const HRESULT result = made->QueryInterface(*iid, out);
    made->Release();
    if (type) *type = "IMMDeviceEnumerator";
    return result;
}
