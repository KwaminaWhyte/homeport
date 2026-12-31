// D3DX's .x files for 32-bit programs. The data that ID3DXFileData lends has the program's own pointers in it already; sizes have 32 bits here.
#include "bridge_d3d9.h"
#include "../../kit/include_d3d9/d3dx9mesh.h"

#include <deque>
#include <vector>

COM_INTERFACE(ID3DXBuffer)
COM_INTERFACE(ID3DXMesh)
COM_INTERFACE(ID3DXSkinInfo)
COM_INTERFACE(IDirect3DDevice9)
COM_INTERFACE(ID3DXFile)
COM_INTERFACE(ID3DXFileSaveObject)
COM_INTERFACE(ID3DXFileSaveData)
COM_INTERFACE(ID3DXFileEnumObject)
COM_INTERFACE(ID3DXFileData)

bool guest_find_resource(uint32_t module, uint32_t name, uint32_t type, uint32_t &address, uint32_t &size); // bridge_extra.cpp

namespace {

template <class I> I *object_of(Cpu *c) { return static_cast<I *>(com_object(argument(c, 0))); }
template <class I> void give(Cpu *c, HRESULT hr, I *object, uint32_t out, size_t arguments)
{
    if (out) M32(out) = SUCCEEDED(hr) && object ? com_number(object, interface_name<I>()) : 0;
    finish(c, static_cast<uint32_t>(hr), arguments);
}
void *memory_at(uint32_t address) { return address ? pointer<void>(address) : nullptr; }

// -- ID3DXFile ----------------------------------------------------------------------------------------------------------------

void create_enum_object(Cpu *c) // (file, source, options, out)
{
    const uint32_t source = argument(c, 1), out = argument(c, 3);
    uint32_t options = argument(c, 2), address = 0, size = 0;
    D3DXF_FILELOADMEMORY memory = {};
    const void *from = memory_at(source);
    ID3DXFileEnumObject *made = nullptr;
    if (source && options == D3DXF_FILELOAD_FROMMEMORY) address = M32(source), size = M32(source + 4);
    else if (source && options == D3DXF_FILELOAD_FROMRESOURCE) {
        if (!guest_find_resource(M32(source), M32(source + 4), M32(source + 8), address, size)) return give(c, D3DXFERR_RESOURCENOTFOUND, made, out, 4);
        options = D3DXF_FILELOAD_FROMMEMORY;
    }
    if (options == D3DXF_FILELOAD_FROMMEMORY && source) memory = {memory_at(address), size}, from = &memory;
    const HRESULT hr = object_of<ID3DXFile>(c)->CreateEnumObject(from, options, out ? &made : nullptr);
    give(c, hr, made, out, 4);
}
void register_templates(Cpu *c) { finish(c, static_cast<uint32_t>(object_of<ID3DXFile>(c)->RegisterTemplates(memory_at(argument(c, 1)), argument(c, 2))), 3); }

template <class I> void get_name(Cpu *c) // (object, name, size)
{
    const uint32_t at = argument(c, 2);
    SIZE_T size = at ? M32(at) : 0;
    const HRESULT hr = object_of<I>(c)->GetName(pointer<char>(argument(c, 1)), at ? &size : nullptr);
    if (at) M32(at) = static_cast<uint32_t>(size);
    finish(c, static_cast<uint32_t>(hr), 3);
}
template <class I> void get_children(Cpu *c)
{
    const uint32_t out = argument(c, 1);
    SIZE_T count = 0;
    const HRESULT hr = object_of<I>(c)->GetChildren(out ? &count : nullptr);
    if (SUCCEEDED(hr)) M32(out) = static_cast<uint32_t>(count);
    finish(c, static_cast<uint32_t>(hr), 2);
}
template <class I> void get_child(Cpu *c)
{
    ID3DXFileData *made = nullptr;
    const HRESULT hr = object_of<I>(c)->GetChild(argument(c, 1), argument(c, 2) ? &made : nullptr);
    give(c, hr, made, argument(c, 2), 3);
}
void lock_data(Cpu *c) // (object, size, data)
{
    const uint32_t size_at = argument(c, 1), out = argument(c, 2);
    SIZE_T size = 0;
    LPCVOID data = nullptr;
    const HRESULT hr = object_of<ID3DXFileData>(c)->Lock(size_at ? &size : nullptr, out ? &data : nullptr);
    if (SUCCEEDED(hr)) M32(size_at) = static_cast<uint32_t>(size), M32(out) = data ? guest_address(data) : 0;
    finish(c, static_cast<uint32_t>(hr), 3);
}
template <class I> void add_object(Cpu *c) // (object, type, name, id, size, data, out)
{
    ID3DXFileSaveData *made = nullptr;
    const HRESULT hr = !argument(c, 1) ? D3DXFERR_BADVALUE
                                       : object_of<I>(c)->AddDataObject(*pointer<const GUID>(argument(c, 1)), pointer<const char>(argument(c, 2)), pointer<const GUID>(argument(c, 3)), argument(c, 4),
                                                                        memory_at(argument(c, 5)), argument(c, 6) ? &made : nullptr);
    give(c, hr, made, argument(c, 6), 7);
}

// -- Meshes -------------------------------------------------------------------------------------------------------------------

void bridge_D3DXLoadMeshFromXInMemory(Cpu *c, uint32_t address, uint32_t size, size_t first) // from `first`: options, device, adjacency, materials, effects, count, mesh
{
    const uint32_t outs[] = {argument(c, first + 2), argument(c, first + 3), argument(c, first + 4)}, count = argument(c, first + 5), out = argument(c, first + 6);
    ID3DXBuffer *buffers[3] = {};
    ID3DXMesh *mesh = nullptr;
    const HRESULT hr = D3DXLoadMeshFromXInMemory(memory_at(address), size, argument(c, first), static_cast<IDirect3DDevice9 *>(com_object(argument(c, first + 1))), outs[0] ? &buffers[0] : nullptr,
                                                 outs[1] ? &buffers[1] : nullptr, outs[2] ? &buffers[2] : nullptr, pointer<DWORD>(count), out ? &mesh : nullptr);
    for (int i = 0; i < 3; ++i) if (outs[i]) M32(outs[i]) = buffers[i] ? com_number(buffers[i], "ID3DXBuffer") : 0;
    give(c, hr, mesh, out, first + 7);
}
void bridge_D3DXLoadMeshFromXInMemory(Cpu *c) { bridge_D3DXLoadMeshFromXInMemory(c, argument(c, 0), argument(c, 1), 2); }
void bridge_D3DXLoadMeshFromXResource(Cpu *c)
{
    uint32_t address = 0, size = 0;
    if (guest_find_resource(argument(c, 0), argument(c, 1), argument(c, 2), address, size)) return bridge_D3DXLoadMeshFromXInMemory(c, address, size, 3);
    for (size_t i = 5; i < 10; ++i) if (argument(c, i)) M32(argument(c, i)) = 0;
    finish(c, static_cast<uint32_t>(D3DXFERR_RESOURCENOTFOUND), 10);
}
template <class C, auto Save> void save_mesh(Cpu *c) // (file, mesh, adjacency, materials, effects, count, format)
{
    const uint32_t materials = argument(c, 3), effects = argument(c, 4), count = argument(c, 5);
    std::vector<D3DXMATERIAL> all;
    std::vector<D3DXEFFECTINSTANCE> instances;
    std::deque<std::vector<D3DXEFFECTDEFAULT>> defaults;
    for (uint32_t i = 0; materials && i < count; ++i) {
        D3DXMATERIAL one = {};
        std::memcpy(&one.MatD3D, &M8(materials + i * 72), sizeof one.MatD3D);
        one.pTextureFilename = pointer<char>(M32(materials + i * 72 + 68));
        all.push_back(one);
    }
    for (uint32_t i = 0; effects && i < count; ++i) {
        const uint32_t at = effects + i * 12, inner = M32(at + 8);
        std::vector<D3DXEFFECTDEFAULT> &values = defaults.emplace_back();
        for (uint32_t d = 0; inner && d < M32(at + 4); ++d)
            values.push_back({pointer<char>(M32(inner + d * 16)), static_cast<D3DXEFFECTDEFAULTTYPE>(M32(inner + d * 16 + 4)), M32(inner + d * 16 + 8), memory_at(M32(inner + d * 16 + 12))});
        instances.push_back({pointer<char>(M32(at)), static_cast<DWORD>(values.size()), values.data()});
    }
    const HRESULT hr = Save(pointer<const C>(argument(c, 0)), static_cast<ID3DXMesh *>(com_object(argument(c, 1))), pointer<const DWORD>(argument(c, 2)), materials ? all.data() : nullptr,
                            effects ? instances.data() : nullptr, count, argument(c, 6));
    finish(c, static_cast<uint32_t>(hr), 7);
}

} // namespace

#define UNKNOWN(I) {#I "::QueryInterface", com_query}, {#I "::AddRef", com_addref}, {#I "::Release", com_release}

BRIDGE_TABLE(guest_bridge_d3dx_x) {
    CALL(D3DXFileCreate), CALL(D3DXLoadMeshFromXA), CALL(D3DXLoadMeshFromXW), OWN(D3DXLoadMeshFromXInMemory), OWN(D3DXLoadMeshFromXResource), CALL(D3DXLoadMeshFromXof),
    CALL(D3DXLoadSkinMeshFromXof), {"D3DXSaveMeshToXA", save_mesh<char, D3DXSaveMeshToXA>}, {"D3DXSaveMeshToXW", save_mesh<WCHAR, D3DXSaveMeshToXW>},

    UNKNOWN(ID3DXFile), {"ID3DXFile::CreateEnumObject", create_enum_object}, {"ID3DXFile::CreateSaveObject", automatic_method<ID3DXFile, &ID3DXFile::CreateSaveObject, 1>},
    {"ID3DXFile::RegisterTemplates", register_templates}, METHOD(ID3DXFile, RegisterEnumTemplates),
    UNKNOWN(ID3DXFileSaveObject), METHOD(ID3DXFileSaveObject, GetFile), {"ID3DXFileSaveObject::AddDataObject", add_object<ID3DXFileSaveObject>}, METHOD(ID3DXFileSaveObject, Save),
    UNKNOWN(ID3DXFileSaveData), METHOD(ID3DXFileSaveData, GetSave), {"ID3DXFileSaveData::GetName", get_name<ID3DXFileSaveData>}, METHOD(ID3DXFileSaveData, GetId),
    METHOD(ID3DXFileSaveData, GetType), {"ID3DXFileSaveData::AddDataObject", add_object<ID3DXFileSaveData>}, METHOD(ID3DXFileSaveData, AddDataReference),
    UNKNOWN(ID3DXFileEnumObject), METHOD(ID3DXFileEnumObject, GetFile), {"ID3DXFileEnumObject::GetChildren", get_children<ID3DXFileEnumObject>},
    {"ID3DXFileEnumObject::GetChild", get_child<ID3DXFileEnumObject>}, METHOD(ID3DXFileEnumObject, GetDataObjectById), METHOD(ID3DXFileEnumObject, GetDataObjectByName),
    UNKNOWN(ID3DXFileData), METHOD(ID3DXFileData, GetEnum), {"ID3DXFileData::GetName", get_name<ID3DXFileData>}, METHOD(ID3DXFileData, GetId), {"ID3DXFileData::Lock", lock_data},
    METHOD(ID3DXFileData, Unlock), METHOD(ID3DXFileData, GetType), METHOD(ID3DXFileData, IsReference), {"ID3DXFileData::GetChildren", get_children<ID3DXFileData>},
    {"ID3DXFileData::GetChild", get_child<ID3DXFileData>},
    {nullptr, nullptr},
};
