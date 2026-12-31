/* ID3DXFile and the objects behind it: written for the kit from Microsoft's D3DX reference. */
#include "counted.h"
#include "x_data.h"
#include "../window/kit.h"

#include <initializer_list>

extern "C" {
extern const GUID IID_ID3DXFile = {0xcef08cf9, 0x7b4f, 0x4429, {0x96, 0x24, 0x2a, 0x69, 0x0a, 0x93, 0x32, 0x01}};
extern const GUID IID_ID3DXFileSaveObject = {0xcef08cfa, 0x7b4f, 0x4429, {0x96, 0x24, 0x2a, 0x69, 0x0a, 0x93, 0x32, 0x01}};
extern const GUID IID_ID3DXFileSaveData = {0xcef08cfb, 0x7b4f, 0x4429, {0x96, 0x24, 0x2a, 0x69, 0x0a, 0x93, 0x32, 0x01}};
extern const GUID IID_ID3DXFileEnumObject = {0xcef08cfc, 0x7b4f, 0x4429, {0x96, 0x24, 0x2a, 0x69, 0x0a, 0x93, 0x32, 0x01}};
extern const GUID IID_ID3DXFileData = {0xcef08cfd, 0x7b4f, 0x4429, {0x96, 0x24, 0x2a, 0x69, 0x0a, 0x93, 0x32, 0x01}};
}

namespace kit_x {

namespace {

const GUID OWN_DATA = {0x5e1c1d24, 0x3a0f, 0x4c57, {0x9b, 0x11, 0x6b, 0x69, 0x74, 0x78, 0x64, 0x31}}; /* the kit's, for place_of */

xfile::Id id_of(const GUID &guid)
{
    xfile::Id id;
    return std::memcpy(id.data(), &guid, sizeof guid), id;
}
/* The size told has the zero at the end in it. */
HRESULT give_name(const std::string &name, LPSTR out, SIZE_T *size)
{
    if (!out && !size) return D3DXFERR_BADVALUE;
    const SIZE_T needed = name.size() + 1, room = size ? *size : needed;
    if (size) *size = needed;
    if (!out) return S_OK;
    if (room < needed) return D3DXFERR_BADVALUE;
    return std::memcpy(out, name.c_str(), needed), S_OK;
}
HRESULT give_id(const xfile::Id &id, GUID *out) { return out ? (std::memcpy(out, id.data(), sizeof *out), S_OK) : D3DXFERR_BADVALUE; }

struct File final : Counted<ID3DXFile> {
    xfile::Templates templates;
    File() : Counted(IID_ID3DXFile) {}
    HRESULT STDMETHODCALLTYPE CreateEnumObject(LPCVOID source, D3DXF_FILELOADOPTIONS options, ID3DXFileEnumObject **object) override;
    HRESULT STDMETHODCALLTYPE CreateSaveObject(LPCVOID name, D3DXF_FILESAVEOPTIONS options, D3DXF_FILEFORMAT format, ID3DXFileSaveObject **object) override;
    HRESULT STDMETHODCALLTYPE RegisterTemplates(LPCVOID data, SIZE_T size) override
    {
        if (!data || !size) return D3DXFERR_BADVALUE;
        std::shared_ptr<Source> source;
        const auto *bytes = static_cast<const uint8_t *>(data);
        if (HRESULT hr = open(templates, {bytes, bytes + size}, source); FAILED(hr)) return hr;
        if (const xfile::Problem problem = source->file.templates_among()) return code(problem);
        return templates = source->file.templates(), S_OK;
    }
    HRESULT STDMETHODCALLTYPE RegisterEnumTemplates(ID3DXFileEnumObject *object) override;
};

struct Enumerator final : Counted<ID3DXFileEnumObject> {
    Kept<File> owner;
    std::shared_ptr<Source> source;
    size_t count = 0;
    Enumerator(File *owner, std::shared_ptr<Source> source) : Counted(IID_ID3DXFileEnumObject), owner(owner), source(std::move(source)) {}
    HRESULT read_all()
    {
        xfile::Object *object = nullptr;
        xfile::Problem problem = xfile::FINE;
        while (!(problem = source->file.at(count, &object))) ++count;
        return problem == xfile::NO_MORE_OBJECTS ? S_OK : code(problem);
    }
    HRESULT STDMETHODCALLTYPE GetFile(ID3DXFile **file) override { return owner.give(file); }
    HRESULT STDMETHODCALLTYPE GetChildren(SIZE_T *out) override { return out ? (*out = count, S_OK) : D3DXFERR_BADVALUE; }
    HRESULT STDMETHODCALLTYPE GetChild(SIZE_T index, ID3DXFileData **child) override;
    HRESULT found(const std::string *name, const xfile::Id *id, ID3DXFileData **object);
    HRESULT STDMETHODCALLTYPE GetDataObjectById(REFGUID id, ID3DXFileData **object) override
    {
        const xfile::Id wanted = id_of(id);
        return found(nullptr, &wanted, object);
    }
    HRESULT STDMETHODCALLTYPE GetDataObjectByName(LPCSTR name, ID3DXFileData **object) override
    {
        const std::string wanted = name ? name : "";
        return name ? found(&wanted, nullptr, object) : D3DXFERR_BADVALUE;
    }
};

struct FileData final : Counted<ID3DXFileData> {
    Kept<Enumerator> owner; /* null for one that a loader made */
    Place place;
    const bool reference;
    FileData(Enumerator *owner, Place place, bool reference) : Counted(IID_ID3DXFileData), owner(owner), place(std::move(place)), reference(reference) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID wanted, void **out) override
    {
        if (out && !std::memcmp(&wanted, &OWN_DATA, sizeof wanted)) return *out = &place, S_OK; /* not counted */
        return Counted::QueryInterface(wanted, out);
    }
    HRESULT STDMETHODCALLTYPE GetEnum(ID3DXFileEnumObject **object) override { return owner.give(object); }
    HRESULT STDMETHODCALLTYPE GetName(LPSTR name, SIZE_T *size) override { return give_name(place.object->name, name, size); }
    HRESULT STDMETHODCALLTYPE GetId(LPGUID id) override { return give_id(place.object->id, id); }
    HRESULT STDMETHODCALLTYPE Lock(SIZE_T *size, LPCVOID *data) override
    {
        if (!size || !data) return D3DXFERR_BADVALUE;
        return *size = place.object->size, *data = place.object->data, S_OK;
    }
    HRESULT STDMETHODCALLTYPE Unlock() override { return S_OK; }
    HRESULT STDMETHODCALLTYPE GetType(GUID *type) override { return give_id(place.object->type->id, type); }
    BOOL STDMETHODCALLTYPE IsReference() override { return reference; }
    HRESULT STDMETHODCALLTYPE GetChildren(SIZE_T *count) override { return count ? (*count = place.object->children.size(), S_OK) : D3DXFERR_BADVALUE; }
    HRESULT STDMETHODCALLTYPE GetChild(SIZE_T index, ID3DXFileData **child) override
    {
        if (!child) return D3DXFERR_BADVALUE;
        *child = nullptr;
        if (index >= place.object->children.size()) return D3DXFERR_NOMOREOBJECTS;
        const xfile::Child &one = place.object->children[index];
        if (const auto *inner = std::get_if<std::shared_ptr<xfile::Object>>(&one)) return *child = new FileData(owner.get(), {place.source, inner->get()}, false), S_OK;
        const auto &to = std::get<xfile::Reference>(one);
        const xfile::Object *object = place.source->file.find(to.name.empty() ? nullptr : &to.name, to.id == xfile::NO_ID ? nullptr : &to.id);
        return object ? (*child = new FileData(owner.get(), {place.source, object}, true), S_OK) : D3DXFERR_BADDATAREFERENCE;
    }
};

HRESULT Enumerator::GetChild(SIZE_T index, ID3DXFileData **child)
{
    if (!child) return D3DXFERR_BADVALUE;
    *child = nullptr;
    xfile::Object *object = nullptr;
    if (const xfile::Problem problem = source->file.at(index, &object)) return code(problem);
    return *child = new FileData(this, {source, object}, false), S_OK;
}
HRESULT Enumerator::found(const std::string *name, const xfile::Id *id, ID3DXFileData **object)
{
    if (!object) return D3DXFERR_BADVALUE;
    const xfile::Object *one = source->file.find(name, id);
    *object = one ? new FileData(this, {source, one}, false) : nullptr;
    return one ? S_OK : D3DXFERR_NOTFOUND;
}

HRESULT File::CreateEnumObject(LPCVOID from, D3DXF_FILELOADOPTIONS options, ID3DXFileEnumObject **object)
{
    if (!object) return D3DXFERR_BADVALUE;
    *object = nullptr;
    if (!from) return D3DXFERR_BADVALUE;
    std::vector<uint8_t> bytes;
    HRESULT hr = S_OK;
    const auto copy = [&](const void *data, size_t size) {
        if (data && size) bytes.assign(static_cast<const uint8_t *>(data), static_cast<const uint8_t *>(data) + size);
        else hr = D3DXFERR_BADVALUE;
    };
    if (options == D3DXF_FILELOAD_FROMFILE) hr = read_file(static_cast<const char *>(from), bytes);
    else if (options == D3DXF_FILELOAD_FROMWFILE) hr = read_file(static_cast<const WCHAR *>(from), bytes);
    else if (options == D3DXF_FILELOAD_FROMMEMORY) copy(static_cast<const D3DXF_FILELOADMEMORY *>(from)->lpMemory, static_cast<const D3DXF_FILELOADMEMORY *>(from)->dSize);
    else if (options == D3DXF_FILELOAD_FROMRESOURCE) {
        const auto &wanted = *static_cast<const D3DXF_FILELOADRESOURCE *>(from);
        const HRSRC found = FindResourceA(wanted.hModule, wanted.lpName, wanted.lpType);
        if (!found) return D3DXFERR_RESOURCENOTFOUND;
        copy(LockResource(LoadResource(wanted.hModule, found)), SizeofResource(wanted.hModule, found));
    } else return D3DXFERR_BADVALUE;
    std::shared_ptr<Source> source;
    if (SUCCEEDED(hr)) hr = open(templates, std::move(bytes), source);
    if (FAILED(hr)) return hr;
    auto *made = new Enumerator(this, std::move(source));
    if (FAILED(hr = made->read_all())) return made->Release(), hr;
    return *object = made, S_OK;
}
HRESULT File::RegisterEnumTemplates(ID3DXFileEnumObject *object)
{
    if (!object) return D3DXFERR_BADVALUE;
    for (const auto &[name, type] : static_cast<Enumerator *>(object)->source->file.templates()) templates[name] = type;
    return S_OK;
}

struct Saver;
struct SaveData final : Counted<ID3DXFileSaveData> {
    Kept<Saver> owner;
    const std::shared_ptr<xfile::Object> object;
    SaveData(Saver *owner, std::shared_ptr<xfile::Object> object);
    ~SaveData() override;
    HRESULT STDMETHODCALLTYPE GetSave(ID3DXFileSaveObject **out) override;
    HRESULT STDMETHODCALLTYPE GetName(LPSTR name, SIZE_T *size) override { return give_name(object->name, name, size); }
    HRESULT STDMETHODCALLTYPE GetId(LPGUID id) override { return give_id(object->id, id); }
    HRESULT STDMETHODCALLTYPE GetType(GUID *type) override { return give_id(object->type->id, type); }
    HRESULT STDMETHODCALLTYPE AddDataObject(REFGUID type, LPCSTR name, const GUID *id, SIZE_T size, LPCVOID data, ID3DXFileSaveData **out) override;
    HRESULT STDMETHODCALLTYPE AddDataReference(LPCSTR name, const GUID *id) override
    {
        if ((!name || !*name) && !id) return D3DXFERR_BADVALUE;
        return object->children.emplace_back(xfile::Reference{name ? name : "", id ? id_of(*id) : xfile::NO_ID}), S_OK;
    }
};
struct Saver final : Counted<ID3DXFileSaveObject> {
    Kept<File> owner;
    HANDLE file;
    const DWORD format;
    std::vector<std::shared_ptr<xfile::Object>> objects;
    Saver(File *owner, HANDLE file, DWORD format) : Counted(IID_ID3DXFileSaveObject), owner(owner), file(file), format(format) {}
    ~Saver() override { CloseHandle(file); }
    HRESULT make(REFGUID type, LPCSTR name, const GUID *id, SIZE_T size, LPCVOID data, ID3DXFileSaveData **out, std::shared_ptr<xfile::Object> &object)
    {
        if (!out) return D3DXFERR_BADVALUE;
        *out = nullptr;
        if (size && !data) return D3DXFERR_BADVALUE;
        auto known = xfile::find_template(owner->templates, id_of(type));
        if (!known) return D3DXFERR_BADTYPE;
        object = xfile::make_object(std::move(known), name ? name : "", id ? id_of(*id) : xfile::NO_ID);
        /* The texts in the data are at the program's addresses, which are 32 bits wide in a 32-bit one. */
        const bool narrow = kit_d3dx_memory.address != nullptr;
        const auto text = [&](uint64_t at) -> const uint8_t * { return narrow ? static_cast<const uint8_t *>(kit_d3dx_memory.place(static_cast<unsigned>(at))) : reinterpret_cast<const uint8_t *>(at); };
        if (const xfile::Problem problem = xfile::put_data(*object, data, size, narrow ? 4 : sizeof(void *), text)) return code(problem);
        return *out = new SaveData(this, object), S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetFile(ID3DXFile **out) override { return owner.give(out); }
    HRESULT STDMETHODCALLTYPE AddDataObject(REFGUID type, LPCSTR name, const GUID *id, SIZE_T size, LPCVOID data, ID3DXFileSaveData **out) override
    {
        std::shared_ptr<xfile::Object> object;
        const HRESULT hr = make(type, name, id, size, data, out, object);
        if (SUCCEEDED(hr)) objects.push_back(object);
        return hr;
    }
    HRESULT STDMETHODCALLTYPE Save() override
    {
        std::vector<uint8_t> bytes;
        if (HRESULT hr = file_of(objects, format, bytes); FAILED(hr)) return hr;
        DWORD written = 0;
        SetFilePointer(file, 0, nullptr, FILE_BEGIN);
        const bool whole = WriteFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) && written == bytes.size() && SetEndOfFile(file);
        return whole ? S_OK : D3DXFERR_BADFILE;
    }
};
SaveData::SaveData(Saver *owner, std::shared_ptr<xfile::Object> object) : Counted(IID_ID3DXFileSaveData), owner(owner), object(std::move(object)) {}
SaveData::~SaveData() = default;
HRESULT SaveData::GetSave(ID3DXFileSaveObject **out) { return owner.give(out); }
HRESULT SaveData::AddDataObject(REFGUID type, LPCSTR name, const GUID *id, SIZE_T size, LPCVOID data, ID3DXFileSaveData **out)
{
    std::shared_ptr<xfile::Object> made;
    const HRESULT hr = owner->make(type, name, id, size, data, out, made);
    if (SUCCEEDED(hr)) object->children.emplace_back(made);
    return hr;
}

HRESULT File::CreateSaveObject(LPCVOID name, D3DXF_FILESAVEOPTIONS options, D3DXF_FILEFORMAT format, ID3DXFileSaveObject **object)
{
    if (!object) return D3DXFERR_BADVALUE;
    *object = nullptr;
    if (!name || options > D3DXF_FILESAVE_TOWFILE || format > (D3DXF_FILEFORMAT_TEXT | D3DXF_FILEFORMAT_COMPRESSED)) return D3DXFERR_BADVALUE;
    const HANDLE file = options == D3DXF_FILESAVE_TOFILE ? CreateFileA(static_cast<const char *>(name), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr)
                                                         : CreateFileW(static_cast<const WCHAR *>(name), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return D3DXFERR_BADFILE;
    return *object = new Saver(this, file, format), S_OK;
}

} // namespace

bool place_of(ID3DXFileData *data, Place &out)
{
    const Place *place = nullptr;
    if (!data || FAILED(data->QueryInterface(OWN_DATA, reinterpret_cast<void **>(const_cast<Place **>(&place)))) || !place) return false;
    return out = *place, true;
}
ID3DXFileData *data_of(const std::shared_ptr<Source> &source, const xfile::Object *object)
{
    /* Its enumerator is there for GetEnum; the file behind that one has the known templates. */
    auto *file = new File;
    file->templates = source->file.templates();
    auto *all = new Enumerator(file, source);
    all->read_all();
    auto *made = new FileData(all, {source, object}, false);
    return all->Release(), file->Release(), made;
}
ID3DXFile *file_api()
{
    auto *file = new File;
    return file->templates = known_templates(), file;
}
ID3DXFileSaveData *save_data(ID3DXFileSaveObject *file, const std::shared_ptr<xfile::Object> &object) { return new SaveData(static_cast<Saver *>(file), object); }
void put_on_top(ID3DXFileSaveObject *file, const std::shared_ptr<xfile::Object> &object) { static_cast<Saver *>(file)->objects.push_back(object); }

} // namespace kit_x

extern "C" HRESULT WINAPI D3DXFileCreate(LPD3DXFILE *file) { return file ? (*file = new kit_x::File, S_OK) : D3DXFERR_BADVALUE; }
