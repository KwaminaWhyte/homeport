/* The registry, kept for each program in Application Support/<program>/registry.txt. Names are compared without case,
 * and a value keeps the spelling it was first given. */
#include "kit.h"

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
static bool loaded;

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
static void load(void)
{
    if (loaded) return;
    loaded = true;
    char path[1024], *line = NULL;
    size_t room = 0;
    FILE *file = store_path(path, sizeof path, "") ? fopen(path, "r") : NULL;
    if (!file) return;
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
    return written ? ERROR_SUCCESS : ERROR_ACCESS_DENIED;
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

static bool exists(const char *path)
{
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
    pthread_mutex_lock(&lock);
    LONG result = ERROR_INVALID_HANDLE;
    char *path = join(hkey, sub_key);
    if (path) {
        bool old = exists(path);
        if (disposition) *disposition = old ? REG_OPENED_EXISTING_KEY : REG_CREATED_NEW_KEY;
        result = old || (add_key(path) && save() == ERROR_SUCCESS) ? open_path(path, out) : ERROR_ACCESS_DENIED;
        if (!*out && result == ERROR_ACCESS_DENIED) free(path);
    }
    pthread_mutex_unlock(&lock);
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

LONG WINAPI RegGetValueA(HKEY hkey, LPCSTR sub_key, LPCSTR name, DWORD flags, LPDWORD type, PVOID data, LPDWORD size)
{
    (void)flags;
    HKEY opened;
    LONG result = RegOpenKeyExA(hkey, sub_key, 0, KEY_READ, &opened);
    if (result != ERROR_SUCCESS) return result;
    result = RegQueryValueExA(opened, name, NULL, type, data, size);
    RegCloseKey(opened);
    return result;
}

LONG WINAPI RegSetValueExA(HKEY hkey, LPCSTR name, DWORD reserved, DWORD type, const BYTE *data, DWORD size)
{
    (void)reserved;
    if (size && !data) return ERROR_INVALID_PARAMETER;
    pthread_mutex_lock(&lock);
    const char *path = path_of(hkey);
    Key *key = path ? add_key(path) : NULL;
    LONG result = !path ? ERROR_INVALID_HANDLE : key && set_value(key, name, type, data, size) ? save() : ERROR_NOT_ENOUGH_MEMORY;
    pthread_mutex_unlock(&lock);
    return result;
}

LONG WINAPI RegDeleteValueA(HKEY hkey, LPCSTR name)
{
    pthread_mutex_lock(&lock);
    const char *path = path_of(hkey);
    Key *key = path ? find_key(path) : NULL;
    Value **link = key ? find_value(key, name) : NULL, *value = link ? *link : NULL;
    LONG result = path ? ERROR_FILE_NOT_FOUND : ERROR_INVALID_HANDLE;
    if (value) {
        *link = value->next;
        free_value(value);
        result = save();
    }
    pthread_mutex_unlock(&lock);
    return result;
}

LONG WINAPI RegDeleteKeyA(HKEY hkey, LPCSTR sub_key)
{
    if (!sub_key) return ERROR_INVALID_PARAMETER;
    pthread_mutex_lock(&lock);
    char *path = join(hkey, sub_key);
    LONG result = path ? ERROR_FILE_NOT_FOUND : ERROR_INVALID_HANDLE;
    bool parent = false;
    for (const Key *key = keys; path && key; key = key->next) parent |= is_under(key->path, path);
    if (parent) result = ERROR_ACCESS_DENIED; /* a key with keys inside it stays */
    for (Key **link = &keys; path && !parent && *link; link = &(*link)->next) {
        Key *key = *link;
        if (strcasecmp(key->path, path)) continue;
        *link = key->next;
        while (key->values) {
            Value *value = key->values;
            key->values = value->next;
            free_value(value);
        }
        free(key->path);
        free(key);
        result = save();
        break;
    }
    free(path);
    pthread_mutex_unlock(&lock);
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
