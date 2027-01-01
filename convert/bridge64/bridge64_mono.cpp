// Calls from a converted Unity player into Unity's Mono runtime, built for this Mac.
// UnityPlayer.dll opens mono-2.0-bdwgc.dll by name and asks for these functions with GetProcAddress. The bridge answers
// with addresses that call mono_call below, which forwards them to the Mac Mono library and adapts the calls that need it.
#include "threads64.h"
#include "turns64.h"

#include <dlfcn.h>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>

uint64_t guest_managed_library64(const char *name); // bridge64_managed.cpp
void *guest_managed_function64(uint64_t library, const char *name);
void guest_watch_managed64(); // faults64.cpp
extern "C" void guest_managed_digits64(char *, int32_t, double, int32_t, int32_t *, int32_t *); // managed_digits64.cpp
extern "C" bool rr95_native_path(const char *path, char *out, size_t size);

namespace {

constexpr uint64_t MONO_BASE = 0x6ffd0000ull;

#define X(i, name) #name,
const char *const api_names[] = {
#include "mono_api.inc"
};
#undef X
constexpr int API_COUNT = static_cast<int>(sizeof api_names / sizeof api_names[0]);

void *api_found[API_COUNT];
void *api_library;
bool api_tried;
bool trace;
int unknown_logged;
void (*gc_push_all_stack)(void *, void *);
void (*gc_set_push_other_roots)(void (*)(void));
void (*(*gc_get_push_other_roots)(void))(void);
void (*previous_push_roots)(void);
bool roots_hook_installed;

void push_extra_roots()
{
    if (previous_push_roots) previous_push_roots();
    if (gc_push_all_stack) guest_each_stack64(gc_push_all_stack);
}

void install_roots_hook()
{
    if (roots_hook_installed || !api_library) return;
    gc_push_all_stack = reinterpret_cast<void (*)(void *, void *)>(dlsym(api_library, "GC_push_all_stack"));
    gc_set_push_other_roots = reinterpret_cast<void (*)(void (*)(void))>(dlsym(api_library, "GC_set_push_other_roots"));
    gc_get_push_other_roots = reinterpret_cast<void (*(*)(void))(void)>(dlsym(api_library, "GC_get_push_other_roots"));
    if (gc_get_push_other_roots && gc_set_push_other_roots) {
        previous_push_roots = gc_get_push_other_roots();
        gc_set_push_other_roots(&push_extra_roots);
        roots_hook_installed = true;
    }
}

void *fallback_load_impl(const char *, int, char **, void *);
void *fallback_symbol_impl(void *, const char *, char **, void *);

// The generated icalls live in the game's libgame.dylib, which is loaded beside the runner; in a standalone test they are linked in.
// A game without Mono has none; mono_icall_stubs.cpp gives weak defaults so unconverted-code tests still link.
#if defined(__APPLE__)
#define KIT_WEAK_IMPORT __attribute__((weak_import))
#else
#define KIT_WEAK_IMPORT __attribute__((weak))
#endif
extern "C" int kit_mono_icall_lookup(const char *) KIT_WEAK_IMPORT;
extern "C" void *kit_mono_icall_stub(int) KIT_WEAK_IMPORT;
extern "C" uint64_t kit_mono_icall_guests[] KIT_WEAK_IMPORT;
extern "C" const char *kit_mono_icall_name(int) KIT_WEAK_IMPORT;

const char *api_name(int i) { return i >= 0 && i < API_COUNT ? api_names[i] : "?"; }

void *lookup_api(int index)
{
    if (!api_library && !api_tried) {
        api_tried = true;
        const char *given = std::getenv("KIT_MONO_LIB");
        const char *tries[] = {given, "@rpath/libmonoboehm-2.0.1.dylib", "@rpath/libmonoboehm-2.0.dylib", "libmonoboehm-2.0.1.dylib", "libmonoboehm-2.0.dylib"};
        for (const char *path : tries) {
            if (!path || !*path) continue;
            api_library = dlopen(path, RTLD_NOW | RTLD_GLOBAL);
            if (api_library) break;
        }
        if (!api_library) std::fprintf(stderr, "mono bridge: cannot open the Mono library: %s\n", dlerror());
        trace = std::getenv("KIT_MONO_TRACE") != nullptr;
        if (api_library) {
            using Register = void *(*)(void *(*)(const char *, int, char **, void *), void *(*)(void *, const char *, char **, void *), void *, void *);
            auto reg = reinterpret_cast<Register>(dlsym(api_library, "mono_dl_fallback_register"));
            if (reg) reg(&fallback_load_impl, &fallback_symbol_impl, nullptr, nullptr);
        }
    }
    void *found = api_found[index];
    if (found || !api_library) return found;
    const char *name = api_names[index];
    found = dlsym(api_library, name);
    if (!found) {
        // Unity's Windows runtime exports a few helpers that the open-source branch does not. Neutral answers are enough here.
        if (!std::strcmp(name, "mono_unity_lock_dynamic_function_access_tables64") || !std::strcmp(name, "mono_unity_unlock_dynamic_function_access_tables64") ||
            !std::strcmp(name, "mono_method_is_generic") || !std::strcmp(name, "mono_method_is_inflated") ||
            !std::strcmp(name, "mono_reflection_method_get_method") || !std::strcmp(name, "mono_x64")) {
            if (unknown_logged < 20) std::fprintf(stderr, "mono bridge: stubbed %s\n", name), ++unknown_logged;
            found = reinterpret_cast<void *>(+[]() -> uint64_t { return 0; });
        } else if (unknown_logged < 20) {
            std::fprintf(stderr, "mono bridge: no symbol %s\n", name), ++unknown_logged;
        }
    }
    api_found[index] = found;
    return found;
}

std::string translate_path(const char *path)
{
    if (!path) return {};
    char native[4096];
    if (rr95_native_path(path, native, sizeof native)) return native;
    return path;
}

std::string translate_path_list(const char *path, char separator)
{
    if (!path) return {};
    std::string out;
    const char *at = path;
    bool first = true;
    while (true) {
        const char *end = std::strchr(at, separator);
        std::string one(at, end ? static_cast<size_t>(end - at) : std::strlen(at));
        if (!first) out += separator;
        out += translate_path(one.c_str());
        first = false;
        if (!end) break;
        at = end + 1;
    }
    return out;
}

bool same_plugin(const char *name, const char *wanted)
{
    if (!name) return false;
    for (; *name && *wanted; ++name, ++wanted) {
        char a = *name, b = *wanted;
        if (a >= 'A' && a <= 'Z') a = char(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z') b = char(b - 'A' + 'a');
        if (a != b) return false;
    }
    return !*name && !*wanted;
}

// A converted Unity game imports steam_api64.dll through Mono. There is no Steam client here: the game stays offline.
extern "C" {
static void no_steam()
{
    static bool said;
    if (!said) std::fprintf(stderr, "the kit has no Steam client: the program asked for one\n"); // app/reasons.py reads it
    said = true;
}
int SteamInternal_SteamAPI_Init(const char *version, char *error)
{
    (void)version;
    no_steam();
    if (error) error[0] = 0;
    return 1;
}
unsigned char SteamAPI_RestartAppIfNecessary(unsigned int app_id)
{
    (void)app_id;
    return 0;
}
unsigned char SteamAPI_IsSteamRunning(void) { return 0; }
unsigned char SteamAPI_Init(void) { no_steam(); return 0; }
void SteamAPI_Shutdown(void) {}
void SteamAPI_RunCallbacks(void) {}
void SteamAPI_ReleaseCurrentThreadMemory(void) {}
int SteamAPI_GetHSteamPipe(void) { return 0; }
int SteamAPI_GetHSteamUser(void) { return 0; }
void *SteamInternal_CreateInterface(const char *version) { (void)version; return nullptr; }
void *SteamInternal_FindOrCreateUserInterface(int user, const char *version) { (void)user; (void)version; return nullptr; }
void *SteamInternal_FindOrCreateGameServerInterface(int user, const char *version) { (void)user; (void)version; return nullptr; }
void *SteamInternal_ContextInit(void *context) { (void)context; return nullptr; }
}

// The Mono runtime's plugin loader asks this for a DLL that the Mac's dlopen does not know.
void *fallback_load_impl(const char *name, int, char **error, void *)
{
    if (error) *error = nullptr;
    if (same_plugin(name, "steam_api64") || same_plugin(name, "steam_api64.dll")) return reinterpret_cast<void *>(1);
    const bool came = guest_turns64 && guest_come_in64(); // the start of a converted DLL is the program's code
    const uint64_t library = guest_managed_library64(name);
    if (came) guest_go_out64();
    if (trace) std::fprintf(stderr, "mono fallback load %s: %llx\n", name ? name : "?", static_cast<unsigned long long>(library));
    return reinterpret_cast<void *>(library);
}
void *fallback_symbol_impl(void *handle, const char *name, char **error, void *)
{
    if (error) *error = nullptr;
    if (!handle || !name) return nullptr;
    if (handle != reinterpret_cast<void *>(1)) return guest_managed_function64(reinterpret_cast<uint64_t>(handle), name);
    if (trace) std::fprintf(stderr, "mono steam symbol %s\n", name);
    if (!std::strcmp(name, "SteamAPI_RestartAppIfNecessary")) return reinterpret_cast<void *>(&SteamAPI_RestartAppIfNecessary);
    if (!std::strcmp(name, "SteamInternal_SteamAPI_Init")) return reinterpret_cast<void *>(&SteamInternal_SteamAPI_Init);
    if (!std::strcmp(name, "SteamAPI_IsSteamRunning")) return reinterpret_cast<void *>(&SteamAPI_IsSteamRunning);
    if (!std::strcmp(name, "SteamAPI_Init")) return reinterpret_cast<void *>(&SteamAPI_Init);
    if (!std::strcmp(name, "SteamAPI_Shutdown")) return reinterpret_cast<void *>(&SteamAPI_Shutdown);
    if (!std::strcmp(name, "SteamAPI_RunCallbacks")) return reinterpret_cast<void *>(&SteamAPI_RunCallbacks);
    if (!std::strcmp(name, "SteamAPI_ReleaseCurrentThreadMemory")) return reinterpret_cast<void *>(&SteamAPI_ReleaseCurrentThreadMemory);
    if (!std::strcmp(name, "SteamAPI_GetHSteamPipe")) return reinterpret_cast<void *>(&SteamAPI_GetHSteamPipe);
    if (!std::strcmp(name, "SteamAPI_GetHSteamUser")) return reinterpret_cast<void *>(&SteamAPI_GetHSteamUser);
    if (!std::strcmp(name, "SteamInternal_CreateInterface")) return reinterpret_cast<void *>(&SteamInternal_CreateInterface);
    if (!std::strcmp(name, "SteamInternal_FindOrCreateUserInterface")) return reinterpret_cast<void *>(&SteamInternal_FindOrCreateUserInterface);
    if (!std::strcmp(name, "SteamInternal_FindOrCreateGameServerInterface")) return reinterpret_cast<void *>(&SteamInternal_FindOrCreateGameServerInterface);
    if (!std::strcmp(name, "SteamInternal_ContextInit")) return reinterpret_cast<void *>(&SteamInternal_ContextInit);
    return nullptr;
}

// Managed code imports Windows plugin DLLs by name. Mono searches with the name as it is, and our fallback is part of that. For the Mono
// before Unity 2021.2, no answer here means that there is no such plugin.
const char *find_plugin_impl(const char *name)
{
    if (trace) std::fprintf(stderr, "mono find plugin %s\n", name ? name : "?");
    return name;
}

struct Liveness {
    uint64_t callback, userdata, reallocate, world_starts, world_stops;
};
std::unordered_map<void *, Liveness *> liveness_states;

// The runtime of 2020.3 tells the engine when it stops its threads and lets them go on, also in between, to get memory, and gives these two
// no data. Its begin and end run while nobody else gets a turn, where the engine must not wait for a lock: call_mono tells it of those.
Liveness *older_liveness;
void tell(uint64_t function) { if (function) guest_callback64(function, nullptr, 0); }
void liveness_world_starts() { if (older_liveness) tell(older_liveness->world_starts); }
void liveness_world_stops() { if (older_liveness) tell(older_liveness->world_stops); }

void *liveness_reallocate(void *ptr, int size, void *user)
{
    Liveness *l = static_cast<Liveness *>(user);
    if (!l || !l->reallocate) return nullptr;
    const uint64_t args[3] = {reinterpret_cast<uint64_t>(ptr), static_cast<uint64_t>(size), l->userdata};
    return reinterpret_cast<void *>(guest_callback64(l->reallocate, args, 3).whole);
}

void liveness_callback(void *arr, int size, void *user)
{
    Liveness *l = static_cast<Liveness *>(user);
    if (!l || !l->callback) return;
    const uint64_t args[3] = {reinterpret_cast<uint64_t>(arr), static_cast<uint64_t>(size), l->userdata};
    guest_callback64(l->callback, args, 3);
}

// Mono lets a call of its own be replaced as long as no managed code has used it.
void give_digits()
{
    auto add = reinterpret_cast<void (*)(const char *, const void *)>(dlsym(api_library, "mono_add_internal_call"));
    if (add) add("System.Runtime.RuntimeImports::_ecvt_s", reinterpret_cast<const void *>(&guest_managed_digits64));
}

// The calls that need more than being handed on. The rest are PLAIN.
enum Way : uint8_t { PLAIN, ADD_CALL, FALLBACK, FIND_PLUGIN, IGNORED, LIVENESS_BEGINS, LIVENESS_ENDS, OLD_LIVENESS_BEGINS, OLD_LIVENESS_ENDS, KEEP_RUNTIME, START, ONE_PATH, TWO_PATHS, PATH_LIST, PATHS, SECOND_PATH, STOPS_WORLD, STARTS_WORLD };
Way way_of(const char *name)
{
    static const struct { const char *name; Way way; } special[] = {
        {"mono_add_internal_call", ADD_CALL}, {"mono_dl_fallback_register", FALLBACK}, {"mono_set_find_plugin_callback", FIND_PLUGIN},
        {"mono_unity_set_vprintf_func", IGNORED}, {"mono_unity_install_unitytls_interface", IGNORED},
        {"mono_unity_liveness_allocate_struct", LIVENESS_BEGINS}, {"mono_unity_liveness_free_struct", LIVENESS_ENDS},
        {"mono_unity_liveness_calculation_begin", OLD_LIVENESS_BEGINS}, {"mono_unity_liveness_calculation_end", OLD_LIVENESS_ENDS}, {"mono_unity_jit_cleanup", KEEP_RUNTIME},
        {"mono_jit_init_version", START}, {"mono_config_parse", ONE_PATH}, {"mono_set_dirs", TWO_PATHS}, {"mono_set_assemblies_path", PATH_LIST},
        {"mono_set_assemblies_path_null_separated", PATHS}, {"mono_unity_set_data_dir", ONE_PATH}, {"mono_assembly_open", ONE_PATH},
        {"mono_domain_assembly_open", SECOND_PATH}, {"mono_assembly_load_from", SECOND_PATH}, {"mono_assembly_load_from_full", SECOND_PATH},
        {"mono_unity_stop_gc_world", STOPS_WORLD}, {"mono_unity_start_gc_world", STARTS_WORLD}};
    for (const auto &one : special) if (!std::strcmp(one.name, name)) return one.way;
    return !std::strncmp(name, "mono_profiler_", 14) || !std::strncmp(name, "mono_trace_", 11) ? IGNORED : PLAIN;
}

// Mono may run for long in there, wait for another thread, or call the program back: this thread's turn is free for others meanwhile.
// An exception that Mono throws goes past the program's own calls, so what Windows' functions leave alone is put back here.
// While the program has Mono's threads stopped, this one keeps its turn: see guest_hold_turns64.
bool world_stopped;
uint64_t call_out(Cpu64 *c, void *function, const uint64_t *a)
{
    const uint64_t kept[] = {c->rbx, c->rbp, c->rsp, c->rsi, c->rdi, c->r12, c->r13, c->r14, c->r15};
    Xmm numbers[10];
    std::memcpy(numbers, c->x + 6, sizeof numbers);
    const bool out = !world_stopped;
    if (out) guest_go_out64();
    const uint64_t answer = reinterpret_cast<uint64_t (*)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t)>(function)
        (a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]);
    if (out) guest_come_back64();
    c->rbx = kept[0], c->rbp = kept[1], c->rsp = kept[2], c->rsi = kept[3], c->rdi = kept[4];
    c->r12 = kept[5], c->r13 = kept[6], c->r14 = kept[7], c->r15 = kept[8];
    std::memcpy(c->x + 6, numbers, sizeof numbers);
    return answer;
}
uint64_t word(const void *place) { return reinterpret_cast<uint64_t>(place); }

uint64_t call_mono(Cpu64 *c, int index, const uint64_t *given)
{
    static const auto ways = [] {
        std::array<Way, API_COUNT> all;
        for (int i = 0; i < API_COUNT; ++i) all[static_cast<size_t>(i)] = way_of(api_names[i]);
        return all;
    }();
    const Way way = ways[static_cast<size_t>(index)];
    uint64_t a[8];
    std::memcpy(a, given, sizeof a);
    if (way == IGNORED || way == KEEP_RUNTIME) return 0;
    void *const function = lookup_api(index);
    if (!function) return 0;
    std::string first, second;
    auto path = [&](std::string &into, int i) { if (a[i]) into = translate_path(reinterpret_cast<const char *>(a[i])), a[i] = word(into.c_str()); };
    Liveness *record = nullptr;
    if (way == ADD_CALL) {
        const int place = kit_mono_icall_lookup ? kit_mono_icall_lookup(reinterpret_cast<const char *>(a[0])) : -1;
        if (place < 0 || !kit_mono_icall_stub || !kit_mono_icall_guests) return 0;
        kit_mono_icall_guests[place] = a[1];
        a[1] = word(kit_mono_icall_stub(place));
    } else if (way == FALLBACK) a[0] = word(reinterpret_cast<void *>(&fallback_load_impl)), a[1] = word(reinterpret_cast<void *>(&fallback_symbol_impl)), a[2] = a[3] = 0;
    else if (way == FIND_PLUGIN) a[0] = word(reinterpret_cast<void *>(&find_plugin_impl));
    else if (way == ONE_PATH) path(first, 0);
    else if (way == SECOND_PATH) path(first, 1);
    else if (way == TWO_PATHS) path(first, 0), path(second, 1);
    else if (way == PATH_LIST) first = translate_path_list(reinterpret_cast<const char *>(a[0]), ':'), a[0] = word(first.c_str());
    else if (way == PATHS && a[0]) {
        for (const char *at = reinterpret_cast<const char *>(a[0]); *at; at += std::strlen(at) + 1) first.append(translate_path(at)).push_back('\0');
        a[0] = word(first.c_str());
    } else if (way == LIVENESS_BEGINS) {
        record = new Liveness{a[2], a[3], a[4], 0, 0};
        a[2] = word(reinterpret_cast<void *>(&liveness_callback)), a[3] = word(record), a[4] = word(reinterpret_cast<void *>(&liveness_reallocate));
    } else if (way == OLD_LIVENESS_BEGINS) {
        record = new Liveness{a[2], a[3], 0, a[4], a[5]};
        a[2] = word(reinterpret_cast<void *>(&liveness_callback)), a[3] = word(record);
        a[4] = word(reinterpret_cast<void *>(&liveness_world_starts)), a[5] = word(reinterpret_cast<void *>(&liveness_world_stops));
        tell(record->world_stops);
    } else if (way == OLD_LIVENESS_ENDS) record = older_liveness, older_liveness = nullptr;
    const bool stops = way == STOPS_WORLD || way == OLD_LIVENESS_BEGINS, starts = way == STARTS_WORLD || way == OLD_LIVENESS_ENDS;
    uint64_t answer = 0;
    if (stops || starts) {
        world_stopped = true;
        guest_hold_turns64(stops, [&] { answer = call_out(c, function, a); });
        world_stopped = stops;
    } else answer = call_out(c, function, a);
    if (way == START) install_roots_hook(), guest_watch_managed64(), give_digits();
    else if ((way == LIVENESS_BEGINS || way == OLD_LIVENESS_BEGINS) && answer) {
        liveness_states[reinterpret_cast<void *>(answer)] = record;
        if (way == OLD_LIVENESS_BEGINS) older_liveness = record;
    }
    else if (way == LIVENESS_ENDS || way == OLD_LIVENESS_ENDS) {
        if (way == OLD_LIVENESS_ENDS && record) tell(record->world_starts);
        if (const auto found = liveness_states.find(reinterpret_cast<void *>(a[0])); found != liveness_states.end()) delete found->second, liveness_states.erase(found);
    }
    return answer;
}

void mono_call(Cpu64 *c, uint64_t target)
{
    const uint64_t index = (target - MONO_BASE) / 16;
    uint64_t args[8];
    for (int i = 0; i < 8; ++i) args[i] = argument64(c, static_cast<size_t>(i));
    if (trace && index < API_COUNT) {
        std::fprintf(stderr, "mono %s(%llx, %llx, %llx, %llx...)\n", api_names[index], static_cast<unsigned long long>(args[0]),
                     static_cast<unsigned long long>(args[1]), static_cast<unsigned long long>(args[2]), static_cast<unsigned long long>(args[3]));
    }
    c->rax = index < API_COUNT ? call_mono(c, static_cast<int>(index), args) : 0;
    if (trace) std::fprintf(stderr, "  -> %llx\n", static_cast<unsigned long long>(c->rax));
    finish64(c, c->rsp, M64(c->rsp));
}

} // namespace

extern "C" bool guest_has_mono64() { return kit_mono_icall_name && kit_mono_icall_name(0); }

BRIDGE_TABLE64(guest_mono64) {
#define X(i, name) {#name, mono_call, reinterpret_cast<const void *>(MONO_BASE + 16ull * (i))},
#include "mono_api.inc"
#undef X
    {nullptr, nullptr, nullptr},
};
