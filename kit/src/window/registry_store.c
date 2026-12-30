/* The registry, kept for each program in Application Support/<program>/registry.txt. Names are compared without case,
 * and a value keeps the spelling it was first given. The file and its values are stored in the kit's 8-bit code
 * page (see nls.c); the wide calls convert names and text at the boundary. There is one registry view, so the
 * WOW64 access and subkey flags are accepted and ignored.
 * The programs of one game share the file: each change is read, made and written under a lock that they share, and what another one
 * wrote is read again at the next call. Handles are only paths, so they outlive that. */
#include "kit.h"
#include "../platform/posix/host.h" /* st_mtim */
#include "../platform/posix/processes.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

typedef struct Value {
    char *name;
    DWORD type, size;
    BYTE *data;
    struct Value *next;
} Value;

typedef struct Key {
    char *path; /* HKEY_CURRENT_USER\Software\... */
    Value *values;
    struct Key *next;
} Key;

typedef struct Open {
    char *path;
    struct Open *next;
} Open;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static Key *keys;
static Open *open_keys;

static Key *find_key(const char *path)
{
    Key *key = keys;
    while (key && strcasecmp(key->path, path)) key = key->next;
    return key;
}

static Key *add_key(const char *path)
{
    Key *key = find_key(path);
    if (key) return key;
    if (!(key = calloc(1, sizeof *key)) || !(key->path = strdup(path))) return free(key), NULL;
    Key **end = &keys;
    while (*end) end = &(*end)->next;
    return *end = key;
}

static Value **find_value(Key *key, const char *name)
{
    Value **link = &key->values;
    while (*link && strcasecmp((*link)->name, name ? name : "")) link = &(*link)->next;
    return link;
}

static void free_value(Value *value) { free(value->name), free(value->data), free(value); }

static bool set_value(Key *key, const char *name, DWORD type, const void *data, DWORD size)
{
    BYTE *copy = malloc(size ? size : 1);
    Value **link = find_value(key, name), *value = *link;
    if (!copy) return false;
    if (size) memcpy(copy, data, size);
    if (!value) {
        if (!(value = calloc(1, sizeof *value)) || !(value->name = strdup(name ? name : ""))) return free(value), free(copy), false;
        *link = value;
    }
    free(value->data);
    value->type = type, value->size = size, value->data = copy;
    return true;
}

/* The file */

static bool store_path(char *out, size_t size, const char *suffix)
{
    const char *home = getenv("HOME");
    if (!home || !*home) return false;
    snprintf(out, size, "%s/Library/Application Support/%s", home, kit_program_name);
    mkdir(out, 0700);
    int length = snprintf(out, size, "%s/Library/Application Support/%s/registry.txt%s", home, kit_program_name, suffix);
    return length > 0 && (size_t)length < size;
}

static void write_escaped(FILE *file, const void *data, size_t size)
{
    const BYTE *bytes = data;
    for (size_t i = 0; i < size; ++i) {
        if (bytes[i] > ' ' && bytes[i] < 127 && bytes[i] != '%') fputc(bytes[i], file);
        else fprintf(file, "%%%02X", bytes[i]);
    }
}

static size_t unescape(char *text)
{
    char *out = text;
    for (const char *in = text; *in; ++in) {
        unsigned byte;
        if (*in == '%' && sscanf(in + 1, "%2x", &byte) == 1 && in[1] && in[2]) *out++ = (char)byte, in += 2;
        else *out++ = *in;
    }
    *out = 0;
    return (size_t)(out - text);
}

/* key <path>, then its values: value <type> <name> <data>. Each part is escaped, so none holds a space. */
static struct stat seen; /* the file as it was read or written last */

static void look_at_file(const char *path)
{
    if (stat(path, &seen)) seen = (struct stat){0};
}

static bool is_as_seen(const char *path)
{
    struct stat now;
    if (stat(path, &now)) return true; /* nothing to read */
    return now.st_ino == seen.st_ino && now.st_size == seen.st_size && !memcmp(&now.st_mtim, &seen.st_mtim, sizeof now.st_mtim);
}

static void free_key(Key *key)
{
    while (key->values) {
        Value *value = key->values;
        key->values = value->next;
        free_value(value);
    }
    free(key->path);
    free(key);
}

static void load(void)
{
    char path[1024], *line = NULL;
    size_t room = 0;
    if (!store_path(path, sizeof path, "") || is_as_seen(path)) return;
    look_at_file(path); /* before it is read: a change in between is read again */
    FILE *file = fopen(path, "r");
    if (!file) return;
    while (keys) {
        Key *next = keys->next;
        free_key(keys);
        keys = next;
    }
    Key *key = NULL;
    while (getline(&line, &room, file) > 0) {
        line[strcspn(line, "\r\n")] = 0;
        char *rest = line, *kind = strsep(&rest, " ");
        if (!rest) continue;
        if (!strcmp(kind, "key")) {
            unescape(rest);
            key = add_key(rest);
        } else if (!strcmp(kind, "value") && key) {
            char *type = strsep(&rest, " "), *name = strsep(&rest, " "), *data = rest ? rest : "";
            if (!name) continue;
            size_t size = *data ? unescape(data) : 0;
            unescape(name);
            set_value(key, name, (DWORD)strtoul(type, NULL, 10), data, (DWORD)size);
        }
    }
    free(line);
    fclose(file);
}

static LONG save(void)
{
    char path[1024], fresh[1024];
    FILE *file = store_path(path, sizeof path, "") && store_path(fresh, sizeof fresh, ".new") ? fopen(fresh, "w") : NULL;
    if (!file) return ERROR_ACCESS_DENIED;
    for (const Key *key = keys; key; key = key->next) {
        fputs("key ", file);
        write_escaped(file, key->path, strlen(key->path));
        fputc('\n', file);
        for (const Value *value = key->values; value; value = value->next) {
            fprintf(file, "value %u ", (unsigned)value->type);
            write_escaped(file, value->name, strlen(value->name));
            fputc(' ', file);
            write_escaped(file, value->data, value->size);
            fputc('\n', file);
        }
    }
    bool written = !ferror(file);
    written = !fclose(file) && written && !rename(fresh, path);
    if (written) look_at_file(path);
    return written ? ERROR_SUCCESS : ERROR_ACCESS_DENIED;
}

static int begin_change(void)
{
    pthread_mutex_lock(&lock);
    return kit_shared_lock("registry");
}

static void end_change(int shared)
{
    kit_shared_unlock(shared);
    pthread_mutex_unlock(&lock);
}

/* Handles */

static const char *path_of(HKEY hkey)
{
    static const struct { DWORD key; const char *name; } roots[] = {
        {0x80000000, "HKEY_CLASSES_ROOT"}, {0x80000001, "HKEY_CURRENT_USER"}, {0x80000002, "HKEY_LOCAL_MACHINE"},
        {0x80000003, "HKEY_USERS"}, {0x80000005, "HKEY_CURRENT_CONFIG"}};
    load();
    for (size_t i = 0; i < sizeof roots / sizeof *roots; ++i) {
        if ((DWORD)(ULONG_PTR)hkey == roots[i].key) return roots[i].name;
    }
    for (const Open *open = open_keys; open; open = open->next) {
        if ((HKEY)(void *)open == hkey) return open->path;
    }
    return NULL;
}

static char *join(HKEY hkey, const char *sub_key)
{
    const char *base = path_of(hkey);
    if (!base) return NULL;
    size_t size = strlen(base) + (sub_key ? strlen(sub_key) : 0) + 2;
    char *path = malloc(size);
    if (!path) return NULL;
    snprintf(path, size, "%s%s%s", base, sub_key && *sub_key ? "\\" : "", sub_key ? sub_key : "");
    for (size_t end = strlen(path); end && path[end - 1] == '\\';) path[--end] = 0;
    return path;
}

static LONG open_path(char *path, PHKEY out)
{
    Open *open = malloc(sizeof *open);
    if (!open) return free(path), ERROR_NOT_ENOUGH_MEMORY;
    *open = (Open){path, open_keys};
    open_keys = open;
    *out = (HKEY)(void *)open;
    return ERROR_SUCCESS;
}

static bool is_under(const char *path, const char *parent)
{
    size_t length = strlen(parent);
    return !strncasecmp(path, parent, length) && path[length] == '\\';
}

/* Keys that every Windows has. MFC programs open the first, never create it, and lose all their settings without it. */
static bool always_there(const char *path)
{
    return !strcasecmp(path, "HKEY_CURRENT_USER\\Software") || !strcasecmp(path, "HKEY_LOCAL_MACHINE\\Software");
}

static bool exists(const char *path)
{
    if (always_there(path)) return true;
    if (!strchr(path, '\\')) return true;
    for (const Key *key = keys; key; key = key->next) {
        if (!strcasecmp(key->path, path) || is_under(key->path, path)) return true;
    }
    return false;
}

LONG WINAPI RegOpenKeyExA(HKEY hkey, LPCSTR sub_key, DWORD options, REGSAM access, PHKEY out)
{
    (void)options, (void)access;
    if (!out) return ERROR_INVALID_PARAMETER;
    *out = NULL;
    pthread_mutex_lock(&lock);
    char *path = join(hkey, sub_key);
    LONG result = !path ? ERROR_INVALID_HANDLE : exists(path) ? open_path(path, out) : ERROR_FILE_NOT_FOUND;
    if (path && !*out) free(path);
    pthread_mutex_unlock(&lock);
    return result;
}

LONG WINAPI RegCreateKeyExA(HKEY hkey, LPCSTR sub_key, DWORD reserved, LPSTR class_name, DWORD options, REGSAM access,
                            LPSECURITY_ATTRIBUTES security, PHKEY out, LPDWORD disposition)
{
    (void)reserved, (void)class_name, (void)options, (void)access, (void)security;
    if (!out) return ERROR_INVALID_PARAMETER;
    *out = NULL;
    int shared = begin_change();
    LONG result = ERROR_INVALID_HANDLE;
    char *path = join(hkey, sub_key);
    if (path) {
        bool old = exists(path);
        if (disposition) *disposition = old ? REG_OPENED_EXISTING_KEY : REG_CREATED_NEW_KEY;
        result = old || (add_key(path) && save() == ERROR_SUCCESS) ? open_path(path, out) : ERROR_ACCESS_DENIED;
        if (!*out && result == ERROR_ACCESS_DENIED) free(path);
    }
    end_change(shared);
    return result;
}

LONG WINAPI RegCloseKey(HKEY hkey)
{
    pthread_mutex_lock(&lock);
    LONG result = path_of(hkey) ? ERROR_SUCCESS : ERROR_INVALID_HANDLE;
    for (Open **link = &open_keys; *link; link = &(*link)->next) {
        Open *open = *link;
        if ((HKEY)(void *)open != hkey) continue;
        *link = open->next;
        free(open->path);
        free(open);
        break;
    }
    pthread_mutex_unlock(&lock);
    return result;
}

LONG WINAPI RegFlushKey(HKEY hkey) { (void)hkey; return ERROR_SUCCESS; } /* every change is written at once */

static LONG give(const void *from, DWORD bytes, LPBYTE data, LPDWORD size)
{
    if (data && !size) return ERROR_INVALID_PARAMETER;
    DWORD room = size ? *size : 0;
    if (size) *size = bytes;
    if (!data) return ERROR_SUCCESS;
    if (room < bytes) return ERROR_MORE_DATA;
    memcpy(data, from, bytes);
    return ERROR_SUCCESS;
}

LONG WINAPI RegQueryValueExA(HKEY hkey, LPCSTR name, LPDWORD reserved, LPDWORD type, LPBYTE data, LPDWORD size)
{
    (void)reserved;
    pthread_mutex_lock(&lock);
    const char *path = path_of(hkey);
    Key *key = path ? find_key(path) : NULL;
    const Value *value = key ? *find_value(key, name) : NULL;
    LONG result = !path ? ERROR_INVALID_HANDLE : ERROR_FILE_NOT_FOUND;
    if (value) {
        if (type) *type = value->type;
        DWORD room = data && size ? *size : 0;
        result = give(value->data, value->size, data, size);
        /* Programs that store a string without its ending zero read it back into a larger buffer and use it as text. */
        bool text = value->type == REG_SZ || value->type == REG_EXPAND_SZ;
        if (result == ERROR_SUCCESS && text && room > value->size) data[value->size] = 0;
    }
    pthread_mutex_unlock(&lock);
    return result;
}

/* The wide calls share the 8-bit store: text is converted to the same Western code page as the rest of the kit. */
static bool text_type(DWORD type)
{
    return type == REG_SZ || type == REG_EXPAND_SZ || type == REG_MULTI_SZ;
}

static char *acp_from_wide(const WCHAR *wide)
{
    if (!wide) return NULL;
    int count = WideCharToMultiByte(CP_ACP, 0, wide, -1, NULL, 0, NULL, NULL);
    if (count <= 0) return NULL;
    char *out = malloc((size_t)count);
    if (out && !WideCharToMultiByte(CP_ACP, 0, wide, -1, out, count, NULL, NULL)) {
        free(out);
        out = NULL;
    }
    return out;
}

static BYTE *wide_text_data(const BYTE *data, DWORD bytes, DWORD *out_bytes)
{
    if (bytes % (DWORD)sizeof(WCHAR)) return NULL;
    DWORD chars = bytes / (DWORD)sizeof(WCHAR);
    WCHAR *wide = malloc((size_t)(chars ? chars : 1) * sizeof(WCHAR));
    if (!wide) return NULL;
    if (bytes) memcpy(wide, data, bytes);
    int count = WideCharToMultiByte(CP_ACP, 0, wide, (int)chars, NULL, 0, NULL, NULL);
    if (chars && count <= 0) {
        free(wide);
        return NULL;
    }
    BYTE *out = malloc((size_t)(count ? count : 1));
    if (out && count && !WideCharToMultiByte(CP_ACP, 0, wide, (int)chars, (char *)out, count, NULL, NULL)) {
        free(out);
        out = NULL;
    }
    free(wide);
    if (out) *out_bytes = (DWORD)(count > 0 ? count : 0);
    return out;
}

static BYTE *acp_text_data(const char *data, DWORD bytes, DWORD *out_bytes)
{
    if (!bytes) {
        BYTE *none = malloc(1);
        if (none) *out_bytes = 0;
        return none;
    }
    int count = MultiByteToWideChar(CP_ACP, 0, data, (int)bytes, NULL, 0);
    if (count <= 0) return NULL;
    WCHAR *wide = malloc((size_t)count * sizeof(WCHAR));
    if (!wide) return NULL;
    if (!MultiByteToWideChar(CP_ACP, 0, data, (int)bytes, wide, count)) {
        free(wide);
        return NULL;
    }
    *out_bytes = (DWORD)count * (DWORD)sizeof(WCHAR);
    return (BYTE *)wide;
}

static DWORD type_bit(DWORD type)
{
    switch (type) {
    case REG_NONE: return RRF_RT_REG_NONE;
    case REG_SZ: return RRF_RT_REG_SZ;
    case REG_EXPAND_SZ: return RRF_RT_REG_EXPAND_SZ;
    case REG_BINARY: return RRF_RT_REG_BINARY;
    case REG_DWORD: return RRF_RT_REG_DWORD;
    case REG_MULTI_SZ: return RRF_RT_REG_MULTI_SZ;
    case REG_QWORD: return RRF_RT_REG_QWORD;
    default: return 0;
    }
}

static LONG get_value_data(HKEY hkey, LPCSTR sub_key, LPCSTR name, DWORD flags, DWORD *kind, BYTE **data, DWORD *bytes)
{
    HKEY opened = NULL;
    LONG result = RegOpenKeyExA(hkey, sub_key, 0, KEY_READ, &opened);
    if (result != ERROR_SUCCESS) return result;
    DWORD type = 0, required = 0;
    result = RegQueryValueExA(opened, name, NULL, &type, NULL, &required);
    if (result != ERROR_SUCCESS) {
        RegCloseKey(opened);
        return result;
    }
    DWORD allowed = flags & RRF_RT_ANY;
    /* Without RRF_NOEXPAND a REG_EXPAND_SZ value is expanded and reported as REG_SZ, so type
     * restrictions are matched against that expanded type. */
    DWORD effective = type == REG_EXPAND_SZ && !(flags & RRF_NOEXPAND) ? REG_SZ : type;
    DWORD bit = type_bit(effective);
    if (allowed && allowed != RRF_RT_ANY && (!bit || !(allowed & bit))) {
        RegCloseKey(opened);
        return ERROR_UNSUPPORTED_TYPE;
    }
    BYTE *copy = malloc(required ? required : 1);
    if (!copy) {
        RegCloseKey(opened);
        return ERROR_NOT_ENOUGH_MEMORY;
    }
    DWORD have = required;
    if (required) {
        result = RegQueryValueExA(opened, name, NULL, NULL, copy, &have);
        if (result != ERROR_SUCCESS) {
            free(copy);
            RegCloseKey(opened);
            return result;
        }
    }
    RegCloseKey(opened);
    if (type == REG_SZ || type == REG_EXPAND_SZ) {
        if (!required || copy[required - 1]) {
            BYTE *grown = realloc(copy, (size_t)required + 1);
            if (!grown) {
                free(copy);
                return ERROR_NOT_ENOUGH_MEMORY;
            }
            copy = grown;
            copy[required] = 0;
            required++;
        }
    }
    *kind = type;
    *data = copy;
    *bytes = required;
    return ERROR_SUCCESS;
}

static void zero_on_failure(DWORD flags, PVOID data, LPDWORD size)
{
    if ((flags & RRF_ZEROONFAILURE) && data && size && *size) memset(data, 0, *size);
}

static LONG reg_fail(DWORD flags, PVOID data, LPDWORD size, LONG result)
{
    zero_on_failure(flags, data, size);
    return result;
}

static LONG expand_value_a(BYTE **data, DWORD *bytes)
{
    DWORD needed = ExpandEnvironmentStringsA((const char *)*data, NULL, 0);
    if (!needed) return ERROR_NOT_ENOUGH_MEMORY;
    char *grown = malloc(needed);
    if (!grown) return ERROR_NOT_ENOUGH_MEMORY;
    if (!ExpandEnvironmentStringsA((const char *)*data, grown, needed)) {
        free(grown);
        return ERROR_NOT_ENOUGH_MEMORY;
    }
    free(*data);
    *data = (BYTE *)grown;
    *bytes = needed;
    return ERROR_SUCCESS;
}

static LONG expand_value_w(BYTE **data, DWORD *bytes)
{
    DWORD needed = ExpandEnvironmentStringsW((const WCHAR *)*data, NULL, 0);
    if (!needed) return ERROR_NOT_ENOUGH_MEMORY;
    WCHAR *grown = malloc((size_t)needed * sizeof *grown);
    if (!grown) return ERROR_NOT_ENOUGH_MEMORY;
    if (!ExpandEnvironmentStringsW((const WCHAR *)*data, grown, needed)) {
        free(grown);
        return ERROR_NOT_ENOUGH_MEMORY;
    }
    free(*data);
    *data = (BYTE *)grown;
    *bytes = needed * (DWORD)sizeof(WCHAR);
    return ERROR_SUCCESS;
}

static bool both_views(DWORD flags)
{
    return (flags & (RRF_SUBKEY_WOW6464KEY | RRF_SUBKEY_WOW6432KEY)) ==
           (RRF_SUBKEY_WOW6464KEY | RRF_SUBKEY_WOW6432KEY);
}

LONG WINAPI RegGetValueA(HKEY hkey, LPCSTR sub_key, LPCSTR name, DWORD flags, LPDWORD type, PVOID data, LPDWORD size)
{
    if (both_views(flags)) return reg_fail(flags, data, size, ERROR_INVALID_PARAMETER);
    DWORD kind = 0, bytes = 0;
    BYTE *raw = NULL;
    LONG result = get_value_data(hkey, sub_key, name, flags, &kind, &raw, &bytes);
    if (result != ERROR_SUCCESS) return reg_fail(flags, data, size, result);
    if (kind == REG_EXPAND_SZ && !(flags & RRF_NOEXPAND)) {
        result = expand_value_a(&raw, &bytes);
        if (result != ERROR_SUCCESS) {
            free(raw);
            return reg_fail(flags, data, size, result);
        }
        kind = REG_SZ;
    }
    if (type) *type = kind;
    if (!size) {
        free(raw);
        return data ? reg_fail(flags, data, size, ERROR_INVALID_PARAMETER) : ERROR_SUCCESS;
    }
    if (!data) {
        *size = bytes;
        free(raw);
        return ERROR_SUCCESS;
    }
    DWORD room = *size;
    if (room < bytes) {
        zero_on_failure(flags, data, size);
        *size = bytes;
        free(raw);
        return ERROR_MORE_DATA;
    }
    if (bytes) memcpy(data, raw, bytes);
    *size = bytes;
    free(raw);
    return ERROR_SUCCESS;
}

LONG WINAPI RegGetValueW(HKEY hkey, LPCWSTR sub_key, LPCWSTR name, DWORD flags, LPDWORD type, PVOID data, LPDWORD size)
{
    if (both_views(flags)) return reg_fail(flags, data, size, ERROR_INVALID_PARAMETER);
    char *plain_sub = acp_from_wide(sub_key), *plain_name = acp_from_wide(name);
    if ((sub_key && !plain_sub) || (name && !plain_name)) {
        free(plain_sub);
        free(plain_name);
        return reg_fail(flags, data, size, ERROR_NOT_ENOUGH_MEMORY);
    }
    DWORD kind = 0, bytes = 0;
    BYTE *raw = NULL;
    LONG result = get_value_data(hkey, plain_sub, plain_name, flags, &kind, &raw, &bytes);
    free(plain_sub);
    free(plain_name);
    if (result != ERROR_SUCCESS) return reg_fail(flags, data, size, result);
    BYTE *text = NULL;
    if (text_type(kind)) {
        DWORD wide_bytes = 0;
        text = acp_text_data((const char *)raw, bytes, &wide_bytes);
        if (!text) {
            free(raw);
            return reg_fail(flags, data, size, ERROR_NOT_ENOUGH_MEMORY);
        }
        free(raw);
        raw = text;
        bytes = wide_bytes;
    }
    if (kind == REG_EXPAND_SZ && !(flags & RRF_NOEXPAND)) {
        result = expand_value_w(&raw, &bytes);
        if (result != ERROR_SUCCESS) {
            free(raw);
            return reg_fail(flags, data, size, result);
        }
        kind = REG_SZ;
    }
    if (type) *type = kind;
    if (!size) {
        free(raw);
        return data ? reg_fail(flags, data, size, ERROR_INVALID_PARAMETER) : ERROR_SUCCESS;
    }
    if (!data) {
        *size = bytes;
        free(raw);
        return ERROR_SUCCESS;
    }
    DWORD room = *size;
    if (room < bytes) {
        zero_on_failure(flags, data, size);
        *size = bytes;
        free(raw);
        return ERROR_MORE_DATA;
    }
    if (bytes) memcpy(data, raw, bytes);
    *size = bytes;
    free(raw);
    return ERROR_SUCCESS;
}

LONG WINAPI RegSetValueExA(HKEY hkey, LPCSTR name, DWORD reserved, DWORD type, const BYTE *data, DWORD size)
{
    (void)reserved;
    if (size && !data) return ERROR_INVALID_PARAMETER;
    int shared = begin_change();
    const char *path = path_of(hkey);
    Key *key = path ? add_key(path) : NULL;
    LONG result = !path ? ERROR_INVALID_HANDLE : key && set_value(key, name, type, data, size) ? save() : ERROR_NOT_ENOUGH_MEMORY;
    end_change(shared);
    return result;
}

LONG WINAPI RegDeleteValueA(HKEY hkey, LPCSTR name)
{
    int shared = begin_change();
    const char *path = path_of(hkey);
    Key *key = path ? find_key(path) : NULL;
    Value **link = key ? find_value(key, name) : NULL, *value = link ? *link : NULL;
    LONG result = path ? ERROR_FILE_NOT_FOUND : ERROR_INVALID_HANDLE;
    if (value) {
        *link = value->next;
        free_value(value);
        result = save();
    }
    end_change(shared);
    return result;
}

LONG WINAPI RegDeleteKeyA(HKEY hkey, LPCSTR sub_key)
{
    if (!sub_key) return ERROR_INVALID_PARAMETER;
    int shared = begin_change();
    char *path = join(hkey, sub_key);
    LONG result = path ? ERROR_FILE_NOT_FOUND : ERROR_INVALID_HANDLE;
    bool parent = false;
    for (const Key *key = keys; path && key; key = key->next) parent |= is_under(key->path, path);
    if (parent) result = ERROR_ACCESS_DENIED; /* a key with keys inside it stays */
    for (Key **link = &keys; path && !parent && *link; link = &(*link)->next) {
        Key *key = *link;
        if (strcasecmp(key->path, path)) continue;
        *link = key->next;
        free_key(key);
        result = save();
        break;
    }
    free(path);
    end_change(shared);
    return result;
}

/* Name sizes count characters: with room for the ending zero going in, without it coming out. */
static LONG give_name(const char *from, size_t length, LPSTR name, LPDWORD size)
{
    if (!name || !size) return ERROR_INVALID_PARAMETER;
    if (*size <= length) return ERROR_MORE_DATA;
    memcpy(name, from, length);
    name[length] = 0;
    *size = (DWORD)length;
    return ERROR_SUCCESS;
}

LONG WINAPI RegEnumKeyExA(HKEY hkey, DWORD index, LPSTR name, LPDWORD name_size, LPDWORD reserved, LPSTR class_name,
                          LPDWORD class_size, PFILETIME written)
{
    (void)reserved, (void)class_name;
    if (class_size) *class_size = 0;
    if (written) memset(written, 0, sizeof *written);
    pthread_mutex_lock(&lock);
    const char *path = path_of(hkey);
    LONG result = path ? ERROR_NO_MORE_ITEMS : ERROR_INVALID_HANDLE;
    for (const Key *key = keys; path && key; key = key->next) {
        if (!is_under(key->path, path)) continue;
        const char *child = key->path + strlen(path) + 1;
        size_t length = strcspn(child, "\\");
        bool seen = false;
        for (const Key *before = keys; before != key && !seen; before = before->next) {
            const char *other = is_under(before->path, path) ? before->path + strlen(path) + 1 : "";
            seen = strcspn(other, "\\") == length && !strncasecmp(other, child, length);
        }
        if (seen || index--) continue;
        result = give_name(child, length, name, name_size);
        break;
    }
    pthread_mutex_unlock(&lock);
    return result;
}

LONG WINAPI RegEnumValueA(HKEY hkey, DWORD index, LPSTR name, LPDWORD name_size, LPDWORD reserved, LPDWORD type,
                          LPBYTE data, LPDWORD size)
{
    (void)reserved;
    pthread_mutex_lock(&lock);
    const char *path = path_of(hkey);
    const Key *key = path ? find_key(path) : NULL;
    const Value *value = key ? key->values : NULL;
    while (value && index--) value = value->next;
    LONG result = !path ? ERROR_INVALID_HANDLE : value ? give_name(value->name, strlen(value->name), name, name_size) : ERROR_NO_MORE_ITEMS;
    if (value && result == ERROR_SUCCESS) {
        if (type) *type = value->type;
        result = give(value->data, value->size, data, size);
    }
    pthread_mutex_unlock(&lock);
    return result;
}

/* Wide registry calls. */

LONG WINAPI RegOpenKeyExW(HKEY hkey, LPCWSTR sub_key, DWORD options, REGSAM access, PHKEY out)
{
    char *plain = acp_from_wide(sub_key);
    if (sub_key && !plain) {
        if (out) *out = NULL;
        return ERROR_NOT_ENOUGH_MEMORY;
    }
    LONG result = RegOpenKeyExA(hkey, plain, options, access, out);
    free(plain);
    return result;
}

LONG WINAPI RegOpenKeyW(HKEY hkey, LPCWSTR sub_key, PHKEY out)
{
    return RegOpenKeyExW(hkey, sub_key, 0, KEY_ALL_ACCESS, out);
}

LONG WINAPI RegCreateKeyExW(HKEY hkey, LPCWSTR sub_key, DWORD reserved, LPWSTR class_name, DWORD options, REGSAM access,
                            LPSECURITY_ATTRIBUTES security, PHKEY out, LPDWORD disposition)
{
    char *plain = acp_from_wide(sub_key), *kind = acp_from_wide(class_name);
    if ((sub_key && !plain) || (class_name && !kind)) {
        free(plain);
        free(kind);
        if (out) *out = NULL;
        return ERROR_NOT_ENOUGH_MEMORY;
    }
    LONG result = RegCreateKeyExA(hkey, plain, reserved, kind, options, access, security, out, disposition);
    free(plain);
    free(kind);
    return result;
}

LONG WINAPI RegCreateKeyW(HKEY hkey, LPCWSTR sub_key, PHKEY out)
{
    return RegCreateKeyExW(hkey, sub_key, 0, NULL, 0, KEY_ALL_ACCESS, NULL, out, NULL);
}

LONG WINAPI RegQueryValueExW(HKEY hkey, LPCWSTR name, LPDWORD reserved, LPDWORD type, LPBYTE data, LPDWORD size)
{
    char *plain = acp_from_wide(name);
    if (name && !plain) return ERROR_NOT_ENOUGH_MEMORY;
    DWORD kind = 0, needed = 0;
    LONG result = RegQueryValueExA(hkey, plain, reserved, &kind, NULL, &needed);
    if (result != ERROR_SUCCESS) {
        free(plain);
        return result;
    }
    if (!size) {
        if (type) *type = kind;
        free(plain);
        return data ? ERROR_INVALID_PARAMETER : ERROR_SUCCESS;
    }
    if (!text_type(kind)) {
        result = RegQueryValueExA(hkey, plain, reserved, NULL, data, size);
        free(plain);
        if (type && (result == ERROR_SUCCESS || result == ERROR_MORE_DATA)) *type = kind;
        return result;
    }
    if (!needed) {
        *size = 0;
        if (type) *type = kind;
        free(plain);
        return ERROR_SUCCESS;
    }
    BYTE *raw = malloc(needed);
    if (!raw) {
        free(plain);
        return ERROR_NOT_ENOUGH_MEMORY;
    }
    DWORD have = needed;
    result = RegQueryValueExA(hkey, plain, reserved, NULL, raw, &have);
    free(plain);
    if (result != ERROR_SUCCESS) {
        free(raw);
        return result;
    }
    DWORD wide_bytes = 0;
    BYTE *wide = acp_text_data((const char *)raw, have, &wide_bytes);
    free(raw);
    if (!wide) return ERROR_NOT_ENOUGH_MEMORY;
    DWORD room = *size;
    if (type) *type = kind;
    *size = wide_bytes;
    if (data && room < wide_bytes) {
        free(wide);
        return ERROR_MORE_DATA;
    }
    if (data) {
        if (wide_bytes) memcpy(data, wide, wide_bytes);
        if (room >= wide_bytes + (DWORD)sizeof(WCHAR)) {
            WCHAR zero = 0;
            memcpy(data + wide_bytes, &zero, sizeof zero);
        }
    }
    free(wide);
    return ERROR_SUCCESS;
}

LONG WINAPI RegSetValueExW(HKEY hkey, LPCWSTR name, DWORD reserved, DWORD type, const BYTE *data, DWORD size)
{
    if (size && !data) return ERROR_INVALID_PARAMETER;
    char *plain = acp_from_wide(name);
    if (name && !plain) return ERROR_NOT_ENOUGH_MEMORY;
    LONG result;
    if (text_type(type) && size) {
        if (size % (DWORD)sizeof(WCHAR)) {
            free(plain);
            return ERROR_INVALID_PARAMETER;
        }
        DWORD acp_bytes = 0;
        BYTE *acp = wide_text_data(data, size, &acp_bytes);
        if (!acp) {
            free(plain);
            return ERROR_NOT_ENOUGH_MEMORY;
        }
        result = RegSetValueExA(hkey, plain, reserved, type, acp, acp_bytes);
        free(acp);
    } else {
        result = RegSetValueExA(hkey, plain, reserved, type, data, size);
    }
    free(plain);
    return result;
}

LONG WINAPI RegDeleteValueW(HKEY hkey, LPCWSTR name)
{
    char *plain = acp_from_wide(name);
    if (name && !plain) return ERROR_NOT_ENOUGH_MEMORY;
    LONG result = RegDeleteValueA(hkey, plain);
    free(plain);
    return result;
}

LONG WINAPI RegDeleteKeyW(HKEY hkey, LPCWSTR sub_key)
{
    if (!sub_key) return ERROR_INVALID_PARAMETER;
    char *plain = acp_from_wide(sub_key);
    if (!plain) return ERROR_NOT_ENOUGH_MEMORY;
    LONG result = RegDeleteKeyA(hkey, plain);
    free(plain);
    return result;
}

LONG WINAPI RegEnumKeyExW(HKEY hkey, DWORD index, LPWSTR name, LPDWORD name_size, LPDWORD reserved, LPWSTR class_name,
                          LPDWORD class_size, PFILETIME written)
{
    (void)class_name;
    if (class_size) *class_size = 0;
    if (!name || !name_size) return ERROR_INVALID_PARAMETER;
    char plain[4096];
    DWORD plain_size = sizeof plain;
    LONG result = RegEnumKeyExA(hkey, index, plain, &plain_size, reserved, NULL, NULL, written);
    if (result != ERROR_SUCCESS) return result;
    if (*name_size <= plain_size) return ERROR_MORE_DATA;
    int made = MultiByteToWideChar(CP_ACP, 0, plain, (int)plain_size, name, (int)*name_size);
    if (plain_size && made <= 0) return ERROR_NO_UNICODE_TRANSLATION;
    name[made < 0 ? 0 : made] = 0;
    *name_size = (DWORD)(made < 0 ? 0 : made);
    return ERROR_SUCCESS;
}

LONG WINAPI RegEnumKeyW(HKEY hkey, DWORD index, LPWSTR name, DWORD size)
{
    return RegEnumKeyExW(hkey, index, name, &size, NULL, NULL, NULL, NULL);
}

LONG WINAPI RegEnumValueW(HKEY hkey, DWORD index, LPWSTR name, LPDWORD name_size, LPDWORD reserved, LPDWORD type,
                          LPBYTE data, LPDWORD size)
{
    if (!name || !name_size) return ERROR_INVALID_PARAMETER;
    char plain[4096];
    DWORD plain_size = sizeof plain;
    DWORD kind = 0, needed = 0;
    LONG result = RegEnumValueA(hkey, index, plain, &plain_size, reserved, &kind, NULL, &needed);
    if (result != ERROR_SUCCESS) return result;
    if (*name_size <= plain_size) return ERROR_MORE_DATA;
    int made = MultiByteToWideChar(CP_ACP, 0, plain, (int)plain_size, name, (int)*name_size);
    if (plain_size && made <= 0) return ERROR_NO_UNICODE_TRANSLATION;
    name[made < 0 ? 0 : made] = 0;
    *name_size = (DWORD)(made < 0 ? 0 : made);
    if (type) *type = kind;
    if (!size) return data ? ERROR_INVALID_PARAMETER : ERROR_SUCCESS;
    BYTE *raw = malloc(needed ? needed : 1);
    if (!raw) return ERROR_NOT_ENOUGH_MEMORY;
    DWORD have = needed;
    if (needed) {
        char again[4096];
        DWORD again_size = sizeof again;
        result = RegEnumValueA(hkey, index, again, &again_size, reserved, NULL, raw, &have);
        if (result != ERROR_SUCCESS) {
            free(raw);
            return result;
        }
    }
    DWORD bytes = have;
    BYTE *converted = NULL;
    if (text_type(kind)) {
        converted = acp_text_data((const char *)raw, have, &bytes);
        if (!converted) {
            free(raw);
            return ERROR_NOT_ENOUGH_MEMORY;
        }
        free(raw);
        raw = converted;
    }
    if (!data) {
        *size = bytes;
        free(raw);
        return ERROR_SUCCESS;
    }
    DWORD room = *size;
    *size = bytes;
    if (room < bytes) {
        free(raw);
        return ERROR_MORE_DATA;
    }
    if (bytes) memcpy(data, raw, bytes);
    free(raw);
    return ERROR_SUCCESS;
}

/* One registry view, so the WOW64 access right changes nothing. Keys with keys inside stay, as RegDeleteKey. */
LONG WINAPI RegDeleteKeyExA(HKEY hkey, LPCSTR sub_key, REGSAM access, DWORD reserved)
{
    (void)access;
    (void)reserved;
    return RegDeleteKeyA(hkey, sub_key);
}

LONG WINAPI RegDeleteKeyExW(HKEY hkey, LPCWSTR sub_key, REGSAM access, DWORD reserved)
{
    (void)access;
    (void)reserved;
    return RegDeleteKeyW(hkey, sub_key);
}

/* The 16-bit era call: sets the default value of a key as a string. cbData is ignored and the length is taken
 * from the ending zero, as Microsoft documents. */
LONG WINAPI RegSetValueW(HKEY hkey, LPCWSTR sub_key, DWORD type, LPCWSTR data, DWORD cb_data)
{
    (void)cb_data;
    if (type != REG_SZ || !data) return ERROR_INVALID_PARAMETER;
    HKEY key = hkey, opened = NULL;
    LONG result = ERROR_SUCCESS;
    if (sub_key && *sub_key) {
        result = RegCreateKeyExW(hkey, sub_key, 0, NULL, 0, KEY_WRITE, NULL, &opened, NULL);
        if (result != ERROR_SUCCESS) return result;
        key = opened;
    }
    size_t length = 0;
    while (data[length]) ++length;
    static const WCHAR default_name[] = {0};
    result = RegSetValueExW(key, default_name, 0, REG_SZ, (const BYTE *)data,
                            (DWORD)((length + 1) * sizeof(WCHAR)));
    if (opened) RegCloseKey(opened);
    return result;
}
