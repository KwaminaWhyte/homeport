// What 64-bit programs ask of msvcr80.dll to msvcr120.dll and neither msvcrt.dll nor ucrtbase.dll has: crt_more.h, and the classes
// of the library, exception, bad_cast, bad_typeid, __non_rtti_object and bad_exception, which add nothing to the first, and type_info.
#include "crt64.h"
#include "threads64.h"
#include "pipe_waits.h"

static const uint64_t *rest_at(Cpu64 *c, size_t first) { return reinterpret_cast<const uint64_t *>(rest64(c, first)); }
template <class T> static T *place_at(const Cpu64 *c, size_t i) { return reinterpret_cast<T *>(argument64(c, i)); }
static size_t room_at(const Cpu64 *c, size_t i) { return argument64(c, i); }
static void answer(Cpu64 *c, int value) { finish64(c, static_cast<uint32_t>(value)); }

#include "crt_more.h"
#include "exceptions64.h"

template <class T> static int path_of(T **out, const char *variable) { return out ? *out = *reinterpret_cast<T **>(bridge_address64(variable)), 0 : refused(EINVAL); }
static int own__get_pgmptr(char **out) { return path_of(out, "_pgmptr"); }
static int own__get_wpgmptr(WCHAR **out) { return path_of(out, "_wpgmptr"); }
static uint64_t same_null() { return 0; }
static void own___security_error_handler(int, void *) { guest_stop64("it wrote beyond the end of a variable on its stack, and found out"); }
static void own___crtTerminateProcess(unsigned code) { TerminateProcess(GetCurrentProcess(), code); }

// -- The library's classes --------------------------------------------------------------------------------------------------------------

struct Exception { const void *const *methods; char *what; int owned; };
static Exception *delete_exception(Exception *e, int how);
static const char *exception_what(const Exception *e) { return e->what ? e->what : "Unknown exception"; }

// What a compiler writes about a class. Places are counted from the start of a module, for which the start of all this stands.
enum { KINDS = 5, OLD = KINDS }; // the second half: with the names from before the classes were in std
static const char *const kinds[KINDS] = {"exception", "bad_cast", "bad_typeid", "__non_rtti_object", "bad_exception"};
struct Type { const void *const *methods; char *plain; char name[40]; };
struct Catchable { uint32_t how, type; int32_t member, table, inside; uint32_t size, copy; };
struct Catchables { uint32_t count, types[4]; };
struct Thrown { uint32_t adjectives, end, forward, types; };
struct Base { uint32_t type, contained; int32_t member, table, inside; uint32_t attributes, hierarchy; };
struct Hierarchy { uint32_t signature, attributes, count, bases; };
struct Locator { uint32_t signature, offset, construction, type, hierarchy, self; };
struct Methods { const Locator *locator; const void *call[2]; };
static struct Module {
    Type types[2 * KINDS];
    Catchable catchables[2 * KINDS];
    Catchables lists[KINDS];
    Thrown thrown[KINDS];
    Base bases[KINDS];
    uint32_t base_lists[KINDS][2];
    Hierarchy hierarchies[KINDS];
    Locator locators[KINDS];
    Methods methods[KINDS], type_methods;

    uint32_t place(const void *of) const { return static_cast<uint32_t>(static_cast<const char *>(of) - reinterpret_cast<const char *>(this)); }
    Module()
    {
        for (uint32_t i = 0; i < 2 * KINDS; ++i) {
            types[i].methods = type_methods.call;
            std::snprintf(types[i].name, sizeof types[i].name, ".?AV%s%s@@", kinds[i % KINDS], i < OLD ? "@std" : "");
            catchables[i] = {0, place(&types[i]), 0, -1, 0, sizeof(Exception), 0}; // copied byte by byte: nobody owns the text
        }
        for (uint32_t i = 0; i < KINDS; ++i) {
            const uint32_t derived = i ? 2 : 1;
            lists[i] = {4, {place(&catchables[i]), place(&catchables[0]), place(&catchables[OLD + i]), place(&catchables[OLD])}};
            thrown[i] = {0, 0, 0, place(&lists[i])};
            bases[i] = {place(&types[i]), derived - 1, 0, -1, 0, 0x40, place(&hierarchies[i])};
            base_lists[i][0] = place(&bases[i]), base_lists[i][1] = place(&bases[0]);
            hierarchies[i] = {0, 0, derived, place(base_lists[i])};
            locators[i] = {1, 0, 0, place(&types[i]), place(&hierarchies[i]), place(&locators[i])};
            methods[i] = {&locators[i], {reinterpret_cast<const void *>(&delete_exception), reinterpret_cast<const void *>(&exception_what)}};
        }
    }
} library;

template <int Kind> static Exception *make_text(Exception *e, const char *text)
    { return *e = {library.methods[Kind].call, text ? strdup(text) : nullptr, 1}, e; }
template <int Kind> static Exception *make_from(Exception *e, const char *const *text) { return make_text<Kind>(e, *text); }
template <int Kind> static Exception *make_kept(Exception *e, char *const *text, int) { return *e = {library.methods[Kind].call, *text, 0}, e; } // the text stays the caller's
template <int Kind> static Exception *make_plain(Exception *e) { return *e = {library.methods[Kind].call, nullptr, 0}, e; }
template <int Kind> static Exception *copy_exception(Exception *e, const Exception *from)
{
    const int owned = from->owned & 0xff; // later headers have a bool there
    return *e = {library.methods[Kind].call, owned && from->what ? strdup(from->what) : from->what, owned}, e;
}
static void end_exception(Exception *e)
{
    if (e->owned & 0xff) std::free(e->what);
    e->what = nullptr, e->owned = 0;
}
template <int Kind> static Exception *assign_exception(Exception *e, const Exception *from) { return e == from ? e : (end_exception(e), copy_exception<Kind>(e, from)); }
static Exception *delete_exception(Exception *e, int how) // 1: its memory too
{
    end_exception(e);
    if (how & 1) std::free(e);
    return e;
}
// std::bad_cast or another of these from the library. It lies in the room for four arguments that every function has with its caller.
void crt_throw64(Cpu64 *c, const char *name, const char *what)
{
    int kind = 0;
    while (std::strcmp(kinds[kind], name)) ++kind;
    auto *e = at_place<Exception>(c->rsp + 8);
    *e = {library.methods[kind].call, const_cast<char *>(what), 0};
    throw64(c, number(e), number(&library.thrown[kind]), number(&library));
}

static const char *type_name(Type *type) { return type->plain ? type->plain : type->plain = strdup(type_name64(type->name).c_str()); }
static const char *type_name_kept(Type *type, void *) { return type_name(type); } // the list of the program's stays empty
static const char *type_raw_name(const Type *type) { return type->name; }
static bool type_is(const Type *a, const Type *b) { return !std::strcmp(a->name + 1, b->name + 1); }
static bool type_is_not(const Type *a, const Type *b) { return !type_is(a, b); }
static bool type_before(const Type *a, const Type *b) { return std::strcmp(a->name + 1, b->name + 1) < 0; }
static void end_type(Type *) {}

#define SAME64(name, ...) {name, automatic64<&__VA_ARGS__>, reinterpret_cast<const void *>(&__VA_ARGS__)}
#define FORMRAW64(name, ...) {name, raw64<&__VA_ARGS__>, reinterpret_cast<const void *>(&__VA_ARGS__)}
#define BOTH64(narrow, wide, function) SAME64(narrow, function<char>), SAME64(wide, function<WCHAR>)
#define BOTHRAW64(narrow, wide, function) FORMRAW64(narrow, function<char, Cpu64>), FORMRAW64(wide, function<WCHAR, Cpu64>)
#define NONE64(name) {name, automatic64<&own_nothing_to_do>, reinterpret_cast<const void *>(&own_nothing_to_do)}
#define CLASS64(name, kind) SAME64("??0" name "@std@@QEAA@AEBV01@@Z", copy_exception<kind>), SAME64("??4" name "@std@@QEAAAEAV01@AEBV01@@Z", assign_exception<kind>), \
    SAME64("??0" name "@std@@QEAA@PEBD@Z", make_text<kind>), SAME64("??1" name "@std@@UEAA@XZ", end_exception), {"??_7" name "@std@@6B@", nullptr, library.methods[kind].call}
BRIDGE_TABLE64(guest_crt_versions64) {
    SAME64("_encode_pointer", same_back<uint64_t>), SAME64("_decode_pointer", same_back<uint64_t>), SAME64("_encoded_null", same_null), NONE64("_crt_debugger_hook"),
    OWN64(__CppXcptFilter), OWN64(__security_error_handler), OWN64(__crtTerminateProcess), OWN64(__crtGetShowWindowMode), NONE64("__crtSetUnhandledExceptionFilter"),
    NONE64("__crtUnhandledException"), NONE64("__clean_type_info_names_internal"), NONE64("_CRT_RTC_INITW"), NONE64("_CRT_RTC_INIT"), NONE64("_CrtSetCheckCount"),
    NONE64("_CrtSetDbgFlag"), NONE64("_CrtDumpMemoryLeaks"), OWN64(_getmaxstdio), OWN64(_setmaxstdio), OWN64(_set_SSE2_enable), NONE64("_set_printf_count_output"),
    NONE64("_get_printf_count_output"), OWN64(_get_doserrno), OWN64(_set_doserrno), OWN64(_get_pgmptr), OWN64(_get_wpgmptr), OWN64(getwchar), OWN64(_putch), OWN64(_putwch), OWN64(_wgetenv_s), OWN64(_wputenv_s),
    OWN64(_ecvt), OWN64(_fcvt), OWN64(_ecvt_s), OWN64(_fcvt_s), OWN64(_gcvt_s), OWN64(_strerror), OWN64(__wcserror), OWN64(_wcserror), OWN64(_wcserror_s), OWN64(_strerror_s), SAME64("_wcsset", set_all<WCHAR>), BOTH64("_strnset", "_wcsnset", set_part),
    BOTH64("_strset_s", "_wcsset_s", set_all_s), BOTH64("_strnset_s", "_wcsnset_s", set_part_s),
    BOTH64("_vsprintf_l", "__vswprintf_l", vsprintf_l), BOTH64("_vsnprintf_l", "_vsnwprintf_l", vsnprintf_l), BOTH64("_vsprintf_s_l", "_vswprintf_s_l", vsprintf_s_l),
    BOTH64("_vsnprintf_s_l", "_vsnwprintf_s_l", vsnprintf_s_l), BOTH64("_vscprintf_l", "_vscwprintf_l", vscprintf_l), SAME64("_vswprintf_c_l", vsprintf_c_l<WCHAR>),
    SAME64("_vswprintf_c", vsprintf_c<WCHAR>), BOTHRAW64("_sprintf_l", "__swprintf_l", sprintf_l), BOTHRAW64("_snprintf_l", "_snwprintf_l", snprintf_l),
    BOTHRAW64("_sprintf_s_l", "_swprintf_s_l", sprintf_s_l), BOTHRAW64("_snprintf_s_l", "_snwprintf_s_l", snprintf_s_l), BOTHRAW64("_scprintf_l", "_scwprintf_l", scprintf_l),
    FORMRAW64("_swprintf_c", sprintf_c<WCHAR, Cpu64>), FORMRAW64("_swprintf_c_l", sprintf_c_l<WCHAR, Cpu64>), FORMRAW64("_sscanf_l", sscanf_l<false, Cpu64>),
    FORMRAW64("_sscanf_s_l", sscanf_l<true, Cpu64>), FORMRAW64("_swscanf_l", swscanf_l<false, Cpu64>), FORMRAW64("_swscanf_s_l", swscanf_l<true, Cpu64>),
    CLASS64("exception", 0), CLASS64("bad_cast", 1), CLASS64("bad_typeid", 2), CLASS64("__non_rtti_object", 3), CLASS64("bad_exception", 4),
    SAME64("??0exception@std@@QEAA@AEBQEBD@Z", make_from<0>), SAME64("??0exception@std@@QEAA@AEBQEBDH@Z", make_kept<0>), SAME64("??0exception@std@@QEAA@XZ", make_plain<0>),
    SAME64("?what@exception@std@@UEBAPEBDXZ", exception_what), SAME64("??_Gexception@std@@UEAAPEAXI@Z", delete_exception), SAME64("??_Fbad_cast@std@@QEAAXXZ", make_plain<1>),
    SAME64("?name@type_info@@QEBAPEBDXZ", type_name), SAME64("?name@type_info@@QEBAPEBDPEAU__type_info_node@@@Z", type_name_kept), SAME64("?raw_name@type_info@@QEBAPEBDXZ", type_raw_name),
    SAME64("?_name_internal_method@type_info@@QEBAPEBDPEAU__type_info_node@@@Z", type_name_kept), SAME64("??8type_info@@QEBA_NAEBV0@@Z", type_is), SAME64("??8type_info@@QEBAHAEBV0@@Z", type_is),
    SAME64("??9type_info@@QEBA_NAEBV0@@Z", type_is_not), SAME64("??9type_info@@QEBAHAEBV0@@Z", type_is_not), SAME64("?before@type_info@@QEBA_NAEBV1@@Z", type_before),
    SAME64("?before@type_info@@QEBAHAEBV1@@Z", type_before), SAME64("??1type_info@@UEAA@XZ", end_type), SAME64("?_type_info_dtor_internal_method@type_info@@QEAAXXZ", end_type),
    {nullptr, nullptr, nullptr},
};
