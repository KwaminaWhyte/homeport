/* ID3DXMesh: a vertex buffer, an index buffer and a number for each face that says which part it belongs to. Written for the kit from
 * Microsoft's D3DX reference. */
#include "drawing.h"
#include "mesh.h"

#include <algorithm>
#include <cstring>
#include <memory>
#include <new>

extern "C" {
extern const GUID IID_ID3DXBaseMesh = {0x7ed943dd, 0x52e8, 0x40b5, {0xa8, 0xd8, 0x76, 0x68, 0x5c, 0x40, 0x63, 0x30}};
extern const GUID IID_ID3DXMesh = {0x4020e5c2, 0x1403, 0x4929, {0x88, 0x3f, 0xe2, 0xe8, 0x49, 0xfa, 0xc1, 0x95}};
}

using namespace kit_mesh;

namespace {

/* A COM object that is let go of at the end. */
template <class T> class Held {
public:
    Held() = default;
    ~Held() { if (object) object->Release(); }
    Held(const Held &) = delete;
    Held &operator=(const Held &) = delete;
    void swap(Held &other) { std::swap(object, other.object); }
    T *object = nullptr;
};

const DWORD ALL_OPTIONS = 0xffff;

class Mesh final : public KitD3dxObject<ID3DXMesh> {
public:
    Mesh(IDirect3DDevice9 *device, DWORD options, const Layout &layout) : KitD3dxObject(device, IID_ID3DXMesh), options_(options & ALL_OPTIONS & ~static_cast<DWORD>(D3DXMESH_VB_SHARE)), layout_(layout)
    {
        stride_ = D3DXGetDeclVertexSize(layout_.data(), 0);
        D3DXFVFFromDeclarator(layout_.data(), &fvf_);
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override
    {
        if (out && !std::memcmp(&iid, &IID_ID3DXBaseMesh, sizeof iid)) return *out = static_cast<ID3DXMesh *>(this), AddRef(), S_OK;
        return KitD3dxObject::QueryInterface(iid, out);
    }

    /* `shared`: the vertices of another mesh, which both use then. */
    HRESULT make(DWORD faces, DWORD vertices, IDirect3DVertexBuffer9 *shared = nullptr)
    {
        if (!faces || !vertices || !stride_ || faces > 0xffffffffu / 12 || static_cast<uint64_t>(vertices) * stride_ > 0xffffffffu) return D3DERR_INVALIDCALL;
        if (vertices > 0xffff && !(options_ & D3DXMESH_32BIT)) return D3DERR_INVALIDCALL;
        DWORD common = 0;
        if (options_ & D3DXMESH_DONOTCLIP) common |= D3DUSAGE_DONOTCLIP;
        if (options_ & D3DXMESH_POINTS) common |= D3DUSAGE_POINTS;
        if (options_ & D3DXMESH_RTPATCHES) common |= D3DUSAGE_RTPATCHES;
        if (options_ & D3DXMESH_NPATCHES) common |= D3DUSAGE_NPATCHES;
        if (options_ & D3DXMESH_SOFTWAREPROCESSING) common |= D3DUSAGE_SOFTWAREPROCESSING;
        const auto usage = [&](DWORD write_only, DWORD dynamic) { return common | (options_ & write_only ? D3DUSAGE_WRITEONLY : 0) | (options_ & dynamic ? D3DUSAGE_DYNAMIC : 0); };
        const auto pool = [&](DWORD system, DWORD managed) { return options_ & system ? D3DPOOL_SYSTEMMEM : options_ & managed ? D3DPOOL_MANAGED : D3DPOOL_DEFAULT; };
        Held<IDirect3DVertexBuffer9> vertex_buffer;
        Held<IDirect3DIndexBuffer9> index_buffer;
        HRESULT hr = D3D_OK;
        if (shared) shared->AddRef(), vertex_buffer.object = shared;
        else hr = device_->CreateVertexBuffer(vertices * stride_, usage(D3DXMESH_VB_WRITEONLY, D3DXMESH_VB_DYNAMIC), fvf_, pool(D3DXMESH_VB_SYSTEMMEM, D3DXMESH_VB_MANAGED), &vertex_buffer.object, nullptr);
        if (SUCCEEDED(hr)) hr = device_->CreateIndexBuffer(faces * 3 * (wide() ? 4 : 2), usage(D3DXMESH_IB_WRITEONLY, D3DXMESH_IB_DYNAMIC), wide() ? D3DFMT_INDEX32 : D3DFMT_INDEX16,
                                                           pool(D3DXMESH_IB_SYSTEMMEM, D3DXMESH_IB_MANAGED), &index_buffer.object, nullptr);
        if (SUCCEEDED(hr) && !declaration_.object) hr = device_->CreateVertexDeclaration(layout_.data(), &declaration_.object);
        if (FAILED(hr)) return hr;
        auto attributes = std::make_unique<KitD3dxBlock>(faces * sizeof(DWORD));
        if (!attributes->data()) return E_OUTOFMEMORY;
        std::memset(attributes->data(), 0, faces * sizeof(DWORD));
        vertices_.swap(vertex_buffer), indices_.swap(index_buffer), attributes_.swap(attributes);
        faces_ = faces, count_ = vertices, table_.clear();
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE DrawSubset(DWORD attribute) override
    {
        HRESULT hr = fvf_ ? device_->SetFVF(fvf_) : device_->SetVertexDeclaration(declaration_.object);
        if (SUCCEEDED(hr)) hr = device_->SetStreamSource(0, vertices_.object, 0, stride_);
        if (SUCCEEDED(hr)) hr = device_->SetIndices(indices_.object);
        if (!table_.empty()) {
            for (const D3DXATTRIBUTERANGE &range : table_)
                if (SUCCEEDED(hr) && range.AttribId == attribute && range.FaceCount) hr = device_->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, range.VertexStart, range.VertexCount, range.FaceStart * 3, range.FaceCount);
            return hr;
        }
        const DWORD *of_face = numbers();
        for (DWORD face = 0; SUCCEEDED(hr) && face < faces_; ++face) {
            if (of_face[face] != attribute) continue;
            const DWORD first = face;
            while (face < faces_ && of_face[face] == attribute) ++face;
            hr = device_->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, 0, count_, first * 3, face - first);
        }
        return hr;
    }

    DWORD STDMETHODCALLTYPE GetNumFaces() override { return faces_; }
    DWORD STDMETHODCALLTYPE GetNumVertices() override { return count_; }
    DWORD STDMETHODCALLTYPE GetFVF() override { return fvf_; }
    HRESULT STDMETHODCALLTYPE GetDeclaration(D3DVERTEXELEMENT9 *declaration) override
    {
        if (!declaration) return D3DERR_INVALIDCALL;
        std::memcpy(declaration, layout_.data(), layout_.size() * sizeof layout_[0]);
        return D3D_OK;
    }
    DWORD STDMETHODCALLTYPE GetNumBytesPerVertex() override { return stride_; }
    DWORD STDMETHODCALLTYPE GetOptions() override { return options_; }
    HRESULT STDMETHODCALLTYPE GetDevice(LPDIRECT3DDEVICE9 *device) override { return KitD3dxObject::GetDevice(device); }

    HRESULT STDMETHODCALLTYPE CloneMeshFVF(DWORD options, DWORD fvf, LPDIRECT3DDEVICE9 device, ID3DXMesh **clone) override
    {
        Layout layout;
        if (clone) *clone = nullptr;
        return layout_of(fvf, layout) ? CloneMesh(options, layout.data(), device, clone) : D3DERR_INVALIDCALL;
    }
    HRESULT STDMETHODCALLTYPE CloneMesh(DWORD options, const D3DVERTEXELEMENT9 *declaration, LPDIRECT3DDEVICE9 device, ID3DXMesh **clone) override
    {
        Layout layout;
        if (clone) *clone = nullptr;
        if (!clone || !device || !layout_of(declaration, layout)) return D3DERR_INVALIDCALL;
        Data data;
        HRESULT hr = read(this, data);
        if (FAILED(hr)) return hr;
        const bool share = options & D3DXMESH_VB_SHARE;
        if (share && (!same_layout(layout, layout_) || device != device_)) return D3DERR_INVALIDCALL;
        if (!share) {
            data.set_layout(layout);
            return create(device, options, data, clone);
        }
        Mesh *made = new (std::nothrow) Mesh(device, options, layout);
        if (!made) return E_OUTOFMEMORY;
        hr = made->make(faces_, count_, vertices_.object);
        if (SUCCEEDED(hr)) hr = made->write_faces(data);
        if (FAILED(hr)) return made->Release(), hr;
        *clone = made;
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE GetVertexBuffer(LPDIRECT3DVERTEXBUFFER9 *buffer) override { return give(vertices_.object, buffer); }
    HRESULT STDMETHODCALLTYPE GetIndexBuffer(LPDIRECT3DINDEXBUFFER9 *buffer) override { return give(indices_.object, buffer); }
    HRESULT STDMETHODCALLTYPE LockVertexBuffer(DWORD flags, LPVOID *data) override { return data ? vertices_.object->Lock(0, 0, data, flags) : D3DERR_INVALIDCALL; }
    HRESULT STDMETHODCALLTYPE UnlockVertexBuffer() override { return vertices_.object->Unlock(); }
    HRESULT STDMETHODCALLTYPE LockIndexBuffer(DWORD flags, LPVOID *data) override { return data ? indices_.object->Lock(0, 0, data, flags) : D3DERR_INVALIDCALL; }
    HRESULT STDMETHODCALLTYPE UnlockIndexBuffer() override { return indices_.object->Unlock(); }

    HRESULT STDMETHODCALLTYPE GetAttributeTable(D3DXATTRIBUTERANGE *table, DWORD *count) override
    {
        if (!count) return D3DERR_INVALIDCALL;
        if (table) std::copy_n(table_.begin(), std::min<size_t>(*count, table_.size()), table);
        *count = static_cast<DWORD>(table_.size());
        return D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE ConvertPointRepsToAdjacency(const DWORD *points, DWORD *adjacency) override
    {
        Data data;
        if (!adjacency) return D3DERR_INVALIDCALL;
        const HRESULT hr = read(this, data);
        if (FAILED(hr)) return hr;
        std::vector<DWORD> all(count_);
        for (DWORD i = 0; i < count_; ++i) all[i] = points ? points[i] : i;
        for (DWORD i : data.indices) if (all[i] >= count_) return D3DERR_INVALIDCALL;
        touching(data.indices, all, adjacency);
        return D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE ConvertAdjacencyToPointReps(const DWORD *adjacency, DWORD *points) override
    {
        Data data;
        if (!points) return D3DERR_INVALIDCALL;
        const HRESULT hr = read(this, data);
        if (FAILED(hr)) return hr;
        const std::vector<DWORD> all = points_of(data.indices, adjacency, count_);
        std::copy(all.begin(), all.end(), points);
        return D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE GenerateAdjacency(FLOAT epsilon, DWORD *adjacency) override
    {
        Data data;
        if (!adjacency || !find_position(layout_)) return D3DERR_INVALIDCALL;
        const HRESULT hr = read(this, data);
        if (FAILED(hr)) return hr;
        touching(data.indices, points_within(data, epsilon), adjacency);
        return D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE UpdateSemantics(D3DVERTEXELEMENT9 *declaration) override
    {
        Layout layout;
        Held<IDirect3DVertexDeclaration9> made;
        if (!layout_of(declaration, layout) || D3DXGetDeclVertexSize(layout.data(), 0) != stride_) return D3DERR_INVALIDCALL;
        const HRESULT hr = device_->CreateVertexDeclaration(layout.data(), &made.object);
        if (FAILED(hr)) return hr;
        declaration_.swap(made), layout_ = layout;
        D3DXFVFFromDeclarator(layout_.data(), &fvf_);
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE LockAttributeBuffer(DWORD flags, DWORD **data) override
    {
        if (!data) return D3DERR_INVALIDCALL;
        if (!(flags & D3DLOCK_READONLY)) table_.clear(); /* it says where the faces of each number are */
        *data = numbers();
        ++attribute_locks_;
        return D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE UnlockAttributeBuffer() override { return attribute_locks_ ? --attribute_locks_, D3D_OK : D3DERR_INVALIDCALL; }

    HRESULT STDMETHODCALLTYPE Optimize(DWORD flags, const DWORD *adjacency, DWORD *new_adjacency, DWORD *faces, ID3DXBuffer **vertices, ID3DXMesh **mesh) override
    {
        if (vertices) *vertices = nullptr;
        if (!mesh) return D3DERR_INVALIDCALL;
        *mesh = nullptr;
        Data data;
        HRESULT hr = optimized(flags, adjacency, new_adjacency, faces, vertices, data);
        if (SUCCEEDED(hr)) hr = create(device_, flags & ALL_OPTIONS ? (flags & ALL_OPTIONS) | (options_ & D3DXMESH_32BIT) : options_, data, mesh); /* without any, those of this mesh */
        if (FAILED(hr) && vertices && *vertices) (*vertices)->Release(), *vertices = nullptr;
        return hr;
    }
    HRESULT STDMETHODCALLTYPE OptimizeInplace(DWORD flags, const DWORD *adjacency, DWORD *new_adjacency, DWORD *faces, ID3DXBuffer **vertices) override
    {
        if (vertices) *vertices = nullptr;
        Data data;
        HRESULT hr = optimized(flags, adjacency, new_adjacency, faces, vertices, data);
        if (SUCCEEDED(hr)) hr = replace(data);
        if (FAILED(hr) && vertices && *vertices) (*vertices)->Release(), *vertices = nullptr;
        return hr;
    }
    HRESULT STDMETHODCALLTYPE SetAttributeTable(const D3DXATTRIBUTERANGE *table, DWORD count) override
    {
        if (count && !table) return D3DERR_INVALIDCALL;
        table_.assign(table, table + count);
        return D3D_OK;
    }

    HRESULT replace(const Data &data)
    {
        HRESULT hr = data.count() == count_ && data.faces() == faces_ ? D3D_OK : make(static_cast<DWORD>(data.faces()), static_cast<DWORD>(data.count()));
        if (SUCCEEDED(hr)) hr = write(this, data);
        if (SUCCEEDED(hr)) std::memcpy(numbers(), data.attributes.data(), faces_ * sizeof(DWORD)), table_ = data.table;
        return hr;
    }
    HRESULT write_faces(const Data &data)
    {
        void *to = nullptr;
        const HRESULT hr = LockIndexBuffer(0, &to);
        if (FAILED(hr)) return hr;
        if (wide()) std::memcpy(to, data.indices.data(), data.indices.size() * sizeof(DWORD));
        else for (size_t i = 0; i < data.indices.size(); ++i) static_cast<WORD *>(to)[i] = static_cast<WORD>(data.indices[i]);
        UnlockIndexBuffer();
        std::memcpy(numbers(), data.attributes.data(), faces_ * sizeof(DWORD));
        table_ = data.table;
        return D3D_OK;
    }

private:
    bool wide() const { return options_ & D3DXMESH_32BIT; }
    DWORD *numbers() const { return reinterpret_cast<DWORD *>(attributes_->data()); }
    template <class T> static HRESULT give(T *object, T **out) { return out ? object->AddRef(), *out = object, D3D_OK : D3DERR_INVALIDCALL; }
    HRESULT optimized(DWORD flags, const DWORD *adjacency, DWORD *new_adjacency, DWORD *faces, ID3DXBuffer **vertices, Data &data)
    {
        const DWORD order = D3DXMESHOPT_VERTEXCACHE | D3DXMESHOPT_STRIPREORDER;
        if ((flags & order) == order || !(flags & (order | D3DXMESHOPT_COMPACT | D3DXMESHOPT_ATTRSORT)) || (!adjacency && new_adjacency)) return D3DERR_INVALIDCALL;
        const HRESULT hr = read(this, data);
        if (FAILED(hr)) return hr;
        Orders orders;
        kit_mesh::optimize(data, flags, adjacency, orders);
        if (new_adjacency) std::copy(orders.adjacency.begin(), orders.adjacency.end(), new_adjacency);
        if (faces) std::copy(orders.faces.begin(), orders.faces.end(), faces);
        return vertices ? buffer_of(orders.vertices, vertices) : D3D_OK;
    }

    DWORD options_, fvf_ = 0, faces_ = 0, count_ = 0, attribute_locks_ = 0;
    UINT stride_ = 0;
    Layout layout_;
    Held<IDirect3DVertexBuffer9> vertices_;
    Held<IDirect3DIndexBuffer9> indices_;
    Held<IDirect3DVertexDeclaration9> declaration_;
    std::unique_ptr<KitD3dxBlock> attributes_;
    std::vector<D3DXATTRIBUTERANGE> table_;
};

} // namespace

namespace kit_mesh {

D3DXVECTOR3 Data::position(size_t i) const
{
    const D3DVERTEXELEMENT9 *place = find_position(layout);
    const Four at = place ? read_element(vertex(i), *place) : Four{};
    return {at.v[0], at.v[1], at.v[2]};
}

void Data::set_layout(const Layout &to)
{
    if (same_layout(layout, to)) return;
    const size_t all = count();
    const UINT new_stride = D3DXGetDeclVertexSize(to.data(), 0);
    std::vector<BYTE> moved(all * new_stride);
    for (const D3DVERTEXELEMENT9 &e : to) {
        const D3DVERTEXELEMENT9 *from = e.Stream == 0xff ? nullptr : find(layout, e.Usage, e.UsageIndex);
        for (size_t i = 0; from && i < all; ++i) write_element(moved.data() + i * new_stride, e, read_element(vertex(i), *from));
    }
    layout = to, stride = new_stride, vertices.swap(moved);
}

void Data::order_vertices(const std::vector<DWORD> &old)
{
    std::vector<BYTE> moved(old.size() * stride);
    for (size_t i = 0; i < old.size(); ++i) std::memcpy(moved.data() + i * stride, vertex(old[i]), stride);
    vertices.swap(moved);
}

HRESULT read(ID3DXBaseMesh *mesh, Data &out)
{
    D3DVERTEXELEMENT9 declaration[MAXD3DDECLLENGTH + 1];
    void *at = nullptr;
    if (!mesh) return D3DERR_INVALIDCALL;
    HRESULT hr = mesh->GetDeclaration(declaration);
    if (FAILED(hr) || !layout_of(declaration, out.layout)) return D3DERR_INVALIDCALL;
    const DWORD vertices = mesh->GetNumVertices(), faces = mesh->GetNumFaces();
    out.stride = mesh->GetNumBytesPerVertex();
    hr = mesh->LockVertexBuffer(D3DLOCK_READONLY, &at);
    if (FAILED(hr)) return hr;
    out.vertices.assign(static_cast<const BYTE *>(at), static_cast<const BYTE *>(at) + static_cast<size_t>(vertices) * out.stride);
    mesh->UnlockVertexBuffer();
    hr = mesh->LockIndexBuffer(D3DLOCK_READONLY, &at);
    if (FAILED(hr)) return hr;
    if (mesh->GetOptions() & D3DXMESH_32BIT) out.indices.assign(static_cast<const DWORD *>(at), static_cast<const DWORD *>(at) + static_cast<size_t>(faces) * 3);
    else out.indices.assign(static_cast<const WORD *>(at), static_cast<const WORD *>(at) + static_cast<size_t>(faces) * 3);
    mesh->UnlockIndexBuffer();
    for (DWORD i : out.indices) if (i >= vertices) return D3DXERR_INVALIDMESH;
    ID3DXMesh *whole = nullptr;
    out.attributes.assign(faces, 0);
    if (SUCCEEDED(mesh->QueryInterface(IID_ID3DXMesh, reinterpret_cast<void **>(&whole)))) {
        DWORD *numbers = nullptr;
        if (SUCCEEDED(whole->LockAttributeBuffer(D3DLOCK_READONLY, &numbers))) out.attributes.assign(numbers, numbers + faces), whole->UnlockAttributeBuffer();
        whole->Release();
    }
    DWORD count = 0;
    mesh->GetAttributeTable(nullptr, &count);
    out.table.resize(count);
    if (count) mesh->GetAttributeTable(out.table.data(), &count);
    return D3D_OK;
}

HRESULT write(ID3DXBaseMesh *mesh, const Data &data)
{
    void *to = nullptr;
    HRESULT hr = mesh->LockVertexBuffer(0, &to);
    if (FAILED(hr)) return hr;
    std::memcpy(to, data.vertices.data(), data.vertices.size());
    mesh->UnlockVertexBuffer();
    hr = mesh->LockIndexBuffer(0, &to);
    if (FAILED(hr)) return hr;
    if (mesh->GetOptions() & D3DXMESH_32BIT) std::memcpy(to, data.indices.data(), data.indices.size() * sizeof(DWORD));
    else for (size_t i = 0; i < data.indices.size(); ++i) static_cast<WORD *>(to)[i] = static_cast<WORD>(data.indices[i]);
    return mesh->UnlockIndexBuffer();
}

HRESULT create(IDirect3DDevice9 *device, DWORD options, const Data &data, ID3DXMesh **out)
{
    if (!out) return D3DERR_INVALIDCALL;
    *out = nullptr;
    Mesh *made = device ? new (std::nothrow) Mesh(device, options, data.layout) : nullptr;
    if (!made) return device ? E_OUTOFMEMORY : D3DERR_INVALIDCALL;
    HRESULT hr = made->make(static_cast<DWORD>(data.faces()), static_cast<DWORD>(data.count()));
    if (SUCCEEDED(hr)) hr = made->replace(data);
    if (FAILED(hr)) return made->Release(), hr;
    *out = made;
    return D3D_OK;
}

HRESULT buffer_of(const std::vector<DWORD> &words, ID3DXBuffer **out) { return out ? kit_d3dx_buffer(words.data(), words.size() * sizeof(DWORD), out) : D3D_OK; }

} // namespace kit_mesh

extern "C" HRESULT WINAPI D3DXCreateMesh(DWORD faces, DWORD vertices, DWORD options, const D3DVERTEXELEMENT9 *declaration, LPDIRECT3DDEVICE9 device, LPD3DXMESH *mesh)
{
    Layout layout;
    if (mesh) *mesh = nullptr;
    if (!mesh || !device || !layout_of(declaration, layout) || (options & ~ALL_OPTIONS)) return D3DERR_INVALIDCALL;
    Mesh *made = new (std::nothrow) Mesh(device, options, layout);
    if (!made) return E_OUTOFMEMORY;
    const HRESULT hr = made->make(faces, vertices);
    if (FAILED(hr)) return made->Release(), hr;
    *mesh = made;
    return D3D_OK;
}
extern "C" HRESULT WINAPI D3DXCreateMeshFVF(DWORD faces, DWORD vertices, DWORD options, DWORD fvf, LPDIRECT3DDEVICE9 device, LPD3DXMESH *mesh)
{
    Layout layout;
    if (mesh) *mesh = nullptr;
    return layout_of(fvf, layout) ? D3DXCreateMesh(faces, vertices, options, layout.data(), device, mesh) : D3DERR_INVALIDCALL;
}
