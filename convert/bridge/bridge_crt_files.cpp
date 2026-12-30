// Files, folders and time in Microsoft's C library, for 32-bit programs. What the functions do is in crt_files.h.
#include "bridge_crt.h"

#include <unistd.h>

static void crt_closed(FILE *) {}
static FILE *host(FILE *file) { return file; } // crt_file has done it

#include "crt_files.h"

// -- The program's FILE: struct _iobuf of the old stdio.h ----------------------------------------------------

enum { FILE_SIZE = 32, FIRST_FILES = 20, FILE_LEFT = 4, FILE_FLAGS = 12, FILE_NUMBER = 16, FLAG_READ_WRITE = 0x80, FLAG_END = 0x10, FLAG_ERROR = 0x20 };
static std::map<uint32_t, FILE *> files;
static std::map<FILE *, uint32_t> addresses;

static uint32_t file_added(FILE *file, uint32_t address)
{
    M32(address + FILE_FLAGS) = FLAG_READ_WRITE, M32(address + FILE_NUMBER) = static_cast<uint32_t>(fileno(file));
    return files[address] = file, addresses[file] = address;
}
uint32_t crt_standard_files() // _iob: the first three are stdin, stdout and stderr
{
    static uint32_t first;
    if (!first) {
        std::memset(&M8(first = guest_alloc(FILE_SIZE * FIRST_FILES)), 0, FILE_SIZE * FIRST_FILES);
        FILE *const standard[] = {stdin, stdout, stderr};
        for (uint32_t i = 0; i < 3; ++i) file_added(standard[i], first + i * FILE_SIZE);
    }
    return first;
}
FILE *crt_file(uint32_t address)
{
    crt_standard_files();
    auto found = files.find(address);
    return found == files.end() ? nullptr : found->second;
}
uint32_t crt_file_made(FILE *file)
{
    if (!file) return 0;
    crt_standard_files();
    if (auto known = addresses.find(file); known != addresses.end()) return known->second;
    const uint32_t address = guest_alloc(FILE_SIZE);
    std::memset(&M8(address), 0, FILE_SIZE);
    return file_added(file, address);
}
void crt_file_state(uint32_t address) // the macros feof and ferror read the flags; getc and putc take the next letter when none is left
{
    FILE *file = crt_file(address);
    if (!file) return;
    M32(address + FILE_LEFT) = 0;
    M32(address + FILE_FLAGS) = FLAG_READ_WRITE | (std::feof(file) ? FLAG_END : 0) | (std::ferror(file) ? FLAG_ERROR : 0);
}
static void raw_fclose(Cpu *c)
{
    const uint32_t address = argument(c, 0);
    FILE *file = crt_file(address);
    if (!file) return *crt_errno() = EBADF, crt_finish(c, ~0u);
    if (address - crt_standard_files() >= FILE_SIZE * 3) files.erase(address), addresses.erase(file), guest_free(address);
    crt_finish(c, static_cast<uint32_t>(own_fclose(file)));
}
static void raw_fflush(Cpu *c)
{
    FILE *file = crt_file(argument(c, 0));
    if (argument(c, 0) && !file) return *crt_errno() = EBADF, crt_finish(c, ~0u);
    crt_finish(c, static_cast<uint32_t>(own_fflush(file)));
}
static void raw___iob_func(Cpu *c) { crt_finish(c, crt_standard_files()); }
static int own__flushall() { return std::fflush(nullptr), static_cast<int>(files.size()); }
static int own__flsbuf(int letter, FILE *file) { return own_fputc(letter, file); }

template <class T> static void raw_fprintf(Cpu *c)
{
    FILE *file = crt_file(argument(c, 0));
    crt_finish(c, file ? static_cast<uint32_t>(vfprintf_old<T>(file, crt_place<T>(argument(c, 1)), crt_rest(c, 2))) : ~0u);
}
template <class T> static void raw_printf(Cpu *c) { crt_finish(c, static_cast<uint32_t>(vprintf_old<T>(crt_place<T>(argument(c, 0)), crt_rest(c, 1)))); }
template <bool Sizes> static void raw_fscanf(Cpu *c)
{
    const uint32_t address = argument(c, 0);
    FILE *file = crt_file(address);
    crt_finish(c, file ? static_cast<uint32_t>(scan(file, crt_place<char>(argument(c, 1)), crt_rest(c, 2), Sizes)) : ~0u);
    crt_file_state(address);
}

// -- Files by number --------------------------------------------------------------------------------------------------

extern "C" int rr95_file_descriptor(HANDLE handle);
uint32_t guest_standard_handle(int which); // 0 to 2, in bridge_kernel.cpp
static std::map<int, OsHandle *> handles; // numbers made from a handle of Windows, which closing the number closes too
static int own__open_osfhandle(OsHandle *handle, int)
{
    const int number = rr95_file_descriptor(handle);
    if (number < 0) return errno = EBADF, told(-1);
    return handles[number] = handle, number;
}
static OsHandle *own__get_osfhandle(int number)
{
    if (number >= 0 && number < 3) return static_cast<OsHandle *>(object_of(guest_standard_handle(number)));
    auto found = handles.find(number);
    return found != handles.end() ? found->second : (errno = EBADF, told(-1), reinterpret_cast<OsHandle *>(-1ll));
}
static void crt_close_handle(int file, bool *done)
{
    auto found = handles.find(file);
    if (found == handles.end()) return;
    CloseHandle(found->second), handles.erase(found);
    *done = true;
}
static int own__creat(const char *path, int mode) { return open_number(path, 0x302, mode); }

// -- With times of 32 bits, as msvcrt has them for 32-bit programs --------------------------------------------------------

struct OldStat { uint32_t drive; uint16_t number, mode; int16_t links, user, group; uint32_t device; int32_t size, read, written, made; };
struct OldStat64 { uint32_t drive; uint16_t number, mode; int16_t links, user, group; uint32_t device; int64_t size; int32_t read, written, made; };
static_assert(sizeof(OldStat) == 36 && offsetof(OldStat, size) == 20 && sizeof(OldStat64) == 48 && offsetof(OldStat64, size) == 24);
static int64_t longer(const int32_t *time) { return *time; }
static int own_time(int32_t *out)
{
    const auto now = static_cast<int32_t>(own__time64(nullptr));
    return out ? *out = now : now;
}
static Tm *own_localtime(const int32_t *time) { const int64_t t = longer(time); return own__localtime64(&t); }
static Tm *own_gmtime(const int32_t *time) { const int64_t t = longer(time); return own__gmtime64(&t); }
static int own__localtime32_s(Tm *out, const int32_t *time) { const int64_t t = longer(time); return own__localtime64_s(out, &t); }
static int own__gmtime32_s(Tm *out, const int32_t *time) { const int64_t t = longer(time); return own__gmtime64_s(out, &t); }
static int own_mktime(Tm *time) { return static_cast<int>(own__mktime64(time)); }
static int own__mkgmtime32(Tm *time) { return static_cast<int>(own__mkgmtime64(time)); }
static char *own_ctime(const int32_t *time) { const int64_t t = longer(time); return own__ctime64(&t); }
static double own_difftime(int a, int b) { return static_cast<double>(static_cast<int64_t>(a) - b); }
struct OldTimeB { int32_t time; uint16_t milliseconds; int16_t zone, summer; };
static void own__ftime(OldTimeB *out)
{
    TimeB now;
    own__ftime64(&now);
    *out = {static_cast<int32_t>(now.time), now.milliseconds, now.zone, now.summer};
}
struct OldMoments { int32_t used, changed; };
static int own__utime(const char *path, const OldMoments *times)
{
    if (!times) return own__utime64(path, nullptr);
    const Moments both = {times->used, times->changed};
    return own__utime64(path, &both);
}
template <class T, bool Date> static T *now_as_text(T *out)
{
    int64_t now = own__time64(nullptr);
    Tm t;
    own__localtime64_s(&t, &now);
    char text[12];
    if (Date) std::snprintf(text, sizeof text, "%02u/%02u/%02u", static_cast<unsigned>(t.month + 1) % 100, static_cast<unsigned>(t.day) % 100, static_cast<unsigned>(t.year) % 100);
    else std::snprintf(text, sizeof text, "%02u:%02u:%02u", static_cast<unsigned>(t.hour) % 100, static_cast<unsigned>(t.minute) % 100, static_cast<unsigned>(t.second) % 100);
    for (int i = 0; i < 9; ++i) out[i] = static_cast<T>(text[i]);
    return out;
}

static int own__time32(int32_t *out) { return own_time(out); }
static char *own__getdcwd(int, char *out, int room) { return own__getcwd(out, room); }
static WCHAR *own__wgetdcwd(int, WCHAR *out, int room) { return own__wgetcwd(out, room); }
static int own__chdrive(int drive) { return drive == 3 ? 0 : (errno = ENOENT, told(-1)); }
static void raw_no_program(Cpu *c) { *crt_errno() = ENOENT, crt_finish(c, ~0u); }
static void raw_no_pipe(Cpu *c) { *crt_errno() = ENOENT, crt_finish(c, 0); }

BRIDGE_TABLE(guest_bridge_crt_files) {
    {"__iob_func", raw___iob_func}, {"__p__iob", raw___iob_func}, CRT(fopen), CRT(_wfopen), CRT(_fsopen), CRT(_wfsopen), CRT(fopen_s), CRT(_wfopen_s), CRT(_fdopen), {"fclose", raw_fclose},
    CRT(freopen), CRT(_wfreopen), CRT(freopen_s), CRT(_wfreopen_s), CRT(_fcloseall), CRT(tmpfile), CRT(tmpfile_s), CRT(fgetc), CRT_AS("getc", own_fgetc), CRT_AS("_filbuf", own_fgetc),
    CRT(_flsbuf), CRT(fread), CRT(fread_s), CRT(fwrite), CRT(fputc), CRT_AS("putc", own_fputc), CRT(ungetc), CRT(fgets), CRT(fputs), CRT(puts), CRT(putchar), CRT(getchar),
    CRT_AS("_fputchar", own_putchar), CRT_AS("_fgetchar", own_getchar), CRT(fgetwc), CRT_AS("getwc", own_fgetwc), CRT(fgetws), CRT(fputws), CRT(fputwc), CRT_AS("putwc", own_fputwc),
    CRT(putwchar), CRT(ungetwc), {"fflush", raw_fflush}, CRT(_flushall), CRT(fseek), CRT(_fseeki64), CRT(ftell), CRT(_ftelli64), CRT(rewind), CRT(fgetpos), CRT(fsetpos), CRT(feof),
    CRT(ferror), CRT(clearerr), CRT(setvbuf), CRT(setbuf), CRT(_fileno), CRT_BOTH("vfprintf", "vfwprintf", vfprintf_old), CRT_BOTH("vprintf", "vwprintf", vprintf_old),
    {"fprintf", raw_fprintf<char>}, {"fwprintf", raw_fprintf<WCHAR>}, {"printf", raw_printf<char>}, {"wprintf", raw_printf<WCHAR>}, {"fprintf_s", raw_fprintf<char>},
    {"fwprintf_s", raw_fprintf<WCHAR>}, {"printf_s", raw_printf<char>}, {"wprintf_s", raw_printf<WCHAR>}, {"fscanf", raw_fscanf<false>}, {"fscanf_s", raw_fscanf<true>}, CRT(perror),
    CRT(_open), CRT(_wopen), CRT(_sopen), CRT(_wsopen), CRT(_sopen_s), CRT(_wsopen_s), CRT(_creat), CRT(_close), CRT(_read), CRT(_write), CRT(_lseek), CRT(_lseeki64), CRT(_telli64),
    CRT(_filelength), CRT(_filelengthi64), CRT(_eof), CRT(_commit), CRT(_chsize), CRT(_chsize_s), CRT(_setmode), CRT(_isatty), CRT(_dup), CRT(_dup2), CRT(_pipe), CRT(_umask),
    CRT(_open_osfhandle), CRT(_get_osfhandle), CRT(_kbhit), CRT(_getch), CRT_AS("_getche", own__getch), CRT_AS("_getwch", own__getch),
    CRT(_access), CRT(_waccess), CRT(_access_s), CRT(_waccess_s), CRT(remove), CRT(_wremove), CRT_AS("_unlink", own_remove), CRT_AS("_wunlink", own__wremove), CRT(rename), CRT(_wrename),
    CRT(_mkdir), CRT(_wmkdir), CRT(_rmdir), CRT(_wrmdir), CRT(_chmod), CRT(_wchmod), CRT(_chdir), CRT(_wchdir), CRT(_getdrive), CRT(_getdrives), CRT(_chdrive), CRT(_getcwd),
    CRT(_wgetcwd), CRT(_getdcwd), CRT(_wgetdcwd), CRT(_fullpath), CRT(_wfullpath), CRT_BOTH("_splitpath", "_wsplitpath", split_old), CRT_BOTH("_splitpath_s", "_wsplitpath_s", split),
    CRT_BOTH("_makepath", "_wmakepath", make_path_old), CRT_BOTH("_makepath_s", "_wmakepath_s", make_path), CRT(tmpnam), CRT(_tempnam), CRT(_mktemp),
    CRT_AS("_stat", stat_of<OldStat>), CRT_AS("_wstat", wide_stat_of<OldStat>), CRT_AS("_fstat", stat_number<OldStat>), CRT_AS("_stati64", stat_of<OldStat64>),
    CRT_AS("_wstati64", wide_stat_of<OldStat64>), CRT_AS("_fstati64", stat_number<OldStat64>), CRT_AS("_stat64", stat_of<Stat64>), CRT_AS("_wstat64", wide_stat_of<Stat64>),
    CRT_AS("_fstat64", stat_number<Stat64>), CRT_AS("_findfirst", find_first<char, int32_t, int32_t>), CRT_AS("_findnext", find_next<char, int32_t, int32_t>),
    CRT_AS("_wfindfirst", find_first<WCHAR, int32_t, int32_t>), CRT_AS("_wfindnext", find_next<WCHAR, int32_t, int32_t>), CRT_AS("_findfirsti64", find_first<char, int64_t, int32_t>),
    CRT_AS("_findnexti64", find_next<char, int64_t, int32_t>), CRT_AS("_wfindfirsti64", find_first<WCHAR, int64_t, int32_t>), CRT_AS("_wfindnexti64", find_next<WCHAR, int64_t, int32_t>),
    CRT_AS("_findfirst64", find_first<char, int64_t>), CRT_AS("_findnext64", find_next<char, int64_t>), CRT_AS("_wfindfirst64", find_first<WCHAR, int64_t>),
    CRT_AS("_wfindnext64", find_next<WCHAR, int64_t>), CRT(_findclose),
    CRT(time), CRT(_time64), CRT(localtime), CRT(_localtime64), CRT(_localtime32_s), CRT(_localtime64_s), CRT(gmtime), CRT(_gmtime64), CRT(_gmtime32_s), CRT(_gmtime64_s),
    CRT_AS("localtime_s", own__localtime32_s), CRT_AS("gmtime_s", own__gmtime32_s), CRT(mktime), CRT(_mktime64), CRT(_mkgmtime32), CRT(_mkgmtime64), CRT_AS("_mkgmtime", own__mkgmtime32),
    CRT(ctime), CRT(_ctime64), CRT_AS("_wctime", wide_time<int32_t>), CRT_AS("_wctime64", wide_time<int64_t>), CRT_AS("_wasctime", wide_time<Tm>), CRT(asctime), CRT(difftime),
    CRT(_ftime), CRT(_ftime64), CRT(_utime), CRT(_utime64), CRT(_wutime64), CRT(strftime), CRT(wcsftime), CRT(clock), CRT(_tzset), CRT_AS("_strdate", now_as_text<char, true>),
    CRT_AS("_strtime", now_as_text<char, false>), CRT_AS("_wstrdate", now_as_text<WCHAR, true>), CRT_AS("_wstrtime", now_as_text<WCHAR, false>),
    // The newer library's.
    CRT_BOTH("__stdio_common_vfprintf", "__stdio_common_vfwprintf", print), CRT_BOTH("__stdio_common_vfprintf_s", "__stdio_common_vfwprintf_s", print), CRT(__stdio_common_vfscanf),
    CRT_AS("_sopen_dispatch", open_checked), CRT_AS("_wsopen_dispatch", open_checked_wide), CRT_AS("_stat32", stat_of<OldStat>), CRT_AS("_wstat32", wide_stat_of<OldStat>),
    CRT_AS("_fstat32", stat_number<OldStat>), CRT_AS("_stat32i64", stat_of<OldStat64>), CRT_AS("_wstat32i64", wide_stat_of<OldStat64>), CRT_AS("_fstat32i64", stat_number<OldStat64>),
    CRT_AS("_stat64i32", stat_of<Stat32>), CRT_AS("_wstat64i32", wide_stat_of<Stat32>), CRT_AS("_fstat64i32", stat_number<Stat32>), CRT_AS("_findfirst32", find_first<char, int32_t, int32_t>),
    CRT_AS("_findnext32", find_next<char, int32_t, int32_t>), CRT_AS("_wfindfirst32", find_first<WCHAR, int32_t, int32_t>), CRT_AS("_wfindnext32", find_next<WCHAR, int32_t, int32_t>),
    CRT_AS("_findfirst32i64", find_first<char, int64_t, int32_t>), CRT_AS("_findnext32i64", find_next<char, int64_t, int32_t>), CRT_AS("_wfindfirst32i64", find_first<WCHAR, int64_t, int32_t>),
    CRT_AS("_wfindnext32i64", find_next<WCHAR, int64_t, int32_t>), CRT_AS("_findfirst64i32", find_first<char, int32_t>), CRT_AS("_findnext64i32", find_next<char, int32_t>),
    CRT_AS("_wfindfirst64i32", find_first<WCHAR, int32_t>), CRT_AS("_wfindnext64i32", find_next<WCHAR, int32_t>), CRT(_time32), CRT_AS("_localtime32", own_localtime), CRT_AS("_gmtime32", own_gmtime),
    CRT_AS("_mktime32", own_mktime), CRT_AS("_ctime32", own_ctime), CRT_AS("_wctime32", wide_time<int32_t>), CRT_AS("_difftime32", own_difftime), CRT(_difftime64), CRT_AS("_ftime32", own__ftime),
    CRT_AS("_utime32", own__utime), CRT(_get_timezone), CRT(_get_daylight), CRT(_get_dstbias), CRT(_get_tzname), CRT_AS("_Strftime", strftime_with), CRT_AS("_Wcsftime", wcsftime_with),
    CRT_AS("fileno", own__fileno),
    {"_popen", raw_no_pipe}, {"_wpopen", raw_no_pipe}, {"_pclose", raw_no_program}, {nullptr, nullptr},
};
