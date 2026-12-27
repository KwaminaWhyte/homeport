// The Microsoft C runtime calls old game DLLs import directly (cdecl, so the program pops the arguments).
#include "bridge.h"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <map>
#include <string>
#include <vector>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

extern "C" {
FILE *rr95_posix_fopen(const char *path, const char *mode);
int rr95_posix_open(const char *path, int flags, ...);
int rr95_posix_unlink(const char *path);
char *rr95_posix_getcwd(char *buffer, size_t size);
int rr95_posix_stat(const char *path, struct stat *out);
int rr95_rand(void);
}

struct GuestFindData {
    uint32_t attrib, time_create, time_access, time_write, size;
    char name[260];
};
static_assert(sizeof(GuestFindData) == 280, "guest _finddata_t layout");

namespace {

uint32_t data_symbol(const char *name) { return guest_data_symbol(name); }

void cdecl_int(Cpu *c, uint32_t value)
{
    c->eax = value;
    c->esp += 4;
}
void cdecl_long_long(Cpu *c, uint64_t value)
{
    c->eax = (uint32_t)value;
    c->edx = (uint32_t)(value >> 32);
    c->esp += 4;
}
void cdecl_double(Cpu *c, double value)
{
    c->top = (c->top - 1) & 7;
    c->st[c->top] = value;
    c->esp += 4;
}
void set_guest_errno(int error)
{
    uint32_t where = data_symbol("_errno");
    if (where) M32(where) = (uint32_t)error;
}
const char *guest_string(uint32_t address) { return address ? pointer<char>(address) : "(null)"; }

struct Files {
    std::map<uint32_t, FILE *> open;
    uint32_t next = 0x61000000;
    std::map<uint32_t, uint32_t> env;
} files;

FILE *host_file(uint32_t handle)
{
    if (handle >= 0x6ff00000u && handle < 0x6ff00060u) {
        unsigned index = (handle - 0x6ff00000u) / 0x20u;
        return index == 0 ? stdin : index == 1 ? stdout : stderr;
    }
    auto found = files.open.find(handle);
    return found == files.open.end() ? nullptr : found->second;
}
uint32_t guest_handle(FILE *file)
{
    if (!file) return 0;
    uint32_t handle = files.next;
    files.next += 0x10;
    files.open[handle] = file;
    return handle;
}

// sprintf and fprintf: the program's variadic arguments are on the guest stack, or in a guest va_list.
void format_into(std::string &out, Cpu *c, uint32_t format, uint32_t args, bool va)
{
    uint32_t at = args;
    auto next32 = [&]() -> uint32_t {
        if (!at) return 0;
        uint32_t v = va ? M32(at) : M32(at), step = 4;
        at += step;
        return v;
    };
    auto next64 = [&]() -> uint64_t {
        if (!at) return 0;
        uint64_t v;
        memcpy(&v, &M8(at), 8);
        at += 8;
        return v;
    };
    auto next_double = [&]() -> double {
        if (!at) return 0;
        double v;
        memcpy(&v, &M8(at), 8);
        at += 8;
        return v;
    };
    const char *f = format ? pointer<const char>(format) : "";
    for (; *f; ++f) {
        if (*f != '%') { out += *f; continue; }
        std::string spec = "%";
        for (++f; *f && std::strchr("-#0 +123456789.*", *f); ++f) spec += *f;
        bool half = false, longlong = false, wide = false;
        while (*f == 'h' || *f == 'l' || *f == 'L' || *f == 'I' || *f == 'w') {
            if (*f == 'h') half = true;
            else if (*f == 'l') { if (f[1] == 'l') { longlong = true; ++f; } }
            else if (*f == 'I') { if (f[1] == '6' && f[2] == '4') { longlong = true; f += 2; } }
            else if (*f == 'L' || *f == 'w') wide = true;
            ++f;
        }
        if (!*f) break;
        char conv = *f;
        if (conv == '%') { out += '%'; continue; }
        char text[2048];
        spec += conv;
        if (conv == 's') {
            uint32_t p = next32();
            if (wide) {
                std::string narrow;
                if (p) for (const uint16_t *w = pointer<const uint16_t>(p); *w; ++w) narrow += *w < 256 ? (char)*w : '?';
                std::snprintf(text, sizeof text, spec.c_str(), narrow.c_str());
            } else std::snprintf(text, sizeof text, spec.c_str(), guest_string(p));
        } else if (conv == 'd' || conv == 'i') {
            if (longlong) { std::string fs = spec; fs.insert(fs.size() - 1, "ll"); std::snprintf(text, sizeof text, fs.c_str(), (long long)next64()); }
            else { uint32_t v = next32(); std::snprintf(text, sizeof text, spec.c_str(), half ? (int)(int16_t)v : (int)(int32_t)v); }
        } else if (std::strchr("uxXo", conv)) {
            if (longlong) { std::string fs = spec; fs.insert(fs.size() - 1, "ll"); std::snprintf(text, sizeof text, fs.c_str(), (unsigned long long)next64()); }
            else { uint32_t v = next32(); std::snprintf(text, sizeof text, spec.c_str(), half ? (unsigned)(uint16_t)v : (unsigned)v); }
        } else if (conv == 'c') { uint32_t v = next32(); std::snprintf(text, sizeof text, spec.c_str(), (int)v); }
        else if (conv == 'p') { std::snprintf(text, sizeof text, "0x%08x", next32()); }
        else if (conv == 'n') { uint32_t p = next32(); if (p) M32(p) = (uint32_t)out.size(); continue; }
        else if (std::strchr("fFeEgGaA", conv)) {
            double v = next_double();
            std::snprintf(text, sizeof text, spec.c_str(), v);
        } else guest_stop("sprintf/fprintf format \"%s\"", spec.c_str());
        out += text;
    }
    (void)next32;
}

void bridge_malloc(Cpu *c) { cdecl_int(c, guest_alloc(argument(c, 0))); }
void bridge_calloc(Cpu *c)
{
    uint64_t total = (uint64_t)argument(c, 0) * argument(c, 1);
    if (total > 0x7fffffffu) return set_guest_errno(ENOMEM), cdecl_int(c, 0);
    uint32_t p = guest_alloc((uint32_t)total);
    if (p) memset(&M8(p), 0, (size_t)total);
    cdecl_int(c, p);
}
void bridge_realloc(Cpu *c)
{
    uint32_t old = argument(c, 0), size = argument(c, 1);
    if (!old) return bridge_malloc(c);
    if (!size) { guest_free(old); return cdecl_int(c, 0); }
    uint32_t fresh = guest_alloc(size);
    if (!fresh) return set_guest_errno(ENOMEM), cdecl_int(c, 0);
    uint32_t had = guest_size(old);
    if (had > size) had = size;
    memcpy(&M8(fresh), &M8(old), had);
    guest_free(old);
    cdecl_int(c, fresh);
}
void bridge_free(Cpu *c) { if (argument(c, 0)) guest_free(argument(c, 0)); cdecl_int(c, 0); }

void bridge_memmove(Cpu *c)
{
    uint32_t to = argument(c, 0), from = argument(c, 1), count = argument(c, 2);
    if (count) memmove(&M8(to), &M8(from), count);
    cdecl_int(c, to);
}
void bridge_memset(Cpu *c)
{
    uint32_t to = argument(c, 0), value = argument(c, 1), count = argument(c, 2);
    if (count) memset(&M8(to), (int)value, count);
    cdecl_int(c, to);
}
void bridge_strpbrk_fixed(Cpu *c)
{
    const char *text = pointer<const char>(argument(c, 0)), *set = pointer<const char>(argument(c, 1));
    const char *found = std::strpbrk(text, set);
    cdecl_int(c, found ? guest_address(found) : 0);
}
void bridge__stricmp(Cpu *c)
{
    const char *a = pointer<const char>(argument(c, 0)), *b = pointer<const char>(argument(c, 1));
    cdecl_int(c, (uint32_t)(int32_t)strcasecmp(a, b));
}
void bridge__strdup(Cpu *c)
{
    const char *text = pointer<const char>(argument(c, 0));
    size_t size = strlen(text) + 1;
    uint32_t p = guest_alloc((uint32_t)size);
    if (p) memcpy(&M8(p), text, size);
    cdecl_int(c, p);
}
void bridge_rand(Cpu *c) { cdecl_int(c, (uint32_t)rr95_rand()); }
void bridge_clock(Cpu *c) { cdecl_int(c, (uint32_t)clock()); }
void bridge_exit(Cpu *c) { std::exit((int)argument(c, 0)); }
void bridge_abort(Cpu *c) { (void)c; std::abort(); }
void bridge_getenv(Cpu *c)
{
    const char *name = pointer<const char>(argument(c, 0));
    const char *value = std::getenv(name);
    if (!value) return cdecl_int(c, 0);
    auto found = files.env.find((uint32_t)0); // not keyed by name; find by stored name in map is enough for few calls
    (void)found;
    std::string key = name;
    auto cached = files.env.find((uint32_t)std::hash<std::string>{}(key) & 0x7fffffffu);
    if (cached == files.env.end()) {
        uint32_t p = guest_alloc((uint32_t)strlen(value) + 1);
        memcpy(&M8(p), value, strlen(value) + 1);
        files.env[(uint32_t)std::hash<std::string>{}(key) & 0x7fffffffu] = p;
        cdecl_int(c, p);
    } else cdecl_int(c, cached->second);
}
void bridge_strtol(Cpu *c)
{
    char *end = nullptr;
    long v = std::strtol(pointer<const char>(argument(c, 0)), &end, (int)argument(c, 2));
    if (argument(c, 1)) M32(argument(c, 1)) = end ? guest_address(end) : 0;
    cdecl_int(c, (uint32_t)v);
}
void bridge_strtod(Cpu *c)
{
    char *end = nullptr;
    double v = std::strtod(pointer<const char>(argument(c, 0)), &end);
    if (argument(c, 1)) M32(argument(c, 1)) = end ? guest_address(end) : 0;
    cdecl_double(c, v);
}
void bridge_atof(Cpu *c) { cdecl_double(c, std::atof(pointer<const char>(argument(c, 0)))); }
void bridge_strerror(Cpu *c)
{
    const char *text = std::strerror((int)argument(c, 0));
    uint32_t p = data_symbol("_strerror_buf");
    if (!p) p = guest_alloc(256);
    if (p) { strncpy(pointer<char>(p), text ? text : "", 255); pointer<char>(p)[255] = 0; }
    cdecl_int(c, p);
}
void bridge__errno(Cpu *c) { cdecl_int(c, data_symbol("_errno")); }

// Files.
void bridge_fopen(Cpu *c)
{
    FILE *f = rr95_posix_fopen(pointer<const char>(argument(c, 0)), pointer<const char>(argument(c, 1)));
    if (!f) set_guest_errno(errno);
    cdecl_int(c, guest_handle(f));
}
void bridge__fdopen(Cpu *c)
{
    FILE *f = fdopen((int)argument(c, 0), pointer<const char>(argument(c, 1)));
    if (!f) set_guest_errno(errno);
    cdecl_int(c, guest_handle(f));
}
void bridge_fclose(Cpu *c)
{
    uint32_t h = argument(c, 0);
    if (h >= 0x6ff00000u && h < 0x6ff00060u) return cdecl_int(c, 0);
    FILE *f = host_file(h);
    int result = f ? std::fclose(f) : EOF;
    if (f) files.open.erase(h);
    cdecl_int(c, (uint32_t)result);
}
void bridge_fread(Cpu *c)
{
    uint32_t buf = argument(c, 0), size = argument(c, 1), count = argument(c, 2);
    FILE *f = host_file(argument(c, 3));
    cdecl_int(c, f ? (uint32_t)std::fread(&M8(buf), size, count, f) : 0);
}
void bridge_fwrite(Cpu *c)
{
    uint32_t buf = argument(c, 0), size = argument(c, 1), count = argument(c, 2);
    FILE *f = host_file(argument(c, 3));
    size_t wrote = f ? std::fwrite(&M8(buf), size, count, f) : 0;
    cdecl_int(c, (uint32_t)wrote);
}
void bridge_fseek(Cpu *c)
{
    FILE *f = host_file(argument(c, 0));
    cdecl_int(c, f ? (uint32_t)std::fseek(f, (long)(int32_t)argument(c, 1), (int)argument(c, 2)) : (uint32_t)-1);
}
void bridge_ftell(Cpu *c) { FILE *f = host_file(argument(c, 0)); cdecl_int(c, f ? (uint32_t)std::ftell(f) : (uint32_t)-1); }
void bridge_rewind(Cpu *c) { FILE *f = host_file(argument(c, 0)); if (f) std::rewind(f); cdecl_int(c, 0); }
void bridge_fflush(Cpu *c) { FILE *f = argument(c, 0) ? host_file(argument(c, 0)) : nullptr; cdecl_int(c, (uint32_t)std::fflush(f)); }
void bridge_fputc(Cpu *c)
{
    FILE *f = host_file(argument(c, 1));
    cdecl_int(c, f ? (uint32_t)std::fputc((int)argument(c, 0), f) : (uint32_t)EOF);
}
void bridge_fputs(Cpu *c)
{
    FILE *f = host_file(argument(c, 1));
    cdecl_int(c, f ? (uint32_t)std::fputs(pointer<const char>(argument(c, 0)), f) : (uint32_t)EOF);
}
void bridge_sprintf(Cpu *c)
{
    std::string text;
    format_into(text, c, argument(c, 1), c->esp + 12, false);
    uint32_t out = argument(c, 0);
    memcpy(&M8(out), text.c_str(), text.size() + 1);
    cdecl_int(c, (uint32_t)text.size());
}
void bridge_vsprintf(Cpu *c)
{
    std::string text;
    format_into(text, c, argument(c, 1), argument(c, 2), true);
    uint32_t out = argument(c, 0);
    memcpy(&M8(out), text.c_str(), text.size() + 1);
    cdecl_int(c, (uint32_t)text.size());
}
void bridge_fprintf(Cpu *c)
{
    FILE *f = host_file(argument(c, 0));
    std::string text;
    format_into(text, c, argument(c, 1), c->esp + 12, false);
    if (f) std::fwrite(text.data(), 1, text.size(), f);
    cdecl_int(c, (uint32_t)text.size());
}

// Low-level file calls used by some DLL startup code.
void bridge__open(Cpu *c)
{
    int flags = 0;
    uint32_t f = argument(c, 1);
    if ((f & 3) == 0) flags |= O_RDONLY;
    else if ((f & 3) == 1) flags |= O_WRONLY;
    else flags |= O_RDWR;
    if (f & 0x100) flags |= O_CREAT;
    if (f & 0x200) flags |= O_TRUNC;
    if (f & 0x8) flags |= O_APPEND;
    int fd = rr95_posix_open(pointer<const char>(argument(c, 0)), flags, argument(c, 2) ? (mode_t)argument(c, 2) : 0666);
    if (fd < 0) set_guest_errno(errno);
    cdecl_int(c, (uint32_t)fd);
}
void bridge__close(Cpu *c) { cdecl_int(c, (uint32_t)close((int)argument(c, 0))); }
void bridge__read(Cpu *c) { cdecl_int(c, (uint32_t)read((int)argument(c, 0), &M8(argument(c, 1)), (size_t)argument(c, 2))); }
void bridge__write(Cpu *c) { cdecl_int(c, (uint32_t)write((int)argument(c, 0), &M8(argument(c, 1)), (size_t)argument(c, 2))); }
void bridge__lseek(Cpu *c) { cdecl_int(c, (uint32_t)lseek((int)argument(c, 0), (off_t)(int32_t)argument(c, 1), (int)argument(c, 2))); }
void bridge__dup(Cpu *c) { cdecl_int(c, (uint32_t)dup((int)argument(c, 0))); }
void bridge__unlink(Cpu *c) { cdecl_int(c, (uint32_t)rr95_posix_unlink(pointer<const char>(argument(c, 0)))); }
void bridge__getdrive(Cpu *c) { cdecl_int(c, 3); }
void bridge__getdcwd(Cpu *c)
{
    uint32_t buf = argument(c, 1), size = argument(c, 2);
    char *out = buf ? pointer<char>(buf) : nullptr;
    char path[MAX_PATH];
    if (!rr95_posix_getcwd(path, sizeof path)) path[0] = 0;
    if (out && size) { strncpy(out, path, size - 1); out[size - 1] = 0; }
    cdecl_int(c, buf);
}
void bridge__initterm(Cpu *c)
{
    uint32_t from = argument(c, 0), to = argument(c, 1);
    for (uint32_t at = from; at < to; at += 4) {
        uint32_t fn = M32(at);
        if (fn) guest_callback(fn, nullptr, 0);
    }
    cdecl_int(c, 0);
}
void bridge_qsort(Cpu *c)
{
    uint32_t base = argument(c, 0), count = argument(c, 1), size = argument(c, 2), compare = argument(c, 3);
    if (!count || !size || !compare) return cdecl_int(c, 0);
    std::vector<std::vector<uint8_t>> elements(count);
    for (uint32_t i = 0; i < count; ++i) elements[i].assign(&M8(base + i * size), &M8(base + i * size + size));
    std::vector<uint32_t> order(count);
    for (uint32_t i = 0; i < count; ++i) order[i] = i;
    std::vector<void *> ptrs(count);
    for (uint32_t i = 0; i < count; ++i) ptrs[i] = elements[i].data(); // host pointers cannot be passed to guest compare directly
    // Sort with guest compare on guest copies in a scratch area.
    uint32_t scratch = guest_alloc(size * count);
    for (uint32_t i = 0; i < count; ++i) memcpy(&M8(scratch + i * size), elements[i].data(), size);
    std::stable_sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) {
        uint32_t args[] = {scratch + a * size, scratch + b * size};
        return (int32_t)guest_callback(compare, args, 2) < 0;
    });
    for (uint32_t i = 0; i < count; ++i) memcpy(&M8(base + i * size), &M8(scratch + order[i] * size), size);
    guest_free(scratch);
    cdecl_int(c, 0);
}

void bridge_tmpnam(Cpu *c)
{
    static char name[L_tmpnam];
    char *result = std::tmpnam(name);
    if (!result) return cdecl_int(c, 0);
    uint32_t p = argument(c, 0);
    if (!p) p = guest_alloc((uint32_t)strlen(result) + 1);
    strcpy(pointer<char>(p), result);
    cdecl_int(c, p);
}

struct FindHandles {
    std::map<uint32_t, HANDLE> open;
    uint32_t next = 0x63000000;
} finds;

uint32_t unix_from_filetime(DWORD low, DWORD high)
{
    uint64_t value = ((uint64_t)high << 32) | low;
    if (!value) return 0;
    int64_t unix = (int64_t)(value / 10000000ull) - 11644473600ll;
    return unix < 0 ? 0 : (uint32_t)unix;
}
void copy_find_data(const WIN32_FIND_DATAA &found, uint32_t at)
{
    GuestFindData *g = pointer<GuestFindData>(at);
    if (!g) return;
    g->attrib = found.dwFileAttributes == FILE_ATTRIBUTE_NORMAL ? 0 : found.dwFileAttributes;
    g->time_create = unix_from_filetime(found.ftCreationTime.dwLowDateTime, found.ftCreationTime.dwHighDateTime);
    g->time_access = unix_from_filetime(found.ftLastAccessTime.dwLowDateTime, found.ftLastAccessTime.dwHighDateTime);
    g->time_write = unix_from_filetime(found.ftLastWriteTime.dwLowDateTime, found.ftLastWriteTime.dwHighDateTime);
    g->size = found.nFileSizeLow;
    strncpy(g->name, found.cFileName, sizeof g->name - 1);
    g->name[sizeof g->name - 1] = 0;
}
void bridge__findfirst(Cpu *c)
{
    WIN32_FIND_DATAA found;
    const char *pattern = pointer<const char>(argument(c, 0));
    uint32_t at = argument(c, 1);
    HANDLE handle = FindFirstFileA(pattern, &found);
    if (handle == INVALID_HANDLE_VALUE) { set_guest_errno(ENOENT); return cdecl_int(c, (uint32_t)-1); }
    uint32_t number = finds.next;
    finds.next += 0x10;
    finds.open[number] = handle;
    copy_find_data(found, at);
    cdecl_int(c, number);
}
void bridge__findnext(Cpu *c)
{
    auto found = finds.open.find(argument(c, 0));
    WIN32_FIND_DATAA data;
    if (found == finds.open.end() || !FindNextFileA(found->second, &data)) { set_guest_errno(ENOENT); return cdecl_int(c, (uint32_t)-1); }
    copy_find_data(data, argument(c, 1));
    cdecl_int(c, 0);
}
void bridge__findclose(Cpu *c)
{
    auto found = finds.open.find(argument(c, 0));
    int result = -1;
    if (found != finds.open.end()) { result = FindClose(found->second) ? 0 : -1; finds.open.erase(found); }
    cdecl_int(c, (uint32_t)result);
}
void bridge__stat(Cpu *c)
{
    struct stat info;
    if (rr95_posix_stat(pointer<const char>(argument(c, 0)), &info)) return set_guest_errno(ENOENT), cdecl_int(c, (uint32_t)-1);
    uint32_t at = argument(c, 1);
    if (at) {
        // MSVC 6 _stat: dev, ino, mode, nlink, uid, gid, rdev are 16 bit, then size and three times are 32 bit.
        memset(&M8(at), 0, 32);
        M16(at) = (uint16_t)info.st_dev; M16(at + 2) = (uint16_t)info.st_ino; M16(at + 4) = (uint16_t)info.st_mode;
        M16(at + 6) = (uint16_t)info.st_nlink; M16(at + 8) = (uint16_t)info.st_uid; M16(at + 10) = (uint16_t)info.st_gid; M16(at + 12) = (uint16_t)info.st_rdev;
        M32(at + 16) = (uint32_t)info.st_size;
        M32(at + 20) = (uint32_t)info.st_atime; M32(at + 24) = (uint32_t)info.st_mtime; M32(at + 28) = (uint32_t)info.st_ctime;
    }
    cdecl_int(c, 0);
}

// x87 helpers the compiler calls for floating point C library functions.
void bridge__CIacos(Cpu *c) { c->st[c->top & 7] = std::acos(c->st[c->top & 7]); c->esp += 4; }
void bridge__CIpow(Cpu *c)
{
    double y = c->st[c->top & 7], x = c->st[(c->top + 1) & 7];
    c->top = (c->top + 1) & 7;
    c->st[c->top & 7] = std::pow(x, y);
    c->esp += 4;
}
void bridge__CIfmod(Cpu *c)
{
    double y = c->st[c->top & 7], x = c->st[(c->top + 1) & 7];
    c->top = (c->top + 1) & 7;
    c->st[c->top & 7] = std::fmod(x, y);
    c->esp += 4;
}
void bridge__ftol(Cpu *c)
{
    double value = c->st[c->top & 7];
    cdecl_long_long(c, (uint64_t)(int64_t)value);
}

}

BRIDGE_TABLE(guest_bridge_crt) {
    {"malloc", bridge_malloc}, {"calloc", bridge_calloc}, {"realloc", bridge_realloc}, {"free", bridge_free},
    {"memmove", bridge_memmove}, {"memset", bridge_memset}, {"strpbrk", bridge_strpbrk_fixed}, {"_stricmp", bridge__stricmp},
    {"_strdup", bridge__strdup}, {"rand", bridge_rand}, {"clock", bridge_clock}, {"exit", bridge_exit}, {"abort", bridge_abort},
    {"getenv", bridge_getenv}, {"strtol", bridge_strtol}, {"strtod", bridge_strtod}, {"atof", bridge_atof},
    {"strerror", bridge_strerror}, {"_errno", bridge__errno},
    {"fopen", bridge_fopen}, {"_fdopen", bridge__fdopen}, {"fclose", bridge_fclose}, {"fread", bridge_fread},
    {"fwrite", bridge_fwrite}, {"fseek", bridge_fseek}, {"ftell", bridge_ftell}, {"rewind", bridge_rewind},
    {"fflush", bridge_fflush}, {"fputc", bridge_fputc}, {"fputs", bridge_fputs}, {"sprintf", bridge_sprintf},
    {"vsprintf", bridge_vsprintf}, {"fprintf", bridge_fprintf},
    {"_open", bridge__open}, {"_close", bridge__close}, {"_read", bridge__read}, {"_write", bridge__write},
    {"_lseek", bridge__lseek}, {"_dup", bridge__dup}, {"_unlink", bridge__unlink}, {"_getdrive", bridge__getdrive},
    {"_getdcwd", bridge__getdcwd}, {"_initterm", bridge__initterm},
    {"qsort", bridge_qsort}, {"tmpnam", bridge_tmpnam},
    {"_findfirst", bridge__findfirst}, {"_findnext", bridge__findnext}, {"_findclose", bridge__findclose}, {"_stat", bridge__stat},
    {"_CIacos", bridge__CIacos}, {"_CIpow", bridge__CIpow}, {"_CIfmod", bridge__CIfmod}, {"_ftol", bridge__ftol},
    {nullptr, nullptr},
};
