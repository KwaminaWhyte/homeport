// Direct3D 9 and D3DX for converted games: creation, adapters and the D3DX entry points they import.
#include "bridge_d3d9.h"
#include "hlsl_compile.h"

#include <cstdio>

extern "C" BOOL WINAPI D3DXCheckVersion(UINT d3dsdk, UINT d3dxsdk);

namespace {

void bridge_Direct3DCreate9(Cpu *c)
{
    IDirect3D9 *d3d = Direct3DCreate9(argument(c, 0));
    finish(c, wrap_d3d9(d3d, "IDirect3D9"), 1);
}
void bridge_Direct3DCreate9Ex(Cpu *c)
{
    uint32_t out = argument(c, 1);
    IDirect3D9Ex *d3d = nullptr;
    HRESULT hr = Direct3DCreate9Ex(argument(c, 0), out ? &d3d : nullptr);
    if (out) M32(out) = wrap_d3d9(d3d, "IDirect3D9Ex");
    finish(c, static_cast<uint32_t>(hr), 2);
}
void bridge_D3DXCheckVersion(Cpu *c) { finish(c, static_cast<uint32_t>(D3DXCheckVersion(argument(c, 0), argument(c, 1))), 2); }
struct ShaderBuffer final : public IUnknown {
    uint32_t size = 0, guest = 0;
    ShaderBuffer(uint32_t s, uint32_t g) : size(s), guest(g) {}
    ~ShaderBuffer() { if (guest) guest_free(guest); }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **out) override
    {
        const char *type = com_iid_is_iunknown(riid) ? "ID3DXBuffer" : com_iid_type(riid);
        if (!type || strcmp(type, "ID3DXBuffer")) { if (out) *out = nullptr; return E_NOINTERFACE; }
        if (out) *out = static_cast<IUnknown *>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override { ULONG left = --refs; if (!left) delete this; return left; }
    ULONG refs = 1;
};
ShaderBuffer *make_buffer(const void *data, uint32_t bytes)
{
    uint32_t guest = guest_alloc(bytes ? bytes : 1);
    if (guest && data && bytes) std::memcpy(&M8(guest), data, bytes);
    return new ShaderBuffer(bytes, guest);
}
void bridge_ID3DXBuffer_GetBufferPointer(Cpu *c)
{
    auto *buffer = static_cast<ShaderBuffer *>(com_object(argument(c, 0)));
    finish_method(c, buffer->guest, 0);
}
void bridge_ID3DXBuffer_GetBufferSize(Cpu *c)
{
    auto *buffer = static_cast<ShaderBuffer *>(com_object(argument(c, 0)));
    finish_method(c, buffer->size, 0);
}
void bridge_D3DXCompileShader(Cpu *c)
{
    uint32_t src = argument(c, 0), size = argument(c, 1), defines = argument(c, 2), entry = argument(c, 4), profile = argument(c, 5);
    uint32_t shader_out = argument(c, 7), errors_out = argument(c, 8), constants_out = argument(c, 9);
    if (shader_out) M32(shader_out) = 0;
    if (errors_out) M32(errors_out) = 0;
    if (constants_out) M32(constants_out) = 0;
    std::string source;
    if (defines) {
        for (uint32_t at = defines; M32(at); at += 8) {
            const char *name = pointer<const char>(M32(at));
            const char *value = M32(at + 4) ? pointer<const char>(M32(at + 4)) : "1";
            source += "#define " + std::string(name) + " " + value + "\n";
        }
    }
    if (src) source.append(pointer<const char>(src), size);
    std::vector<uint32_t> code;
    std::string error;
    bool ok = src && entry && profile &&
        hlsl_compile(source.data(), source.size(), pointer<const char>(entry), pointer<const char>(profile), code, error);
    HRESULT hr = D3DERR_INVALIDCALL;
    if (ok) {
        auto *buffer = make_buffer(code.data(), static_cast<uint32_t>(code.size() * 4));
        if (shader_out) M32(shader_out) = com_number(buffer, "ID3DXBuffer");
        else delete buffer;
        hr = D3D_OK;
    } else {
        if (error.empty()) error = "shader compilation failed";
        if (errors_out) {
            auto *buffer = make_buffer(error.c_str(), static_cast<uint32_t>(error.size() + 1));
            if (buffer->guest) M8(buffer->guest + error.size()) = 0;
            M32(errors_out) = com_number(buffer, "ID3DXBuffer");
        }
        std::fprintf(stderr, "D3DXCompileShader: %s\n", error.c_str());
    }
    finish(c, static_cast<uint32_t>(hr), 10);
}
void bridge_D3DXGetImageInfoFromFileInMemory(Cpu *c)
{
    D3DXIMAGE_INFO info = {};
    uint32_t into = argument(c, 2);
    HRESULT hr = D3DXGetImageInfoFromFileInMemory(pointer<const void>(argument(c, 0)), argument(c, 1), into ? &info : nullptr);
    if (SUCCEEDED(hr) && into) std::memcpy(&M8(into), &info, sizeof info);
    finish(c, static_cast<uint32_t>(hr), 3);
}
void bridge_D3DXCreateTextureFromFileInMemory(Cpu *c)
{
    auto *device = static_cast<IDirect3DDevice9 *>(d3d9_object(argument(c, 0)));
    uint32_t out = argument(c, 3);
    if (out) M32(out) = 0;
    IDirect3DTexture9 *texture = nullptr;
    HRESULT hr = D3DXCreateTextureFromFileInMemory(device, pointer<const void>(argument(c, 1)), argument(c, 2), out ? &texture : nullptr);
    if (out) M32(out) = wrap_d3d9(texture, "IDirect3DTexture9");
    finish(c, static_cast<uint32_t>(hr), 4);
}
void bridge_D3DXLoadSurfaceFromFileInMemory(Cpu *c)
{
    auto *target = static_cast<IDirect3DSurface9 *>(d3d9_object(argument(c, 0)));
    HRESULT hr = D3DXLoadSurfaceFromFileInMemory(target,
        argument(c, 1) ? pointer<PALETTEENTRY>(argument(c, 1)) : nullptr,
        argument(c, 2) ? pointer<RECT>(argument(c, 2)) : nullptr,
        pointer<const void>(argument(c, 3)), argument(c, 4),
        argument(c, 5) ? pointer<RECT>(argument(c, 5)) : nullptr,
        argument(c, 6), argument(c, 7),
        argument(c, 8) ? pointer<D3DXIMAGE_INFO>(argument(c, 8)) : nullptr);
    finish(c, static_cast<uint32_t>(hr), 9);
}
void bridge_D3DXLoadSurfaceFromMemory(Cpu *c)
{
    auto *target = static_cast<IDirect3DSurface9 *>(d3d9_object(argument(c, 0)));
    HRESULT hr = D3DXLoadSurfaceFromMemory(target,
        argument(c, 1) ? pointer<PALETTEENTRY>(argument(c, 1)) : nullptr,
        argument(c, 2) ? pointer<RECT>(argument(c, 2)) : nullptr,
        pointer<const void>(argument(c, 3)), static_cast<D3DFORMAT>(argument(c, 4)), argument(c, 5),
        argument(c, 6) ? pointer<PALETTEENTRY>(argument(c, 6)) : nullptr,
        argument(c, 7) ? pointer<RECT>(argument(c, 7)) : nullptr,
        argument(c, 8), argument(c, 9));
    finish(c, static_cast<uint32_t>(hr), 10);
}
void bridge_D3DXLoadSurfaceFromSurface(Cpu *c)
{
    auto *target = static_cast<IDirect3DSurface9 *>(d3d9_object(argument(c, 0)));
    auto *source = static_cast<IDirect3DSurface9 *>(d3d9_object(argument(c, 3)));
    HRESULT hr = D3DXLoadSurfaceFromSurface(target,
        argument(c, 1) ? pointer<PALETTEENTRY>(argument(c, 1)) : nullptr,
        argument(c, 2) ? pointer<RECT>(argument(c, 2)) : nullptr,
        source,
        argument(c, 4) ? pointer<PALETTEENTRY>(argument(c, 4)) : nullptr,
        argument(c, 5) ? pointer<RECT>(argument(c, 5)) : nullptr,
        argument(c, 6), argument(c, 7));
    finish(c, static_cast<uint32_t>(hr), 8);
}
void bridge_D3DXFilterTexture(Cpu *c)
{
    auto *texture = static_cast<IDirect3DBaseTexture9 *>(d3d9_object(argument(c, 0)));
    HRESULT hr = D3DXFilterTexture(texture,
        argument(c, 1) ? pointer<PALETTEENTRY>(argument(c, 1)) : nullptr,
        argument(c, 2), argument(c, 3));
    finish(c, static_cast<uint32_t>(hr), 4);
}
void bridge_D3DXCreateTextureFromFileInMemoryEx(Cpu *c)
{
    auto *device = static_cast<IDirect3DDevice9 *>(d3d9_object(argument(c, 0)));
    uint32_t out = argument(c, 14);
    if (out) M32(out) = 0;
    IDirect3DTexture9 *texture = nullptr;
    HRESULT hr = E_INVALIDARG;
    if (device && argument(c, 1) && argument(c, 2)) {
        hr = D3DXCreateTextureFromFileInMemoryEx(device, pointer<const void>(argument(c, 1)), argument(c, 2), argument(c, 3),
            argument(c, 4), argument(c, 5), argument(c, 6), static_cast<D3DFORMAT>(argument(c, 7)), static_cast<D3DPOOL>(argument(c, 8)),
            argument(c, 9), argument(c, 10), argument(c, 11), argument(c, 12) ? pointer<D3DXIMAGE_INFO>(argument(c, 12)) : nullptr,
            argument(c, 13) ? pointer<PALETTEENTRY>(argument(c, 13)) : nullptr, out ? &texture : nullptr);
    }
    if (out) M32(out) = wrap_d3d9(texture, "IDirect3DTexture9");
    finish(c, static_cast<uint32_t>(hr), 15);
}

void bridge_IDirect3D9_GetAdapterIdentifier(Cpu *c)
{
    auto *d3d = static_cast<IDirect3D9 *>(d3d9_object(argument(c, 0)));
    uint32_t out = argument(c, 3);
    D3DADAPTER_IDENTIFIER9 id = {};
    HRESULT hr = d3d->GetAdapterIdentifier(argument(c, 1), argument(c, 2), out ? &id : nullptr);
    if (SUCCEEDED(hr) && out) std::memcpy(&M8(out), &id, 1100);
    finish_method(c, static_cast<uint32_t>(hr), 3);
}
void bridge_IDirect3D9Ex_GetAdapterIdentifier(Cpu *c) { bridge_IDirect3D9_GetAdapterIdentifier(c); }
void bridge_IDirect3D9_GetAdapterMonitor(Cpu *c)
{
    auto *d3d = static_cast<IDirect3D9 *>(d3d9_object(argument(c, 0)));
    HMONITOR monitor = d3d->GetAdapterMonitor(argument(c, 1));
    finish_method(c, static_cast<uint32_t>(number_of(monitor)), 1);
}
void bridge_IDirect3D9Ex_GetAdapterMonitor(Cpu *c) { bridge_IDirect3D9_GetAdapterMonitor(c); }
void bridge_IDirect3D9_CreateDevice(Cpu *c)
{
    auto *d3d = static_cast<IDirect3D9 *>(d3d9_object(argument(c, 0)));
    uint32_t params_at = argument(c, 5), out = argument(c, 6);
    D3DPRESENT_PARAMETERS params = read_present(params_at);
    HWND focus = argument(c, 3) ? static_cast<HWND>(object_of(argument(c, 3))) : nullptr;
    IDirect3DDevice9 *device = nullptr;
    HRESULT hr = d3d->CreateDevice(argument(c, 1), static_cast<D3DDEVTYPE>(argument(c, 2)), focus, argument(c, 4),
        params_at ? &params : nullptr, out ? &device : nullptr);
    if (SUCCEEDED(hr)) write_present(params_at, params);
    if (out) M32(out) = wrap_d3d9(device, "IDirect3DDevice9");
    finish_method(c, static_cast<uint32_t>(hr), 6);
}
void bridge_IDirect3D9Ex_CreateDevice(Cpu *c) { bridge_IDirect3D9_CreateDevice(c); }
void bridge_IDirect3D9Ex_CreateDeviceEx(Cpu *c)
{
    auto *d3d = static_cast<IDirect3D9Ex *>(d3d9_object(argument(c, 0)));
    uint32_t params_at = argument(c, 5), out = argument(c, 7);
    D3DPRESENT_PARAMETERS params = read_present(params_at);
    HWND focus = argument(c, 3) ? static_cast<HWND>(object_of(argument(c, 3))) : nullptr;
    IDirect3DDevice9Ex *device = nullptr;
    D3DDISPLAYMODEEX *mode = argument(c, 6) ? pointer<D3DDISPLAYMODEEX>(argument(c, 6)) : nullptr;
    HRESULT hr = d3d->CreateDeviceEx(argument(c, 1), static_cast<D3DDEVTYPE>(argument(c, 2)), focus, argument(c, 4),
        params_at ? &params : nullptr, mode, out ? &device : nullptr);
    if (SUCCEEDED(hr)) write_present(params_at, params);
    if (out) M32(out) = wrap_d3d9(device, "IDirect3DDevice9Ex");
    finish_method(c, static_cast<uint32_t>(hr), 7);
}

} // namespace

uint32_t bridge_blob(const void *data, uint32_t bytes)
{
    ShaderBuffer *buffer = make_buffer(data, bytes);
    if (buffer->guest && !data) std::memset(&M8(buffer->guest), 0, bytes);
    return com_number(buffer, "ID3DXBuffer");
}

BRIDGE_TABLE(guest_bridge_d3d9_core) {
    {"Direct3DCreate9", bridge_Direct3DCreate9}, {"Direct3DCreate9Ex", bridge_Direct3DCreate9Ex},
    {"D3DXCheckVersion", bridge_D3DXCheckVersion}, {"D3DXCompileShader", bridge_D3DXCompileShader},
    {"D3DXGetImageInfoFromFileInMemory", bridge_D3DXGetImageInfoFromFileInMemory},
    {"D3DXCreateTextureFromFileInMemory", bridge_D3DXCreateTextureFromFileInMemory},
    {"D3DXCreateTextureFromFileInMemoryEx", bridge_D3DXCreateTextureFromFileInMemoryEx},
    {"D3DXLoadSurfaceFromFileInMemory", bridge_D3DXLoadSurfaceFromFileInMemory},
    {"D3DXLoadSurfaceFromMemory", bridge_D3DXLoadSurfaceFromMemory},
    {"D3DXLoadSurfaceFromSurface", bridge_D3DXLoadSurfaceFromSurface},
    {"D3DXFilterTexture", bridge_D3DXFilterTexture},
    {"ID3DXBuffer::QueryInterface", com_query}, {"ID3DXBuffer::AddRef", com_addref}, {"ID3DXBuffer::Release", com_release},
    {"ID3DXBuffer::GetBufferPointer", bridge_ID3DXBuffer_GetBufferPointer}, {"ID3DXBuffer::GetBufferSize", bridge_ID3DXBuffer_GetBufferSize},
    // IDirect3D9
    { "IDirect3D9::QueryInterface", com_query },
    { "IDirect3D9::AddRef", com_addref },
    { "IDirect3D9::Release", com_release },
    { "IDirect3D9::RegisterSoftwareDevice", method<3, HRESULT, Place> },
    { "IDirect3D9::GetAdapterCount", method<4, UINT> },
    { "IDirect3D9::GetAdapterIdentifier", bridge_IDirect3D9_GetAdapterIdentifier },
    { "IDirect3D9::GetAdapterModeCount", method<6, UINT, UINT, D3DFORMAT> },
    { "IDirect3D9::EnumAdapterModes", method<7, HRESULT, UINT, D3DFORMAT, UINT, Place> },
    { "IDirect3D9::GetAdapterDisplayMode", method<8, HRESULT, UINT, Place> },
    { "IDirect3D9::CheckDeviceType", method<9, HRESULT, UINT, D3DDEVTYPE, D3DFORMAT, D3DFORMAT, BOOL> },
    { "IDirect3D9::CheckDeviceFormat", method<10, HRESULT, UINT, D3DDEVTYPE, D3DFORMAT, DWORD, D3DRESOURCETYPE, D3DFORMAT> },
    { "IDirect3D9::CheckDeviceMultiSampleType", method<11, HRESULT, UINT, D3DDEVTYPE, D3DFORMAT, BOOL, D3DMULTISAMPLE_TYPE, Place> },
    { "IDirect3D9::CheckDepthStencilMatch", method<12, HRESULT, UINT, D3DDEVTYPE, D3DFORMAT, D3DFORMAT, D3DFORMAT> },
    { "IDirect3D9::CheckDeviceFormatConversion", method<13, HRESULT, UINT, D3DDEVTYPE, D3DFORMAT, D3DFORMAT> },
    { "IDirect3D9::GetDeviceCaps", method<14, HRESULT, UINT, D3DDEVTYPE, Place> },
    { "IDirect3D9::GetAdapterMonitor", bridge_IDirect3D9_GetAdapterMonitor },
    { "IDirect3D9::CreateDevice", bridge_IDirect3D9_CreateDevice },
    // IDirect3D9Ex
    { "IDirect3D9Ex::QueryInterface", com_query },
    { "IDirect3D9Ex::AddRef", com_addref },
    { "IDirect3D9Ex::Release", com_release },
    { "IDirect3D9Ex::RegisterSoftwareDevice", method<3, HRESULT, Place> },
    { "IDirect3D9Ex::GetAdapterCount", method<4, UINT> },
    { "IDirect3D9Ex::GetAdapterIdentifier", bridge_IDirect3D9Ex_GetAdapterIdentifier },
    { "IDirect3D9Ex::GetAdapterModeCount", method<6, UINT, UINT, D3DFORMAT> },
    { "IDirect3D9Ex::EnumAdapterModes", method<7, HRESULT, UINT, D3DFORMAT, UINT, Place> },
    { "IDirect3D9Ex::GetAdapterDisplayMode", method<8, HRESULT, UINT, Place> },
    { "IDirect3D9Ex::CheckDeviceType", method<9, HRESULT, UINT, D3DDEVTYPE, D3DFORMAT, D3DFORMAT, BOOL> },
    { "IDirect3D9Ex::CheckDeviceFormat", method<10, HRESULT, UINT, D3DDEVTYPE, D3DFORMAT, DWORD, D3DRESOURCETYPE, D3DFORMAT> },
    { "IDirect3D9Ex::CheckDeviceMultiSampleType", method<11, HRESULT, UINT, D3DDEVTYPE, D3DFORMAT, BOOL, D3DMULTISAMPLE_TYPE, Place> },
    { "IDirect3D9Ex::CheckDepthStencilMatch", method<12, HRESULT, UINT, D3DDEVTYPE, D3DFORMAT, D3DFORMAT, D3DFORMAT> },
    { "IDirect3D9Ex::CheckDeviceFormatConversion", method<13, HRESULT, UINT, D3DDEVTYPE, D3DFORMAT, D3DFORMAT> },
    { "IDirect3D9Ex::GetDeviceCaps", method<14, HRESULT, UINT, D3DDEVTYPE, Place> },
    { "IDirect3D9Ex::GetAdapterMonitor", bridge_IDirect3D9Ex_GetAdapterMonitor },
    { "IDirect3D9Ex::CreateDevice", bridge_IDirect3D9Ex_CreateDevice },
    { "IDirect3D9Ex::GetAdapterModeCountEx", method<17, UINT, UINT, Place> },
    { "IDirect3D9Ex::EnumAdapterModesEx", method<18, HRESULT, UINT, Place, UINT, Place> },
    { "IDirect3D9Ex::GetAdapterDisplayModeEx", method<19, HRESULT, UINT, Place, Place> },
    { "IDirect3D9Ex::CreateDeviceEx", bridge_IDirect3D9Ex_CreateDeviceEx },
    { "IDirect3D9Ex::GetAdapterLUID", method<21, HRESULT, UINT, Place> },
    {nullptr, nullptr},
};
