// D3DX's frames for 64-bit programs. Frames and their calls are as the kit has them; what the program itself writes for them (ID3DXAllocateHierarchy
// and the like) has no IUnknown, so it is called from here.
#ifndef CONVERT_D3DX_FRAMES64_H
#define CONVERT_D3DX_FRAMES64_H

#include "bridge64_d3d9.h"

namespace d3dx_frames64 {

template <class T> uint64_t word(T value)
{
    if constexpr (std::is_pointer_v<T>) return reinterpret_cast<uint64_t>(value);
    else return static_cast<uint64_t>(value);
}
template <class... A> HRESULT ask(const void *object, int slot, A... arguments)
{
    const uint64_t words[] = {word(object), word(arguments)...};
    return static_cast<HRESULT>(guest_callback64((*static_cast<const uint64_t *const *>(object))[slot], words, 1 + static_cast<int>(sizeof...(A))).whole);
}
template <class I> I *shown(I *object) { return com_seen(object), object; }

struct Memory final : ID3DXAllocateHierarchy {
    const void *at;
    explicit Memory(const void *at) : at(at) {}
    ID3DXAllocateHierarchy *get() { return at ? this : nullptr; }
    HRESULT STDMETHODCALLTYPE CreateFrame(LPCSTR name, LPD3DXFRAME *frame) override { return ask(at, 0, name, frame); }
    HRESULT STDMETHODCALLTYPE CreateMeshContainer(LPCSTR name, const D3DXMESHDATA *data, const D3DXMATERIAL *materials, const D3DXEFFECTINSTANCE *effects, DWORD count, const DWORD *adjacency,
                                                  LPD3DXSKININFO skin, LPD3DXMESHCONTAINER *container) override
    {
        return shown(data->pMesh), ask(at, 1, name, data, materials, effects, count, adjacency, shown(skin), container);
    }
    HRESULT STDMETHODCALLTYPE DestroyFrame(LPD3DXFRAME frame) override { return ask(at, 2, frame); }
    HRESULT STDMETHODCALLTYPE DestroyMeshContainer(LPD3DXMESHCONTAINER container) override { return ask(at, 3, container); }
};
struct Loader final : ID3DXLoadUserData {
    const void *at;
    explicit Loader(const void *at) : at(at) {}
    ID3DXLoadUserData *get() { return at ? this : nullptr; }
    HRESULT STDMETHODCALLTYPE LoadTopLevelData(LPD3DXFILEDATA object) override { return ask(at, 0, shown(object)); }
    HRESULT STDMETHODCALLTYPE LoadFrameChildData(LPD3DXFRAME frame, LPD3DXFILEDATA object) override { return ask(at, 1, frame, shown(object)); }
    HRESULT STDMETHODCALLTYPE LoadMeshChildData(LPD3DXMESHCONTAINER container, LPD3DXFILEDATA object) override { return ask(at, 2, container, shown(object)); }
};
struct Saver final : ID3DXSaveUserData {
    const void *at;
    explicit Saver(const void *at) : at(at) {}
    ID3DXSaveUserData *get() { return at ? this : nullptr; }
    HRESULT STDMETHODCALLTYPE AddFrameChildData(const D3DXFRAME *frame, LPD3DXFILESAVEOBJECT save, LPD3DXFILESAVEDATA object) override { return ask(at, 0, frame, shown(save), shown(object)); }
    HRESULT STDMETHODCALLTYPE AddMeshChildData(const D3DXMESHCONTAINER *container, LPD3DXFILESAVEOBJECT save, LPD3DXFILESAVEDATA object) override
    {
        return ask(at, 1, container, shown(save), shown(object));
    }
    HRESULT STDMETHODCALLTYPE AddTopLevelDataObjectsPre(LPD3DXFILESAVEOBJECT save) override { return ask(at, 2, shown(save)); }
    HRESULT STDMETHODCALLTYPE AddTopLevelDataObjectsPost(LPD3DXFILESAVEOBJECT save) override { return ask(at, 3, shown(save)); }
    HRESULT STDMETHODCALLTYPE RegisterTemplates(LPD3DXFILE file) override { return ask(at, 4, shown(file)); }
    HRESULT STDMETHODCALLTYPE SaveTemplates(LPD3DXFILESAVEOBJECT save) override { return ask(at, 5, shown(save)); }
};
struct Handler final : ID3DXAnimationCallbackHandler {
    const void *at;
    explicit Handler(const void *at) : at(at) {}
    ID3DXAnimationCallbackHandler *get() { return at ? this : nullptr; }
    HRESULT STDMETHODCALLTYPE HandleCallback(UINT track, LPVOID data) override { return ask(at, 0, track, data); }
};

// The program's objects come as numbers here, so that nothing takes them for the kit's.
template <auto Load, class... First> HRESULT load(First... first, DWORD options, IDirect3DDevice9 *device, uint64_t memory, uint64_t loader, D3DXFRAME **root, ID3DXAnimationController **controller)
{
    Memory own(reinterpret_cast<const void *>(memory));
    Loader user(reinterpret_cast<const void *>(loader));
    const HRESULT hr = Load(first..., options, device, own.get(), user.get(), root, controller);
    // The program gets these sets as ID3DXAnimationSet, and may know without asking that they are the kind with keys.
    ID3DXAnimationSet *set = nullptr;
    ID3DXKeyframedAnimationSet *keyed = nullptr;
    if (hr < 0 || !controller || !*controller || (*controller)->GetAnimationSet(0, &set) < 0) return hr;
    if (set->QueryInterface(IID_ID3DXKeyframedAnimationSet, reinterpret_cast<void **>(&keyed)) >= 0) com_seen(keyed), keyed->Release();
    return set->Release(), hr;
}
template <auto Save, class C> HRESULT save(const C *file, DWORD format, const D3DXFRAME *root, ID3DXAnimationController *controller, uint64_t saver)
{
    Saver user(reinterpret_cast<const void *>(saver));
    return Save(file, format, root, controller, user.get());
}
inline HRESULT destroy(D3DXFRAME *root, uint64_t memory)
{
    Memory own(reinterpret_cast<const void *>(memory));
    return D3DXFrameDestroy(root, own.get());
}

inline HRESULT advance_time(ID3DXAnimationController *controller, double delta, ID3DXAnimationCallbackHandler *program)
{
    Handler handler(program);
    return controller->AdvanceTime(delta, handler.get());
}

} // namespace d3dx_frames64

#endif
