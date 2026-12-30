// Direct3D 9 resources, shaders and locks for converted games. A lock on memory the program cannot reach lends it some it
// can, and copies that back on unlock.
#include "bridge_private_data.h"
#include "bridge_d3d9.h"
#include "../../kit/src/d3dx/surface_dc.h"

#include <map>

namespace {

struct LockState { uint32_t guest = 0, size = 0; void *host = nullptr; }; // no host: the program uses the memory itself
std::map<std::pair<void *, uint32_t>, LockState> locks;

uint32_t subresource(uint32_t a, uint32_t b = 0) { return (a << 16) | (b & 0xffffu); }

bool lend_lock(void *object, uint32_t key, void *host, uint32_t size)
{
    if (!host) return false;
    if (in_guest(host)) return locks[{object, key}] = {guest_address(host), size, nullptr}, true;
    if (!size) size = 16;
    uint32_t guest = guest_alloc(size);
    if (!guest) return false;
    std::memcpy(&M8(guest), host, size);
    locks[{object, key}] = {guest, size, host};
    return true;
}

bool give_back(void *object, uint32_t key, LockState *state)
{
    auto found = locks.find({object, key});
    if (found == locks.end()) return false;
    *state = found->second;
    /* Bink and some other players write through locks they asked for as read-only, so always copy back. */
    if (state->host) {
        std::memcpy(state->host, &M8(state->guest), state->size);
        guest_free(state->guest);
    }
    locks.erase(found);
    return true;
}

void bridge_IDirect3DTexture9_LockRect(Cpu *c)
{
    auto *texture = static_cast<IDirect3DTexture9 *>(d3d9_object(argument(c, 0)));
    uint32_t level = argument(c, 1), out = argument(c, 2), rect_at = argument(c, 3), flags = argument(c, 4);
    D3DSURFACE_DESC desc = {};
    D3DLOCKED_RECT host = {};
    const RECT *rect = rect_at ? pointer<const RECT>(rect_at) : nullptr;
    HRESULT hr = texture->GetLevelDesc(level, &desc);
    if (SUCCEEDED(hr)) hr = texture->LockRect(level, &host, rect, flags);
    if (SUCCEEDED(hr) && out) {
        uint32_t size = d3d9_lock_size(desc, host.Pitch, rect);
        if (lend_lock(texture, subresource(level), host.pBits, size)) {
            M32(out) = host.Pitch, M32(out + 4) = locks[{texture, subresource(level)}].guest;
        } else {
            texture->UnlockRect(level);
            hr = E_OUTOFMEMORY;
        }
    }
    if (FAILED(hr) && out) M32(out) = 0, M32(out + 4) = 0;
    finish_method(c, static_cast<uint32_t>(hr), 4);
}
void bridge_IDirect3DTexture9_UnlockRect(Cpu *c)
{
    auto *texture = static_cast<IDirect3DTexture9 *>(d3d9_object(argument(c, 0)));
    LockState state;
    if (give_back(texture, subresource(argument(c, 1)), &state)) {
        HRESULT hr = texture->UnlockRect(argument(c, 1));
        return finish_method(c, static_cast<uint32_t>(hr), 1);
    }
    finish_method(c, static_cast<uint32_t>(texture->UnlockRect(argument(c, 1))), 1);
}
void bridge_IDirect3DCubeTexture9_LockRect(Cpu *c)
{
    auto *texture = static_cast<IDirect3DCubeTexture9 *>(d3d9_object(argument(c, 0)));
    uint32_t face = argument(c, 1), level = argument(c, 2), out = argument(c, 3), rect_at = argument(c, 4), flags = argument(c, 5);
    D3DSURFACE_DESC desc = {};
    D3DLOCKED_RECT host = {};
    const RECT *rect = rect_at ? pointer<const RECT>(rect_at) : nullptr;
    HRESULT hr = texture->GetLevelDesc(level, &desc);
    if (SUCCEEDED(hr)) hr = texture->LockRect(static_cast<D3DCUBEMAP_FACES>(face), level, &host, rect, flags);
    uint32_t key = subresource(face, level);
    if (SUCCEEDED(hr) && out) {
        uint32_t size = d3d9_lock_size(desc, host.Pitch, rect);
        if (lend_lock(texture, key, host.pBits, size)) {
            M32(out) = host.Pitch, M32(out + 4) = locks[{texture, key}].guest;
        } else {
            texture->UnlockRect(static_cast<D3DCUBEMAP_FACES>(face), level);
            hr = E_OUTOFMEMORY;
        }
    }
    if (FAILED(hr) && out) M32(out) = 0, M32(out + 4) = 0;
    finish_method(c, static_cast<uint32_t>(hr), 5);
}
void bridge_IDirect3DCubeTexture9_UnlockRect(Cpu *c)
{
    auto *texture = static_cast<IDirect3DCubeTexture9 *>(d3d9_object(argument(c, 0)));
    uint32_t face = argument(c, 1), level = argument(c, 2);
    LockState state;
    give_back(texture, subresource(face, level), &state);
    HRESULT hr = texture->UnlockRect(static_cast<D3DCUBEMAP_FACES>(face), level);
    finish_method(c, static_cast<uint32_t>(hr), 2);
}
void bridge_IDirect3DSurface9_LockRect(Cpu *c)
{
    auto *surface = static_cast<IDirect3DSurface9 *>(d3d9_object(argument(c, 0)));
    uint32_t out = argument(c, 1), rect_at = argument(c, 2), flags = argument(c, 3);
    D3DSURFACE_DESC desc = {};
    D3DLOCKED_RECT host = {};
    const RECT *rect = rect_at ? pointer<const RECT>(rect_at) : nullptr;
    HRESULT hr = surface->GetDesc(&desc);
    if (SUCCEEDED(hr)) hr = surface->LockRect(&host, rect, flags);
    if (SUCCEEDED(hr) && out) {
        uint32_t size = d3d9_lock_size(desc, host.Pitch, rect);
        if (lend_lock(surface, 0, host.pBits, size)) {
            M32(out) = host.Pitch, M32(out + 4) = locks[{surface, 0}].guest;
        } else {
            surface->UnlockRect();
            hr = E_OUTOFMEMORY;
        }
    }
    if (FAILED(hr) && out) M32(out) = 0, M32(out + 4) = 0;
    finish_method(c, static_cast<uint32_t>(hr), 3);
}
void bridge_IDirect3DSurface9_UnlockRect(Cpu *c)
{
    auto *surface = static_cast<IDirect3DSurface9 *>(d3d9_object(argument(c, 0)));
    LockState state;
    give_back(surface, 0, &state);
    finish_method(c, static_cast<uint32_t>(surface->UnlockRect()), 0);
}
void bridge_IDirect3DVertexBuffer9_Lock(Cpu *c)
{
    auto *buffer = static_cast<IDirect3DVertexBuffer9 *>(d3d9_object(argument(c, 0)));
    uint32_t offset = argument(c, 1), size = argument(c, 2), out = argument(c, 3), flags = argument(c, 4);
    void *host = nullptr;
    HRESULT hr = buffer->Lock(offset, size, out ? &host : nullptr, flags);
    if (SUCCEEDED(hr) && out) {
        D3DVERTEXBUFFER_DESC desc = {};
        buffer->GetDesc(&desc);
        uint32_t length = size ? size : (desc.Size > offset ? desc.Size - offset : 0);
        if (lend_lock(buffer, 0, host, length)) M32(out) = locks[{buffer, 0}].guest;
        else { buffer->Unlock(); hr = E_OUTOFMEMORY; }
    }
    if (FAILED(hr) && out) M32(out) = 0;
    finish_method(c, static_cast<uint32_t>(hr), 4);
}
void bridge_IDirect3DVertexBuffer9_Unlock(Cpu *c)
{
    auto *buffer = static_cast<IDirect3DVertexBuffer9 *>(d3d9_object(argument(c, 0)));
    LockState state;
    give_back(buffer, 0, &state);
    finish_method(c, static_cast<uint32_t>(buffer->Unlock()), 0);
}
void bridge_IDirect3DIndexBuffer9_Lock(Cpu *c)
{
    auto *buffer = static_cast<IDirect3DIndexBuffer9 *>(d3d9_object(argument(c, 0)));
    uint32_t offset = argument(c, 1), size = argument(c, 2), out = argument(c, 3), flags = argument(c, 4);
    void *host = nullptr;
    HRESULT hr = buffer->Lock(offset, size, out ? &host : nullptr, flags);
    if (SUCCEEDED(hr) && out) {
        D3DINDEXBUFFER_DESC desc = {};
        buffer->GetDesc(&desc);
        uint32_t length = size ? size : (desc.Size > offset ? desc.Size - offset : 0);
        if (lend_lock(buffer, 0, host, length)) M32(out) = locks[{buffer, 0}].guest;
        else { buffer->Unlock(); hr = E_OUTOFMEMORY; }
    }
    if (FAILED(hr) && out) M32(out) = 0;
    finish_method(c, static_cast<uint32_t>(hr), 4);
}
void bridge_IDirect3DIndexBuffer9_Unlock(Cpu *c)
{
    auto *buffer = static_cast<IDirect3DIndexBuffer9 *>(d3d9_object(argument(c, 0)));
    LockState state;
    give_back(buffer, 0, &state);
    finish_method(c, static_cast<uint32_t>(buffer->Unlock()), 0);
}
void bridge_IDirect3DSurface9_GetContainer(Cpu *c)
{
    auto *surface = static_cast<IDirect3DSurface9 *>(d3d9_object(argument(c, 0)));
    const GUID &iid = argument(c, 1) ? *pointer<GUID>(argument(c, 1)) : *pointer<GUID>(0);
    uint32_t out = argument(c, 2);
    void *object = nullptr;
    HRESULT hr = surface->GetContainer(iid, out ? &object : nullptr);
    const char *type = com_iid_type(iid);
    if (out) M32(out) = SUCCEEDED(hr) && object && type ? com_number(static_cast<IUnknown *>(object), type) : 0;
    finish_method(c, static_cast<uint32_t>(hr), 2);
}
void bridge_IDirect3DVolume9_GetContainer(Cpu *c)
{
    auto *volume = static_cast<IDirect3DVolume9 *>(d3d9_object(argument(c, 0)));
    const GUID &iid = argument(c, 1) ? *pointer<GUID>(argument(c, 1)) : *pointer<GUID>(0);
    uint32_t out = argument(c, 2);
    void *object = nullptr;
    HRESULT hr = volume->GetContainer(iid, out ? &object : nullptr);
    const char *type = com_iid_type(iid);
    if (out) M32(out) = SUCCEEDED(hr) && object && type ? com_number(static_cast<IUnknown *>(object), type) : 0;
    finish_method(c, static_cast<uint32_t>(hr), 2);
}
void bridge_IDirect3DSurface9_GetDC(Cpu *c)
{
    HDC dc = nullptr;
    const uint32_t out = argument(c, 1);
    const HRESULT hr = kit_surface_get_dc(static_cast<IDirect3DSurface9 *>(d3d9_object(argument(c, 0))), out ? &dc : nullptr);
    if (out) M32(out) = number_of(dc);
    finish_method(c, static_cast<uint32_t>(hr), 1);
}
void bridge_IDirect3DSurface9_ReleaseDC(Cpu *c)
{
    finish_method(c, static_cast<uint32_t>(kit_surface_release_dc(static_cast<IDirect3DSurface9 *>(d3d9_object(argument(c, 0))), static_cast<HDC>(object_of(argument(c, 1))))), 1);
}
uint32_t lock_box_size(const D3DVOLUME_DESC &desc, int row_pitch, int slice_pitch, const D3DBOX *box)
{
    uint32_t rows = box ? box->Bottom - box->Top : desc.Height;
    uint32_t slices = box ? box->Back - box->Front : desc.Depth;
    bool compressed = desc.Format == D3DFMT_DXT1 || desc.Format == D3DFMT_DXT2 || desc.Format == D3DFMT_DXT3 ||
                      desc.Format == D3DFMT_DXT4 || desc.Format == D3DFMT_DXT5;
    if (compressed) rows = (rows + 3) / 4;
    uint32_t rp = row_pitch < 0 ? static_cast<uint32_t>(-row_pitch) : static_cast<uint32_t>(row_pitch);
    uint32_t sp = slice_pitch < 0 ? static_cast<uint32_t>(-slice_pitch) : static_cast<uint32_t>(slice_pitch);
    if (!rows || !slices) return 0;
    uint64_t size = sp ? uint64_t(sp) * (slices - 1) + uint64_t(rp) * rows : uint64_t(rp) * rows;
    return size > 0x7fffffffu ? 0 : static_cast<uint32_t>(size);
}
void write_locked_box(uint32_t out, const D3DLOCKED_BOX &host, uint32_t guest)
{
    if (!out) return;
    M32(out) = static_cast<uint32_t>(host.RowPitch);
    M32(out + 4) = static_cast<uint32_t>(host.SlicePitch);
    M32(out + 8) = guest;
}
void bridge_IDirect3DVolume9_LockBox(Cpu *c)
{
    auto *volume = static_cast<IDirect3DVolume9 *>(d3d9_object(argument(c, 0)));
    uint32_t out = argument(c, 1), box_at = argument(c, 2), flags = argument(c, 3);
    const D3DBOX *box = box_at ? pointer<const D3DBOX>(box_at) : nullptr;
    D3DVOLUME_DESC desc = {};
    D3DLOCKED_BOX host = {};
    HRESULT hr = volume->GetDesc(&desc);
    if (SUCCEEDED(hr)) hr = volume->LockBox(&host, box, flags);
    if (SUCCEEDED(hr) && out) {
        uint32_t size = lock_box_size(desc, host.RowPitch, host.SlicePitch, box);
        if (size && lend_lock(volume, 0, host.pBits, size)) write_locked_box(out, host, locks[{volume, 0}].guest);
        else { volume->UnlockBox(); hr = E_OUTOFMEMORY; if (out) M32(out) = 0, M32(out + 4) = 0, M32(out + 8) = 0; }
    } else if (out) {
        M32(out) = 0, M32(out + 4) = 0, M32(out + 8) = 0;
    }
    finish_method(c, static_cast<uint32_t>(hr), 3);
}
void bridge_IDirect3DVolume9_UnlockBox(Cpu *c)
{
    auto *volume = static_cast<IDirect3DVolume9 *>(d3d9_object(argument(c, 0)));
    LockState state;
    give_back(volume, 0, &state);
    finish_method(c, static_cast<uint32_t>(volume->UnlockBox()), 0);
}
void bridge_IDirect3DVolumeTexture9_LockBox(Cpu *c)
{
    auto *texture = static_cast<IDirect3DVolumeTexture9 *>(d3d9_object(argument(c, 0)));
    uint32_t level = argument(c, 1), out = argument(c, 2), box_at = argument(c, 3), flags = argument(c, 4);
    const D3DBOX *box = box_at ? pointer<const D3DBOX>(box_at) : nullptr;
    D3DVOLUME_DESC desc = {};
    D3DLOCKED_BOX host = {};
    HRESULT hr = texture->GetLevelDesc(level, &desc);
    if (SUCCEEDED(hr)) hr = texture->LockBox(level, &host, box, flags);
    uint32_t key = subresource(level);
    if (SUCCEEDED(hr) && out) {
        uint32_t size = lock_box_size(desc, host.RowPitch, host.SlicePitch, box);
        if (size && lend_lock(texture, key, host.pBits, size)) write_locked_box(out, host, locks[{texture, key}].guest);
        else { texture->UnlockBox(level); hr = E_OUTOFMEMORY; if (out) M32(out) = 0, M32(out + 4) = 0, M32(out + 8) = 0; }
    } else if (out) {
        M32(out) = 0, M32(out + 4) = 0, M32(out + 8) = 0;
    }
    finish_method(c, static_cast<uint32_t>(hr), 4);
}
void bridge_IDirect3DVolumeTexture9_UnlockBox(Cpu *c)
{
    auto *texture = static_cast<IDirect3DVolumeTexture9 *>(d3d9_object(argument(c, 0)));
    LockState state;
    give_back(texture, subresource(argument(c, 1)), &state);
    finish_method(c, static_cast<uint32_t>(texture->UnlockBox(argument(c, 1))), 1);
}

} // namespace

BRIDGE_TABLE(guest_bridge_d3d9_resources) {
    // IDirect3DResource9
    { "IDirect3DResource9::QueryInterface", com_query },
    { "IDirect3DResource9::AddRef", com_addref },
    { "IDirect3DResource9::Release", com_release },
    { "IDirect3DResource9::GetDevice", method<3, HRESULT, Out<Name_IDirect3DDevice9>> },
    { "IDirect3DResource9::SetPrivateData", set_private_data_9<4> },
    { "IDirect3DResource9::GetPrivateData", get_private_data_9<5> },
    { "IDirect3DResource9::FreePrivateData", method<6, HRESULT, GuidRef> },
    { "IDirect3DResource9::SetPriority", method<7, DWORD, DWORD> },
    { "IDirect3DResource9::GetPriority", method<8, DWORD> },
    { "IDirect3DResource9::PreLoad", method<9, void> },
    { "IDirect3DResource9::GetType", method<10, D3DRESOURCETYPE> },
    // IDirect3DVertexDeclaration9
    { "IDirect3DVertexDeclaration9::QueryInterface", com_query },
    { "IDirect3DVertexDeclaration9::AddRef", com_addref },
    { "IDirect3DVertexDeclaration9::Release", com_release },
    { "IDirect3DVertexDeclaration9::GetDevice", method<3, HRESULT, Out<Name_IDirect3DDevice9>> },
    { "IDirect3DVertexDeclaration9::GetDeclaration", method<4, HRESULT, Place, Place> },
    // IDirect3DVertexShader9
    { "IDirect3DVertexShader9::QueryInterface", com_query },
    { "IDirect3DVertexShader9::AddRef", com_addref },
    { "IDirect3DVertexShader9::Release", com_release },
    { "IDirect3DVertexShader9::GetDevice", method<3, HRESULT, Out<Name_IDirect3DDevice9>> },
    { "IDirect3DVertexShader9::GetFunction", method<4, HRESULT, Place, Place> },
    // IDirect3DPixelShader9
    { "IDirect3DPixelShader9::QueryInterface", com_query },
    { "IDirect3DPixelShader9::AddRef", com_addref },
    { "IDirect3DPixelShader9::Release", com_release },
    { "IDirect3DPixelShader9::GetDevice", method<3, HRESULT, Out<Name_IDirect3DDevice9>> },
    { "IDirect3DPixelShader9::GetFunction", method<4, HRESULT, Place, Place> },
    // IDirect3DBaseTexture9
    { "IDirect3DBaseTexture9::QueryInterface", com_query },
    { "IDirect3DBaseTexture9::AddRef", com_addref },
    { "IDirect3DBaseTexture9::Release", com_release },
    { "IDirect3DBaseTexture9::GetDevice", method<3, HRESULT, Out<Name_IDirect3DDevice9>> },
    { "IDirect3DBaseTexture9::SetPrivateData", set_private_data_9<4> },
    { "IDirect3DBaseTexture9::GetPrivateData", get_private_data_9<5> },
    { "IDirect3DBaseTexture9::FreePrivateData", method<6, HRESULT, GuidRef> },
    { "IDirect3DBaseTexture9::SetPriority", method<7, DWORD, DWORD> },
    { "IDirect3DBaseTexture9::GetPriority", method<8, DWORD> },
    { "IDirect3DBaseTexture9::PreLoad", method<9, void> },
    { "IDirect3DBaseTexture9::GetType", method<10, D3DRESOURCETYPE> },
    { "IDirect3DBaseTexture9::SetLOD", method<11, DWORD, DWORD> },
    { "IDirect3DBaseTexture9::GetLOD", method<12, DWORD> },
    { "IDirect3DBaseTexture9::GetLevelCount", method<13, DWORD> },
    { "IDirect3DBaseTexture9::SetAutoGenFilterType", method<14, HRESULT, D3DTEXTUREFILTERTYPE> },
    { "IDirect3DBaseTexture9::GetAutoGenFilterType", method<15, D3DTEXTUREFILTERTYPE> },
    { "IDirect3DBaseTexture9::GenerateMipSubLevels", method<16, void> },
    // IDirect3DTexture9
    { "IDirect3DTexture9::QueryInterface", com_query },
    { "IDirect3DTexture9::AddRef", com_addref },
    { "IDirect3DTexture9::Release", com_release },
    { "IDirect3DTexture9::GetDevice", method<3, HRESULT, Out<Name_IDirect3DDevice9>> },
    { "IDirect3DTexture9::SetPrivateData", set_private_data_9<4> },
    { "IDirect3DTexture9::GetPrivateData", get_private_data_9<5> },
    { "IDirect3DTexture9::FreePrivateData", method<6, HRESULT, GuidRef> },
    { "IDirect3DTexture9::SetPriority", method<7, DWORD, DWORD> },
    { "IDirect3DTexture9::GetPriority", method<8, DWORD> },
    { "IDirect3DTexture9::PreLoad", method<9, void> },
    { "IDirect3DTexture9::GetType", method<10, D3DRESOURCETYPE> },
    { "IDirect3DTexture9::SetLOD", method<11, DWORD, DWORD> },
    { "IDirect3DTexture9::GetLOD", method<12, DWORD> },
    { "IDirect3DTexture9::GetLevelCount", method<13, DWORD> },
    { "IDirect3DTexture9::SetAutoGenFilterType", method<14, HRESULT, D3DTEXTUREFILTERTYPE> },
    { "IDirect3DTexture9::GetAutoGenFilterType", method<15, D3DTEXTUREFILTERTYPE> },
    { "IDirect3DTexture9::GenerateMipSubLevels", method<16, void> },
    { "IDirect3DTexture9::GetLevelDesc", method<17, HRESULT, UINT, Place> },
    { "IDirect3DTexture9::GetSurfaceLevel", method<18, HRESULT, UINT, Out<Name_IDirect3DSurface9>> },
    { "IDirect3DTexture9::LockRect", bridge_IDirect3DTexture9_LockRect },
    { "IDirect3DTexture9::UnlockRect", bridge_IDirect3DTexture9_UnlockRect },
    { "IDirect3DTexture9::AddDirtyRect", method<21, HRESULT, Place> },
    // IDirect3DVolumeTexture9
    { "IDirect3DVolumeTexture9::QueryInterface", com_query },
    { "IDirect3DVolumeTexture9::AddRef", com_addref },
    { "IDirect3DVolumeTexture9::Release", com_release },
    { "IDirect3DVolumeTexture9::GetDevice", method<3, HRESULT, Out<Name_IDirect3DDevice9>> },
    { "IDirect3DVolumeTexture9::SetPrivateData", set_private_data_9<4> },
    { "IDirect3DVolumeTexture9::GetPrivateData", get_private_data_9<5> },
    { "IDirect3DVolumeTexture9::FreePrivateData", method<6, HRESULT, GuidRef> },
    { "IDirect3DVolumeTexture9::SetPriority", method<7, DWORD, DWORD> },
    { "IDirect3DVolumeTexture9::GetPriority", method<8, DWORD> },
    { "IDirect3DVolumeTexture9::PreLoad", method<9, void> },
    { "IDirect3DVolumeTexture9::GetType", method<10, D3DRESOURCETYPE> },
    { "IDirect3DVolumeTexture9::SetLOD", method<11, DWORD, DWORD> },
    { "IDirect3DVolumeTexture9::GetLOD", method<12, DWORD> },
    { "IDirect3DVolumeTexture9::GetLevelCount", method<13, DWORD> },
    { "IDirect3DVolumeTexture9::SetAutoGenFilterType", method<14, HRESULT, D3DTEXTUREFILTERTYPE> },
    { "IDirect3DVolumeTexture9::GetAutoGenFilterType", method<15, D3DTEXTUREFILTERTYPE> },
    { "IDirect3DVolumeTexture9::GenerateMipSubLevels", method<16, void> },
    { "IDirect3DVolumeTexture9::GetLevelDesc", method<17, HRESULT, UINT, Place> },
    { "IDirect3DVolumeTexture9::GetVolumeLevel", method<18, HRESULT, UINT, Out<Name_IDirect3DVolume9>> },
    { "IDirect3DVolumeTexture9::LockBox", bridge_IDirect3DVolumeTexture9_LockBox },
    { "IDirect3DVolumeTexture9::UnlockBox", bridge_IDirect3DVolumeTexture9_UnlockBox },
    { "IDirect3DVolumeTexture9::AddDirtyBox", method<21, HRESULT, Place> },
    // IDirect3DCubeTexture9
    { "IDirect3DCubeTexture9::QueryInterface", com_query },
    { "IDirect3DCubeTexture9::AddRef", com_addref },
    { "IDirect3DCubeTexture9::Release", com_release },
    { "IDirect3DCubeTexture9::GetDevice", method<3, HRESULT, Out<Name_IDirect3DDevice9>> },
    { "IDirect3DCubeTexture9::SetPrivateData", set_private_data_9<4> },
    { "IDirect3DCubeTexture9::GetPrivateData", get_private_data_9<5> },
    { "IDirect3DCubeTexture9::FreePrivateData", method<6, HRESULT, GuidRef> },
    { "IDirect3DCubeTexture9::SetPriority", method<7, DWORD, DWORD> },
    { "IDirect3DCubeTexture9::GetPriority", method<8, DWORD> },
    { "IDirect3DCubeTexture9::PreLoad", method<9, void> },
    { "IDirect3DCubeTexture9::GetType", method<10, D3DRESOURCETYPE> },
    { "IDirect3DCubeTexture9::SetLOD", method<11, DWORD, DWORD> },
    { "IDirect3DCubeTexture9::GetLOD", method<12, DWORD> },
    { "IDirect3DCubeTexture9::GetLevelCount", method<13, DWORD> },
    { "IDirect3DCubeTexture9::SetAutoGenFilterType", method<14, HRESULT, D3DTEXTUREFILTERTYPE> },
    { "IDirect3DCubeTexture9::GetAutoGenFilterType", method<15, D3DTEXTUREFILTERTYPE> },
    { "IDirect3DCubeTexture9::GenerateMipSubLevels", method<16, void> },
    { "IDirect3DCubeTexture9::GetLevelDesc", method<17, HRESULT, UINT, Place> },
    { "IDirect3DCubeTexture9::GetCubeMapSurface", method<18, HRESULT, D3DCUBEMAP_FACES, UINT, Out<Name_IDirect3DSurface9>> },
    { "IDirect3DCubeTexture9::LockRect", bridge_IDirect3DCubeTexture9_LockRect },
    { "IDirect3DCubeTexture9::UnlockRect", bridge_IDirect3DCubeTexture9_UnlockRect },
    { "IDirect3DCubeTexture9::AddDirtyRect", method<21, HRESULT, D3DCUBEMAP_FACES, Place> },
    // IDirect3DVertexBuffer9
    { "IDirect3DVertexBuffer9::QueryInterface", com_query },
    { "IDirect3DVertexBuffer9::AddRef", com_addref },
    { "IDirect3DVertexBuffer9::Release", com_release },
    { "IDirect3DVertexBuffer9::GetDevice", method<3, HRESULT, Out<Name_IDirect3DDevice9>> },
    { "IDirect3DVertexBuffer9::SetPrivateData", set_private_data_9<4> },
    { "IDirect3DVertexBuffer9::GetPrivateData", get_private_data_9<5> },
    { "IDirect3DVertexBuffer9::FreePrivateData", method<6, HRESULT, GuidRef> },
    { "IDirect3DVertexBuffer9::SetPriority", method<7, DWORD, DWORD> },
    { "IDirect3DVertexBuffer9::GetPriority", method<8, DWORD> },
    { "IDirect3DVertexBuffer9::PreLoad", method<9, void> },
    { "IDirect3DVertexBuffer9::GetType", method<10, D3DRESOURCETYPE> },
    { "IDirect3DVertexBuffer9::Lock", bridge_IDirect3DVertexBuffer9_Lock },
    { "IDirect3DVertexBuffer9::Unlock", bridge_IDirect3DVertexBuffer9_Unlock },
    { "IDirect3DVertexBuffer9::GetDesc", method<13, HRESULT, Place> },
    // IDirect3DIndexBuffer9
    { "IDirect3DIndexBuffer9::QueryInterface", com_query },
    { "IDirect3DIndexBuffer9::AddRef", com_addref },
    { "IDirect3DIndexBuffer9::Release", com_release },
    { "IDirect3DIndexBuffer9::GetDevice", method<3, HRESULT, Out<Name_IDirect3DDevice9>> },
    { "IDirect3DIndexBuffer9::SetPrivateData", set_private_data_9<4> },
    { "IDirect3DIndexBuffer9::GetPrivateData", get_private_data_9<5> },
    { "IDirect3DIndexBuffer9::FreePrivateData", method<6, HRESULT, GuidRef> },
    { "IDirect3DIndexBuffer9::SetPriority", method<7, DWORD, DWORD> },
    { "IDirect3DIndexBuffer9::GetPriority", method<8, DWORD> },
    { "IDirect3DIndexBuffer9::PreLoad", method<9, void> },
    { "IDirect3DIndexBuffer9::GetType", method<10, D3DRESOURCETYPE> },
    { "IDirect3DIndexBuffer9::Lock", bridge_IDirect3DIndexBuffer9_Lock },
    { "IDirect3DIndexBuffer9::Unlock", bridge_IDirect3DIndexBuffer9_Unlock },
    { "IDirect3DIndexBuffer9::GetDesc", method<13, HRESULT, Place> },
    // IDirect3DSurface9
    { "IDirect3DSurface9::QueryInterface", com_query },
    { "IDirect3DSurface9::AddRef", com_addref },
    { "IDirect3DSurface9::Release", com_release },
    { "IDirect3DSurface9::GetDevice", method<3, HRESULT, Out<Name_IDirect3DDevice9>> },
    { "IDirect3DSurface9::SetPrivateData", set_private_data_9<4> },
    { "IDirect3DSurface9::GetPrivateData", get_private_data_9<5> },
    { "IDirect3DSurface9::FreePrivateData", method<6, HRESULT, GuidRef> },
    { "IDirect3DSurface9::SetPriority", method<7, DWORD, DWORD> },
    { "IDirect3DSurface9::GetPriority", method<8, DWORD> },
    { "IDirect3DSurface9::PreLoad", method<9, void> },
    { "IDirect3DSurface9::GetType", method<10, D3DRESOURCETYPE> },
    { "IDirect3DSurface9::GetContainer", bridge_IDirect3DSurface9_GetContainer },
    { "IDirect3DSurface9::GetDesc", method<12, HRESULT, Place> },
    { "IDirect3DSurface9::LockRect", bridge_IDirect3DSurface9_LockRect },
    { "IDirect3DSurface9::UnlockRect", bridge_IDirect3DSurface9_UnlockRect },
    { "IDirect3DSurface9::GetDC", bridge_IDirect3DSurface9_GetDC },
    { "IDirect3DSurface9::ReleaseDC", bridge_IDirect3DSurface9_ReleaseDC },
    // IDirect3DVolume9
    { "IDirect3DVolume9::QueryInterface", com_query },
    { "IDirect3DVolume9::AddRef", com_addref },
    { "IDirect3DVolume9::Release", com_release },
    { "IDirect3DVolume9::GetDevice", method<3, HRESULT, Out<Name_IDirect3DDevice9>> },
    { "IDirect3DVolume9::SetPrivateData", set_private_data_9<4> },
    { "IDirect3DVolume9::GetPrivateData", get_private_data_9<5> },
    { "IDirect3DVolume9::FreePrivateData", method<6, HRESULT, GuidRef> },
    { "IDirect3DVolume9::GetContainer", bridge_IDirect3DVolume9_GetContainer },
    { "IDirect3DVolume9::GetDesc", method<8, HRESULT, Place> },
    { "IDirect3DVolume9::LockBox", bridge_IDirect3DVolume9_LockBox },
    { "IDirect3DVolume9::UnlockBox", bridge_IDirect3DVolume9_UnlockBox },
    // IDirect3DQuery9
    { "IDirect3DQuery9::QueryInterface", com_query },
    { "IDirect3DQuery9::AddRef", com_addref },
    { "IDirect3DQuery9::Release", com_release },
    { "IDirect3DQuery9::GetDevice", method<3, HRESULT, Out<Name_IDirect3DDevice9>> },
    { "IDirect3DQuery9::GetType", method<4, D3DQUERYTYPE> },
    { "IDirect3DQuery9::GetDataSize", method<5, DWORD> },
    { "IDirect3DQuery9::Issue", method<6, HRESULT, DWORD> },
    { "IDirect3DQuery9::GetData", method<7, HRESULT, Place, DWORD, DWORD> },
    {nullptr, nullptr},
};
