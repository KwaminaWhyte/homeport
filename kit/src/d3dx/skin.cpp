/* ID3DXSkinInfo: which bones move which vertices. Written for the kit from Microsoft's D3DX reference. */
#include "mesh.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
#include <new>
#include <set>
#include <string>

extern "C" {
extern const GUID IID_ID3DXSkinInfo = {0x11eaa540, 0xf9a6, 0x4d49, {0xae, 0x6a, 0xe1, 0x92, 0x21, 0xf7, 0x0c, 0xc4}};
}

using namespace kit_mesh;

namespace {

struct Bone {
    Bone() : place(sizeof(D3DXMATRIX)) { if (place.data()) D3DXMatrixIdentity(offset()); }
    D3DXMATRIX *offset() const { return reinterpret_cast<D3DXMATRIX *>(place.data()); }
    std::vector<DWORD> vertices;
    std::vector<FLOAT> weights;
    std::unique_ptr<KitD3dxBlock> name; /* the program gets pointers to these two */
    KitD3dxBlock place;
};
typedef std::pair<DWORD, float> Pull; /* a bone, and how much */

/* The strongest first, no more than so many, and together 1. */
void settle(std::vector<Pull> &pulls, size_t most)
{
    std::stable_sort(pulls.begin(), pulls.end(), [](const Pull &a, const Pull &b) { return a.second > b.second; });
    if (pulls.size() > most) pulls.resize(most);
    float whole = 0;
    for (const Pull &p : pulls) whole += p.second;
    if (whole > 0) for (Pull &p : pulls) p.second /= whole;
}

class Skin final : public ID3DXSkinInfo {
public:
    Skin(DWORD vertices, DWORD bones, const Layout &layout) : vertices_(vertices), layout_(layout) { for (DWORD i = 0; i < bones; ++i) bones_.push_back(std::make_unique<Bone>()); }
    bool whole() const { return std::all_of(bones_.begin(), bones_.end(), [](const auto &b) { return b->offset(); }); }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (std::memcmp(&iid, &IID_IUnknown, sizeof iid) && std::memcmp(&iid, &IID_ID3DXSkinInfo, sizeof iid)) return E_NOINTERFACE;
        return *out = static_cast<ID3DXSkinInfo *>(this), ++references_, S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++references_; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG left = --references_;
        if (!left) delete this;
        return left;
    }

    HRESULT STDMETHODCALLTYPE SetBoneInfluence(DWORD bone, DWORD count, const DWORD *vertices, const FLOAT *weights) override
    {
        if (bone >= bones_.size() || (count && (!vertices || !weights))) return D3DERR_INVALIDCALL;
        bones_[bone]->vertices.assign(vertices, vertices + count), bones_[bone]->weights.assign(weights, weights + count);
        return D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE SetBoneVertexInfluence(DWORD bone, DWORD influence, FLOAT weight) override
    {
        if (bone >= bones_.size() || influence >= bones_[bone]->weights.size()) return D3DERR_INVALIDCALL;
        return bones_[bone]->weights[influence] = weight, D3D_OK;
    }
    DWORD STDMETHODCALLTYPE GetNumBoneInfluences(DWORD bone) override { return bone < bones_.size() ? static_cast<DWORD>(bones_[bone]->vertices.size()) : 0; }
    HRESULT STDMETHODCALLTYPE GetBoneInfluence(DWORD bone, DWORD *vertices, FLOAT *weights) override
    {
        if (bone >= bones_.size() || !vertices) return D3DERR_INVALIDCALL;
        std::copy(bones_[bone]->vertices.begin(), bones_[bone]->vertices.end(), vertices);
        if (weights) std::copy(bones_[bone]->weights.begin(), bones_[bone]->weights.end(), weights);
        return D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE GetBoneVertexInfluence(DWORD bone, DWORD influence, FLOAT *weight, DWORD *vertex) override
    {
        if (bone >= bones_.size() || influence >= bones_[bone]->vertices.size() || (!weight && !vertex)) return D3DERR_INVALIDCALL;
        if (weight) *weight = bones_[bone]->weights[influence];
        if (vertex) *vertex = bones_[bone]->vertices[influence];
        return D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE GetMaxVertexInfluences(DWORD *most) override
    {
        if (!most) return D3DERR_INVALIDCALL;
        *most = 0;
        for (const auto &pulls : by_vertex()) *most = std::max(*most, static_cast<DWORD>(pulls.size()));
        return D3D_OK;
    }
    DWORD STDMETHODCALLTYPE GetNumBones() override { return static_cast<DWORD>(bones_.size()); }
    HRESULT STDMETHODCALLTYPE FindBoneVertexInfluenceIndex(DWORD bone, DWORD vertex, DWORD *influence) override
    {
        if (bone >= bones_.size() || !influence) return D3DERR_INVALIDCALL;
        const std::vector<DWORD> &all = bones_[bone]->vertices;
        const auto found = std::find(all.begin(), all.end(), vertex);
        if (found == all.end()) return D3DERR_INVALIDCALL;
        return *influence = static_cast<DWORD>(found - all.begin()), D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE GetMaxFaceInfluences(LPDIRECT3DINDEXBUFFER9 indices, DWORD faces, DWORD *most) override
    {
        D3DINDEXBUFFER_DESC desc;
        void *at = nullptr;
        if (!indices || !most || FAILED(indices->GetDesc(&desc))) return D3DERR_INVALIDCALL;
        const UINT width = desc.Format == D3DFMT_INDEX32 ? 4 : 2;
        if (static_cast<uint64_t>(faces) * 3 * width > desc.Size) return D3DERR_INVALIDCALL;
        const HRESULT hr = indices->Lock(0, 0, &at, D3DLOCK_READONLY);
        if (FAILED(hr)) return hr;
        const auto pulls = by_vertex();
        *most = 0;
        for (DWORD face = 0; face < faces; ++face) {
            std::set<DWORD> bones;
            for (DWORD k = 0; k < 3; ++k) {
                const DWORD v = width == 4 ? static_cast<const DWORD *>(at)[face * 3 + k] : static_cast<const WORD *>(at)[face * 3 + k];
                if (v < pulls.size()) for (const Pull &p : pulls[v]) bones.insert(p.first);
            }
            *most = std::max(*most, static_cast<DWORD>(bones.size()));
        }
        indices->Unlock();
        return D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE SetMinBoneInfluence(FLOAT least) override { return least_ = least, D3D_OK; }
    FLOAT STDMETHODCALLTYPE GetMinBoneInfluence() override { return least_; }
    HRESULT STDMETHODCALLTYPE SetBoneName(DWORD bone, LPCSTR name) override
    {
        if (bone >= bones_.size()) return D3DERR_INVALIDCALL;
        if (!name) return bones_[bone]->name.reset(), D3D_OK;
        auto copy = std::make_unique<KitD3dxBlock>(std::strlen(name) + 1);
        if (!copy->data()) return E_OUTOFMEMORY;
        std::memcpy(copy->data(), name, std::strlen(name) + 1);
        return bones_[bone]->name = std::move(copy), D3D_OK;
    }
    LPCSTR STDMETHODCALLTYPE GetBoneName(DWORD bone) override { return bone < bones_.size() && bones_[bone]->name ? reinterpret_cast<const char *>(bones_[bone]->name->data()) : nullptr; }
    HRESULT STDMETHODCALLTYPE SetBoneOffsetMatrix(DWORD bone, const D3DXMATRIX *offset) override { return bone < bones_.size() && offset ? *bones_[bone]->offset() = *offset, D3D_OK : D3DERR_INVALIDCALL; }
    D3DXMATRIX *STDMETHODCALLTYPE GetBoneOffsetMatrix(DWORD bone) override { return bone < bones_.size() ? bones_[bone]->offset() : nullptr; }

    HRESULT STDMETHODCALLTYPE Clone(ID3DXSkinInfo **clone) override
    {
        if (!clone) return D3DERR_INVALIDCALL;
        *clone = nullptr;
        Skin *made = new (std::nothrow) Skin(vertices_, GetNumBones(), layout_);
        HRESULT hr = made && made->whole() ? D3D_OK : E_OUTOFMEMORY;
        for (DWORD i = 0; SUCCEEDED(hr) && i < bones_.size(); ++i) {
            made->bones_[i]->vertices = bones_[i]->vertices, made->bones_[i]->weights = bones_[i]->weights, *made->bones_[i]->offset() = *bones_[i]->offset();
            hr = made->SetBoneName(i, GetBoneName(i));
        }
        if (FAILED(hr)) return delete made, hr;
        made->least_ = least_;
        return *clone = made, D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE Remap(DWORD count, DWORD *remap) override
    {
        if (!remap) return D3DERR_INVALIDCALL;
        std::vector<std::vector<DWORD>> now(vertices_); /* where each vertex is now, perhaps more than once */
        for (DWORD i = 0; i < count; ++i) if (remap[i] != UNUSED32) {
            if (remap[i] >= vertices_) return D3DERR_INVALIDCALL;
            now[remap[i]].push_back(i);
        }
        for (const auto &bone : bones_) {
            std::vector<DWORD> vertices;
            std::vector<FLOAT> weights;
            for (size_t i = 0; i < bone->vertices.size(); ++i) if (bone->vertices[i] < vertices_)
                for (DWORD v : now[bone->vertices[i]]) vertices.push_back(v), weights.push_back(bone->weights[i]);
            bone->vertices.swap(vertices), bone->weights.swap(weights);
        }
        return vertices_ = count, D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE SetFVF(DWORD fvf) override
    {
        Layout layout;
        return layout_of(fvf, layout) ? layout_ = layout, D3D_OK : D3DERR_INVALIDCALL;
    }
    HRESULT STDMETHODCALLTYPE SetDeclaration(const D3DVERTEXELEMENT9 *declaration) override
    {
        Layout layout;
        return layout_of(declaration, layout) ? layout_ = layout, D3D_OK : D3DERR_INVALIDCALL;
    }
    DWORD STDMETHODCALLTYPE GetFVF() override
    {
        DWORD fvf = 0;
        return D3DXFVFFromDeclarator(layout_.data(), &fvf), fvf;
    }
    HRESULT STDMETHODCALLTYPE GetDeclaration(D3DVERTEXELEMENT9 *declaration) override
    {
        return declaration ? std::memcpy(declaration, layout_.data(), layout_.size() * sizeof layout_[0]), D3D_OK : D3DERR_INVALIDCALL;
    }

    /* A second position is moved by the inverse of the bones. */
    HRESULT STDMETHODCALLTYPE UpdateSkinnedMesh(const D3DXMATRIX *bones, const D3DXMATRIX *inverse_transposes, LPCVOID source, LPVOID target) override
    {
        const UINT stride = D3DXGetDeclVertexSize(layout_.data(), 0);
        if (!bones || !source || !target || !find(layout_, D3DDECLUSAGE_POSITION)) return D3DERR_INVALIDCALL;
        std::vector<D3DXMATRIX> inverses;
        if (find(layout_, D3DDECLUSAGE_POSITION, 1)) {
            inverses.resize(bones_.size());
            for (size_t i = 0; i < bones_.size(); ++i) if (!D3DXMatrixInverse(&inverses[i], nullptr, bones + i)) D3DXMatrixIdentity(&inverses[i]);
        }
        const auto pulls = by_vertex();
        std::vector<BYTE> before(stride); /* the program may give one place for both */
        for (DWORD v = 0; v < vertices_; ++v) {
            BYTE *to = static_cast<BYTE *>(target) + static_cast<size_t>(v) * stride;
            std::memcpy(before.data(), static_cast<const BYTE *>(source) + static_cast<size_t>(v) * stride, stride);
            std::memcpy(to, before.data(), stride);
            float whole = 0;
            for (const Pull &p : pulls[v]) whole += p.second;
            if (whole <= 0) continue;
            for (const D3DVERTEXELEMENT9 &e : layout_) {
                if (e.Stream == 0xff) break;
                const bool position = e.Usage == D3DDECLUSAGE_POSITION, normal = e.Usage == D3DDECLUSAGE_NORMAL, way = normal || e.Usage == D3DDECLUSAGE_TANGENT || e.Usage == D3DDECLUSAGE_BINORMAL;
                if (!position && !way) continue;
                Four value = read_element(before.data(), e);
                const D3DXVECTOR3 from = {value.v[0], value.v[1], value.v[2]};
                const D3DXMATRIX *use = position && e.UsageIndex == 1 ? inverses.data() : normal && inverse_transposes ? inverse_transposes : bones;
                D3DXVECTOR3 sum = {0, 0, 0}, one;
                for (const Pull &p : pulls[v]) {
                    if (position) D3DXVec3TransformCoord(&one, &from, use + p.first);
                    else D3DXVec3TransformNormal(&one, &from, use + p.first);
                    sum = {sum.x + one.x * p.second, sum.y + one.y * p.second, sum.z + one.z * p.second};
                }
                if (way) D3DXVec3Normalize(&sum, &sum);
                else sum = {sum.x / whole, sum.y / whole, sum.z / whole};
                value.v[0] = sum.x, value.v[1] = sum.y, value.v[2] = sum.z;
                write_element(to, e, value);
            }
        }
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE ConvertToBlendedMesh(LPD3DXMESH mesh, DWORD options, const DWORD *adjacency, DWORD *new_adjacency, DWORD *faces, LPD3DXBUFFER *vertices, DWORD *most_influences,
                                                   DWORD *combinations, LPD3DXBUFFER *table, LPD3DXMESH *blended) override
    {
        return convert(mesh, options, 0, adjacency, new_adjacency, faces, vertices, most_influences, combinations, table, blended);
    }
    HRESULT STDMETHODCALLTYPE ConvertToIndexedBlendedMesh(LPD3DXMESH mesh, DWORD options, DWORD palette, const DWORD *adjacency, DWORD *new_adjacency, DWORD *faces, LPD3DXBUFFER *vertices,
                                                          DWORD *most_influences, DWORD *combinations, LPD3DXBUFFER *table, LPD3DXMESH *blended) override
    {
        if (!palette || palette > 256) return D3DERR_INVALIDCALL;
        return convert(mesh, options, palette, adjacency, new_adjacency, faces, vertices, most_influences, combinations, table, blended);
    }

private:
    enum { MOST = 4 }; /* weights that a vertex has room for, and matrices without indices */
    std::vector<std::vector<Pull>> by_vertex() const
    {
        std::vector<std::vector<Pull>> all(vertices_);
        for (DWORD b = 0; b < bones_.size(); ++b)
            for (size_t i = 0; i < bones_[b]->vertices.size(); ++i)
                if (bones_[b]->vertices[i] < vertices_ && bones_[b]->weights[i] > least_) all[bones_[b]->vertices[i]].push_back({b, bones_[b]->weights[i]});
        return all;
    }
    /* Faces that are drawn with the same matrices come together, each with vertices of its own. The attribute of a face is the number of
     * its combination then. */
    HRESULT convert(ID3DXMesh *mesh, DWORD options, DWORD palette, const DWORD *adjacency, DWORD *new_adjacency, DWORD *faces, ID3DXBuffer **vertices, DWORD *most_influences, DWORD *combinations,
                    ID3DXBuffer **table, ID3DXMesh **blended)
    {
        for (ID3DXBuffer **out : {vertices, table}) if (out) *out = nullptr;
        if (blended) *blended = nullptr;
        if (!mesh || !blended || (new_adjacency && !adjacency) || mesh->GetNumVertices() != vertices_) return D3DERR_INVALIDCALL;
        Data data;
        HRESULT hr = read(mesh, data);
        if (FAILED(hr)) return hr;
        const size_t room = palette ? palette : static_cast<size_t>(MOST);
        auto pulls = by_vertex();
        for (auto &p : pulls) settle(p, MOST);
        const DWORD count = static_cast<DWORD>(data.faces());
        std::vector<Combination> all;
        std::vector<DWORD> attributes(count);
        std::vector<std::vector<Pull>> of_corner(count * 3u);
        for (DWORD face = 0; face < count; ++face) {
            std::vector<Pull> together; /* no more bones than there are matrices: the weakest go */
            for (DWORD k = 0; k < 3; ++k) for (const Pull &p : pulls[data.indices[face * 3 + k]]) {
                const auto known = std::find_if(together.begin(), together.end(), [&](const Pull &o) { return o.first == p.first; });
                if (known == together.end()) together.push_back(p);
                else known->second += p.second;
            }
            settle(together, room);
            std::vector<DWORD> bones;
            for (const Pull &p : together) bones.push_back(p.first);
            for (DWORD k = 0; k < 3; ++k) {
                std::vector<Pull> &mine = of_corner[face * 3 + k] = pulls[data.indices[face * 3 + k]];
                mine.erase(std::remove_if(mine.begin(), mine.end(), [&](const Pull &p) { return std::find(bones.begin(), bones.end(), p.first) == bones.end(); }), mine.end());
                settle(mine, MOST);
            }
            DWORD best = UNUSED32;
            size_t fewest = room + 1;
            for (DWORD i = 0; i < all.size(); ++i) {
                if (all[i].attribute != data.attributes[face]) continue;
                const size_t more = static_cast<size_t>(std::count_if(bones.begin(), bones.end(), [&](DWORD b) { return std::find(all[i].bones.begin(), all[i].bones.end(), b) == all[i].bones.end(); }));
                if (all[i].bones.size() + more <= room && more < fewest) fewest = more, best = i;
            }
            if (best == UNUSED32) best = static_cast<DWORD>(all.size()), all.push_back({data.attributes[face], 0, 0, 0, 0, {}});
            for (DWORD b : bones) if (std::find(all[best].bones.begin(), all[best].bones.end(), b) == all[best].bones.end()) all[best].bones.push_back(b);
            attributes[face] = best;
        }
        /* Combinations with the same attribute stand together. */
        std::vector<DWORD> order(all.size()), place(all.size());
        for (DWORD i = 0; i < order.size(); ++i) order[i] = i;
        std::stable_sort(order.begin(), order.end(), [&](DWORD a, DWORD b) { return all[a].attribute < all[b].attribute; });
        std::vector<Combination> sorted;
        for (DWORD i = 0; i < order.size(); ++i) place[order[i]] = i, sorted.push_back(all[order[i]]);
        for (DWORD &a : attributes) a = place[a];
        data.attributes = attributes;

        size_t most = 1;
        if (palette) for (const auto &p : of_corner) most = std::max(most, p.size());
        else for (const Combination &c : sorted) most = std::max(most, c.bones.size());
        /* Vertices for each combination, and there for each set of weights: a face may have had to do without a bone. */
        std::vector<DWORD> first_old;
        std::vector<std::vector<Pull>> weights;
        std::vector<std::vector<DWORD>> copies(vertices_);
        std::vector<DWORD> part;
        for (DWORD c = 0; c < count * 3; ++c) {
            const DWORD v = data.indices[c], combination = attributes[c / 3];
            DWORD at = UNUSED32;
            for (DWORD i : copies[v]) if (part[i] == combination && weights[i] == of_corner[c]) at = i;
            if (at == UNUSED32) at = static_cast<DWORD>(first_old.size()), first_old.push_back(v), weights.push_back(of_corner[c]), part.push_back(combination), copies[v].push_back(at);
            data.indices[c] = at;
        }
        data.order_vertices(first_old);
        data.set_layout(blended_layout(data.layout, most, palette != 0));
        const D3DVERTEXELEMENT9 *weight = find(data.layout, D3DDECLUSAGE_BLENDWEIGHT), *index = find(data.layout, D3DDECLUSAGE_BLENDINDICES);
        for (DWORD i = 0; i < weights.size(); ++i) {
            const std::vector<DWORD> &bones = sorted[part[i]].bones;
            Four w = {}, n = {};
            for (size_t k = 0; k < weights[i].size(); ++k) {
                const size_t slot = static_cast<size_t>(std::find(bones.begin(), bones.end(), weights[i][k].first) - bones.begin());
                if (palette) w.v[k] = weights[i][k].second, n.v[k] = static_cast<float>(slot);
                else w.v[slot] = weights[i][k].second;
            }
            if (weight) write_element(data.vertex(i), *weight, w); /* the last weight is what the others leave of 1 */
            if (index) write_element(data.vertex(i), *index, n);
        }
        Orders orders;
        const DWORD reorder = options & (D3DXMESHOPT_VERTEXCACHE | D3DXMESHOPT_STRIPREORDER);
        optimize(data, D3DXMESHOPT_ATTRSORT | reorder, adjacency, orders);
        for (const D3DXATTRIBUTERANGE &r : data.table) sorted[r.AttribId].first_face = r.FaceStart, sorted[r.AttribId].faces = r.FaceCount, sorted[r.AttribId].first_vertex = r.VertexStart, sorted[r.AttribId].vertices = r.VertexCount;
        for (Combination &c : sorted) c.bones.resize(palette ? palette : most, UNUSED32);
        for (DWORD &v : orders.vertices) v = first_old[v];

        IDirect3DDevice9 *device = nullptr;
        hr = mesh->GetDevice(&device);
        if (FAILED(hr)) return hr;
        const DWORD kept = options & 0xffff ? options & 0xffff : mesh->GetOptions();
        hr = create(device, kept | (mesh->GetOptions() & D3DXMESH_32BIT) | (data.count() > 0xffff ? D3DXMESH_32BIT : 0u), data, blended);
        device->Release();
        if (SUCCEEDED(hr) && vertices) hr = buffer_of(orders.vertices, vertices);
        if (SUCCEEDED(hr) && table) hr = table_of(sorted, table);
        if (FAILED(hr)) {
            if (*blended) (*blended)->Release(), *blended = nullptr;
            if (vertices && *vertices) (*vertices)->Release(), *vertices = nullptr;
            return hr;
        }
        if (new_adjacency) std::copy(orders.adjacency.begin(), orders.adjacency.end(), new_adjacency);
        if (faces) std::copy(orders.faces.begin(), orders.faces.end(), faces);
        if (most_influences) *most_influences = static_cast<DWORD>(most);
        if (combinations) *combinations = static_cast<DWORD>(sorted.size());
        return D3D_OK;
    }
    static Layout blended_layout(const Layout &from, size_t most, bool indexed) /* weights and indices stand behind the position, as in an FVF */
    {
        Layout out;
        WORD offset = 0;
        const auto add = [&](D3DVERTEXELEMENT9 e) {
            D3DVERTEXELEMENT9 alone[] = {{0, 0, e.Type, 0, 0, 0}, D3DDECL_END()};
            e.Offset = offset, offset = static_cast<WORD>(offset + D3DXGetDeclVertexSize(alone, 0));
            out.push_back(e);
        };
        for (const D3DVERTEXELEMENT9 &e : from) {
            if (e.Stream == 0xff) { out.push_back(e); break; }
            if (e.Usage == D3DDECLUSAGE_BLENDWEIGHT || e.Usage == D3DDECLUSAGE_BLENDINDICES) continue;
            add(e);
            if (e.Usage != D3DDECLUSAGE_POSITION || e.UsageIndex) continue;
            if (most > 1) add({0, 0, static_cast<BYTE>(D3DDECLTYPE_FLOAT1 + most - 2), 0, D3DDECLUSAGE_BLENDWEIGHT, 0});
            if (indexed) add({0, 0, D3DDECLTYPE_UBYTE4, 0, D3DDECLUSAGE_BLENDINDICES, 0});
        }
        return out;
    }

    ULONG references_ = 1;
    DWORD vertices_;
    Layout layout_;
    std::vector<std::unique_ptr<Bone>> bones_;
    FLOAT least_ = 0;
};

HRESULT make(DWORD vertices, const Layout &layout, DWORD bones, ID3DXSkinInfo **skin)
{
    Skin *made = new (std::nothrow) Skin(vertices, bones, layout);
    if (!made || !made->whole()) return delete made, E_OUTOFMEMORY;
    return *skin = made, D3D_OK;
}

} // namespace

HRESULT kit_mesh::table_of(const std::vector<Combination> &all, ID3DXBuffer **out)
{
    KitD3dxPacked packed;
    std::vector<size_t> places;
    for (const Combination &c : all) {
        for (DWORD word : {c.attribute, c.first_face, c.faces, c.first_vertex, c.vertices}) packed.put(word);
        places.push_back(packed.pointer());
    }
    for (size_t i = 0; i < all.size(); ++i) packed.points_here(places[i]), packed.put(all[i].bones.data(), all[i].bones.size() * sizeof(DWORD));
    return packed.give(out);
}

extern "C" HRESULT WINAPI D3DXCreateSkinInfo(DWORD vertices, const D3DVERTEXELEMENT9 *declaration, DWORD bones, LPD3DXSKININFO *skin)
{
    Layout layout;
    if (skin) *skin = nullptr;
    return skin && layout_of(declaration, layout) ? make(vertices, layout, bones, skin) : D3DERR_INVALIDCALL;
}
extern "C" HRESULT WINAPI D3DXCreateSkinInfoFVF(DWORD vertices, DWORD fvf, DWORD bones, LPD3DXSKININFO *skin)
{
    Layout layout;
    if (skin) *skin = nullptr;
    return skin && layout_of(fvf, layout) ? make(vertices, layout, bones, skin) : D3DERR_INVALIDCALL;
}
/* The way back: the weights of a mesh that ConvertTo...BlendedMesh made, and its table. */
extern "C" HRESULT WINAPI D3DXCreateSkinInfoFromBlendedMesh(LPD3DXBASEMESH mesh, DWORD bones, const D3DXBONECOMBINATION *table, LPD3DXSKININFO *skin)
{
    if (skin) *skin = nullptr;
    Data data;
    if (!mesh || !skin || !bones) return D3DERR_INVALIDCALL;
    HRESULT hr = read(mesh, data);
    if (FAILED(hr)) return hr;
    const D3DVERTEXELEMENT9 *weight = find(data.layout, D3DDECLUSAGE_BLENDWEIGHT), *index = find(data.layout, D3DDECLUSAGE_BLENDINDICES);
    if ((!weight && !index) || (!table && !index) || (weight && weight->Type > D3DDECLTYPE_FLOAT4)) return D3DERR_INVALIDCALL;
    const int given = weight ? weight->Type + 1 : 0, all = std::min(given + 1, 4);
    std::vector<std::vector<DWORD>> vertices(bones);
    std::vector<std::vector<FLOAT>> weights(bones);
    std::vector<bool> done(data.count());
    for (size_t c = 0; c < data.indices.size(); ++c) {
        const DWORD v = data.indices[c], combination = data.attributes[c / 3];
        if (done[v]) continue;
        done[v] = true;
        const Four w = weight ? read_element(data.vertex(v), *weight) : Four{}, n = index ? read_element(data.vertex(v), *index) : Four{{0, 1, 2, 3}};
        float left = 1;
        for (int i = 0; i < all; ++i) {
            const float value = i < given ? w.v[i] : left;
            left -= value;
            if (value <= 1e-6f) continue;
            const bool colour = index && index->Type == D3DDECLTYPE_D3DCOLOR;
            const DWORD slot = static_cast<DWORD>(std::lround(colour ? n.v[i] * 255 : n.v[i])), bone = table ? table[combination].BoneId[slot] : slot;
            if (bone >= bones) return D3DERR_INVALIDCALL;
            vertices[bone].push_back(v), weights[bone].push_back(value);
        }
    }
    hr = make(static_cast<DWORD>(data.count()), data.layout, bones, skin);
    for (DWORD b = 0; SUCCEEDED(hr) && b < bones; ++b) hr = (*skin)->SetBoneInfluence(b, static_cast<DWORD>(vertices[b].size()), vertices[b].data(), weights[b].data());
    return hr;
}
