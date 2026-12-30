// Shared pieces of the bridges to Direct3D 3 to 7, which live inside DirectDraw. Their handles of textures, materials and
// matrices are plain numbers in both worlds.
#ifndef BRIDGE_D3D7_H
#define BRIDGE_D3D7_H

#include "bridge_ddraw.h"

#include "../../kit/include_d3d7/d3d.h"

COM_VERSION(IDirect3D);
COM_VERSION(IDirect3D2);
COM_VERSION(IDirect3D3);
COM_VERSION(IDirect3D7);
COM_VERSION(IDirect3DDevice);
COM_VERSION(IDirect3DDevice2);
COM_VERSION(IDirect3DDevice3);
COM_VERSION(IDirect3DDevice7);
COM_VERSION(IDirect3DTexture);
COM_VERSION(IDirect3DTexture2);
COM_VERSION(IDirect3DMaterial);
COM_VERSION(IDirect3DMaterial2);
COM_VERSION(IDirect3DMaterial3);
COM_VERSION(IDirect3DViewport);
COM_VERSION(IDirect3DViewport2);
COM_VERSION(IDirect3DViewport3);
COM_VERSION(IDirect3DVertexBuffer);
COM_VERSION(IDirect3DVertexBuffer7);
COM_INTERFACE(IDirect3DLight)
COM_INTERFACE(IDirect3DExecuteBuffer)

SAME_LAYOUT(D3DRECT, 16);
SAME_LAYOUT(D3DVECTOR, 12);
SAME_LAYOUT(D3DMATRIX, 64);
SAME_LAYOUT(D3DVIEWPORT, 44);
SAME_LAYOUT(D3DVIEWPORT2, 44);
SAME_LAYOUT(D3DVIEWPORT7, 24);
SAME_LAYOUT(D3DMATERIAL, 80);
SAME_LAYOUT(D3DMATERIAL7, 68);
SAME_LAYOUT(D3DLIGHT, 76); // or a D3DLIGHT2, which says so in its size
SAME_LAYOUT(D3DLIGHT7, 104);
SAME_LAYOUT(D3DSTATS, 24);
SAME_LAYOUT(D3DPICKRECORD, 12);
SAME_LAYOUT(D3DCLIPSTATUS, 32);
SAME_LAYOUT(D3DEXECUTEDATA, 48);
SAME_LAYOUT(D3DVERTEXBUFFERDESC, 16);
SAME_LAYOUT(D3DFINDDEVICESEARCH, 92);
SAME_LAYOUT(D3DDEVICEDESC7, 236);
static_assert(sizeof(D3DDEVICEDESC) == 252);

// A structure with addresses in it is longer in the kit. One of the right size gets the kit's, for the check there.
template <class T> DWORD host_size(uint32_t at, uint32_t right) { return M32(at) == right ? static_cast<DWORD>(sizeof(T)) : static_cast<DWORD>(M32(at)); }
template <class T> T *plain_memory(uint32_t address) { return address ? pointer<T>(address) : nullptr; }

// It was 172 bytes in DirectX 3 and 204 in 5. The program says how much of it there is room for.
template <> struct Argument<LPD3DDEVICEDESC, false> {
    uint32_t value;
    D3DDEVICEDESC desc = {};
    uint32_t size() const { return std::min<uint32_t>(M32(value), sizeof desc); }
    LPD3DDEVICEDESC get()
    {
        if (!value) return nullptr;
        std::memcpy(&desc, &M8(value), std::max(size(), 4u));
        return &desc;
    }
    void done()
    {
        if (value) std::memcpy(&M8(value), &desc, size());
    }
};

template <> struct Argument<LPD3DDRAWPRIMITIVESTRIDEDDATA, false> { // 12 times an address and a stride
    uint32_t value;
    D3DDRAWPRIMITIVESTRIDEDDATA data = {};
    LPD3DDRAWPRIMITIVESTRIDEDDATA get()
    {
        static_assert(sizeof data == 12 * sizeof(D3DDP_PTRSTRIDE));
        if (!value) return nullptr;
        auto part = reinterpret_cast<D3DDP_PTRSTRIDE *>(&data);
        for (uint32_t at = value; at < value + 12 * 8; at += 8) *part++ = {plain_memory<void>(M32(at)), M32(at + 4)};
        return &data;
    }
    void done() {}
};

template <> struct Argument<LPD3DEXECUTEBUFFERDESC, false> { // 20 bytes, the last 4 an address
    uint32_t value;
    D3DEXECUTEBUFFERDESC desc = {};
    LPD3DEXECUTEBUFFERDESC get()
    {
        if (!value) return nullptr;
        desc = {host_size<D3DEXECUTEBUFFERDESC>(value, 20), M32(value + 4), M32(value + 8), M32(value + 12), nullptr};
        if (desc.dwFlags & D3DDEB_LPDATA) desc.lpData = plain_memory<void>(M32(value + 16));
        return &desc;
    }
    void done() {}
};

// Tells a program's callback of a pixel format.
inline HRESULT CALLBACK tell_format(LPDDPIXELFORMAT format, LPVOID to)
{
    auto listener = static_cast<const Listener *>(to);
    std::memcpy(&M8(listener->room), format, sizeof *format);
    return listener->tell({listener->room, listener->context});
}

#endif
