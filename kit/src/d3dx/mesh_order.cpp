/* Which faces of a mesh touch, and better orders for faces and vertices. Written for the kit from Microsoft's D3DX reference. */
#include "mesh.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <unordered_map>

namespace {

struct Cell {
    int64_t x, y, z;
    bool operator==(const Cell &o) const { return x == o.x && y == o.y && z == o.z; }
};
struct CellHash {
    size_t operator()(const Cell &c) const { return static_cast<size_t>((static_cast<uint64_t>(c.x) * 73856093) ^ (static_cast<uint64_t>(c.y) * 19349663) ^ (static_cast<uint64_t>(c.z) * 83492791)); }
};
int64_t cell_of(float value, double size) { const double c = std::floor(value / size); return std::fabs(c) < 1e15 ? static_cast<int64_t>(c) : 0; }

} // namespace

namespace kit_mesh {

std::vector<DWORD> points_within(const Data &data, float epsilon)
{
    const size_t count = data.count();
    const float within = std::max(epsilon, 0.f);
    const double size = within > 0 ? within * 2.0 : 1e-3;
    std::vector<DWORD> first(count);
    std::vector<D3DXVECTOR3> at(count);
    std::unordered_map<Cell, std::vector<DWORD>, CellHash> cells;
    for (size_t i = 0; i < count; ++i) {
        at[i] = data.position(i), first[i] = static_cast<DWORD>(i);
        const D3DXVECTOR3 &p = at[i];
        const Cell from = {cell_of(p.x - within, size), cell_of(p.y - within, size), cell_of(p.z - within, size)}, to = {cell_of(p.x + within, size), cell_of(p.y + within, size), cell_of(p.z + within, size)};
        for (int64_t x = from.x; x <= to.x; ++x) for (int64_t y = from.y; y <= to.y; ++y) for (int64_t z = from.z; z <= to.z; ++z) {
            const auto cell = cells.find({x, y, z});
            if (cell == cells.end()) continue;
            for (DWORD other : cell->second) {
                const D3DXVECTOR3 &o = at[other];
                if (other < first[i] && std::fabs(o.x - p.x) <= within && std::fabs(o.y - p.y) <= within && std::fabs(o.z - p.z) <= within) first[i] = other;
            }
        }
        if (first[i] == i) cells[{cell_of(p.x, size), cell_of(p.y, size), cell_of(p.z, size)}].push_back(static_cast<DWORD>(i));
    }
    return first;
}

/* Two faces touch when one goes along an edge and the other goes back along it. */
void touching(const std::vector<DWORD> &indices, const std::vector<DWORD> &points, DWORD *adjacency)
{
    std::unordered_multimap<uint64_t, DWORD> open; /* edges that no other face has yet */
    open.reserve(indices.size());
    std::fill_n(adjacency, indices.size(), UNUSED32);
    for (DWORD edge = 0; edge < indices.size(); ++edge) {
        const DWORD face = edge / 3, a = points[indices[edge]], b = points[indices[face * 3 + (edge + 1 - face * 3) % 3]];
        if (a == b) continue;
        const auto [from, to] = open.equal_range(static_cast<uint64_t>(b) << 32 | a);
        const auto other = std::find_if(from, to, [&](const auto &one) { return one.second / 3 != face; });
        if (other == to) {
            open.emplace(static_cast<uint64_t>(a) << 32 | b, edge);
            continue;
        }
        adjacency[edge] = other->second / 3, adjacency[other->second] = face;
        open.erase(other);
    }
}

std::vector<DWORD> points_of(const std::vector<DWORD> &indices, const DWORD *adjacency, size_t vertices)
{
    std::vector<DWORD> first(vertices);
    std::iota(first.begin(), first.end(), 0u);
    const auto root = [&](DWORD i) { while (first[i] != i) i = first[i] = first[first[i]]; return i; };
    const auto join = [&](DWORD a, DWORD b) { a = root(a), b = root(b), first[std::max(a, b)] = std::min(a, b); };
    const DWORD faces = static_cast<DWORD>(indices.size() / 3);
    for (DWORD face = 0; adjacency && face < faces; ++face) {
        for (DWORD i = 0; i < 3; ++i) {
            const DWORD other = adjacency[face * 3 + i];
            if (other >= faces || other <= face) continue;
            for (DWORD k = 0; k < 3; ++k) {
                if (adjacency[other * 3 + k] != face) continue;
                join(indices[face * 3 + i], indices[other * 3 + (k + 1) % 3]), join(indices[face * 3 + (i + 1) % 3], indices[other * 3 + k]);
                break;
            }
        }
    }
    for (DWORD i = 0; i < vertices; ++i) first[i] = root(i);
    return first;
}

/* The next face is the one whose vertices were used last and are in the fewest other faces, among those near the last one. The idea is
 * Tom Forsyth's "Linear-Speed Vertex Cache Optimisation"; the numbers are his, the code is the kit's. */
std::vector<DWORD> cache_order(const DWORD *indices, size_t faces, size_t vertices)
{
    enum { ROOM = 32 };
    std::vector<DWORD> order, left(vertices), start(vertices + 1), of(faces * 3), cache;
    std::vector<int> place(vertices, -1);
    std::vector<bool> done(faces);
    for (size_t i = 0; i < faces * 3; ++i) ++left[indices[i]];
    for (size_t i = 0; i < vertices; ++i) start[i + 1] = start[i] + left[i];
    std::vector<DWORD> filled(start.begin(), start.end() - 1);
    for (size_t i = 0; i < faces * 3; ++i) of[filled[indices[i]]++] = static_cast<DWORD>(i / 3);
    const auto worth = [&](DWORD v) {
        if (!left[v]) return 0.f;
        const float recent = place[v] < 0 ? 0.f : place[v] < 3 ? 0.75f : std::pow(1.f - static_cast<float>(place[v] - 3) / (ROOM - 3), 1.5f);
        return recent + 2 / std::sqrt(static_cast<float>(left[v]));
    };
    size_t untouched = 0;
    order.reserve(faces);
    while (order.size() < faces) {
        float best = -1;
        DWORD face = 0;
        for (DWORD v : cache) for (DWORD i = start[v]; i < start[v + 1]; ++i) {
            if (done[of[i]]) continue;
            const DWORD *corner = indices + of[i] * 3;
            const float value = worth(corner[0]) + worth(corner[1]) + worth(corner[2]);
            if (value > best) best = value, face = of[i];
        }
        if (best < 0) {
            while (done[untouched]) ++untouched;
            face = static_cast<DWORD>(untouched);
        }
        done[face] = true, order.push_back(face);
        for (int i = 0; i < 3; ++i) {
            const DWORD v = indices[face * 3 + i];
            --left[v];
            cache.erase(std::remove(cache.begin(), cache.end(), v), cache.end());
            cache.insert(cache.begin(), v);
        }
        while (cache.size() > ROOM) place[cache.back()] = -1, cache.pop_back();
        for (size_t i = 0; i < cache.size(); ++i) place[cache[i]] = static_cast<int>(i);
    }
    return order;
}

void optimize(Data &data, DWORD flags, const DWORD *adjacency, Orders &out)
{
    const DWORD faces = static_cast<DWORD>(data.faces()), count = static_cast<DWORD>(data.count());
    const bool sorted = flags & (D3DXMESHOPT_ATTRSORT | D3DXMESHOPT_VERTEXCACHE | D3DXMESHOPT_STRIPREORDER);
    out.faces.resize(faces), out.vertices.clear();
    std::iota(out.faces.begin(), out.faces.end(), 0u);
    if (sorted) std::stable_sort(out.faces.begin(), out.faces.end(), [&](DWORD a, DWORD b) { return data.attributes[a] < data.attributes[b]; });
    if (flags & (D3DXMESHOPT_VERTEXCACHE | D3DXMESHOPT_STRIPREORDER)) {
        for (size_t from = 0, to; from < faces; from = to) {
            for (to = from; to < faces && data.attributes[out.faces[to]] == data.attributes[out.faces[from]];) ++to;
            std::vector<DWORD> part;
            for (size_t i = from; i < to; ++i) for (int k = 0; k < 3; ++k) part.push_back(data.indices[out.faces[i] * 3 + k]);
            const std::vector<DWORD> order = cache_order(part.data(), to - from, count), before(out.faces.begin() + from, out.faces.begin() + to);
            for (size_t i = 0; i < order.size(); ++i) out.faces[from + i] = before[order[i]];
        }
    }
    std::vector<DWORD> indices(faces * 3), attributes(faces), at(faces);
    for (DWORD i = 0; i < faces; ++i) {
        at[out.faces[i]] = i, attributes[i] = data.attributes[out.faces[i]];
        std::copy_n(data.indices.begin() + out.faces[i] * 3, 3, indices.begin() + i * 3);
    }
    if (flags & D3DXMESHOPT_IGNOREVERTS) {
        out.vertices.resize(count);
        std::iota(out.vertices.begin(), out.vertices.end(), 0u);
    } else { /* in the order of use, once for each part unless that is not wanted; what no face uses goes */
        std::vector<DWORD> now(count, UNUSED32), part_of(count, UNUSED32);
        const bool split = sorted && !(flags & D3DXMESHOPT_DONOTSPLIT);
        DWORD part = 0;
        for (DWORD i = 0; i < faces * 3; ++i) {
            if (i && i % 3 == 0 && attributes[i / 3] != attributes[i / 3 - 1]) ++part;
            DWORD &v = indices[i];
            if (now[v] == UNUSED32 || (split && part_of[v] != part)) now[v] = static_cast<DWORD>(out.vertices.size()), part_of[v] = part, out.vertices.push_back(v);
            v = now[v];
        }
        data.order_vertices(out.vertices);
    }
    data.indices.swap(indices), data.attributes.swap(attributes);
    if (adjacency) {
        out.adjacency.resize(faces * 3);
        for (DWORD i = 0; i < faces * 3; ++i) {
            const DWORD other = adjacency[out.faces[i / 3] * 3 + i % 3];
            out.adjacency[i] = other < faces ? at[other] : UNUSED32;
        }
    }
    data.table.clear();
    for (DWORD from = 0, to; sorted && from < faces; from = to) {
        DWORD least = UNUSED32, most = 0;
        for (to = from; to < faces && data.attributes[to] == data.attributes[from]; ++to)
            for (int k = 0; k < 3; ++k) least = std::min(least, data.indices[to * 3 + k]), most = std::max(most, data.indices[to * 3 + k]);
        data.table.push_back({data.attributes[from], from, to - from, least, most - least + 1});
    }
}

} // namespace kit_mesh

/* For each place in the new order the old one, for lists of one part. */
extern "C" HRESULT WINAPI D3DXOptimizeFaces(LPCVOID indices, UINT faces, UINT vertices, BOOL wide, DWORD *remap)
{
    if (!indices || !faces || !vertices || !remap || (!wide && vertices > 0xffff)) return D3DERR_INVALIDCALL;
    std::vector<DWORD> all(faces * 3u);
    for (size_t i = 0; i < all.size(); ++i) {
        all[i] = wide ? static_cast<const DWORD *>(indices)[i] : static_cast<const WORD *>(indices)[i];
        if (all[i] >= vertices) return D3DERR_INVALIDCALL;
    }
    const std::vector<DWORD> order = kit_mesh::cache_order(all.data(), faces, vertices);
    std::copy(order.begin(), order.end(), remap);
    return D3D_OK;
}
extern "C" HRESULT WINAPI D3DXOptimizeVertices(LPCVOID indices, UINT faces, UINT vertices, BOOL wide, DWORD *remap)
{
    if (!indices || !faces || !vertices || !remap || (!wide && vertices > 0xffff)) return D3DERR_INVALIDCALL;
    std::vector<bool> used(vertices);
    DWORD next = 0;
    for (size_t i = 0; i < faces * 3u; ++i) {
        const DWORD v = wide ? static_cast<const DWORD *>(indices)[i] : static_cast<const WORD *>(indices)[i];
        if (v >= vertices) return D3DERR_INVALIDCALL;
        if (!used[v]) used[v] = true, remap[next++] = v;
    }
    std::fill(remap + next, remap + vertices, UNUSED32);
    return D3D_OK;
}
