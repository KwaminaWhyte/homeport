// Handles, objects with methods, and the libraries the program loads by name.
#include "bridge.h"
#include "../../kit/src/dsound/mixer.h"
#include "../../kit/src/opengl/gl.h"
#include "com_guest.h"
#include "found_dll.h"

#include <cctype>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <strings.h>
#include <unordered_map>
#include <unordered_set>

static std::unordered_map<uint32_t, void *> handle_objects;
static std::unordered_map<void *, uint32_t> handle_numbers;

static const HKEY REGISTRY_ROOTS[] = {HKEY_CLASSES_ROOT, HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE, HKEY_USERS};

uint32_t number_of(const void *object)
{
    auto value = reinterpret_cast<uintptr_t>(object);
    if (value <= UINT32_MAX) return static_cast<uint32_t>(value); // the program's own number: nothing of the Mac's is that low
    for (HKEY key : REGISTRY_ROOTS) {
        if (object == key) return static_cast<uint32_t>(value);
    }
    if (value > UINTPTR_MAX - 16) return static_cast<uint32_t>(value); // INVALID_HANDLE_VALUE, HWND_TOPMOST and the like
    void *key = const_cast<void *>(object);
    auto found = handle_numbers.find(key);
    if (found != handle_numbers.end()) return found->second;
    uint32_t number = object == GetModuleHandleA(nullptr) ? guest_base : 0x60000004u + static_cast<uint32_t>(handle_numbers.size()) * 4;
    handle_objects[number] = key;
    return handle_numbers[key] = number;
}

// Windows' calls that take a module, such as LoadString, read a converted DLL's resources from its file.
extern "C" HMODULE rr95_module_of_file(const char *name, const void *data, size_t size);
static void *converted_module(uint32_t base)
{
    for (size_t i = 0; i < guest_module_count; ++i) {
        const GuestModule &m = guest_modules[i];
        if (m.base != base) continue;
        void *module = rr95_module_of_file(m.name, m.data, m.size);
        handle_numbers[module] = base;
        return handle_objects[base] = module;
    }
    return nullptr;
}
void *object_of(uint32_t number)
{
    if (number < 0x10000) return reinterpret_cast<void *>(static_cast<uintptr_t>(number));
    if (number > 0xfffffff0u) return reinterpret_cast<void *>(static_cast<intptr_t>(static_cast<int32_t>(number)));
    for (HKEY key : REGISTRY_ROOTS) {
        if (number == static_cast<uint32_t>(reinterpret_cast<uintptr_t>(key))) return key;
    }
    if (number == guest_base) return GetModuleHandleA(nullptr);
    auto found = handle_objects.find(number);
    if (found != handle_objects.end()) return found->second;
    if (void *module = converted_module(number)) return module;
    guest_stop("it used 0x%x as a handle, which it was never given", number);
}

// Of a message, which may carry anything in place of a handle.
void *object_or_number(uint32_t number)
{
    bool known = number < 0x10000 || number > 0xfffffff0u || number == guest_base || handle_objects.count(number);
    return known ? object_of(number) : reinterpret_cast<void *>(static_cast<uintptr_t>(number));
}

struct ComObject { IUnknown *object; const char *type; };
static std::unordered_map<uint32_t, ComObject> com_objects;
static std::map<std::pair<IUnknown *, std::string>, uint32_t> com_numbers;
// A direct-mapped cache in front of com_objects: method calls look up their wrapper on every
// call, and this keeps them out of the hash map in the common case. Address match is checked
// so a collision just falls back to the map.
enum { COM_CACHE_SIZE = 8192 };
struct ComCacheEntry { uint32_t address = 0; const ComObject *object = nullptr; };
static ComCacheEntry com_cache[COM_CACHE_SIZE];
static uint32_t com_cache_slot(uint32_t address)
{
    return ((address ^ (address >> 16)) * 2654435761u) & (COM_CACHE_SIZE - 1);
}
static void com_cache_put(uint32_t address, const ComObject *object)
{
    ComCacheEntry &slot = com_cache[com_cache_slot(address)];
    slot.address = address;
    slot.object = object;
}
static void com_cache_forget(uint32_t address)
{
    ComCacheEntry &slot = com_cache[com_cache_slot(address)];
    if (slot.address == address) { slot.address = 0; slot.object = nullptr; }
}
static const ComObject *com_find(uint32_t address)
{
    if (!address) return nullptr;
    const ComCacheEntry &slot = com_cache[com_cache_slot(address)];
    if (slot.address == address) return slot.object;
    auto found = com_objects.find(address);
    if (found == com_objects.end()) return nullptr;
    com_cache_put(address, &found->second);
    return &found->second;
}

uint32_t com_number(IUnknown *object, const char *type)
{
    if (object) {
        if (uint32_t own = com_guest_address(object)) return own; // it comes back as the address it had
    }
    type = com_own_type(object, type);
    auto key = std::make_pair(object, std::string(type));
    auto found = com_numbers.find(key);
    if (found != com_numbers.end()) return found->second;
    static std::unordered_map<std::string, uint32_t> tables;
    uint32_t &table = tables[type];
    if (!table) table = bridge_methods(type);
    uint32_t address = guest_alloc(8);
    M32(address) = table;
    ComObject &entry = com_objects[address] = {object, type};
    com_cache_put(address, &entry);
    return com_numbers[key] = address;
}

const char *com_type(uint32_t address)
{
    const ComObject *found = com_find(address);
    return found ? found->type : nullptr;
}

// Surfaces that belonged to another one, and went with it. Programs let go of those afterwards, which does nothing on Windows.
static std::unordered_set<uint32_t> com_gone_objects;
struct Gone final : IUnknown {
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **out) override { return *out = nullptr, E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE AddRef() override { return 0; }
    ULONG STDMETHODCALLTYPE Release() override { return 0; }
};
static Gone com_gone_object;

// The program's address for an object it got by an interface that has no table here. It can hold it, ask it for others
// and hand it back to the kit; calling one of its own methods ends with a message.
static uint32_t com_unnamed_number(IUnknown *object)
{
    auto known = com_numbers.lower_bound({object, std::string()});
    if (known != com_numbers.end() && known->first.first == object) return known->second;
    return com_number(object, "IUnknown");
}

IUnknown *com_object(uint32_t address)
{
    if (!address) return nullptr;
    if (const ComObject *entry = com_find(address)) return entry->object;
    // The kit reads the insides of its own objects, so one of the program's cannot stand in for them.
    if (com_guest_is_object(address)) guest_stop("it gave its own object 0x%x to a call that only takes one of Windows' own", address);
    guest_stop("it used 0x%x as an object, which it was never given", address);
}

IUnknown *com_any_object(uint32_t address)
{
    if (!address) return nullptr;
    if (const ComObject *entry = com_find(address)) return entry->object;
    if (com_gone_objects.count(address)) return &com_gone_object;
    if (IUnknown *own = com_guest_object(address)) return own;
    guest_stop("it used 0x%x as an object, which it was never given", address);
}

void com_forget(IUnknown *object, bool gone)
{
    auto it = com_numbers.lower_bound({object, std::string()});
    while (it != com_numbers.end() && it->first.first == object) {
        uint32_t address = it->second;
        com_cache_forget(address);
        auto object_entry = com_objects.find(address);
        if (object_entry != com_objects.end()) com_objects.erase(object_entry);
        if (gone) com_gone_objects.insert(address);
        else guest_free(address);
        it = com_numbers.erase(it);
    }
}

void com_release(Cpu *c)
{
    uint32_t address = argument(c, 0);
    IUnknown *object = com_any_object(address);
    ULONG left = object->Release();
    if (!left && object != &com_gone_object) com_ended(object);
    finish(c, left, 1);
}

void com_addref(Cpu *c)
{
    finish(c, com_any_object(argument(c, 0))->AddRef(), 1);
}

void com_query(Cpu *c)
{
    uint32_t address = argument(c, 0);
    IUnknown *target = com_any_object(address);
    const ComObject *found = com_find(address);
    const char *own = found ? found->type : nullptr;
    const GUID &iid = *pointer<IID>(argument(c, 1));
    const char *type = com_iid_is_iunknown(iid) ? own : com_iid_type(iid);
    void *out = nullptr;
    HRESULT result = target->QueryInterface(iid, &out);
    uint32_t out_at = argument(c, 2);
    if (FAILED(result) || !out) {
        if (out_at) M32(out_at) = 0;
        finish(c, static_cast<uint32_t>(result == S_OK ? E_FAIL : result), 3);
        return;
    }
    uint32_t number = 0;
    if (own && com_has_versions(own) && out != target) {
        com_same_object(target, static_cast<IUnknown *>(out));
        // IUnknown is one fixed version of the object, the first.
        if (com_iid_is_iunknown(iid)) type = !strncmp(own, "IDirectDrawSurface", 18) ? "IDirectDrawSurface" : !strncmp(own, "IDirectDraw", 11) ? "IDirectDraw" : nullptr;
    } else if (com_iid_is_iunknown(iid) && out != target) type = nullptr; // another of its interfaces, which has a table of its own
    if (type) {
        // The general interfaces are the start of the object's own: it stays one object with one address.
        bool general = !strcmp(type, "ID3D11DeviceChild") || !strcmp(type, "ID3D11Resource") || !strcmp(type, "ID3D11View") ||
            !strcmp(type, "ID3D10DeviceChild") || !strcmp(type, "ID3D10Resource") || !strcmp(type, "ID3D10View") || !strcmp(type, "ID3D10Asynchronous") ||
            !strcmp(type, "IDirect3DBaseTexture8") || !strcmp(type, "IDirect3DResource8");
        number = com_number(static_cast<IUnknown *>(out), general && out == target ? (own ? own : type) : type);
    } else {
        number = found && out == target ? address : com_unnamed_number(static_cast<IUnknown *>(out));
    }
    if (out_at) M32(out_at) = number;
    finish(c, static_cast<uint32_t>(result), 3);
}

// The bridge finds Windows' functions by name alone, or by their library and number. A library's module only says which it is.
static const uint32_t WINDOWS_MODULE = 0x6fff0000u;
static std::vector<std::string> libraries;
static uint32_t library(std::string name)
{
    for (char &letter : name) letter = static_cast<char>(std::toupper(static_cast<unsigned char>(letter)));
    size_t i = 0;
    while (i < libraries.size() && libraries[i] != name) ++i;
    if (i == libraries.size()) libraries.push_back(name);
    return WINDOWS_MODULE + static_cast<uint32_t>(i) * 16;
}

// What the program calls converted DLLs that it wrote itself, without the folder and in small letters.
static std::unordered_map<std::string, uint32_t> other_names;
static std::string small(std::string name)
{
    for (char &c : name) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return name;
}
uint32_t guest_module_base(const char *path)
{
    if (!path) return 0;
    std::string name = path;
    size_t slash = name.find_last_of("\\/");
    if (slash != std::string::npos) name = name.substr(slash + 1);
    size_t dot = name.find_last_of('.');
    std::string stem = dot == std::string::npos ? name : name.substr(0, dot);
    for (size_t i = 0; i < guest_module_count; ++i) {
        std::string have = guest_modules[i].name;
        size_t at = have.find_last_of('.');
        if (at != std::string::npos) have = have.substr(0, at);
        if (!strcasecmp(stem.c_str(), have.c_str())) return guest_modules[i].base;
    }
    char own[MAX_PATH] = "";
    if (dot != std::string::npos && GetModuleFileNameA(nullptr, own, sizeof own) && !strcasecmp(name.c_str(), std::strrchr(own, '\\') ? std::strrchr(own, '\\') + 1 : own)) return guest_base;
    auto other = other_names.find(small(name));
    return other == other_names.end() ? 0 : other->second;
}
const char *guest_module_name(uint32_t base)
{
    for (size_t i = 0; i < guest_module_count; ++i) {
        if (guest_modules[i].base == base) return guest_modules[i].name;
    }
    return nullptr;
}
// Finds an export's RVA by name or ordinal. A forwarder is an RVA inside the export directory itself.
static bool export_lookup(uint32_t base, const char *wanted, uint32_t ordinal, uint32_t *out)
{
    uint32_t pe = M32(base + 0x3c);
    if (M32(base + pe) != 0x00004550u) return false;
    uint32_t size = M32(base + pe + 24 + 56);
    uint32_t export_rva = M32(base + pe + 24 + 96);
    if (!export_rva || export_rva >= size) return false;
    uint32_t dir = base + export_rva;
    uint32_t functions = M32(dir + 28), names = M32(dir + 32), ordinals = M32(dir + 36);
    uint32_t count_names = M32(dir + 24), count_functions = M32(dir + 20), base_ordinal = M32(dir + 16);
    if (count_names > 65536 || count_functions > 65536 || names >= size || functions >= size || ordinals >= size) return false;
    if (wanted) {
        for (uint32_t i = 0; i < count_names; ++i) {
            uint32_t name_rva = M32(base + names + i * 4);
            if (name_rva >= size) continue;
            if (!strcmp(pointer<char>(base + name_rva), wanted)) {
                uint32_t index = M16(base + ordinals + i * 2);
                if (index >= count_functions) return false;
                uint32_t rva = M32(base + functions + index * 4);
                if (!rva) return false;
                *out = rva;
                return true;
            }
        }
        return false;
    }
    if (ordinal < base_ordinal || ordinal - base_ordinal >= count_functions) return false;
    uint32_t rva = M32(base + functions + (ordinal - base_ordinal) * 4);
    if (!rva) return false;
    *out = rva;
    return true;
}

static uint32_t resolve_export_name(uint32_t base, const char *wanted, int depth);
static uint32_t resolve_export_ordinal(uint32_t base, uint32_t ordinal, int depth);
static uint32_t resolve_export_rva(uint32_t base, uint32_t rva, int depth);

// Resolves a forwarder such as KERNEL32.Sleep or D3DX9_43.#5 to a converted module's export or a bridge call.
static uint32_t resolve_forwarder(uint32_t base, uint32_t rva, int depth)
{
    if (depth > 16) return 0;
    uint32_t pe = M32(base + 0x3c), size = M32(base + pe + 24 + 56);
    if (rva >= size) return 0;
    const char *text = pointer<char>(base + rva);
    size_t limit = size - rva, length = 0;
    while (length < limit && text[length]) ++length;
    if (!length || length == limit) return 0;
    std::string forwarder(text, length);
    size_t dot = forwarder.find_last_of('.');
    if (dot == std::string::npos || !dot || dot + 1 >= forwarder.size()) return 0;
    std::string lib = forwarder.substr(0, dot), symbol = forwarder.substr(dot + 1);
    size_t slash = lib.find_last_of("\\/");
    if (slash != std::string::npos) lib = lib.substr(slash + 1);
    std::string lower = lib;
    for (char &letter : lower) letter = static_cast<char>(std::tolower(static_cast<unsigned char>(letter)));
    for (const char *extension : {".dll", ".ocx", ".drv", ".sys"}) {
        size_t n = strlen(extension);
        if (lower.size() > n && lower.compare(lower.size() - n, n, extension) == 0) {
            lib.resize(lib.size() - n);
            break;
        }
    }
    if (uint32_t target = guest_module_base(lib.c_str())) {
        if (symbol[0] == '#') {
            if (symbol.size() < 2) return 0;
            char *end = nullptr;
            unsigned long ordinal = strtoul(symbol.c_str() + 1, &end, 10);
            if (!end || *end || ordinal > 0xffff) return 0;
            return resolve_export_ordinal(target, static_cast<uint32_t>(ordinal), depth + 1);
        }
        return resolve_export_name(target, symbol.c_str(), depth + 1);
    }
    if (symbol[0] == '#') {
        if (symbol.size() < 2) return 0;
        char *end = nullptr;
        unsigned long ordinal = strtoul(symbol.c_str() + 1, &end, 10);
        if (!end || *end || ordinal > 0xffff) return 0;
        for (char &letter : lib) letter = static_cast<char>(std::toupper(static_cast<unsigned char>(letter)));
        std::string name = lib + "#" + std::to_string(ordinal);
        return bridge_address(name.c_str());
    }
    return bridge_address_in(lib.c_str(), symbol.c_str());
}

static uint32_t resolve_export_rva(uint32_t base, uint32_t rva, int depth)
{
    uint32_t pe = M32(base + 0x3c);
    uint32_t export_rva = M32(base + pe + 24 + 96), export_size = M32(base + pe + 24 + 100);
    if (export_size && rva >= export_rva && rva < export_rva + export_size) return resolve_forwarder(base, rva, depth);
    return base + rva;
}

static uint32_t resolve_export_name(uint32_t base, const char *wanted, int depth)
{
    if (depth > 16) return 0;
    uint32_t rva = 0;
    if (!export_lookup(base, wanted, 0, &rva)) return 0;
    return resolve_export_rva(base, rva, depth + 1);
}

static uint32_t resolve_export_ordinal(uint32_t base, uint32_t ordinal, int depth)
{
    if (depth > 16) return 0;
    uint32_t rva = 0;
    if (!export_lookup(base, nullptr, ordinal, &rva)) return 0;
    return resolve_export_rva(base, rva, depth + 1);
}
static uint32_t module(const std::string &path)
{
    if (uint32_t base = guest_module_base(path.c_str())) return base;
    std::string name = path.substr(path.find_last_of("\\/") + 1);
    for (const GuestLeftOut *left = guest_left_out; left->library; ++left) {
        if (!strcasecmp(name.substr(0, name.find_last_of('.')).c_str(), left->library)) return SetLastError(left->error), 0;
    }
    name = name.substr(0, name.find('.'));
    // Those that games load while they run, if they are there.
    for (const char *start : {"D3DX9_", "XAUDIO2_", "X3DAUDIO1_", "XAPOFX1_"}) if (!strncasecmp(name.c_str(), start, strlen(start))) return library(name);
    for (const char *known : {"KERNEL32", "NTDLL", "WINMM", "KERNELBASE", "USER32", "WS2_32", "WSOCK32", "DINPUT", "DINPUT8", "DSOUND", "DDRAW", "GDI32", "OPENGL32", "GLU32",
                              "D3DXOF", "D3D8", "D3D9", "D3D10", "D3D10_1", "D3D10CORE", "D3D11", "D3D12", "DXGI", "D3DCOMPILER_43", "D3DCOMPILER_46", "D3DCOMPILER_47",
                              "DPNHPAST", "XINPUT1_1", "XINPUT1_2", "XINPUT1_3", "XINPUT1_4", "XINPUT9_1_0", "RICHED32", "RICHED20", "MSFTEDIT", "DBGHELP", "AVRT", "OLE32", "MSACM32", "MSVCRT", "POWRPROF", "FAULTREP",
                              "ADVAPI32", "SHELL32", "OLEAUT32", "SHLWAPI", "VERSION", "IMM32", "COMCTL32", "COMDLG32", "PSAPI", "MF", "MFPLAT", "MFREADWRITE"}) {
        if (!strcasecmp(name.c_str(), known)) return library(name);
    }
    for (size_t i = 0; i < guest_import_count; ++i) {
        if (!strcasecmp(name.c_str(), guest_imports[i].library)) return library(name);
    }
    last_words_missing(name.c_str());
    SetLastError(ERROR_MOD_NOT_FOUND);
    return 0;
}
std::string narrow(const uint16_t *text)
{
    std::string out;
    for (; *text; ++text) out += *text < 256 ? static_cast<char>(*text) : '?';
    return out;
}
static std::string text_at(uint32_t address, bool wide) { return wide ? narrow(pointer<uint16_t>(address)) : pointer<char>(address); }

template <bool Wide, int Arguments> static void bridge_module(Cpu *c)
{
    if (!argument(c, 0)) return finish(c, guest_base, Arguments);
    const std::string path = text_at(argument(c, 0), Wide);
    const uint32_t base = guest_module_base(path.c_str());
    if (base && base != guest_base && !guest_module_started(base)) return SetLastError(ERROR_MOD_NOT_FOUND), finish(c, 0, Arguments); // it is there, but not loaded
    finish(c, module(path), Arguments);
}
static bool left_out(const std::string &name)
{
    const std::string stem = name.substr(0, name.find_last_of('.'));
    for (const GuestLeftOut *left = guest_left_out; left->library; ++left) if (!strcasecmp(stem.c_str(), left->library)) return true;
    return false;
}
// Not by its name, so perhaps a DLL that the program has written: by what is in the file.
static uint32_t load_file(const std::string &path)
{
    const DWORD error = GetLastError();
    const std::string name = path.substr(path.find_last_of("\\/") + 1);
    const int number = left_out(name) ? -1 : guest_dll_in_file(path, 0x14c);
    if (number < 0) return SetLastError(error), 0;
    const uint32_t base = other_names[small(name)] = guest_modules[number].base;
    return guest_load_module(base);
}
template <bool Wide, int Arguments> static void bridge_load_library(Cpu *c)
{
    uint32_t name = argument(c, 0), found = 0;
    if (name) {
        std::string path = text_at(name, Wide);
        const DWORD kind = Arguments == 3 ? argument(c, 2) & (LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_DATAFILE_EXCLUSIVE | LOAD_LIBRARY_AS_IMAGE_RESOURCE) : 0;
        const uint32_t base = guest_module_base(path.c_str());
        // Only its resources, so any file does. No code of a converted DLL runs for that either.
        if (kind && !(base && guest_module_started(base))) {
            HMODULE file = LoadLibraryExA(path.c_str(), nullptr, kind);
            found = file ? number_of(file) : 0;
        }
        if (found || (kind && !base)) {
        } else if (base) {
            found = guest_load_module(base);
            if (!found) SetLastError(1114u); // ERROR_DLL_INIT_FAILED
        } else if (found = module(path); !found) found = load_file(path);
    }
    finish(c, found, Arguments);
}
static void bridge_GetModuleHandleExW(Cpu *c)
{
    enum { STAYS = 1, COUNT_AS_IT_IS = 2, FROM_ADDRESS = 4 };
    const uint32_t flags = argument(c, 0), name = argument(c, 1), out = argument(c, 2);
    if (!out || (flags & STAYS && flags & COUNT_AS_IT_IS)) return SetLastError(ERROR_INVALID_PARAMETER), finish(c, 0, 3);
    uint32_t found = guest_base;
    if (flags & FROM_ADDRESS) found = guest_module_at(name);
    else if (name) {
        const std::string path = text_at(name, true);
        const uint32_t base = guest_module_base(path.c_str());
        found = base && base != guest_base && !guest_module_started(base) ? 0 : module(path);
    }
    if (!found) SetLastError(ERROR_MOD_NOT_FOUND);
    else if (flags & STAYS) guest_keep_module(found);
    else if (!(flags & COUNT_AS_IT_IS) && guest_module_started(found)) guest_load_module(found); // one more reference
    M32(out) = found;
    finish(c, found != 0, 3);
}
static void bridge_FreeLibrary(Cpu *c)
{
    uint32_t base = argument(c, 0);
    bool ok = true;
    if (!base) ok = false;
    else if (base != guest_base && guest_module_name(base)) ok = guest_unload_module(base);
    if (!ok) SetLastError(ERROR_INVALID_HANDLE);
    finish(c, ok ? 1u : 0u, 1);
}
static void bridge_DisableThreadLibraryCalls(Cpu *c)
{
    uint32_t base = argument(c, 0);
    bool ok = true;
    if (guest_module_name(base)) ok = guest_disable_thread_library_calls(base);
    finish(c, ok ? 1u : 0u, 1);
}
static void bridge_GetProcAddress(Cpu *c)
{
    uint32_t handle = argument(c, 0), name = argument(c, 1), address = 0;
    if (!handle) handle = guest_base; // the program, which may give something to its plug-ins
    if (handle == guest_base || guest_module_name(handle)) {
        if (name >= 0x10000) address = resolve_export_name(handle, pointer<char>(name), 0);
        else address = resolve_export_ordinal(handle, name, 0);
    } else {
        uint32_t which = (handle - WINDOWS_MODULE) / 16;
        std::string numbered = which < libraries.size() ? libraries[which] + "#" + std::to_string(name) : "";
        address = name < 0x10000 || which >= libraries.size() ? bridge_address(name < 0x10000 ? numbered.c_str() : pointer<char>(name)) : bridge_address_in(libraries[which].c_str(), pointer<char>(name));
        // The newer functions of OpenGL are in the bridge too, but only wglGetProcAddress tells of them.
        if (name >= 0x10000 && which < libraries.size() && libraries[which] == "OPENGL32" && !kit_gl_exports(pointer<char>(name))) address = 0;
    }
    if (!address) SetLastError(ERROR_PROC_NOT_FOUND), last_words_missing(name < 0x10000 ? ("#" + std::to_string(name)).c_str() : pointer<char>(name));
    finish(c, address, 2);
}

static void bridge_ComUnknownMethod(Cpu *c)
{
    const ComObject *object = com_find(argument(c, 0));
    guest_stop("it called a method of an interface that the bridge does not have, on %s 0x%x", object ? object->type : "object", argument(c, 0));
}

BRIDGE_TABLE(guest_bridge_core) {
    {"IUnknown::QueryInterface", com_query}, {"IUnknown::AddRef", com_addref}, {"IUnknown::Release", com_release},
    {"ComUnknownMethod", bridge_ComUnknownMethod},
    {"GetModuleHandleA", bridge_module<false, 1>}, {"GetModuleHandleW", bridge_module<true, 1>},
    {"LoadLibraryA", bridge_load_library<false, 1>}, {"LoadLibraryW", bridge_load_library<true, 1>},
    {"LoadLibraryExA", bridge_load_library<false, 3>}, {"LoadLibraryExW", bridge_load_library<true, 3>},
    OWN(GetModuleHandleExW), OWN(FreeLibrary), OWN(GetProcAddress), OWN(DisableThreadLibraryCalls), {nullptr, nullptr},
};
