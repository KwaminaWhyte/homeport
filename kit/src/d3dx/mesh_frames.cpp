/* Normals and tangents of meshes. Written for the kit from Microsoft's D3DX reference. */
#include "mesh.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>

using namespace kit_mesh;

namespace {

typedef D3DXVECTOR3 V;
V operator+(const V &a, const V &b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V operator-(const V &a, const V &b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V operator*(const V &a, float s) { return {a.x * s, a.y * s, a.z * s}; }
float dot(const V &a, const V &b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V cross(const V &a, const V &b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float length(const V &a) { return std::sqrt(dot(a, a)); }
V unit(const V &a) { const float l = length(a); return l > 0 ? a * (1 / l) : V{0, 0, 0}; }
Four four(const V &a) { return {{a.x, a.y, a.z, 1}}; }

struct Frame { V normal, u, v; }; /* directions in which the texture's u and v grow */
struct Wanted { DWORD semantic, index; };
struct Limits { float partial, singular, normal; };

float nearest_turn(float d) { return d - std::round(d); } /* a texture that goes around: the short way */

/* u and v at right angles to the normal, and to each other. */
void straighten(Frame &f, DWORD options)
{
    const float lu = length(f.u), lv = length(f.v);
    V u = unit(f.u - f.normal * dot(f.normal, f.u)), v = unit(f.v - f.normal * dot(f.normal, f.v));
    const bool no_u = length(u) == 0, no_v = length(v) == 0;
    const auto across = [&](const V &a, const V &like) { const V c = cross(f.normal, a); return dot(c, like) < 0 ? c * -1 : c; };
    if ((options & D3DXTANGENT_ORTHOGONALIZE_FROM_U || no_v) && !no_u) v = across(u, v);
    else if ((options & D3DXTANGENT_ORTHOGONALIZE_FROM_V || no_u) && !no_v) u = across(v, u);
    else if (!no_u) { /* both turn by the same angle */
        const V middle = unit(u + v), other = unit(u - v);
        if (length(middle) == 0 || length(other) == 0) v = across(u, v);
        else u = unit(middle + other), v = unit(middle - other);
    }
    const bool lengths = options & D3DXTANGENT_DONT_NORMALIZE_PARTIALS;
    f.u = u * (lengths ? lu : 1), f.v = v * (lengths ? lv : 1);
}

/* What the corners give their vertices. Corners of one vertex that do not fit together get vertices of their own: `old` says from which. */
bool frames(Data &data, const D3DVERTEXELEMENT9 *texture, bool own_normals, DWORD options, const DWORD *adjacency, const Limits &limits, std::vector<Frame> &out, std::vector<DWORD> &old)
{
    const DWORD corners = static_cast<DWORD>(data.indices.size()), faces = corners / 3;
    std::vector<Frame> of_face(faces);
    std::vector<float> weight(corners);
    const D3DVERTEXELEMENT9 *given = own_normals ? nullptr : find(data.layout, D3DDECLUSAGE_NORMAL);
    for (DWORD face = 0; face < faces; ++face) {
        const DWORD *i = &data.indices[face * 3];
        const V p[3] = {data.position(i[0]), data.position(i[1]), data.position(i[2])}, a = p[1] - p[0], b = p[2] - p[0];
        Frame &f = of_face[face];
        const V area = cross(a, b) * (options & D3DXTANGENT_WIND_CW ? -1.f : 1.f);
        f.normal = unit(area);
        for (int k = 0; k < 3; ++k) {
            const V one = unit(p[(k + 1) % 3] - p[k]), two = unit(p[(k + 2) % 3] - p[k]);
            weight[face * 3 + k] = options & D3DXTANGENT_WEIGHT_EQUAL ? 1 : options & D3DXTANGENT_WEIGHT_BY_AREA ? length(area) : std::acos(std::clamp(dot(one, two), -1.f, 1.f));
        }
        if (!texture) continue;
        const Four t0 = read_element(data.vertex(i[0]), *texture), t1 = read_element(data.vertex(i[1]), *texture), t2 = read_element(data.vertex(i[2]), *texture);
        float u1 = t1.v[0] - t0.v[0], v1 = t1.v[1] - t0.v[1], u2 = t2.v[0] - t0.v[0], v2 = t2.v[1] - t0.v[1];
        if (options & D3DXTANGENT_WRAP_U) u1 = nearest_turn(u1), u2 = nearest_turn(u2);
        if (options & D3DXTANGENT_WRAP_V) v1 = nearest_turn(v1), v2 = nearest_turn(v2);
        const float whole = u1 * v2 - u2 * v1;
        if (whole == 0 || !std::isfinite(whole)) continue; /* the texture has no size here */
        f.u = (a * v2 - b * v1) * (1 / whole), f.v = (b * u1 - a * u2) * (1 / whole);
    }

    /* Corners that go together: those at one point, joined over the edges between their faces. */
    const std::vector<DWORD> points = points_of(data.indices, adjacency, data.count());
    std::vector<DWORD> group(corners);
    std::iota(group.begin(), group.end(), 0u);
    const auto root = [&](DWORD c) { while (group[c] != c) c = group[c] = group[group[c]]; return c; };
    const auto join = [&](DWORD a, DWORD b) { a = root(a), b = root(b), group[std::max(a, b)] = std::min(a, b); };
    const bool all = limits.partial < -1 && limits.normal < -1;
    const auto fits = [&](DWORD one, DWORD two) {
        const Frame &a = of_face[one], &b = of_face[two];
        if (own_normals && dot(a.normal, b.normal) <= limits.normal) return false;
        const auto along = [&](const V &p, const V &q) { return length(p) == 0 || length(q) == 0 || dot(unit(p), unit(q)) > limits.partial; };
        return !texture || (along(a.u, b.u) && along(a.v, b.v));
    };
    if (all) {
        std::vector<DWORD> first(data.count(), UNUSED32);
        for (DWORD c = 0; c < corners; ++c) {
            DWORD &at = first[points[data.indices[c]]];
            if (at == UNUSED32) at = c;
            join(at, c);
        }
    } else {
        std::map<std::pair<DWORD, DWORD>, std::vector<DWORD>> along; /* edges, with the corner at the first point of each face there */
        for (DWORD c = 0; c < corners; ++c) {
            const DWORD face = c / 3, here = points[data.indices[c]];
            for (DWORD k = 1; k < 3; ++k) along[{here, points[data.indices[face * 3 + (c + k) % 3]]}].push_back(c);
        }
        for (const auto &[edge, at] : along) for (size_t i = 1; i < at.size(); ++i) for (size_t k = 0; k < i; ++k) if (fits(at[i] / 3, at[k] / 3)) join(at[i], at[k]);
    }
    std::vector<Frame> sum(corners);
    std::vector<float> weights(corners);
    const auto add = [&] {
        std::fill(sum.begin(), sum.end(), Frame{}), std::fill(weights.begin(), weights.end(), 0.f);
        for (DWORD c = 0; c < corners; ++c) {
            Frame &s = sum[root(c)];
            const Frame &f = of_face[c / 3];
            const bool lengths = options & D3DXTANGENT_DONT_NORMALIZE_PARTIALS;
            s.normal = s.normal + f.normal * weight[c], s.u = s.u + (lengths ? f.u : unit(f.u)) * weight[c], s.v = s.v + (lengths ? f.v : unit(f.v)) * weight[c];
            weights[root(c)] += weight[c];
        }
    };
    add();
    if (texture && limits.singular >= 0) { /* where the directions cancel each other out, each face has its own */
        std::vector<bool> apart(corners);
        for (DWORD c = 0; c < corners; ++c) {
            const DWORD g = root(c);
            if (weights[g] > 0 && !(options & D3DXTANGENT_DONT_NORMALIZE_PARTIALS)) apart[c] = std::min(length(sum[g].u), length(sum[g].v)) / weights[g] <= limits.singular;
        }
        for (DWORD c = 0; c < corners; ++c) if (!apart[c]) group[c] = root(c);
        for (DWORD c = 0; c < corners; ++c) if (apart[c]) group[c] = c;
        add();
    }

    std::map<std::pair<DWORD, DWORD>, DWORD> made; /* vertex and group */
    std::vector<bool> taken(data.count());
    old.resize(data.count());
    std::iota(old.begin(), old.end(), 0u);
    out.assign(data.count(), {});
    for (DWORD c = 0; c < corners; ++c) {
        const DWORD v = data.indices[c], g = root(c);
        const auto [place, is_new] = made.emplace(std::pair{v, g}, v);
        if (is_new) {
            if (taken[v]) place->second = static_cast<DWORD>(old.size()), old.push_back(v), out.emplace_back();
            taken[v] = true;
            Frame f = sum[g];
            const float whole = weights[g] > 0 ? 1 / weights[g] : 0;
            f.normal = unit(f.normal), f.u = f.u * whole, f.v = f.v * whole;
            if (given) { const Four n = read_element(data.vertex(v), *given); f.normal = unit({n.v[0], n.v[1], n.v[2]}); }
            if (texture && !(options & D3DXTANGENT_DONT_ORTHOGONALIZE)) straighten(f, options);
            else if (texture && !(options & D3DXTANGENT_DONT_NORMALIZE_PARTIALS)) f.u = unit(f.u), f.v = unit(f.v);
            out[place->second] = f;
        }
        data.indices[c] = place->second;
    }
    for (DWORD v = 0; v < taken.size(); ++v) if (!taken[v] && given) { const Four n = read_element(data.vertex(v), *given); out[v].normal = {n.v[0], n.v[1], n.v[2]}; }
    return old.size() == taken.size();
}

HRESULT compute(ID3DXBaseMesh *mesh, Wanted texture, Wanted u, Wanted v, Wanted normal, DWORD options, const DWORD *adjacency, const Limits &limits, ID3DXMesh **out, ID3DXBuffer **vertices)
{
    if (out) *out = nullptr;
    if (vertices) *vertices = nullptr;
    const bool here = options & D3DXTANGENT_GENERATE_IN_PLACE, no_texture = texture.semantic == D3DX_DEFAULT;
    if (!mesh || (!here && !out) || (no_texture && !(options & D3DXTANGENT_CALCULATE_NORMALS))) return D3DERR_INVALIDCALL;
    if ((options & D3DXTANGENT_WEIGHT_BY_AREA && options & D3DXTANGENT_WEIGHT_EQUAL) || (options & D3DXTANGENT_ORTHOGONALIZE_FROM_U && options & D3DXTANGENT_ORTHOGONALIZE_FROM_V)) return D3DERR_INVALIDCALL;
    Data data;
    HRESULT hr = read(mesh, data);
    if (FAILED(hr)) return hr;
    const auto element = [&](const Wanted &w, const D3DVERTEXELEMENT9 *&found) {
        found = w.semantic == D3DX_DEFAULT ? nullptr : find(data.layout, static_cast<int>(w.semantic), static_cast<int>(w.index));
        return found || w.semantic == D3DX_DEFAULT;
    };
    const D3DVERTEXELEMENT9 *from, *to_u, *to_v, *to_normal;
    if (!find_position(data.layout) || !element(texture, from) || !element(u, to_u) || !element(v, to_v) || !element(normal, to_normal) || (!to_u && !to_v && !to_normal)) return D3DERR_INVALIDCALL;
    const bool own = options & D3DXTANGENT_CALCULATE_NORMALS || !find(data.layout, D3DDECLUSAGE_NORMAL);
    std::vector<Frame> found;
    std::vector<DWORD> old;
    if (!frames(data, from, own, options, adjacency, limits, found, old) && here) return D3DERR_INVALIDCALL; /* there is no room for more vertices */
    data.order_vertices(old);
    for (size_t i = 0; i < found.size(); ++i) {
        if (to_u) write_element(data.vertex(i), *to_u, four(found[i].u));
        if (to_v) write_element(data.vertex(i), *to_v, four(found[i].v));
        if (to_normal) write_element(data.vertex(i), *to_normal, four(found[i].normal));
    }
    if (here) {
        hr = write(mesh, data);
        if (SUCCEEDED(hr) && out) hr = mesh->QueryInterface(IID_ID3DXMesh, reinterpret_cast<void **>(out));
    } else {
        IDirect3DDevice9 *device = nullptr;
        hr = mesh->GetDevice(&device);
        if (FAILED(hr)) return hr;
        const DWORD wide = data.count() > 0xffff ? D3DXMESH_32BIT : 0;
        for (D3DXATTRIBUTERANGE &r : data.table) { /* which vertices each part has now */
            DWORD least = UNUSED32, most = 0;
            for (size_t i = r.FaceStart * 3ull; i < (r.FaceStart + static_cast<uint64_t>(r.FaceCount)) * 3 && i < data.indices.size(); ++i) least = std::min(least, data.indices[i]), most = std::max(most, data.indices[i]);
            if (least <= most) r.VertexStart = least, r.VertexCount = most - least + 1;
        }
        hr = create(device, mesh->GetOptions() | wide, data, out);
        device->Release();
    }
    if (SUCCEEDED(hr) && vertices) hr = buffer_of(old, vertices);
    return hr;
}

const Wanted NONE = {D3DX_DEFAULT, 0};
const Limits EVERYTHING = {-1.01f, -0.01f, -1.01f};

} // namespace

extern "C" HRESULT WINAPI D3DXComputeTangentFrameEx(LPD3DXMESH mesh, DWORD texture_semantic, DWORD texture_index, DWORD u_semantic, DWORD u_index, DWORD v_semantic, DWORD v_index, DWORD normal_semantic,
    DWORD normal_index, DWORD options, const DWORD *adjacency, FLOAT partial_edge, FLOAT singular_point, FLOAT normal_edge, LPD3DXMESH *out, LPD3DXBUFFER *vertices)
{
    return compute(mesh, {texture_semantic, texture_index}, {u_semantic, u_index}, {v_semantic, v_index}, {normal_semantic, normal_index}, options, adjacency,
                   {partial_edge, singular_point, normal_edge}, out, vertices);
}
extern "C" HRESULT WINAPI D3DXComputeTangentFrame(LPD3DXMESH mesh, DWORD options)
{
    return compute(mesh, {D3DDECLUSAGE_TEXCOORD, 0}, {D3DDECLUSAGE_BINORMAL, 0}, {D3DDECLUSAGE_TANGENT, 0}, {D3DDECLUSAGE_NORMAL, 0}, options | D3DXTANGENT_GENERATE_IN_PLACE, nullptr,
                   {0.01f, 0.25f, 0.01f}, nullptr, nullptr);
}
/* As the reference writes it: the way of u goes to the binormal, that of v to the tangent. */
extern "C" HRESULT WINAPI D3DXComputeTangent(LPD3DXMESH mesh, DWORD texture_index, DWORD tangent_index, DWORD binormal_index, DWORD wrap, const DWORD *adjacency)
{
    if (texture_index == D3DX_DEFAULT) return D3DERR_INVALIDCALL;
    const Wanted binormal = {binormal_index == D3DX_DEFAULT ? D3DX_DEFAULT : static_cast<DWORD>(D3DDECLUSAGE_BINORMAL), binormal_index};
    const Wanted tangent = {tangent_index == D3DX_DEFAULT ? D3DX_DEFAULT : static_cast<DWORD>(D3DDECLUSAGE_TANGENT), tangent_index};
    return compute(mesh, {D3DDECLUSAGE_TEXCOORD, texture_index}, binormal, tangent, NONE, (wrap ? D3DXTANGENT_WRAP_UV : 0u) | D3DXTANGENT_GENERATE_IN_PLACE | D3DXTANGENT_ORTHOGONALIZE_FROM_U,
                   adjacency, EVERYTHING, nullptr, nullptr);
}
extern "C" HRESULT WINAPI D3DXComputeNormals(LPD3DXBASEMESH mesh, const DWORD *adjacency)
{
    return compute(mesh, NONE, NONE, NONE, {D3DDECLUSAGE_NORMAL, 0}, D3DXTANGENT_GENERATE_IN_PLACE | D3DXTANGENT_CALCULATE_NORMALS, adjacency, EVERYTHING, nullptr, nullptr);
}
