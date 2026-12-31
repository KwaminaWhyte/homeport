// A 32-bit Windows program that uses the registry, unicode file and shell folder calls games make.
// Its exit code is the number of failures.
#include "report.h"

typedef unsigned char BYTE;
typedef unsigned short WCHAR;
typedef void *HKEY;
typedef void *HWND;

static_assert(sizeof(WCHAR) == 2, "wide characters are 16 bits on Windows");

API HANDLE __stdcall CreateFileW(const WCHAR *, u32, u32, void *, u32, u32, HANDLE);
API int __stdcall ReadFile(HANDLE, void *, u32, u32 *, void *);
API int __stdcall WriteFile(HANDLE, const void *, u32, u32 *, void *);
API u32 __stdcall GetTempPathW(u32, WCHAR *);
API u32 __stdcall GetTempPathA(u32, char *);
API u32 __stdcall GetTempFileNameW(const WCHAR *, const WCHAR *, u32, WCHAR *);
API u32 __stdcall GetLongPathNameW(const WCHAR *, WCHAR *, u32);
API u32 __stdcall GetShortPathNameW(const WCHAR *, WCHAR *, u32);
API u32 __stdcall GetLongPathNameA(const char *, char *, u32);
API u32 __stdcall GetShortPathNameA(const char *, char *, u32);
API int __stdcall SetEnvironmentVariableA(const char *, const char *);
API int __stdcall SetEnvironmentVariableW(const WCHAR *, const WCHAR *);
API u32 __stdcall ExpandEnvironmentStringsW(const WCHAR *, WCHAR *, u32);
API int __stdcall CreateProcessW(const WCHAR *, WCHAR *, void *, void *, int, u32, void *, const WCHAR *, void *, void *);
API u32 __stdcall GetModuleFileNameW(HANDLE, WCHAR *, u32);
API u32 __stdcall GetWindowsDirectoryW(WCHAR *, u32);
API u32 __stdcall GetSystemDirectoryW(WCHAR *, u32);
API u32 __stdcall GetCurrentProcessId();
API int __stdcall CreateDirectoryW(const WCHAR *, void *);
API int __stdcall CreateDirectoryA(const char *, void *);
API HANDLE __stdcall CreateFileA(const char *, u32, u32, void *, u32, u32, HANDLE);
API int __stdcall DeleteFileA(const char *);
API int __stdcall RemoveDirectoryA(const char *);
API int __stdcall RemoveDirectoryW(const WCHAR *);
API u32 __stdcall GetFileAttributesW(const WCHAR *);
API int __stdcall GetFileAttributesExW(const WCHAR *, u32, void *);
API int __stdcall SetFileAttributesW(const WCHAR *, u32);
API int __stdcall DeleteFileW(const WCHAR *);
API int __stdcall CopyFileW(const WCHAR *, const WCHAR *, int);
API int __stdcall MoveFileW(const WCHAR *, const WCHAR *);
API HANDLE __stdcall FindFirstFileW(const WCHAR *, void *);
API int __stdcall FindNextFileW(HANDLE, void *);
API int __stdcall FindClose(HANDLE);

API int __stdcall RegCreateKeyExA(HKEY, const char *, u32, char *, u32, u32, void *, HKEY *, u32 *);
API int __stdcall RegCreateKeyExW(HKEY, const WCHAR *, u32, WCHAR *, u32, u32, void *, HKEY *, u32 *);
API int __stdcall RegOpenKeyExA(HKEY, const char *, u32, u32, HKEY *);
API int __stdcall RegSetValueExA(HKEY, const char *, u32, u32, const BYTE *, u32);
API int __stdcall RegSetValueExW(HKEY, const WCHAR *, u32, u32, const BYTE *, u32);
API int __stdcall RegQueryValueExA(HKEY, const char *, u32 *, u32 *, BYTE *, u32 *);
API int __stdcall RegQueryValueExW(HKEY, const WCHAR *, u32 *, u32 *, BYTE *, u32 *);
API int __stdcall RegGetValueA(HKEY, const char *, const char *, u32, u32 *, void *, u32 *);
API int __stdcall RegGetValueW(HKEY, const WCHAR *, const WCHAR *, u32, u32 *, void *, u32 *);
API int __stdcall RegDeleteValueA(HKEY, const char *);
API int __stdcall RegDeleteValueW(HKEY, const WCHAR *);
API int __stdcall RegDeleteKeyA(HKEY, const char *);
API int __stdcall RegDeleteKeyW(HKEY, const WCHAR *);
API int __stdcall RegDeleteKeyExA(HKEY, const char *, u32, u32);
API int __stdcall RegDeleteKeyExW(HKEY, const WCHAR *, u32, u32);
API int __stdcall RegSetValueW(HKEY, const WCHAR *, u32, const WCHAR *, u32);
API int __stdcall RegEnumKeyExW(HKEY, u32, WCHAR *, u32 *, u32 *, WCHAR *, u32 *, void *);
API int __stdcall RegEnumValueW(HKEY, u32, WCHAR *, u32 *, u32 *, u32 *, BYTE *, u32 *);
API int __stdcall RegCloseKey(HKEY);

API int __stdcall SHGetFolderPathA(HWND, int, HANDLE, u32, char *);
API int __stdcall SHGetFolderPathW(HWND, int, HANDLE, u32, WCHAR *);
API int __stdcall SHGetSpecialFolderPathA(HWND, char *, int, int);
API int __stdcall SHGetSpecialFolderPathW(HWND, WCHAR *, int, int);
API int __stdcall SHCreateDirectoryExW(HWND, const WCHAR *, void *);
API int __stdcall SHGetKnownFolderPath(const void *, u32, void *, WCHAR **);
API int __stdcall SHGetPathFromIDListA(const void *, char *);
API int __stdcall SHGetSpecialFolderLocation(HWND, int, const void **);
API int __stdcall SHGetPathFromIDListW(const void *, WCHAR *);
API void __stdcall CoTaskMemFree(void *);

struct FileTime { u32 low, high; };
struct FileAttributeData { u32 attributes; FileTime creation, access, write; u32 size_high, size_low; };
struct FindData {
    u32 attributes;
    FileTime creation, access, write;
    u32 size_high, size_low, reserved0, reserved1;
    WCHAR name[260];
    WCHAR alternate[14];
};
static_assert(sizeof(FileAttributeData) == 36, "WIN32_FILE_ATTRIBUTE_DATA is 36 bytes on Windows");
static_assert(sizeof(FindData) == 592, "WIN32_FIND_DATAW is 592 bytes on Windows");

enum : u32 {
    GENERIC_READ = 0x80000000u, GENERIC_WRITE = 0x40000000u,
    CREATE_ALWAYS = 2, OPEN_EXISTING = 3, FILE_SHARE_READ = 1,
    INVALID_FILE_ATTRIBUTES = 0xffffffffu,
    FILE_ATTRIBUTE_READONLY = 1, FILE_ATTRIBUTE_HIDDEN = 2, FILE_ATTRIBUTE_SYSTEM = 4,
    FILE_ATTRIBUTE_DIRECTORY = 0x10, FILE_ATTRIBUTE_NORMAL = 0x80,
    ERROR_SUCCESS = 0, ERROR_FILE_NOT_FOUND = 2, ERROR_PATH_NOT_FOUND = 3, ERROR_ACCESS_DENIED = 5,
    ERROR_NO_MORE_FILES = 18, ERROR_FILE_EXISTS = 80, ERROR_DIR_NOT_EMPTY = 145, ERROR_MORE_DATA = 234,
    ERROR_NO_MORE_ITEMS = 259, ERROR_UNSUPPORTED_TYPE = 1630, ERROR_NOT_SUPPORTED = 50, ERROR_INVALID_PARAMETER = 87,
    ERROR_INVALID_HANDLE = 6,
    KEY_ALL_ACCESS = 0xf003fu, KEY_READ = 0x20019u,
    REG_SZ = 1, REG_EXPAND_SZ = 2, REG_BINARY = 3, REG_DWORD = 4,
    RRF_RT_REG_EXPAND_SZ = 4, RRF_SUBKEY_WOW6464KEY = 0x10000, RRF_SUBKEY_WOW6432KEY = 0x20000,
    RRF_NOEXPAND = 0x10000000, RRF_ZEROONFAILURE = 0x20000000,
    KEY_WOW64_32KEY = 0x200, KEY_WOW64_64KEY = 0x100,
    RRF_RT_REG_SZ = 2, RRF_RT_REG_BINARY = 8, RRF_RT_DWORD = 0x18, RRF_RT_ANY = 0xffff,
    CSIDL_PERSONAL = 5, CSIDL_APPDATA = 0x1a, CSIDL_PROFILE = 0x28, CSIDL_DESKTOP = 0,
};

struct Guid { u32 a; unsigned short b, c; BYTE d[8]; };
static_assert(sizeof(Guid) == 16, "a GUID is 16 bytes");
static const Guid FOLDERID_Desktop = {0xb4bfcc3a, 0xdb2c, 0x424c, {0xb0, 0x29, 0x7f, 0xe9, 0x9a, 0x87, 0xc6, 0x41}};
static const Guid FOLDERID_Documents = {0xfdd39ad0, 0x238f, 0x46af, {0xad, 0xb4, 0x6c, 0x85, 0x48, 0x03, 0x69, 0xc7}};
static const Guid FOLDERID_RoamingAppData = {0x3eb685db, 0x65f9, 0x4cf6, {0xa0, 0x3a, 0xe3, 0xef, 0x65, 0x72, 0x9f, 0x3d}};
static const Guid FOLDERID_LocalAppDataLow = {0xa520a1a4, 0x1780, 0x4ff6, {0xbd, 0x18, 0x16, 0x73, 0x43, 0xc5, 0xaf, 0x16}};
static const Guid FOLDERID_Profile = {0x5e6c858f, 0x0e22, 0x4760, {0x9a, 0xfe, 0xea, 0x33, 0x17, 0xb6, 0x71, 0x73}};
static const Guid FOLDERID_Unknown = {0x12345678, 0x9abc, 0xdef0, {1, 2, 3, 4, 5, 6, 7, 8}};
struct ProcessInfo { HANDLE process, thread; u32 process_id, thread_id; };
static_assert(sizeof(ProcessInfo) == 16, "PROCESS_INFORMATION is 16 bytes");

static const HANDLE BAD_HANDLE = (HANDLE)0xffffffffu;
static const HKEY HKCU = (HKEY)0x80000001u;
#define WIDE(text) ((const WCHAR *)(text))

static void check(const char *what, bool ok)
{
    say(what, ok);
    if (!ok) say_number("        last error 0x", GetLastError());
}

static u32 wlen(const WCHAR *text)
{
    const volatile WCHAR *p = text;
    u32 length = 0;
    while (p[length]) ++length;
    return length;
}
static u32 alen(const char *text)
{
    const volatile char *p = text;
    u32 length = 0;
    while (p[length]) ++length;
    return length;
}
static bool failed(int hr) { return (static_cast<u32>(hr) & 0x80000000u) != 0; }
static void wcopy(WCHAR *to, const WCHAR *from)
{
    const volatile WCHAR *p = from;
    u32 i = 0;
    while (p[i]) {
        to[i] = p[i];
        ++i;
    }
    to[i] = 0;
}
static void wcat(WCHAR *to, const WCHAR *from) { wcopy(to + wlen(to), from); }
static void wcat_ascii(WCHAR *to, const char *from)
{
    const volatile char *p = from;
    WCHAR *end = to + wlen(to);
    u32 i = 0;
    while (p[i]) {
        end[i] = (WCHAR)(unsigned char)p[i];
        ++i;
    }
    end[i] = 0;
}
static void wcat_u32(WCHAR *to, u32 value)
{
    char digits[12];
    int count = 0;
    do {
        digits[count++] = (char)('0' + value % 10);
        value /= 10;
    } while (value);
    WCHAR *end = to + wlen(to);
    while (count) *end++ = (WCHAR)digits[--count];
    *end = 0;
}
static void acat_ascii(char *to, const char *from)
{
    const volatile char *p = from, *scan = to;
    u32 length = 0;
    while (scan[length]) ++length;
    char *end = to + length;
    u32 i = 0;
    while (p[i]) {
        end[i] = p[i];
        ++i;
    }
    end[i] = 0;
}
static void acat_u32(char *to, u32 value)
{
    char digits[12];
    int count = 0;
    do {
        digits[count++] = (char)('0' + value % 10);
        value /= 10;
    } while (value);
    const volatile char *scan = to;
    u32 length = 0;
    while (scan[length]) ++length;
    char *end = to + length;
    while (count) *end++ = digits[--count];
    *end = 0;
}
static bool weq(const WCHAR *a, const WCHAR *b)
{
    const volatile WCHAR *x = a, *y = b;
    u32 i = 0;
    while (x[i] && x[i] == y[i]) ++i;
    return x[i] == y[i];
}
static bool same_bytes(const void *a, const void *b, u32 size)
{
    const volatile BYTE *x = (const volatile BYTE *)a, *y = (const volatile BYTE *)b;
    for (u32 i = 0; i < size; ++i) if (x[i] != y[i]) return false;
    return true;
}

static WCHAR root[520], temp_path[520], name1[64], name2[64];
static WCHAR file_path[520], file2_path[520], copy_path_w[520], moved_path_w[520], wildcard_path_w[520];
static WCHAR missing_path_w[520], module_path_w[520], directory_path_w[520], folder_path[520];
static WCHAR path_w[260], path2_w[260], bad_w[260];

static void files()
{
    u32 length = GetTempPathW(520, temp_path);
    check("GetTempPathW gives a folder", length > 0 && wlen(temp_path) == length && temp_path[length - 1] == '\\' && temp_path[1] == ':');
    wcopy(root, temp_path);
    wcat_ascii(root, "hp_win32_");
    wcat_u32(root, GetCurrentProcessId());
    check("CreateDirectoryW", CreateDirectoryW(root, nullptr) && (GetFileAttributesW(root) & FILE_ATTRIBUTE_DIRECTORY));

    wcopy(name1, WIDE(u"caf\u00e9-\u65e5\u672c.txt"));
    wcopy(name2, WIDE(u"second.txt"));
    WCHAR *file = file_path, *file2 = file2_path, *copy_path = copy_path_w, *moved = moved_path_w, *wildcard = wildcard_path_w;
    wcopy(file, root);
    wcat_ascii(file, "\\");
    wcat(file, name1);
    wcopy(file2, root);
    wcat_ascii(file2, "\\");
    wcat(file2, name2);

    HANDLE handle = CreateFileW(file, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    check("CreateFileW with a unicode name", handle != BAD_HANDLE);
    if (handle != BAD_HANDLE) {
        u32 written = 0;
        check("WriteFile", WriteFile(handle, "hello", 5, &written, nullptr) && written == 5);
        CloseHandle(handle);
    }
    check("GetFileAttributesW finds the file", GetFileAttributesW(file) != INVALID_FILE_ATTRIBUTES);
    FileAttributeData attributes = {};
    check("GetFileAttributesExW", GetFileAttributesExW(file, 0, &attributes) && attributes.size_low == 5 && attributes.size_high == 0);
    handle = CreateFileW(file, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    char text[16] = {};
    u32 got = 0;
    check("ReadFile", handle != BAD_HANDLE && ReadFile(handle, text, 5, &got, nullptr) && got == 5 && same_bytes(text, "hello", 5));
    if (handle != BAD_HANDLE) CloseHandle(handle);

    handle = CreateFileW(file2, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    check("CreateFileW a second file", handle != BAD_HANDLE);
    if (handle != BAD_HANDLE) CloseHandle(handle);

    wcopy(wildcard, root);
    wcat_ascii(wildcard, "\\*.txt");
    FindData found = {};
    HANDLE find = FindFirstFileW(wildcard, &found);
    bool listed = find != BAD_HANDLE, seen1 = false, seen2 = false, ended = false;
    u32 count = 0;
    if (listed) {
        do {
            ++count;
            if (weq(found.name, name1)) seen1 = true;
            if (weq(found.name, name2)) seen2 = true;
        } while (FindNextFileW(find, &found));
        ended = GetLastError() == ERROR_NO_MORE_FILES;
        FindClose(find);
    }
    check("FindFirstFileW and FindNextFileW list the folder", listed && count == 2 && seen1 && seen2 && ended);

    check("SetFileAttributesW read-only", SetFileAttributesW(file, FILE_ATTRIBUTE_READONLY) &&
          (GetFileAttributesW(file) & FILE_ATTRIBUTE_READONLY));
    check("DeleteFileW refuses a read-only file", !DeleteFileW(file) && GetLastError() == ERROR_ACCESS_DENIED);
    check("SetFileAttributesW clears read-only", SetFileAttributesW(file, FILE_ATTRIBUTE_NORMAL) &&
          !(GetFileAttributesW(file) & FILE_ATTRIBUTE_READONLY));
    check("SetFileAttributesW stores hidden and system",
          SetFileAttributesW(file, FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM) &&
          (GetFileAttributesW(file) & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) == (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM));
    SetFileAttributesW(file, FILE_ATTRIBUTE_NORMAL);

    wcopy(copy_path, root);
    wcat_ascii(copy_path, "\\copy.txt");
    wcopy(moved, root);
    wcat_ascii(moved, "\\moved.txt");
    check("CopyFileW", CopyFileW(file, copy_path, 1));
    check("CopyFileW refuses to replace", !CopyFileW(file, copy_path, 1) && GetLastError() == ERROR_FILE_EXISTS);
    check("CopyFileW replaces when asked", CopyFileW(file, copy_path, 0));
    check("MoveFileW", MoveFileW(copy_path, moved) && GetFileAttributesW(moved) != INVALID_FILE_ATTRIBUTES &&
          GetFileAttributesW(copy_path) == INVALID_FILE_ATTRIBUTES);

    check("RemoveDirectoryW refuses a full folder", !RemoveDirectoryW(root) && GetLastError() == ERROR_DIR_NOT_EMPTY);
    check("DeleteFileW removes files", DeleteFileW(file) && DeleteFileW(file2) && DeleteFileW(moved));
    check("RemoveDirectoryW removes the folder", RemoveDirectoryW(root));

    WCHAR *missing = missing_path_w;
    wcopy(missing, temp_path);
    wcat_ascii(missing, "hp_missing_");
    wcat_u32(missing, GetCurrentProcessId());
    wcat_ascii(missing, ".txt");
    SetLastError(0);
    handle = CreateFileW(missing, GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    check("CreateFileW on a missing file fails", handle == BAD_HANDLE && GetLastError() == ERROR_FILE_NOT_FOUND);
    SetLastError(0);
    check("GetFileAttributesW on a missing file fails", GetFileAttributesW(missing) == INVALID_FILE_ATTRIBUTES &&
          GetLastError() == ERROR_FILE_NOT_FOUND);
    SetLastError(0);
    check("SetFileAttributesW on a missing file fails", !SetFileAttributesW(missing, FILE_ATTRIBUTE_NORMAL) &&
          GetLastError() == ERROR_FILE_NOT_FOUND);
    SetLastError(0);
    check("DeleteFileW on a missing file fails", !DeleteFileW(missing) && GetLastError() == ERROR_FILE_NOT_FOUND);
    SetLastError(0);
    check("CopyFileW on a missing file fails", !CopyFileW(missing, copy_path, 0) && GetLastError() == ERROR_FILE_NOT_FOUND);
    SetLastError(0);
    check("MoveFileW on a missing file fails", !MoveFileW(missing, moved) && GetLastError() == ERROR_FILE_NOT_FOUND);
    SetLastError(0);
    wcopy(wildcard, root);
    wcat_ascii(wildcard, "\\*.txt");
    find = FindFirstFileW(wildcard, &found);
    check("FindFirstFileW on a missing folder fails", find == BAD_HANDLE &&
          (GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND));

    WCHAR *module = module_path_w, *directory = directory_path_w;
    u32 made = GetModuleFileNameW(nullptr, module, 520);
    check("GetModuleFileNameW", made > 0 && wlen(module) == made && module[1] == ':');
    made = GetSystemDirectoryW(directory, 520);
    check("GetSystemDirectoryW", made > 0 && wlen(directory) == made && directory[made - 1] == '\\');
    made = GetWindowsDirectoryW(directory, 520);
    check("GetWindowsDirectoryW", made > 0 && wlen(directory) == made && directory[made - 1] == '\\');
}

static void registry()
{
    u32 pid = GetCurrentProcessId();
    char key_path[80] = "Software\\HomeportWin32Test_";
    acat_u32(key_path, pid);
    char wide_path_ascii[80] = "Software\\HomeportWin32TestW_";
    acat_u32(wide_path_ascii, pid);
    WCHAR wide_key[80];
    wide_key[0] = 0;
    wcat_ascii(wide_key, wide_path_ascii);

    HKEY key = nullptr, key2 = nullptr;
    u32 disposition = 0;
    check("RegCreateKeyExA creates a key", RegCreateKeyExA(HKCU, key_path, 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &key, &disposition) == ERROR_SUCCESS &&
          key && disposition == 1);
    check("RegCreateKeyExA opens an existing key", RegCreateKeyExA(HKCU, key_path, 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &key2, &disposition) == ERROR_SUCCESS &&
          key2 && disposition == 2);
    if (key2) RegCloseKey(key2);

    const char *hello = "hello";
    const BYTE bytes[3] = {0, 1, 0xff};
    u32 number = 0x11223344u;
    check("RegSetValueExA writes a string", RegSetValueExA(key, "Text", 0, REG_SZ, (const BYTE *)hello, 6) == ERROR_SUCCESS);
    check("RegSetValueExA writes binary", RegSetValueExA(key, "Bytes", 0, REG_BINARY, bytes, 3) == ERROR_SUCCESS);
    check("RegSetValueExA writes a DWORD", RegSetValueExA(key, "Number", 0, REG_DWORD, (const BYTE *)&number, 4) == ERROR_SUCCESS);

    u32 type = 0, size = 0;
    check("RegQueryValueExA reports the string size and type", RegQueryValueExA(key, "Text", nullptr, &type, nullptr, &size) == ERROR_SUCCESS &&
          type == REG_SZ && size == 6);
    char text[16] = {};
    size = sizeof text;
    check("RegQueryValueExA reads the string", RegQueryValueExA(key, "Text", nullptr, nullptr, (BYTE *)text, &size) == ERROR_SUCCESS &&
          size == 6 && same_bytes(text, "hello\0", 6));

    type = 0;
    size = 0;
    check("RegGetValueA reports the string size and type", RegGetValueA(key, nullptr, "Text", RRF_RT_REG_SZ, &type, nullptr, &size) == ERROR_SUCCESS &&
          type == REG_SZ && size == 6);
    char limited[4] = {'x', 'x', 'x', 'x'};
    size = sizeof limited;
    check("RegGetValueA reports a small buffer", RegGetValueA(key, nullptr, "Text", RRF_RT_REG_SZ, &type, limited, &size) == ERROR_MORE_DATA &&
          size == 6 && limited[0] == 'x' && limited[3] == 'x');
    char got_text[16] = {};
    size = sizeof got_text;
    check("RegGetValueA reads the string", RegGetValueA(key, nullptr, "Text", RRF_RT_REG_SZ, &type, got_text, &size) == ERROR_SUCCESS &&
          type == REG_SZ && size == 6 && same_bytes(got_text, "hello\0", 6));
    size = sizeof got_text;
    check("RegGetValueA opens a subkey", RegGetValueA(HKCU, key_path, "Text", RRF_RT_REG_SZ, &type, got_text, &size) == ERROR_SUCCESS &&
          type == REG_SZ && size == 6 && same_bytes(got_text, "hello\0", 6));

    check("RegSetValueExA stores a string without its ending zero", RegSetValueExA(key, "Bare", 0, REG_SZ, (const BYTE *)"abc", 3) == ERROR_SUCCESS);
    char bare[8] = {};
    size = sizeof bare;
    type = 0;
    check("RegGetValueA ends a string", RegGetValueA(key, nullptr, "Bare", RRF_RT_REG_SZ, &type, bare, &size) == ERROR_SUCCESS &&
          type == REG_SZ && size == 4 && same_bytes(bare, "abc\0", 4));

    size = 0;
    type = 0;
    check("RegGetValueA reports the binary size and type", RegGetValueA(key, nullptr, "Bytes", RRF_RT_REG_BINARY, &type, nullptr, &size) == ERROR_SUCCESS &&
          type == REG_BINARY && size == 3);
    BYTE got_bytes[8] = {};
    size = sizeof got_bytes;
    check("RegGetValueA reads binary", RegGetValueA(key, nullptr, "Bytes", RRF_RT_REG_BINARY, &type, got_bytes, &size) == ERROR_SUCCESS &&
          size == 3 && same_bytes(got_bytes, bytes, 3));
    check("RegGetValueA checks the type", RegGetValueA(key, nullptr, "Bytes", RRF_RT_REG_SZ, &type, got_bytes, &size) == ERROR_UNSUPPORTED_TYPE);

    u32 got_number = 0;
    size = sizeof got_number;
    type = 0;
    check("RegGetValueA reads a DWORD", RegGetValueA(key, nullptr, "Number", RRF_RT_DWORD, &type, &got_number, &size) == ERROR_SUCCESS &&
          type == REG_DWORD && size == 4 && got_number == number);
    size = 0;
    check("RegGetValueA on a missing value", RegGetValueA(key, nullptr, "Missing", RRF_RT_ANY, &type, nullptr, &size) == ERROR_FILE_NOT_FOUND);
    check("RegGetValueA on a missing subkey", RegGetValueA(HKCU, "Software\\HomeportWin32NoSuchKey", "Text", RRF_RT_ANY, &type, nullptr, &size) == ERROR_FILE_NOT_FOUND);

    HKEY missing_key = nullptr;
    check("RegOpenKeyExA on a missing key", RegOpenKeyExA(HKCU, "Software\\HomeportWin32NoSuchKey", 0, KEY_READ, &missing_key) == ERROR_FILE_NOT_FOUND && !missing_key);

    HKEY wkey = nullptr, wkey2 = nullptr;
    check("RegCreateKeyExW creates a key", RegCreateKeyExW(HKCU, wide_key, 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &wkey, &disposition) == ERROR_SUCCESS &&
          wkey && disposition == 1);
    check("RegCreateKeyExW opens an existing key", RegCreateKeyExW(HKCU, wide_key, 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &wkey2, &disposition) == ERROR_SUCCESS &&
          wkey2 && disposition == 2);
    if (wkey2) RegCloseKey(wkey2);

    const WCHAR *wide_text = WIDE(u"caf\u00e9");
    u32 wide_bytes = (wlen(wide_text) + 1) * 2;
    check("RegSetValueExW writes a wide string", RegSetValueExW(wkey, WIDE(u"Wide"), 0, REG_SZ, (const BYTE *)wide_text, wide_bytes) == ERROR_SUCCESS);
    u32 wnum = 0x55667788u;
    check("RegSetValueExW writes a DWORD", RegSetValueExW(wkey, WIDE(u"Num"), 0, REG_DWORD, (const BYTE *)&wnum, 4) == ERROR_SUCCESS);

    u32 wtype = 0, wsize = 0;
    check("RegQueryValueExW reports the size and type", RegQueryValueExW(wkey, WIDE(u"Wide"), nullptr, &wtype, nullptr, &wsize) == ERROR_SUCCESS &&
          wtype == REG_SZ && wsize == wide_bytes);
    WCHAR wbuf[16] = {};
    wsize = 8;
    check("RegQueryValueExW reports a small buffer", RegQueryValueExW(wkey, WIDE(u"Wide"), nullptr, &wtype, (BYTE *)wbuf, &wsize) == ERROR_MORE_DATA &&
          wsize == wide_bytes);
    wsize = sizeof wbuf;
    check("RegQueryValueExW reads a wide string", RegQueryValueExW(wkey, WIDE(u"Wide"), nullptr, &wtype, (BYTE *)wbuf, &wsize) == ERROR_SUCCESS &&
          wtype == REG_SZ && wsize == wide_bytes && weq(wbuf, wide_text));

    char acp_text[16] = {};
    u32 acp_size = sizeof acp_text, acp_type = 0;
    check("RegQueryValueExA reads a value written wide", RegQueryValueExA(wkey, "Wide", nullptr, &acp_type, (BYTE *)acp_text, &acp_size) == ERROR_SUCCESS &&
          acp_type == REG_SZ && acp_size == 5 && acp_text[0] == 'c' && acp_text[2] == 'f' && acp_text[3] == (char)0xe9 && acp_text[4] == 0);

    u32 got_wnum = 0;
    wsize = sizeof got_wnum;
    wtype = 0;
    check("RegQueryValueExW reads a DWORD", RegQueryValueExW(wkey, WIDE(u"Num"), nullptr, &wtype, (BYTE *)&got_wnum, &wsize) == ERROR_SUCCESS &&
          wtype == REG_DWORD && wsize == 4 && got_wnum == wnum);

    WCHAR wgot[16] = {};
    wsize = sizeof wgot;
    wtype = 0;
    check("RegGetValueW reads a string", RegGetValueW(wkey, nullptr, WIDE(u"Wide"), RRF_RT_REG_SZ, &wtype, wgot, &wsize) == ERROR_SUCCESS &&
          wtype == REG_SZ && wsize == wide_bytes && weq(wgot, wide_text));
    wsize = sizeof wgot;
    wtype = 0;
    check("RegGetValueW opens a subkey", RegGetValueW(HKCU, wide_key, WIDE(u"Wide"), RRF_RT_REG_SZ, &wtype, wgot, &wsize) == ERROR_SUCCESS &&
          wtype == REG_SZ && wsize == wide_bytes && weq(wgot, wide_text));
    wsize = 0;
    check("RegGetValueW on a missing value", RegGetValueW(wkey, nullptr, WIDE(u"Missing"), RRF_RT_ANY, &wtype, nullptr, &wsize) == ERROR_FILE_NOT_FOUND);

    HKEY child = nullptr;
    check("RegCreateKeyExW makes a child key", RegCreateKeyExW(wkey, WIDE(u"Child"), 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &child, &disposition) == ERROR_SUCCESS &&
          child && disposition == 1);
    if (child) RegCloseKey(child);
    WCHAR child_name[64] = {};
    u32 child_size = 64;
    check("RegEnumKeyExW lists the child", RegEnumKeyExW(wkey, 0, child_name, &child_size, nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS &&
          weq(child_name, WIDE(u"Child")) && child_size == 5);
    child_size = 64;
    check("RegEnumKeyExW stops", RegEnumKeyExW(wkey, 1, child_name, &child_size, nullptr, nullptr, nullptr, nullptr) == ERROR_NO_MORE_ITEMS);
    check("RegDeleteKeyW keeps a key with children", RegDeleteKeyW(HKCU, wide_key) == ERROR_ACCESS_DENIED);

    bool seen_wide = false, seen_num = false, enum_ok = true;
    u32 values = 0;
    for (u32 index = 0;; ++index) {
        WCHAR name[64] = {};
        u32 name_size = 64, value_type = 0, data_size = 0;
        int result = RegEnumValueW(wkey, index, name, &name_size, nullptr, &value_type, nullptr, &data_size);
        if (result == ERROR_NO_MORE_ITEMS) break;
        if (result != ERROR_SUCCESS) {
            enum_ok = false;
            break;
        }
        ++values;
        if (weq(name, WIDE(u"Wide")) && value_type == REG_SZ && data_size == wide_bytes) seen_wide = true;
        if (weq(name, WIDE(u"Num")) && value_type == REG_DWORD && data_size == 4) seen_num = true;
    }
    check("RegEnumValueW lists the values", enum_ok && values == 2 && seen_wide && seen_num);
    WCHAR value_name[64] = {}, value_data[16] = {};
    u32 value_name_size = 64, value_type = 0, value_size = sizeof value_data;
    check("RegEnumValueW reads value data", RegEnumValueW(wkey, 0, value_name, &value_name_size, nullptr, &value_type, (BYTE *)value_data, &value_size) == ERROR_SUCCESS &&
          weq(value_name, WIDE(u"Wide")) && value_type == REG_SZ && value_size == wide_bytes && weq(value_data, wide_text));

    check("RegDeleteValueW", RegDeleteValueW(wkey, WIDE(u"Wide")) == ERROR_SUCCESS && RegDeleteValueW(wkey, WIDE(u"Wide")) == ERROR_FILE_NOT_FOUND);
    check("RegDeleteKeyW removes the child", RegDeleteKeyW(wkey, WIDE(u"Child")) == ERROR_SUCCESS);
    RegDeleteValueW(wkey, WIDE(u"Num"));
    check("RegCloseKey", RegCloseKey(wkey) == ERROR_SUCCESS);
    check("RegDeleteKeyW removes the key", RegDeleteKeyW(HKCU, wide_key) == ERROR_SUCCESS && RegDeleteKeyW(HKCU, wide_key) == ERROR_FILE_NOT_FOUND);

    check("RegDeleteValueA", RegDeleteValueA(key, "Text") == ERROR_SUCCESS && RegDeleteValueA(key, "Text") == ERROR_FILE_NOT_FOUND);
    RegDeleteValueA(key, "Bytes");
    RegDeleteValueA(key, "Number");
    RegDeleteValueA(key, "Bare");
    check("RegCloseKey", RegCloseKey(key) == ERROR_SUCCESS);
    check("RegDeleteKeyA", RegDeleteKeyA(HKCU, key_path) == ERROR_SUCCESS && RegDeleteKeyA(HKCU, key_path) == ERROR_FILE_NOT_FOUND);
}

static void paths()
{
    u32 length = GetTempPathW(520, temp_path);
    if (length == 0 || length >= 500) {
        check("paths setup", false);
        return;
    }
    u32 pid = GetCurrentProcessId();
    static WCHAR temp_name[520]; temp_name[0] = 0;
    u32 unique = GetTempFileNameW(temp_path, WIDE(u"hp"), 0, temp_name);
    check("GetTempFileNameW makes a temp name", unique != 0 && wlen(temp_name) > 4);
    check("GetTempFileNameW creates the file", GetFileAttributesW(temp_name) != INVALID_FILE_ATTRIBUTES);
    check("GetTempFileNameW file can be removed", DeleteFileW(temp_name));

    static WCHAR longdir[520], longfile[520], lower[520], result[520];
    wcopy(longdir, temp_path);
    wcat_ascii(longdir, "HpWin32LongCase_");
    wcat_u32(longdir, pid);
    check("long path setup folder", CreateDirectoryW(longdir, nullptr));
    wcopy(longfile, longdir);
    wcat_ascii(longfile, "\\MixedCaseFile.TXT");
    HANDLE handle = CreateFileW(longfile, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    check("long path setup file", handle != BAD_HANDLE);
    if (handle != BAD_HANDLE) CloseHandle(handle);
    u32 full = wlen(longfile);
    for (u32 i = 0; i <= full; ++i) {
        WCHAR ch = longfile[i];
        lower[i] = ch >= 'A' && ch <= 'Z' ? (WCHAR)(ch + 32) : ch;
    }
    check("GetLongPathNameW reports the needed size", GetLongPathNameW(lower, nullptr, 0) == full + 1);
    u32 got = GetLongPathNameW(lower, result, 520);
    check("GetLongPathNameW restores the stored case", got == full && weq(result, longfile));
    WCHAR small[4] = {'x', 'x', 'x', 0};
    got = GetLongPathNameW(lower, small, 4);
    check("GetLongPathNameW reports a small buffer", got == full + 1 && small[0] == 'x');
    got = GetShortPathNameW(lower, result, 520);
    check("GetShortPathNameW gives the name of MS-DOS", got && got < full && result[got - 12] == 'M' && result[got - 6] == '~' && result[got - 5] == '1' && GetFileAttributesW(result) != INVALID_FILE_ATTRIBUTES);
    static WCHAR again[520];
    check("and back", GetLongPathNameW(result, again, 520) == full && weq(again, longfile));

    static WCHAR missing_long[520];
    wcopy(missing_long, temp_path);
    wcat_ascii(missing_long, "hp_long_missing_");
    wcat_u32(missing_long, pid);
    wcat_ascii(missing_long, "_missing.dat");
    SetLastError(0);
    check("GetLongPathNameW on a missing path fails", GetLongPathNameW(missing_long, result, 520) == 0 &&
          (GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND));
    SetLastError(0);
    check("GetShortPathNameW on a missing path fails", GetShortPathNameW(missing_long, result, 520) == 0 &&
          (GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND));

    static char temp_a[520], dir_a[520], file_a[520], lower_a[520], result_a[520];
    temp_a[0] = dir_a[0] = file_a[0] = lower_a[0] = result_a[0] = 0;
    if (GetTempPathA(520, temp_a) == 0 || alen(temp_a) >= 480) {
        check("path A setup", false);
    } else {
        acat_ascii(dir_a, temp_a);
        acat_ascii(dir_a, "HPWIN32A_");
        acat_u32(dir_a, pid);
        check("long path A setup folder", CreateDirectoryA(dir_a, nullptr));
        acat_ascii(file_a, dir_a);
        acat_ascii(file_a, "\\MixedA.TXT");
        handle = CreateFileA(file_a, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
        check("long path A setup file", handle != BAD_HANDLE);
        if (handle != BAD_HANDLE) CloseHandle(handle);
        u32 full_a = alen(file_a);
        for (u32 i = 0; i <= full_a; ++i) {
            char ch = file_a[i];
            lower_a[i] = ch >= 'A' && ch <= 'Z' ? (char)(ch + 32) : ch;
        }
        got = GetLongPathNameA(lower_a, result_a, 520);
        check("GetLongPathNameA restores the stored case", got == full_a && same_bytes(result_a, file_a, full_a + 1));
        got = GetShortPathNameA(lower_a, result_a, 520);
        check("GetShortPathNameA keeps a short name", got && got <= full_a && same_bytes(result_a + got - 10, "MixedA.TXT", 11));
        DeleteFileA(file_a);
        RemoveDirectoryA(dir_a);
    }
    DeleteFileW(longfile);
    check("long path cleanup", RemoveDirectoryW(longdir));
}

static void registry_more()
{
    u32 pid = GetCurrentProcessId();
    char key_path[96] = "Software\\HomeportWin32More_";
    acat_u32(key_path, pid);
    HKEY key = nullptr;
    u32 disposition = 0;
    check("registry_more key", RegCreateKeyExA(HKCU, key_path, 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &key, &disposition) == ERROR_SUCCESS && key);

    const char *expanded = "%HP_WIN32_EXPAND_A%\\tail";
    const char *hello = "hello";
    check("set expandable value", RegSetValueExA(key, "ExpandA", 0, REG_EXPAND_SZ, (const BYTE *)expanded, alen(expanded) + 1) == ERROR_SUCCESS);
    check("set plain value", RegSetValueExA(key, "Text", 0, REG_SZ, (const BYTE *)hello, 6) == ERROR_SUCCESS);
    check("SetEnvironmentVariableA", SetEnvironmentVariableA("HP_WIN32_EXPAND_A", "varA"));

    u32 type = 0, size = 0;
    char text[64] = {};
    size = sizeof text;
    int result = RegGetValueA(key, nullptr, "ExpandA", RRF_RT_REG_SZ, &type, text, &size);
    check("RegGetValueA expands REG_EXPAND_SZ", result == ERROR_SUCCESS && type == REG_SZ &&
          size == alen("varA\\tail") + 1 && same_bytes(text, "varA\\tail", size));
    size = 0;
    type = 0;
    check("RegGetValueA expands with RRF_RT_ANY", RegGetValueA(key, nullptr, "ExpandA", RRF_RT_ANY, &type, nullptr, &size) == ERROR_SUCCESS &&
          type == REG_SZ && size == alen("varA\\tail") + 1);
    check("RegGetValueA refuses EXPAND_SZ when it expands to SZ",
          RegGetValueA(key, nullptr, "ExpandA", RRF_RT_REG_EXPAND_SZ, &type, text, &size) == ERROR_UNSUPPORTED_TYPE);
    size = sizeof text;
    type = 0;
    result = RegGetValueA(key, nullptr, "ExpandA", RRF_RT_REG_EXPAND_SZ | RRF_NOEXPAND, &type, text, &size);
    check("RegGetValueA RRF_NOEXPAND keeps the text and type", result == ERROR_SUCCESS && type == REG_EXPAND_SZ &&
          size == alen(expanded) + 1 && same_bytes(text, expanded, size));
    check("RegGetValueA RRF_NOEXPAND with RRF_RT_REG_SZ fails",
          RegGetValueA(key, nullptr, "ExpandA", RRF_RT_REG_SZ | RRF_NOEXPAND, &type, text, &size) == ERROR_UNSUPPORTED_TYPE);

    BYTE zeroed[8];
    for (u32 i = 0; i < 8; ++i) zeroed[i] = 0x5a;
    size = 8;
    result = RegGetValueA(key, nullptr, "Missing", RRF_RT_ANY | RRF_ZEROONFAILURE, &type, zeroed, &size);
    bool blank = true;
    for (u32 i = 0; i < 8; ++i) if (zeroed[i]) blank = false;
    check("RegGetValueA RRF_ZEROONFAILURE clears on a missing value", result == ERROR_FILE_NOT_FOUND && blank);
    char tiny[4] = {'x', 'x', 'x', 'x'};
    size = 4;
    result = RegGetValueA(key, nullptr, "Text", RRF_RT_REG_SZ | RRF_ZEROONFAILURE, &type, tiny, &size);
    check("RegGetValueA RRF_ZEROONFAILURE clears on a small buffer", result == ERROR_MORE_DATA && size == 6 &&
          tiny[0] == 0 && tiny[1] == 0 && tiny[2] == 0 && tiny[3] == 0);

    size = sizeof text;
    type = 0;
    check("RegGetValueA accepts WOW64 subkey flags",
          RegGetValueA(HKCU, key_path, "Text", RRF_RT_REG_SZ | RRF_SUBKEY_WOW6464KEY, &type, text, &size) == ERROR_SUCCESS &&
          same_bytes(text, "hello\0", 6));
    size = sizeof text;
    type = 0;
    check("RegGetValueA accepts the 32-bit WOW64 subkey flag",
          RegGetValueA(HKCU, key_path, "Text", RRF_RT_REG_SZ | RRF_SUBKEY_WOW6432KEY, &type, text, &size) == ERROR_SUCCESS);
    size = sizeof text;
    check("RegGetValueA refuses both WOW64 subkey flags",
          RegGetValueA(HKCU, key_path, "Text", RRF_RT_REG_SZ | RRF_SUBKEY_WOW6464KEY | RRF_SUBKEY_WOW6432KEY,
                       &type, text, &size) == ERROR_INVALID_PARAMETER);

    /* Wide expansion through the wide call. */
    char wide_ascii[96] = "Software\\HomeportWin32MoreW_";
    acat_u32(wide_ascii, pid);
    WCHAR wide_key[96];
    wide_key[0] = 0;
    wcat_ascii(wide_key, wide_ascii);
    HKEY wkey = nullptr;
    check("registry_more wide key", RegCreateKeyExW(HKCU, wide_key, 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &wkey, &disposition) == ERROR_SUCCESS && wkey);
    const WCHAR *expand_w = WIDE(u"%HP_WIN32_EXPAND_W%\\fin");
    check("set wide expandable value", RegSetValueExW(wkey, WIDE(u"ExpandW"), 0, REG_EXPAND_SZ, (const BYTE *)expand_w, (wlen(expand_w) + 1) * 2) == ERROR_SUCCESS);
    check("SetEnvironmentVariableW", SetEnvironmentVariableW(WIDE(u"HP_WIN32_EXPAND_W"), WIDE(u"caf\u00e9")));
    WCHAR wtext[64] = {};
    size = sizeof wtext;
    type = 0;
    result = RegGetValueW(wkey, nullptr, WIDE(u"ExpandW"), RRF_RT_REG_SZ, &type, wtext, &size);
    const WCHAR *expand_expected = WIDE(u"caf\u00e9\\fin");
    check("RegGetValueW expands REG_EXPAND_SZ", result == ERROR_SUCCESS && type == REG_SZ &&
          size == (wlen(expand_expected) + 1) * 2 && weq(wtext, expand_expected));
    size = sizeof wtext;
    type = 0;
    result = RegGetValueW(wkey, nullptr, WIDE(u"ExpandW"), RRF_RT_REG_EXPAND_SZ | RRF_NOEXPAND, &type, wtext, &size);
    check("RegGetValueW RRF_NOEXPAND keeps the text and type", result == ERROR_SUCCESS && type == REG_EXPAND_SZ &&
          size == (wlen(expand_w) + 1) * 2 && weq(wtext, expand_w));
    WCHAR wzero[8];
    for (u32 i = 0; i < 8; ++i) wzero[i] = 0x5a5a;
    size = sizeof wzero;
    result = RegGetValueW(wkey, nullptr, WIDE(u"Missing"), RRF_RT_ANY | RRF_ZEROONFAILURE, &type, wzero, &size);
    bool wblank = true;
    for (u32 i = 0; i < 8; ++i) if (wzero[i]) wblank = false;
    check("RegGetValueW RRF_ZEROONFAILURE clears on failure", result == ERROR_FILE_NOT_FOUND && wblank);

    /* RegSetValueW sets a default string and creates the key; cbData and type are checked. */
    char setw_ascii[96] = "Software\\HomeportWin32SetW_";
    acat_u32(setw_ascii, pid);
    WCHAR setw_key[96];
    setw_key[0] = 0;
    wcat_ascii(setw_key, setw_ascii);
    check("RegSetValueW creates the key and value", RegSetValueW(HKCU, setw_key, REG_SZ, WIDE(u"def caf\u00e9"), 999) == ERROR_SUCCESS);
    const WCHAR *setw_expected = WIDE(u"def caf\u00e9");
    size = sizeof wtext;
    type = 0;
    result = RegGetValueW(HKCU, setw_key, WIDE(u""), RRF_RT_REG_SZ, &type, wtext, &size);
    check("RegSetValueW stored the default string", result == ERROR_SUCCESS && type == REG_SZ &&
          size == (wlen(setw_expected) + 1) * 2 && weq(wtext, setw_expected));
    check("RegSetValueW refuses another type", RegSetValueW(HKCU, setw_key, REG_BINARY, WIDE(u"x"), 1) == ERROR_INVALID_PARAMETER);
    check("RegSetValueW refuses null data", RegSetValueW(HKCU, setw_key, REG_SZ, nullptr, 0) == ERROR_INVALID_PARAMETER);
    check("RegDeleteKeyW removes the RegSetValueW key", RegDeleteKeyW(HKCU, setw_key) == ERROR_SUCCESS);

    /* RegDeleteKeyExA/W, with a child keeping the parent alive first. */
    char del_ascii[96] = "Software\\HomeportWin32Del_";
    acat_u32(del_ascii, pid);
    HKEY del = nullptr;
    check("RegDeleteKeyEx create parent", RegCreateKeyExA(HKCU, del_ascii, 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &del, &disposition) == ERROR_SUCCESS && del);
    HKEY child = nullptr;
    check("RegDeleteKeyEx create child", RegCreateKeyExA(del, "Child", 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &child, &disposition) == ERROR_SUCCESS && child);
    if (child) RegCloseKey(child);
    if (del) RegCloseKey(del);
    check("RegDeleteKeyEx refuses a parent with children", RegDeleteKeyExA(HKCU, del_ascii, KEY_WOW64_64KEY, 0) == ERROR_ACCESS_DENIED);
    char child_ascii[120] = {};
    acat_ascii(child_ascii, del_ascii);
    acat_ascii(child_ascii, "\\Child");
    check("RegDeleteKeyExA removes the child", RegDeleteKeyExA(HKCU, child_ascii, KEY_WOW64_32KEY, 0) == ERROR_SUCCESS);
    WCHAR del_w[96];
    del_w[0] = 0;
    wcat_ascii(del_w, del_ascii);
    check("RegDeleteKeyExW removes the parent", RegDeleteKeyExW(HKCU, del_w, KEY_WOW64_64KEY, 0) == ERROR_SUCCESS &&
          RegDeleteKeyExW(HKCU, del_w, 0, 0) == ERROR_FILE_NOT_FOUND);
    check("RegDeleteKeyExA on a missing key", RegDeleteKeyExA(HKCU, del_ascii, 0, 0) == ERROR_FILE_NOT_FOUND);

    /* A program that is not there. Those that are there: programs.h. */
    ProcessInfo pinfo = {reinterpret_cast<HANDLE>(0x11111111u), reinterpret_cast<HANDLE>(0x22222222u), 0x33333333u, 0x44444444u};
    WCHAR wide_cmd[16] = {0x00e9, 'x', '.', 'e', 'x', 'e', 0};
    SetLastError(0);
    int made = CreateProcessW(WIDE(u"does_not_exist.exe"), wide_cmd, nullptr, nullptr, 0, 0, nullptr, nullptr, nullptr, &pinfo);
    check("CreateProcessW of a missing program", made == 0 && GetLastError() == ERROR_FILE_NOT_FOUND &&
          pinfo.process == nullptr && pinfo.thread == nullptr && pinfo.process_id == 0 && pinfo.thread_id == 0);
    SetLastError(0);
    check("CreateProcessW with no names fails as invalid", CreateProcessW(nullptr, nullptr, nullptr, nullptr, 0, 0, nullptr, nullptr, nullptr, nullptr) == 0 &&
          GetLastError() == ERROR_INVALID_PARAMETER);

    if (key) RegCloseKey(key);
    if (wkey) RegCloseKey(wkey);
    check("registry_more cleanup A", RegDeleteKeyA(HKCU, key_path) == ERROR_SUCCESS);
    check("registry_more cleanup W", RegDeleteKeyW(HKCU, wide_key) == ERROR_SUCCESS);
}

static void shell()
{
    char narrow[260] = {};
    check("SHGetFolderPathA", SHGetFolderPathA(nullptr, CSIDL_APPDATA, nullptr, 0, narrow) == 0 && narrow[0] != 0);
    check("SHGetFolderPathW", SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, path_w) == 0 && wlen(path_w) > 3 && path_w[1] == ':');
    const volatile char *letters = narrow;
    u32 narrow_length = 0;
    while (letters[narrow_length]) ++narrow_length;
    bool same = narrow_length == wlen(path_w);
    for (u32 i = 0; same && i < narrow_length; ++i) same = path_w[i] == (WCHAR)(unsigned char)narrow[i];
    check("the A and W shell paths agree", same);
    check("SHGetSpecialFolderPathW agrees", SHGetSpecialFolderPathW(nullptr, path2_w, CSIDL_APPDATA, 0) && weq(path_w, path2_w));
    check("the shell folder exists", GetFileAttributesW(path_w) != INVALID_FILE_ATTRIBUTES &&
          (GetFileAttributesW(path_w) & FILE_ATTRIBUTE_DIRECTORY));
    char documents[260] = {};
    check("SHGetSpecialFolderPathA", SHGetSpecialFolderPathA(nullptr, documents, CSIDL_PERSONAL, 0) && documents[0] != 0);

    static WCHAR docs_path[520], profile_path[520], desktop_path[520];
    docs_path[0] = profile_path[0] = desktop_path[0] = 0;
    check("SHGetFolderPathW documents", SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, 0, docs_path) == 0 && docs_path[0]);
    check("SHGetFolderPathW profile", SHGetFolderPathW(nullptr, CSIDL_PROFILE, nullptr, 0, profile_path) == 0 && profile_path[0]);
    check("SHGetFolderPathW desktop", SHGetFolderPathW(nullptr, CSIDL_DESKTOP, nullptr, 0, desktop_path) == 0 && desktop_path[0]);
    WCHAR *known = nullptr;
    int hr = SHGetKnownFolderPath(&FOLDERID_RoamingAppData, 0, nullptr, &known);
    check("SHGetKnownFolderPath roaming folder", hr == 0 && known && weq(known, path_w));
    if (known) CoTaskMemFree(known);
    known = nullptr;
    hr = SHGetKnownFolderPath(&FOLDERID_LocalAppDataLow, 0, nullptr, &known);
    check("SHGetKnownFolderPath local low folder", hr == 0 && known && known[0] && known[1] == ':');
    if (known) CoTaskMemFree(known);
    known = nullptr;
    hr = SHGetKnownFolderPath(&FOLDERID_Documents, 0, nullptr, &known);
    check("SHGetKnownFolderPath documents folder", hr == 0 && known && weq(known, docs_path));
    if (known) CoTaskMemFree(known);
    known = nullptr;
    hr = SHGetKnownFolderPath(&FOLDERID_Profile, 0, nullptr, &known);
    check("SHGetKnownFolderPath profile folder", hr == 0 && known && weq(known, profile_path));
    if (known) CoTaskMemFree(known);
    known = nullptr;
    hr = SHGetKnownFolderPath(&FOLDERID_Desktop, 0, nullptr, &known);
    check("SHGetKnownFolderPath desktop folder", hr == 0 && known && weq(known, desktop_path));
    if (known) CoTaskMemFree(known);
    known = reinterpret_cast<WCHAR *>(1);
    hr = SHGetKnownFolderPath(&FOLDERID_Unknown, 0, nullptr, &known);
    check("SHGetKnownFolderPath refuses an unknown folder", failed(hr) && known == nullptr);
    check("SHGetKnownFolderPath refuses a null output", failed(SHGetKnownFolderPath(&FOLDERID_Desktop, 0, nullptr, nullptr)));
    known = nullptr;
    check("SHGetKnownFolderPath refuses a null id", failed(SHGetKnownFolderPath(nullptr, 0, nullptr, &known)) && known == nullptr);
    const void *place = nullptr;
    char place_path[260] = "", appdata[260] = "";
    check("SHGetSpecialFolderLocation gives an item list", SHGetSpecialFolderLocation(nullptr, 0x1a /* CSIDL_APPDATA */, &place) == 0 && place);
    check("which SHGetPathFromIDListA reads", place && SHGetPathFromIDListA(place, place_path) && SHGetSpecialFolderPathA(nullptr, appdata, 0x1a, 0) && same_bytes(place_path, appdata, 260));
    CoTaskMemFree(const_cast<void *>(place));
    BYTE dummy_id[8] = {};
    char id_path[260];
    for (u32 i = 0; i < 260; ++i) id_path[i] = 'x';
    SetLastError(0);
    check("SHGetPathFromIDListA refuses a PIDL", !SHGetPathFromIDListA(dummy_id, id_path) &&
          GetLastError() == ERROR_INVALID_HANDLE && id_path[0] == 0);
    WCHAR id_path_w[260];
    for (u32 i = 0; i < 260; ++i) id_path_w[i] = 'x';
    SetLastError(0);
    check("SHGetPathFromIDListW refuses a PIDL", !SHGetPathFromIDListW(dummy_id, id_path_w) &&
          GetLastError() == ERROR_INVALID_HANDLE && id_path_w[0] == 0);
    SetLastError(0);
    check("SHGetPathFromIDListA refuses a null PIDL", !SHGetPathFromIDListA(nullptr, id_path) &&
          GetLastError() == ERROR_INVALID_PARAMETER);

    bad_w[0] = 'x';
    bad_w[1] = 0;
    check("SHGetFolderPathW rejects an unknown folder", SHGetFolderPathW(nullptr, 0x7fff, nullptr, 0, bad_w) != 0 && bad_w[0] == 0);
    bad_w[0] = 'x';
    bad_w[1] = 0;
    check("SHGetSpecialFolderPathW rejects an unknown folder", !SHGetSpecialFolderPathW(nullptr, bad_w, 0x7fff, 0));

    u32 length = GetTempPathW(520, temp_path);
    if (length > 0 && length < 500) {
        wcopy(folder_path, temp_path);
        wcat_ascii(folder_path, "hp_shell_");
        wcat_u32(folder_path, GetCurrentProcessId());
        int made = SHCreateDirectoryExW(nullptr, folder_path, nullptr);
        check("SHCreateDirectoryExW", made == ERROR_SUCCESS && (GetFileAttributesW(folder_path) & FILE_ATTRIBUTE_DIRECTORY));
        check("SHCreateDirectoryExW reports an existing folder", SHCreateDirectoryExW(nullptr, folder_path, nullptr) == 183);
        check("SHCreateDirectoryExW removes with RemoveDirectoryW", RemoveDirectoryW(folder_path));
    } else {
        check("SHCreateDirectoryExW setup", false);
    }
}

extern "C" void __stdcall start()
{
    shell();
    files();
    paths();
    registry();
    registry_more();
    ExitProcess(failures);
}
