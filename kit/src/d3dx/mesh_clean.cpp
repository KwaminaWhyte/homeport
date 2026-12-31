/* What is wrong with a mesh, how it is put right, and meshes with fewer faces. Written for the kit from Microsoft's D3DX reference.
 * The cost of taking a vertex out is that of Garland and Heckbert, "Surface Simplification Using Quadric Error Metrics" (1997). */
#include "mesh.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <queue>
#include <set>
#include <string>

using namespace kit_mesh;

namespace {

HRESULT give_text(const std::string &text, ID3DXBuffer **out) { return out && !text.empty() ? kit_d3dx_buffer(text.c_str(), text.size() + 1, out) : D3D_OK; }

/* Gives faces vertices of their own where two of them have the same three the other way around, or where a vertex holds faces together
 * that touch nowhere else (a bow tie). `old` has the vertex that each new one was. */
void put_right(Data &data, std::vector<DWORD> &adjacency, bool backs, bool ties, std::vector<DWORD> &old, std::string &text)
{
    const DWORD corners = static_cast<DWORD>(data.indices.size()), faces = corners / 3;
    old.resize(data.count());
    std::iota(old.begin(), old.end(), 0u);
    if (backs) {
        std::set<std::array<DWORD, 3>> known;
        for (DWORD face = 0; face < faces; ++face) {
            DWORD *i = &data.indices[face * 3];
            std::array<DWORD, 3> key = {i[0], i[1], i[2]};
            std::sort(key.begin(), key.end());
            if (known.insert(key).second) continue;
            text += "Face " + std::to_string(face) + " has the same vertices as another one: it gets its own\n";
            for (int k = 0; k < 3; ++k) {
                const DWORD other = adjacency[face * 3 + k];
                if (other < faces) for (int n = 0; n < 3; ++n) if (adjacency[other * 3 + n] == face) adjacency[other * 3 + n] = UNUSED32;
                adjacency[face * 3 + k] = UNUSED32, old.push_back(old[i[k]]), i[k] = static_cast<DWORD>(old.size() - 1);
            }
        }
    }
    if (ties) { /* corners of a vertex that are joined over an edge which both faces have */
        std::vector<DWORD> group(corners);
        std::iota(group.begin(), group.end(), 0u);
        const auto root = [&](DWORD c) { while (group[c] != c) c = group[c] = group[group[c]]; return c; };
        for (DWORD c = 0; c < corners; ++c) {
            const DWORD face = c / 3, other = adjacency[c];
            for (int k = 0; other < faces && k < 2; ++k) {
                const DWORD here = k ? face * 3 + (c + 1) % 3 : c;
                for (DWORD n = other * 3; n < other * 3 + 3; ++n) if (data.indices[n] == data.indices[here]) group[std::max(root(n), root(here))] = std::min(root(n), root(here));
            }
        }
        std::vector<DWORD> first(old.size(), UNUSED32), own(corners, UNUSED32);
        for (DWORD c = 0; c < corners; ++c) {
            DWORD &v = data.indices[c], g = root(c);
            if (first[v] == UNUSED32) first[v] = g;
            if (first[v] == g) continue;
            if (own[g] == UNUSED32) {
                text += "Vertex " + std::to_string(old[v]) + " joins faces that do not touch: they get their own\n";
                own[g] = static_cast<DWORD>(old.size()), old.push_back(old[v]);
            }
            v = own[g];
        }
    }
    data.order_vertices(old);
}

std::vector<DWORD> touches_of(const Data &data, const DWORD *adjacency)
{
    std::vector<DWORD> all(data.indices.size());
    if (adjacency) std::copy_n(adjacency, all.size(), all.begin());
    else touching(data.indices, points_within(data, 0), all.data());
    return all;
}

/* The sum of squared distances from planes, as a symmetric 4 by 4 matrix. */
struct Quadric {
    double m[10] = {};
    void add(const Quadric &o) { for (int i = 0; i < 10; ++i) m[i] += o.m[i]; }
    void plane(double a, double b, double c, double d, double w)
    {
        const double all[10] = {a * a, a * b, a * c, a * d, b * b, b * c, b * d, c * c, c * d, d * d};
        for (int i = 0; i < 10; ++i) m[i] += all[i] * w;
    }
    double at(const D3DXVECTOR3 &p) const
    {
        const double x = p.x, y = p.y, z = p.z;
        return m[0] * x * x + 2 * m[1] * x * y + 2 * m[2] * x * z + 2 * m[3] * x + m[4] * y * y + 2 * m[5] * y * z + 2 * m[6] * y + m[7] * z * z + 2 * m[8] * z + m[9];
    }
};
struct Normal { double x, y, z, area; };
Normal normal_of(const D3DXVECTOR3 &a, const D3DXVECTOR3 &b, const D3DXVECTOR3 &c)
{
    const double ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z, vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z;
    const double x = uy * vz - uz * vy, y = uz * vx - ux * vz, z = ux * vy - uy * vx, l = std::sqrt(x * x + y * y + z * z);
    return l > 0 ? Normal{x / l, y / l, z / l, l / 2} : Normal{0, 0, 0, 0};
}

/* Takes points out of a mesh, the cheapest first: a point goes to one that it has an edge with. */
class Simplifier {
public:
    Simplifier(Data &data, const std::vector<DWORD> &adjacency, const D3DXATTRIBUTEWEIGHTS &weights, const FLOAT *vertex_weights)
        : data_(data), weights_(weights), points_(points_of(data.indices, adjacency.data(), data.count())), faces_of_(data.count()), quadrics_(data.count()), changed_(data.count()), alive_(data.faces(), true)
    {
        const DWORD count = static_cast<DWORD>(data.count()), faces = static_cast<DWORD>(data.faces());
        for (DWORD i = 0; i < count; ++i) at_.push_back(data.position(i)), weight_.push_back(1), members_.push_back({});
        for (DWORD i = 0; i < count; ++i) if (vertex_weights) weight_[points_[i]] = std::max(points_[i] == i ? 0.f : weight_[points_[i]], vertex_weights[i]);
        std::vector<bool> used(count);
        for (DWORD f = 0; f < faces; ++f) {
            DWORD p[3];
            for (int k = 0; k < 3; ++k) {
                const DWORD v = data.indices[f * 3 + k];
                p[k] = points_[v], faces_of_[p[k]].push_back(f);
                if (!used[v]) used[v] = true, members_[p[k]].push_back(v), ++vertices_;
            }
            const Normal n = normal_of(at_[p[0]], at_[p[1]], at_[p[2]]);
            const D3DXVECTOR3 &o = at_[p[0]];
            for (DWORD k : p) quadrics_[k].plane(n.x, n.y, n.z, -(n.x * o.x + n.y * o.y + n.z * o.z), n.area * weights.Position);
            for (int k = 0; k < 3; ++k) { /* an edge that ends the mesh, or a part of it, has a wall on it */
                const DWORD other = adjacency[f * 3 + k];
                if (other < faces && data.attributes[other] == data.attributes[f]) continue;
                const D3DXVECTOR3 &a = at_[p[k]], &b = at_[p[(k + 1) % 3]];
                const double ex = b.x - a.x, ey = b.y - a.y, ez = b.z - a.z, x = ey * n.z - ez * n.y, y = ez * n.x - ex * n.z, z = ex * n.y - ey * n.x, l = std::sqrt(x * x + y * y + z * z);
                if (l > 0) for (DWORD q : {p[k], p[(k + 1) % 3]}) quadrics_[q].plane(x / l, y / l, z / l, -(x * a.x + y * a.y + z * a.z) / l, l * l * 10 * weights.Boundary);
            }
        }
        left_ = faces;
        for (DWORD f = 0; f < faces; ++f) for (int k = 0; k < 3; ++k) offer(points_[data.indices[f * 3 + k]], points_[data.indices[f * 3 + (k + 1) % 3]]);
    }
    void run(DWORD least, bool count_faces)
    {
        while ((count_faces ? left_ : vertices_) > least && !steps_.empty()) {
            const Step step = steps_.top();
            steps_.pop();
            if (step.changed_from != changed_[step.from] || step.changed_to != changed_[step.to]) continue;
            take(step.from, step.to);
        }
        std::vector<DWORD> indices, attributes;
        for (size_t f = 0; f < alive_.size(); ++f) if (alive_[f]) attributes.push_back(data_.attributes[f]), indices.insert(indices.end(), data_.indices.begin() + f * 3, data_.indices.begin() + f * 3 + 3);
        data_.indices.swap(indices), data_.attributes.swap(attributes), data_.table.clear();
    }

private:
    struct Step {
        double cost;
        DWORD from, to, changed_from, changed_to;
        bool operator<(const Step &o) const { return cost > o.cost; }
    };
    DWORD corner(DWORD face, DWORD point) const
    {
        for (DWORD k = 0; k < 3; ++k) if (points_[data_.indices[face * 3 + k]] == point) return k;
        return 3;
    }
    /* Which vertex at `to` takes the place of each at `from`: the one that a face has together with it. */
    bool pairs(DWORD from, DWORD to, std::vector<std::pair<DWORD, DWORD>> &out) const
    {
        for (DWORD f : faces_of_[from]) {
            const DWORD a = corner(f, from), b = corner(f, to);
            if (b == 3) continue;
            const std::pair<DWORD, DWORD> one = {data_.indices[f * 3 + a], data_.indices[f * 3 + b]};
            if (std::none_of(out.begin(), out.end(), [&](const auto &o) { return o.first == one.first; })) out.push_back(one);
        }
        for (DWORD f : faces_of_[from]) {
            const DWORD v = data_.indices[f * 3 + corner(f, from)];
            if (std::none_of(out.begin(), out.end(), [&](const auto &o) { return o.first == v; })) return false; /* the seam would tear */
        }
        return true;
    }
    double difference(DWORD a, DWORD b) const
    {
        double sum = 0;
        for (const D3DVERTEXELEMENT9 &e : data_.layout) {
            if (e.Stream == 0xff) break;
            const double w = e.Usage == D3DDECLUSAGE_NORMAL ? weights_.Normal * 0.01 : e.Usage == D3DDECLUSAGE_COLOR ? (e.UsageIndex ? weights_.Specular : weights_.Diffuse)
                           : e.Usage == D3DDECLUSAGE_TEXCOORD && e.UsageIndex < 8 ? weights_.Texcoord[e.UsageIndex] : e.Usage == D3DDECLUSAGE_TANGENT ? weights_.Tangent
                           : e.Usage == D3DDECLUSAGE_BINORMAL ? weights_.Binormal : 0;
            if (w == 0) continue;
            const Four p = read_element(data_.vertex(a), e), q = read_element(data_.vertex(b), e);
            for (int k = 0; k < 4; ++k) sum += w * (p.v[k] - q.v[k]) * (p.v[k] - q.v[k]);
        }
        return sum;
    }
    void offer(DWORD from, DWORD to)
    {
        if (from == to) return;
        std::vector<std::pair<DWORD, DWORD>> moves;
        if (!pairs(from, to, moves)) return;
        double area = 0;
        for (DWORD f : faces_of_[from]) { /* no face may turn over */
            D3DXVECTOR3 p[3];
            for (int k = 0; k < 3; ++k) p[k] = at_[points_[data_.indices[f * 3 + k]]];
            const Normal before = normal_of(p[0], p[1], p[2]);
            area += before.area;
            if (corner(f, to) != 3) continue;
            p[corner(f, from)] = at_[to];
            const Normal after = normal_of(p[0], p[1], p[2]);
            if (after.area == 0 || before.x * after.x + before.y * after.y + before.z * after.z < 0.2) return;
        }
        Quadric both = quadrics_[from];
        both.add(quadrics_[to]);
        double cost = std::max(both.at(at_[to]), 0.0);
        for (const auto &[a, b] : moves) cost += difference(a, b) * area;
        const D3DXVECTOR3 &a = at_[from], &b = at_[to];
        cost += 1e-9 * ((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); /* on a plane the short edges first */
        steps_.push({cost * weight_[from], from, to, changed_[from], changed_[to]});
    }
    std::set<DWORD> around(DWORD point) const
    {
        std::set<DWORD> all;
        for (DWORD f : faces_of_[point]) for (int k = 0; k < 3; ++k) all.insert(points_[data_.indices[f * 3 + k]]);
        all.erase(point);
        return all;
    }
    void take(DWORD from, DWORD to)
    {
        std::vector<std::pair<DWORD, DWORD>> moves;
        if (!pairs(from, to, moves)) return;
        const std::set<DWORD> near_from = around(from), near_to = around(to);
        size_t shared_points = 0, shared_faces = 0;
        for (DWORD p : near_from) shared_points += near_to.count(p);
        for (DWORD f : faces_of_[from]) shared_faces += corner(f, to) != 3;
        if (shared_points != shared_faces) return; /* the surface would close on itself */
        std::set<DWORD> gone;
        for (DWORD f : std::vector<DWORD>(faces_of_[from])) {
            if (corner(f, to) != 3) {
                alive_[f] = false, --left_, gone.insert(f);
                continue;
            }
            DWORD &v = data_.indices[f * 3 + corner(f, from)];
            for (const auto &[a, b] : moves) if (a == v) { v = b; break; }
            faces_of_[to].push_back(f);
        }
        faces_of_[from].clear();
        for (DWORD p : near_from) {
            std::vector<DWORD> &list = faces_of_[p];
            list.erase(std::remove_if(list.begin(), list.end(), [&](DWORD f) { return gone.count(f); }), list.end());
        }
        quadrics_[to].add(quadrics_[from]);
        weight_[to] = std::max(weight_[to], weight_[from]);
        recount(from), recount(to);
        for (DWORD p : near_from) recount(p);
        ++changed_[from], ++changed_[to];
        for (DWORD p : around(to)) ++changed_[p];
        for (DWORD p : around(to)) for (DWORD q : around(p)) offer(p, q), offer(q, p);
    }
    void recount(DWORD point) /* the vertices that faces still use there */
    {
        std::set<DWORD> now;
        for (DWORD f : faces_of_[point]) now.insert(data_.indices[f * 3 + corner(f, point)]);
        vertices_ -= static_cast<DWORD>(members_[point].size()), vertices_ += static_cast<DWORD>(now.size());
        members_[point].assign(now.begin(), now.end());
    }

    Data &data_;
    D3DXATTRIBUTEWEIGHTS weights_;
    std::vector<DWORD> points_;
    std::vector<std::vector<DWORD>> faces_of_, members_;
    std::vector<Quadric> quadrics_;
    std::vector<DWORD> changed_;
    std::vector<bool> alive_;
    std::vector<D3DXVECTOR3> at_;
    std::vector<float> weight_;
    std::priority_queue<Step> steps_;
    DWORD left_ = 0, vertices_ = 0;
};

} // namespace

extern "C" HRESULT WINAPI D3DXCleanMesh(D3DXCLEANTYPE type, LPD3DXMESH mesh, const DWORD *adjacency, LPD3DXMESH *clean, DWORD *new_adjacency, LPD3DXBUFFER *text)
{
    if (clean) *clean = nullptr;
    if (text) *text = nullptr;
    if (!mesh || !clean || !adjacency || type < D3DXCLEAN_BACKFACING || type > D3DXCLEAN_SIMPLIFICATION) return D3DERR_INVALIDCALL;
    Data data;
    HRESULT hr = read(mesh, data);
    if (FAILED(hr)) return hr;
    std::vector<DWORD> touches = touches_of(data, adjacency), old;
    std::string said;
    put_right(data, touches, type & D3DXCLEAN_BACKFACING, type & D3DXCLEAN_BOWTIES, old, said);
    if (old.size() == mesh->GetNumVertices()) mesh->AddRef(), *clean = mesh;
    else {
        IDirect3DDevice9 *device = nullptr;
        hr = mesh->GetDevice(&device);
        if (FAILED(hr)) return hr;
        data.table.clear();
        hr = create(device, mesh->GetOptions() | (data.count() > 0xffff ? D3DXMESH_32BIT : 0u), data, clean);
        device->Release();
        if (FAILED(hr)) return hr;
    }
    if (new_adjacency) std::copy(touches.begin(), touches.end(), new_adjacency);
    return give_text(said, text);
}
extern "C" HRESULT WINAPI D3DXValidMesh(LPD3DXMESH mesh, const DWORD *adjacency, LPD3DXBUFFER *text)
{
    if (text) *text = nullptr;
    if (!mesh || !adjacency) return D3DERR_INVALIDCALL;
    Data data;
    const HRESULT hr = read(mesh, data);
    if (FAILED(hr)) return hr;
    std::string said;
    const DWORD faces = static_cast<DWORD>(data.faces());
    for (DWORD i = 0; i < faces * 3; ++i) {
        const DWORD other = adjacency[i];
        if (other == UNUSED32 || (other < faces && std::count(adjacency + other * 3, adjacency + other * 3 + 3, i / 3))) continue;
        said += "Face " + std::to_string(i / 3) + " has a neighbour that does not have it\n";
    }
    if (said.empty()) {
        std::vector<DWORD> touches = touches_of(data, adjacency), old;
        put_right(data, touches, true, true, old, said);
    }
    const HRESULT told = give_text(said, text);
    return FAILED(told) ? told : said.empty() ? D3D_OK : D3DXERR_INVALIDMESH;
}
extern "C" HRESULT WINAPI D3DXSimplifyMesh(LPD3DXMESH mesh, const DWORD *adjacency, const D3DXATTRIBUTEWEIGHTS *attribute_weights, const FLOAT *vertex_weights, DWORD least, DWORD options, LPD3DXMESH *simple)
{
    if (simple) *simple = nullptr;
    if (!mesh || !simple || !adjacency || (options != D3DXMESHSIMP_VERTEX && options != D3DXMESHSIMP_FACE)) return D3DERR_INVALIDCALL;
    Data data;
    HRESULT hr = read(mesh, data);
    if (FAILED(hr)) return hr;
    D3DXATTRIBUTEWEIGHTS weights = {};
    weights.Position = weights.Boundary = weights.Normal = 1;
    if (attribute_weights) weights = *attribute_weights;
    const std::vector<DWORD> touches = touches_of(data, adjacency);
    Simplifier(data, touches, weights, vertex_weights).run(std::max(least, 1u), options == D3DXMESHSIMP_FACE);
    if (data.indices.empty()) return D3DXERR_INVALIDDATA;
    Orders orders;
    optimize(data, D3DXMESHOPT_COMPACT, nullptr, orders);
    IDirect3DDevice9 *device = nullptr;
    hr = mesh->GetDevice(&device);
    if (FAILED(hr)) return hr;
    hr = create(device, mesh->GetOptions(), data, simple);
    device->Release();
    return hr;
}
