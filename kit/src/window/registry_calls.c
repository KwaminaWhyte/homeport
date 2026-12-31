/* The registry calls of programs. The A calls turn names and texts from the program's code page into 16-bit letters and back, as Windows
 * does; numbers and bytes stay as they are. */
#include "registry_store.h"

#include <stdlib.h>
#include <string.h>

/* `bytes` counts what came out. NULL text stays NULL; `failed` tells that from no memory. */
static WCHAR *wide_of(const char *text, int length, DWORD *bytes, bool *failed)
{
    if (!text) return NULL;
    int count = length ? MultiByteToWideChar(CP_ACP, 0, text, length, NULL, 0) : 0;
    WCHAR *wide = malloc(((size_t)count + 1) * sizeof *wide);
    if (!wide) return *failed = true, NULL;
    if (count) MultiByteToWideChar(CP_ACP, 0, text, length, wide, count);
    wide[count] = 0;
    if (bytes) *bytes = (DWORD)count * (DWORD)sizeof *wide;
    return wide;
}
static WCHAR *wide_name(const char *name, bool *failed) { return wide_of(name, -1, NULL, failed); }

/* A text of the store in the program's letters. It takes the place of `data`; a zero follows. */
static bool to_plain(DWORD type, BYTE **data, DWORD *size)
{
    if (!kit_reg_is_text(type)) return true;
    const WCHAR *wide = (const WCHAR *)(const void *)*data;
    int letters = (int)(*size / sizeof *wide), count = letters ? WideCharToMultiByte(CP_ACP, 0, wide, letters, NULL, 0, NULL, NULL) : 0;
    char *plain = malloc((size_t)count + 1);
    if (!plain) return false;
    if (count) WideCharToMultiByte(CP_ACP, 0, wide, letters, plain, count, NULL, NULL);
    plain[count] = 0;
    free(*data);
    *data = (BYTE *)plain, *size = (DWORD)count;
    return true;
}

static LONG query(HKEY hkey, const WCHAR *name, bool plain, DWORD *type, BYTE **data, DWORD *size)
{
    LONG result = kit_reg_query(hkey, name, type, data, size);
    if (result == ERROR_SUCCESS && plain && !to_plain(*type, data, size)) free(*data), result = ERROR_NOT_ENOUGH_MEMORY;
    return result;
}

static LONG give(const BYTE *from, DWORD bytes, LPBYTE data, LPDWORD size)
{
    if (data && !size) return ERROR_INVALID_PARAMETER;
    DWORD room = size ? *size : 0;
    if (size) *size = bytes;
    if (!data) return ERROR_SUCCESS;
    if (room < bytes) return ERROR_MORE_DATA;
    if (bytes) memcpy(data, from, bytes);
    return ERROR_SUCCESS;
}

/* Keys */

LONG WINAPI RegOpenKeyExW(HKEY hkey, LPCWSTR sub_key, DWORD options, REGSAM access, PHKEY out)
{
    (void)options, (void)access;
    return kit_reg_open(hkey, sub_key, out);
}
LONG WINAPI RegOpenKeyExA(HKEY hkey, LPCSTR sub_key, DWORD options, REGSAM access, PHKEY out)
{
    (void)options, (void)access;
    bool failed = false;
    WCHAR *wide = wide_name(sub_key, &failed);
    if (out) *out = NULL;
    LONG result = failed ? ERROR_NOT_ENOUGH_MEMORY : kit_reg_open(hkey, wide, out);
    free(wide);
    return result;
}
LONG WINAPI RegOpenKeyW(HKEY hkey, LPCWSTR sub_key, PHKEY out) { return kit_reg_open(hkey, sub_key, out); }

LONG WINAPI RegCreateKeyExW(HKEY hkey, LPCWSTR sub_key, DWORD reserved, LPWSTR class_name, DWORD options, REGSAM access,
                            LPSECURITY_ATTRIBUTES security, PHKEY out, LPDWORD disposition)
{
    (void)reserved, (void)class_name, (void)options, (void)access, (void)security;
    return kit_reg_create(hkey, sub_key, out, disposition);
}
LONG WINAPI RegCreateKeyExA(HKEY hkey, LPCSTR sub_key, DWORD reserved, LPSTR class_name, DWORD options, REGSAM access,
                            LPSECURITY_ATTRIBUTES security, PHKEY out, LPDWORD disposition)
{
    (void)reserved, (void)class_name, (void)options, (void)access, (void)security;
    bool failed = false;
    WCHAR *wide = wide_name(sub_key, &failed);
    if (out) *out = NULL;
    LONG result = failed ? ERROR_NOT_ENOUGH_MEMORY : kit_reg_create(hkey, wide, out, disposition);
    free(wide);
    return result;
}
LONG WINAPI RegCreateKeyW(HKEY hkey, LPCWSTR sub_key, PHKEY out) { return kit_reg_create(hkey, sub_key, out, NULL); }

LONG WINAPI RegDeleteKeyW(HKEY hkey, LPCWSTR sub_key) { return sub_key ? kit_reg_delete_key(hkey, sub_key) : ERROR_INVALID_PARAMETER; }
LONG WINAPI RegDeleteKeyA(HKEY hkey, LPCSTR sub_key)
{
    bool failed = false;
    WCHAR *wide = wide_name(sub_key, &failed);
    LONG result = failed ? ERROR_NOT_ENOUGH_MEMORY : RegDeleteKeyW(hkey, wide);
    free(wide);
    return result;
}
/* One registry view, so the WOW64 access right changes nothing. Keys with keys inside stay, as RegDeleteKey. */
LONG WINAPI RegDeleteKeyExA(HKEY hkey, LPCSTR sub_key, REGSAM access, DWORD reserved)
{
    (void)access, (void)reserved;
    return RegDeleteKeyA(hkey, sub_key);
}
LONG WINAPI RegDeleteKeyExW(HKEY hkey, LPCWSTR sub_key, REGSAM access, DWORD reserved)
{
    (void)access, (void)reserved;
    return RegDeleteKeyW(hkey, sub_key);
}

/* Values */

/* Programs that store a string without its ending zero read it back into a larger buffer and use it as text. */
static LONG query_value(HKEY hkey, const WCHAR *name, bool plain, LPDWORD type, LPBYTE data, LPDWORD size)
{
    if (data && !size) return ERROR_INVALID_PARAMETER;
    DWORD kind, bytes, room = data ? *size : 0;
    const DWORD zero = plain ? 1 : sizeof(WCHAR);
    BYTE *own;
    LONG result = query(hkey, name, plain, &kind, &own, &bytes);
    if (result != ERROR_SUCCESS) return result;
    if (type) *type = kind;
    result = give(own, bytes, data, size);
    if (result == ERROR_SUCCESS && kit_reg_is_text(kind) && room >= bytes + zero) memset(data + bytes, 0, zero);
    free(own);
    return result;
}
LONG WINAPI RegQueryValueExW(HKEY hkey, LPCWSTR name, LPDWORD reserved, LPDWORD type, LPBYTE data, LPDWORD size)
{
    (void)reserved;
    return query_value(hkey, name, false, type, data, size);
}
LONG WINAPI RegQueryValueExA(HKEY hkey, LPCSTR name, LPDWORD reserved, LPDWORD type, LPBYTE data, LPDWORD size)
{
    (void)reserved;
    bool failed = false;
    WCHAR *wide = wide_name(name, &failed);
    LONG result = failed ? ERROR_NOT_ENOUGH_MEMORY : query_value(hkey, wide, true, type, data, size);
    free(wide);
    return result;
}

LONG WINAPI RegSetValueExW(HKEY hkey, LPCWSTR name, DWORD reserved, DWORD type, const BYTE *data, DWORD size)
{
    (void)reserved;
    if ((size && !data) || (kit_reg_is_text(type) && size % sizeof(WCHAR))) return ERROR_INVALID_PARAMETER;
    return kit_reg_set(hkey, name, type, data, size);
}
LONG WINAPI RegSetValueExA(HKEY hkey, LPCSTR name, DWORD reserved, DWORD type, const BYTE *data, DWORD size)
{
    (void)reserved;
    if (size && !data) return ERROR_INVALID_PARAMETER;
    bool failed = false;
    WCHAR *wide = wide_name(name, &failed), *text = kit_reg_is_text(type) && size ? wide_of((const char *)data, (int)size, &size, &failed) : NULL;
    LONG result = failed ? ERROR_NOT_ENOUGH_MEMORY : kit_reg_set(hkey, wide, type, text ? (const void *)text : data, size);
    free(wide), free(text);
    return result;
}

/* The 16-bit era call: sets the default value of a key as a string. cbData is ignored and the length is taken
 * from the ending zero, as Microsoft documents. */
LONG WINAPI RegSetValueW(HKEY hkey, LPCWSTR sub_key, DWORD type, LPCWSTR data, DWORD cb_data)
{
    (void)cb_data;
    if (type != REG_SZ || !data) return ERROR_INVALID_PARAMETER;
    HKEY key = hkey, opened = NULL;
    if (sub_key && *sub_key) {
        LONG result = kit_reg_create(hkey, sub_key, &opened, NULL);
        if (result != ERROR_SUCCESS) return result;
        key = opened;
    }
    LONG result = kit_reg_set(key, NULL, REG_SZ, data, (DWORD)((size_t)(lstrlenW(data) + 1) * sizeof(WCHAR)));
    if (opened) RegCloseKey(opened);
    return result;
}

LONG WINAPI RegDeleteValueW(HKEY hkey, LPCWSTR name) { return kit_reg_delete_value(hkey, name); }
LONG WINAPI RegDeleteValueA(HKEY hkey, LPCSTR name)
{
    bool failed = false;
    WCHAR *wide = wide_name(name, &failed);
    LONG result = failed ? ERROR_NOT_ENOUGH_MEMORY : kit_reg_delete_value(hkey, wide);
    free(wide);
    return result;
}

/* Lists. Name sizes count characters: with room for the ending zero going in, without it coming out. */

static LONG give_name(const WCHAR *from, bool plain, void *name, LPDWORD size)
{
    if (!name || !size) return ERROR_INVALID_PARAMETER;
    const int letters = lstrlenW(from);
    const int length = plain && letters ? WideCharToMultiByte(CP_ACP, 0, from, letters, NULL, 0, NULL, NULL) : letters;
    if (*size <= (DWORD)length) return ERROR_MORE_DATA;
    if (plain) {
        if (letters) WideCharToMultiByte(CP_ACP, 0, from, letters, name, length, NULL, NULL);
        ((char *)name)[length] = 0;
    } else {
        memcpy(name, from, ((size_t)length + 1) * sizeof *from);
    }
    *size = (DWORD)length;
    return ERROR_SUCCESS;
}

static LONG enum_key(HKEY hkey, DWORD index, bool plain, void *name, LPDWORD name_size, LPDWORD class_size, PFILETIME written)
{
    if (class_size) *class_size = 0;
    if (written) memset(written, 0, sizeof *written);
    WCHAR *own;
    LONG result = kit_reg_key_at(hkey, index, &own);
    if (result != ERROR_SUCCESS) return result;
    result = give_name(own, plain, name, name_size);
    free(own);
    return result;
}
LONG WINAPI RegEnumKeyExA(HKEY hkey, DWORD index, LPSTR name, LPDWORD name_size, LPDWORD reserved, LPSTR class_name,
                          LPDWORD class_size, PFILETIME written)
{
    (void)reserved, (void)class_name;
    return enum_key(hkey, index, true, name, name_size, class_size, written);
}
LONG WINAPI RegEnumKeyExW(HKEY hkey, DWORD index, LPWSTR name, LPDWORD name_size, LPDWORD reserved, LPWSTR class_name,
                          LPDWORD class_size, PFILETIME written)
{
    (void)reserved, (void)class_name;
    return enum_key(hkey, index, false, name, name_size, class_size, written);
}
LONG WINAPI RegEnumKeyW(HKEY hkey, DWORD index, LPWSTR name, DWORD size) { return enum_key(hkey, index, false, name, &size, NULL, NULL); }

static LONG enum_value(HKEY hkey, DWORD index, bool plain, void *name, LPDWORD name_size, LPDWORD type, LPBYTE data, LPDWORD size)
{
    WCHAR *own_name;
    BYTE *own;
    DWORD kind, bytes;
    LONG result = kit_reg_value_at(hkey, index, &own_name, &kind, &own, &bytes);
    if (result != ERROR_SUCCESS) return result;
    result = give_name(own_name, plain, name, name_size);
    if (result == ERROR_SUCCESS && type) *type = kind;
    if (result == ERROR_SUCCESS && plain && !to_plain(kind, &own, &bytes)) result = ERROR_NOT_ENOUGH_MEMORY;
    if (result == ERROR_SUCCESS) result = give(own, bytes, data, size);
    free(own_name), free(own);
    return result;
}
LONG WINAPI RegEnumValueA(HKEY hkey, DWORD index, LPSTR name, LPDWORD name_size, LPDWORD reserved, LPDWORD type,
                          LPBYTE data, LPDWORD size)
{
    (void)reserved;
    return enum_value(hkey, index, true, name, name_size, type, data, size);
}
LONG WINAPI RegEnumValueW(HKEY hkey, DWORD index, LPWSTR name, LPDWORD name_size, LPDWORD reserved, LPDWORD type,
                          LPBYTE data, LPDWORD size)
{
    (void)reserved;
    return enum_value(hkey, index, false, name, name_size, type, data, size);
}

/* The class is not kept, and there are no access rights to tell of. Sizes of names count letters, those of data bytes. */
static LONG query_key(HKEY hkey, bool plain, LPDWORD class_size, LPDWORD keys, LPDWORD longest_key, LPDWORD longest_class, LPDWORD values,
                      LPDWORD longest_name, LPDWORD largest_value, LPDWORD security, PFILETIME written)
{
    DWORD key_count = 0, key_longest = 0, value_count = 0, name_longest = 0, largest = 0, type, size;
    WCHAR *name;
    BYTE *data;
    LONG result;
    while ((result = kit_reg_key_at(hkey, key_count, &name)) == ERROR_SUCCESS) {
        key_longest = max(key_longest, (DWORD)lstrlenW(name)), ++key_count;
        free(name);
    }
    while (result == ERROR_NO_MORE_ITEMS && (result = kit_reg_value_at(hkey, value_count, &name, &type, &data, &size)) == ERROR_SUCCESS) {
        if (plain && !to_plain(type, &data, &size)) result = ERROR_NOT_ENOUGH_MEMORY;
        name_longest = max(name_longest, (DWORD)lstrlenW(name)), largest = max(largest, size), ++value_count;
        free(name), free(data);
        if (result == ERROR_SUCCESS) result = ERROR_NO_MORE_ITEMS; /* on to the next */
    }
    if (result != ERROR_NO_MORE_ITEMS) return result;
    if (class_size) *class_size = 0;
    if (keys) *keys = key_count;
    if (longest_key) *longest_key = key_longest;
    if (longest_class) *longest_class = 0;
    if (values) *values = value_count;
    if (longest_name) *longest_name = name_longest;
    if (largest_value) *largest_value = largest;
    if (security) *security = 0;
    if (written) memset(written, 0, sizeof *written);
    return ERROR_SUCCESS;
}
LONG WINAPI RegQueryInfoKeyA(HKEY key, LPSTR class_name, LPDWORD class_size, LPDWORD reserved, LPDWORD keys, LPDWORD longest_key, LPDWORD longest_class, LPDWORD values,
                             LPDWORD longest_name, LPDWORD largest_value, LPDWORD security, PFILETIME written)
{
    (void)reserved;
    if (class_name && class_size && *class_size) *class_name = 0;
    return query_key(key, true, class_size, keys, longest_key, longest_class, values, longest_name, largest_value, security, written);
}
LONG WINAPI RegQueryInfoKeyW(HKEY key, LPWSTR class_name, LPDWORD class_size, LPDWORD reserved, LPDWORD keys, LPDWORD longest_key, LPDWORD longest_class, LPDWORD values,
                             LPDWORD longest_name, LPDWORD largest_value, LPDWORD security, PFILETIME written)
{
    (void)reserved;
    if (class_name && class_size && *class_size) *class_name = 0;
    return query_key(key, false, class_size, keys, longest_key, longest_class, values, longest_name, largest_value, security, written);
}

/* RegGetValue */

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

static bool expand(BYTE **data, DWORD *bytes) /* the data has a zero after its end */
{
    const WCHAR *text = (const WCHAR *)(const void *)*data;
    DWORD needed = ExpandEnvironmentStringsW(text, NULL, 0);
    WCHAR *grown = needed ? malloc(((size_t)needed + 1) * sizeof *grown) : NULL;
    if (!grown || !ExpandEnvironmentStringsW(text, grown, needed)) return free(grown), false;
    grown[needed] = 0;
    free(*data);
    *data = (BYTE *)grown, *bytes = needed * (DWORD)sizeof(WCHAR);
    return true;
}

/* Without RRF_NOEXPAND a REG_EXPAND_SZ value is expanded and reported as REG_SZ, so type
 * restrictions are matched against that expanded type. */
static LONG get_value(HKEY hkey, const WCHAR *sub_key, const WCHAR *name, DWORD flags, bool plain, DWORD *type, BYTE **data, DWORD *bytes)
{
    HKEY opened;
    LONG result = kit_reg_open(hkey, sub_key, &opened);
    if (result != ERROR_SUCCESS) return result;
    result = kit_reg_query(opened, name, type, data, bytes);
    RegCloseKey(opened);
    if (result != ERROR_SUCCESS) return result;
    const bool expands = *type == REG_EXPAND_SZ && !(flags & RRF_NOEXPAND);
    const DWORD allowed = flags & RRF_RT_ANY, bit = type_bit(expands ? REG_SZ : *type);
    if (allowed && allowed != RRF_RT_ANY && !(allowed & bit)) return free(*data), ERROR_UNSUPPORTED_TYPE;
    if (*type == REG_SZ || *type == REG_EXPAND_SZ) {
        const WCHAR *text = (const WCHAR *)(const void *)*data;
        const DWORD letters = *bytes / (DWORD)sizeof *text;
        if (!letters || text[letters - 1]) *bytes = (letters + 1) * (DWORD)sizeof *text; /* the zero that is there anyway */
    }
    if (expands && !expand(data, bytes)) return free(*data), ERROR_NOT_ENOUGH_MEMORY;
    if (expands) *type = REG_SZ;
    if (plain && !to_plain(*type, data, bytes)) return free(*data), ERROR_NOT_ENOUGH_MEMORY;
    return ERROR_SUCCESS;
}

static LONG get_and_give(HKEY hkey, const WCHAR *sub_key, const WCHAR *name, DWORD flags, bool plain, LPDWORD type, PVOID data, LPDWORD size)
{
    const DWORD both = RRF_SUBKEY_WOW6464KEY | RRF_SUBKEY_WOW6432KEY, room = size ? *size : 0;
    DWORD kind, bytes;
    BYTE *own;
    LONG result = (flags & both) == both ? ERROR_INVALID_PARAMETER : get_value(hkey, sub_key, name, flags, plain, &kind, &own, &bytes);
    if (result == ERROR_SUCCESS) {
        if (type) *type = kind;
        result = give(own, bytes, data, size);
        free(own);
    }
    if (result != ERROR_SUCCESS && flags & RRF_ZEROONFAILURE && data && room) memset(data, 0, room);
    return result;
}
LONG WINAPI RegGetValueW(HKEY hkey, LPCWSTR sub_key, LPCWSTR name, DWORD flags, LPDWORD type, PVOID data, LPDWORD size)
{
    return get_and_give(hkey, sub_key, name, flags, false, type, data, size);
}
LONG WINAPI RegGetValueA(HKEY hkey, LPCSTR sub_key, LPCSTR name, DWORD flags, LPDWORD type, PVOID data, LPDWORD size)
{
    bool failed = false;
    WCHAR *wide_key = wide_name(sub_key, &failed), *wide = wide_name(name, &failed);
    LONG result = failed ? ERROR_NOT_ENOUGH_MEMORY : get_and_give(hkey, wide_key, wide, flags, true, type, data, size);
    free(wide_key), free(wide);
    return result;
}
