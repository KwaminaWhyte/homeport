// What a 64-bit program can reach outside itself: Windows' functions by name and by address, the methods of objects, the functions
// that it gives to Windows, and the libraries it loads by name.
#include "crt64.h"
#include "found_dll.h"
#include "../../kit/src/dsound/mixer.h"
#include "../../kit/src/opengl/gl.h"
#include "../../kit/src/vulkan/kit_vulkan.h"

#include <strings.h>

#include <cctype>
#include <cstdlib>
#include <unordered_map>
#include <unordered_set>

#define TABLES64(X) X(guest_modules_bridge64) X(guest_threads64) X(guest_kernel64) X(guest_user64) X(guest_wide64) X(guest_memory64) X(guest_exceptions64) X(guest_cpp_exceptions64) \
    X(guest_crt64) X(guest_crt_versions64) X(guest_crt_text64) X(guest_stdio64) X(guest_d3d9_64) X(guest_d3dx64) X(guest_d3dx_missing64) X(guest_d3d9_calls64) \
    X(guest_d3d11_64) X(guest_d3d10_64) X(guest_d3d12_64) X(guest_more64) X(guest_paths64) X(guest_msvcp64) X(guest_files64) X(guest_ntfiles64) X(guest_xaudio2_64) \
    X(guest_net64) X(guest_process64) X(guest_input_wide64) X(guest_capture64) X(guest_net_events64) X(guest_net_names64) X(guest_pool64) X(guest_steam64) X(guest_symbols64) X(guest_script64) X(guest_programs64) X(guest_small64) X(guest_ole64) X(guest_browser64) X(guest_compiler64) X(guest_system64) X(guest_gl64) X(guest_wgl64) X(guest_menus64) X(guest_folders64) X(guest_absent64) X(guest_calls64) X(guest_mono64) X(guest_vulkan64)
#define DECLARE(table) extern const Bridge64 table[];
TABLES64(DECLARE)

struct Named { uint64_t address; GuestCall64 call; const char *name; };
static std::unordered_map<std::string, Named> by_name;
static std::unordered_map<uint64_t, KnownCall64> by_address;
static std::unordered_map<uint64_t, uint64_t> guest_of_entry;
static std::unordered_set<uint64_t> tables_seen;
static std::vector<const Interface64 *> interfaces;

void guest_know64(uint64_t address, GuestCall64 call, const char *name)
{
    if (address) by_address.emplace(address, KnownCall64{call, name});
}
bool bridge_known64(uint64_t address, KnownCall64 *known)
{
    auto found = by_address.find(address);
    if (found == by_address.end()) return false;
    *known = found->second;
    return true;
}
uint64_t bridge_address64(const char *name)
{
    static const std::unordered_map<std::string_view, const char *> same = {
#define SAME_NAME(name, other) {name, other},
#define SAME_NAME64(name, other) {name, other},
#include "crt_same.inc"
    };
    auto found = by_name.find(name);
    if (auto other = same.find(name); found == by_name.end() && other != same.end()) return bridge_address64(other->second);
    // api-ms-win-crt-private has the C library's functions a second time, with _o_ before the name, and vcruntime140 a few of kernel32's.
    for (const char *before : {"_o_", "__vcrt_"})
        if (found == by_name.end() && !std::strncmp(name, before, std::strlen(before))) found = by_name.find(name + std::strlen(before));
    return found == by_name.end() ? 0 : found->second.address;
}
// A call of one library. Where it does something else there than under the same name in others, it stands in the bridge as LIBRARY!name.
extern "C" uint64_t bridge_address_in64(const char *library, const char *name)
{
    std::string own(library, std::strcspn(library, "."));
    for (char &letter : own) letter = static_cast<char>(std::toupper(static_cast<unsigned char>(letter)));
    own += '!', own += name;
    const uint64_t address = bridge_address64(own.c_str());
    return address ? address : bridge_address64(name);
}
void bridge_start64(void)
{
    standard_start64(), bridge_objects64(), bridge_objects_d3d9_64(), bridge_objects_d3d11_64(), bridge_objects_d3d10_64(), bridge_objects_d3d12_64(), bridge_objects_xaudio2_64();
#define ADDRESS(table) table,
    static const Bridge64 *const all[] = {TABLES64(ADDRESS)};
    for (const Bridge64 *table : all) {
        for (const Bridge64 *b = table; b->name; ++b) {
            auto address = reinterpret_cast<uint64_t>(b->address);
            if (!address) continue; // the kit was built without it
            by_name.emplace(b->name, Named{address, b->call, b->name});
            if (b->call) guest_know64(address, b->call, b->name);
        }
    }
    crt_start64(); // it asks for calls by name
}

// -- The program's functions in the kit's hands ------------------------------------

static void back_into_program(Cpu64 *c, uint64_t target) { call_guest64(c, guest_of_entry.at(target)); }
void entry_made64(const void *entry, uint64_t guest)
{
    auto address = reinterpret_cast<uint64_t>(entry);
    guest_of_entry[address] = guest;
    guest_know64(address, back_into_program, "one of its own functions");
}
uint64_t entry_guest64(const void *entry)
{
    auto address = reinterpret_cast<uint64_t>(entry);
    auto found = guest_of_entry.find(address);
    return found == guest_of_entry.end() ? address : found->second;
}

// -- Objects -------------------------------------------------------------------------

void com_register64(const Interface64 &type, void *object)
{
    auto table = *static_cast<const uint64_t *const *>(object);
    // One table can be seen through several interfaces: each has more of it than the one it is made from.
    if (!tables_seen.insert(reinterpret_cast<uint64_t>(table) << 10 | static_cast<uint64_t>(type.count)).second) return;
    if (guest_module_at64(reinterpret_cast<uint64_t>(table)) >= 0) return; // the program's own object
    for (int i = 0; i < type.count; ++i) {
        const Method64 &m = type.methods[i];
        if (guest_module_at64(table[m.slot]) < 0) guest_know64(table[m.slot], m.call, m.name);
    }
}
void com_given64(const Interface64 &type, const void *object)
{
    auto table = *static_cast<const uint64_t *const *>(object);
    if (guest_module_at64(table[0]) < 0) return; // the kit's own
    for (int i = 0; i < type.count; ++i) {
        const Method64 &m = type.methods[i];
        if (m.shape && guest_module_at64(table[m.slot]) >= 0) guest_shape64(table[m.slot], m.shape);
    }
}
void com_interfaces64(const Interface64 *const *all, int count) { interfaces.insert(interfaces.end(), all, all + count); }
bool com_seen_iid64(const GUID &iid, void *object)
{
    static const GUID unknown = {0, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}};
    static const Method64 methods[] = {{0, method64<&IUnknown::QueryInterface>, "IUnknown::QueryInterface"}, {1, method64<&IUnknown::AddRef>, "IUnknown::AddRef"},
                                       {2, method64<&IUnknown::Release>, "IUnknown::Release"}};
    static const Interface64 general = {"IUnknown", &unknown, methods, 3};
    for (const Interface64 *type : interfaces) {
        if (type->iid && !std::memcmp(type->iid, &iid, sizeof iid)) return com_register64(*type, object), true;
    }
    if (std::memcmp(&unknown, &iid, sizeof iid) && guest_module_at64(*static_cast<const uint64_t *>(object)) < 0) {
        char name[48];
        std::snprintf(name, sizeof name, "interface %08x-%04x-%04x", static_cast<unsigned>(iid.Data1), iid.Data2, iid.Data3);
        last_words_missing(name);
        return false;
    }
    return com_register64(general, object), true;
}

// -- Libraries -----------------------------------------------------------------------

std::string narrow64(const WCHAR *text)
{
    std::string out;
    for (; *text; ++text) out += *text < 256 ? static_cast<char>(*text) : '?';
    return out;
}

// The bridge finds Windows' functions by name alone, or by their library and number. A library's module only says which it is.
static const uint64_t WINDOWS_MODULE = 0x6fff0000u;
static std::vector<std::string> libraries;
static uint64_t library(std::string name)
{
    for (char &letter : name) letter = static_cast<char>(std::toupper(static_cast<unsigned char>(letter)));
    size_t i = 0;
    while (i < libraries.size() && libraries[i] != name) ++i;
    if (i == libraries.size()) libraries.push_back(name);
    return WINDOWS_MODULE + i * 16;
}
static std::string stem_of(const std::string &path)
{
    std::string name = path.substr(path.find_last_of("\\/") + 1);
    size_t dot = name.find_last_of('.');
    return dot == std::string::npos ? name : name.substr(0, dot);
}
// What the program calls converted DLLs that it wrote itself, without the folder and in small letters.
static std::unordered_map<std::string, int> other_names;
static std::string small_name(const std::string &path)
{
    std::string name = path.substr(path.find_last_of("\\/") + 1);
    for (char &c : name) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return name;
}
static int converted_module(const std::string &path)
{
    std::string stem = stem_of(path);
    for (size_t i = 0; i < guest_module_count64; ++i) {
        if (!strcasecmp(stem.c_str(), stem_of(guest_modules64[i].name).c_str())) return static_cast<int>(i);
    }
    auto other = other_names.find(small_name(path));
    return other == other_names.end() ? -1 : other->second;
}
static int module_number(uint64_t handle)
{
    for (size_t i = 0; i < guest_module_count64; ++i) if (guest_base64(i) == handle) return static_cast<int>(i);
    return -1;
}
uint64_t guest_library64(const std::string &path)
{
    if (int number = converted_module(path); number >= 0) return guest_base64(static_cast<size_t>(number));
    std::string name = stem_of(path);
    if (!strcasecmp(name.c_str(), "mono-2.0-bdwgc") || !strcasecmp(name.c_str(), "mono-2.0-sgen") || !strcasecmp(name.c_str(), "mono")) return library("MONO-2.0-BDWGC");
    for (const GuestLeftOut *left = guest_left_out; left->library; ++left) if (!strcasecmp(name.c_str(), left->library)) return SetLastError(left->error), 0;
    // Those that games load while they run, if they are there.
    for (const char *start : {"D3DX9_", "XAUDIO2_", "X3DAUDIO1_", "XAPOFX1_", "API-MS-WIN-", "EXT-MS-"}) if (!strncasecmp(name.c_str(), start, strlen(start))) return library(name);
    if (!strcasecmp(name.c_str(), "VULKAN-1") && kit_vulkan_function("vkCreateInstance")) return library("VULKAN-1");
    for (const char *known : {"KERNEL32", "NTDLL", "WINMM", "KERNELBASE", "USER32", "GDI32", "ADVAPI32", "SHELL32", "OLE32", "WS2_32", "WSOCK32", "DINPUT", "DINPUT8",
                              "DSOUND", "DDRAW", "OPENGL32", "GLU32", "D3D8", "D3D9", "D3D10", "D3D10_1", "D3D10CORE", "D3D11", "D3D12", "DXGI", "D3DCOMPILER_43", "D3DCOMPILER_46", "D3DCOMPILER_47", "MSVCRT",
                              "UCRTBASE", "VCRUNTIME140", "VCRUNTIME140_1", "XINPUT1_1", "XINPUT1_2", "XINPUT1_3", "XINPUT1_4", "XINPUT9_1_0", "IPHLPAPI",
                              "OLEAUT32", "SHLWAPI", "VERSION", "IMM32", "COMCTL32", "COMDLG32", "PSAPI", "SETUPAPI", "CFGMGR32", "USP10", "WINHTTP", "DBGHELP",
                              "COMBASE", "DWMAPI", "SHCORE", "HID", "AVRT", "BCRYPT", "BCRYPTPRIMITIVES", "USERENV", "WER", "MMDEVAPI", "MFPLAT", "MFREADWRITE", "MF", "SECUR32", "SSPICLI", "CRYPT32", "WINTRUST", "IMAGEHLP", "DNSAPI", "GDIPLUS", "POWRPROF", "FAULTREP"}) {
        if (!strcasecmp(name.c_str(), known)) return library(name);
    }
    for (size_t i = 0; i < guest_import_count64; ++i) {
        if (!strcasecmp(name.c_str(), stem_of(guest_imports64[i].library).c_str())) return library(name);
    }
    last_words_missing(name.c_str());
    SetLastError(ERROR_MOD_NOT_FOUND);
    return 0;
}

// The kit takes a converted DLL's resources from its file.
extern "C" HMODULE rr95_module_of_file(const char *name, const void *data, size_t size);
HINSTANCE module_in64(uint64_t value)
{
    static std::unordered_map<uint64_t, HINSTANCE> files;
    const int number = module_number(value);
    if (number == 0) return GetModuleHandleA(nullptr);
    if (number < 0) return value - WINDOWS_MODULE < 0x10000 ? nullptr : reinterpret_cast<HINSTANCE>(value);
    auto found = files.find(value);
    if (found == files.end()) {
        const GuestModule64 &m = guest_modules64[number];
        found = files.emplace(value, rr95_module_of_file(m.name, m.data, *m.size)).first;
    }
    return found->second;
}
uint64_t module_out64(HINSTANCE value) { return value && value == GetModuleHandleA(nullptr) ? guest_base64(0) : reinterpret_cast<uint64_t>(value); }

static uint64_t export_of(size_t module, const char *wanted, uint32_t number, int depth);
static uint64_t in_library(const std::string &name, const char *wanted, uint32_t number) // by its name, or by its number
{
    return wanted ? bridge_address_in64(name.c_str(), wanted) : bridge_address64((name + "#" + std::to_string(number)).c_str());
}
static uint64_t forwarded(const std::string &to, int depth) // KERNEL32.Sleep or D3DX9_43.#5
{
    size_t dot = to.find_last_of('.');
    if (dot == std::string::npos || depth > 16) return 0;
    std::string from = to.substr(0, dot) + ".dll", symbol = to.substr(dot + 1);
    bool numbered = symbol[0] == '#';
    auto number = static_cast<uint32_t>(numbered ? std::strtoul(symbol.c_str() + 1, nullptr, 10) : 0);
    if (int module = converted_module(from); module >= 0) return export_of(static_cast<size_t>(module), numbered ? nullptr : symbol.c_str(), number, depth + 1);
    return in_library(libraries[(library(stem_of(from)) - WINDOWS_MODULE) / 16], numbered ? nullptr : symbol.c_str(), number);
}
static uint64_t export_of(size_t module, const char *wanted, uint32_t number, int depth)
{
    const uint64_t base = guest_base64(module), limit = guest_modules64[module].image_size;
    const uint64_t header = base + M32(base + 0x3c) + 24;
    const uint32_t at = M32(header + 112), size = M32(header + 116);
    if (!at || at + 40ull > limit) return 0;
    const uint64_t dir = base + at;
    const uint32_t count = M32(dir + 20), names = M32(dir + 24), functions = M32(dir + 28), name_at = M32(dir + 32), numbers = M32(dir + 36);
    if (functions + 4ull * count > limit || name_at + 4ull * names > limit || numbers + 2ull * names > limit) return 0;
    uint32_t index = number - M32(dir + 16);
    if (wanted) {
        uint32_t i = 0;
        while (i < names && std::strcmp(reinterpret_cast<const char *>(base + M32(base + name_at + 4 * i)), wanted)) ++i;
        if (i == names) return 0;
        index = M16(base + numbers + 2 * i);
    }
    if (index >= count) return 0;
    const uint32_t rva = M32(base + functions + 4 * index);
    if (!rva || rva >= limit) return 0;
    if (rva - at < size) return forwarded(reinterpret_cast<const char *>(base + rva), depth);
    return base + rva;
}

static uint64_t own_GetModuleHandleA(const char *name)
{
    if (!name) return guest_base64(0);
    if (const int number = converted_module(name); number > 0 && !guest_module_started64(static_cast<size_t>(number))) return SetLastError(ERROR_MOD_NOT_FOUND), 0;
    return guest_library64(name);
}
static uint64_t own_GetModuleHandleW(const WCHAR *name) { return own_GetModuleHandleA(name ? narrow64(name).c_str() : nullptr); }
static BOOL module_handle(DWORD flags, uint64_t place, uint64_t named, uint64_t *out)
{
    enum { STAYS = 1, COUNT_AS_IT_IS = 2, FROM_ADDRESS = 4 };
    if (!out || (flags & STAYS && flags & COUNT_AS_IT_IS)) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    int number = guest_module_at64(flags & FROM_ADDRESS ? place : named); // the module that an address lies in
    if (number > 0 && !guest_module_started64(static_cast<size_t>(number))) number = -1;
    *out = !(flags & FROM_ADDRESS) ? named : number < 0 ? 0 : guest_base64(static_cast<size_t>(number));
    if (!*out) return SetLastError(ERROR_MOD_NOT_FOUND), FALSE;
    if (number > 0 && flags & STAYS) guest_keep_module64(static_cast<size_t>(number));
    else if (number > 0 && !(flags & COUNT_AS_IT_IS)) guest_load_module64(static_cast<size_t>(number)); // one more reference
    return TRUE;
}
static BOOL own_GetModuleHandleExA(DWORD flags, const char *name, uint64_t *out)
    { return module_handle(flags, reinterpret_cast<uint64_t>(name), flags & 4 ? 0 : own_GetModuleHandleA(name), out); }
static BOOL own_GetModuleHandleExW(DWORD flags, const WCHAR *name, uint64_t *out)
    { return module_handle(flags, reinterpret_cast<uint64_t>(name), flags & 4 ? 0 : own_GetModuleHandleW(name), out); }
uint64_t guest_load64(const std::string &path)
{
    int number = converted_module(path);
    if (number < 0) {
        if (const uint64_t known = guest_library64(path)) return known;
        const DWORD error = GetLastError(); // perhaps a DLL that the program has written: by what is in the file
        for (const GuestLeftOut *left = guest_left_out; left->library; ++left) if (!strcasecmp(stem_of(path).c_str(), left->library)) return 0;
        number = guest_dll_in_file(path, 0x8664);
        if (number < 0) return SetLastError(error), 0;
        other_names[small_name(path)] = number;
    }
    uint64_t base = guest_load_module64(static_cast<size_t>(number));
    if (!base) SetLastError(1114u); // ERROR_DLL_INIT_FAILED
    return base;
}
static uint64_t own_LoadLibraryA(const char *name) { return name ? guest_load64(name) : 0; }
static uint64_t own_LoadLibraryW(const WCHAR *name) { return name ? guest_load64(narrow64(name)) : 0; }
static uint64_t load_as(const std::string &path, DWORD flags)
{
    flags &= LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_DATAFILE_EXCLUSIVE | LOAD_LIBRARY_AS_IMAGE_RESOURCE;
    const int number = converted_module(path);
    if (!flags || number == 0 || (number > 0 && guest_module_started64(static_cast<size_t>(number)))) return guest_load64(path);
    // Only its resources, so any file does. No code of a converted DLL runs for that either.
    const uint64_t file = module_out64(LoadLibraryExA(path.c_str(), nullptr, flags));
    return file || number < 0 ? file : guest_load64(path);
}
static uint64_t own_LoadLibraryExA(const char *name, HANDLE, DWORD flags) { return name ? load_as(name, flags) : 0; }
static uint64_t own_LoadLibraryExW(const WCHAR *name, HANDLE, DWORD flags) { return name ? load_as(narrow64(name), flags) : 0; }
static BOOL own_FreeLibrary(uint64_t handle)
{
    int number = module_number(handle);
    if (handle && (number <= 0 || guest_unload_module64(static_cast<size_t>(number)))) return TRUE;
    return SetLastError(ERROR_INVALID_HANDLE), FALSE;
}
static BOOL own_DisableThreadLibraryCalls(uint64_t handle)
{
    int number = module_number(handle);
    return number < 0 || guest_disable_thread_calls64(static_cast<size_t>(number));
}
static uint64_t own_GetProcAddress(uint64_t handle, uint64_t name)
{
    const char *wanted = name < 0x10000 ? nullptr : reinterpret_cast<const char *>(name);
    auto number = static_cast<uint32_t>(name);
    uint64_t which = (handle - WINDOWS_MODULE) / 16, address = 0;
    if (int module = module_number(handle ? handle : guest_base64(0)); module >= 0) address = export_of(static_cast<size_t>(module), wanted, number, 0);
    // The newer functions of OpenGL are in the bridge too, but only wglGetProcAddress tells of them.
    else if (which < libraries.size() && !(wanted && libraries[which] == "OPENGL32" && !kit_gl_exports(wanted))) address = in_library(libraries[which], wanted, number);
    if (!address) SetLastError(ERROR_PROC_NOT_FOUND), last_words_missing(wanted ? wanted : ("#" + std::to_string(number)).c_str());
    return address;
}

uint64_t guest_export64(uint64_t library, const char *name)
{
    const uint64_t which = (library - WINDOWS_MODULE) / 16;
    if (const int module = module_number(library); module >= 0) return export_of(static_cast<size_t>(module), name, 0, 0);
    return which < libraries.size() ? in_library(libraries[which], name, 0) : 0;
}

// A DLL's file lies beside the program.
static std::string module_path(uint64_t handle)
{
    char own[MAX_PATH] = "";
    GetModuleFileNameA(nullptr, own, sizeof own);
    std::string path = own;
    int number = handle ? module_number(handle) : 0;
    if (!number) return path;
    uint64_t which = (handle - WINDOWS_MODULE) / 16;
    if (number < 0) return which < libraries.size() ? "C:\\Windows\\System32\\" + libraries[which] + ".DLL" : "";
    return path.substr(0, path.find_last_of("\\/") + 1) + guest_modules64[number].name;
}
template <class T> static DWORD give_path(uint64_t handle, T *out, DWORD size)
{
    std::string path = module_path(handle);
    if (path.empty()) return SetLastError(ERROR_INVALID_HANDLE), 0;
    if (!size) return 0;
    DWORD count = std::min(static_cast<DWORD>(path.size()), size - 1);
    for (DWORD i = 0; i < count; ++i) out[i] = static_cast<T>(static_cast<unsigned char>(path[i]));
    out[count] = 0;
    SetLastError(count < path.size() ? 122u /* ERROR_INSUFFICIENT_BUFFER */ : 0u);
    return count < path.size() ? size : count;
}
static DWORD own_GetModuleFileNameA(uint64_t handle, char *out, DWORD size) { return give_path(handle, out, size); }
static DWORD own_GetModuleFileNameW(uint64_t handle, WCHAR *out, DWORD size)
{
    return handle && module_number(handle) ? give_path(handle, out, size) : GetModuleFileNameW(nullptr, out, size);
}

BRIDGE_TABLE64(guest_modules_bridge64) {
    OWN64(GetModuleHandleA), OWN64(GetModuleHandleW), OWN64(GetModuleHandleExA), OWN64(GetModuleHandleExW), OWN64(LoadLibraryA), OWN64(LoadLibraryW),
    OWN64(LoadLibraryExA), OWN64(LoadLibraryExW), OWN64(FreeLibrary), OWN64(DisableThreadLibraryCalls), OWN64(GetProcAddress), OWN64(GetModuleFileNameA),
    OWN64(GetModuleFileNameW), {nullptr, nullptr, nullptr},
};
