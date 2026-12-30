/* Version information, read from the program's own VERSIONINFO resource. System libraries have the Windows
 * version that GetVersionEx gives. */
#include "internal.h"

#include <stdlib.h>
#include <winver.h>

#define VERSION_TYPE MAKEINTRESOURCEA(16)

static const void *program_version(DWORD *size)
{
    HMODULE module = GetModuleHandleA(NULL);
    HRSRC found = FindResourceA(module, MAKEINTRESOURCEA(VS_VERSION_INFO), VERSION_TYPE);
    HGLOBAL data = found ? LoadResource(module, found) : NULL;
    if (data) *size = SizeofResource(module, found);
    return data ? LockResource(data) : NULL;
}

/* A game asks about itself, or about a system file that is not here. */
static bool is_program(const char *file)
{
    char own[MAX_PATH * 4];
    if (!file || !GetModuleFileNameA(NULL, own, sizeof own)) return false;
    const char *name = kit_last_slash(file, "\\"), *own_name = kit_last_slash(own, "\\");
    name = name ? name + 1 : file, own_name = own_name ? own_name + 1 : own;
    size_t length = strlen(own_name);
    if (length > 4 && !strcasecmp(own_name + length - 4, ".exe")) length -= 4;
    return !strncasecmp(name, own_name, length) && (!name[length] || !strcasecmp(name + length, ".exe"));
}

/* A system library's: "VS_VERSION_INFO" with the numbers and nothing inside. */
static const void *system_version(const char *file, DWORD *size)
{
    static struct { WORD length, value_length, type; WCHAR name[16]; WORD padding; VS_FIXEDFILEINFO numbers; } block;
    HMODULE module = file ? GetModuleHandleA(file) : NULL;
    if (!module || rr95_module_is_exe(module)) return NULL;
    OSVERSIONINFOA system = {.dwOSVersionInfoSize = sizeof system};
    GetVersionExA(&system);
    block.length = sizeof block, block.value_length = sizeof block.numbers;
    for (int i = 0; i < 15; ++i) block.name[i] = (WCHAR)"VS_VERSION_INFO"[i];
    DWORD high = (DWORD)MAKELONG(system.dwMinorVersion, system.dwMajorVersion), low = (system.dwBuildNumber & 0xffff) << 16;
    block.numbers = (VS_FIXEDFILEINFO){.dwSignature = 0xFEEF04BD, .dwStrucVersion = 0x10000, .dwFileVersionMS = high, .dwFileVersionLS = low,
                                       .dwProductVersionMS = high, .dwProductVersionLS = low, .dwFileOS = 0x40004, .dwFileType = 2};
    *size = sizeof block;
    return &block;
}

static const void *version_of(const char *file, DWORD *size) { return is_program(file) ? program_version(size) : system_version(file, size); }

DWORD WINAPI GetFileVersionInfoSizeA(LPCSTR file, LPDWORD handle)
{
    DWORD size = 0;
    if (handle) *handle = 0;
    if (!version_of(file, &size)) return SetLastError(is_program(file) ? ERROR_RESOURCE_NAME_NOT_FOUND : ERROR_FILE_NOT_FOUND), 0;
    /* The second half keeps the texts VerQueryValueA converts. */
    return size * 2;
}

BOOL WINAPI GetFileVersionInfoA(LPCSTR file, DWORD handle, DWORD size, LPVOID data)
{
    DWORD stored = 0;
    (void)handle;
    const void *block = version_of(file, &stored);
    if (!block || !data) return SetLastError(ERROR_RESOURCE_NAME_NOT_FOUND), FALSE;
    memset(data, 0, size);
    memcpy(data, block, size < stored ? size : stored);
    return TRUE;
}

/* Each block is: its length, its value's length, whether that is text, a name, the value, then blocks inside.
 * Everything after the name starts on a multiple of four bytes. */
static WORD word_at(const BYTE *at) { return (WORD)(at[0] | at[1] << 8); }

static const BYTE *value_of(const BYTE *base, const BYTE *block)
{
    const BYTE *at = block + 6;
    while (word_at(at)) at += 2;
    size_t offset = (size_t)(at + 2 - base);
    return base + ((offset + 3) & ~(size_t)3);
}

static bool name_is(const BYTE *name, const char *wanted, size_t length)
{
    for (size_t i = 0; i < length; ++i) {
        if ((word_at(name + 2 * i) | 0x20) != ((BYTE)wanted[i] | 0x20)) return false;
    }
    return !word_at(name + 2 * length);
}

static BOOL query(LPCVOID data, LPCSTR path, LPVOID *value, PUINT size, bool wide)
{
    const BYTE *base = data, *block = data;
    if (!base || !path || !value || !word_at(base)) return FALSE;
    while (*path) {
        size_t length;
        path += strspn(path, "\\");
        if (!(length = strcspn(path, "\\"))) break;
        bool text = word_at(block + 4) != 0;
        size_t value_bytes = (size_t)word_at(block + 2) * (text ? 2 : 1);
        const BYTE *end = block + word_at(block), *child = value_of(base, block) + value_bytes;
        child = base + (((size_t)(child - base) + 3) & ~(size_t)3);
        while (child < end && word_at(child) && !name_is(child + 6, path, length))
            child = base + (((size_t)(child - base) + word_at(child) + 3) & ~(size_t)3);
        if (child >= end || !word_at(child)) return SetLastError(ERROR_RESOURCE_NAME_NOT_FOUND), FALSE;
        block = child;
        path += length;
    }
    const BYTE *found = value_of(base, block);
    WORD count = word_at(block + 2);
    if (word_at(block + 4) && count && !wide) {
        /* The text for A programs goes to the same place in the second half. */
        char *narrow = (char *)base + word_at(base) + (found - base);
        for (WORD i = 0; i < count; ++i) narrow[i] = (char)(word_at(found + 2 * i) < 0x100 ? word_at(found + 2 * i) : '?');
        found = (const BYTE *)narrow;
    }
    *value = (LPVOID)(uintptr_t)found;
    if (size) *size = count;
    return TRUE;
}

BOOL WINAPI VerQueryValueA(LPCVOID data, LPCSTR path, LPVOID *value, PUINT size) { return query(data, path, value, size, false); }

/* The wide versions: the texts are stored with 16-bit letters. */
static bool plain_path(LPCWSTR path, char *out, int size) { return path && WideCharToMultiByte(CP_ACP, 0, path, -1, out, size, NULL, NULL) > 0; }

DWORD WINAPI GetFileVersionInfoSizeW(LPCWSTR file, LPDWORD handle)
{
    char plain[MAX_PATH * 4];
    return GetFileVersionInfoSizeA(plain_path(file, plain, sizeof plain) ? plain : NULL, handle);
}
BOOL WINAPI GetFileVersionInfoW(LPCWSTR file, DWORD handle, DWORD size, LPVOID data)
{
    char plain[MAX_PATH * 4];
    return GetFileVersionInfoA(plain_path(file, plain, sizeof plain) ? plain : NULL, handle, size, data);
}
BOOL WINAPI VerQueryValueW(LPCVOID data, LPCWSTR path, LPVOID *value, PUINT size)
{
    char plain[MAX_PATH];
    return plain_path(path, plain, sizeof plain) && query(data, plain, value, size, true);
}
