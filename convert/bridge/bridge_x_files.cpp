// D3DXOF: DirectX's .x files. The kit reads and writes them (kit/src/d3dxof); the data has the program's pointers in it already.
#include "bridge.h"
#include "../../kit/src/d3dxof/x_objects.h"

#include <dxfile.h>

#include <vector>

COM_INTERFACE(IDirectXFile)
COM_INTERFACE(IDirectXFileEnumObject)
COM_INTERFACE(IDirectXFileSaveObject)
COM_INTERFACE(IDirectXFileObject)
COM_INTERFACE(IDirectXFileData)
COM_INTERFACE(IDirectXFileDataReference)

bool guest_find_resource(uint32_t module, uint32_t name, uint32_t type, uint32_t &address, uint32_t &size); // bridge_extra.cpp

namespace {

const void *place_of(uint32_t address) { return address ? pointer(address) : nullptr; }
const bool told = (kit_x_file_address = guest_address, kit_x_file_place = place_of, true);

template <class I> void give_object(Cpu *c, HRESULT result, I *object, uint32_t out, size_t arguments)
{
    if (out) M32(out) = object ? com_number(object, interface_name<I>()) : 0;
    finish(c, static_cast<uint32_t>(result), arguments);
}

void create_enum_object(Cpu *c)
{
    const uint32_t source = argument(c, 1), options = argument(c, 2), out = argument(c, 3);
    DXFILELOADMEMORY memory = {};
    void *from = source ? pointer(source) : nullptr;
    uint32_t address = 0, size = 0;
    DXFILELOADOPTIONS now = options;
    if (source && options == DXFILELOAD_FROMMEMORY) address = M32(source), size = M32(source + 4);
    if (source && options == DXFILELOAD_FROMRESOURCE) {
        if (!guest_find_resource(M32(source), M32(source + 4), M32(source + 8), address, size))
            return give_object<IDirectXFileEnumObject>(c, DXFILEERR_RESOURCENOTFOUND, nullptr, out, 4);
        now = DXFILELOAD_FROMMEMORY;
    }
    if (now == DXFILELOAD_FROMMEMORY && source) {
        if (address + static_cast<uint64_t>(size) > UINT32_MAX) return give_object<IDirectXFileEnumObject>(c, DXFILEERR_BADVALUE, nullptr, out, 4);
        memory = {address ? pointer(address) : nullptr, size}, from = &memory;
    }
    IDirectXFileEnumObject *object = nullptr;
    const HRESULT result = static_cast<IDirectXFile *>(com_object(argument(c, 0)))->CreateEnumObject(from, now, out ? &object : nullptr);
    give_object(c, result, object, out, 4);
}

void save_templates(Cpu *c) // (object, count, list)
{
    std::vector<const GUID *> ids;
    const uint32_t count = argument(c, 1), list = argument(c, 2);
    for (uint32_t i = 0; list && i < count; ++i) ids.push_back(pointer<const GUID>(M32(list + i * 4)));
    finish(c, static_cast<uint32_t>(static_cast<IDirectXFileSaveObject *>(com_object(argument(c, 0)))->SaveTemplates(count, list ? ids.data() : nullptr)), 3);
}

} // namespace

#define UNKNOWN(I) {#I "::QueryInterface", com_query}, {#I "::AddRef", com_addref}, {#I "::Release", com_release}
#define NAMED(I) UNKNOWN(I), METHOD(I, GetName), METHOD(I, GetId)

BRIDGE_TABLE(guest_bridge_x_files) {
    CALL(DirectXFileCreate),
    UNKNOWN(IDirectXFile), {"IDirectXFile::CreateEnumObject", create_enum_object}, METHOD(IDirectXFile, CreateSaveObject), {"IDirectXFile::RegisterTemplates", automatic_method<IDirectXFile, &IDirectXFile::RegisterTemplates, 1>},
    UNKNOWN(IDirectXFileEnumObject), METHOD(IDirectXFileEnumObject, GetNextDataObject), METHOD(IDirectXFileEnumObject, GetDataObjectById), METHOD(IDirectXFileEnumObject, GetDataObjectByName),
    NAMED(IDirectXFileObject),
    NAMED(IDirectXFileData), METHOD(IDirectXFileData, GetData), METHOD(IDirectXFileData, GetType), METHOD(IDirectXFileData, GetNextObject),
    METHOD(IDirectXFileData, AddDataObject), METHOD(IDirectXFileData, AddDataReference), {"IDirectXFileData::AddBinaryObject", automatic_method<IDirectXFileData, &IDirectXFileData::AddBinaryObject, 8>},
    UNKNOWN(IDirectXFileSaveObject), {"IDirectXFileSaveObject::SaveTemplates", save_templates},
    {"IDirectXFileSaveObject::CreateDataObject", automatic_method<IDirectXFileSaveObject, &IDirectXFileSaveObject::CreateDataObject, 16>}, METHOD(IDirectXFileSaveObject, SaveData),
    NAMED(IDirectXFileDataReference), METHOD(IDirectXFileDataReference, Resolve),
    {nullptr, nullptr}};
