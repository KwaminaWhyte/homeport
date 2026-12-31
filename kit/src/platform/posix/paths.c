#include "internal.h"
#include "places.h"
#include "short_names.h"

#include <SDL3/SDL.h>
#include <dirent.h>
#include <fcntl.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

static const uint16_t cp1252_high[32] = {
    0x20ac, 0x0081, 0x201a, 0x0192, 0x201e, 0x2026, 0x2020, 0x2021, 0x02c6, 0x2030, 0x0160, 0x2039, 0x0152,
    0x008d, 0x017d, 0x008f, 0x0090, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0x02dc, 0x2122,
    0x0161, 0x203a, 0x0153, 0x009d, 0x017e, 0x0178,
};

static bool valid_utf8(const unsigned char *p)
{
    while (*p) {
        if (*p < 0x80) {
            ++p;
            continue;
        }
        int extra = (*p & 0xe0) == 0xc0 ? 1 : (*p & 0xf0) == 0xe0 ? 2 : (*p & 0xf8) == 0xf0 ? 3 : -1;
        if (extra < 0 || (*p & 0xfe) == 0xc0) return false;
        for (int i = 1; i <= extra; ++i) {
            if ((p[i] & 0xc0) != 0x80) return false;
        }
        p += extra + 1;
    }
    return true;
}

static size_t put_utf8(uint32_t code, char *out, size_t used, size_t size)
{
    char buffer[4];
    size_t length;
    if (code < 0x80) {
        buffer[0] = (char)code;
        length = 1;
    } else if (code < 0x800) {
        buffer[0] = (char)(0xc0 | (code >> 6));
        buffer[1] = (char)(0x80 | (code & 0x3f));
        length = 2;
    } else {
        buffer[0] = (char)(0xe0 | (code >> 12));
        buffer[1] = (char)(0x80 | ((code >> 6) & 0x3f));
        buffer[2] = (char)(0x80 | (code & 0x3f));
        length = 3;
    }
    if (used + length >= size) return 0;
    memcpy(out + used, buffer, length);
    return length;
}

/* Without a guess: a name in Shift-JIS or in the Chinese page may well be good UTF-8 too. */
static bool other_page(void) { return kit_own_page() && !kit_utf8_names(0); }

UINT rr95_program_page(void) { return other_page() ? CP_ACP : CP_UTF8; }

bool rr95_native_utf8(const char *text, char *out, size_t size)
{
    if (!text || !size) return false;
    if (other_page()) {
        WCHAR wide[32768];
        return MultiByteToWideChar(CP_ACP, 0, text, -1, wide, 32768) && WideCharToMultiByte(CP_UTF8, 0, wide, -1, out, (int)min(size, 0x7fffffff), NULL, NULL);
    }
    if (valid_utf8((const unsigned char *)text)) {
        size_t length = strlen(text);
        if (length >= size) return false;
        memcpy(out, text, length + 1);
        return true;
    }
    size_t used = 0;
    for (const unsigned char *p = (const unsigned char *)text; *p; ++p) {
        uint32_t code = *p >= 0x80 && *p < 0xa0 ? cp1252_high[*p - 0x80] : *p;
        size_t wrote = put_utf8(code, out, used, size);
        if (!wrote) return false;
        used += wrote;
    }
    out[used] = 0;
    return true;
}

static bool page_text(const char *utf8, char *out, size_t size)
{
    WCHAR wide[32768];
    const int made = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, wide, 32768);
    return made && WideCharToMultiByte(CP_ACP, 0, wide, (int)kit_compose(wide, (size_t)made), out, (int)min(size, 0x7fffffff), NULL, NULL);
}

bool rr95_program_text(const char *utf8, char *out, size_t size)
{
    if (kit_utf8_names(0)) goto keep_utf8;
    if (kit_own_page()) return page_text(utf8, out, size);
    size_t used = 0;
    const unsigned char *p = (const unsigned char *)utf8;
    while (*p) {
        uint32_t code = *p;
        int extra = 0;
        if (code >= 0x80) {
            extra = (code & 0xe0) == 0xc0 ? 1 : (code & 0xf0) == 0xe0 ? 2 : (code & 0xf8) == 0xf0 ? 3 : -1;
            if (extra < 0) goto keep_utf8;
            code &= extra == 1 ? 0x1f : extra == 2 ? 0x0f : 0x07;
            for (int i = 1; i <= extra; ++i) {
                if ((p[i] & 0xc0) != 0x80) goto keep_utf8;
                code = (code << 6) | (p[i] & 0x3f);
            }
        }
        int byte = -1;
        if (code < 0x80 || (code >= 0xa0 && code < 0x100)) byte = (int)code;
        for (int i = 0; byte < 0 && i < 32; ++i) {
            if (cp1252_high[i] == code) byte = 0x80 + i;
        }
        if (byte < 0) goto keep_utf8;
        if (used + 1 >= size) return false;
        out[used++] = (char)byte;
        p += extra + 1;
    }
    out[used] = 0;
    return true;
keep_utf8:
    if (strlen(utf8) >= size) return false;
    memcpy(out, utf8, strlen(utf8) + 1);
    return true;
}

/* A program of another page sees "?" for each letter that its page lacks, and names the folder or the file so. No name on Windows
 * has a "?", so this is the one that looks like it. */
static bool same_entry(const char *entry, const char *name)
{
    if (!kit_own_page()) return !strcasecmp(entry, name);
    if (kit_same_name(entry, name)) return true;
    char seen[1024], utf8[1024];
    WCHAR wide[1024];
    return strchr(name, '?') && page_text(entry, seen, sizeof seen) && MultiByteToWideChar(CP_ACP, 0, seen, -1, wide, 1024) &&
           WideCharToMultiByte(CP_UTF8, 0, wide, -1, utf8, sizeof utf8, NULL, NULL) && kit_same_name(utf8, name);
}

bool rr95_entry_exists(const char *path)
{
    struct stat info;
    return lstat(path, &info) == 0;
}

/* Appends one component, matching an existing entry case-insensitively when the exact
 * name is missing. Returns false only when the result would not fit. */
static bool append_component(char *path, size_t *length, size_t size, const char *component, size_t count,
                             bool *resolving)
{
    if (count == 1 && component[0] == '.') return true;
    bool parent = count == 2 && component[0] == '.' && component[1] == '.';
    if (parent) {
        size_t start = *length;
        while (start && path[start - 1] != '/') --start;
        bool removable = start < *length && strcmp(path + start, "..") != 0;
        if (removable) {
            *length = start > 1 ? start - 1 : start;
            path[*length] = 0;
            return true;
        }
        if (*length == 1 && path[0] == '/') return true;
    }
    size_t base = *length;
    bool root = base == 1 && path[0] == '/';
    size_t needed = base + (root || !base ? 0 : 1) + count;
    if (needed >= size) return false;
    if (base && !root) path[(*length)++] = '/';
    memcpy(path + *length, component, count);
    *length += count;
    path[*length] = 0;
    if (parent || !*resolving || rr95_entry_exists(path)) return true;
    char folder[4096];
    if (!base) {
        strcpy(folder, ".");
    } else if (root) {
        strcpy(folder, "/");
    } else {
        memcpy(folder, path, base);
        folder[base] = 0;
    }
    bool found = false;
    DIR *dir = opendir(folder);
    if (dir) {
        struct dirent *entry;
        while ((entry = readdir(dir))) {
            if (same_entry(entry->d_name, path + *length - count) && *length - count + strlen(entry->d_name) < size) {
                strcpy(path + *length - count, entry->d_name);
                *length = strlen(path);
                found = true;
                break;
            }
        }
        closedir(dir);
    }
    char known[1024];
    if (!found && rr95_long_name(folder, path + *length - count, known, sizeof known) && *length - count + strlen(known) < size) { /* LONGNA~1.TXT */
        strcpy(path + *length - count, known);
        *length = strlen(path);
        found = true;
    }
    if (!found) *resolving = false;
    return true;
}

/* The names of devices, which are no files in any folder. A C library opens the console by them too. */
static bool is_device(const char *text, char *out, size_t size)
{
    static const struct { const char *name, *native; } devices[] = {{"NUL", "/dev/null"}, {"CONIN$", "/dev/fd/0"}, {"CONOUT$", "/dev/fd/1"}};
    if (!strncmp(text, "//./", 4) || !strncmp(text, "//?/", 4)) text += 4;
    const char *last = strrchr(text, '/');
    for (size_t i = 0; i < sizeof devices / sizeof *devices; ++i) {
        if (strcasecmp(i ? text : last ? last + 1 : text, devices[i].name)) continue; /* NUL is in every folder */
        return snprintf(out, size, "%s", devices[i].native), true;
    }
    return false;
}

bool rr95_native_path(const char *path, char *out, size_t size)
{
    char text[4096];
    if (!path || !out || !size || !rr95_native_utf8(path, text, sizeof text)) {
        errno = ENAMETOOLONG;
        return false;
    }
    if (!*text) { /* names nothing on Windows, not the current folder */
        errno = ENOENT;
        return false;
    }
    for (char *p = text; *p; ++p) {
        if (*p == '\\') *p = '/';
    }
    if (is_device(text, out, size)) return true;
    const char *rest = text;
    bool absolute = false, extended = false;
    if (!strncmp(rest, "//?/", 4) || !strncmp(rest, "//./", 4)) rest += 4, extended = true;
    if (((rest[0] >= 'A' && rest[0] <= 'Z') || (rest[0] >= 'a' && rest[0] <= 'z')) && rest[1] == ':') {
        if ((rest[0] | 0x20) != (RR95_DRIVE_LETTER | 0x20)) {
            errno = ENOENT;
            return false;
        }
        rest += 2;
        absolute = true;
    } else if (rest[0] == '/' && rest[1] == '/') {
        errno = ENOENT;
        return false;
    }
    if (rest[0] == '/') absolute = true;
    size_t length = 0;
    out[0] = 0;
    if (absolute) {
        if (size < 2) return false;
        out[0] = '/';
        out[1] = 0;
        length = 1;
    }
    bool resolving = true;
    while (*rest) {
        while (*rest == '/') ++rest;
        if (!*rest) break;
        const char *end = strchr(rest, '/');
        size_t raw = end ? (size_t)(end - rest) : strlen(rest), count = raw;
        if (!extended && !(count == 1 && rest[0] == '.') && !(count == 2 && rest[0] == '.' && rest[1] == '.')) {
            while (count && (rest[count - 1] == ' ' || rest[count - 1] == '.')) --count;
        }
        if (count && !append_component(out, &length, size, rest, count, &resolving)) {
            errno = ENAMETOOLONG;
            return false;
        }
        rest += raw;
    }
    if (!length) {
        if (size < 2) return false;
        strcpy(out, ".");
    }
    return true;
}

bool rr95_native_path_for_create(const char *path, char *out, size_t size)
{
    return rr95_native_path(path, out, size);
}

bool rr95_windows_path(const char *native, char *out, size_t size)
{
    char text[4096];
    if (!native || !rr95_program_text(native, text, sizeof text)) return false;
    size_t length = strlen(text);
    size_t extra = text[0] == '/' ? 2 : 0;
    if (length + extra >= size) return false;
    if (extra) {
        out[0] = RR95_DRIVE_LETTER;
        out[1] = ':';
    }
    for (size_t i = 0; i <= length; ++i) {
        out[extra + i] = text[i] == '/' ? '\\' : text[i];
    }
    return true;
}

#define NATIVE(path, buffer)                                \
    char buffer[4096];                                      \
    if (!rr95_native_path(path, buffer, sizeof buffer)) return

/* The C library opens with both read and write sharing, so only this process's restrictive
 * CreateFile handles can refuse it, as they do on Windows. */
static bool shared(const char *native, unsigned access)
{
    if (rr95_share_permits(native, access, FILE_SHARE_READ | FILE_SHARE_WRITE)) return true;
    errno = EACCES;
    return false;
}

/* Windows will not delete or replace a read-only file, or one open without delete sharing. */
static bool deletable(const char *native)
{
    struct stat info;
    bool read_only = !lstat(native, &info) && !S_ISDIR(info.st_mode) && access(native, W_OK) && errno == EACCES;
    if (!read_only &&
        rr95_share_permits(native, RR95_ACCESS_DELETE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE)) {
        return true;
    }
    errno = EACCES;
    return false;
}

/* The Windows C library cannot open a folder as a file. */
static bool not_folder(const char *native)
{
    struct stat info;
    if (stat(native, &info) || !S_ISDIR(info.st_mode)) return true;
    errno = EACCES;
    return false;
}

static unsigned mode_access(const char *mode)
{
    unsigned access = 0;
    if (strchr(mode, 'r') || strchr(mode, '+')) access |= RR95_ACCESS_READ;
    if (strchr(mode, 'w') || strchr(mode, 'a') || strchr(mode, '+')) access |= RR95_ACCESS_WRITE;
    return access;
}

FILE *rr95_posix_fopen(const char *path, const char *mode)
{
    NATIVE(path, native) NULL;
    char clean[16];
    size_t used = 0;
    for (const char *p = mode; *p && used + 1 < sizeof clean; ++p) {
        if (*p != 't') clean[used++] = *p;
    }
    clean[used] = 0;
    if (!not_folder(native) || !shared(native, mode_access(clean))) return NULL;
    FILE *file = fopen(native, clean);
    if (file && mode_access(clean) & RR95_ACCESS_WRITE) rr95_place_file(native);
    return file;
}

FILE *rr95_posix_freopen(const char *path, const char *mode, FILE *stream)
{
    if (!path) return freopen(NULL, mode, stream);
    NATIVE(path, native) NULL;
    if (!not_folder(native) || !shared(native, mode_access(mode))) return NULL;
    stream = freopen(native, mode, stream);
    if (stream && mode_access(mode) & RR95_ACCESS_WRITE) rr95_place_file(native);
    return stream;
}

int rr95_posix_open(const char *path, int flags, ...)
{
    mode_t mode = 0;
    if (flags & O_CREAT) {
        va_list args;
        va_start(args, flags);
        mode = (mode_t)va_arg(args, int);
        va_end(args);
    }
    NATIVE(path, native) -1;
    int kind = flags & O_ACCMODE;
    unsigned access = kind == O_RDONLY ? RR95_ACCESS_READ : kind == O_WRONLY ? RR95_ACCESS_WRITE
                                                                          : RR95_ACCESS_READ | RR95_ACCESS_WRITE;
    if (flags & O_TRUNC) access |= RR95_ACCESS_WRITE;
    if ((!(flags & O_DIRECTORY) && !not_folder(native)) || !shared(native, access)) return -1;
    const int file = open(native, flags, mode ? mode : 0666);
    if (file >= 0 && access & RR95_ACCESS_WRITE) rr95_place_file(native);
    return file;
}

int rr95_posix_access(const char *path, int mode)
{
    NATIVE(path, native) -1;
    return access(native, mode);
}

int rr95_posix_remove(const char *path)
{
    NATIVE(path, native) -1;
    if (!deletable(native)) return -1;
    return remove(native);
}

int rr95_posix_rename(const char *from, const char *to)
{
    NATIVE(from, native_from) -1;
    NATIVE(to, native_to) -1;
    if (!deletable(native_from) || !deletable(native_to)) return -1;
    if (rename(native_from, native_to)) return -1;
    rr95_place_file(native_to);
    return 0;
}

int rr95_posix_link(const char *from, const char *to)
{
    NATIVE(from, native_from) -1;
    NATIVE(to, native_to) -1;
    return link(native_from, native_to);
}

int rr95_posix_unlink(const char *path)
{
    NATIVE(path, native) -1;
    if (!deletable(native)) return -1;
    return unlink(native);
}

int rr95_posix_rmdir(const char *path)
{
    NATIVE(path, native) -1;
    if (!deletable(native)) return -1;
    return rmdir(native);
}

int rr95_posix_mkdir(const char *path, mode_t mode)
{
    NATIVE(path, native) -1;
    const int result = mkdir(native, mode);
    if (!result || errno == EEXIST) rr95_place_folder(native);
    return result;
}

int rr95_posix_chdir(const char *path)
{
    NATIVE(path, native) -1;
    return chdir(native);
}

char *rr95_posix_getcwd(char *buffer, size_t size)
{
    char native[4096];
    if (!getcwd(native, sizeof native)) return NULL;
    if (!buffer) {
        size = size ? size : 4096;
        buffer = malloc(size);
        if (!buffer) return NULL;
    }
    if (!rr95_windows_path(native, buffer, size)) {
        errno = ERANGE;
        return NULL;
    }
    return buffer;
}

int rr95_posix_stat(const char *path, struct stat *out)
{
    NATIVE(path, native) -1;
    return stat(native, out);
}

SDL_Surface *rr95_posix_SDL_LoadPNG(const char *file);
SDL_Surface *rr95_posix_SDL_LoadPNG(const char *file)
{
    NATIVE(file, native) NULL;
    return SDL_LoadPNG(native);
}

bool rr95_posix_SDL_SavePNG(SDL_Surface *surface, const char *file);
bool rr95_posix_SDL_SavePNG(SDL_Surface *surface, const char *file)
{
    NATIVE(file, native) false;
    return SDL_SavePNG(surface, native);
}

SDL_Surface *rr95_posix_SDL_LoadBMP(const char *file);
SDL_Surface *rr95_posix_SDL_LoadBMP(const char *file)
{
    NATIVE(file, native) NULL;
    return SDL_LoadBMP(native);
}

bool rr95_posix_SDL_SaveBMP(SDL_Surface *surface, const char *file);
bool rr95_posix_SDL_SaveBMP(SDL_Surface *surface, const char *file)
{
    NATIVE(file, native) false;
    return SDL_SaveBMP(surface, native);
}

bool rr95_posix_SDL_LoadWAV(const char *path, SDL_AudioSpec *spec, Uint8 **buffer, Uint32 *length);
bool rr95_posix_SDL_LoadWAV(const char *path, SDL_AudioSpec *spec, Uint8 **buffer, Uint32 *length)
{
    NATIVE(path, native) false;
    return SDL_LoadWAV(native, spec, buffer, length);
}

void *rr95_posix_SDL_LoadFile(const char *file, size_t *size);
void *rr95_posix_SDL_LoadFile(const char *file, size_t *size)
{
    NATIVE(file, native) NULL;
    if (!shared(native, RR95_ACCESS_READ)) {
        SDL_SetError("%s is open elsewhere without sharing", file);
        return NULL;
    }
    return SDL_LoadFile(native, size);
}

SDL_IOStream *rr95_posix_SDL_IOFromFile(const char *file, const char *mode);
SDL_IOStream *rr95_posix_SDL_IOFromFile(const char *file, const char *mode)
{
    NATIVE(file, native) NULL;
    if (!shared(native, mode_access(mode))) {
        SDL_SetError("%s is open elsewhere without sharing", file);
        return NULL;
    }
    return SDL_IOFromFile(native, mode);
}

bool rr95_posix_SDL_GetPathInfo(const char *path, SDL_PathInfo *info);
bool rr95_posix_SDL_GetPathInfo(const char *path, SDL_PathInfo *info)
{
    NATIVE(path, native) false;
    return SDL_GetPathInfo(native, info);
}

bool rr95_posix_SDL_CreateDirectory(const char *path);
bool rr95_posix_SDL_CreateDirectory(const char *path)
{
    NATIVE(path, native) false;
    return SDL_CreateDirectory(native);
}

bool rr95_posix_SDL_RemovePath(const char *path);
bool rr95_posix_SDL_RemovePath(const char *path)
{
    NATIVE(path, native) false;
    if (!deletable(native)) {
        SDL_SetError("%s is open elsewhere without delete sharing", path);
        return false;
    }
    return SDL_RemovePath(native);
}

/* GetLongPathName and GetShortPathName (short_names.c). Existing components come back in the case they were stored with, and a missing
 * path fails with the file or path not found error. */
static void name_error_at(const char *native, int error)
{
    if (error != ENOENT) {
        rr95_set_errno_error(error);
        return;
    }
    char parent[4096];
    snprintf(parent, sizeof parent, "%s", native);
    char *slash = strrchr(parent, '/');
    if (slash && slash != parent) {
        *slash = 0;
        struct stat info;
        if (stat(parent, &info) || !S_ISDIR(info.st_mode)) {
            SetLastError(ERROR_PATH_NOT_FOUND);
            return;
        }
    }
    SetLastError(ERROR_FILE_NOT_FOUND);
}

/* On a case-insensitive disk stat() succeeds with the wrong case, so rr95_native_path leaves the
 * caller's letters alone. Walk the resolved path again and take each component's stored name from
 * its directory, which is what Windows' long name is. */
static void stored_case(char *native)
{
    char result[4096];
    size_t used = 0;
    const char *p = native;
    if (*p == '/') result[used++] = '/';
    result[used] = 0;
    while (*p) {
        while (*p == '/') ++p;
        if (!*p) break;
        const char *end = strchr(p, '/');
        size_t count = end ? (size_t)(end - p) : strlen(p);
        char component[512];
        size_t kept = count < sizeof component - 1 ? count : sizeof component - 1;
        memcpy(component, p, kept);
        component[kept] = 0;
        bool special = (kept == 1 && component[0] == '.') || (kept == 2 && component[0] == '.' && component[1] == '.');
        if (!special && kept == count) {
            char dir[4096];
            if (used == 0) {
                snprintf(dir, sizeof dir, ".");
            } else {
                size_t room = used < sizeof dir - 1 ? used : sizeof dir - 1;
                memcpy(dir, result, room);
                dir[room] = 0;
                size_t length = strlen(dir);
                if (length > 1 && dir[length - 1] == '/') dir[length - 1] = 0;
            }
            DIR *folder = opendir(dir);
            if (folder) {
                struct dirent *entry;
                while ((entry = readdir(folder))) {
                    if (strlen(entry->d_name) == strlen(component) && !strncasecmp(entry->d_name, component, strlen(component))) {
                        snprintf(component, sizeof component, "%s", entry->d_name);
                        break;
                    }
                }
                closedir(folder);
            }
        }
        if (used && result[used - 1] != '/') result[used++] = '/';
        size_t length = strlen(component);
        if (used + length + 1 >= sizeof result) break;
        memcpy(result + used, component, length);
        used += length;
        result[used] = 0;
        p += count;
        if (end) ++p;
    }
    if (!used) snprintf(result, sizeof result, ".");
    snprintf(native, 4096, "%s", result);
}

static void shorten(char *native, size_t size)
{
    char made[4096] = "", folder[4096], name[1024], shorter[16];
    for (char *part = native; *part;) {
        while (*part == '/') ++part;
        const size_t count = strcspn(part, "/"), used = strlen(made);
        if (!count) break;
        snprintf(name, sizeof name, "%.*s", (int)count, part);
        snprintf(folder, sizeof folder, "%.*s", part == native ? 1 : (int)(part - native), part == native ? "." : native);
        snprintf(made + used, sizeof made - used, "%s%s", part == native ? "" : "/", rr95_short_name(folder, name, shorter, sizeof shorter) ? shorter : name);
        part += count;
    }
    if (*made) snprintf(native, size, "%s", made);
}

static DWORD canonical_path_name(LPCSTR path, LPSTR buffer, DWORD size, bool short_one)
{
    if (!path) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return 0;
    }
    if (!*path) {
        SetLastError(ERROR_BAD_PATHNAME);
        return 0;
    }
    char native[4096], windows[4096];
    if (!rr95_native_path(path, native, sizeof native)) {
        rr95_set_errno_error(errno);
        return 0;
    }
    struct stat info;
    if (stat(native, &info)) {
        name_error_at(native, errno);
        return 0;
    }
    stored_case(native);
    if (short_one) shorten(native, sizeof native);
    if (!rr95_windows_path(native, windows, sizeof windows)) {
        SetLastError(ERROR_FILENAME_EXCED_RANGE);
        return 0;
    }
    size_t length = strlen(windows);
    if (!buffer || size <= length) return (DWORD)(length + 1);
    memcpy(buffer, windows, length + 1);
    return (DWORD)length;
}

DWORD WINAPI GetLongPathNameA(LPCSTR path, LPSTR buffer, DWORD size)
{
    return canonical_path_name(path, buffer, size, false);
}

DWORD WINAPI GetShortPathNameA(LPCSTR path, LPSTR buffer, DWORD size)
{
    return canonical_path_name(path, buffer, size, true);
}
