// Direct3D 8 resources for converted games. A lock lends the program memory it can reach, and copies it back on unlock.
#include "bridge_d3d8.h"

#include <map>
#include <vector>

namespace {

struct Loan {
    uint32_t guest;
    BYTE *host;
    uint32_t row, pitch, rows, slice, slices; // row: the bytes of each row that the lock is for
    uint32_t size() const { return slice * (slices - 1) + pitch * (rows - 1) + row; }
};
// By object, and by face and level for textures. Only buffers can be locked more than once at a time.
std::map<std::pair<IUnknown *, uint32_t>, std::vector<Loan>> loans;
std::map<IUnknown *, uint32_t> buffer_locks; // how many each buffer has: what was lent is given back at the last unlock

template <class Copy> void each_row(const Loan &loan, Copy copy)
{
    for (uint32_t z = 0; z < loan.slices; ++z)
        for (uint32_t y = 0; y < loan.rows; ++y) {
            uint32_t at = z * loan.slice + y * loan.pitch;
            copy(&M8(loan.guest + at), loan.host + at, loan.row);
        }
}

// The program's address for the locked memory, or 0 when there is none left. The rows are whole in it, even at the end.
uint32_t lend(IUnknown *object, uint32_t part, Loan loan)
{
    if (uint64_t(loan.slice) * loan.slices > 0x7fffffffu) return 0;
    loan.guest = guest_alloc(loan.slice * loan.slices);
    if (!loan.guest) return 0;
    each_row(loan, [](BYTE *guest, BYTE *host, uint32_t size) { memcpy(guest, host, size); });
    loans[{object, part}].push_back(loan);
    return loan.guest;
}

// Some programs write through locks they asked for as read-only, so what was lent is always copied back.
void take_back(IUnknown *object, uint32_t part)
{
    auto found = loans.find({object, part});
    if (found == loans.end()) return;
    for (const Loan &loan : found->second) {
        each_row(loan, [](BYTE *guest, BYTE *host, uint32_t size) { memcpy(host, guest, size); });
        guest_free(loan.guest);
    }
    loans.erase(found);
}

// An object that goes away while locked takes its loans with it: the next one may get its address.
void release(Cpu *c)
{
    IUnknown *object = com_object(argument(c, 0));
    com_release(c);
    if (c->eax) return;
    for (auto it = loans.lower_bound({object, 0}); it != loans.end() && it->first.first == object; it = loans.erase(it))
        for (const Loan &loan : it->second) guest_free(loan.guest);
    buffer_locks.erase(object);
}

bool in_blocks(D3DFORMAT format) { return format == D3DFMT_DXT1 || format == D3DFMT_DXT2 || format == D3DFMT_DXT3 || format == D3DFMT_DXT4 || format == D3DFMT_DXT5; }

uint32_t row_bytes(D3DFORMAT format, uint32_t width, uint32_t pitch)
{
    uint32_t bytes = pitch;
    if (in_blocks(format)) bytes = (width + 3) / 4 * (format == D3DFMT_DXT1 ? 8 : 16);
    else switch (format) {
        case D3DFMT_A8R8G8B8: case D3DFMT_X8R8G8B8: case D3DFMT_A2B10G10R10: case D3DFMT_G16R16: case D3DFMT_X8L8V8U8: case D3DFMT_Q8W8V8U8:
        case D3DFMT_V16U16: case D3DFMT_W11V11U10: case D3DFMT_A2W10V10U10: case D3DFMT_D32: case D3DFMT_D24S8: case D3DFMT_D24X8: case D3DFMT_D24X4S4:
            bytes = width * 4; break;
        case D3DFMT_R8G8B8: bytes = width * 3; break;
        case D3DFMT_R5G6B5: case D3DFMT_X1R5G5B5: case D3DFMT_A1R5G5B5: case D3DFMT_A4R4G4B4: case D3DFMT_X4R4G4B4: case D3DFMT_A8R3G3B2: case D3DFMT_A8P8:
        case D3DFMT_A8L8: case D3DFMT_V8U8: case D3DFMT_L6V5U5: case D3DFMT_D16_LOCKABLE: case D3DFMT_D16: case D3DFMT_D15S1:
            bytes = width * 2; break;
        case D3DFMT_UYVY: case D3DFMT_YUY2: bytes = (width + 1) / 2 * 4; break;
        case D3DFMT_R3G3B2: case D3DFMT_A8: case D3DFMT_P8: case D3DFMT_L8: case D3DFMT_A4L4: bytes = width; break;
        default: break;
    }
    return bytes < pitch ? bytes : pitch;
}
uint32_t rows_of(D3DFORMAT format, uint32_t height) { return in_blocks(format) ? (height + 3) / 4 : height; }

// lock and unlock are the object's own, for the level or face that part stands for.
template <class Lock, class Unlock> HRESULT lock_rect(IUnknown *object, uint32_t part, const D3DSURFACE_DESC &desc, uint32_t out, uint32_t rect_at, Lock lock, Unlock unlock)
{
    D3DLOCKED_RECT host = {};
    const RECT *rect = d3d8_place<RECT>(rect_at);
    HRESULT result = lock(out ? &host : nullptr, rect);
    if (!out) return result;
    M32(out) = 0, M32(out + 4) = 0;
    if (FAILED(result)) return result;
    uint32_t pitch = static_cast<uint32_t>(host.Pitch), rows = rows_of(desc.Format, rect ? static_cast<uint32_t>(rect->bottom - rect->top) : desc.Height);
    uint32_t row = rect ? row_bytes(desc.Format, static_cast<uint32_t>(rect->right - rect->left), pitch) : pitch;
    uint32_t guest = lend(object, part, {0, static_cast<BYTE *>(host.pBits), row, pitch, rows, pitch * rows, 1});
    if (!guest) return unlock(), E_OUTOFMEMORY;
    M32(out) = pitch, M32(out + 4) = guest;
    return result;
}
template <class Lock, class Unlock> HRESULT lock_box(IUnknown *object, uint32_t part, const D3DVOLUME_DESC &desc, uint32_t out, uint32_t box_at, Lock lock, Unlock unlock)
{
    D3DLOCKED_BOX host = {};
    const D3DBOX *box = d3d8_place<D3DBOX>(box_at);
    HRESULT result = lock(out ? &host : nullptr, box);
    if (!out) return result;
    M32(out) = 0, M32(out + 4) = 0, M32(out + 8) = 0;
    if (FAILED(result)) return result;
    uint32_t pitch = static_cast<uint32_t>(host.RowPitch), slice = static_cast<uint32_t>(host.SlicePitch);
    uint32_t row = box ? row_bytes(desc.Format, box->Right - box->Left, pitch) : pitch;
    uint32_t guest = lend(object, part, {0, static_cast<BYTE *>(host.pBits), row, pitch, rows_of(desc.Format, box ? box->Bottom - box->Top : desc.Height), slice,
                                         box ? box->Back - box->Front : desc.Depth});
    if (!guest) return unlock(), E_OUTOFMEMORY;
    M32(out) = pitch, M32(out + 4) = slice, M32(out + 8) = guest;
    return result;
}

void Surface_LockRect(Cpu *c)
{
    auto *surface = d3d8_this<IDirect3DSurface8>(c);
    D3DSURFACE_DESC desc = {};
    surface->GetDesc(&desc);
    HRESULT result = lock_rect(surface, 0, desc, argument(c, 1), argument(c, 2),
        [&](D3DLOCKED_RECT *host, const RECT *rect) { return surface->LockRect(host, rect, argument(c, 3)); }, [&] { surface->UnlockRect(); });
    finish_method(c, static_cast<uint32_t>(result), 3);
}
void Surface_UnlockRect(Cpu *c)
{
    auto *surface = d3d8_this<IDirect3DSurface8>(c);
    take_back(surface, 0);
    finish_method(c, static_cast<uint32_t>(surface->UnlockRect()), 0);
}
void Texture_LockRect(Cpu *c)
{
    auto *texture = d3d8_this<IDirect3DTexture8>(c);
    uint32_t level = argument(c, 1);
    D3DSURFACE_DESC desc = {};
    HRESULT result = texture->GetLevelDesc(level, &desc);
    if (SUCCEEDED(result))
        result = lock_rect(texture, level, desc, argument(c, 2), argument(c, 3),
            [&](D3DLOCKED_RECT *host, const RECT *rect) { return texture->LockRect(level, host, rect, argument(c, 4)); }, [&] { texture->UnlockRect(level); });
    finish_method(c, static_cast<uint32_t>(result), 4);
}
void Texture_UnlockRect(Cpu *c)
{
    auto *texture = d3d8_this<IDirect3DTexture8>(c);
    take_back(texture, argument(c, 1));
    finish_method(c, static_cast<uint32_t>(texture->UnlockRect(argument(c, 1))), 1);
}
void CubeTexture_LockRect(Cpu *c)
{
    auto *texture = d3d8_this<IDirect3DCubeTexture8>(c);
    auto face = static_cast<D3DCUBEMAP_FACES>(argument(c, 1));
    uint32_t level = argument(c, 2);
    D3DSURFACE_DESC desc = {};
    HRESULT result = texture->GetLevelDesc(level, &desc);
    if (SUCCEEDED(result))
        result = lock_rect(texture, face << 16 | level, desc, argument(c, 3), argument(c, 4),
            [&](D3DLOCKED_RECT *host, const RECT *rect) { return texture->LockRect(face, level, host, rect, argument(c, 5)); }, [&] { texture->UnlockRect(face, level); });
    finish_method(c, static_cast<uint32_t>(result), 5);
}
void CubeTexture_UnlockRect(Cpu *c)
{
    auto *texture = d3d8_this<IDirect3DCubeTexture8>(c);
    auto face = static_cast<D3DCUBEMAP_FACES>(argument(c, 1));
    take_back(texture, face << 16 | argument(c, 2));
    finish_method(c, static_cast<uint32_t>(texture->UnlockRect(face, argument(c, 2))), 2);
}
void Volume_LockBox(Cpu *c)
{
    auto *volume = d3d8_this<IDirect3DVolume8>(c);
    D3DVOLUME_DESC desc = {};
    volume->GetDesc(&desc);
    HRESULT result = lock_box(volume, 0, desc, argument(c, 1), argument(c, 2),
        [&](D3DLOCKED_BOX *host, const D3DBOX *box) { return volume->LockBox(host, box, argument(c, 3)); }, [&] { volume->UnlockBox(); });
    finish_method(c, static_cast<uint32_t>(result), 3);
}
void Volume_UnlockBox(Cpu *c)
{
    auto *volume = d3d8_this<IDirect3DVolume8>(c);
    take_back(volume, 0);
    finish_method(c, static_cast<uint32_t>(volume->UnlockBox()), 0);
}
void VolumeTexture_LockBox(Cpu *c)
{
    auto *texture = d3d8_this<IDirect3DVolumeTexture8>(c);
    uint32_t level = argument(c, 1);
    D3DVOLUME_DESC desc = {};
    HRESULT result = texture->GetLevelDesc(level, &desc);
    if (SUCCEEDED(result))
        result = lock_box(texture, level, desc, argument(c, 2), argument(c, 3),
            [&](D3DLOCKED_BOX *host, const D3DBOX *box) { return texture->LockBox(level, host, box, argument(c, 4)); }, [&] { texture->UnlockBox(level); });
    finish_method(c, static_cast<uint32_t>(result), 4);
}
void VolumeTexture_UnlockBox(Cpu *c)
{
    auto *texture = d3d8_this<IDirect3DVolumeTexture8>(c);
    take_back(texture, argument(c, 1));
    finish_method(c, static_cast<uint32_t>(texture->UnlockBox(argument(c, 1))), 1);
}

template <class T, class Desc> void lock_buffer(Cpu *c)
{
    auto *buffer = d3d8_this<T>(c);
    uint32_t offset = argument(c, 1), size = argument(c, 2), out = argument(c, 3);
    BYTE *host = nullptr;
    HRESULT result = buffer->Lock(offset, size, out ? &host : nullptr, argument(c, 4));
    if (out) M32(out) = 0;
    if (SUCCEEDED(result) && host) {
        Desc desc = {};
        buffer->GetDesc(&desc);
        uint32_t rest = desc.Size > offset ? desc.Size - offset : 0;
        if (!size || size > rest) size = rest;
        // Inside what is already lent, it is the same memory, as on Windows.
        auto found = loans.find({buffer, 0});
        if (found != loans.end())
            for (const Loan &loan : found->second)
                if (host >= loan.host && host + size <= loan.host + loan.size()) M32(out) = loan.guest + static_cast<uint32_t>(host - loan.host);
        if (!M32(out) && size) M32(out) = lend(buffer, 0, {0, host, size, size, 1, size, 1});
        if (M32(out)) ++buffer_locks[buffer];
        else buffer->Unlock(), result = E_OUTOFMEMORY;
    }
    finish_method(c, static_cast<uint32_t>(result), 4);
}
template <class T> void unlock_buffer(Cpu *c)
{
    auto *buffer = d3d8_this<T>(c);
    auto found = buffer_locks.find(buffer);
    if (found != buffer_locks.end() && !--found->second) {
        take_back(buffer, 0);
        buffer_locks.erase(found);
    }
    finish_method(c, static_cast<uint32_t>(buffer->Unlock()), 0);
}

template <class T> void GetContainer(Cpu *c)
{
    const GUID &iid = *pointer<GUID>(argument(c, 1));
    uint32_t out = argument(c, 2);
    void *container = nullptr;
    HRESULT result = d3d8_this<T>(c)->GetContainer(iid, out ? &container : nullptr);
    const char *type = com_iid_type(iid);
    if (out) M32(out) = 0;
    if (SUCCEEDED(result) && container && out) {
        auto *object = static_cast<IUnknown *>(container);
        void *texture = nullptr;
        if (type && strcmp(type, "IDirect3DBaseTexture8") && strcmp(type, "IDirect3DResource8")) {
            M32(out) = com_number(object, type);
        } else if (SUCCEEDED(object->QueryInterface(IID_IDirect3DBaseTexture8, &texture)) && texture) {
            M32(out) = d3d8_texture_number(static_cast<IDirect3DBaseTexture8 *>(texture));
            object->Release(); // the query's own
        } else {
            M32(out) = com_number(object, "IDirect3DDevice8"); // asked for as IUnknown, and not in a texture
        }
    }
    finish_method(c, static_cast<uint32_t>(result), 2);
}

// Every resource has this at the same place. The kit cannot hold the program's own objects, only bytes.
void SetPrivateData(Cpu *c)
{
    if (argument(c, 4) & D3DSPD_IUNKNOWN) return finish_method(c, static_cast<uint32_t>(D3DERR_INVALIDCALL), 4);
    method<4, HRESULT, GuidRef, Place, DWORD, DWORD>(c);
}

} // namespace

BRIDGE_TABLE(guest_bridge_d3d8_resources) {
    // IDirect3DResource8
    {"IDirect3DResource8::QueryInterface", com_query},
    {"IDirect3DResource8::AddRef", com_addref},
    {"IDirect3DResource8::Release", release},
    {"IDirect3DResource8::GetDevice", method<3, HRESULT, Out<Name_IDirect3DDevice8>>},
    {"IDirect3DResource8::SetPrivateData", SetPrivateData},
    {"IDirect3DResource8::GetPrivateData", method<5, HRESULT, GuidRef, Place, Place>},
    {"IDirect3DResource8::FreePrivateData", method<6, HRESULT, GuidRef>},
    {"IDirect3DResource8::SetPriority", method<7, DWORD, DWORD>},
    {"IDirect3DResource8::GetPriority", method<8, DWORD>},
    {"IDirect3DResource8::PreLoad", method<9, void>},
    {"IDirect3DResource8::GetType", method<10, DWORD>},
    // IDirect3DBaseTexture8
    {"IDirect3DBaseTexture8::QueryInterface", com_query},
    {"IDirect3DBaseTexture8::AddRef", com_addref},
    {"IDirect3DBaseTexture8::Release", release},
    {"IDirect3DBaseTexture8::GetDevice", method<3, HRESULT, Out<Name_IDirect3DDevice8>>},
    {"IDirect3DBaseTexture8::SetPrivateData", SetPrivateData},
    {"IDirect3DBaseTexture8::GetPrivateData", method<5, HRESULT, GuidRef, Place, Place>},
    {"IDirect3DBaseTexture8::FreePrivateData", method<6, HRESULT, GuidRef>},
    {"IDirect3DBaseTexture8::SetPriority", method<7, DWORD, DWORD>},
    {"IDirect3DBaseTexture8::GetPriority", method<8, DWORD>},
    {"IDirect3DBaseTexture8::PreLoad", method<9, void>},
    {"IDirect3DBaseTexture8::GetType", method<10, DWORD>},
    {"IDirect3DBaseTexture8::SetLOD", method<11, DWORD, DWORD>},
    {"IDirect3DBaseTexture8::GetLOD", method<12, DWORD>},
    {"IDirect3DBaseTexture8::GetLevelCount", method<13, DWORD>},
    // IDirect3DTexture8
    {"IDirect3DTexture8::QueryInterface", com_query},
    {"IDirect3DTexture8::AddRef", com_addref},
    {"IDirect3DTexture8::Release", release},
    {"IDirect3DTexture8::GetDevice", method<3, HRESULT, Out<Name_IDirect3DDevice8>>},
    {"IDirect3DTexture8::SetPrivateData", SetPrivateData},
    {"IDirect3DTexture8::GetPrivateData", method<5, HRESULT, GuidRef, Place, Place>},
    {"IDirect3DTexture8::FreePrivateData", method<6, HRESULT, GuidRef>},
    {"IDirect3DTexture8::SetPriority", method<7, DWORD, DWORD>},
    {"IDirect3DTexture8::GetPriority", method<8, DWORD>},
    {"IDirect3DTexture8::PreLoad", method<9, void>},
    {"IDirect3DTexture8::GetType", method<10, DWORD>},
    {"IDirect3DTexture8::SetLOD", method<11, DWORD, DWORD>},
    {"IDirect3DTexture8::GetLOD", method<12, DWORD>},
    {"IDirect3DTexture8::GetLevelCount", method<13, DWORD>},
    {"IDirect3DTexture8::GetLevelDesc", method<14, HRESULT, DWORD, Place>},
    {"IDirect3DTexture8::GetSurfaceLevel", method<15, HRESULT, DWORD, Out<Name_IDirect3DSurface8>>},
    {"IDirect3DTexture8::LockRect", Texture_LockRect},
    {"IDirect3DTexture8::UnlockRect", Texture_UnlockRect},
    {"IDirect3DTexture8::AddDirtyRect", method<18, HRESULT, Place>},
    // IDirect3DVolumeTexture8
    {"IDirect3DVolumeTexture8::QueryInterface", com_query},
    {"IDirect3DVolumeTexture8::AddRef", com_addref},
    {"IDirect3DVolumeTexture8::Release", release},
    {"IDirect3DVolumeTexture8::GetDevice", method<3, HRESULT, Out<Name_IDirect3DDevice8>>},
    {"IDirect3DVolumeTexture8::SetPrivateData", SetPrivateData},
    {"IDirect3DVolumeTexture8::GetPrivateData", method<5, HRESULT, GuidRef, Place, Place>},
    {"IDirect3DVolumeTexture8::FreePrivateData", method<6, HRESULT, GuidRef>},
    {"IDirect3DVolumeTexture8::SetPriority", method<7, DWORD, DWORD>},
    {"IDirect3DVolumeTexture8::GetPriority", method<8, DWORD>},
    {"IDirect3DVolumeTexture8::PreLoad", method<9, void>},
    {"IDirect3DVolumeTexture8::GetType", method<10, DWORD>},
    {"IDirect3DVolumeTexture8::SetLOD", method<11, DWORD, DWORD>},
    {"IDirect3DVolumeTexture8::GetLOD", method<12, DWORD>},
    {"IDirect3DVolumeTexture8::GetLevelCount", method<13, DWORD>},
    {"IDirect3DVolumeTexture8::GetLevelDesc", method<14, HRESULT, DWORD, Place>},
    {"IDirect3DVolumeTexture8::GetVolumeLevel", method<15, HRESULT, DWORD, Out<Name_IDirect3DVolume8>>},
    {"IDirect3DVolumeTexture8::LockBox", VolumeTexture_LockBox},
    {"IDirect3DVolumeTexture8::UnlockBox", VolumeTexture_UnlockBox},
    {"IDirect3DVolumeTexture8::AddDirtyBox", method<18, HRESULT, Place>},
    // IDirect3DCubeTexture8
    {"IDirect3DCubeTexture8::QueryInterface", com_query},
    {"IDirect3DCubeTexture8::AddRef", com_addref},
    {"IDirect3DCubeTexture8::Release", release},
    {"IDirect3DCubeTexture8::GetDevice", method<3, HRESULT, Out<Name_IDirect3DDevice8>>},
    {"IDirect3DCubeTexture8::SetPrivateData", SetPrivateData},
    {"IDirect3DCubeTexture8::GetPrivateData", method<5, HRESULT, GuidRef, Place, Place>},
    {"IDirect3DCubeTexture8::FreePrivateData", method<6, HRESULT, GuidRef>},
    {"IDirect3DCubeTexture8::SetPriority", method<7, DWORD, DWORD>},
    {"IDirect3DCubeTexture8::GetPriority", method<8, DWORD>},
    {"IDirect3DCubeTexture8::PreLoad", method<9, void>},
    {"IDirect3DCubeTexture8::GetType", method<10, DWORD>},
    {"IDirect3DCubeTexture8::SetLOD", method<11, DWORD, DWORD>},
    {"IDirect3DCubeTexture8::GetLOD", method<12, DWORD>},
    {"IDirect3DCubeTexture8::GetLevelCount", method<13, DWORD>},
    {"IDirect3DCubeTexture8::GetLevelDesc", method<14, HRESULT, DWORD, Place>},
    {"IDirect3DCubeTexture8::GetCubeMapSurface", method<15, HRESULT, DWORD, DWORD, Out<Name_IDirect3DSurface8>>},
    {"IDirect3DCubeTexture8::LockRect", CubeTexture_LockRect},
    {"IDirect3DCubeTexture8::UnlockRect", CubeTexture_UnlockRect},
    {"IDirect3DCubeTexture8::AddDirtyRect", method<18, HRESULT, DWORD, Place>},
    // IDirect3DVertexBuffer8
    {"IDirect3DVertexBuffer8::QueryInterface", com_query},
    {"IDirect3DVertexBuffer8::AddRef", com_addref},
    {"IDirect3DVertexBuffer8::Release", release},
    {"IDirect3DVertexBuffer8::GetDevice", method<3, HRESULT, Out<Name_IDirect3DDevice8>>},
    {"IDirect3DVertexBuffer8::SetPrivateData", SetPrivateData},
    {"IDirect3DVertexBuffer8::GetPrivateData", method<5, HRESULT, GuidRef, Place, Place>},
    {"IDirect3DVertexBuffer8::FreePrivateData", method<6, HRESULT, GuidRef>},
    {"IDirect3DVertexBuffer8::SetPriority", method<7, DWORD, DWORD>},
    {"IDirect3DVertexBuffer8::GetPriority", method<8, DWORD>},
    {"IDirect3DVertexBuffer8::PreLoad", method<9, void>},
    {"IDirect3DVertexBuffer8::GetType", method<10, DWORD>},
    {"IDirect3DVertexBuffer8::Lock", lock_buffer<IDirect3DVertexBuffer8, D3DVERTEXBUFFER_DESC>},
    {"IDirect3DVertexBuffer8::Unlock", unlock_buffer<IDirect3DVertexBuffer8>},
    {"IDirect3DVertexBuffer8::GetDesc", method<13, HRESULT, Place>},
    // IDirect3DIndexBuffer8
    {"IDirect3DIndexBuffer8::QueryInterface", com_query},
    {"IDirect3DIndexBuffer8::AddRef", com_addref},
    {"IDirect3DIndexBuffer8::Release", release},
    {"IDirect3DIndexBuffer8::GetDevice", method<3, HRESULT, Out<Name_IDirect3DDevice8>>},
    {"IDirect3DIndexBuffer8::SetPrivateData", SetPrivateData},
    {"IDirect3DIndexBuffer8::GetPrivateData", method<5, HRESULT, GuidRef, Place, Place>},
    {"IDirect3DIndexBuffer8::FreePrivateData", method<6, HRESULT, GuidRef>},
    {"IDirect3DIndexBuffer8::SetPriority", method<7, DWORD, DWORD>},
    {"IDirect3DIndexBuffer8::GetPriority", method<8, DWORD>},
    {"IDirect3DIndexBuffer8::PreLoad", method<9, void>},
    {"IDirect3DIndexBuffer8::GetType", method<10, DWORD>},
    {"IDirect3DIndexBuffer8::Lock", lock_buffer<IDirect3DIndexBuffer8, D3DINDEXBUFFER_DESC>},
    {"IDirect3DIndexBuffer8::Unlock", unlock_buffer<IDirect3DIndexBuffer8>},
    {"IDirect3DIndexBuffer8::GetDesc", method<13, HRESULT, Place>},
    // IDirect3DSurface8
    {"IDirect3DSurface8::QueryInterface", com_query},
    {"IDirect3DSurface8::AddRef", com_addref},
    {"IDirect3DSurface8::Release", release},
    {"IDirect3DSurface8::GetDevice", method<3, HRESULT, Out<Name_IDirect3DDevice8>>},
    {"IDirect3DSurface8::SetPrivateData", SetPrivateData},
    {"IDirect3DSurface8::GetPrivateData", method<5, HRESULT, GuidRef, Place, Place>},
    {"IDirect3DSurface8::FreePrivateData", method<6, HRESULT, GuidRef>},
    {"IDirect3DSurface8::GetContainer", GetContainer<IDirect3DSurface8>},
    {"IDirect3DSurface8::GetDesc", method<8, HRESULT, Place>},
    {"IDirect3DSurface8::LockRect", Surface_LockRect},
    {"IDirect3DSurface8::UnlockRect", Surface_UnlockRect},
    // IDirect3DVolume8
    {"IDirect3DVolume8::QueryInterface", com_query},
    {"IDirect3DVolume8::AddRef", com_addref},
    {"IDirect3DVolume8::Release", release},
    {"IDirect3DVolume8::GetDevice", method<3, HRESULT, Out<Name_IDirect3DDevice8>>},
    {"IDirect3DVolume8::SetPrivateData", SetPrivateData},
    {"IDirect3DVolume8::GetPrivateData", method<5, HRESULT, GuidRef, Place, Place>},
    {"IDirect3DVolume8::FreePrivateData", method<6, HRESULT, GuidRef>},
    {"IDirect3DVolume8::GetContainer", GetContainer<IDirect3DVolume8>},
    {"IDirect3DVolume8::GetDesc", method<8, HRESULT, Place>},
    {"IDirect3DVolume8::LockBox", Volume_LockBox},
    {"IDirect3DVolume8::UnlockBox", Volume_UnlockBox},
    {nullptr, nullptr},
};
