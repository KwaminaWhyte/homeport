// What 32-bit programs ask of msvcr70.dll to msvcr120.dll and msvcrt.dll does not have. The rest of those libraries is answered by the
// other bridge_crt files, as names are the same. What the functions do is mostly in crt_more.h, from Microsoft's documentation.
#include "bridge_crt.h"
#include "threads.h"
#include "pipe_waits.h"

template <class T> static T *place_at(const Cpu *c, size_t i) { return crt_place<T>(argument(c, i)); }
static size_t room_at(const Cpu *c, size_t i) { return Cdecl<size_t>(c->esp + 4 + 4 * static_cast<uint32_t>(i)).get(); }
static Rest rest_at(const Cpu *c, size_t first) { return crt_rest(c, first); }
static void answer(Cpu *c, int value) { crt_finish(c, static_cast<uint32_t>(value)); }

#include "crt_more.h"

static char *copied_out(const char *text) { return static_cast<char *>(std::memcpy(crt_alloc(std::strlen(text) + 1), text, std::strlen(text) + 1)); }
static int own__dupenv_s(char **out, size_t *needed, const char *name)
{
    if (!out || !name) return refused(EINVAL);
    const char *value = std::getenv(name);
    if (needed) *needed = value ? std::strlen(value) + 1 : 0;
    return *out = value ? copied_out(value) : nullptr, 0;
}
static int own__wdupenv_s(WCHAR **out, size_t *needed, const WCHAR *name)
{
    if (!out || !name) return refused(EINVAL);
    const char *value = std::getenv(to_narrow64(name, length(name)).c_str());
    const std::u16string text = value ? to_wide64(value, std::strlen(value)) : u"";
    if (needed) *needed = value ? text.size() + 1 : 0;
    return *out = value ? static_cast<WCHAR *>(std::memcpy(crt_alloc((text.size() + 1) * 2), text.c_str(), (text.size() + 1) * 2)) : nullptr, 0;
}
static int program_path(guest_u32 *out, const char *variable) { return out ? *out = M32(guest_data_symbol(variable)), 0 : refused(EINVAL); }
static int own__get_pgmptr(guest_u32 *out) { return program_path(out, "_pgmptr"); }
static int own__get_wpgmptr(guest_u32 *out) { return program_path(out, "_wpgmptr"); }
static void own__wassert(const WCHAR *what, const WCHAR *file, unsigned line)
    { guest_stop("%s (%s, line %u) is not true, says the program", to_narrow64(what, length(what)).c_str(), to_narrow64(file, length(file)).c_str(), line); }
static void own___security_error_handler(int, void *) { guest_stop("it wrote beyond the end of a variable on its stack, and found out"); }
static void own___crtTerminateProcess(unsigned code) { TerminateProcess(GetCurrentProcess(), code); }
static void own__swab(const char *from, char *to, int size) // each two bytes change places
{
    if (!from || !to || size < 0) return void(refused(EINVAL));
    for (int i = 0; i + 1 < size; i += 2) {
        const char first = from[i];
        to[i] = from[i + 1], to[i + 1] = first;
    }
}

#define CRT_FORM(narrow, wide, function) {narrow, function<char, Cpu>}, {wide, function<WCHAR, Cpu>}
#define CRT_NONE(name) CRT_AS(name, own_nothing_to_do)
BRIDGE_TABLE(guest_bridge_crt_versions) {
    CRT_AS("_encode_pointer", same_back<uint32_t>), CRT_AS("_decode_pointer", same_back<uint32_t>), CRT_NONE("_encoded_null"), CRT_NONE("_crt_debugger_hook"),
    CRT(__CppXcptFilter), CRT(__security_error_handler), CRT(__crtTerminateProcess), CRT(__crtGetShowWindowMode), CRT_NONE("__crtSetUnhandledExceptionFilter"),
    CRT_NONE("__crtUnhandledException"), CRT_NONE("__clean_type_info_names_internal"), CRT_NONE("_CRT_RTC_INITW"), CRT_NONE("_CRT_RTC_INIT"), CRT_NONE("_CrtSetCheckCount"), CRT_NONE("_CrtSetDbgFlag"),
    CRT_NONE("_CrtDumpMemoryLeaks"), CRT(_getmaxstdio), CRT(_setmaxstdio), CRT(_set_SSE2_enable), CRT_NONE("_set_printf_count_output"), CRT_NONE("_get_printf_count_output"),
    CRT(_get_doserrno), CRT(_set_doserrno), CRT(_get_pgmptr), CRT(_get_wpgmptr), CRT(_wassert), CRT(_swab), CRT(getwchar), CRT(_putch), CRT(_putwch), CRT(_dupenv_s), CRT(_wdupenv_s), CRT(_wgetenv_s), CRT(_wputenv_s),
    CRT(_ecvt), CRT(_fcvt), CRT(_ecvt_s), CRT(_fcvt_s), CRT(_gcvt_s),
    CRT(_strerror), CRT(__wcserror), CRT(_wcserror), CRT(_wcserror_s), CRT(_strerror_s), CRT_AS("_wcsset", set_all<WCHAR>), CRT_BOTH("_strnset", "_wcsnset", set_part),
    CRT_BOTH("_strset_s", "_wcsset_s", set_all_s), CRT_BOTH("_strnset_s", "_wcsnset_s", set_part_s),
    CRT_BOTH("_vsprintf_l", "__vswprintf_l", vsprintf_l), CRT_BOTH("_vsnprintf_l", "_vsnwprintf_l", vsnprintf_l), CRT_BOTH("_vsprintf_s_l", "_vswprintf_s_l", vsprintf_s_l),
    CRT_BOTH("_vsnprintf_s_l", "_vsnwprintf_s_l", vsnprintf_s_l), CRT_BOTH("_vscprintf_l", "_vscwprintf_l", vscprintf_l), CRT_AS("_vswprintf_c_l", vsprintf_c_l<WCHAR>),
    CRT_AS("_vswprintf_c", vsprintf_c<WCHAR>), CRT_FORM("_sprintf_l", "__swprintf_l", sprintf_l), CRT_FORM("_snprintf_l", "_snwprintf_l", snprintf_l),
    CRT_FORM("_sprintf_s_l", "_swprintf_s_l", sprintf_s_l), CRT_FORM("_snprintf_s_l", "_snwprintf_s_l", snprintf_s_l), CRT_FORM("_scprintf_l", "_scwprintf_l", scprintf_l),
    {"_swprintf_c", sprintf_c<WCHAR, Cpu>}, {"_swprintf_c_l", sprintf_c_l<WCHAR, Cpu>}, {"_sscanf_l", sscanf_l<false, Cpu>}, {"_sscanf_s_l", sscanf_l<true, Cpu>},
    {"_swscanf_l", swscanf_l<false, Cpu>}, {"_swscanf_s_l", swscanf_l<true, Cpu>}, {nullptr, nullptr},
};
