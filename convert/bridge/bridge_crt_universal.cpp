// What only the newer C library has, ucrtbase.dll with its api-ms-win-crt-*.dll names, and vcruntime140.dll, for 32-bit programs.
// All that it has in common with msvcrt.dll is in the other bridge_crt files, and what works on formats, files and time there too.
#include "bridge_crt.h"

#include <cmath>
#include <vector>

#include "crt_numbers.h"

uint32_t crt_standard_files();
void crt_terminate();

// -- Starting and ending -----------------------------------------------------------------------------------------------

static int own_nothing() { return 0; }
static uint32_t variable(const char *name) { return M32(guest_data_symbol(name)); }
static uint32_t own__get_initial_narrow_environment() { return variable("_environ"); }
static uint32_t own__get_initial_wide_environment() { return variable("_wenviron"); }
template <class T> static T *after_program(T *line) // what WinMain gets: the line without the program's name
{
    bool quoted = false;
    for (; *line && (quoted || (*line != ' ' && *line != '\t')); ++line) if (*line == '"') quoted = !quoted;
    while (*line == ' ' || *line == '\t') ++line;
    return line;
}
static char *own__get_narrow_winmain_command_line() { return after_program(crt_place<char>(guest_command_line(false))); }
static WCHAR *own__get_wide_winmain_command_line() { return after_program(crt_place<WCHAR>(guest_command_line(true))); }

struct OnExit { uint32_t first, last, end; }; // a program has such a table for each of its DLLs
static int own__initialize_onexit_table(OnExit *table) { return table->first == table->end ? *table = {}, 0 : 0; }
static int own__register_onexit_function(OnExit *table, GuestCall function)
{
    if (table->last == table->end) {
        const uint32_t used = table->last - table->first, room = used ? used * 2 : 128, more = guest_alloc(room);
        if (!more) return -1;
        std::memcpy(&M8(more), &M8(table->first), used);
        if (table->first) guest_free(table->first);
        *table = {more, more + used, more + room};
    }
    return M32(table->last) = function.address, table->last += 4, 0;
}
static int own__execute_onexit_table(OnExit *table)
{
    while (table->last != table->first) if (const uint32_t function = M32(table->last -= 4)) guest_callback(function, nullptr, 0);
    if (table->first) guest_free(table->first);
    return *table = {}, 0;
}
static void own__invalid_parameter_noinfo() { *crt_errno() = EINVAL; }
static void own__invalid_parameter_noinfo_noreturn() { guest_stop("the C library found a wrong argument"); }
static void own__invoke_watson(const WCHAR *, const WCHAR *where, const WCHAR *, unsigned, uint32_t)
    { guest_stop("the C library found a wrong argument%s%s", where ? " in " : "", where ? to_narrow64(where, text_length64(where)).c_str() : ""); }
static void raw___sys_nerr(Cpu *c) { crt_finish(c, guest_data_symbol("_sys_nerr")); }
static void raw___sys_errlist(Cpu *c) { crt_finish(c, variable("_sys_errlist") ? guest_data_symbol("_sys_errlist") : 0); }
static int own__get_fmode(int *out) { return *out = static_cast<int>(variable("_fmode")), 0; }
static int own__set_fmode(int mode) { return M32(guest_data_symbol("_fmode")) = static_cast<uint32_t>(mode), 0; }

// -- Files ---------------------------------------------------------------------------------------------------------------------

static uint32_t own___acrt_iob_func(uint32_t which) { return crt_standard_files() + 32 * which; }
// A stream of C++ on top of a FILE reads and writes the FILE's buffer by itself, by these three. Here the buffer always looks
// empty, so that it asks for each character. It keeps places of its own there too, so they are words that nothing else uses.
static void raw__get_stream_buffer_pointers(Cpu *c)
{
    const uint32_t file = argument(c, 0);
    for (uint32_t i = 0; i < 3; ++i) if (argument(c, 1 + i)) M32(argument(c, 1 + i)) = file + 20 + 4 * i;
    crt_finish(c, 0);
}

// -- Languages: English is all there is --------------------------------------------------------------------------------

template <class T> static T *names_of(const char *text) // each short and long with a colon before it, for the caller to free
{
    auto out = static_cast<T *>(crt_alloc((std::strlen(text) + 1) * sizeof(T)));
    size_t i = 0;
    do out[i] = static_cast<T>(text[i]); while (text[i++]);
    return out;
}
template <class T> static T *days() { return names_of<T>(":Sun:Sunday:Mon:Monday:Tue:Tuesday:Wed:Wednesday:Thu:Thursday:Fri:Friday:Sat:Saturday"); }
template <class T> static T *months()
{
    return names_of<T>(":Jan:January:Feb:February:Mar:March:Apr:April:May:May:Jun:June:Jul:July:Aug:August:Sep:September:Oct:October:Nov:November:Dec:December");
}
static void *own__Gettnames() { return std::memset(crt_alloc(256), 0, 256); } // the record says nothing
static void raw____lc_locale_name_func(Cpu *c) // for the C locale, six times no name
{
    static const uint32_t none[6] = {};
    crt_finish(c, crt_constant(none, sizeof none));
}
static int own____mb_cur_max_func() { return kit_own_page() && kit_own_page()->leads[1] ? 2 : 1; }
static int own__configthreadlocale(int) { return 2; } // one for all threads

// -- Types and exceptions of vcruntime140.dll ---------------------------------------------------------------------------

struct TypeData { uint32_t plain; char name[1]; }; // after the table of methods, in std::type_info
static int own___std_type_info_compare(const TypeData *a, const TypeData *b) { return a == b ? 0 : std::strcmp(a->name + 1, b->name + 1); }
static unsigned own___std_type_info_hash(const TypeData *type)
{
    uint32_t hash = 2166136261u;
    for (const char *p = type->name + 1; *p; ++p) hash = (hash ^ static_cast<uint8_t>(*p)) * 16777619u;
    return hash;
}
static uint32_t own___std_type_info_name(TypeData *type, void *)
{
    if (type->plain) return type->plain;
    const std::string name = type_name64(type->name);
    return type->plain = crt_constant(name.c_str(), name.size() + 1);
}
struct StdException { uint32_t what; bool owned; };
static void own___std_exception_copy(const StdException *from, StdException *to)
{
    to->owned = from->owned && from->what;
    to->what = to->owned ? guest_copy(&M8(from->what), std::strlen(crt_place<char>(from->what)) + 1) : from->what;
}
static void own___std_exception_destroy(StdException *e)
{
    if (e->owned) guest_free(e->what);
    *e = {0, false};
}
static void own___std_terminate() { crt_terminate(); }
static uint32_t own___AdjustPointer(uint32_t object, const guest_u32 *how) // to the part that is of a base class
{
    const uint32_t part = object + how[0];
    return static_cast<int>(how[1]) < 0 ? part : part + how[1] + M32(M32(object + how[1]) + how[2]);
}

// -- Numbers ------------------------------------------------------------------------------------------------------------------

typedef double (*One)(double);
typedef float (*OneFloat)(float);
typedef double (*Two)(double, double);
typedef float (*TwoFloat)(float, float);
// What the compiler calls for sin(x) when it uses SSE: the numbers are in xmm0 and xmm1, and the answer in xmm0.
template <One F> static void in_xmm(Cpu *c) { c->x[0].g[0] = F(c->x[0].g[0]), c->esp += 4; }
template <OneFloat F> static void float_in_xmm(Cpu *c) { c->x[0].f[0] = F(c->x[0].f[0]), c->esp += 4; }
template <Two F> static void two_in_xmm(Cpu *c) { c->x[0].g[0] = F(c->x[0].g[0], c->x[1].g[0]), c->esp += 4; }
template <TwoFloat F> static void two_floats_in_xmm(Cpu *c) { c->x[0].f[0] = F(c->x[0].f[0], c->x[1].f[0]), c->esp += 4; }

// An operation gave no plain number, and the library's own code asks what to do about it: go on with that answer.
static double own__except1(unsigned, unsigned, double, double answer, unsigned, void *) { return answer; }
struct FloatSettings { unsigned control, status; };
unsigned crt_float_settings(unsigned value, unsigned mask), crt_float_status(bool clear);
static int own_fegetenv(FloatSettings *out) { return *out = {crt_float_settings(0, 0), crt_float_status(false)}, 0; }
static int own_fesetenv(const FloatSettings *from) { return crt_float_settings(from->control, ~0u), crt_float_status(true), 0; }
static int own_feholdexcept(FloatSettings *out) { return own_fegetenv(out), crt_float_status(true), 0; }
static int own_fegetround() { return static_cast<int>(crt_float_settings(0, 0) & 0x300); }
static int own_fesetround(unsigned how) { return how & ~0x300u ? 1 : (crt_float_settings(how, 0x300), 0); }
static int own_fetestexcept(unsigned which) { return static_cast<int>(crt_float_status(false) & which); }
static int own_feclearexcept(unsigned) { return crt_float_status(true), 0; }

#define CRT_ONE(name) {#name, cdecl_call<static_cast<One>(&::name)>}
#define CRT_FLOAT(name) {#name "f", cdecl_call<static_cast<OneFloat>(&::name##f)>}
#define CRT_BOTH_SIZES(name) CRT_ONE(name), CRT_FLOAT(name)
#define CRT_TWO(name) {#name, cdecl_call<static_cast<Two>(&::name)>}
#define CRT_TWO_FLOAT(name) {#name "f", cdecl_call<static_cast<TwoFloat>(&::name##f)>}
#define CRT_TWO_SIZES(name) CRT_TWO(name), CRT_TWO_FLOAT(name)
#define CRT_SSE(name) {"__libm_sse2_" #name, in_xmm<static_cast<One>(&::name)>}, {"_libm_sse2_" #name "_precise", in_xmm<static_cast<One>(&::name)>}, \
    {"__libm_sse2_" #name "f", float_in_xmm<static_cast<OneFloat>(&::name##f)>}
#define CRT_SSE_TWO(name) {"__libm_sse2_" #name, two_in_xmm<static_cast<Two>(&::name)>}, {"_libm_sse2_" #name "_precise", two_in_xmm<static_cast<Two>(&::name)>}, \
    {"__libm_sse2_" #name "f", two_floats_in_xmm<static_cast<TwoFloat>(&::name##f)>}
#define CRT_NOTHING(name) CRT_AS(name, own_nothing)
BRIDGE_TABLE(guest_bridge_crt_universal) {
    CRT_NOTHING("_configure_narrow_argv"), CRT_NOTHING("_configure_wide_argv"), CRT_NOTHING("_initialize_narrow_environment"), CRT_NOTHING("_initialize_wide_environment"),
    CRT(_get_initial_narrow_environment), CRT(_get_initial_wide_environment), CRT(_get_narrow_winmain_command_line), CRT(_get_wide_winmain_command_line),
    CRT(_initialize_onexit_table), CRT(_register_onexit_function), CRT(_execute_onexit_table), CRT_NOTHING("_crt_at_quick_exit"), CRT_NOTHING("_register_thread_local_exe_atexit_callback"),
    CRT_NOTHING("_set_app_type"), CRT_NOTHING("_set_new_handler"), CRT_NOTHING("_query_new_handler"), CRT_NOTHING("_query_new_mode"), CRT_NOTHING("_seh_filter_exe"), CRT_NOTHING("_seh_filter_dll"),
    CRT_NOTHING("_set_abort_behavior"), CRT_NOTHING("_get_invalid_parameter_handler"), CRT_NOTHING("_set_thread_local_invalid_parameter_handler"), CRT_NOTHING("_get_purecall_handler"),
    CRT(_invalid_parameter_noinfo), CRT(_invalid_parameter_noinfo_noreturn), CRT(_invoke_watson), {"__sys_nerr", raw___sys_nerr}, {"__sys_errlist", raw___sys_errlist}, CRT(_get_fmode), CRT(_set_fmode),
    CRT(__acrt_iob_func), {"_get_stream_buffer_pointers", raw__get_stream_buffer_pointers}, CRT_NOTHING("_lock_file"), CRT_NOTHING("_unlock_file"), CRT_NOTHING("_locking"),
    CRT_NOTHING("_lock_locales"), CRT_NOTHING("_unlock_locales"), CRT_NOTHING("___lc_codepage_func"), CRT_NOTHING("___lc_collate_cp_func"), {"___lc_locale_name_func", raw____lc_locale_name_func},
    CRT(___mb_cur_max_func), CRT_NOTHING("_create_locale"), CRT_NOTHING("_wcreate_locale"), CRT_NOTHING("_free_locale"), CRT_NOTHING("_get_current_locale"), CRT(_configthreadlocale),
    CRT_AS("_Getdays", days<char>), CRT_AS("_W_Getdays", days<WCHAR>), CRT_AS("_Getmonths", months<char>), CRT_AS("_W_Getmonths", months<WCHAR>), CRT(_Gettnames), CRT_AS("_W_Gettnames", own__Gettnames),
    CRT(__std_type_info_compare), CRT(__std_type_info_hash), CRT(__std_type_info_name), CRT_NOTHING("__std_type_info_destroy_list"), CRT(__std_exception_copy), CRT(__std_exception_destroy),
    CRT(__std_terminate), CRT(__AdjustPointer), CRT_NOTHING("__telemetry_main_invoke_trigger"), CRT_NOTHING("__telemetry_main_return_trigger"),
    CRT_FLOAT(sin), CRT_FLOAT(cos), CRT_FLOAT(tan), CRT_FLOAT(asin), CRT_FLOAT(acos), CRT_FLOAT(atan), CRT_FLOAT(sinh), CRT_FLOAT(cosh), CRT_FLOAT(tanh), CRT_FLOAT(exp), CRT_FLOAT(log), CRT_FLOAT(log10),
    CRT_FLOAT(sqrt), CRT_FLOAT(ceil), CRT_FLOAT(floor), CRT_FLOAT(fabs), CRT_TWO_FLOAT(atan2), CRT_TWO_FLOAT(pow), CRT_TWO_FLOAT(fmod), CRT_BOTH_SIZES(asinh), CRT_BOTH_SIZES(acosh), CRT_BOTH_SIZES(atanh),
    CRT_BOTH_SIZES(exp2), CRT_BOTH_SIZES(expm1), CRT_BOTH_SIZES(log2), CRT_BOTH_SIZES(log1p), CRT_BOTH_SIZES(cbrt), CRT_BOTH_SIZES(erf), CRT_BOTH_SIZES(erfc), CRT_BOTH_SIZES(tgamma), CRT_BOTH_SIZES(lgamma),
    CRT_BOTH_SIZES(round), CRT_BOTH_SIZES(trunc), CRT_BOTH_SIZES(rint), CRT_BOTH_SIZES(nearbyint), CRT_TWO_SIZES(hypot), CRT_TWO_SIZES(copysign), CRT_TWO_SIZES(nextafter), CRT_TWO_SIZES(fdim), CRT_TWO_SIZES(fmax),
    CRT_TWO_SIZES(fmin), CRT_TWO_SIZES(remainder), CRT(modff), CRT(ldexpf), CRT(_hypotf), CRT(_dsign), CRT(_fdsign), CRT(_dclass), CRT(_fdclass), CRT(_dtest), CRT(_fdtest),
    CRT_AS("_ldsign", own__dsign), CRT_AS("_ldclass", own__dclass), CRT_AS("_ldtest", own__dtest), CRT(_finitef), CRT(_isnanf), CRT(lround), CRT(lroundf), CRT(lrint), CRT(lrintf), CRT(llround), CRT(llroundf),
    CRT(llrint), CRT(llrintf), CRT(logb), CRT(logbf), CRT(ilogb), CRT(ilogbf), CRT(scalbn), CRT(scalbnf), CRT_AS("scalbln", own_scalbn), CRT_AS("scalblnf", own_scalbnf), CRT(remquo), CRT(nan), CRT(fma), CRT(fmaf), CRT(_except1),
    CRT(fegetenv), CRT(fesetenv), CRT_AS("feupdateenv", own_fesetenv), CRT(feholdexcept), CRT(fegetround), CRT(fesetround), CRT(fetestexcept), CRT(feclearexcept),
    CRT_SSE(sin), CRT_SSE(cos), CRT_SSE(tan), CRT_SSE(asin), CRT_SSE(acos), CRT_SSE(atan), CRT_SSE(exp), CRT_SSE(log), CRT_SSE(log10), CRT_SSE(sqrt), CRT_SSE_TWO(pow), CRT_SSE_TWO(atan2), CRT_SSE_TWO(fmod),
    {nullptr, nullptr},
};
