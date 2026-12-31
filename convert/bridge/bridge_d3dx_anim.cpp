// D3DX's animations and hierarchies of frames for 32-bit programs. Frames lie in the program's memory as it made them, with its own pointers:
// kit/src/d3dx/frames.h reads them so. What the program itself writes (ID3DXAllocateHierarchy and the like) has no IUnknown.
#include "bridge_d3d9.h"
#include "com_guest.h"
#include "../../kit/include_d3d9/d3dx9.h"
#include "../../kit/include_d3d9/d3dx9types.h"

#include <initializer_list>
#include <vector>

SAME_LAYOUT(D3DXVECTOR3, 12);
SAME_LAYOUT(D3DXQUATERNION, 16);
SAME_LAYOUT(D3DXMATRIX, 64);
SAME_LAYOUT(D3DXKEY_VECTOR3, 16);
SAME_LAYOUT(D3DXKEY_QUATERNION, 20);
SAME_LAYOUT(D3DXTRACK_DESC, 32);
SAME_LAYOUT(D3DXEVENT_DESC, 40);
SAME_LAYOUT(double, 8);
COM_INTERFACE(ID3DXBuffer)
COM_INTERFACE(ID3DXAnimationSet)
COM_INTERFACE(ID3DXKeyframedAnimationSet)
COM_INTERFACE(ID3DXCompressedAnimationSet)
COM_INTERFACE(ID3DXAnimationController)

namespace {

template <class I> I *object_of(uint32_t number) { return static_cast<I *>(com_object(number)); }
template <class I> I *self(Cpu *c) { return object_of<I>(argument(c, 0)); }
void *memory_at(uint32_t address) { return address ? pointer<void>(address) : nullptr; }
uint32_t address_of(const void *place) { return place ? guest_address(place) : 0; }
uint32_t number(IUnknown *object, const char *type) { return object ? com_number(object, type) : 0; }
uint32_t code(HRESULT hr) { return static_cast<uint32_t>(hr); }

// -- What the program writes --------------------------------------------------------------------------------------------------

HRESULT ask(uint32_t object, uint32_t slot, std::initializer_list<uint32_t> arguments)
{
    uint32_t result = 0;
    return com_guest_call(object, slot, arguments.begin(), static_cast<int>(arguments.size()), &result) ? static_cast<HRESULT>(result) : E_FAIL;
}
struct GuestText { // for the length of a call
    uint32_t address;
    explicit GuestText(const char *text) : address(text ? guest_copy(text, std::strlen(text) + 1) : 0) {}
    ~GuestText() { if (address) guest_free(address); }
    GuestText(const GuestText &) = delete;
    GuestText &operator=(const GuestText &) = delete;
};
struct GuestWords {
    uint32_t address;
    explicit GuestWords(std::initializer_list<uint32_t> words) : address(guest_copy(words.begin(), words.size() * 4)) {}
    ~GuestWords() { if (address) guest_free(address); }
    GuestWords(const GuestWords &) = delete;
    GuestWords &operator=(const GuestWords &) = delete;
};

struct Memory final : ID3DXAllocateHierarchy {
    uint32_t at;
    explicit Memory(uint32_t at) : at(at) {}
    ID3DXAllocateHierarchy *get() { return at ? this : nullptr; }
    HRESULT STDMETHODCALLTYPE CreateFrame(LPCSTR name, LPD3DXFRAME *frame) override
    {
        const GuestText text(name);
        const GuestWords out({0});
        const HRESULT hr = ask(at, 0, {text.address, out.address});
        return *frame = static_cast<LPD3DXFRAME>(memory_at(M32(out.address))), hr;
    }
    HRESULT STDMETHODCALLTYPE CreateMeshContainer(LPCSTR name, const D3DXMESHDATA *data, const D3DXMATERIAL *materials, const D3DXEFFECTINSTANCE *effects, DWORD count, const DWORD *adjacency,
                                                  LPD3DXSKININFO skin, LPD3DXMESHCONTAINER *container) override
    {
        const GuestText text(name);
        const GuestWords out({0}), mesh({static_cast<uint32_t>(data->Type), number(data->pMesh, "ID3DXMesh")});
        const uint32_t skinned = number(skin, "ID3DXSkinInfo");
        const HRESULT hr = ask(at, 1, {text.address, mesh.address, address_of(materials), address_of(effects), count, address_of(adjacency), skinned, out.address});
        return *container = static_cast<LPD3DXMESHCONTAINER>(memory_at(M32(out.address))), hr;
    }
    HRESULT STDMETHODCALLTYPE DestroyFrame(LPD3DXFRAME frame) override { return ask(at, 2, {address_of(frame)}); }
    HRESULT STDMETHODCALLTYPE DestroyMeshContainer(LPD3DXMESHCONTAINER container) override { return ask(at, 3, {address_of(container)}); }
};
struct Loader final : ID3DXLoadUserData {
    uint32_t at;
    explicit Loader(uint32_t at) : at(at) {}
    ID3DXLoadUserData *get() { return at ? this : nullptr; }
    HRESULT STDMETHODCALLTYPE LoadTopLevelData(LPD3DXFILEDATA object) override { return ask(at, 0, {number(object, "ID3DXFileData")}); }
    HRESULT STDMETHODCALLTYPE LoadFrameChildData(LPD3DXFRAME frame, LPD3DXFILEDATA object) override { return ask(at, 1, {address_of(frame), number(object, "ID3DXFileData")}); }
    HRESULT STDMETHODCALLTYPE LoadMeshChildData(LPD3DXMESHCONTAINER container, LPD3DXFILEDATA object) override { return ask(at, 2, {address_of(container), number(object, "ID3DXFileData")}); }
};
struct Saver final : ID3DXSaveUserData {
    uint32_t at;
    explicit Saver(uint32_t at) : at(at) {}
    ID3DXSaveUserData *get() { return at ? this : nullptr; }
    static uint32_t file(LPD3DXFILESAVEOBJECT save) { return number(save, "ID3DXFileSaveObject"); }
    HRESULT STDMETHODCALLTYPE AddFrameChildData(const D3DXFRAME *frame, LPD3DXFILESAVEOBJECT save, LPD3DXFILESAVEDATA object) override
    {
        return ask(at, 0, {address_of(frame), file(save), number(object, "ID3DXFileSaveData")});
    }
    HRESULT STDMETHODCALLTYPE AddMeshChildData(const D3DXMESHCONTAINER *container, LPD3DXFILESAVEOBJECT save, LPD3DXFILESAVEDATA object) override
    {
        return ask(at, 1, {address_of(container), file(save), number(object, "ID3DXFileSaveData")});
    }
    HRESULT STDMETHODCALLTYPE AddTopLevelDataObjectsPre(LPD3DXFILESAVEOBJECT save) override { return ask(at, 2, {file(save)}); }
    HRESULT STDMETHODCALLTYPE AddTopLevelDataObjectsPost(LPD3DXFILESAVEOBJECT save) override { return ask(at, 3, {file(save)}); }
    HRESULT STDMETHODCALLTYPE RegisterTemplates(LPD3DXFILE api) override { return ask(at, 4, {number(api, "ID3DXFile")}); }
    HRESULT STDMETHODCALLTYPE SaveTemplates(LPD3DXFILESAVEOBJECT save) override { return ask(at, 5, {file(save)}); }
};
struct Handler final : ID3DXAnimationCallbackHandler {
    uint32_t at;
    explicit Handler(uint32_t at) : at(at) {}
    ID3DXAnimationCallbackHandler *get() { return at ? this : nullptr; }
    HRESULT STDMETHODCALLTYPE HandleCallback(UINT track, LPVOID data) override { return ask(at, 0, {track, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(data))}); }
};

// -- Frames -------------------------------------------------------------------------------------------------------------------

template <class Load> void load(Cpu *c, size_t first, Load call) // from `first`: options, device, memory, loader, root, controller
{
    Memory memory(argument(c, first + 2));
    Loader loader(argument(c, first + 3));
    const uint32_t root_at = argument(c, first + 4), controller_at = argument(c, first + 5);
    D3DXFRAME *root = nullptr;
    ID3DXAnimationController *controller = nullptr;
    const HRESULT hr = call(argument(c, first), object_of<IDirect3DDevice9>(argument(c, first + 1)), memory.get(), loader.get(), root_at ? &root : nullptr, controller_at ? &controller : nullptr);
    if (root_at) M32(root_at) = address_of(root);
    if (controller_at) M32(controller_at) = number(controller, "ID3DXAnimationController");
    finish(c, code(hr), first + 6);
}
void bridge_D3DXLoadMeshHierarchyFromXA(Cpu *c) { load(c, 1, [&](auto... rest) { return D3DXLoadMeshHierarchyFromXA(pointer<const char>(argument(c, 0)), rest...); }); }
void bridge_D3DXLoadMeshHierarchyFromXW(Cpu *c) { load(c, 1, [&](auto... rest) { return D3DXLoadMeshHierarchyFromXW(pointer<const WCHAR>(argument(c, 0)), rest...); }); }
void bridge_D3DXLoadMeshHierarchyFromXInMemory(Cpu *c) { load(c, 2, [&](auto... rest) { return D3DXLoadMeshHierarchyFromXInMemory(memory_at(argument(c, 0)), argument(c, 1), rest...); }); }
template <class C, auto Save> void save(Cpu *c) // (file, format, root, controller, saver)
{
    Saver saver(argument(c, 4));
    finish(c, code(Save(pointer<const C>(argument(c, 0)), argument(c, 1), static_cast<const D3DXFRAME *>(memory_at(argument(c, 2))), object_of<ID3DXAnimationController>(argument(c, 3)), saver.get())), 5);
}
D3DXFRAME *frame_at(Cpu *c, size_t i) { return static_cast<D3DXFRAME *>(memory_at(argument(c, i))); }
void bridge_D3DXFrameDestroy(Cpu *c)
{
    Memory memory(argument(c, 1));
    finish(c, code(D3DXFrameDestroy(frame_at(c, 0), memory.get())), 2);
}
void bridge_D3DXFrameAppendChild(Cpu *c) { finish(c, code(D3DXFrameAppendChild(frame_at(c, 0), frame_at(c, 1))), 2); }
void bridge_D3DXFrameFind(Cpu *c) { finish(c, address_of(D3DXFrameFind(frame_at(c, 0), pointer<const char>(argument(c, 1)))), 2); }
void bridge_D3DXFrameRegisterNamedMatrices(Cpu *c) { finish(c, code(D3DXFrameRegisterNamedMatrices(frame_at(c, 0), object_of<ID3DXAnimationController>(argument(c, 1)))), 2); }
void bridge_D3DXFrameNumNamedMatrices(Cpu *c) { finish(c, D3DXFrameNumNamedMatrices(frame_at(c, 0)), 1); }
void bridge_D3DXFrameCalculateBoundingSphere(Cpu *c)
{
    finish(c, code(D3DXFrameCalculateBoundingSphere(frame_at(c, 0), pointer<D3DXVECTOR3>(argument(c, 1)), pointer<float>(argument(c, 2)))), 3);
}

// -- Animation sets -----------------------------------------------------------------------------------------------------------

double double_at(Cpu *c, size_t word)
{
    const uint32_t words[] = {argument(c, word), argument(c, word + 1)};
    double value;
    return std::memcpy(&value, words, sizeof value), value;
}
// The data of callbacks is a number of the program's that nobody here looks at.
std::vector<D3DXKEY_CALLBACK> callbacks_at(uint32_t address, uint32_t count)
{
    std::vector<D3DXKEY_CALLBACK> keys(address ? count : 0);
    for (size_t i = 0; i < keys.size(); ++i) {
        const auto at = address + static_cast<uint32_t>(i) * 8;
        std::memcpy(&keys[i].Time, &M8(at), 4), keys[i].pCallbackData = reinterpret_cast<void *>(static_cast<uintptr_t>(M32(at + 4)));
    }
    return keys;
}
void put_callback(uint32_t at, const D3DXKEY_CALLBACK &key) { std::memcpy(&M8(at), &key.Time, 4), M32(at + 4) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(key.pCallbackData)); }

void bridge_D3DXCreateKeyframedAnimationSet(Cpu *c) // (name, double ticks, playback, animations, callbacks, keys, out)
{
    const uint32_t count = argument(c, 5), out = argument(c, 7);
    const std::vector<D3DXKEY_CALLBACK> keys = callbacks_at(argument(c, 6), count);
    ID3DXKeyframedAnimationSet *set = nullptr;
    const HRESULT hr = D3DXCreateKeyframedAnimationSet(pointer<const char>(argument(c, 0)), double_at(c, 1), static_cast<D3DXPLAYBACK_TYPE>(argument(c, 3)), argument(c, 4), count,
                                                       keys.empty() ? nullptr : keys.data(), out ? &set : nullptr);
    if (out) M32(out) = number(set, "ID3DXKeyframedAnimationSet");
    finish(c, code(hr), 8);
}
void bridge_D3DXCreateCompressedAnimationSet(Cpu *c) // (name, double ticks, playback, data, callbacks, keys, out)
{
    const uint32_t count = argument(c, 5), out = argument(c, 7);
    const std::vector<D3DXKEY_CALLBACK> keys = callbacks_at(argument(c, 6), count);
    ID3DXCompressedAnimationSet *set = nullptr;
    const HRESULT hr = D3DXCreateCompressedAnimationSet(pointer<const char>(argument(c, 0)), double_at(c, 1), static_cast<D3DXPLAYBACK_TYPE>(argument(c, 3)),
                                                        object_of<ID3DXBuffer>(argument(c, 4)), count, keys.empty() ? nullptr : keys.data(), out ? &set : nullptr);
    if (out) M32(out) = number(set, "ID3DXCompressedAnimationSet");
    finish(c, code(hr), 8);
}
template <class I> void periodic_position(Cpu *c)
{
    const double at = self<I>(c)->GetPeriodicPosition(double_at(c, 1));
    c->top = (c->top - 1) & 7, c->st[c->top] = at, finish(c, 0, 3);
}
template <class I> void get_srt(Cpu *c)
{
    finish(c, code(self<I>(c)->GetSRT(double_at(c, 1), argument(c, 3), pointer<D3DXVECTOR3>(argument(c, 4)), pointer<D3DXQUATERNION>(argument(c, 5)), pointer<D3DXVECTOR3>(argument(c, 6)))), 7);
}
template <class I> void get_callback(Cpu *c)
{
    void *data = nullptr;
    const HRESULT hr = self<I>(c)->GetCallback(double_at(c, 1), argument(c, 3), pointer<double>(argument(c, 4)), &data);
    if (SUCCEEDED(hr) && argument(c, 5)) M32(argument(c, 5)) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(data));
    finish(c, code(hr), 6);
}
template <class I> void callback_keys(Cpu *c)
{
    I *set = self<I>(c);
    std::vector<D3DXKEY_CALLBACK> keys(set->GetNumCallbackKeys() + 1);
    const HRESULT hr = argument(c, 1) ? set->GetCallbackKeys(keys.data()) : D3DERR_INVALIDCALL;
    for (uint32_t i = 0; SUCCEEDED(hr) && i + 1 < keys.size(); ++i) put_callback(argument(c, 1) + i * 8, keys[i]);
    finish(c, code(hr), 2);
}
void callback_key(Cpu *c)
{
    D3DXKEY_CALLBACK key = {};
    const HRESULT hr = self<ID3DXKeyframedAnimationSet>(c)->GetCallbackKey(argument(c, 1), argument(c, 2) ? &key : nullptr);
    if (SUCCEEDED(hr)) put_callback(argument(c, 2), key);
    finish(c, code(hr), 3);
}
void set_callback_key(Cpu *c)
{
    std::vector<D3DXKEY_CALLBACK> key = callbacks_at(argument(c, 2), 1);
    finish(c, code(self<ID3DXKeyframedAnimationSet>(c)->SetCallbackKey(argument(c, 1), key.empty() ? nullptr : key.data())), 3);
}
void compress(Cpu *c) // (set, flags, lossiness, hierarchy, out)
{
    const uint32_t loss = argument(c, 2), out = argument(c, 4);
    float lossiness;
    std::memcpy(&lossiness, &loss, sizeof lossiness);
    ID3DXBuffer *data = nullptr;
    const HRESULT hr = self<ID3DXKeyframedAnimationSet>(c)->Compress(argument(c, 1), lossiness, frame_at(c, 3), out ? &data : nullptr);
    if (out) M32(out) = number(data, "ID3DXBuffer");
    finish(c, code(hr), 5);
}

// -- The controller -----------------------------------------------------------------------------------------------------------

using Controller = ID3DXAnimationController;
void advance_time(Cpu *c)
{
    Handler handler(argument(c, 3));
    finish(c, code(self<Controller>(c)->AdvanceTime(double_at(c, 1), handler.get())), 4);
}
void track_position(Cpu *c) { finish(c, code(self<Controller>(c)->SetTrackPosition(argument(c, 1), double_at(c, 2))), 4); }
template <auto Key> void key_track(Cpu *c) // (controller, track, value, double start, double duration, transition)
{
    const uint32_t bits = argument(c, 2);
    float value;
    std::memcpy(&value, &bits, sizeof value);
    finish(c, (self<Controller>(c)->*Key)(argument(c, 1), value, double_at(c, 3), double_at(c, 5), static_cast<D3DXTRANSITION_TYPE>(argument(c, 7))), 8);
}
void key_position(Cpu *c) { finish(c, self<Controller>(c)->KeyTrackPosition(argument(c, 1), double_at(c, 2), double_at(c, 4)), 6); }
void key_enable(Cpu *c) { finish(c, self<Controller>(c)->KeyTrackEnable(argument(c, 1), static_cast<BOOL>(argument(c, 2)), double_at(c, 3)), 5); }
void key_blend(Cpu *c)
{
    const uint32_t bits = argument(c, 1);
    float value;
    std::memcpy(&value, &bits, sizeof value);
    finish(c, self<Controller>(c)->KeyPriorityBlend(value, double_at(c, 2), double_at(c, 4), static_cast<D3DXTRANSITION_TYPE>(argument(c, 6))), 7);
}

} // namespace

#define UNKNOWN(I) {#I "::QueryInterface", com_query}, {#I "::AddRef", com_addref}, {#I "::Release", com_release}
#define SET(I) UNKNOWN(I), METHOD(I, GetName), METHOD(I, GetPeriod), {#I "::GetPeriodicPosition", periodic_position<I>}, METHOD(I, GetNumAnimations), METHOD(I, GetAnimationNameByIndex), \
    METHOD(I, GetAnimationIndexByName), {#I "::GetSRT", get_srt<I>}, {#I "::GetCallback", get_callback<I>}
#define CONTROLLER(name) METHOD(ID3DXAnimationController, name)
#define KEYED(name) METHOD(ID3DXKeyframedAnimationSet, name)

BRIDGE_TABLE(guest_bridge_d3dx_anim) {
    OWN(D3DXLoadMeshHierarchyFromXA), OWN(D3DXLoadMeshHierarchyFromXW), OWN(D3DXLoadMeshHierarchyFromXInMemory), {"D3DXSaveMeshHierarchyToFileA", save<char, D3DXSaveMeshHierarchyToFileA>},
    {"D3DXSaveMeshHierarchyToFileW", save<WCHAR, D3DXSaveMeshHierarchyToFileW>}, OWN(D3DXFrameDestroy), OWN(D3DXFrameAppendChild), OWN(D3DXFrameFind), OWN(D3DXFrameRegisterNamedMatrices),
    OWN(D3DXFrameNumNamedMatrices), OWN(D3DXFrameCalculateBoundingSphere), OWN(D3DXCreateKeyframedAnimationSet), OWN(D3DXCreateCompressedAnimationSet), CALL(D3DXCreateAnimationController),

    SET(ID3DXAnimationSet),
    SET(ID3DXKeyframedAnimationSet), KEYED(GetPlaybackType), KEYED(GetSourceTicksPerSecond), KEYED(GetNumScaleKeys), KEYED(GetScaleKeys), KEYED(GetScaleKey), KEYED(SetScaleKey),
    KEYED(GetNumRotationKeys), KEYED(GetRotationKeys), KEYED(GetRotationKey), KEYED(SetRotationKey), KEYED(GetNumTranslationKeys), KEYED(GetTranslationKeys), KEYED(GetTranslationKey),
    KEYED(SetTranslationKey), KEYED(GetNumCallbackKeys), {"ID3DXKeyframedAnimationSet::GetCallbackKeys", callback_keys<ID3DXKeyframedAnimationSet>},
    {"ID3DXKeyframedAnimationSet::GetCallbackKey", callback_key}, {"ID3DXKeyframedAnimationSet::SetCallbackKey", set_callback_key}, KEYED(UnregisterScaleKey), KEYED(UnregisterRotationKey),
    KEYED(UnregisterTranslationKey), KEYED(RegisterAnimationSRTKeys), {"ID3DXKeyframedAnimationSet::Compress", compress}, KEYED(UnregisterAnimation),
    SET(ID3DXCompressedAnimationSet), METHOD(ID3DXCompressedAnimationSet, GetPlaybackType), METHOD(ID3DXCompressedAnimationSet, GetSourceTicksPerSecond),
    METHOD(ID3DXCompressedAnimationSet, GetCompressedData), METHOD(ID3DXCompressedAnimationSet, GetNumCallbackKeys),
    {"ID3DXCompressedAnimationSet::GetCallbackKeys", callback_keys<ID3DXCompressedAnimationSet>},

    UNKNOWN(ID3DXAnimationController), CONTROLLER(GetMaxNumAnimationOutputs), CONTROLLER(GetMaxNumAnimationSets), CONTROLLER(GetMaxNumTracks), CONTROLLER(GetMaxNumEvents),
    CONTROLLER(RegisterAnimationOutput), CONTROLLER(RegisterAnimationSet), CONTROLLER(UnregisterAnimationSet), CONTROLLER(GetNumAnimationSets), CONTROLLER(GetAnimationSet),
    CONTROLLER(GetAnimationSetByName), {"ID3DXAnimationController::AdvanceTime", advance_time}, CONTROLLER(ResetTime), CONTROLLER(GetTime), CONTROLLER(SetTrackAnimationSet),
    CONTROLLER(GetTrackAnimationSet), CONTROLLER(SetTrackPriority), CONTROLLER(SetTrackSpeed), CONTROLLER(SetTrackWeight), {"ID3DXAnimationController::SetTrackPosition", track_position},
    CONTROLLER(SetTrackEnable), CONTROLLER(SetTrackDesc), CONTROLLER(GetTrackDesc), CONTROLLER(SetPriorityBlend), CONTROLLER(GetPriorityBlend),
    {"ID3DXAnimationController::KeyTrackSpeed", key_track<&Controller::KeyTrackSpeed>}, {"ID3DXAnimationController::KeyTrackWeight", key_track<&Controller::KeyTrackWeight>},
    {"ID3DXAnimationController::KeyTrackPosition", key_position}, {"ID3DXAnimationController::KeyTrackEnable", key_enable}, {"ID3DXAnimationController::KeyPriorityBlend", key_blend},
    CONTROLLER(UnkeyEvent), CONTROLLER(UnkeyAllTrackEvents), CONTROLLER(UnkeyAllPriorityBlends), CONTROLLER(GetCurrentTrackEvent), CONTROLLER(GetCurrentPriorityBlend),
    CONTROLLER(GetUpcomingTrackEvent), CONTROLLER(GetUpcomingPriorityBlend), CONTROLLER(ValidateEvent), CONTROLLER(GetEventDesc), CONTROLLER(CloneAnimationController),
    {nullptr, nullptr},
};
