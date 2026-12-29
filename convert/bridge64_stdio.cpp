// Files, folders and time in Microsoft's C library, for 64-bit programs that import it.
//
// The program's FILE is the Mac's. One that was opened as text has \r\n at the end of each line in the file, and \n in the program.
#include "crt64.h"

#include <cstdio>
#include <ctime>
#include <map>
#include <unordered_set>

#include <fcntl.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>

extern "C" {
FILE *rr95_posix_fopen(const char *path, const char *mode);
int rr95_posix_open(const char *path, int flags, ...);
int rr95_posix_access(const char *path, int how);
int rr95_posix_remove(const char *path);
int rr95_posix_rename(const char *from, const char *to);
int rr95_posix_rmdir(const char *path);
int rr95_posix_mkdir(const char *path, mode_t mode);
int rr95_posix_stat(const char *path, struct stat *out);
}
#undef fopen
#undef stat

static std::string narrow(const WCHAR *text) { return to_narrow64(text, text_length64(text)); }
static int told(int result) // -1 has errno behind it
{
    if (result < 0) *crt_errno64() = crt_error64(errno);
    return result;
}

// -- Opening ---------------------------------------------------------------------------------------------

static std::unordered_set<FILE *> text_files;
static char old_files[3 * 48]; // where msvcrt's programs look for stdin, stdout and stderr
static FILE *host(FILE *file)
{
    const auto at = reinterpret_cast<uintptr_t>(file) - reinterpret_cast<uintptr_t>(old_files);
    if (at >= sizeof old_files) return file;
    return at / 48 == 0 ? stdin : at / 48 == 1 ? stdout : stderr;
}
static void *own___iob_func() { return old_files; }
static FILE *own___acrt_iob_func(unsigned i) { return i == 0 ? stdin : i == 1 ? stdout : stderr; }
static FILE *opened(const char *path, const std::string &how)
{
    std::string mode;
    bool text = true;
    for (char c : how) {
        if (c == ',') break; // ccs=
        if (std::strchr("rwa+x", c) && c) mode += c;
        if (c == 'b') text = false;
    }
    FILE *file = mode.empty() ? (errno = EINVAL, nullptr) : rr95_posix_fopen(path, (mode + "b").c_str());
    if (!file) return told(-1), nullptr;
    if (text) text_files.insert(file);
    return file;
}
static FILE *own_fopen(const char *path, const char *mode) { return opened(path, mode); }
static FILE *own__wfopen(const WCHAR *path, const WCHAR *mode) { return opened(narrow(path).c_str(), narrow(mode)); }
static FILE *own__fsopen(const char *path, const char *mode, int) { return opened(path, mode); }
static FILE *own__wfsopen(const WCHAR *path, const WCHAR *mode, int) { return own__wfopen(path, mode); }
static int own_fopen_s(FILE **out, const char *path, const char *mode) { return (*out = opened(path, mode)) ? 0 : *crt_errno64(); }
static int own__wfopen_s(FILE **out, const WCHAR *path, const WCHAR *mode) { return (*out = own__wfopen(path, mode)) ? 0 : *crt_errno64(); }
static FILE *own_freopen(const char *path, const char *mode, FILE *file) // the same FILE goes on with another file
{
    file = host(file);
    crt_closed64(file), text_files.erase(file);
    std::fflush(file);
    FILE *other = path ? opened(path, mode) : nullptr;
    if (!other) return nullptr;
    const bool text = text_files.erase(other) != 0, done = dup2(fileno(other), fileno(file)) >= 0;
    std::fclose(other);
    if (!done) return told(-1), nullptr;
    std::clearerr(file);
    if (text) text_files.insert(file);
    return file;
}
static FILE *own__wfreopen(const WCHAR *path, const WCHAR *mode, FILE *file) { return own_freopen(path ? narrow(path).c_str() : nullptr, narrow(mode).c_str(), file); }
static int own_freopen_s(FILE **out, const char *path, const char *mode, FILE *file) { return (*out = own_freopen(path, mode, file)) ? 0 : *crt_errno64(); }
static FILE *own__fdopen(int number, const char *mode) { return fdopen(number, mode); }
static int own_fclose(FILE *file)
{
    file = host(file);
    text_files.erase(file), crt_closed64(file);
    return file == stdin || file == stdout || file == stderr ? std::fflush(file) : std::fclose(file);
}
static int own__fcloseall() { return 0; }
static FILE *own_tmpfile() { return std::tmpfile(); }
static int own_tmpfile_s(FILE **out) { return (*out = std::tmpfile()) ? 0 : told(-1); }

// -- Reading and writing ------------------------------------------------------------------------------------

static int own_fgetc(FILE *file)
{
    file = host(file);
    const int c = std::fgetc(file);
    if (c != '\r' || !text_files.count(file)) return c;
    const int next = std::fgetc(file);
    if (next == '\n') return next;
    if (next != EOF) std::ungetc(next, file);
    return c;
}
static size_t own_fread(char *out, size_t size, size_t count, FILE *file)
{
    file = host(file);
    if (!size || !count) return 0;
    if (!text_files.count(file)) return std::fread(out, size, count, file);
    size_t n = 0;
    for (int c; n < size * count && (c = own_fgetc(file)) != EOF;) out[n++] = static_cast<char>(c);
    return n / size;
}
static size_t own_fread_s(char *out, size_t room, size_t size, size_t count, FILE *file) { return own_fread(out, size, size ? std::min(count, room / size) : 0, file); }
static size_t write_all(const char *from, size_t size, FILE *file)
{
    if (!text_files.count(file)) return std::fwrite(from, 1, size, file);
    for (size_t i = 0; i < size; ++i) {
        if (from[i] == '\n') std::fputc('\r', file);
        if (std::fputc(static_cast<uint8_t>(from[i]), file) == EOF) return i;
    }
    return size;
}
static size_t own_fwrite(const char *from, size_t size, size_t count, FILE *file) { return size ? write_all(from, size * count, host(file)) / size : 0; }
static int own_fputc(int c, FILE *file)
{
    const auto letter = static_cast<char>(c);
    return write_all(&letter, 1, host(file)) ? c & 255 : EOF;
}
static int own_ungetc(int c, FILE *file) { return std::ungetc(c, host(file)); }
static char *own_fgets(char *out, int room, FILE *file)
{
    int n = 0;
    for (int c; n + 1 < room && (c = own_fgetc(file)) != EOF;) if ((out[n++] = static_cast<char>(c)) == '\n') break;
    return n ? out[n] = 0, out : nullptr;
}
static int own_fputs(const char *text, FILE *file) { return write_all(text, std::strlen(text), host(file)), 0; }
static int own_puts(const char *text) { return std::puts(text); }
static int own_putchar(int c) { return std::putchar(c); }
static int own_getchar() { return std::getchar(); }
static uint16_t own_fgetwc(FILE *file) // text files hold 8-bit text
{
    const int c = own_fgetc(file);
    return c == EOF ? 0xffff : static_cast<uint16_t>(c);
}
static WCHAR *own_fgetws(WCHAR *out, int room, FILE *file)
{
    int n = 0;
    for (int c; n + 1 < room && (c = own_fgetc(file)) != EOF;) if ((out[n++] = static_cast<WCHAR>(c)) == '\n') break;
    return n ? out[n] = 0, out : nullptr;
}
static int own_fputws(const WCHAR *text, FILE *file) { return own_fputs(narrow(text).c_str(), file); }
static int own_fflush(FILE *file) { return std::fflush(file ? host(file) : nullptr); }
static int own_fseek(FILE *file, int to, int from) { return told(fseeko(host(file), to, from)); }
static int own__fseeki64(FILE *file, int64_t to, int from) { return told(fseeko(host(file), to, from)); }
static int own_ftell(FILE *file) { return static_cast<int>(ftello(host(file))); }
static int64_t own__ftelli64(FILE *file) { return ftello(host(file)); }
static void own_rewind(FILE *file) { std::rewind(host(file)); }
static int own_fgetpos(FILE *file, int64_t *place) { return (*place = ftello(host(file))) < 0 ? told(-1) : 0; }
static int own_fsetpos(FILE *file, const int64_t *place) { return told(fseeko(host(file), *place, SEEK_SET)); }
static int own_feof(FILE *file) { return std::feof(host(file)); }
static int own_ferror(FILE *file) { return std::ferror(host(file)); }
static void own_clearerr(FILE *file) { std::clearerr(host(file)); }
static int own_setvbuf(FILE *file, char *, int how, size_t size) { return std::setvbuf(host(file), nullptr, how == 0x40 ? _IOLBF : how == 4 ? _IONBF : _IOFBF, size); }
static void own_setbuf(FILE *, char *) {}
static int own__fileno(FILE *file) { return fileno(host(file)); }

static int put_text(FILE *file, const std::string &text) { return write_all(text.data(), text.size(), host(file)) == text.size() ? static_cast<int>(text.size()) : -1; }
static int put_text(FILE *file, const std::u16string &text) { return put_text(file, to_narrow64(reinterpret_cast<const WCHAR *>(text.data()), text.size())); }
template <class T> static int print(uint64_t options, FILE *file, const T *format, void *, const uint64_t *rest) { return put_text(file, format64(format, rest, options)); }
template <class T> static int vfprintf_old(FILE *file, const T *format, const uint64_t *rest) { return put_text(file, format64(format, rest, FORMAT_OLD)); }
template <class T> static int vprintf_old(const T *format, const uint64_t *rest) { return vfprintf_old(stdout, format, rest); }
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
static int scan(FILE *file, const char *format, const uint64_t *rest, bool sizes) // looks ahead, and goes back to what it did not need
{
    file = host(file);
    const off_t start = ftello(file);
    if (start < 0) return -1;
    std::string ahead(0x10000, 0);
    ahead.resize(std::fread(ahead.data(), 1, ahead.size(), file));
    size_t used = 0;
    const int found = scan64(ahead.data(), ahead.size(), format, rest, sizes, false, &used);
    fseeko(file, start + static_cast<off_t>(used), SEEK_SET);
    if (used == ahead.size()) std::ungetc(std::fgetc(file), file); // so that feof knows
    return found;
}
static int own___stdio_common_vfscanf(uint64_t options, FILE *file, const char *format, void *, const uint64_t *rest) { return scan(file, format, rest, options & 1); }
template <bool Sizes> static void raw_fscanf(Cpu64 *c)
{
    auto rest = reinterpret_cast<const uint64_t *>(rest64(c, 2));
    finish64(c, static_cast<uint32_t>(scan(reinterpret_cast<FILE *>(c->rcx), reinterpret_cast<const char *>(c->rdx), rest, Sizes)));
}

// -- Files by number ------------------------------------------------------------------------------------------------

static int open_number(const char *path, int how, int mode)
{
    int flags = (how & 3) == 0 ? O_RDONLY : (how & 3) == 1 ? O_WRONLY : O_RDWR;
    for (auto [theirs, ours] : {std::pair{8, O_APPEND}, {0x100, O_CREAT}, {0x200, O_TRUNC}, {0x400, O_EXCL}}) if (how & theirs) flags |= ours;
    return told(rr95_posix_open(path, flags, mode & 0x80 ? 0644 : 0444));
}
static int own__open(const char *path, int how, int mode) { return open_number(path, how, how & 0x100 ? mode : 0x80); }
static int own__wopen(const WCHAR *path, int how, int mode) { return own__open(narrow(path).c_str(), how, mode); }
static int own__sopen(const char *path, int how, int, int mode) { return own__open(path, how, mode); }
static int own__wsopen(const WCHAR *path, int how, int, int mode) { return own__wopen(path, how, mode); }
static int own__sopen_s(int *out, const char *path, int how, int, int mode) { return (*out = own__open(path, how, mode)) < 0 ? *crt_errno64() : 0; }
static int own__wsopen_s(int *out, const WCHAR *path, int how, int share, int mode) { return own__sopen_s(out, narrow(path).c_str(), how, share, mode); }

// A number for a handle of Windows, which closing the number closes too.
extern "C" int rr95_file_descriptor(HANDLE handle);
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
    return found != handles.end() ? found->second : (errno = EBADF, told(-1), INVALID_HANDLE_VALUE);
}
static int own__close(int file)
{
    if (auto found = handles.find(file); found != handles.end()) return CloseHandle(found->second), handles.erase(found), 0;
    return told(close(file));
}
static int own__read(int file, void *out, unsigned size) { return told(static_cast<int>(read(file, out, size))); }
static int own__write(int file, const void *from, unsigned size) { return told(static_cast<int>(write(file, from, size))); }
static int64_t own__lseeki64(int file, int64_t to, int from) { return lseek(file, to, from); }
static int own__lseek(int file, int to, int from) { return static_cast<int>(lseek(file, to, from)); }
static int64_t own__telli64(int file) { return lseek(file, 0, SEEK_CUR); }
static int64_t own__filelengthi64(int file)
{
    struct stat s;
    return fstat(file, &s) ? told(-1) : s.st_size;
}
static int own__filelength(int file) { return static_cast<int>(own__filelengthi64(file)); }
static int own__eof(int file) { return own__telli64(file) >= own__filelengthi64(file); }
static int own__commit(int file) { return told(fsync(file)); }
static int own__chsize_s(int file, int64_t size) { return ftruncate(file, size) ? told(-1), *crt_errno64() : 0; }
static int own__chsize(int file, int size) { return told(ftruncate(file, size)); }
static int own__setmode(int, int mode) { return mode; }
static int own__isatty(int) { return 0; }
static int own__umask(int) { return 0; }
static int own__kbhit() { return 0; } // no console
static int own__pipe(int *both, unsigned, int) { return told(pipe(both)); }
static int own__dup(int file) { return told(dup(file)); }
static int own__dup2(int from, int to) { return told(dup2(from, to)) < 0 ? -1 : 0; }

// -- Names and folders --------------------------------------------------------------------------------------------------

static int own__access(const char *path, int how) { return told(rr95_posix_access(path, how & 6)); }
static int own__waccess(const WCHAR *path, int how) { return own__access(narrow(path).c_str(), how); }
static int own__access_s(const char *path, int how) { return own__access(path, how) ? *crt_errno64() : 0; }
static int own__waccess_s(const WCHAR *path, int how) { return own__access_s(narrow(path).c_str(), how); }
static int own_remove(const char *path) { return DeleteFileA(path) ? 0 : (errno = ENOENT, told(-1)); }
static int own__wremove(const WCHAR *path) { return own_remove(narrow(path).c_str()); }
static int own_rename(const char *from, const char *to) { return told(rr95_posix_rename(from, to)); }
static int own__wrename(const WCHAR *from, const WCHAR *to) { return own_rename(narrow(from).c_str(), narrow(to).c_str()); }
static int own__mkdir(const char *path) { return told(rr95_posix_mkdir(path, 0755)); }
static int own__wmkdir(const WCHAR *path) { return own__mkdir(narrow(path).c_str()); }
static int own__rmdir(const char *path) { return told(rr95_posix_rmdir(path)); }
static int own__wrmdir(const WCHAR *path) { return own__rmdir(narrow(path).c_str()); }
static int own__chmod(const char *path, int) { return own__access(path, 0); }
static int own__wchmod(const WCHAR *path, int) { return own__access(narrow(path).c_str(), 0); }
static int own__chdir(const char *path) { return SetCurrentDirectoryA(path) ? 0 : (errno = ENOENT, told(-1)); }
static int own__wchdir(const WCHAR *path) { return own__chdir(narrow(path).c_str()); }
static int own__getdrive() { return 3; }
static char *own__getcwd(char *out, int room)
{
    char path[MAX_PATH] = "";
    const DWORD size = GetCurrentDirectoryA(sizeof path, path);
    if (!out) return strdup(path);
    return static_cast<int>(size) < room ? std::strcpy(out, path) : (*crt_errno64() = ERANGE, nullptr);
}
static WCHAR *own__wgetcwd(WCHAR *out, int room)
{
    char path[MAX_PATH] = "";
    const DWORD size = GetCurrentDirectoryA(sizeof path, path);
    const std::u16string wide = to_wide64(path, size);
    if (!out) return copy_text64(wide);
    if (static_cast<int>(size) >= room) return *crt_errno64() = ERANGE, nullptr;
    std::memcpy(out, wide.c_str(), (wide.size() + 1) * 2);
    return out;
}
static char *own__fullpath(char *out, const char *path, size_t room)
{
    char all[MAX_PATH * 2], *name;
    const DWORD size = GetFullPathNameA(path, sizeof all, all, &name);
    if (!size || size >= sizeof all) return nullptr;
    if (!out) return strdup(all);
    return size < room ? std::strcpy(out, all) : (*crt_errno64() = ERANGE, nullptr);
}
static WCHAR *own__wfullpath(WCHAR *out, const WCHAR *path, size_t room)
{
    char *all = own__fullpath(nullptr, narrow(path).c_str(), 0);
    if (!all) return nullptr;
    const std::u16string wide = to_wide64(all, std::strlen(all));
    std::free(all);
    if (!out) return copy_text64(wide);
    if (wide.size() >= room) return *crt_errno64() = ERANGE, nullptr;
    std::memcpy(out, wide.c_str(), (wide.size() + 1) * 2);
    return out;
}

// The parts of a path: drive, folder with its last slash, name, and ending with its dot.
template <class T> static int split(const T *path, T *drive, size_t drive_room, T *folder, size_t folder_room, T *name, size_t name_room, T *ending, size_t ending_room)
{
    const T *start = path[0] && path[1] == ':' ? path + 2 : path, *file = start, *end = start;
    for (; *end; ++end) if (*end == '\\' || *end == '/') file = end + 1;
    const T *dot = end;
    for (const T *p = file; *p; ++p) if (*p == '.') dot = p;
    int wrong = 0;
    auto give = [&](T *out, size_t room, const T *from, const T *to) {
        const auto n = static_cast<size_t>(to - from);
        if (!out) return;
        if (n >= room) { wrong = ERANGE; if (room) out[0] = 0; return; }
        std::memcpy(static_cast<void *>(out), from, n * sizeof(T)), out[n] = 0;
    };
    give(drive, drive_room, path, start), give(folder, folder_room, start, file), give(name, name_room, file, dot), give(ending, ending_room, dot, end);
    return wrong;
}
template <class T> static void split_old(const T *path, T *drive, T *folder, T *name, T *ending) { split<T>(path, drive, 3, folder, 256, name, 256, ending, 256); }
template <class T> static int make_path(T *out, size_t room, const T *drive, const T *folder, const T *name, const T *ending)
{
    std::basic_string<std::conditional_t<sizeof(T) == 1, char, char16_t>> all;
    auto add = [&](const T *text) { for (; *text; ++text) all += static_cast<typename decltype(all)::value_type>(*text); };
    if (drive && *drive) all += static_cast<typename decltype(all)::value_type>(*drive), all += ':';
    if (folder && *folder) {
        add(folder);
        if (all.back() != '\\' && all.back() != '/') all += '\\';
    }
    if (name) add(name);
    if (ending && *ending) {
        if (*ending != '.') all += '.';
        add(ending);
    }
    if (all.size() >= room) return out[0] = 0, ERANGE;
    std::memcpy(static_cast<void *>(out), all.c_str(), (all.size() + 1) * sizeof(T));
    return 0;
}
template <class T> static void make_path_old(T *out, const T *drive, const T *folder, const T *name, const T *ending) { make_path(out, 260, drive, folder, name, ending); }

// _stat64 and _stat64i32 differ in the size's bits, and so in where the times are.
struct Stat64 { uint32_t drive; uint16_t number, mode; int16_t links, user, group; uint32_t device; int64_t size, read, written, made; };
struct Stat32 { uint32_t drive; uint16_t number, mode; int16_t links, user, group; uint32_t device; int32_t size; int64_t read, written, made; };
static_assert(sizeof(Stat64) == 56 && sizeof(Stat32) == 48);
template <class S> static int describe(const struct stat &s, S *out)
{
    *out = {};
    out->drive = out->device = 2, out->links = 1;
    out->mode = static_cast<uint16_t>((S_ISDIR(s.st_mode) ? 0x4000 | 0111 : 0x8000) | 0444 | (s.st_mode & 0200 ? 0222 : 0));
    out->size = static_cast<decltype(out->size)>(S_ISDIR(s.st_mode) ? 0 : s.st_size);
    out->read = s.st_atime, out->written = s.st_mtime, out->made = s.st_birthtimespec.tv_sec;
    return 0;
}
template <class S> static int stat_of(const char *path, S *out)
{
    struct stat s;
    return rr95_posix_stat(path, &s) ? told(-1) : describe(s, out);
}
template <class S> static int wide_stat_of(const WCHAR *path, S *out) { return stat_of(narrow(path).c_str(), out); }
template <class S> static int stat_number(int file, S *out)
{
    struct stat s;
    return fstat(file, &s) ? told(-1) : describe(s, out);
}

template <class T, class Size> struct Found { uint32_t attributes; int64_t made, read, written; Size size; T name[260]; };
static_assert(sizeof(Found<char, int64_t>) == 304 && sizeof(Found<char, int32_t>) == 296);
static int64_t seconds(FILETIME t) { return static_cast<int64_t>((static_cast<uint64_t>(t.dwHighDateTime) << 32 | t.dwLowDateTime) / 10000000) - 11644473600ll; }
template <class T, class Size> static void give_found(const WIN32_FIND_DATAA &from, Found<T, Size> *out)
{
    out->attributes = from.dwFileAttributes & ~static_cast<DWORD>(FILE_ATTRIBUTE_NORMAL);
    out->made = seconds(from.ftCreationTime), out->read = seconds(from.ftLastAccessTime), out->written = seconds(from.ftLastWriteTime);
    out->size = static_cast<Size>(static_cast<int64_t>(from.nFileSizeHigh) << 32 | from.nFileSizeLow);
    int i = 0;
    for (; from.cFileName[i]; ++i) out->name[i] = static_cast<T>(static_cast<uint8_t>(from.cFileName[i]));
    out->name[i] = 0;
}
template <class T, class Size> static intptr_t find_first(const T *pattern, Found<T, Size> *out)
{
    WIN32_FIND_DATAA data;
    HANDLE search;
    if constexpr (sizeof(T) == 1) search = FindFirstFileA(pattern, &data);
    else search = FindFirstFileA(narrow(pattern).c_str(), &data);
    if (search == INVALID_HANDLE_VALUE) return *crt_errno64() = ENOENT, -1;
    return give_found(data, out), reinterpret_cast<intptr_t>(search);
}
template <class T, class Size> static int find_next(intptr_t search, Found<T, Size> *out)
{
    WIN32_FIND_DATAA data;
    if (!FindNextFileA(reinterpret_cast<HANDLE>(search), &data)) return *crt_errno64() = ENOENT, -1;
    return give_found(data, out), 0;
}
static int own__findclose(intptr_t search) { return FindClose(reinterpret_cast<HANDLE>(search)) ? 0 : -1; }

// -- Time --------------------------------------------------------------------------------------------------------------------

struct Tm { int second, minute, hour, day, month, year, weekday, yearday, summer; };
static Tm *give_time(const struct tm &t, Tm *out) { return *out = {t.tm_sec, t.tm_min, t.tm_hour, t.tm_mday, t.tm_mon, t.tm_year, t.tm_wday, t.tm_yday, t.tm_isdst}, out; }
static struct tm take_time(const Tm *t)
{
    struct tm out = {};
    out.tm_sec = t->second, out.tm_min = t->minute, out.tm_hour = t->hour, out.tm_mday = t->day, out.tm_mon = t->month, out.tm_year = t->year;
    out.tm_wday = t->weekday, out.tm_yday = t->yearday, out.tm_isdst = t->summer;
    return out;
}
static thread_local Tm last_time;
static int64_t own__time64(int64_t *out)
{
    FILETIME now; // the kit's clock, which a test can stop
    GetSystemTimeAsFileTime(&now);
    const int64_t value = seconds(now);
    return out ? *out = value : value;
}
static int own__localtime64_s(Tm *out, const int64_t *time)
{
    struct tm t;
    const time_t value = *time;
    return localtime_r(&value, &t) ? give_time(t, out), 0 : EINVAL;
}
static int own__gmtime64_s(Tm *out, const int64_t *time)
{
    struct tm t;
    const time_t value = *time;
    return gmtime_r(&value, &t) ? give_time(t, out), 0 : EINVAL;
}
static Tm *own__localtime64(const int64_t *time) { return own__localtime64_s(&last_time, time) ? nullptr : &last_time; }
static Tm *own__gmtime64(const int64_t *time) { return own__gmtime64_s(&last_time, time) ? nullptr : &last_time; }
static int64_t own__mktime64(Tm *time)
{
    struct tm t = take_time(time);
    const time_t value = mktime(&t);
    return give_time(t, time), value;
}
static int64_t own__mkgmtime64(Tm *time)
{
    struct tm t = take_time(time);
    const time_t value = timegm(&t);
    return give_time(t, time), value;
}
static double own__difftime64(int64_t a, int64_t b) { return static_cast<double>(a - b); }
static size_t own_strftime(char *out, size_t room, const char *format, const Tm *time)
{
    const struct tm t = take_time(time);
    return std::strftime(out, room, format, &t);
}
static size_t own_wcsftime(WCHAR *out, size_t room, const WCHAR *format, const Tm *time)
{
    std::string text(room * 2 + 1, 0);
    text.resize(own_strftime(text.data(), text.size(), narrow(format).c_str(), time));
    const std::u16string wide = to_wide64(text.data(), text.size());
    if (wide.size() >= room) return 0;
    std::memcpy(out, wide.c_str(), (wide.size() + 1) * 2);
    return wide.size();
}
static char *own_asctime(const Tm *time)
{
    static thread_local char text[26];
    const struct tm t = take_time(time);
    std::strftime(text, sizeof text, "%a %b %d %H:%M:%S %Y\n", &t);
    return text;
}
static int own_asctime_s(char *out, size_t room, const Tm *time) { return room < 26 ? ERANGE : (std::strcpy(out, own_asctime(time)), 0); }
static char *own__ctime64(const int64_t *time) { return own_asctime(own__localtime64(time)); }
static int own__ctime64_s(char *out, size_t room, const int64_t *time) { return own_asctime_s(out, room, own__localtime64(time)); }
static int own_clock() { return static_cast<int>(GetTickCount()); }
struct TimeB { int64_t time; uint16_t milliseconds; int16_t zone, summer; };
static void own__ftime64(TimeB *out)
{
    FILETIME now;
    GetSystemTimeAsFileTime(&now);
    const uint64_t value = static_cast<uint64_t>(now.dwHighDateTime) << 32 | now.dwLowDateTime;
    *out = {own__time64(nullptr), static_cast<uint16_t>(value / 10000 % 1000), 0, 0};
}
static int own__ftime64_s(TimeB *out) { return own__ftime64(out), 0; }
static void own__tzset() { tzset(); }
struct Moments { int64_t used, changed; };
static int own__utime64(const char *path, const Moments *times)
{
    const int64_t now = own__time64(nullptr);
    HANDLE file = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return errno = ENOENT, told(-1);
    auto as_file_time = [](int64_t seconds) {
        const int64_t value = (seconds + 11644473600ll) * 10000000;
        return FILETIME{static_cast<DWORD>(value), static_cast<DWORD>(value >> 32)};
    };
    const FILETIME used = as_file_time(times ? times->used : now), changed = as_file_time(times ? times->changed : now);
    const BOOL done = SetFileTime(file, nullptr, &used, &changed);
    CloseHandle(file);
    return done ? 0 : (errno = EACCES, told(-1));
}
static int own__wutime64(const WCHAR *path, const Moments *times) { return own__utime64(narrow(path).c_str(), times); }
static int *own___timezone() { static int zone; return tzset(), zone = static_cast<int>(timezone), &zone; }
static int *own___daylight() { static int summer; return tzset(), summer = daylight, &summer; }
static char **own___tzname() { return tzset(), tzname; }
static int own__get_timezone(int *out) { return tzset(), *out = static_cast<int>(timezone), 0; }

static size_t strftime_with(char *out, size_t room, const char *format, const Tm *time, void *) { return own_strftime(out, room, format, time); }
static size_t wcsftime_with(WCHAR *out, size_t room, const WCHAR *format, const Tm *time, void *) { return own_wcsftime(out, room, format, time); }
static void own_perror(const char *what) { put_text(stderr, (what && *what ? std::string(what) + ": " : std::string()) + std::strerror(*crt_errno64()) + "\n"); }
static uint16_t own_fputwc(uint16_t c, FILE *file)
{
    const WCHAR text[] = {c, 0};
    return own_fputws(text, file) < 0 ? 0xffff : c;
}
static uint16_t own_putwchar(uint16_t c) { return own_fputwc(c, stdout); }
static uint16_t own_ungetwc(uint16_t c, FILE *file) { return c == 0xffff || own_ungetc(narrow(std::array<WCHAR, 2>{c, 0}.data())[0] & 0xff, file) < 0 ? 0xffff : c; }
static void own__lock_file(FILE *) {} // one thread at a time
static unsigned own__getdrives() { return GetLogicalDrives(); }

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
    OWN64(_getcwd), OWN64(_wgetcwd), OWN64(_fullpath), OWN64(_wfullpath), BOTH64("_splitpath", "_wsplitpath", split_old), BOTH64("_splitpath_s", "_wsplitpath_s", split),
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
    FORM64("_fread_nolock", own_fread), FORM64("_fwrite_nolock", own_fwrite), FORM64("_fgetc_nolock", own_fgetc), FORM64("_fflush_nolock", own_fflush), {nullptr, nullptr, nullptr},
};
