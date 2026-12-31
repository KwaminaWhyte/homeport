/* ID3DXBuffer, and what D3DX tells about the code of a shader. Written for the kit from Microsoft's D3DX reference and its
 * description of the Direct3D 9 shader codes. */
#include "memory.h"

#include <cstdlib>
#include <cstring>
#include <new>

extern "C" {
extern const GUID IID_ID3DXBuffer = {0x8ba5fb08, 0x5195, 0x40e2, {0xac, 0x58, 0x0d, 0x98, 0x9c, 0x3a, 0x01, 0x02}};
extern const GUID IID_ID3DXConstantTable = {0xab3c758f, 0x093e, 0x4356, {0xb7, 0x62, 0x4d, 0xb1, 0x8f, 0x1b, 0x3a, 0x01}};
KitD3dxMemory kit_d3dx_memory = {malloc, free, nullptr, nullptr, nullptr};
}

namespace {

class Buffer final : public ID3DXBuffer {
public:
    explicit Buffer(size_t bytes) : block(bytes), bytes_(static_cast<DWORD>(bytes)) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (memcmp(&iid, &IID_IUnknown, sizeof iid) && memcmp(&iid, &IID_ID3DXBuffer, sizeof iid)) return E_NOINTERFACE;
        *out = static_cast<ID3DXBuffer *>(this);
        ++references_;
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++references_; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG left = --references_;
        if (!left) delete this;
        return left;
    }
    LPVOID STDMETHODCALLTYPE GetBufferPointer() override { return block.data(); }
    DWORD STDMETHODCALLTYPE GetBufferSize() override { return bytes_; }

    KitD3dxBlock block;

private:
    DWORD bytes_;
    ULONG references_ = 1;
};

/* Calls visit(token, where) for each instruction and comment until it returns true. Gives the place behind the shader's last
 * token, or null when it was stopped, or when this is no shader. It never looks at `end`, which is null for a program's
 * own pointer: nobody told how long that shader is. */
template <class Visit> const DWORD *walk(const DWORD *at, Visit visit, const DWORD *end = nullptr)
{
    const auto over = [&] { return end && at >= end; };
    if (!at || over() || (*at >> 16 != 0xfffe && *at >> 16 != 0xffff)) return nullptr;
    const bool told_lengths = (*at & 0xff00) >= 0x200; /* from shader model 2 on, an instruction says how long it is */
    for (++at; !over() && *at != 0x0000ffff;) {
        const DWORD token = *at, code = token & 0xffff;
        if (visit(token, at)) return nullptr;
        ++at;
        if (code == 0xfffe) at += token >> 16 & 0x7fff;
        else if (told_lengths) at += token >> 24 & 15;
        else if (code == 0x51) at += 5; /* def: a register and four numbers */
        else while (!over() && *at >> 31) ++at; /* the registers of an instruction have the highest bit */
    }
    return over() ? nullptr : at + 1;
}

} // namespace

HRESULT kit_d3dx_buffer(const void *data, size_t bytes, ID3DXBuffer **out)
{
    if (!out) return D3DERR_INVALIDCALL;
    *out = nullptr;
    Buffer *buffer = new (std::nothrow) Buffer(bytes);
    if (!buffer || !buffer->block.data()) {
        delete buffer;
        return E_OUTOFMEMORY;
    }
    if (data) memcpy(buffer->block.data(), data, bytes);
    else memset(buffer->block.data(), 0, bytes);
    *out = buffer;
    return D3D_OK;
}

bool kit_d3dx_whole_shader(const void *data, size_t bytes)
{
    const DWORD *code = static_cast<const DWORD *>(data);
    return bytes >= 8 && walk(code, [](DWORD, const DWORD *) { return false; }, code + bytes / 4);
}

HRESULT WINAPI D3DXCreateBuffer(DWORD bytes, LPD3DXBUFFER *buffer) { return kit_d3dx_buffer(nullptr, bytes, buffer); }

HRESULT WINAPI D3DXFindShaderComment(const DWORD *function, DWORD fourcc, LPCVOID *data, UINT *bytes)
{
    if (data) *data = nullptr;
    if (bytes) *bytes = 0;
    const DWORD *found = nullptr;
    const DWORD *end = walk(function, [&](DWORD token, const DWORD *at) {
        if ((token & 0xffff) != 0xfffe || !(token >> 16 & 0x7fff) || at[1] != fourcc) return false;
        found = at;
        return true;
    });
    if (!found) return end ? S_FALSE : D3DERR_INVALIDCALL;
    if (data) *data = found + 2;
    if (bytes) *bytes = ((*found >> 16 & 0x7fff) - 1) * 4;
    return S_OK;
}

UINT WINAPI D3DXGetShaderSize(const DWORD *function)
{
    const DWORD *end = walk(function, [](DWORD, const DWORD *) { return false; });
    return end ? static_cast<UINT>(end - function) * 4 : 0;
}

DWORD WINAPI D3DXGetShaderVersion(const DWORD *function) { return function ? *function : 0; }

LPCSTR WINAPI D3DXGetVertexShaderProfile(LPDIRECT3DDEVICE9 device)
{
    D3DCAPS9 caps = {};
    if (!device || FAILED(device->GetDeviceCaps(&caps))) return nullptr;
    const DWORD major = caps.VertexShaderVersion >> 8 & 0xff;
    return major >= 3 ? "vs_3_0" : major == 2 ? "vs_2_0" : major == 1 ? "vs_1_1" : nullptr;
}

LPCSTR WINAPI D3DXGetPixelShaderProfile(LPDIRECT3DDEVICE9 device)
{
    D3DCAPS9 caps = {};
    if (!device || FAILED(device->GetDeviceCaps(&caps))) return nullptr;
    const DWORD major = caps.PixelShaderVersion >> 8 & 0xff, minor = caps.PixelShaderVersion & 0xff;
    return major >= 3 ? "ps_3_0" : major == 2 ? "ps_2_0" : major != 1 ? nullptr : minor >= 4 ? "ps_1_4" : minor == 3 ? "ps_1_3" : minor == 2 ? "ps_1_2" : "ps_1_1";
}

HRESULT KitD3dxPacked::give(ID3DXBuffer **out) const
{
    const HRESULT hr = kit_d3dx_buffer(bytes_.data(), bytes_.size(), out);
    if (FAILED(hr)) return hr;
    BYTE *at = static_cast<BYTE *>((*out)->GetBufferPointer());
    for (const auto &[from, to] : links_) {
        const void *target = at + to;
        const DWORD narrow = kit_d3dx_memory.address ? kit_d3dx_memory.address(target) : 0;
        memcpy(at + from, kit_d3dx_memory.address ? static_cast<const void *>(&narrow) : &target, width());
    }
    return hr;
}
