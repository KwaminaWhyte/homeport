// DirectInput. A device has every method up to version 8, whichever version made it: the older lists are the start of the newer.
#include "bridge.h"

#include "input_wide.h"
#include <cstring>
#include <string>
#include <vector>

void com_query(Cpu *c);
void com_release(Cpu *c);

COM_INTERFACE(IDirectInputA)
COM_INTERFACE(IDirectInput7A)
COM_INTERFACE(IDirectInput8A)
COM_INTERFACE(IDirectInputEffect)
COM_INTERFACE(IDirectInputDevice8A)
template <> inline const char *interface_name<IDirectInputDeviceA>() { return "IDirectInputDevice8A"; }
SAME_LAYOUT(DIDEVCAPS, 44);
SAME_LAYOUT(DIDEVICEINSTANCEA, 580);
SAME_LAYOUT(DIDEVICEOBJECTINSTANCEA, 316);

using Device = IDirectInputDevice8A;
template <class T> static T *self(Cpu *c) { return static_cast<T *>(com_object(argument(c, 0))); }
static uint32_t number(HRESULT result) { return static_cast<uint32_t>(result); }

template <class T> static void put_wide(const T &from, uint32_t to, uint32_t size) { make_wide(from, &M8(to), size); }

struct Told { uint32_t procedure, context; };
template <class T, bool Wide> static BOOL CALLBACK tell(const T *found, void *context)
{
    auto told = static_cast<const Told *>(context);
    uint32_t copy = guest_alloc(Wide ? wide_size<T>() : static_cast<uint32_t>(sizeof *found));
    if (Wide) put_wide(*found, copy, wide_size<T>());
    else std::memcpy(&M8(copy), found, sizeof *found);
    const uint32_t arguments[] = {copy, told->context};
    auto result = static_cast<BOOL>(guest_callback(told->procedure, arguments, 2));
    guest_free(copy);
    return result;
}

template <class T, bool Wide = false> static void enumerate_devices(Cpu *c)
{
    Told told = {argument(c, 2), argument(c, 3)};
    finish(c, number(self<T>(c)->EnumDevices(argument(c, 1), told.procedure ? tell<DIDEVICEINSTANCEA, Wide> : nullptr, &told, argument(c, 4))), 5);
}
template <bool Wide> static void enumerate_objects(Cpu *c)
{
    Told told = {argument(c, 1), argument(c, 2)};
    finish(c, number(self<Device>(c)->EnumObjects(told.procedure ? tell<DIDEVICEOBJECTINSTANCEA, Wide> : nullptr, &told, argument(c, 3))), 4);
}
template <bool Wide> static void enumerate_effects(Cpu *c)
{
    Told told = {argument(c, 1), argument(c, 2)};
    finish(c, number(self<Device>(c)->EnumEffects(told.procedure ? tell<DIEFFECTINFOA, Wide> : nullptr, &told, argument(c, 3))), 4);
}
// The program gives the size it knows, which may be that of version 3 and leave out the numbers at the end.
template <class T, class F> static HRESULT ask_wide(uint32_t to, F ask)
{
    T info = {};
    info.dwSize = sizeof info;
    if (!to || M32(to) < wide_size<T>() - Shape<T>::AFTER || M32(to) > wide_size<T>()) return DIERR_INVALIDPARAM;
    HRESULT result = ask(&info);
    if (SUCCEEDED(result)) put_wide(info, to, M32(to));
    return result;
}
static void wide_device_info(Cpu *c)
{
    finish(c, number(ask_wide<DIDEVICEINSTANCEA>(argument(c, 1), [&](auto info) { return self<Device>(c)->GetDeviceInfo(info); })), 2);
}
static void wide_object_info(Cpu *c)
{
    finish(c, number(ask_wide<DIDEVICEOBJECTINSTANCEA>(argument(c, 1), [&](auto info) { return self<Device>(c)->GetObjectInfo(info, argument(c, 2), argument(c, 3)); })), 4);
}
static void wide_effect_info(Cpu *c)
{
    finish(c, number(ask_wide<DIEFFECTINFOA>(argument(c, 1), [&](auto info) { return self<Device>(c)->GetEffectInfo(info, *pointer<GUID>(argument(c, 2))); })), 3);
}
static void bridge_IDirectInputDevice8A_GetEffectInfo(Cpu *c)
{
    finish(c, number(self<Device>(c)->GetEffectInfo(pointer<DIEFFECTINFOA>(argument(c, 1)), *pointer<GUID>(argument(c, 2)))), 3);
}

template <class T, class Made> static void create_device(Cpu *c, const char *type)
{
    Made *device = nullptr;
    HRESULT result = self<T>(c)->CreateDevice(*pointer<GUID>(argument(c, 1)), argument(c, 2) ? &device : nullptr, com_any_object(argument(c, 3)));
    if (argument(c, 2)) M32(argument(c, 2)) = device ? com_number(device, type) : 0;
    finish(c, number(result), 4);
}
static void bridge_IDirectInput8W_CreateDevice(Cpu *c) { create_device<IDirectInput8A, Device>(c, "IDirectInputDevice8W"); }
static void bridge_IDirectInput7A_CreateDeviceEx(Cpu *c)
{
    void *device = nullptr;
    HRESULT result = self<IDirectInput7A>(c)->CreateDeviceEx(*pointer<GUID>(argument(c, 1)), *pointer<IID>(argument(c, 2)), argument(c, 3) ? &device : nullptr, com_any_object(argument(c, 4)));
    if (argument(c, 3)) M32(argument(c, 3)) = device ? com_number(static_cast<Device *>(device), "IDirectInputDevice8A") : 0;
    finish(c, number(result), 5);
}

// Effects. The structure has four addresses among its 14 numbers; the last number came with version 6.
enum : uint32_t { EFFECT = 56, OLD_EFFECT = 52 };
static bool known_effect(uint32_t at) { return at && (M32(at) == EFFECT || M32(at) == OLD_EFFECT); }
static DIEFFECT effect_at(uint32_t at)
{
    DIEFFECT e = {};
    e.dwSize = M32(at) == EFFECT ? static_cast<DWORD>(sizeof e) : FIELD_OFFSET(DIEFFECT, dwStartDelay);
    e.dwFlags = M32(at + 4), e.dwDuration = M32(at + 8), e.dwSamplePeriod = M32(at + 12), e.dwGain = M32(at + 16), e.dwTriggerButton = M32(at + 20);
    e.dwTriggerRepeatInterval = M32(at + 24), e.cAxes = M32(at + 28), e.rgdwAxes = pointer<DWORD>(M32(at + 32)), e.rglDirection = pointer<LONG>(M32(at + 36));
    e.lpEnvelope = pointer<DIENVELOPE>(M32(at + 40)), e.cbTypeSpecificParams = M32(at + 44), e.lpvTypeSpecificParams = pointer(M32(at + 48));
    if (M32(at) == EFFECT) e.dwStartDelay = M32(at + 52);
    return e;
}
static void bridge_IDirectInputDevice8A_CreateEffect(Cpu *c)
{
    uint32_t from = argument(c, 2), out = argument(c, 3);
    IDirectInputEffect *effect = nullptr;
    DIEFFECT parameters;
    if (from && known_effect(from)) parameters = effect_at(from);
    HRESULT result = from && !known_effect(from) ? DIERR_INVALIDPARAM
        : self<Device>(c)->CreateEffect(*pointer<GUID>(argument(c, 1)), from ? &parameters : nullptr, out ? &effect : nullptr, com_any_object(argument(c, 4)));
    if (out) M32(out) = effect ? com_number(effect, "IDirectInputEffect") : 0;
    finish(c, number(result), 5);
}
static void bridge_IDirectInputEffect_SetParameters(Cpu *c)
{
    if (!known_effect(argument(c, 1))) return finish(c, number(DIERR_INVALIDPARAM), 3);
    DIEFFECT parameters = effect_at(argument(c, 1));
    finish(c, number(self<IDirectInputEffect>(c)->SetParameters(&parameters, argument(c, 2))), 3);
}
static void bridge_IDirectInputEffect_GetParameters(Cpu *c)
{
    uint32_t to = argument(c, 1);
    if (!known_effect(to)) return finish(c, number(DIERR_INVALIDPARAM), 3);
    DIEFFECT e = effect_at(to);
    HRESULT result = self<IDirectInputEffect>(c)->GetParameters(&e, argument(c, 2));
    const DWORD numbers[] = {e.dwFlags, e.dwDuration, e.dwSamplePeriod, e.dwGain, e.dwTriggerButton, e.dwTriggerRepeatInterval, e.cAxes};
    std::memcpy(&M8(to + 4), numbers, sizeof numbers);
    M32(to + 44) = e.cbTypeSpecificParams;
    if (M32(to) == EFFECT) M32(to + 52) = e.dwStartDelay;
    finish(c, number(result), 3);
}
static void bridge_IDirectInputDevice8A_EnumCreatedEffectObjects(Cpu *c)
{
    Told told = {argument(c, 1), argument(c, 2)};
    auto pass_on = [](IDirectInputEffect *effect, void *context) -> BOOL {
        auto to = static_cast<const Told *>(context);
        const uint32_t arguments[] = {com_number(effect, "IDirectInputEffect"), to->context};
        return static_cast<BOOL>(guest_callback(to->procedure, arguments, 2));
    };
    finish(c, number(self<Device>(c)->EnumCreatedEffectObjects(told.procedure ? +pass_on : nullptr, &told, argument(c, 3))), 4);
}


// Files of effects. What the program gets is one block: DIFILEEFFECT, DIEFFECT, and what its addresses point to.
enum : uint32_t { FILE_EFFECT = 284 };
static BOOL CALLBACK tell_file_effect(const DIFILEEFFECT *found, void *context)
{
    auto told = static_cast<const Told *>(context);
    const DIEFFECT &e = *found->lpDiEffect;
    const void *const parts[] = {e.rgdwAxes, e.rglDirection, e.lpEnvelope, e.lpvTypeSpecificParams};
    const uint32_t sizes[] = {static_cast<uint32_t>(e.cAxes * 4), static_cast<uint32_t>(e.cAxes * 4), sizeof(DIENVELOPE), static_cast<uint32_t>(e.cbTypeSpecificParams)}, places[] = {32, 36, 40, 48};
    const uint32_t copy = guest_alloc(FILE_EFFECT + EFFECT + sizes[0] + sizes[1] + sizes[2] + sizes[3]), effect = copy + FILE_EFFECT;
    M32(copy) = FILE_EFFECT, M32(copy + 20) = effect;
    std::memcpy(&M8(copy + 4), &found->GuidEffect, 16), std::memcpy(&M8(copy + 24), found->szFriendlyName, MAX_PATH);
    const DWORD numbers[] = {EFFECT, e.dwFlags, e.dwDuration, e.dwSamplePeriod, e.dwGain, e.dwTriggerButton, e.dwTriggerRepeatInterval, e.cAxes, 0, 0, 0, e.cbTypeSpecificParams, 0, e.dwStartDelay};
    static_assert(sizeof numbers == EFFECT);
    std::memcpy(&M8(effect), numbers, sizeof numbers);
    for (uint32_t i = 0, to = effect + EFFECT; i < 4; ++i) {
        if (!parts[i]) continue;
        std::memcpy(&M8(to), parts[i], sizes[i]);
        M32(effect + places[i]) = to, to += sizes[i];
    }
    const uint32_t arguments[] = {copy, told->context};
    auto result = static_cast<BOOL>(guest_callback(told->procedure, arguments, 2));
    guest_free(copy);
    return result;
}
template <bool Wide> static std::string file_name(uint32_t at)
{
    if (!at) return {};
    if (!Wide) return pointer<char>(at);
    char name[MAX_PATH * 3] = {};
    WideCharToMultiByte(CP_ACP, 0, pointer<WCHAR>(at), -1, name, sizeof name - 1, nullptr, nullptr);
    return name;
}
template <bool Wide> static void effects_in_file(Cpu *c)
{
    Told told = {argument(c, 2), argument(c, 3)};
    const std::string name = file_name<Wide>(argument(c, 1));
    finish(c, number(self<Device>(c)->EnumEffectsInFile(argument(c, 1) ? name.c_str() : nullptr, told.procedure ? tell_file_effect : nullptr, &told, argument(c, 4))), 5);
}
template <bool Wide> static void effects_to_file(Cpu *c)
{
    const uint32_t count = argument(c, 2), from = argument(c, 3);
    const std::string name = file_name<Wide>(argument(c, 1));
    if (!from || !count) return finish(c, number(DIERR_INVALIDPARAM), 5);
    std::vector<DIEFFECT> effects(count);
    std::vector<DIFILEEFFECT> list(count);
    for (uint32_t i = 0, at = from; i < count; ++i, at += FILE_EFFECT) {
        if (M32(at) != FILE_EFFECT || !known_effect(M32(at + 20))) return finish(c, number(DIERR_INVALIDPARAM), 5);
        effects[i] = effect_at(M32(at + 20)), list[i].dwSize = sizeof list[i], list[i].lpDiEffect = &effects[i];
        std::memcpy(&list[i].GuidEffect, &M8(at + 4), 16), std::memcpy(list[i].szFriendlyName, &M8(at + 24), MAX_PATH);
    }
    finish(c, number(self<Device>(c)->WriteEffectToFile(argument(c, 1) ? name.c_str() : nullptr, count, list.data(), argument(c, 4))), 5);
}

// A property is named by a small number where a GUID's address would be, or by a real GUID.
static const GUID &property(uint32_t value) { return *pointer<GUID>(value); }
static_assert(sizeof(DIPROPHEADER) == 16 && sizeof(DIPROPDWORD) == 20 && sizeof(DIPROPRANGE) == 24);
static void bridge_IDirectInputDevice8A_GetProperty(Cpu *c)
{
    finish(c, number(self<Device>(c)->GetProperty(property(argument(c, 1)), pointer<DIPROPHEADER>(argument(c, 2)))), 3);
}
static void bridge_IDirectInputDevice8A_SetProperty(Cpu *c)
{
    finish(c, number(self<Device>(c)->SetProperty(property(argument(c, 1)), pointer<DIPROPHEADER>(argument(c, 2)))), 3);
}

// An event is 16 bytes, or 20 with a number of the program's own that version 8 added. The kit's is longer still, but it fills only what it is told.
static void bridge_IDirectInputDevice8A_GetDeviceData(Cpu *c)
{
    if (argument(c, 1) > 20) guest_stop("DirectInput events of %u bytes", argument(c, 1));
    finish(c, number(self<Device>(c)->GetDeviceData(argument(c, 1), pointer<DIDEVICEOBJECTDATA>(argument(c, 2)), pointer<DWORD>(argument(c, 3)), argument(c, 4))), 5);
}

static void bridge_IDirectInputDevice8A_SetDataFormat(Cpu *c)
{
    uint32_t in = argument(c, 1);
    if (!in || M32(in) != 24 || M32(in + 4) != 16) return finish(c, number(DIERR_INVALIDPARAM), 2);
    std::vector<DIOBJECTDATAFORMAT> objects(M32(in + 16));
    for (uint32_t i = 0, at = M32(in + 20); i < objects.size(); ++i, at += 16)
        objects[i] = {M32(at) ? pointer<GUID>(M32(at)) : nullptr, M32(at + 4), M32(at + 8), M32(at + 12)};
    const DIDATAFORMAT format = {sizeof format, sizeof(DIOBJECTDATAFORMAT), M32(in + 8), M32(in + 12), M32(in + 16), objects.data()};
    finish(c, number(self<Device>(c)->SetDataFormat(&format)), 2);
}

static void bridge_DirectInput8Create(Cpu *c)
{
    void *out = nullptr;
    const IID &iid = *pointer<IID>(argument(c, 2));
    HRESULT result = DirectInput8Create(take<HINSTANCE>(argument(c, 0)), argument(c, 1), iid, &out, com_any_object(argument(c, 4)));
    const char *type = iid == IID_IDirectInput8W ? "IDirectInput8W" : "IDirectInput8A";
    M32(argument(c, 3)) = SUCCEEDED(result) ? com_number(static_cast<IDirectInput8A *>(out), type) : 0;
    finish(c, number(result), 5);
}


static void bridge_DirectInputCreateEx(Cpu *c)
{
    void *out = nullptr;
    const IID &iid = *pointer<IID>(argument(c, 2));
    HRESULT result = DirectInputCreateEx(take<HINSTANCE>(argument(c, 0)), argument(c, 1), iid, &out, com_any_object(argument(c, 4)));
    const char *type = com_iid_type(iid);
    if (argument(c, 3)) M32(argument(c, 3)) = SUCCEEDED(result) ? com_number(static_cast<IDirectInput7A *>(out), type ? type : "IDirectInputA") : 0;
    finish(c, number(result), 5);
}

static void bridge_IDirectInput8W_FindDevice(Cpu *c)
{
    char name[MAX_PATH] = {};
    if (argument(c, 2)) WideCharToMultiByte(CP_UTF8, 0, pointer<WCHAR>(argument(c, 2)), -1, name, MAX_PATH - 1, nullptr, nullptr);
    finish(c, number(self<IDirectInput8A>(c)->FindDevice(*pointer<GUID>(argument(c, 1)), name, pointer<GUID>(argument(c, 3)))), 4);
}

// Action mapping. The program's list is 11 numbers, a GUID and a name; each action is 40 bytes with an address among them.
// The kit reads neither the names nor the identity of the list.
struct GuestActions {
    enum : uint32_t { ACTION = 40, NARROW = 328, WIDE = 588 };
    GuestActions(uint32_t at, bool wide) : at_(at)
    {
        if (!at || M32(at) != (wide ? WIDE : NARROW) || M32(at + 4) != ACTION || !M32(at + 16)) return;
        actions_.resize(M32(at + 12));
        for (size_t i = 0; i < actions_.size(); ++i) {
            uint32_t from = place(i);
            DIACTIONA &action = actions_[i];
            action = {};
            action.uAppData = M32(from), action.dwSemantic = M32(from + 4), action.dwFlags = M32(from + 8);
            std::memcpy(&action.guidInstance, &M8(from + 16), 16);
            action.dwObjID = M32(from + 32), action.dwHow = M32(from + 36);
        }
        format.dwSize = sizeof format, format.dwActionSize = sizeof(DIACTIONA), format.dwDataSize = M32(at + 8), format.dwNumActions = M32(at + 12), format.rgoAction = actions_.data();
        format.dwGenre = M32(at + 36), format.dwBufferSize = M32(at + 40), format.lAxisMin = static_cast<LONG>(M32(at + 44)), format.lAxisMax = static_cast<LONG>(M32(at + 48));
    }
    void put_back() const
    {
        for (size_t i = 0; i < actions_.size(); ++i) {
            std::memcpy(&M8(place(i) + 16), &actions_[i].guidInstance, 16);
            M32(place(i) + 32) = actions_[i].dwObjID, M32(place(i) + 36) = actions_[i].dwHow;
        }
    }
    DIACTIONFORMATA format = {}; // its size stays 0, which the kit refuses, when the program's is wrong

  private:
    uint32_t place(size_t i) const { return M32(at_ + 16) + static_cast<uint32_t>(i) * ACTION; }
    uint32_t at_;
    std::vector<DIACTIONA> actions_;
};
template <bool Wide> static void build_action_map(Cpu *c)
{
    GuestActions actions(argument(c, 1), Wide);
    HRESULT result = self<Device>(c)->BuildActionMap(&actions.format, nullptr, argument(c, 3));
    if (SUCCEEDED(result)) actions.put_back();
    finish(c, number(result), 4);
}
template <bool Wide> static void set_action_map(Cpu *c)
{
    GuestActions actions(argument(c, 1), Wide);
    finish(c, number(self<Device>(c)->SetActionMap(&actions.format, nullptr, argument(c, 3))), 4);
}
template <bool Wide> static void enumerate_by_actions(Cpu *c)
{
    GuestActions actions(argument(c, 2), Wide);
    Told told = {argument(c, 3), argument(c, 4)};
    auto pass_on = [](LPCDIDEVICEINSTANCEA found, LPDIRECTINPUTDEVICE8A device, DWORD flags, DWORD left, LPVOID context) -> BOOL {
        auto to = static_cast<const Told *>(context);
        uint32_t copy = guest_alloc(Wide ? wide_size<DIDEVICEINSTANCEA>() : static_cast<uint32_t>(sizeof *found));
        if (Wide) put_wide(*found, copy, wide_size<DIDEVICEINSTANCEA>());
        else std::memcpy(&M8(copy), found, sizeof *found);
        device->AddRef();
        const uint32_t arguments[] = {copy, com_number(device, Wide ? "IDirectInputDevice8W" : "IDirectInputDevice8A"), flags, left, to->context};
        auto result = static_cast<BOOL>(guest_callback(to->procedure, arguments, 5));
        if (device->Release() == 1) com_forget(device); // only the kit holds it now: the program did not keep it
        guest_free(copy);
        return result;
    };
    finish(c, number(self<IDirectInput8A>(c)->EnumDevicesBySemantics(nullptr, &actions.format, told.procedure ? +pass_on : nullptr, &told, argument(c, 5))), 6);
}
// What the kit does not do: pictures of devices, a window to change what the buttons do, and orders of a driver's own.
template <uint32_t Arguments> static void unsupported_method(Cpu *c) { finish(c, number(DIERR_UNSUPPORTED), Arguments); }

#define UNKNOWN(I) {#I "::QueryInterface", com_query}, {#I "::AddRef", com_addref}, {#I "::Release", com_release}
#define UNSUPPORTED(I, name, arguments) {#I "::" #name, unsupported_method<arguments>}
// The wide interface's method is the same as the other's.
#define SHARED(I, name) {#I "W::" #name, automatic_method<I##A, &I##A::name>}
#define SHARED_OWN(I, name) {#I "W::" #name, bridge_##I##A_##name}
// The methods of each interface must be here in their order: this is what its table is made from.
BRIDGE_TABLE(guest_bridge_input) {
    UNKNOWN(IDirectInputA), METHOD(IDirectInputA, CreateDevice), {"IDirectInputA::EnumDevices", enumerate_devices<IDirectInputA>},
    METHOD(IDirectInputA, GetDeviceStatus), METHOD(IDirectInputA, RunControlPanel), METHOD(IDirectInputA, Initialize),

    UNKNOWN(IDirectInput7A), METHOD(IDirectInput7A, CreateDevice), {"IDirectInput7A::EnumDevices", enumerate_devices<IDirectInput7A>},
    METHOD(IDirectInput7A, GetDeviceStatus), METHOD(IDirectInput7A, RunControlPanel), METHOD(IDirectInput7A, Initialize),
    METHOD(IDirectInput7A, FindDevice), OWN_METHOD(IDirectInput7A, CreateDeviceEx),

    UNKNOWN(IDirectInput8A), METHOD(IDirectInput8A, CreateDevice), {"IDirectInput8A::EnumDevices", enumerate_devices<IDirectInput8A>},
    METHOD(IDirectInput8A, GetDeviceStatus), METHOD(IDirectInput8A, RunControlPanel), METHOD(IDirectInput8A, Initialize),
    METHOD(IDirectInput8A, FindDevice), {"IDirectInput8A::EnumDevicesBySemantics", enumerate_by_actions<false>}, UNSUPPORTED(IDirectInput8A, ConfigureDevices, 5),

    UNKNOWN(IDirectInput8W), OWN_METHOD(IDirectInput8W, CreateDevice), {"IDirectInput8W::EnumDevices", enumerate_devices<IDirectInput8A, true>},
    SHARED(IDirectInput8, GetDeviceStatus), SHARED(IDirectInput8, RunControlPanel), SHARED(IDirectInput8, Initialize),
    OWN_METHOD(IDirectInput8W, FindDevice), {"IDirectInput8W::EnumDevicesBySemantics", enumerate_by_actions<true>}, UNSUPPORTED(IDirectInput8W, ConfigureDevices, 5),

    UNKNOWN(IDirectInputDevice8A), METHOD(IDirectInputDevice8A, GetCapabilities), {"IDirectInputDevice8A::EnumObjects", enumerate_objects<false>},
    OWN_METHOD(IDirectInputDevice8A, GetProperty), OWN_METHOD(IDirectInputDevice8A, SetProperty), METHOD(IDirectInputDevice8A, Acquire),
    METHOD(IDirectInputDevice8A, Unacquire), {"IDirectInputDevice8A::GetDeviceState", automatic_method<Device, &Device::GetDeviceState, 1 << 1>},
    OWN_METHOD(IDirectInputDevice8A, GetDeviceData), OWN_METHOD(IDirectInputDevice8A, SetDataFormat), METHOD(IDirectInputDevice8A, SetEventNotification),
    METHOD(IDirectInputDevice8A, SetCooperativeLevel), METHOD(IDirectInputDevice8A, GetObjectInfo), METHOD(IDirectInputDevice8A, GetDeviceInfo),
    METHOD(IDirectInputDevice8A, RunControlPanel), METHOD(IDirectInputDevice8A, Initialize), OWN_METHOD(IDirectInputDevice8A, CreateEffect),
    {"IDirectInputDevice8A::EnumEffects", enumerate_effects<false>}, OWN_METHOD(IDirectInputDevice8A, GetEffectInfo), METHOD(IDirectInputDevice8A, GetForceFeedbackState),
    METHOD(IDirectInputDevice8A, SendForceFeedbackCommand), OWN_METHOD(IDirectInputDevice8A, EnumCreatedEffectObjects), UNSUPPORTED(IDirectInputDevice8A, Escape, 2),
    METHOD(IDirectInputDevice8A, Poll), UNSUPPORTED(IDirectInputDevice8A, SendDeviceData, 5), {"IDirectInputDevice8A::EnumEffectsInFile", effects_in_file<false>},
    {"IDirectInputDevice8A::WriteEffectToFile", effects_to_file<false>}, {"IDirectInputDevice8A::BuildActionMap", build_action_map<false>}, {"IDirectInputDevice8A::SetActionMap", set_action_map<false>},
    UNSUPPORTED(IDirectInputDevice8A, GetImageInfo, 2),

    UNKNOWN(IDirectInputDevice8W), SHARED(IDirectInputDevice8, GetCapabilities), {"IDirectInputDevice8W::EnumObjects", enumerate_objects<true>},
    SHARED_OWN(IDirectInputDevice8, GetProperty), SHARED_OWN(IDirectInputDevice8, SetProperty), SHARED(IDirectInputDevice8, Acquire),
    SHARED(IDirectInputDevice8, Unacquire), {"IDirectInputDevice8W::GetDeviceState", automatic_method<Device, &Device::GetDeviceState, 1 << 1>},
    SHARED_OWN(IDirectInputDevice8, GetDeviceData), SHARED_OWN(IDirectInputDevice8, SetDataFormat), SHARED(IDirectInputDevice8, SetEventNotification),
    SHARED(IDirectInputDevice8, SetCooperativeLevel), {"IDirectInputDevice8W::GetObjectInfo", wide_object_info}, {"IDirectInputDevice8W::GetDeviceInfo", wide_device_info},
    SHARED(IDirectInputDevice8, RunControlPanel), SHARED(IDirectInputDevice8, Initialize), SHARED_OWN(IDirectInputDevice8, CreateEffect),
    {"IDirectInputDevice8W::EnumEffects", enumerate_effects<true>}, {"IDirectInputDevice8W::GetEffectInfo", wide_effect_info}, SHARED(IDirectInputDevice8, GetForceFeedbackState),
    SHARED(IDirectInputDevice8, SendForceFeedbackCommand), SHARED_OWN(IDirectInputDevice8, EnumCreatedEffectObjects), UNSUPPORTED(IDirectInputDevice8W, Escape, 2),
    SHARED(IDirectInputDevice8, Poll), UNSUPPORTED(IDirectInputDevice8W, SendDeviceData, 5), {"IDirectInputDevice8W::EnumEffectsInFile", effects_in_file<true>},
    {"IDirectInputDevice8W::WriteEffectToFile", effects_to_file<true>}, {"IDirectInputDevice8W::BuildActionMap", build_action_map<true>}, {"IDirectInputDevice8W::SetActionMap", set_action_map<true>},
    UNSUPPORTED(IDirectInputDevice8W, GetImageInfo, 2),

    UNKNOWN(IDirectInputEffect), METHOD(IDirectInputEffect, Initialize), METHOD(IDirectInputEffect, GetEffectGuid),
    OWN_METHOD(IDirectInputEffect, GetParameters), OWN_METHOD(IDirectInputEffect, SetParameters), METHOD(IDirectInputEffect, Start), METHOD(IDirectInputEffect, Stop),
    METHOD(IDirectInputEffect, GetEffectStatus), METHOD(IDirectInputEffect, Download), METHOD(IDirectInputEffect, Unload), UNSUPPORTED(IDirectInputEffect, Escape, 2),

    CALL(DirectInputCreateA), OWN(DirectInputCreateEx), OWN(DirectInput8Create), {"DINPUT8#1", bridge_DirectInput8Create}, {nullptr, nullptr},
};
