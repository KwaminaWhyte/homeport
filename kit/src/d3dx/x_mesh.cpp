/* Meshes from .x files: written for the kit from Microsoft's description of the templates and of D3DXLoadMeshFromX. */
#include "x_data.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace kit_x {

using xfile::Object;
const Object *target(xfile::File &file, const xfile::Child &child)
{
    if (const auto *inner = std::get_if<std::shared_ptr<Object>>(&child)) return inner->get();
    const auto &to = std::get<xfile::Reference>(child);
    return file.find(to.name.empty() ? nullptr : &to.name, to.id == xfile::NO_ID ? nullptr : &to.id);
}

namespace {

using kit_mesh::Four;
using kit_mesh::Layout;

std::vector<BYTE> bytes_of(const void *data, size_t size) { return {static_cast<const BYTE *>(data), static_cast<const BYTE *>(data) + size}; }

bool read_effect(xfile::File &file, const Object &object, Effect &out)
{
    Data data(object);
    out.file = data.text();
    for (const xfile::Child &child : object.children) {
        const Object *one = target(file, child);
        if (!one) continue;
        Data values(*one);
        Default made;
        /* The templates without "Param" are older ones, which have no name: what they set is not told. */
        if (is(*one, "EffectParamFloats")) {
            made.name = values.text(), made.type = D3DXEDT_FLOATS;
            const DWORD count = values.next<DWORD>();
            if (!values.has(count, 4)) return false;
            std::vector<float> numbers(count);
            for (float &number : numbers) number = values.next<float>();
            made.value = bytes_of(numbers.data(), count * sizeof(float));
        } else if (is(*one, "EffectParamDWord")) {
            made.name = values.text(), made.type = D3DXEDT_DWORD;
            const DWORD number = values.next<DWORD>();
            made.value = bytes_of(&number, sizeof number);
        } else if (is(*one, "EffectParamString")) {
            made.name = values.text(), made.type = D3DXEDT_STRING;
            const std::string text = values.text();
            made.value = bytes_of(text.c_str(), text.size() + 1);
        } else continue;
        if (!values.good) return false;
        out.defaults.push_back(std::move(made));
    }
    return data.good;
}

/* What stands in for an effect: the members of the material by their names. */
Effect effect_of(const Material &material)
{
    Effect out;
    const D3DMATERIAL9 &m = material.colours;
    const auto add = [&](const char *name, const void *value, size_t size) { out.defaults.push_back({name, D3DXEDT_FLOATS, bytes_of(value, size)}); };
    add("Diffuse", &m.Diffuse, 16), add("Power", &m.Power, 4), add("Specular", &m.Specular, 16), add("Emissive", &m.Emissive, 16), add("Ambient", &m.Ambient, 16);
    if (!material.texture.empty()) out.defaults.push_back({"Texture0@Name", D3DXEDT_STRING, bytes_of(material.texture.c_str(), material.texture.size() + 1)});
    return out;
}

bool read_material(xfile::File &file, const Object &object, Material &out, Effect &effect)
{
    Data data(object);
    D3DMATERIAL9 &m = out.colours;
    m.Diffuse = data.next<D3DCOLORVALUE>(); /* no colour of a .x file is the ambient one: that stays 0 */
    m.Power = data.next<float>();
    const auto rgb = [&] { const auto c = data.next<D3DXVECTOR3>(); return D3DCOLORVALUE{c.x, c.y, c.z, 1}; };
    m.Specular = rgb(), m.Emissive = rgb();
    const Object *found = nullptr;
    for (const xfile::Child &child : object.children) {
        const Object *one = target(file, child);
        if (one && is(*one, "TextureFilename")) out.texture = Data(*one).text();
        if (one && is(*one, "EffectInstance")) found = one;
    }
    if (found) return data.good && read_effect(file, *found, effect);
    effect = effect_of(out);
    return data.good;
}

struct Faces { std::vector<DWORD> corners, starts; }; /* the faces' corners one after another, and where each face begins */
bool read_faces(Data &data, Faces &out)
{
    const DWORD count = data.next<DWORD>();
    if (!data.has(count, 4)) return false;
    out.starts.push_back(0);
    for (DWORD i = 0; i < count; ++i) {
        const DWORD corners = data.next<DWORD>();
        if (!data.has(corners, 4)) return false;
        for (DWORD c = 0; c < corners; ++c) out.corners.push_back(data.next<DWORD>());
        out.starts.push_back(static_cast<DWORD>(out.corners.size()));
    }
    return data.good;
}
bool read_vectors(Data &data, std::vector<D3DXVECTOR3> &out)
{
    const DWORD count = data.next<DWORD>();
    if (!data.has(count, 12)) return false;
    out.resize(count);
    for (D3DXVECTOR3 &one : out) one = data.next<D3DXVECTOR3>();
    return true;
}

/* The order that a vertex code asks for, so that a mesh has one if it can. */
int rank(const D3DVERTEXELEMENT9 &e)
{
    switch (e.Usage) {
    case D3DDECLUSAGE_POSITION: case D3DDECLUSAGE_POSITIONT: return e.UsageIndex;
    case D3DDECLUSAGE_BLENDWEIGHT: return 10;
    case D3DDECLUSAGE_BLENDINDICES: return 11;
    case D3DDECLUSAGE_NORMAL: return e.UsageIndex ? 100 : 12;
    case D3DDECLUSAGE_PSIZE: return 13;
    case D3DDECLUSAGE_COLOR: return 20 + e.UsageIndex;
    case D3DDECLUSAGE_TEXCOORD: return 40 + e.UsageIndex;
    default: return 100;
    }
}
size_t size_of(BYTE type)
{
    const D3DVERTEXELEMENT9 one[] = {{0, 0, type, 0, 0, 0}, D3DDECL_END()};
    return type < D3DDECLTYPE_UNUSED ? D3DXGetDeclVertexSize(one, 0) : 0;
}
struct Column { D3DVERTEXELEMENT9 element; std::vector<BYTE> values; }; /* one value for each vertex of the file */

bool read_columns(const Object &object, size_t vertices, std::vector<Column> &out)
{
    Data data(object);
    std::vector<Column> found;
    size_t stride = 0;
    if (is(object, "DeclData")) {
        const DWORD count = data.next<DWORD>();
        if (!data.has(count, 16)) return false;
        for (DWORD i = 0; i < count; ++i) {
            DWORD words[4];
            for (DWORD &word : words) word = data.next<DWORD>();
            D3DVERTEXELEMENT9 e = {0, static_cast<WORD>(stride), static_cast<BYTE>(words[0]), static_cast<BYTE>(words[1]), static_cast<BYTE>(words[2]), static_cast<BYTE>(words[3])};
            if (words[0] >= D3DDECLTYPE_UNUSED || !size_of(e.Type) || stride > 0xffff) return false;
            stride += size_of(e.Type);
            found.push_back({e, {}});
        }
    } else {
        Layout layout;
        const DWORD fvf = data.next<DWORD>();
        if (!kit_mesh::layout_of(fvf | (fvf & D3DFVF_POSITION_MASK ? 0 : D3DFVF_XYZ), layout)) return false;
        const size_t first = fvf & D3DFVF_POSITION_MASK ? 0 : 1; /* the numbers are those behind the place */
        for (size_t i = first; i + 1 < layout.size(); ++i) {
            layout[i].Offset = static_cast<WORD>(stride);
            stride += size_of(layout[i].Type);
            found.push_back({layout[i], {}});
        }
    }
    const DWORD words = data.next<DWORD>();
    if (!data.has(words, 4) || static_cast<uint64_t>(words) * 4 < static_cast<uint64_t>(stride) * vertices) return false;
    std::vector<BYTE> all;
    all.reserve(words * 4);
    for (DWORD i = 0; i < words; ++i) {
        const DWORD word = data.next<DWORD>();
        const auto *at = reinterpret_cast<const BYTE *>(&word);
        all.insert(all.end(), at, at + 4);
    }
    for (Column &column : found) {
        const size_t size = size_of(column.element.Type);
        for (size_t v = 0; v < vertices; ++v) {
            const BYTE *at = &all[v * stride + column.element.Offset];
            column.values.insert(column.values.end(), at, at + size);
        }
        const auto same = [&](const Column &other) { return other.element.Usage == column.element.Usage && other.element.UsageIndex == column.element.UsageIndex; };
        out.erase(std::remove_if(out.begin(), out.end(), same), out.end());
        out.push_back(std::move(column));
    }
    return true;
}
template <class T> void add_column(std::vector<Column> &out, BYTE type, BYTE usage, const std::vector<T> &values)
{
    for (const Column &one : out) if (one.element.Usage == usage && !one.element.UsageIndex) return; /* a declaration in the file is the better one */
    out.push_back({{0, 0, type, 0, usage, 0}, bytes_of(values.data(), values.size() * sizeof(T))});
}

bool read_materials(xfile::File &file, const Object &object, size_t faces, std::vector<DWORD> &of_face, Mesh &out)
{
    Data data(object);
    const DWORD materials = data.next<DWORD>(), count = data.next<DWORD>();
    if (!data.has(count, 4)) return false;
    for (DWORD i = 0; i < count; ++i) of_face.push_back(data.next<DWORD>());
    of_face.resize(faces, of_face.empty() ? 0 : of_face.back()); /* one number for all is common */
    for (const xfile::Child &child : object.children) {
        const Object *one = target(file, child);
        if (!one || !is(*one, "Material")) continue;
        Material material;
        Effect effect;
        if (!read_material(file, *one, material, effect)) return false;
        out.materials.push_back(std::move(material)), out.effects.push_back(std::move(effect));
    }
    while (out.materials.size() < std::min<DWORD>(materials, 0xffff)) out.materials.emplace_back(), out.effects.push_back(effect_of({}));
    return true;
}

} // namespace

HRESULT mesh_from(xfile::File &file, const Object &object, Mesh &out)
{
    std::vector<D3DXVECTOR3> places, normals;
    Faces faces, of_normals;
    Data data(object);
    if (!read_vectors(data, places) || !read_faces(data, faces)) return D3DXERR_INVALIDDATA;
    const size_t vertices = places.size(), count = faces.starts.size() - 1;
    for (DWORD corner : faces.corners) if (corner >= vertices) return D3DXERR_INVALIDDATA;

    std::vector<Column> columns; /* from the file's declaration */
    std::vector<DWORD> materials(count), original;
    std::vector<D3DXVECTOR2> texture;
    std::vector<DWORD> colours;
    for (const xfile::Child &child : object.children) {
        const Object *one = target(file, child);
        if (!one) continue;
        Data values(*one);
        if (is(*one, "MeshNormals")) {
            if (!read_vectors(values, normals) || !read_faces(values, of_normals) || of_normals.starts != faces.starts) return D3DXERR_INVALIDDATA;
            for (DWORD corner : of_normals.corners) if (corner >= normals.size()) return D3DXERR_INVALIDDATA;
        } else if (is(*one, "MeshTextureCoords")) {
            const DWORD n = values.next<DWORD>();
            if (!values.has(n, 8)) return D3DXERR_INVALIDDATA;
            for (DWORD i = 0; i < n; ++i) texture.push_back(values.next<D3DXVECTOR2>());
            texture.resize(vertices);
        } else if (is(*one, "MeshVertexColors")) {
            const DWORD n = values.next<DWORD>();
            if (!values.has(n, 20)) return D3DXERR_INVALIDDATA;
            colours.assign(vertices, 0xffffffff);
            for (DWORD i = 0; i < n; ++i) {
                const DWORD at = values.next<DWORD>();
                const auto c = values.next<D3DCOLORVALUE>();
                const auto byte = [](float v) { return static_cast<DWORD>(std::lround(std::clamp(v, 0.f, 1.f) * 255)); };
                if (at < vertices) colours[at] = byte(c.a) << 24 | byte(c.r) << 16 | byte(c.g) << 8 | byte(c.b);
            }
        } else if (is(*one, "MeshMaterialList")) {
            materials.clear(), out.materials.clear(), out.effects.clear();
            if (!read_materials(file, *one, count, materials, out)) return D3DXERR_INVALIDDATA;
        } else if (is(*one, "DeclData") || is(*one, "FVFData")) {
            if (!read_columns(*one, vertices, columns)) return D3DXERR_INVALIDDATA;
        } else if (is(*one, "VertexDuplicationIndices")) {
            const DWORD n = values.next<DWORD>();
            values.next<DWORD>();
            if (n != vertices || !values.has(n, 4)) continue;
            for (DWORD i = 0; i < n; ++i) original.push_back(values.next<DWORD>());
        } else if (is(*one, "XSkinMeshHeader")) out.skinned = true;
        else if (is(*one, "SkinWeights")) {
            Bone bone;
            bone.name = values.text();
            const DWORD n = values.next<DWORD>();
            if (!values.has(n, 8)) return D3DXERR_INVALIDDATA;
            for (DWORD i = 0; i < n; ++i) bone.vertices.push_back(values.next<DWORD>());
            for (DWORD i = 0; i < n; ++i) bone.weights.push_back(values.next<float>());
            bone.offset = values.next<D3DXMATRIX>();
            if (!values.good || std::any_of(bone.vertices.begin(), bone.vertices.end(), [&](DWORD v) { return v >= vertices; })) return D3DXERR_INVALIDDATA;
            out.bones.push_back(std::move(bone)), out.skinned = true;
        }
    }
    if (!colours.empty()) add_column(columns, D3DDECLTYPE_D3DCOLOR, D3DDECLUSAGE_COLOR, colours);
    if (!texture.empty()) add_column(columns, D3DDECLTYPE_FLOAT2, D3DDECLUSAGE_TEXCOORD, texture);
    if (!normals.empty()) columns.erase(std::remove_if(columns.begin(), columns.end(), [](const Column &c) { return c.element.Usage == D3DDECLUSAGE_NORMAL && !c.element.UsageIndex; }), columns.end());
    if (!normals.empty()) columns.push_back({{0, 0, D3DDECLTYPE_FLOAT3, 0, D3DDECLUSAGE_NORMAL, 0}, {}});
    columns.erase(std::remove_if(columns.begin(), columns.end(), [](const Column &c) { return c.element.Usage == D3DDECLUSAGE_POSITION && !c.element.UsageIndex; }), columns.end());
    columns.push_back({{0, 0, D3DDECLTYPE_FLOAT3, 0, D3DDECLUSAGE_POSITION, 0}, bytes_of(places.data(), places.size() * sizeof places[0])});
    std::stable_sort(columns.begin(), columns.end(), [](const Column &a, const Column &b) { return rank(a.element) < rank(b.element); });
    Layout layout;
    size_t stride = 0;
    for (Column &column : columns) {
        column.element.Offset = static_cast<WORD>(stride);
        layout.push_back(column.element);
        stride += size_of(column.element.Type);
    }
    layout.push_back({0xff, 0, D3DDECLTYPE_UNUSED, 0, 0, 0});
    Layout checked;
    if (!kit_mesh::layout_of(layout.data(), checked)) return D3DXERR_INVALIDDATA;

    /* A vertex has one normal: one that the file gives several is there once for each. Those come behind all the file's. */
    const size_t at_normal = normals.empty() ? 0 : kit_mesh::find(layout, D3DDECLUSAGE_NORMAL)->Offset;
    std::vector<DWORD> from(vertices);
    for (size_t i = 0; i < vertices; ++i) from[i] = static_cast<DWORD>(i);
    std::vector<DWORD> normal_of(vertices, UNUSED32), corners = faces.corners;
    std::map<std::pair<DWORD, DWORD>, DWORD> more;
    for (size_t i = 0; !normals.empty() && i < corners.size(); ++i) {
        const DWORD vertex = corners[i], normal = of_normals.corners[i];
        DWORD &first = normal_of[vertex];
        if (first == UNUSED32) first = normal;
        if (first == normal || !std::memcmp(&normals[first], &normals[normal], sizeof normals[0])) continue;
        const auto [found, added] = more.try_emplace({vertex, normal}, static_cast<DWORD>(from.size()));
        if (added) from.push_back(vertex), normal_of.push_back(normal);
        corners[i] = found->second;
    }
    kit_mesh::Data &made = out.data;
    made.layout = layout, made.stride = static_cast<UINT>(stride);
    made.vertices.assign(from.size() * stride, 0);
    for (const Column &column : columns) {
        if (column.values.empty()) continue;
        const size_t size = size_of(column.element.Type);
        for (size_t i = 0; i < from.size(); ++i) std::memcpy(made.vertex(i) + column.element.Offset, &column.values[from[i] * size], size);
    }
    for (size_t i = 0; !normals.empty() && i < from.size(); ++i) if (normal_of[i] != UNUSED32) std::memcpy(made.vertex(i) + at_normal, &normals[normal_of[i]], sizeof normals[0]);
    for (size_t f = 0; f < count; ++f) {
        for (DWORD c = faces.starts[f] + 2; c < faces.starts[f + 1]; ++c) {
            made.indices.insert(made.indices.end(), {corners[faces.starts[f]], corners[c - 1], corners[c]});
            made.attributes.push_back(materials[f]);
        }
    }
    if (original.empty()) out.same = kit_mesh::points_within(made, 0);
    else {
        std::map<DWORD, DWORD> first;
        for (size_t i = 0; i < from.size(); ++i) out.same.push_back(first.try_emplace(original[from[i]], static_cast<DWORD>(i)).first->second);
    }
    for (Bone &bone : out.bones) {
        std::vector<std::vector<DWORD>> copies(from.size() > vertices ? vertices : 0);
        for (size_t i = vertices; i < from.size(); ++i) copies[from[i]].push_back(static_cast<DWORD>(i));
        const size_t told = bone.vertices.size();
        for (size_t i = 0; !copies.empty() && i < told; ++i) for (DWORD copy : copies[bone.vertices[i]]) bone.vertices.push_back(copy), bone.weights.push_back(bone.weights[i]);
    }
    return D3D_OK;
}

HRESULT pack(const std::vector<Material> &materials, ID3DXBuffer **out)
{
    if (!out) return D3D_OK;
    KitD3dxPacked packed;
    std::vector<size_t> names;
    for (const Material &one : materials) packed.put(&one.colours, sizeof one.colours), names.push_back(packed.pointer());
    for (size_t i = 0; i < materials.size(); ++i) if (!materials[i].texture.empty()) packed.text(names[i], materials[i].texture);
    return packed.give(out);
}
HRESULT pack(const std::vector<Effect> &effects, ID3DXBuffer **out)
{
    if (!out) return D3D_OK;
    KitD3dxPacked packed;
    std::vector<std::pair<size_t, size_t>> places;
    for (const Effect &one : effects) {
        const size_t name = packed.pointer();
        packed.put(static_cast<DWORD>(one.defaults.size()));
        places.push_back({name, packed.pointer()});
    }
    for (size_t i = 0; i < effects.size(); ++i) {
        const Effect &one = effects[i];
        if (!one.file.empty()) packed.text(places[i].first, one.file);
        if (one.defaults.empty()) continue;
        packed.align(), packed.points_here(places[i].second);
        std::vector<std::pair<size_t, size_t>> inner;
        for (const Default &value : one.defaults) {
            const size_t name = packed.pointer();
            packed.put(value.type), packed.put(static_cast<DWORD>(value.value.size()));
            inner.push_back({name, packed.pointer()});
        }
        for (size_t d = 0; d < one.defaults.size(); ++d) {
            packed.text(inner[d].first, one.defaults[d].name);
            packed.align(), packed.points_here(inner[d].second), packed.put(one.defaults[d].value.data(), one.defaults[d].value.size());
        }
    }
    return packed.give(out);
}

HRESULT give(const Mesh &from, DWORD options, IDirect3DDevice9 *device, ID3DXBuffer **adjacency, ID3DXBuffer **materials, ID3DXBuffer **effects, DWORD *count, ID3DXSkinInfo **skin, ID3DXMesh **mesh)
{
    if (!from.data.faces() || !from.data.count()) return D3DXERR_LOADEDMESHASNODATA;
    /* More vertices than 16 bits can name are possible all the same. */
    if (from.data.count() > 0xffff) options |= D3DXMESH_32BIT;
    ID3DXMesh *made = nullptr;
    ID3DXSkinInfo *skinned = nullptr;
    ID3DXBuffer *buffers[3] = {};
    HRESULT hr = kit_mesh::create(device, options, from.data, &made);
    if (SUCCEEDED(hr) && adjacency) {
        std::vector<DWORD> neighbours(from.data.indices.size());
        kit_mesh::touching(from.data.indices, from.same, neighbours.data());
        hr = kit_mesh::buffer_of(neighbours, &buffers[0]);
    }
    if (SUCCEEDED(hr) && materials && !from.materials.empty()) hr = pack(from.materials, &buffers[1]);
    if (SUCCEEDED(hr) && effects && !from.effects.empty()) hr = pack(from.effects, &buffers[2]);
    if (SUCCEEDED(hr) && skin && from.skinned) {
        hr = D3DXCreateSkinInfo(static_cast<DWORD>(from.data.count()), from.data.layout.data(), static_cast<DWORD>(from.bones.size()), &skinned);
        for (DWORD i = 0; SUCCEEDED(hr) && i < from.bones.size(); ++i) {
            const Bone &bone = from.bones[i];
            hr = skinned->SetBoneInfluence(i, static_cast<DWORD>(bone.vertices.size()), bone.vertices.data(), bone.weights.data());
            if (SUCCEEDED(hr)) hr = skinned->SetBoneName(i, bone.name.c_str());
            if (SUCCEEDED(hr)) hr = skinned->SetBoneOffsetMatrix(i, &bone.offset);
        }
    }
    if (FAILED(hr)) {
        for (ID3DXBuffer *buffer : buffers) if (buffer) buffer->Release();
        if (skinned) skinned->Release();
        if (made) made->Release();
        return hr;
    }
    if (adjacency) *adjacency = buffers[0];
    if (materials) *materials = buffers[1];
    if (effects) *effects = buffers[2];
    if (skin) *skin = skinned;
    if (count) *count = static_cast<DWORD>(from.materials.size());
    *mesh = made;
    return hr;
}

namespace {

/* All meshes become one, each moved by the frames that it is in. */
struct Collapse {
    xfile::File &file;
    std::vector<Mesh> meshes;

    HRESULT look(const Object &object, const D3DXMATRIX &place, int depth)
    {
        if (is(object, "Mesh")) {
            Mesh one;
            HRESULT hr = mesh_from(file, object, one);
            if (FAILED(hr)) return hr;
            if (one.data.faces()) move(one.data, place), meshes.push_back(std::move(one));
            return hr;
        }
        if (!is(object, "Frame") || depth > 1000) return D3D_OK;
        D3DXMATRIX whole = place;
        for (const xfile::Child &child : object.children) {
            const Object *one = target(file, child);
            if (!one || !is(*one, "FrameTransformMatrix")) continue;
            const auto own = Data(*one).next<D3DXMATRIX>();
            D3DXMatrixMultiply(&whole, &own, &place);
        }
        for (const xfile::Child &child : object.children) {
            const Object *one = target(file, child);
            if (!one) continue;
            if (HRESULT hr = look(*one, whole, depth + 1); FAILED(hr)) return hr;
        }
        return D3D_OK;
    }
    static void move(kit_mesh::Data &data, const D3DXMATRIX &place)
    {
        if (D3DXMatrixIsIdentity(&place)) return;
        D3DXMATRIX turned;
        if (!D3DXMatrixInverse(&turned, nullptr, &place)) turned = place;
        else D3DXMatrixTranspose(&turned, &turned);
        const auto *position = kit_mesh::find_position(data.layout);
        for (const D3DVERTEXELEMENT9 &e : data.layout) {
            const bool direction = e.Usage == D3DDECLUSAGE_NORMAL || e.Usage == D3DDECLUSAGE_TANGENT || e.Usage == D3DDECLUSAGE_BINORMAL;
            if (e.Stream == 0xff || (!direction && &e != position)) continue;
            for (size_t i = 0; i < data.count(); ++i) {
                Four value = kit_mesh::read_element(data.vertex(i), e);
                D3DXVECTOR3 v = {value.v[0], value.v[1], value.v[2]};
                if (!direction) D3DXVec3TransformCoord(&v, &v, &place);
                else D3DXVec3TransformNormal(&v, &v, e.Usage == D3DDECLUSAGE_NORMAL ? &turned : &place), D3DXVec3Normalize(&v, &v);
                value.v[0] = v.x, value.v[1] = v.y, value.v[2] = v.z;
                kit_mesh::write_element(data.vertex(i), e, value);
            }
        }
    }
    void join(Mesh &out)
    {
        out = std::move(meshes[0]);
        if (meshes.size() == 1) return;
        const bool any = std::any_of(meshes.begin() + 1, meshes.end(), [](const Mesh &m) { return !m.materials.empty(); }) || !out.materials.empty();
        const auto complete = [&](Mesh &m) { if (any && m.materials.empty()) m.materials.emplace_back(), m.effects.push_back(effect_of({})); };
        std::vector<Column> all;
        const auto collect = [&](const Mesh &m) {
            for (const D3DVERTEXELEMENT9 &e : m.data.layout) {
                const auto same = [&](const Column &c) { return c.element.Usage == e.Usage && c.element.UsageIndex == e.UsageIndex; };
                if (e.Stream != 0xff && std::none_of(all.begin(), all.end(), same)) all.push_back({e, {}});
            }
        };
        collect(out);
        for (size_t i = 1; i < meshes.size(); ++i) collect(meshes[i]);
        std::stable_sort(all.begin(), all.end(), [](const Column &a, const Column &b) { return rank(a.element) < rank(b.element); });
        Layout layout;
        size_t stride = 0;
        for (Column &column : all) column.element.Offset = static_cast<WORD>(stride), stride += size_of(column.element.Type), layout.push_back(column.element);
        layout.push_back({0xff, 0, D3DDECLTYPE_UNUSED, 0, 0, 0});
        out.data.set_layout(layout), complete(out), out.bones.clear(), out.skinned = false; /* the bones are named for one mesh */
        for (size_t i = 1; i < meshes.size(); ++i) {
            Mesh &one = meshes[i];
            one.data.set_layout(layout), complete(one);
            const DWORD first = static_cast<DWORD>(out.data.count()), material = static_cast<DWORD>(out.materials.size());
            out.data.vertices.insert(out.data.vertices.end(), one.data.vertices.begin(), one.data.vertices.end());
            for (DWORD index : one.data.indices) out.data.indices.push_back(index + first);
            for (DWORD attribute : one.data.attributes) out.data.attributes.push_back(attribute + material);
            for (DWORD same : one.same) out.same.push_back(same + first);
            out.materials.insert(out.materials.end(), one.materials.begin(), one.materials.end());
            out.effects.insert(out.effects.end(), one.effects.begin(), one.effects.end());
        }
    }
};

struct Outs { ID3DXBuffer **adjacency, **materials, **effects; DWORD *count; ID3DXSkinInfo **skin; ID3DXMesh **mesh; };
void clear(const Outs &out)
{
    if (out.adjacency) *out.adjacency = nullptr;
    if (out.materials) *out.materials = nullptr;
    if (out.effects) *out.effects = nullptr;
    if (out.count) *out.count = 0;
    if (out.skin) *out.skin = nullptr;
    if (out.mesh) *out.mesh = nullptr;
}
HRESULT load(std::vector<uint8_t> bytes, DWORD options, IDirect3DDevice9 *device, const Outs &out)
{
    std::shared_ptr<Source> source;
    if (HRESULT hr = open(known_templates(), std::move(bytes), source); FAILED(hr)) return hr;
    Collapse all = {source->file, {}};
    D3DXMATRIX same;
    D3DXMatrixIdentity(&same);
    Object *object = nullptr;
    xfile::Problem problem = xfile::FINE;
    for (size_t i = 0; !(problem = source->file.at(i, &object)); ++i) if (HRESULT hr = all.look(*object, same, 0); FAILED(hr)) return hr;
    if (problem != xfile::NO_MORE_OBJECTS) return code(problem);
    if (all.meshes.empty()) return D3DXERR_LOADEDMESHASNODATA;
    Mesh whole;
    all.join(whole);
    return give(whole, options, device, out.adjacency, out.materials, out.effects, out.count, out.skin, out.mesh);
}
HRESULT load(ID3DXFileData *object, DWORD options, IDirect3DDevice9 *device, const Outs &out)
{
    Place place;
    clear(out);
    if (!object || !device || !out.mesh || !place_of(object, place)) return D3DERR_INVALIDCALL;
    if (!is(*place.object, "Mesh")) return D3DXERR_INVALIDDATA;
    Mesh mesh;
    const HRESULT hr = mesh_from(place.source->file, *place.object, mesh);
    return FAILED(hr) ? hr : give(mesh, options, device, out.adjacency, out.materials, out.effects, out.count, out.skin, out.mesh);
}
template <class C> HRESULT load_file(const C *name, DWORD options, IDirect3DDevice9 *device, const Outs &out)
{
    std::vector<uint8_t> bytes;
    clear(out);
    if (!name || !device || !out.mesh) return D3DERR_INVALIDCALL;
    const HRESULT hr = read_file(name, bytes);
    return FAILED(hr) ? hr : load(std::move(bytes), options, device, out);
}

} // namespace
} // namespace kit_x

extern "C" {

HRESULT WINAPI D3DXLoadMeshFromXA(LPCSTR file, DWORD options, LPDIRECT3DDEVICE9 device, LPD3DXBUFFER *adjacency, LPD3DXBUFFER *materials, LPD3DXBUFFER *effects, DWORD *count, LPD3DXMESH *mesh)
{
    return kit_x::load_file(file, options, device, {adjacency, materials, effects, count, nullptr, mesh});
}
HRESULT WINAPI D3DXLoadMeshFromXW(LPCWSTR file, DWORD options, LPDIRECT3DDEVICE9 device, LPD3DXBUFFER *adjacency, LPD3DXBUFFER *materials, LPD3DXBUFFER *effects, DWORD *count, LPD3DXMESH *mesh)
{
    return kit_x::load_file(file, options, device, {adjacency, materials, effects, count, nullptr, mesh});
}
HRESULT WINAPI D3DXLoadMeshFromXInMemory(LPCVOID memory, DWORD size, DWORD options, LPDIRECT3DDEVICE9 device, LPD3DXBUFFER *adjacency, LPD3DXBUFFER *materials, LPD3DXBUFFER *effects,
                                         DWORD *count, LPD3DXMESH *mesh)
{
    const kit_x::Outs out = {adjacency, materials, effects, count, nullptr, mesh};
    kit_x::clear(out);
    if (!memory || !size || !device || !mesh) return D3DERR_INVALIDCALL;
    return kit_x::load({static_cast<const uint8_t *>(memory), static_cast<const uint8_t *>(memory) + size}, options, device, out);
}
HRESULT WINAPI D3DXLoadMeshFromXResource(HMODULE module, LPCSTR name, LPCSTR type, DWORD options, LPDIRECT3DDEVICE9 device, LPD3DXBUFFER *adjacency, LPD3DXBUFFER *materials,
                                         LPD3DXBUFFER *effects, DWORD *count, LPD3DXMESH *mesh)
{
    const HRSRC found = FindResourceA(module, name, type);
    if (found) return D3DXLoadMeshFromXInMemory(LockResource(LoadResource(module, found)), SizeofResource(module, found), options, device, adjacency, materials, effects, count, mesh);
    kit_x::clear({adjacency, materials, effects, count, nullptr, mesh});
    return D3DXFERR_RESOURCENOTFOUND;
}
HRESULT WINAPI D3DXLoadMeshFromXof(LPD3DXFILEDATA object, DWORD options, LPDIRECT3DDEVICE9 device, LPD3DXBUFFER *adjacency, LPD3DXBUFFER *materials, LPD3DXBUFFER *effects, DWORD *count,
                                   LPD3DXMESH *mesh)
{
    return kit_x::load(object, options, device, {adjacency, materials, effects, count, nullptr, mesh});
}
HRESULT WINAPI D3DXLoadSkinMeshFromXof(LPD3DXFILEDATA object, DWORD options, LPDIRECT3DDEVICE9 device, LPD3DXBUFFER *adjacency, LPD3DXBUFFER *materials, LPD3DXBUFFER *effects, DWORD *count,
                                       LPD3DXSKININFO *skin, LPD3DXMESH *mesh)
{
    return kit_x::load(object, options, device, {adjacency, materials, effects, count, skin, mesh});
}

} // extern "C"
