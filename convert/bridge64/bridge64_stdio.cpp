// Files, folders and time in Microsoft's C library, for 64-bit programs. What the functions do is in crt_files.h.
#include "crt64.h"
#include "threads64.h"
#include "pipe_waits.h"

#include <cstdio>
#include <cstring>

static char old_files[3 * 48]; // where msvcrt's programs look for stdin, stdout and stderr
static FILE *host(FILE *file)
{
    const auto at = reinterpret_cast<uintptr_t>(file) - reinterpret_cast<uintptr_t>(old_files);
    if (at >= sizeof old_files) return file;
    return at / 48 == 0 ? stdin : at / 48 == 1 ? stdout : stderr;
}
static void *own___iob_func() { return old_files; }
static FILE *own___acrt_iob_func(unsigned i) { return i == 0 ? stdin : i == 1 ? stdout : stderr; }
static void crt_closed(FILE *file) { crt_closed64(file); }

#include "crt_files.h"

template <class T> static void raw_fprintf(Cpu64 *c)
{
    auto rest = reinterpret_cast<const uint64_t *>(rest64(c, 2));
    finish64(c, static_cast<uint32_t>(vfprintf_old(reinterpret_cast<FILE *>(c->rcx), reinterpret_cast<const T *>(c->rdx), rest)));
}
template <class T> static void raw_printf(Cpu64 *c)
{
    auto rest = reinterpret_cast<const uint64_t *>(rest64(c, 1));
    finish64(c, static_cast<uint32_t>(vprintf_old(reinterpret_cast<const T *>(c->rcx), rest)));
}
template <bool Sizes> static void raw_fscanf(Cpu64 *c)
{
    auto rest = reinterpret_cast<const uint64_t *>(rest64(c, 2));
    finish64(c, static_cast<uint32_t>(scan(reinterpret_cast<FILE *>(c->rcx), reinterpret_cast<const char *>(c->rdx), rest, Sizes)));
}

// A number for a handle of Windows, which closing the number closes too.
static std::map<int, HANDLE> handles;
static int own__open_osfhandle(HANDLE handle, int)
{
    const auto value = reinterpret_cast<uint64_t>(handle);
    if (value == 3 || value == 7 || value == 11) return static_cast<int>(value / 4); // the standard ones, see bridge64_kernel.cpp
    const int number = rr95_file_descriptor(handle);
    if (number < 0) return errno = EBADF, told(-1);
    return handles[number] = handle, number;
}
static HANDLE own__get_osfhandle(int number)
{
    if (number >= 0 && number < 3) return reinterpret_cast<HANDLE>(static_cast<uint64_t>(number) * 4 + 3);
    auto found = handles.find(number);
    return found != handles.end() ? found->second : handle_of_number(number);
}
static void crt_close_handle(int file, bool *done)
{
    auto found = handles.find(file);
    if (found == handles.end()) return;
    CloseHandle(found->second), handles.erase(found);
    *done = true;
}

static char *own__getdcwd(int, char *out, int room) { return own__getcwd(out, room); } // there is one drive
static WCHAR *own__wgetdcwd(int, WCHAR *out, int room) { return own__wgetcwd(out, room); }
static int own__creat(const char *path, int mode) { return open_number(path, 0x302, mode); }
static int own__flushall() { return std::fflush(nullptr), 3; }
static int own__locking(int file, int how, int size) // no other program has the file open, so this one gets what it asks for
{
    if (how < 0 || how > 4 || size < 0) return errno = EINVAL, told(-1);
    return fcntl(file, F_GETFD) < 0 ? told(-1) : 0;
}
static int own__time32(int32_t *out)
{
    const auto now = static_cast<int32_t>(own__time64(nullptr));
    return out ? *out = now : now;
}
static int *own___dstbias() { static int bias = -3600; return &bias; }
static int own__cputs(const char *text) { return std::fputs(text, stdout) < 0 ? -1 : 0; }
static void *no_pipe(const void *, const void *) { return *crt_errno() = ENOENT, nullptr; } // no other program can run
static int own__pclose(void *) { return *crt_errno() = ENOENT, -1; }

#define FORM64(name, ...) {name, automatic64<&__VA_ARGS__>, reinterpret_cast<const void *>(&__VA_ARGS__)}
#define FORMRAW64(name, ...) {name, raw64<&__VA_ARGS__>, reinterpret_cast<const void *>(&__VA_ARGS__)}
#define BOTH64(narrow, wide, function) FORM64(narrow, function<char>), FORM64(wide, function<WCHAR>)
#define BOTHRAW64(narrow, wide, function) FORMRAW64(narrow, function<char>), FORMRAW64(wide, function<WCHAR>)
BRIDGE_TABLE64(guest_stdio64) {
    OWN64(__iob_func), OWN64(__acrt_iob_func), OWN64(fopen), OWN64(_wfopen), OWN64(_fsopen), OWN64(_wfsopen), OWN64(fopen_s), OWN64(_wfopen_s), OWN64(_fdopen), OWN64(fclose), OWN64(freopen), OWN64(_wfreopen), OWN64(freopen_s),
    OWN64(_sopen), OWN64(_wsopen), OWN64(_utime64), OWN64(_wutime64), OWN64(__timezone), OWN64(__daylight), OWN64(__tzname), OWN64(_umask), OWN64(_kbhit), OWN64(_pipe), OWN64(_wchmod),
    OWN64(_fcloseall), OWN64(tmpfile), OWN64(tmpfile_s), OWN64(fgetc), FORM64("getc", own_fgetc), OWN64(fread), OWN64(fread_s), OWN64(fwrite), OWN64(fputc),
    FORM64("putc", own_fputc), OWN64(ungetc), OWN64(fgets), OWN64(fputs), OWN64(puts), OWN64(putchar), OWN64(getchar), OWN64(fgetwc), FORM64("getwc", own_fgetwc),
    OWN64(fgetws), OWN64(fputws), OWN64(fflush), OWN64(fseek), OWN64(_fseeki64), OWN64(ftell), OWN64(_ftelli64), OWN64(rewind), OWN64(fgetpos), OWN64(fsetpos), OWN64(feof),
    OWN64(ferror), OWN64(clearerr), OWN64(setvbuf), OWN64(setbuf), OWN64(_fileno), FORM64("fileno", own__fileno), BOTH64("__stdio_common_vfprintf", "__stdio_common_vfwprintf", print),
    BOTH64("__stdio_common_vfprintf_s", "__stdio_common_vfwprintf_s", print), BOTH64("vfprintf", "vfwprintf", vfprintf_old), BOTH64("vprintf", "vwprintf", vprintf_old),
    BOTHRAW64("fprintf", "fwprintf", raw_fprintf), BOTHRAW64("printf", "wprintf", raw_printf), BOTHRAW64("fprintf_s", "fwprintf_s", raw_fprintf),
    BOTHRAW64("printf_s", "wprintf_s", raw_printf), OWN64(__stdio_common_vfscanf), FORMRAW64("fscanf", raw_fscanf<false>), FORMRAW64("fscanf_s", raw_fscanf<true>),
    OWN64(_open), OWN64(_wopen), OWN64(_sopen_s), OWN64(_wsopen_s), OWN64(_close), OWN64(_read), OWN64(_write), OWN64(_lseeki64), OWN64(_lseek), OWN64(_telli64),
    OWN64(_filelengthi64), OWN64(_filelength), OWN64(_eof), OWN64(_commit), OWN64(_chsize_s), OWN64(_chsize), OWN64(_setmode), OWN64(_isatty), OWN64(_dup), OWN64(_dup2),
    OWN64(_access), OWN64(_waccess), OWN64(_access_s), OWN64(_waccess_s), OWN64(remove), FORM64("_unlink", own_remove), FORM64("_wunlink", own__wremove), OWN64(_wremove),
    OWN64(rename), OWN64(_wrename), OWN64(_mkdir), OWN64(_wmkdir), OWN64(_rmdir), OWN64(_wrmdir), OWN64(_chmod), OWN64(_chdir), OWN64(_wchdir), OWN64(_getdrive),
    OWN64(_getcwd), OWN64(_wgetcwd), OWN64(_getdcwd), OWN64(_wgetdcwd), OWN64(_flushall), OWN64(_fullpath), OWN64(_wfullpath), BOTH64("_splitpath", "_wsplitpath", split_old), BOTH64("_splitpath_s", "_wsplitpath_s", split),
    BOTH64("_makepath", "_wmakepath", make_path_old), BOTH64("_makepath_s", "_wmakepath_s", make_path), FORM64("_stat64", stat_of<Stat64>),
    FORM64("_stat64i32", stat_of<Stat32>), FORM64("_wstat64", wide_stat_of<Stat64>), FORM64("_wstat64i32", wide_stat_of<Stat32>), FORM64("_fstat64", stat_number<Stat64>),
    FORM64("_fstat64i32", stat_number<Stat32>), FORM64("_findfirst64", find_first<char, int64_t>), FORM64("_findnext64", find_next<char, int64_t>),
    FORM64("_findfirst64i32", find_first<char, int32_t>), FORM64("_findnext64i32", find_next<char, int32_t>), FORM64("_wfindfirst64", find_first<WCHAR, int64_t>),
    FORM64("_wfindnext64", find_next<WCHAR, int64_t>), FORM64("_wfindfirst64i32", find_first<WCHAR, int32_t>), FORM64("_wfindnext64i32", find_next<WCHAR, int32_t>),
    OWN64(_findclose), OWN64(_time64), FORM64("time", own__time64), OWN64(_localtime64), OWN64(_localtime64_s), OWN64(_gmtime64), OWN64(_gmtime64_s), OWN64(_mktime64),
    OWN64(_mkgmtime64), OWN64(_difftime64), OWN64(strftime), OWN64(wcsftime), OWN64(asctime), OWN64(asctime_s), OWN64(_ctime64), OWN64(_ctime64_s), OWN64(clock),
    OWN64(_ftime64), OWN64(_ftime64_s), OWN64(_tzset), OWN64(_get_timezone), OWN64(fputwc), FORM64("putwc", own_fputwc), OWN64(putwchar), OWN64(ungetwc),
    OWN64(_lock_file), FORM64("_unlock_file", own__lock_file), OWN64(_getdrives), OWN64(_open_osfhandle), OWN64(_get_osfhandle), FORM64("_Strftime", strftime_with), FORM64("_Wcsftime", wcsftime_with), OWN64(perror),
    FORM64("_fseeki64_nolock", own__fseeki64), FORM64("_ftelli64_nolock", own__ftelli64),
    FORM64("_fread_nolock", own_fread), FORM64("_fwrite_nolock", own_fwrite), FORM64("_fgetc_nolock", own_fgetc), FORM64("_fflush_nolock", own_fflush),
    OWN64(_wfreopen_s), OWN64(_locking), OWN64(_time32), OWN64(__dstbias), OWN64(_get_daylight), OWN64(_get_dstbias), OWN64(_get_tzname), FORM64("_strftime_l", strftime_with),
    FORM64("_wcsftime_l", wcsftime_with), FORM64("_wctime64", wide_time<int64_t>), FORM64("_wctime32", wide_time<int32_t>), FORM64("_wasctime", wide_time<Tm>),
    OWN64(tmpnam), OWN64(_tempnam), OWN64(_mktemp), FORM64("_sopen_dispatch", open_checked), FORM64("_wsopen_dispatch", open_checked_wide), OWN64(_cputs), OWN64(_getch),
    FORM64("_getche", own__getch), FORM64("_getwch", own__getch), FORM64("_popen", no_pipe), FORM64("_wpopen", no_pipe), OWN64(_pclose), OWN64(_creat), OWN64(_chdrive), OWN64(_searchenv),
    FORM64("_strdate", now_as_text<char, true>), FORM64("_strtime", now_as_text<char, false>), FORM64("_wstrdate", now_as_text<WCHAR, true>), FORM64("_wstrtime", now_as_text<WCHAR, false>),
    FORM64("_strdate_s", now_checked<char, true>), FORM64("_strtime_s", now_checked<char, false>), FORM64("_wstrdate_s", now_checked<WCHAR, true>), FORM64("_wstrtime_s", now_checked<WCHAR, false>),
    {nullptr, nullptr, nullptr},
};
