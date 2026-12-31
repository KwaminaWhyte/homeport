/* Layouts of vertices: declarations, FVF codes, and the values in them. Written for the kit from Microsoft's D3DX reference and its
 * description of the Direct3D 9 vertex formats. */
#include "mesh.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace {

const BYTE SIZES[] = {4, 8, 12, 16, 4, 4, 4, 8, 4, 4, 8, 4, 8, 4, 4, 4, 8, 0}; /* by D3DDECLTYPE */
const D3DVERTEXELEMENT9 END = D3DDECL_END();

void add(kit_mesh::Layout &out, WORD &offset, int type, int usage, int index = 0)
{
    out.push_back({0, offset, static_cast<BYTE>(type), 0, static_cast<BYTE>(usage), static_cast<BYTE>(index)});
    offset = static_cast<WORD>(offset + SIZES[type]);
}
template <class T> T get(const BYTE *from, int i) { T value; return std::memcpy(&value, from + i * sizeof value, sizeof value), value; }
template <class T> void put(BYTE *to, int i, float value, float scale, float least, float most)
{
    const T whole = static_cast<T>(std::lround(std::clamp(value, least, most) * scale));
    std::memcpy(to + i * sizeof whole, &whole, sizeof whole);
}

} // namespace

namespace kit_mesh {

bool layout_of(DWORD fvf, Layout &out)
{
    WORD offset = 0;
    out.clear();
    if ((fvf & ~(D3DFVF_POSITION_MASK | D3DFVF_NORMAL | D3DFVF_PSIZE | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEXCOUNT_MASK | D3DFVF_LASTBETA_UBYTE4 | D3DFVF_LASTBETA_D3DCOLOR | 0xffff0000u))) return false;
    const DWORD position = fvf & D3DFVF_POSITION_MASK, textures = (fvf & D3DFVF_TEXCOUNT_MASK) >> D3DFVF_TEXCOUNT_SHIFT, last = fvf & (D3DFVF_LASTBETA_UBYTE4 | D3DFVF_LASTBETA_D3DCOLOR);
    if (textures > 8 || last == (D3DFVF_LASTBETA_UBYTE4 | D3DFVF_LASTBETA_D3DCOLOR)) return false;
    if (position == D3DFVF_XYZ) add(out, offset, D3DDECLTYPE_FLOAT3, D3DDECLUSAGE_POSITION);
    else if (position == D3DFVF_XYZW) add(out, offset, D3DDECLTYPE_FLOAT4, D3DDECLUSAGE_POSITION);
    else if (position == D3DFVF_XYZRHW) add(out, offset, D3DDECLTYPE_FLOAT4, D3DDECLUSAGE_POSITIONT);
    else if (position >= D3DFVF_XYZB1 && position <= D3DFVF_XYZB5) {
        const int betas = static_cast<int>(position - D3DFVF_XYZB1) / 2 + 1 - (last ? 1 : 0);
        if (betas > 4) return false;
        add(out, offset, D3DDECLTYPE_FLOAT3, D3DDECLUSAGE_POSITION);
        if (betas) add(out, offset, D3DDECLTYPE_FLOAT1 + betas - 1, D3DDECLUSAGE_BLENDWEIGHT);
        if (last) add(out, offset, last == D3DFVF_LASTBETA_UBYTE4 ? D3DDECLTYPE_UBYTE4 : D3DDECLTYPE_D3DCOLOR, D3DDECLUSAGE_BLENDINDICES);
    } else if (position) return false;
    if (fvf & D3DFVF_NORMAL) add(out, offset, D3DDECLTYPE_FLOAT3, D3DDECLUSAGE_NORMAL);
    if (fvf & D3DFVF_PSIZE) add(out, offset, D3DDECLTYPE_FLOAT1, D3DDECLUSAGE_PSIZE);
    if (fvf & D3DFVF_DIFFUSE) add(out, offset, D3DDECLTYPE_D3DCOLOR, D3DDECLUSAGE_COLOR, 0);
    if (fvf & D3DFVF_SPECULAR) add(out, offset, D3DDECLTYPE_D3DCOLOR, D3DDECLUSAGE_COLOR, 1);
    for (DWORD i = 0; i < textures; ++i) {
        static const int types[] = {D3DDECLTYPE_FLOAT2, D3DDECLTYPE_FLOAT3, D3DDECLTYPE_FLOAT4, D3DDECLTYPE_FLOAT1};
        add(out, offset, types[fvf >> (16 + i * 2) & 3], D3DDECLUSAGE_TEXCOORD, static_cast<int>(i));
    }
    out.push_back(END);
    return true;
}

bool layout_of(const D3DVERTEXELEMENT9 *declaration, Layout &out)
{
    out.clear();
    for (UINT i = 0; declaration && i <= MAXD3DDECLLENGTH; ++i) {
        if (declaration[i].Stream == 0xff) return out.push_back(END), true;
        if (declaration[i].Stream || declaration[i].Type >= D3DDECLTYPE_UNUSED || declaration[i].Offset + SIZES[declaration[i].Type] > 0xffff) return false;
        out.push_back(declaration[i]);
    }
    return false;
}

bool same_layout(const Layout &a, const Layout &b)
{
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const D3DVERTEXELEMENT9 &x, const D3DVERTEXELEMENT9 &y) { return !std::memcmp(&x, &y, sizeof x); });
}

const D3DVERTEXELEMENT9 *find(const Layout &layout, int usage, int index)
{
    for (const D3DVERTEXELEMENT9 &e : layout) if (e.Stream != 0xff && e.Usage == usage && e.UsageIndex == index) return &e;
    return nullptr;
}
const D3DVERTEXELEMENT9 *find_position(const Layout &layout)
{
    const D3DVERTEXELEMENT9 *found = find(layout, D3DDECLUSAGE_POSITION);
    return found ? found : find(layout, D3DDECLUSAGE_POSITIONT);
}

Four read_element(const BYTE *vertex, const D3DVERTEXELEMENT9 &e)
{
    Four out = {{0, 0, 0, 1}};
    const BYTE *at = vertex + e.Offset;
    const auto each = [&](int count, auto value) { for (int i = 0; i < count; ++i) out.v[i] = value(i); };
    switch (e.Type) {
    case D3DDECLTYPE_FLOAT1: case D3DDECLTYPE_FLOAT2: case D3DDECLTYPE_FLOAT3: case D3DDECLTYPE_FLOAT4: std::memcpy(out.v, at, SIZES[e.Type]); break;
    case D3DDECLTYPE_D3DCOLOR: out = {{at[2] / 255.f, at[1] / 255.f, at[0] / 255.f, at[3] / 255.f}}; break;
    case D3DDECLTYPE_UBYTE4: each(4, [&](int i) { return static_cast<float>(at[i]); }); break;
    case D3DDECLTYPE_UBYTE4N: each(4, [&](int i) { return at[i] / 255.f; }); break;
    case D3DDECLTYPE_SHORT2: case D3DDECLTYPE_SHORT4: each(SIZES[e.Type] / 2, [&](int i) { return static_cast<float>(get<SHORT>(at, i)); }); break;
    case D3DDECLTYPE_SHORT2N: case D3DDECLTYPE_SHORT4N: each(SIZES[e.Type] / 2, [&](int i) { return std::max(get<SHORT>(at, i) / 32767.f, -1.f); }); break;
    case D3DDECLTYPE_USHORT2N: case D3DDECLTYPE_USHORT4N: each(SIZES[e.Type] / 2, [&](int i) { return get<WORD>(at, i) / 65535.f; }); break;
    case D3DDECLTYPE_UDEC3: each(3, [&](int i) { return static_cast<float>(get<DWORD>(at, 0) >> i * 10 & 1023); }); break;
    case D3DDECLTYPE_DEC3N: each(3, [&](int i) { return std::max((static_cast<INT>(get<DWORD>(at, 0) << (22 - i * 10)) >> 22) / 511.f, -1.f); }); break;
    case D3DDECLTYPE_FLOAT16_2: case D3DDECLTYPE_FLOAT16_4: {
        D3DXFLOAT16 half[4];
        std::memcpy(half, at, SIZES[e.Type]), D3DXFloat16To32Array(out.v, half, SIZES[e.Type] / 2);
        break;
    }
    default: break;
    }
    return out;
}

void write_element(BYTE *vertex, const D3DVERTEXELEMENT9 &e, const Four &value)
{
    BYTE *at = vertex + e.Offset;
    const float *v = value.v;
    const int shorts = SIZES[e.Type] / 2;
    switch (e.Type) {
    case D3DDECLTYPE_FLOAT1: case D3DDECLTYPE_FLOAT2: case D3DDECLTYPE_FLOAT3: case D3DDECLTYPE_FLOAT4: std::memcpy(at, v, SIZES[e.Type]); break;
    case D3DDECLTYPE_D3DCOLOR: put<BYTE>(at, 2, v[0], 255, 0, 1), put<BYTE>(at, 1, v[1], 255, 0, 1), put<BYTE>(at, 0, v[2], 255, 0, 1), put<BYTE>(at, 3, v[3], 255, 0, 1); break;
    case D3DDECLTYPE_UBYTE4: for (int i = 0; i < 4; ++i) put<BYTE>(at, i, v[i], 1, 0, 255); break;
    case D3DDECLTYPE_UBYTE4N: for (int i = 0; i < 4; ++i) put<BYTE>(at, i, v[i], 255, 0, 1); break;
    case D3DDECLTYPE_SHORT2: case D3DDECLTYPE_SHORT4: for (int i = 0; i < shorts; ++i) put<SHORT>(at, i, v[i], 1, -32768, 32767); break;
    case D3DDECLTYPE_SHORT2N: case D3DDECLTYPE_SHORT4N: for (int i = 0; i < shorts; ++i) put<SHORT>(at, i, v[i], 32767, -1, 1); break;
    case D3DDECLTYPE_USHORT2N: case D3DDECLTYPE_USHORT4N: for (int i = 0; i < shorts; ++i) put<WORD>(at, i, v[i], 65535, 0, 1); break;
    case D3DDECLTYPE_UDEC3: case D3DDECLTYPE_DEC3N: {
        const bool sign = e.Type == D3DDECLTYPE_DEC3N;
        DWORD all = 0;
        for (int i = 0; i < 3; ++i) all |= (static_cast<DWORD>(std::lround(sign ? std::clamp(v[i], -1.f, 1.f) * 511 : std::clamp(v[i], 0.f, 1023.f))) & 1023) << i * 10;
        std::memcpy(at, &all, sizeof all);
        break;
    }
    case D3DDECLTYPE_FLOAT16_2: case D3DDECLTYPE_FLOAT16_4: {
        D3DXFLOAT16 half[4];
        D3DXFloat32To16Array(half, v, static_cast<UINT>(shorts)), std::memcpy(at, half, SIZES[e.Type]);
        break;
    }
    default: break;
    }
}

} // namespace kit_mesh

extern "C" UINT WINAPI D3DXGetDeclLength(const D3DVERTEXELEMENT9 *declaration)
{
    UINT count = 0;
    while (declaration && count < MAXD3DDECLLENGTH && declaration[count].Stream != 0xff) ++count;
    return count;
}
extern "C" UINT WINAPI D3DXGetDeclVertexSize(const D3DVERTEXELEMENT9 *declaration, DWORD stream)
{
    UINT size = 0;
    for (UINT i = 0, count = D3DXGetDeclLength(declaration); i < count; ++i)
        if (declaration[i].Stream == stream && declaration[i].Type < D3DDECLTYPE_UNUSED) size = std::max(size, static_cast<UINT>(declaration[i].Offset + SIZES[declaration[i].Type]));
    return size;
}
extern "C" UINT WINAPI D3DXGetFVFVertexSize(DWORD fvf)
{
    kit_mesh::Layout layout;
    return kit_mesh::layout_of(fvf, layout) ? D3DXGetDeclVertexSize(layout.data(), 0) : 0;
}
extern "C" HRESULT WINAPI D3DXDeclaratorFromFVF(DWORD fvf, D3DVERTEXELEMENT9 *declaration)
{
    kit_mesh::Layout layout;
    if (!declaration || !kit_mesh::layout_of(fvf, layout)) return D3DERR_INVALIDCALL;
    std::memcpy(declaration, layout.data(), layout.size() * sizeof layout[0]);
    return D3D_OK;
}
/* Puts a code together from the elements that it finds. It is right when that code gives the same declaration. */
extern "C" HRESULT WINAPI D3DXFVFFromDeclarator(const D3DVERTEXELEMENT9 *declaration, DWORD *fvf)
{
    kit_mesh::Layout layout, same;
    if (!fvf) return D3DERR_INVALIDCALL;
    *fvf = 0;
    if (!kit_mesh::layout_of(declaration, layout)) return D3DERR_INVALIDCALL;
    DWORD code = 0, betas = 0, textures = 0;
    for (const D3DVERTEXELEMENT9 &e : layout) {
        if (e.Stream == 0xff) break;
        switch (e.Usage) {
        case D3DDECLUSAGE_POSITION: code |= e.Type == D3DDECLTYPE_FLOAT4 ? D3DFVF_XYZW : D3DFVF_XYZ; break;
        case D3DDECLUSAGE_POSITIONT: code |= D3DFVF_XYZRHW; break;
        case D3DDECLUSAGE_BLENDWEIGHT: betas += e.Type + 1u; break;
        case D3DDECLUSAGE_BLENDINDICES: ++betas, code |= e.Type == D3DDECLTYPE_UBYTE4 ? D3DFVF_LASTBETA_UBYTE4 : D3DFVF_LASTBETA_D3DCOLOR; break;
        case D3DDECLUSAGE_NORMAL: code |= D3DFVF_NORMAL; break;
        case D3DDECLUSAGE_PSIZE: code |= D3DFVF_PSIZE; break;
        case D3DDECLUSAGE_COLOR: code |= e.UsageIndex ? D3DFVF_SPECULAR : D3DFVF_DIFFUSE; break;
        case D3DDECLUSAGE_TEXCOORD:
            if (e.Type <= D3DDECLTYPE_FLOAT4 && textures < 8) code |= (e.Type + 3u & 3u) << (16 + textures * 2);
            ++textures;
            break;
        default: return D3DERR_INVALIDCALL;
        }
    }
    if (betas > 5 || textures > 8) return D3DERR_INVALIDCALL;
    if (betas) code += betas * 2 + 2; /* D3DFVF_XYZ to D3DFVF_XYZBn */
    code |= textures << D3DFVF_TEXCOUNT_SHIFT;
    if (!kit_mesh::layout_of(code, same) || !kit_mesh::same_layout(layout, same)) return D3DERR_INVALIDCALL;
    *fvf = code;
    return D3D_OK;
}
