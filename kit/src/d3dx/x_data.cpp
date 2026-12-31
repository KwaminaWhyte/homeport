/* The templates of the .x files that D3DX knows, written out from Microsoft's "X File Format Templates", and how their objects are read
 * and written. */
#include "x_data.h"
#include "../window/kit.h"

#include <strings.h>

namespace kit_x {

namespace {

const char TEMPLATES[] = R"(xof 0303txt 0032
template ColorRGBA { <35FF44E0-6C7C-11cf-8F52-0040333594A3> FLOAT red; FLOAT green; FLOAT blue; FLOAT alpha; }
template ColorRGB { <D3E16E81-7835-11cf-8F52-0040333594A3> FLOAT red; FLOAT green; FLOAT blue; }
template Coords2d { <F6F23F44-7686-11cf-8F52-0040333594A3> FLOAT u; FLOAT v; }
template Vector { <3D82AB5E-62DA-11cf-AB39-0020AF71E433> FLOAT x; FLOAT y; FLOAT z; }
template Matrix4x4 { <F6F23F45-7686-11cf-8F52-0040333594A3> array FLOAT matrix[16]; }
template TextureFilename { <A42790E1-7810-11cf-8F52-0040333594A3> STRING filename; }
template Material { <3D82AB4D-62DA-11CF-AB39-0020AF71E433> ColorRGBA faceColor; FLOAT power; ColorRGB specularColor; ColorRGB emissiveColor; [...] }
template MeshFace { <3D82AB5F-62DA-11cf-AB39-0020AF71E433> DWORD nFaceVertexIndices; array DWORD faceVertexIndices[nFaceVertexIndices]; }
template MeshTextureCoords { <F6F23F40-7686-11cf-8F52-0040333594A3> DWORD nTextureCoords; array Coords2d textureCoords[nTextureCoords]; }
template MeshMaterialList { <F6F23F42-7686-11CF-8F52-0040333594A3> DWORD nMaterials; DWORD nFaceIndexes; array DWORD faceIndexes[nFaceIndexes]; [Material <3D82AB4D-62DA-11CF-AB39-0020AF71E433>] }
template MeshNormals { <F6F23F43-7686-11cf-8F52-0040333594A3> DWORD nNormals; array Vector normals[nNormals]; DWORD nFaceNormals; array MeshFace faceNormals[nFaceNormals]; }
template IndexedColor { <1630B820-7842-11cf-8F52-0040333594A3> DWORD index; ColorRGBA indexColor; }
template MeshVertexColors { <1630B821-7842-11cf-8F52-0040333594A3> DWORD nVertexColors; array IndexedColor vertexColors[nVertexColors]; }
template Mesh { <3D82AB44-62DA-11CF-AB39-0020AF71E433> DWORD nVertices; array Vector vertices[nVertices]; DWORD nFaces; array MeshFace faces[nFaces]; [...] }
template FrameTransformMatrix { <F6F23F41-7686-11cf-8F52-0040333594A3> Matrix4x4 frameMatrix; }
template Frame { <3D82AB46-62DA-11CF-AB39-0020AF71E433> [...] }
template VertexDuplicationIndices { <B8D65549-D7C9-4995-89CF-53A9A8B031E3> DWORD nIndices; DWORD nOriginalVertices; array DWORD indices[nIndices]; }
template FaceAdjacency { <A64C844A-E282-4756-8B80-250CDE04398C> DWORD nIndices; array DWORD indices[nIndices]; }
template XSkinMeshHeader { <3CF169CE-FF7C-44ab-93C0-F78F62D172E2> WORD nMaxSkinWeightsPerVertex; WORD nMaxSkinWeightsPerFace; WORD nBones; }
template SkinWeights { <6F0D123B-BAD2-4167-A0D0-80224F25FABB> STRING transformNodeName; DWORD nWeights; array DWORD vertexIndices[nWeights]; array FLOAT weights[nWeights]; Matrix4x4 matrixOffset; }
template VertexElement { <F752461C-1E23-48f6-B9F8-8350850F336F> DWORD Type; DWORD Method; DWORD Usage; DWORD UsageIndex; }
template DeclData { <BF22E553-292C-4781-9FEA-62BD554BDD93> DWORD nElements; array VertexElement Elements[nElements]; DWORD nDWords; array DWORD data[nDWords]; }
template FVFData { <B6E70A0E-8EF9-4e83-94AD-ECC8B0C04897> DWORD dwFVF; DWORD nDWords; array DWORD data[nDWords]; }
template EffectParamFloats { <3014B9A0-62F5-478c-9B86-E4AC9F4E418B> STRING ParamName; DWORD nFloats; array FLOAT Floats[nFloats]; }
template EffectParamString { <1DBC4C88-94C1-46ee-9076-2C28818C9481> STRING ParamName; STRING Value; }
template EffectParamDWord { <E13963BC-AE51-4c5d-B00F-CFA3A9D97CE5> STRING ParamName; DWORD Value; }
template EffectInstance { <E331F7E4-0559-4cc2-8E99-1CEC1657928F> STRING EffectFilename; [...] }
template AnimTicksPerSecond { <9E415A43-7BA6-4a73-8743-B73D47E88476> DWORD AnimTicksPerSecond; }
template FloatKeys { <10DD46A9-775B-11cf-8F52-0040333594A3> DWORD nValues; array FLOAT values[nValues]; }
template TimedFloatKeys { <F406B180-7B3B-11cf-8F52-0040333594A3> DWORD time; FloatKeys tfkeys; }
template AnimationKey { <10DD46A8-775B-11CF-8F52-0040333594A3> DWORD keyType; DWORD nKeys; array TimedFloatKeys keys[nKeys]; }
template AnimationOptions { <E2BF56C0-840F-11cf-8F52-0040333594A3> DWORD openclosed; DWORD positionquality; }
template Animation { <3D82AB4F-62DA-11cf-AB39-0020AF71E433> [...] }
template AnimationSet { <3D82AB50-62DA-11cf-AB39-0020AF71E433> [Animation <3D82AB4F-62DA-11cf-AB39-0020AF71E433>] }
template CompressedAnimationSet { <7F9B00B3-F125-4890-876E-1C42BF697C4D> DWORD CompressedBlockSize; FLOAT TicksPerSec; DWORD PlaybackType; DWORD BufferLength; array DWORD CompressedData[BufferLength]; }
)";

/* Many small pieces of a few large ones, which are the program's memory. */
struct Memory final : xfile::Room {
    std::vector<uint8_t *> blocks;
    uint8_t *at = nullptr;
    size_t left = 0;
    Memory()
    {
        if (!kit_d3dx_memory.address) return;
        pointer_size = 4;
        address = [](const void *place) { return kit_d3dx_memory.address(place); };
    }
    ~Memory() override { for (uint8_t *block : blocks) kit_d3dx_memory.give_back(block); }
    uint8_t *take(size_t size) override
    {
        size = (size + 7) & ~static_cast<size_t>(7);
        if (size > left) {
            const size_t bytes = std::max<size_t>(size, blocks.empty() ? 1 << 13 : 1 << 17);
            auto *block = static_cast<uint8_t *>(kit_d3dx_memory.take(bytes));
            if (!block) return nullptr;
            blocks.push_back(block), at = block, left = bytes;
        }
        left -= size;
        return std::exchange(at, at + size);
    }
};

HRESULT read_all(HANDLE file, std::vector<uint8_t> &out)
{
    if (file == INVALID_HANDLE_VALUE) return D3DXFERR_FILENOTFOUND;
    const DWORD size = GetFileSize(file, nullptr);
    DWORD read = 0;
    bool whole = size <= INT32_MAX;
    if (whole) out.resize(size), whole = !size || (ReadFile(file, out.data(), size, &read, nullptr) && read == size);
    CloseHandle(file);
    return whole ? D3D_OK : D3DXFERR_BADFILE;
}
void collect(const std::shared_ptr<const xfile::Template> &type, std::vector<const xfile::Template *> &all)
{
    if (std::find(all.begin(), all.end(), type.get()) != all.end()) return;
    for (const xfile::Member &member : type->members) if (member.inner) collect(member.inner, all);
    all.push_back(type.get());
}
void collect(const xfile::Object &object, std::vector<const xfile::Template *> &all, int depth)
{
    collect(object.type, all);
    for (const xfile::Child &child : object.children)
        if (const auto *inner = std::get_if<std::shared_ptr<xfile::Object>>(&child); inner && depth < 1000) collect(**inner, all, depth + 1);
}

} // namespace

const xfile::Templates &known_templates()
{
    static const xfile::Templates &all = *new xfile::Templates([] {
        xfile::File file(std::make_unique<Memory>(), {});
        const auto *start = reinterpret_cast<const uint8_t *>(TEMPLATES);
        if (file.open({start, start + sizeof TEMPLATES - 1}) || file.templates_only()) kit_trace("d3dx", "the known templates of .x files cannot be read");
        return file.templates();
    }());
    return all;
}

HRESULT code(xfile::Problem problem)
{
    switch (problem) {
    case xfile::FINE: return D3D_OK;
    case xfile::BAD_VALUE: return D3DXFERR_BADVALUE;
    case xfile::BAD_MEMORY: return E_OUTOFMEMORY;
    case xfile::NOT_FOUND: return D3DXFERR_NOTFOUND;
    case xfile::BAD_FILE_TYPE: return D3DXFERR_BADFILETYPE;
    case xfile::BAD_VERSION: return D3DXFERR_BADFILEVERSION;
    case xfile::BAD_FLOAT_SIZE: return D3DXFERR_BADFILEFLOATSIZE;
    case xfile::BAD_ARRAY_SIZE: return D3DXFERR_BADARRAYSIZE;
    case xfile::BAD_REFERENCE: return D3DXFERR_BADDATAREFERENCE;
    case xfile::NO_MORE_OBJECTS: return D3DXFERR_NOMOREOBJECTS;
    case xfile::NO_TEMPLATE: return D3DXFERR_BADTYPE;
    case xfile::PARSE_ERROR: return D3DXFERR_PARSEERROR;
    default: return D3DXFERR_BADFILE;
    }
}

Source::Source(const xfile::Templates &templates) : file(std::make_unique<Memory>(), templates) {}
HRESULT open(const xfile::Templates &templates, std::vector<uint8_t> bytes, std::shared_ptr<Source> &out)
{
    auto made = std::make_shared<Source>(templates);
    if (const xfile::Problem problem = made->file.open(std::move(bytes))) return code(problem);
    out = std::move(made);
    return D3D_OK;
}
HRESULT read_file(const char *name, std::vector<uint8_t> &out) { return read_all(CreateFileA(name, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr), out); }
HRESULT read_file(const WCHAR *name, std::vector<uint8_t> &out) { return read_all(CreateFileW(name, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr), out); }
HRESULT write_file(HANDLE file, const std::vector<uint8_t> &bytes)
{
    if (file == INVALID_HANDLE_VALUE) return D3DXFERR_BADFILE;
    DWORD written = 0;
    const bool whole = WriteFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) && written == bytes.size();
    CloseHandle(file);
    return whole ? D3D_OK : D3DXFERR_BADFILE;
}

bool is(const xfile::Object &object, const char *type)
{
    if (!strcasecmp(object.type->name.c_str(), type)) return true;
    std::string small = type;
    for (char &c : small) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    const auto known = known_templates().find(small);
    return known != known_templates().end() && known->second->id == object.type->id;
}

std::string Data::text()
{
    const uint32_t place = at_;
    if (!has(1, object_.pointer_size)) return {};
    at_ += static_cast<uint32_t>(object_.pointer_size);
    for (const xfile::Object::Text &one : object_.texts) if (one.place == place && !one.wide) return reinterpret_cast<const char *>(one.at);
    return {};
}

std::shared_ptr<xfile::Object> make(const char *type, const std::string &name)
{
    std::string small = type;
    for (char &c : small) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return xfile::make_object(known_templates().at(small), name);
}
HRESULT file_of(const std::vector<std::shared_ptr<xfile::Object>> &objects, DWORD format, std::vector<uint8_t> &out)
{
    xfile::Writer writer(format & D3DXF_FILEFORMAT_TEXT, format & D3DXF_FILEFORMAT_COMPRESSED);
    std::vector<const xfile::Template *> types;
    for (const auto &object : objects) collect(*object, types, 0);
    for (const xfile::Template *type : types) writer.add(*type);
    for (const auto &object : objects) if (const xfile::Problem problem = writer.add(*object)) return code(problem);
    out = writer.file();
    return out.empty() ? E_OUTOFMEMORY : D3D_OK;
}

} // namespace kit_x
