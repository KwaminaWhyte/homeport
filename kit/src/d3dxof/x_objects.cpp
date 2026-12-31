// D3DXOF: the objects by which programs read and write .x files. x_file.cpp reads them, x_write.cpp writes them.
#include "x_file.h"
#include "x_objects.h"

#include <windows.h>
#include <dxfile.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "../window/kit.h"

uint32_t (*kit_x_file_address)(const void *place);
const void *(*kit_x_file_place)(uint32_t address);

namespace {

using xfile::Problem;

HRESULT code(Problem problem) { return problem ? DXFILE_PROBLEM(static_cast<unsigned>(problem)) : DXFILE_OK; }
xfile::Id id_of(const GUID &guid)
{
    xfile::Id id;
    static_assert(sizeof id == sizeof guid);
    return std::memcpy(id.data(), &guid, sizeof id), id;
}
HRESULT no_binary() // Microsoft's papers do not say how such an object is written
{
    kit_trace("d3dxof", "AddBinaryObject: binary objects in .x files are not supported");
    return E_NOTIMPL;
}
HRESULT refused(const char *what)
{
    kit_trace("d3dxof", "%s: not for an object that was read from a file", what);
    return E_NOTIMPL;
}

// Many small pieces of a few large ones: what kit_take_memory gives is counted in 64 KB.
struct Memory final : xfile::Room {
    enum : size_t { LARGE = 1 << 18, SMALL = 1 << 16 };
    struct Chunk { uint8_t *at; size_t size; bool taken; };
    std::vector<Chunk> chunks;
    uint8_t *next = nullptr;
    size_t left = 0;

    Memory()
    {
        if (!kit_x_file_address) return;
        pointer_size = 4;
        address = kit_x_file_address;
    }
    ~Memory() override
    {
        for (const Chunk &chunk : chunks) chunk.taken ? kit_give_memory(chunk.at, chunk.size) : std::free(chunk.at);
    }
    uint8_t *take(size_t size) override
    {
        size = (size + 7) & ~size_t(7);
        if (size > left) {
            Chunk chunk = {nullptr, std::max<size_t>(size, chunks.empty() ? SMALL : LARGE), kit_take_memory != nullptr};
            chunk.at = static_cast<uint8_t *>(chunk.taken ? kit_take_memory(chunk.size) : std::calloc(1, chunk.size));
            if (!chunk.at) return nullptr;
            chunks.push_back(chunk);
            next = chunk.at, left = chunk.size;
        }
        left -= size;
        return std::exchange(next, next + size);
    }
};

// The objects share what was read, so data stays where it is for as long as the program has one of them.
struct Source {
    std::unordered_map<const xfile::Template *, GUID *> types; // GetType gives a pointer
    Memory *memory = new Memory; // the file's
    xfile::File file;
    explicit Source(xfile::Templates known) : file(std::unique_ptr<xfile::Room>(memory), std::move(known)) {}
};

template <class I> struct Counted : I {
    ULONG references = 1;
    virtual ~Counted() = default;
    ULONG WINAPI AddRef() override { return ++references; }
    ULONG WINAPI Release() override
    {
        const ULONG left = --references;
        if (!left) delete this;
        return left;
    }
    HRESULT answer(REFIID iid, void **out, std::initializer_list<const GUID *> known)
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        for (const GUID *one : known) if (IsEqualGUID(iid, *one)) return *out = static_cast<I *>(this), ++references, S_OK;
        return E_NOINTERFACE;
    }
};

// The size asked for and told has the zero at the end in it. It is 0 when there is no name.
HRESULT give_name(const std::string &name, LPSTR out, LPDWORD size)
{
    if (!size) return DXFILEERR_BADVALUE;
    const DWORD needed = name.empty() ? 0 : static_cast<DWORD>(name.size() + 1), room = std::exchange(*size, needed);
    if (!out) return DXFILE_OK;
    if (room < needed) return DXFILEERR_BADVALUE;
    if (room) std::memcpy(out, name.c_str(), needed ? needed : 1);
    return DXFILE_OK;
}
HRESULT give_id(const xfile::Id &id, LPGUID out) { return out ? (std::memcpy(out, id.data(), sizeof *out), DXFILE_OK) : DXFILEERR_BADVALUE; }

struct Data final : Counted<IDirectXFileData> {
    std::shared_ptr<Source> source;
    const xfile::Object *object;
    size_t next = 0;

    Data(std::shared_ptr<Source> source, const xfile::Object *object) : source(std::move(source)), object(object) {}
    HRESULT WINAPI QueryInterface(REFIID iid, void **out) override { return answer(iid, out, {&IID_IUnknown, &IID_IDirectXFileObject, &IID_IDirectXFileData}); }
    HRESULT WINAPI GetName(LPSTR out, LPDWORD size) override { return give_name(object->name, out, size); }
    HRESULT WINAPI GetId(LPGUID out) override { return give_id(object->id, out); }
    HRESULT WINAPI GetData(LPCSTR member, DWORD *size, void **out) override
    {
        if (!size || !out) return DXFILEERR_BADVALUE;
        *size = 0, *out = nullptr;
        if (!member) return *size = object->size, *out = object->data, DXFILE_OK;
        for (size_t i = 0; i < object->parts.size(); ++i) {
            if (strcasecmp(object->type->members[i].name.c_str(), member)) continue;
            return *size = object->parts[i].size, *out = object->data + object->parts[i].start, DXFILE_OK;
        }
        return DXFILEERR_BADVALUE;
    }
    HRESULT WINAPI GetType(const GUID **out) override
    {
        if (!out) return DXFILEERR_BADVALUE;
        GUID *&type = source->types[object->type.get()];
        if (!type) {
            type = reinterpret_cast<GUID *>(source->memory->take(sizeof *type));
            if (!type) return *out = nullptr, DXFILEERR_BADALLOC;
            std::memcpy(type, object->type->id.data(), sizeof *type);
        }
        return *out = type, DXFILE_OK;
    }
    HRESULT WINAPI GetNextObject(IDirectXFileObject **out) override;
    HRESULT WINAPI AddDataObject(IDirectXFileData *) override { return refused("AddDataObject"); }
    HRESULT WINAPI AddDataReference(LPCSTR, const GUID *) override { return refused("AddDataReference"); }
    HRESULT WINAPI AddBinaryObject(LPCSTR, const GUID *, LPCSTR, LPVOID, DWORD) override { return no_binary(); }
};

HRESULT give_found(const std::shared_ptr<Source> &source, const std::string *name, const xfile::Id *id, HRESULT missing, IDirectXFileData **out)
{
    const xfile::Object *found = source->file.find(name, id);
    if (found) *out = new Data(source, found);
    return found ? DXFILE_OK : missing;
}

struct DataReference final : Counted<IDirectXFileDataReference> {
    std::shared_ptr<Source> source;
    const xfile::Reference *to;

    DataReference(std::shared_ptr<Source> source, const xfile::Reference *to) : source(std::move(source)), to(to) {}
    HRESULT WINAPI QueryInterface(REFIID iid, void **out) override { return answer(iid, out, {&IID_IUnknown, &IID_IDirectXFileObject, &IID_IDirectXFileDataReference}); }
    HRESULT WINAPI GetName(LPSTR out, LPDWORD size) override { return give_name(to->name, out, size); }
    HRESULT WINAPI GetId(LPGUID out) override { return give_id(to->id, out); }
    HRESULT WINAPI Resolve(IDirectXFileData **out) override
    {
        if (!out) return DXFILEERR_BADVALUE;
        *out = nullptr;
        return give_found(source, to->name.empty() ? nullptr : &to->name, to->id == xfile::NO_ID ? nullptr : &to->id, DXFILEERR_BADDATAREFERENCE, out);
    }
};

HRESULT WINAPI Data::GetNextObject(IDirectXFileObject **out)
{
    if (!out) return DXFILEERR_BADVALUE;
    *out = nullptr;
    if (next == object->children.size()) return DXFILEERR_NOMOREOBJECTS;
    const xfile::Child &child = object->children[next++];
    if (const auto *inner = std::get_if<std::shared_ptr<xfile::Object>>(&child)) *out = new Data(source, inner->get());
    else *out = new DataReference(source, &std::get<xfile::Reference>(child));
    return DXFILE_OK;
}

struct Enumerator final : Counted<IDirectXFileEnumObject> {
    std::shared_ptr<Source> source;
    size_t next = 0;

    explicit Enumerator(std::shared_ptr<Source> source) : source(std::move(source)) {}
    HRESULT WINAPI QueryInterface(REFIID iid, void **out) override { return answer(iid, out, {&IID_IUnknown, &IID_IDirectXFileEnumObject}); }
    HRESULT WINAPI GetNextDataObject(IDirectXFileData **out) override
    {
        if (!out) return DXFILEERR_BADVALUE;
        *out = nullptr;
        xfile::Object *object = nullptr;
        const Problem problem = source->file.at(next, &object);
        if (problem && problem != xfile::NO_MORE_OBJECTS) kit_trace("d3dxof", "object %zu of the file cannot be read: DXFILEERR %d", next, problem);
        if (problem) return code(problem);
        return ++next, *out = new Data(source, object), DXFILE_OK;
    }
    HRESULT WINAPI GetDataObjectById(REFGUID id, IDirectXFileData **out) override
    {
        if (!out) return DXFILEERR_BADVALUE;
        const xfile::Id wanted = id_of(id);
        return *out = nullptr, give_found(source, nullptr, &wanted, DXFILEERR_NOTFOUND, out);
    }
    HRESULT WINAPI GetDataObjectByName(LPCSTR name, IDirectXFileData **out) override
    {
        if (!out || !name) return DXFILEERR_BADVALUE;
        const std::string wanted = name;
        return *out = nullptr, give_found(source, &wanted, nullptr, DXFILEERR_NOTFOUND, out);
    }
};

HRESULT read_file(LPCSTR name, std::vector<uint8_t> &bytes)
{
    const HANDLE file = CreateFileA(name, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return DXFILEERR_FILENOTFOUND;
    const DWORD size = GetFileSize(file, nullptr);
    DWORD read = 0;
    bool whole = size <= INT32_MAX;
    if (whole) bytes.resize(size), whole = !size || (ReadFile(file, bytes.data(), size, &read, nullptr) && read == size);
    CloseHandle(file);
    return whole ? DXFILE_OK : DXFILEERR_BADFILE;
}

// -- Writing ------------------------------------------------------------------------------------------------------------------

const GUID OWN_MADE = {0x5e1c1d24, 0x3a0f, 0x4c57, {0x9b, 0x11, 0x6b, 0x69, 0x74, 0x78, 0x64, 0x32}}; // the kit's: not another program's IDirectXFileData

struct Made final : Counted<IDirectXFileData> { // an object that will be in a file
    const std::shared_ptr<xfile::Object> object;
    size_t next = 0;

    explicit Made(std::shared_ptr<xfile::Object> object) : object(std::move(object)) {}
    HRESULT WINAPI QueryInterface(REFIID iid, void **out) override { return answer(iid, out, {&IID_IUnknown, &IID_IDirectXFileObject, &IID_IDirectXFileData, &OWN_MADE}); }
    HRESULT WINAPI GetName(LPSTR out, LPDWORD size) override { return give_name(object->name, out, size); }
    HRESULT WINAPI GetId(LPGUID out) override { return give_id(object->id, out); }
    HRESULT WINAPI GetData(LPCSTR, DWORD *size, void **out) override
    {
        kit_trace("d3dxof", "GetData: an object that is to be saved does not give its data back");
        if (size) *size = 0;
        if (out) *out = nullptr;
        return DXFILEERR_NOTDONEYET;
    }
    HRESULT WINAPI GetType(const GUID **out) override { return out ? (*out = nullptr, DXFILEERR_NOTDONEYET) : DXFILEERR_BADVALUE; }
    HRESULT WINAPI GetNextObject(IDirectXFileObject **out) override { return out ? (*out = nullptr, DXFILEERR_NOMOREOBJECTS) : DXFILEERR_BADVALUE; }
    HRESULT WINAPI AddDataObject(IDirectXFileData *data) override
    {
        IDirectXFileData *made = nullptr;
        if (!data || FAILED(data->QueryInterface(OWN_MADE, reinterpret_cast<void **>(&made)))) return DXFILEERR_BADOBJECT;
        object->children.emplace_back(static_cast<Made *>(made)->object);
        return made->Release(), DXFILE_OK;
    }
    HRESULT WINAPI AddDataReference(LPCSTR name, const GUID *id) override
    {
        if ((!name || !*name) && !id) return DXFILEERR_BADVALUE;
        return object->children.emplace_back(xfile::Reference{name ? name : "", id ? id_of(*id) : xfile::NO_ID}), DXFILE_OK;
    }
    HRESULT WINAPI AddBinaryObject(LPCSTR, const GUID *, LPCSTR, LPVOID, DWORD) override { return no_binary(); }
};

struct Saver final : Counted<IDirectXFileSaveObject> { // the file is written when the program lets go of it
    const HANDLE file;
    const xfile::Templates templates;
    xfile::Writer writer;

    Saver(HANDLE file, const xfile::Templates &templates, DXFILEFORMAT format) : file(file), templates(templates), writer(format & DXFILEFORMAT_TEXT, format & DXFILEFORMAT_COMPRESSED) {}
    ~Saver() override
    {
        const std::vector<uint8_t> bytes = writer.file();
        DWORD written = 0;
        if (!WriteFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) || written != bytes.size()) kit_trace("d3dxof", "a .x file could not be written whole");
        CloseHandle(file);
    }
    HRESULT WINAPI QueryInterface(REFIID iid, void **out) override { return answer(iid, out, {&IID_IUnknown, &IID_IDirectXFileSaveObject}); }
    HRESULT WINAPI SaveTemplates(DWORD count, const GUID **ids) override
    {
        if (!ids) return DXFILEERR_BADVALUE;
        for (DWORD i = 0; i < count; ++i) if (!ids[i] || !xfile::find_template(templates, id_of(*ids[i]))) return DXFILEERR_NOTEMPLATE;
        for (DWORD i = 0; i < count; ++i) writer.add(*xfile::find_template(templates, id_of(*ids[i])));
        return DXFILE_OK;
    }
    HRESULT WINAPI CreateDataObject(REFGUID type, LPCSTR name, const GUID *id, DWORD size, LPVOID data, IDirectXFileData **out) override
    {
        if (!out) return DXFILEERR_BADVALUE;
        *out = nullptr;
        if (size && !data) return DXFILEERR_BADVALUE;
        auto known = xfile::find_template(templates, id_of(type));
        if (!known) return DXFILEERR_NOTEMPLATE;
        std::shared_ptr<xfile::Object> object = xfile::make_object(std::move(known), name ? name : "", id ? id_of(*id) : xfile::NO_ID);
        const auto text = [](uint64_t at) { return kit_x_file_place ? static_cast<const uint8_t *>(kit_x_file_place(static_cast<uint32_t>(at))) : reinterpret_cast<const uint8_t *>(at); };
        if (Problem problem = xfile::put_data(*object, data, size, kit_x_file_place ? 4 : sizeof(void *), text)) return code(problem);
        return *out = new Made(std::move(object)), DXFILE_OK;
    }
    HRESULT WINAPI SaveData(IDirectXFileData *data) override
    {
        IDirectXFileData *made = nullptr;
        if (!data || FAILED(data->QueryInterface(OWN_MADE, reinterpret_cast<void **>(&made)))) return DXFILEERR_BADOBJECT;
        const Problem problem = writer.add(*static_cast<Made *>(made)->object);
        return made->Release(), code(problem);
    }
};

struct Reader final : Counted<IDirectXFile> {
    xfile::Templates templates;

    HRESULT WINAPI QueryInterface(REFIID iid, void **out) override { return answer(iid, out, {&IID_IUnknown, &IID_IDirectXFile}); }
    HRESULT WINAPI RegisterTemplates(LPVOID data, DWORD size) override
    {
        if (!data || !size) return DXFILEERR_BADVALUE;
        xfile::File file(std::make_unique<Memory>(), templates);
        const auto *bytes = static_cast<const uint8_t *>(data);
        Problem problem = file.open({bytes, bytes + size});
        if (!problem) problem = file.templates_only();
        if (!problem) templates = file.templates();
        return code(problem);
    }
    HRESULT WINAPI CreateEnumObject(LPVOID source, DXFILELOADOPTIONS options, IDirectXFileEnumObject **out) override
    {
        if (!out) return DXFILEERR_BADVALUE;
        *out = nullptr;
        if (!source) return DXFILEERR_BADVALUE;
        std::vector<uint8_t> bytes;
        DXFILELOADMEMORY memory = {};
        if (options == DXFILELOAD_FROMFILE) {
            if (HRESULT result = read_file(static_cast<LPCSTR>(source), bytes); FAILED(result)) return result;
        } else if (options == DXFILELOAD_FROMMEMORY) memory = *static_cast<DXFILELOADMEMORY *>(source);
        else if (options == DXFILELOAD_FROMRESOURCE) {
            const auto &wanted = *static_cast<DXFILELOADRESOURCE *>(source);
            const HRSRC found = FindResourceA(wanted.hModule, wanted.lpName, wanted.lpType);
            if (!found) return DXFILEERR_RESOURCENOTFOUND;
            memory = {LockResource(LoadResource(wanted.hModule, found)), SizeofResource(wanted.hModule, found)};
        } else return kit_trace("d3dxof", "a file from a stream or a URL is not read"), DXFILEERR_BADVALUE;
        if (options != DXFILELOAD_FROMFILE) {
            if (!memory.lpMemory) return DXFILEERR_BADVALUE;
            const auto *start = static_cast<const uint8_t *>(memory.lpMemory);
            bytes.assign(start, start + memory.dSize);
        }
        auto opened = std::make_shared<Source>(templates);
        if (Problem problem = opened->file.open(std::move(bytes))) return code(problem);
        *out = new Enumerator(std::move(opened));
        return DXFILE_OK;
    }
    HRESULT WINAPI CreateSaveObject(LPCSTR name, DXFILEFORMAT format, IDirectXFileSaveObject **out) override
    {
        if (!out) return DXFILEERR_BADVALUE;
        *out = nullptr;
        if (!name || format > (DXFILEFORMAT_TEXT | DXFILEFORMAT_COMPRESSED)) return DXFILEERR_BADVALUE;
        const HANDLE file = CreateFileA(name, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE) return DXFILEERR_BADFILE;
        return *out = new Saver(file, templates, format), DXFILE_OK;
    }
};

} // namespace

extern "C" HRESULT WINAPI DirectXFileCreate(IDirectXFile **out) { return out ? (*out = new Reader, DXFILE_OK) : DXFILEERR_BADVALUE; }

extern "C" HRESULT kit_make_x_files(const GUID *iid, IUnknown *outer, LPVOID *out, const char **type)
{
    if (outer) return *out = nullptr, CLASS_E_NOAGGREGATION;
    auto *made = new Reader;
    const HRESULT result = made->QueryInterface(*iid, out);
    made->Release();
    if (type) *type = "IDirectXFile";
    return result;
}
