/* Rays against meshes, meshes put together, and vertices that are the same. Written for the kit from Microsoft's D3DX reference. */
#include "mesh.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <map>
#include <numeric>

using namespace kit_mesh;

namespace {

HRESULT intersect(ID3DXBaseMesh *mesh, DWORD attribute, bool only, const D3DXVECTOR3 *from, const D3DXVECTOR3 *direction, BOOL *hit, DWORD *face, FLOAT *u, FLOAT *v, FLOAT *distance,
                  ID3DXBuffer **all, DWORD *count)
{
    if (all) *all = nullptr;
    if (count) *count = 0;
    if (hit) *hit = FALSE;
    if (!mesh || !from || !direction || !hit) return D3DERR_INVALIDCALL;
    Data data;
    const HRESULT hr = read(mesh, data);
    if (FAILED(hr)) return hr;
    std::vector<D3DXINTERSECTINFO> hits;
    for (DWORD i = 0; i < data.faces(); ++i) {
        if (only && data.attributes[i] != attribute) continue;
        const D3DXVECTOR3 a = data.position(data.indices[i * 3]), b = data.position(data.indices[i * 3 + 1]), c = data.position(data.indices[i * 3 + 2]);
        D3DXINTERSECTINFO one = {i, 0, 0, 0};
        if (D3DXIntersectTri(&a, &b, &c, from, direction, &one.U, &one.V, &one.Dist)) hits.push_back(one);
    }
    if (hits.empty()) return D3D_OK;
    const D3DXINTERSECTINFO &nearest = *std::min_element(hits.begin(), hits.end(), [](const auto &a, const auto &b) { return a.Dist < b.Dist; });
    *hit = TRUE;
    if (face) *face = nearest.FaceIndex;
    if (u) *u = nearest.U;
    if (v) *v = nearest.V;
    if (distance) *distance = nearest.Dist;
    if (count) *count = static_cast<DWORD>(hits.size());
    return all ? kit_d3dx_buffer(hits.data(), hits.size() * sizeof hits[0], all) : D3D_OK;
}

float limit_of(const D3DXWELDEPSILONS &e, const D3DVERTEXELEMENT9 &element)
{
    switch (element.Usage) {
    case D3DDECLUSAGE_POSITION: case D3DDECLUSAGE_POSITIONT: return e.Position;
    case D3DDECLUSAGE_BLENDWEIGHT: case D3DDECLUSAGE_BLENDINDICES: return e.BlendWeights;
    case D3DDECLUSAGE_NORMAL: return e.Normal;
    case D3DDECLUSAGE_PSIZE: return e.PSize;
    case D3DDECLUSAGE_COLOR: return element.UsageIndex ? e.Specular : e.Diffuse;
    case D3DDECLUSAGE_TEXCOORD: return element.UsageIndex < 8 ? e.Texcoord[element.UsageIndex] : 0;
    case D3DDECLUSAGE_TANGENT: return e.Tangent;
    case D3DDECLUSAGE_BINORMAL: return e.Binormal;
    case D3DDECLUSAGE_TESSFACTOR: return e.TessFactor;
    default: return 0;
    }
}

} // namespace

extern "C" HRESULT WINAPI D3DXIntersect(LPD3DXBASEMESH mesh, const D3DXVECTOR3 *from, const D3DXVECTOR3 *direction, BOOL *hit, DWORD *face, FLOAT *u, FLOAT *v, FLOAT *distance, LPD3DXBUFFER *all,
                                        DWORD *count)
{
    return intersect(mesh, 0, false, from, direction, hit, face, u, v, distance, all, count);
}
extern "C" HRESULT WINAPI D3DXIntersectSubset(LPD3DXBASEMESH mesh, DWORD attribute, const D3DXVECTOR3 *from, const D3DXVECTOR3 *direction, BOOL *hit, DWORD *face, FLOAT *u, FLOAT *v,
                                              FLOAT *distance, LPD3DXBUFFER *all, DWORD *count)
{
    return intersect(mesh, attribute, true, from, direction, hit, face, u, v, distance, all, count);
}

/* Without a declaration the new mesh has every element that one of the others has, in the widest type of those. */
extern "C" HRESULT WINAPI D3DXConcatenateMeshes(LPD3DXMESH *meshes, UINT count, DWORD options, const D3DXMATRIX *places, const D3DXMATRIX *textures, const D3DVERTEXELEMENT9 *declaration,
                                                LPDIRECT3DDEVICE9 device, LPD3DXMESH *mesh)
{
    if (mesh) *mesh = nullptr;
    if (!mesh || !meshes || !count || !device) return D3DERR_INVALIDCALL;
    std::vector<Data> parts(count);
    Data all;
    for (UINT i = 0; i < count; ++i) {
        const HRESULT hr = read(meshes[i], parts[i]);
        if (FAILED(hr)) return hr;
    }
    if (declaration) {
        if (!layout_of(declaration, all.layout)) return D3DERR_INVALIDCALL;
    } else {
        std::map<std::pair<BYTE, BYTE>, size_t> known;
        for (const Data &part : parts) for (const D3DVERTEXELEMENT9 &e : part.layout) {
            if (e.Stream == 0xff) continue;
            const auto [place, is_new] = known.emplace(std::pair{e.Usage, e.UsageIndex}, all.layout.size());
            if (is_new) { all.layout.push_back(e); continue; }
            D3DVERTEXELEMENT9 &have = all.layout[place->second];
            if (have.Type == e.Type) continue;
            have.Type = have.Type <= D3DDECLTYPE_FLOAT4 && e.Type <= D3DDECLTYPE_FLOAT4 ? std::max(have.Type, e.Type) : static_cast<BYTE>(D3DDECLTYPE_FLOAT4);
        }
        const D3DVERTEXELEMENT9 end = D3DDECL_END();
        WORD offset = 0;
        for (D3DVERTEXELEMENT9 &e : all.layout) {
            D3DVERTEXELEMENT9 alone[] = {{0, 0, e.Type, 0, 0, 0}, end};
            e.Offset = offset, offset = static_cast<WORD>(offset + D3DXGetDeclVertexSize(alone, 0));
        }
        all.layout.push_back(end);
    }
    all.stride = D3DXGetDeclVertexSize(all.layout.data(), 0);
    DWORD next_attribute = 0;
    for (UINT i = 0; i < count; ++i) {
        Data &part = parts[i];
        const DWORD first = static_cast<DWORD>(all.count()), first_face = static_cast<DWORD>(all.faces());
        part.set_layout(all.layout);
        D3DXMATRIX inverse, normals;
        if (places && !D3DXMatrixInverse(&inverse, nullptr, places + i)) D3DXMatrixIdentity(&inverse);
        if (places) D3DXMatrixTranspose(&normals, &inverse);
        for (const D3DVERTEXELEMENT9 &e : all.layout) {
            const bool position = e.Usage == D3DDECLUSAGE_POSITION, texture = e.Usage == D3DDECLUSAGE_TEXCOORD;
            const bool way = e.Usage == D3DDECLUSAGE_NORMAL || e.Usage == D3DDECLUSAGE_TANGENT || e.Usage == D3DDECLUSAGE_BINORMAL;
            if (e.Stream == 0xff || !((places && (position || way)) || (textures && texture))) continue;
            for (size_t k = 0; k < part.count(); ++k) {
                Four value = read_element(part.vertex(k), e);
                D3DXVECTOR3 *three = reinterpret_cast<D3DXVECTOR3 *>(value.v);
                if (position) D3DXVec3TransformCoord(three, three, places + i);
                else if (way) D3DXVec3TransformNormal(three, three, e.Usage == D3DDECLUSAGE_NORMAL ? &normals : places + i), D3DXVec3Normalize(three, three);
                else {
                    D3DXVECTOR4 moved, flat = {value.v[0], value.v[1], e.Type >= D3DDECLTYPE_FLOAT3 && e.Type <= D3DDECLTYPE_FLOAT4 ? value.v[2] : 0, 1};
                    D3DXVec4Transform(&moved, &flat, textures + i);
                    value.v[0] = moved.x, value.v[1] = moved.y, value.v[2] = moved.z;
                }
                write_element(part.vertex(k), e, value);
            }
        }
        all.vertices.insert(all.vertices.end(), part.vertices.begin(), part.vertices.end());
        for (DWORD index : part.indices) all.indices.push_back(first + index);
        DWORD most = 0; /* the reference does not say what becomes of the numbers: here those of each mesh follow those of the one before it */
        for (DWORD a : part.attributes) all.attributes.push_back(next_attribute + a), most = std::max(most, a);
        for (D3DXATTRIBUTERANGE r : part.table) most = std::max(most, r.AttribId), r.AttribId += next_attribute, r.FaceStart += first_face, r.VertexStart += first, all.table.push_back(r);
        next_attribute += most + 1;
    }
    for (const Data &part : parts) if (part.table.empty()) all.table.clear(); /* it would miss faces */
    return create(device, options, all, mesh);
}

/* Vertices at one point whose values differ by no more than the limits become one. */
extern "C" HRESULT WINAPI D3DXWeldVertices(LPD3DXMESH mesh, DWORD flags, const D3DXWELDEPSILONS *epsilons, const DWORD *adjacency, DWORD *new_adjacency, DWORD *faces, LPD3DXBUFFER *vertices)
{
    if (vertices) *vertices = nullptr;
    Data data;
    HRESULT hr = read(mesh, data);
    if (FAILED(hr)) return hr;
    D3DXWELDEPSILONS limits;
    std::fill_n(reinterpret_cast<float *>(&limits), sizeof limits / sizeof(float), 1e-6f);
    if (epsilons) limits = *epsilons;
    std::vector<DWORD> touches(data.indices.size());
    if (adjacency) std::copy_n(adjacency, touches.size(), touches.begin());
    else touching(data.indices, points_within(data, limits.Position), touches.data());
    const std::vector<DWORD> points = points_of(data.indices, touches.data(), data.count());
    std::map<DWORD, std::vector<DWORD>> kept; /* at each point */
    std::vector<DWORD> now(data.count());
    for (DWORD i = 0; i < data.count(); ++i) {
        std::vector<DWORD> &here = kept[points[i]];
        now[i] = i;
        for (DWORD other : here) {
            bool same = true;
            for (const D3DVERTEXELEMENT9 &e : data.layout) {
                if (e.Stream == 0xff || flags & D3DXWELDEPSILONS_WELDALL) break;
                const Four a = read_element(data.vertex(i), e), b = read_element(data.vertex(other), e);
                const float limit = limit_of(limits, e);
                bool close = true;
                for (int k = 0; k < 4; ++k) close = close && std::fabs(a.v[k] - b.v[k]) <= limit;
                if (close && flags & D3DXWELDEPSILONS_WELDPARTIALMATCHES) write_element(data.vertex(i), e, b); /* the same from now on, even if the rest is not */
                same = same && close;
            }
            if (same) { now[i] = other; break; }
        }
        if (now[i] == i) here.push_back(i);
    }
    for (DWORD &i : data.indices) i = now[i];
    hr = write(mesh, data);
    if (FAILED(hr)) return hr;
    if (flags & D3DXWELDEPSILONS_DONOTREMOVEVERTICES) {
        std::vector<DWORD> each(data.count());
        std::iota(each.begin(), each.end(), 0u);
        if (new_adjacency) std::copy(touches.begin(), touches.end(), new_adjacency);
        for (DWORD i = 0; faces && i < data.faces(); ++i) faces[i] = i;
        return vertices ? buffer_of(each, vertices) : D3D_OK;
    }
    return mesh->OptimizeInplace(D3DXMESHOPT_COMPACT | (flags & D3DXWELDEPSILONS_DONOTSPLIT ? D3DXMESHOPT_DONOTSPLIT : 0u), touches.data(), new_adjacency, faces, vertices);
}
