/* The registry, kept for each program in Application Support/<program>/registry.txt. Names are compared without case,
 * and a value keeps the spelling it was first given. Names and texts have 16-bit letters here, as in Windows, and are UTF-8 in the
 * file. There is one registry view, so the WOW64 access and subkey flags are accepted and ignored.
 * The programs of one game share the file: each change is read, made and written under a lock that they share, and what another one
 * wrote is read again at the next call. Handles are only paths, so they outlive that. */
#include "registry_store.h"
#include "../platform/posix/code_page.h"
#include "../platform/posix/host.h" /* st_mtim */
#include "../platform/posix/processes.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

typedef struct Value {
    WCHAR *name;
    DWORD type, size;
    BYTE *data;
    struct Value *next;
} Value;

typedef struct Key {
    WCHAR *path; /* HKEY_CURRENT_USER\Software\... */
    Value *values;
    struct Key *next;
} Key;

typedef struct Open {
    WCHAR *path;
    struct Open *next;
} Open;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static Key *keys;
static Open *open_keys;

/* Text */

static WCHAR *copy_text(const WCHAR *text, size_t length)
{
    WCHAR *copy = malloc((length + 1) * sizeof *copy);
    if (!copy) return NULL;
    if (length) memcpy(copy, text, length * sizeof *copy);
    copy[length] = 0;
    return copy;
}

static WCHAR capital(WCHAR letter)
{
    if (letter < 0x80) return letter >= 'a' && letter <= 'z' ? (WCHAR)(letter - 32) : letter;
    return kit_upper(letter);
}

static bool same_start(const WCHAR *a, const WCHAR *b, size_t length)
{
    for (size_t i = 0; i < length; ++i) {
        if (capital(a[i]) != capital(b[i])) return false;
        if (!a[i]) return true;
    }
    return true;
}
static bool same(const WCHAR *a, const WCHAR *b) { return same_start(a, b, SIZE_MAX); }

static bool same_plain(const WCHAR *text, const char *plain)
{
    while (*plain && capital(*text) == capital((WCHAR)*plain)) ++text, ++plain;
    return !*plain && !*text;
}

/* From the file. `size` comes back in bytes; two zero bytes follow. */
static WCHAR *widen(const char *text, size_t length, UINT page, DWORD *size)
{
    int count = length ? MultiByteToWideChar(page, 0, text, (int)length, NULL, 0) : 0;
    WCHAR *wide = malloc(((size_t)count + 1) * sizeof *wide);
    if (!wide) return NULL;
    if (count) MultiByteToWideChar(page, 0, text, (int)length, wide, count);
    wide[count] = 0;
    if (size) *size = (DWORD)count * (DWORD)sizeof *wide;
    return wide;
}

/* Keys and values */

static Key *find_key(const WCHAR *path)
{
    Key *key = keys;
    while (key && !same(key->path, path)) key = key->next;
    return key;
}

static Key *add_key(const WCHAR *path)
{
    Key *key = find_key(path);
    if (key) return key;
    if (!(key = calloc(1, sizeof *key)) || !(key->path = copy_text(path, (size_t)lstrlenW(path)))) return free(key), NULL;
    Key **end = &keys;
    while (*end) end = &(*end)->next;
    return *end = key;
}

static Value **find_value(Key *key, const WCHAR *name)
{
    static const WCHAR none[] = {0};
    Value **link = &key->values;
    while (*link && !same((*link)->name, name ? name : none)) link = &(*link)->next;
    return link;
}

static void free_value(Value *value) { free(value->name), free(value->data), free(value); }

static BYTE *copy_data(const void *data, DWORD size)
{
    BYTE *copy = malloc((size_t)size + sizeof(WCHAR));
    if (!copy) return NULL;
    if (size) memcpy(copy, data, size);
    memset(copy + size, 0, sizeof(WCHAR));
    return copy;
}

static bool set_value(Key *key, const WCHAR *name, DWORD type, const void *data, DWORD size)
{
    BYTE *copy = copy_data(data, size);
    Value **link = find_value(key, name), *value = *link;
    if (!copy) return false;
    if (!value) {
        if (!(value = calloc(1, sizeof *value)) || !(value->name = copy_text(name, name ? (size_t)lstrlenW(name) : 0))) return free(value), free(copy), false;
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

/* A copy that the caller frees. NULL when UTF-8 cannot say it: half of a letter of two parts, as in bytes that a program stored as a text. */
static char *utf8_of(const WCHAR *text, size_t length)
{
    int size = length ? WideCharToMultiByte(CP_UTF8, 0, text, (int)length, NULL, 0, NULL, NULL) : 0;
    char *plain = malloc((size_t)size + 1);
    if (!plain) return NULL;
    if (size) WideCharToMultiByte(CP_UTF8, 0, text, (int)length, plain, size, NULL, NULL);
    plain[size] = 0;
    DWORD bytes = 0;
    WCHAR *back = widen(plain, (size_t)size, CP_UTF8, &bytes);
    const bool whole = back && bytes == length * sizeof *text && !memcmp(back, text, bytes);
    free(back);
    return whole ? plain : (free(plain), NULL);
}
static void write_name(FILE *file, const WCHAR *name)
{
    char *plain = utf8_of(name, (size_t)lstrlenW(name));
    write_escaped(file, plain ? plain : "?", plain ? strlen(plain) : 1);
    free(plain);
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

/* "letters utf-8" first; then key <path>, and its values: value <type> <name> <data>. Each part is escaped, so none holds a space.
 * "wide" in place of "value" has a text as its 16-bit letters. Files without the first line are from before 2027: their names and texts
 * are in the program's code page. */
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
    UINT page = CP_ACP;
    while (getline(&line, &room, file) > 0) {
        line[strcspn(line, "\r\n")] = 0;
        char *rest = line, *kind = strsep(&rest, " ");
        if (!rest) continue;
        const bool wide = !strcmp(kind, "wide");
        if (!strcmp(kind, "letters")) {
            if (!strcmp(rest, "utf-8")) page = CP_UTF8;
        } else if (!strcmp(kind, "key")) {
            WCHAR *name = widen(rest, unescape(rest), page, NULL);
            key = name ? add_key(name) : NULL;
            free(name);
        } else if ((wide || !strcmp(kind, "value")) && key) {
            char *number = strsep(&rest, " "), *name = strsep(&rest, " "), *data = rest ? rest : "";
            if (!name) continue;
            const DWORD type = (DWORD)strtoul(number, NULL, 10);
            DWORD size = *data ? (DWORD)unescape(data) : 0;
            WCHAR *text = kit_reg_is_text(type) && !wide ? widen(data, size, page, &size) : NULL, *its_name = widen(name, unescape(name), page, NULL);
            if (its_name) set_value(key, its_name, type, text ? (void *)text : data, size);
            free(text), free(its_name);
        }
    }
    free(line);
    fclose(file);
}

static void write_value(FILE *file, const Value *value)
{
    const size_t letters = value->size / sizeof(WCHAR);
    const bool text = kit_reg_is_text(value->type);
    char *plain = text && !(value->size % sizeof(WCHAR)) ? utf8_of((const WCHAR *)(const void *)value->data, letters) : NULL;
    fprintf(file, "%s %u ", text && !plain ? "wide" : "value", (unsigned)value->type);
    write_name(file, value->name);
    fputc(' ', file);
    if (plain) write_escaped(file, plain, letters ? (size_t)WideCharToMultiByte(CP_UTF8, 0, (const WCHAR *)(const void *)value->data, (int)letters, NULL, 0, NULL, NULL) : 0);
    else write_escaped(file, value->data, value->size);
    fputc('\n', file);
    free(plain);
}

static LONG save(void)
{
    char path[1024], fresh[1024];
    FILE *file = store_path(path, sizeof path, "") && store_path(fresh, sizeof fresh, ".new") ? fopen(fresh, "w") : NULL;
    if (!file) return ERROR_ACCESS_DENIED;
    fputs("letters utf-8\n", file);
    for (const Key *key = keys; key; key = key->next) {
        fputs("key ", file);
        write_name(file, key->path);
        fputc('\n', file);
        for (const Value *value = key->values; value; value = value->next) write_value(file, value);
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

static const WCHAR *path_of(HKEY hkey)
{
    static const struct { DWORD key; const char *name; } roots[] = {
        {0x80000000, "HKEY_CLASSES_ROOT"}, {0x80000001, "HKEY_CURRENT_USER"}, {0x80000002, "HKEY_LOCAL_MACHINE"},
        {0x80000003, "HKEY_USERS"}, {0x80000005, "HKEY_CURRENT_CONFIG"}};
    static WCHAR names[sizeof roots / sizeof *roots][24]; /* written under the lock, always the same */
    load();
    for (size_t i = 0; i < sizeof roots / sizeof *roots; ++i) {
        if ((DWORD)(ULONG_PTR)hkey != roots[i].key) continue;
        for (size_t k = 0; roots[i].name[k]; ++k) names[i][k] = (WCHAR)roots[i].name[k];
        return names[i];
    }
    for (const Open *open = open_keys; open; open = open->next) {
        if ((HKEY)(void *)open == hkey) return open->path;
    }
    return NULL;
}

static WCHAR *join(HKEY hkey, const WCHAR *sub_key)
{
    const WCHAR *base = path_of(hkey);
    if (!base) return NULL;
    size_t length = (size_t)lstrlenW(base), more = (size_t)lstrlenW(sub_key);
    WCHAR *path = malloc((length + more + 2) * sizeof *path);
    if (!path) return NULL;
    memcpy(path, base, length * sizeof *path);
    if (more) {
        path[length++] = '\\';
        memcpy(path + length, sub_key, more * sizeof *path);
        length += more;
    }
    while (length && path[length - 1] == '\\') --length;
    path[length] = 0;
    return path;
}

static LONG open_path(WCHAR *path, PHKEY out)
{
    Open *open = malloc(sizeof *open);
    if (!open) return free(path), ERROR_NOT_ENOUGH_MEMORY;
    *open = (Open){path, open_keys};
    open_keys = open;
    *out = (HKEY)(void *)open;
    return ERROR_SUCCESS;
}

static bool is_under(const WCHAR *path, const WCHAR *parent)
{
    size_t length = (size_t)lstrlenW(parent);
    return (size_t)lstrlenW(path) > length && same_start(path, parent, length) && path[length] == '\\';
}

/* Keys that every Windows has. MFC programs open the first, never create it, and lose all their settings without it. */
static bool always_there(const WCHAR *path)
{
    return same_plain(path, "HKEY_CURRENT_USER\\Software") || same_plain(path, "HKEY_LOCAL_MACHINE\\Software");
}

static size_t part_length(const WCHAR *text) /* up to the next backslash */
{
    size_t length = 0;
    while (text[length] && text[length] != '\\') ++length;
    return length;
}

static bool exists(const WCHAR *path)
{
    if (always_there(path)) return true;
    if (!path[part_length(path)]) return true;
    for (const Key *key = keys; key; key = key->next) {
        if (same(key->path, path) || is_under(key->path, path)) return true;
    }
    return false;
}

LONG kit_reg_open(HKEY hkey, const WCHAR *sub_key, PHKEY out)
{
    if (!out) return ERROR_INVALID_PARAMETER;
    *out = NULL;
    pthread_mutex_lock(&lock);
    WCHAR *path = join(hkey, sub_key);
    LONG result = !path ? ERROR_INVALID_HANDLE : exists(path) ? open_path(path, out) : ERROR_FILE_NOT_FOUND;
    if (path && result == ERROR_FILE_NOT_FOUND) free(path);
    pthread_mutex_unlock(&lock);
    return result;
}

LONG kit_reg_create(HKEY hkey, const WCHAR *sub_key, PHKEY out, LPDWORD disposition)
{
    if (!out) return ERROR_INVALID_PARAMETER;
    *out = NULL;
    int shared = begin_change();
    LONG result = ERROR_INVALID_HANDLE;
    WCHAR *path = join(hkey, sub_key);
    if (path) {
        bool old = exists(path);
        if (disposition) *disposition = old ? REG_OPENED_EXISTING_KEY : REG_CREATED_NEW_KEY;
        result = old || (add_key(path) && save() == ERROR_SUCCESS) ? open_path(path, out) : ERROR_ACCESS_DENIED;
        if (result == ERROR_ACCESS_DENIED) free(path);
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

static LONG give_copy(const Value *value, DWORD *type, BYTE **data, DWORD *size)
{
    *type = value->type, *size = value->size;
    return (*data = copy_data(value->data, value->size)) ? ERROR_SUCCESS : ERROR_NOT_ENOUGH_MEMORY;
}

LONG kit_reg_query(HKEY hkey, const WCHAR *name, DWORD *type, BYTE **data, DWORD *size)
{
    pthread_mutex_lock(&lock);
    const WCHAR *path = path_of(hkey);
    Key *key = path ? find_key(path) : NULL;
    const Value *value = key ? *find_value(key, name) : NULL;
    LONG result = value ? give_copy(value, type, data, size) : path ? ERROR_FILE_NOT_FOUND : ERROR_INVALID_HANDLE;
    pthread_mutex_unlock(&lock);
    return result;
}

LONG kit_reg_set(HKEY hkey, const WCHAR *name, DWORD type, const void *data, DWORD size)
{
    int shared = begin_change();
    const WCHAR *path = path_of(hkey);
    Key *key = path ? add_key(path) : NULL;
    LONG result = !path ? ERROR_INVALID_HANDLE : key && set_value(key, name, type, data, size) ? save() : ERROR_NOT_ENOUGH_MEMORY;
    end_change(shared);
    return result;
}

LONG kit_reg_delete_value(HKEY hkey, const WCHAR *name)
{
    int shared = begin_change();
    const WCHAR *path = path_of(hkey);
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

LONG kit_reg_delete_key(HKEY hkey, const WCHAR *sub_key)
{
    int shared = begin_change();
    WCHAR *path = join(hkey, sub_key);
    LONG result = path ? ERROR_FILE_NOT_FOUND : ERROR_INVALID_HANDLE;
    bool parent = false;
    for (const Key *key = keys; path && key; key = key->next) parent |= is_under(key->path, path);
    if (parent) result = ERROR_ACCESS_DENIED; /* a key with keys inside it stays */
    for (Key **link = &keys; path && !parent && *link; link = &(*link)->next) {
        Key *key = *link;
        if (!same(key->path, path)) continue;
        *link = key->next;
        free_key(key);
        result = save();
        break;
    }
    free(path);
    end_change(shared);
    return result;
}

LONG kit_reg_key_at(HKEY hkey, DWORD index, WCHAR **name)
{
    pthread_mutex_lock(&lock);
    const WCHAR *path = path_of(hkey);
    LONG result = path ? ERROR_NO_MORE_ITEMS : ERROR_INVALID_HANDLE;
    const size_t start = path ? (size_t)lstrlenW(path) + 1 : 0;
    for (const Key *key = keys; path && key; key = key->next) {
        if (!is_under(key->path, path)) continue;
        const WCHAR *child = key->path + start;
        const size_t length = part_length(child);
        bool before = false;
        for (const Key *other = keys; other != key && !before; other = other->next) {
            before = is_under(other->path, path) && part_length(other->path + start) == length && same_start(other->path + start, child, length);
        }
        if (before || index--) continue;
        result = (*name = copy_text(child, length)) ? ERROR_SUCCESS : ERROR_NOT_ENOUGH_MEMORY;
        break;
    }
    pthread_mutex_unlock(&lock);
    return result;
}

LONG kit_reg_value_at(HKEY hkey, DWORD index, WCHAR **name, DWORD *type, BYTE **data, DWORD *size)
{
    pthread_mutex_lock(&lock);
    const WCHAR *path = path_of(hkey);
    const Key *key = path ? find_key(path) : NULL;
    const Value *value = key ? key->values : NULL;
    while (value && index--) value = value->next;
    LONG result = path ? ERROR_NO_MORE_ITEMS : ERROR_INVALID_HANDLE;
    if (value) {
        result = give_copy(value, type, data, size);
        if (!result && !(*name = copy_text(value->name, (size_t)lstrlenW(value->name)))) free(*data), result = ERROR_NOT_ENOUGH_MEMORY;
    }
    pthread_mutex_unlock(&lock);
    return result;
}
