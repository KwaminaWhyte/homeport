/* Meshes into .x files. */
#include "x_data.h"

#include <cstring>

namespace kit_x {

using xfile::put;

namespace {

std::shared_ptr<xfile::Object> child(xfile::Object &parent, const char *type)
{
    auto made = make(type);
    parent.children.emplace_back(made);
    return made;
}
void put_vector(xfile::Object &to, const kit_mesh::Four &value) { put(to, value.v, 12); }

void put_effect(xfile::Object &to, const D3DXEFFECTINSTANCE &effect)
{
    const auto made = child(to, "EffectInstance");
    put(*made, std::string(effect.pEffectFilename ? effect.pEffectFilename : ""));
    for (DWORD i = 0; effect.pDefaults && i < effect.NumDefaults; ++i) {
        const D3DXEFFECTDEFAULT &value = effect.pDefaults[i];
        const std::string name = value.pParamName ? value.pParamName : "";
        const auto *data = static_cast<const char *>(value.pValue);
        if (!data) continue;
        if (value.Type == D3DXEDT_STRING) {
            const auto one = child(*made, "EffectParamString");
            put(*one, name), put(*one, std::string(data, strnlen(data, value.NumBytes)));
        } else if (value.Type == D3DXEDT_FLOATS) {
            const auto one = child(*made, "EffectParamFloats");
            put(*one, name), put(*one, value.NumBytes / 4), put(*one, data, value.NumBytes / 4 * 4);
        } else if (value.Type == D3DXEDT_DWORD && value.NumBytes >= 4) {
            const auto one = child(*made, "EffectParamDWord");
            put(*one, name), put(*one, data, 4);
        }
    }
}

} // namespace

HRESULT object_of(ID3DXBaseMesh *mesh, const DWORD *numbers, const DWORD *adjacency, const D3DXMATERIAL *materials, const D3DXEFFECTINSTANCE *effects, DWORD count, ID3DXSkinInfo *skin,
                  const std::string &name, std::shared_ptr<xfile::Object> &out)
{
    kit_mesh::Data data;
    if (HRESULT hr = kit_mesh::read(mesh, data); FAILED(hr)) return hr;
    const size_t vertices = data.count(), faces = data.faces();
    const auto words = [](xfile::Object &to, const std::vector<DWORD> &values) { put(to, values.data(), values.size() * 4); };
    const auto shape = [&](xfile::Object &to) { /* each face: 3 and its corners */
        std::vector<DWORD> all = {static_cast<DWORD>(faces)};
        for (size_t f = 0; f < faces; ++f) all.insert(all.end(), {3, data.indices[f * 3], data.indices[f * 3 + 1], data.indices[f * 3 + 2]});
        words(to, all);
    };
    out = make("Mesh", name);
    const D3DVERTEXELEMENT9 *position = kit_mesh::find_position(data.layout);
    if (!position) return D3DXERR_INVALIDMESH;
    put(*out, static_cast<DWORD>(vertices));
    for (size_t i = 0; i < vertices; ++i) put_vector(*out, kit_mesh::read_element(data.vertex(i), *position));
    shape(*out);

    /* What has a template of its own goes there, and what that would change into a declaration. */
    std::vector<D3DVERTEXELEMENT9> rest;
    for (const D3DVERTEXELEMENT9 &e : data.layout) {
        if (e.Stream == 0xff || (&e == position && e.Type == D3DDECLTYPE_FLOAT3)) continue;
        if (&e == position) { rest.push_back(e); continue; }
        if (!e.UsageIndex && e.Usage == D3DDECLUSAGE_NORMAL && e.Type == D3DDECLTYPE_FLOAT3) {
            const auto to = child(*out, "MeshNormals");
            put(*to, static_cast<DWORD>(vertices));
            for (size_t i = 0; i < vertices; ++i) put_vector(*to, kit_mesh::read_element(data.vertex(i), e));
            shape(*to);
        } else if (!e.UsageIndex && e.Usage == D3DDECLUSAGE_TEXCOORD && e.Type == D3DDECLTYPE_FLOAT2) {
            const auto to = child(*out, "MeshTextureCoords");
            put(*to, static_cast<DWORD>(vertices));
            for (size_t i = 0; i < vertices; ++i) put(*to, data.vertex(i) + e.Offset, 8);
        } else if (!e.UsageIndex && e.Usage == D3DDECLUSAGE_COLOR && e.Type == D3DDECLTYPE_D3DCOLOR) {
            const auto to = child(*out, "MeshVertexColors");
            put(*to, static_cast<DWORD>(vertices));
            for (size_t i = 0; i < vertices; ++i) put(*to, static_cast<DWORD>(i)), put(*to, kit_mesh::read_element(data.vertex(i), e).v, 16);
        } else rest.push_back(e);
    }
    if (!rest.empty()) {
        const auto to = child(*out, "DeclData");
        std::vector<BYTE> all;
        put(*to, static_cast<DWORD>(rest.size()));
        for (const D3DVERTEXELEMENT9 &e : rest) words(*to, {e.Type, e.Method, e.Usage, e.UsageIndex});
        for (size_t i = 0; i < vertices; ++i) {
            for (const D3DVERTEXELEMENT9 &e : rest) {
                const D3DVERTEXELEMENT9 one[] = {{0, 0, e.Type, 0, 0, 0}, D3DDECL_END()};
                const BYTE *at = data.vertex(i) + e.Offset;
                all.insert(all.end(), at, at + D3DXGetDeclVertexSize(one, 0));
            }
        }
        put(*to, static_cast<DWORD>(all.size() / 4)), put(*to, all.data(), all.size());
    }
    std::vector<DWORD> attributes(faces);
    if (numbers) attributes.assign(numbers, numbers + faces);
    DWORD most = count;
    for (DWORD attribute : attributes) most = std::max<DWORD>(most, attribute == UNUSED32 ? 0 : attribute + 1);
    if (count || most > 1) {
        const auto to = child(*out, "MeshMaterialList");
        put(*to, most), put(*to, static_cast<DWORD>(faces)), words(*to, attributes);
        for (DWORD i = 0; i < count; ++i) {
            const auto one = child(*to, "Material");
            const D3DMATERIAL9 m = materials ? materials[i].MatD3D : D3DMATERIAL9{};
            put(*one, &m.Diffuse, 16), put(*one, m.Power), put(*one, &m.Specular, 12), put(*one, &m.Emissive, 12);
            if (materials && materials[i].pTextureFilename && *materials[i].pTextureFilename) put(*child(*one, "TextureFilename"), std::string(materials[i].pTextureFilename));
            if (effects) put_effect(*one, effects[i]);
        }
    }
    if (adjacency) {
        const std::vector<DWORD> points = kit_mesh::points_of(data.indices, adjacency, vertices);
        DWORD own = 0;
        for (size_t i = 0; i < points.size(); ++i) own += points[i] == i;
        const auto to = child(*out, "VertexDuplicationIndices");
        put(*to, static_cast<DWORD>(vertices)), put(*to, own), words(*to, points);
    }
    if (skin) {
        DWORD per_vertex = 0, per_face = 0;
        const DWORD bones = skin->GetNumBones();
        std::vector<std::vector<DWORD>> of(vertices);
        std::vector<std::shared_ptr<xfile::Object>> all;
        for (DWORD bone = 0; bone < bones; ++bone) {
            const DWORD n = skin->GetNumBoneInfluences(bone);
            std::vector<DWORD> which(n);
            std::vector<float> weights(n);
            if (n) skin->GetBoneInfluence(bone, which.data(), weights.data());
            for (DWORD v : which) if (v < vertices) of[v].push_back(bone);
            const auto one = make("SkinWeights");
            const char *called = skin->GetBoneName(bone);
            put(*one, std::string(called ? called : "")), put(*one, n), words(*one, which), put(*one, weights.data(), n * 4), put(*one, skin->GetBoneOffsetMatrix(bone), 64);
            all.push_back(one);
        }
        for (const auto &one : of) per_vertex = std::max<DWORD>(per_vertex, static_cast<DWORD>(one.size()));
        for (size_t f = 0; f < faces; ++f) {
            std::vector<DWORD> in;
            for (int c = 0; c < 3; ++c) for (DWORD bone : of[data.indices[f * 3 + static_cast<size_t>(c)]]) if (std::find(in.begin(), in.end(), bone) == in.end()) in.push_back(bone);
            per_face = std::max<DWORD>(per_face, static_cast<DWORD>(in.size()));
        }
        const WORD header[] = {static_cast<WORD>(per_vertex), static_cast<WORD>(per_face), static_cast<WORD>(bones)};
        put(*child(*out, "XSkinMeshHeader"), header, sizeof header);
        for (const auto &one : all) out->children.emplace_back(one);
    }
    return D3D_OK;
}

namespace {

HRESULT save(HANDLE file, ID3DXMesh *mesh, const DWORD *adjacency, const D3DXMATERIAL *materials, const D3DXEFFECTINSTANCE *effects, DWORD count, DWORD format)
{
    std::shared_ptr<xfile::Object> object;
    std::vector<uint8_t> bytes;
    DWORD *numbers = nullptr;
    HRESULT hr = mesh->LockAttributeBuffer(D3DLOCK_READONLY, &numbers);
    if (SUCCEEDED(hr)) hr = object_of(mesh, numbers, adjacency, materials, effects, count, nullptr, {}, object), mesh->UnlockAttributeBuffer();
    if (SUCCEEDED(hr)) hr = file_of({object}, format, bytes);
    if (SUCCEEDED(hr)) return write_file(file, bytes);
    if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
    return hr;
}

} // namespace
} // namespace kit_x

extern "C" HRESULT WINAPI D3DXSaveMeshToXA(LPCSTR file, LPD3DXMESH mesh, const DWORD *adjacency, const D3DXMATERIAL *materials, const D3DXEFFECTINSTANCE *effects, DWORD count, DWORD format)
{
    if (!file || !mesh || (count && !materials) || format > 3) return D3DERR_INVALIDCALL;
    return kit_x::save(CreateFileA(file, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr), mesh, adjacency, materials, effects, count, format);
}
extern "C" HRESULT WINAPI D3DXSaveMeshToXW(LPCWSTR file, LPD3DXMESH mesh, const DWORD *adjacency, const D3DXMATERIAL *materials, const D3DXEFFECTINSTANCE *effects, DWORD count, DWORD format)
{
    if (!file || !mesh || (count && !materials) || format > 3) return D3DERR_INVALIDCALL;
    return kit_x::save(CreateFileW(file, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr), mesh, adjacency, materials, effects, count, format);
}
