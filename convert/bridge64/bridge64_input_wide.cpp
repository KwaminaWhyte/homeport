// DirectInput 8 for a 64-bit program with 16-bit letters. The kit's objects speak in small letters; these stand before them.
#include "bridge64.h"

#include "input_wide.h"

#include <dmusici.h>

#include <atomic>
#include <string>
#include <vector>

static const GUID CLSID_INPUT8 = {0x25e609e4, 0xb259, 0x11cf, {0xbf, 0xc7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
static const GUID IID_INPUT8W = {0xbf798031, 0x483a, 0x4da2, {0xaa, 0x99, 0x5d, 0x64, 0xed, 0x36, 0x97, 0x00}};
static const GUID IID_DEVICE8W = {0x54d41081, 0xdc15, 0x4833, {0xa4, 0x1b, 0x74, 0x8f, 0x73, 0xa3, 0x81, 0x79}};
static const GUID IID_ANY = {0, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}};
static const GUID IID_EFFECT = {0xe7e1f7c0, 0x88d2, 0x11d0, {0x9a, 0xd0, 0x00, 0xa0, 0xc9, 0xa0, 0x6e, 0x35}};
static bool same(const GUID &a, const GUID &b) { return !std::memcmp(&a, &b, sizeof a); }

static std::string narrow(const WCHAR *name)
{
    char out[MAX_PATH * 3] = {};
    WideCharToMultiByte(CP_ACP, 0, name, -1, out, sizeof out - 1, nullptr, nullptr);
    return out;
}

using TellWide = BOOL(CALLBACK *)(const void *found, void *context);
struct WideTold { TellWide tell; void *context; };
template <class T> static BOOL CALLBACK tell_wide(const T *found, void *context)
{
    auto told = static_cast<const WideTold *>(context);
    alignas(8) uint8_t wide[wide_size<T>()];
    make_wide(*found, wide, sizeof wide);
    return told->tell(wide, told->context);
}
// The program gives the size it knows, which may be that of version 3 and leave out the numbers at the end.
template <class T, class F> static HRESULT ask_wide(void *to, F ask)
{
    T info = {};
    info.dwSize = sizeof info;
    const DWORD size = to ? *static_cast<const DWORD *>(to) : 0;
    if (size < wide_size<T>() - Shape<T>::AFTER || size > wide_size<T>()) return DIERR_INVALIDPARAM;
    const HRESULT result = ask(&info);
    if (SUCCEEDED(result)) make_wide(info, to, size);
    return result;
}
// A list of actions differs in the name at its end alone, and the kit does not read that.
struct WideActions {
    enum : size_t { BEFORE = offsetof(DIACTIONFORMATA, tszActionMap), SIZE = (BEFORE + 2 * MAX_PATH + 7) / 8 * 8 };
    explicit WideActions(void *at) : at_(at)
    {
        if (!at || *static_cast<const DWORD *>(at) != SIZE) return;
        std::memcpy(static_cast<void *>(&list_), at, BEFORE);
        list_.dwSize = sizeof list_, good_ = true;
    }
    ~WideActions()
    {
        if (!good_) return;
        list_.dwSize = SIZE;
        std::memcpy(at_, &list_, BEFORE);
    }
    DIACTIONFORMATA *get() { return good_ ? &list_ : nullptr; }

  private:
    void *at_;
    DIACTIONFORMATA list_ = {};
    bool good_ = false;
};

// The program calls the methods by their places: they stand in the order of dinput.h, and the destructors after them.
class WideDevice : public IUnknown {
  public:
    explicit WideDevice(IDirectInputDevice8A *device) : device_(device) {} // it takes over the caller's reference
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return DIERR_INVALIDPARAM;
        if (!same(iid, IID_DEVICE8W) && !same(iid, IID_ANY)) return device_->QueryInterface(iid, out);
        return AddRef(), *out = this, DI_OK;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return ++references_; }
    STDMETHODIMP_(ULONG) Release() override
    {
        const ULONG left = --references_;
        if (!left) delete this;
        return left;
    }
    virtual STDMETHODIMP GetCapabilities(LPDIDEVCAPS caps) { return device_->GetCapabilities(caps); }
    virtual STDMETHODIMP EnumObjects(TellWide tell, void *context, DWORD flags)
    {
        WideTold told = {tell, context};
        return device_->EnumObjects(tell ? tell_wide<DIDEVICEOBJECTINSTANCEA> : nullptr, &told, flags);
    }
    virtual STDMETHODIMP GetProperty(REFGUID property, LPDIPROPHEADER value) { return device_->GetProperty(property, value); }
    virtual STDMETHODIMP SetProperty(REFGUID property, LPCDIPROPHEADER value) { return device_->SetProperty(property, value); }
    virtual STDMETHODIMP Acquire() { return device_->Acquire(); }
    virtual STDMETHODIMP Unacquire() { return device_->Unacquire(); }
    virtual STDMETHODIMP GetDeviceState(DWORD size, void *data) { return device_->GetDeviceState(size, data); }
    virtual STDMETHODIMP GetDeviceData(DWORD size, LPDIDEVICEOBJECTDATA data, LPDWORD count, DWORD flags) { return device_->GetDeviceData(size, data, count, flags); }
    virtual STDMETHODIMP SetDataFormat(LPCDIDATAFORMAT format) { return device_->SetDataFormat(format); }
    virtual STDMETHODIMP SetEventNotification(HANDLE event) { return device_->SetEventNotification(event); }
    virtual STDMETHODIMP SetCooperativeLevel(HWND window, DWORD flags) { return device_->SetCooperativeLevel(window, flags); }
    virtual STDMETHODIMP GetObjectInfo(void *to, DWORD id, DWORD how)
    {
        return ask_wide<DIDEVICEOBJECTINSTANCEA>(to, [&](auto info) { return device_->GetObjectInfo(info, id, how); });
    }
    virtual STDMETHODIMP GetDeviceInfo(void *to)
    {
        return ask_wide<DIDEVICEINSTANCEA>(to, [&](auto info) { return device_->GetDeviceInfo(info); });
    }
    virtual STDMETHODIMP RunControlPanel(HWND window, DWORD flags) { return device_->RunControlPanel(window, flags); }
    virtual STDMETHODIMP Initialize(HINSTANCE instance, DWORD version, REFGUID guid) { return device_->Initialize(instance, version, guid); }
    virtual STDMETHODIMP CreateEffect(REFGUID guid, LPCDIEFFECT parameters, LPDIRECTINPUTEFFECT *effect, LPUNKNOWN outer)
    {
        const HRESULT result = device_->CreateEffect(guid, parameters, effect, outer);
        if (SUCCEEDED(result) && effect && *effect) com_seen_iid64(IID_EFFECT, *effect);
        return result;
    }
    virtual STDMETHODIMP EnumEffects(TellWide tell, void *context, DWORD type)
    {
        WideTold told = {tell, context};
        return device_->EnumEffects(tell ? tell_wide<DIEFFECTINFOA> : nullptr, &told, type);
    }
    virtual STDMETHODIMP GetEffectInfo(void *to, REFGUID guid)
    {
        return ask_wide<DIEFFECTINFOA>(to, [&](auto info) { return device_->GetEffectInfo(info, guid); });
    }
    virtual STDMETHODIMP GetForceFeedbackState(LPDWORD state) { return device_->GetForceFeedbackState(state); }
    virtual STDMETHODIMP SendForceFeedbackCommand(DWORD command) { return device_->SendForceFeedbackCommand(command); }
    virtual STDMETHODIMP EnumCreatedEffectObjects(LPDIENUMCREATEDEFFECTOBJECTSCALLBACK tell, void *context, DWORD flags) { return device_->EnumCreatedEffectObjects(tell, context, flags); }
    virtual STDMETHODIMP Escape(LPDIEFFESCAPE escape) { return device_->Escape(escape); }
    virtual STDMETHODIMP Poll() { return device_->Poll(); }
    virtual STDMETHODIMP SendDeviceData(DWORD size, LPCDIDEVICEOBJECTDATA data, LPDWORD count, DWORD flags) { return device_->SendDeviceData(size, data, count, flags); }
    // DIFILEEFFECT has small letters for both kinds of program: only the file's name differs.
    virtual STDMETHODIMP EnumEffectsInFile(const WCHAR *name, LPDIENUMEFFECTSINFILECALLBACK tell, void *context, DWORD flags)
    {
        return device_->EnumEffectsInFile(name ? narrow(name).c_str() : nullptr, tell, context, flags);
    }
    virtual STDMETHODIMP WriteEffectToFile(const WCHAR *name, DWORD count, LPDIFILEEFFECT effects, DWORD flags)
    {
        return device_->WriteEffectToFile(name ? narrow(name).c_str() : nullptr, count, effects, flags);
    }
    virtual STDMETHODIMP BuildActionMap(void *list, const WCHAR *, DWORD flags)
    {
        WideActions actions(list);
        return device_->BuildActionMap(actions.get(), nullptr, flags);
    }
    virtual STDMETHODIMP SetActionMap(void *list, const WCHAR *, DWORD flags)
    {
        WideActions actions(list);
        return device_->SetActionMap(actions.get(), nullptr, flags);
    }
    virtual STDMETHODIMP GetImageInfo(void *) { return DIERR_UNSUPPORTED; }

  private:
    virtual ~WideDevice() { device_->Release(); }
    std::atomic<ULONG> references_{1};
    IDirectInputDevice8A *device_;
};

using TellSuited = BOOL(CALLBACK *)(const void *found, WideDevice *device, DWORD flags, DWORD left, void *context);
class WideInput : public IUnknown {
  public:
    explicit WideInput(IDirectInput8A *input) : input_(input) {} // it takes over the caller's reference
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return DIERR_INVALIDPARAM;
        if (!same(iid, IID_INPUT8W) && !same(iid, IID_ANY)) return input_->QueryInterface(iid, out);
        return AddRef(), *out = this, DI_OK;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return ++references_; }
    STDMETHODIMP_(ULONG) Release() override
    {
        const ULONG left = --references_;
        if (!left) delete this;
        return left;
    }
    virtual STDMETHODIMP CreateDevice(REFGUID guid, WideDevice **out, LPUNKNOWN outer)
    {
        IDirectInputDevice8A *device = nullptr;
        const HRESULT result = input_->CreateDevice(guid, out ? &device : nullptr, outer);
        if (out) *out = device ? new WideDevice(device) : nullptr;
        return result;
    }
    virtual STDMETHODIMP EnumDevices(DWORD type, TellWide tell, void *context, DWORD flags)
    {
        WideTold told = {tell, context};
        return input_->EnumDevices(type, tell ? tell_wide<DIDEVICEINSTANCEA> : nullptr, &told, flags);
    }
    virtual STDMETHODIMP GetDeviceStatus(REFGUID guid) { return input_->GetDeviceStatus(guid); }
    virtual STDMETHODIMP RunControlPanel(HWND window, DWORD flags) { return input_->RunControlPanel(window, flags); }
    virtual STDMETHODIMP Initialize(HINSTANCE instance, DWORD version) { return input_->Initialize(instance, version); }
    virtual STDMETHODIMP FindDevice(REFGUID guid, const WCHAR *name, GUID *instance)
    {
        char small[MAX_PATH] = {};
        if (name) WideCharToMultiByte(CP_UTF8, 0, name, -1, small, sizeof small - 1, nullptr, nullptr);
        return input_->FindDevice(guid, small, instance);
    }
    virtual STDMETHODIMP EnumDevicesBySemantics(const WCHAR *, void *list, TellSuited tell, void *context, DWORD flags)
    {
        struct Told { TellSuited tell; void *context; } told = {tell, context};
        WideActions actions(list);
        auto pass_on = [](const DIDEVICEINSTANCEA *found, IDirectInputDevice8A *device, DWORD fits, DWORD left, void *context) -> BOOL {
            auto told = static_cast<const Told *>(context);
            alignas(8) uint8_t wide[wide_size<DIDEVICEINSTANCEA>()];
            make_wide(*found, wide, sizeof wide);
            device->AddRef();
            auto *shown = new WideDevice(device);
            const BOOL more = told->tell(wide, shown, fits, left, told->context);
            shown->Release();
            return more;
        };
        return input_->EnumDevicesBySemantics(nullptr, actions.get(), tell ? static_cast<LPDIENUMDEVICESBYSEMANTICSCBA>(pass_on) : nullptr, &told, flags);
    }
    virtual STDMETHODIMP ConfigureDevices(void *, void *, DWORD, void *) { return DIERR_UNSUPPORTED; }

  private:
    virtual ~WideInput() { input_->Release(); }
    std::atomic<ULONG> references_{1};
    IDirectInput8A *input_;
};

namespace {
#define OF(name) METHOD64(WideDevice, name)
INTERFACE64(WideDevice, &IID_DEVICE8W, OF(QueryInterface), OF(AddRef), OF(Release), OF(GetCapabilities), OF(EnumObjects), OF(GetProperty), OF(SetProperty), OF(Acquire), OF(Unacquire),
    OF(GetDeviceState), OF(GetDeviceData), OF(SetDataFormat), OF(SetEventNotification), OF(SetCooperativeLevel), OF(GetObjectInfo), OF(GetDeviceInfo), OF(RunControlPanel), OF(Initialize),
    OF(CreateEffect), OF(EnumEffects), OF(GetEffectInfo), OF(GetForceFeedbackState), OF(SendForceFeedbackCommand), OF(EnumCreatedEffectObjects), OF(Escape), OF(Poll), OF(SendDeviceData),
    OF(EnumEffectsInFile), OF(WriteEffectToFile), OF(BuildActionMap), OF(SetActionMap), OF(GetImageInfo))
#undef OF
#define OF(name) METHOD64(WideInput, name)
INTERFACE64(WideInput, &IID_INPUT8W, OF(QueryInterface), OF(AddRef), OF(Release), OF(CreateDevice), OF(EnumDevices), OF(GetDeviceStatus), OF(RunControlPanel), OF(Initialize), OF(FindDevice),
    OF(EnumDevicesBySemantics), OF(ConfigureDevices))
#undef OF
} // namespace

// The kit gives the same object for both identifiers.
static HRESULT widened(HRESULT result, REFIID iid, void **out)
{
    if (FAILED(result) || !out || !*out || !same(iid, IID_INPUT8W)) return result;
    static const Interface64 *const both[] = {interface64<WideDevice>(), interface64<WideInput>()};
    static const bool known = (com_interfaces64(both, 2), true);
    (void)known;
    *out = new WideInput(static_cast<IDirectInput8A *>(*out));
    return result;
}
static HRESULT own_DirectInput8Create(HINSTANCE instance, DWORD version, REFIID iid, void **out, IUnknown *outer)
{
    return widened(DirectInput8Create(instance, version, iid, out, outer), iid, out);
}
bool ole_browser_create(REFIID clsid, IUnknown *outer, REFIID iid, void **out, HRESULT *result); // ole_browser.cpp
static HRESULT own_CoCreateInstance(REFIID clsid, IUnknown *outer, DWORD context, REFIID iid, void **out)
{
    HRESULT result = E_POINTER;
    for (const GUID *music : {&CLSID_DirectMusicPerformance, &CLSID_DirectMusicLoader, &CLSID_DirectMusicSegment}) // Windows has them for 32-bit programs only
        if (out && same(clsid, *music)) return *out = nullptr, static_cast<HRESULT>(0x80040154u);                    // REGDB_E_CLASSNOTREG
    if (out && ole_browser_create(clsid, outer, iid, out, &result)) return result;
    result = CoCreateInstance(clsid, outer, context, iid, out);
    return same(clsid, CLSID_INPUT8) ? widened(result, iid, out) : result;
}

BRIDGE_TABLE64(guest_input_wide64) {
    OWN64(DirectInput8Create), OWN64(CoCreateInstance),
    {nullptr, nullptr, nullptr},
};
