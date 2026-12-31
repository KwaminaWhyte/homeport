// A 32-bit Windows program that checks the P0-6 stubs: real kit behaviour where implemented and
// documented failure (with the right error) everywhere else. Its exit code is the number of failures.
#include "report.h"

typedef unsigned char BYTE;
typedef unsigned short WCHAR;
typedef unsigned short WORD;
typedef unsigned long long U64;
typedef void *HDC;
typedef void *HBITMAP;
typedef void *HGDIOBJ;

static_assert(sizeof(WCHAR) == 2, "wide characters are 16 bits on Windows");

API HANDLE __stdcall CreateFileA(const char *, u32, u32, void *, u32, u32, HANDLE);
API int __stdcall CloseHandle(HANDLE);
API int __stdcall DeleteFileA(const char *);
API u32 __stdcall GetTempPathA(u32, char *);
API u32 __stdcall GetCurrentProcessId();
API u32 __stdcall GetLastError();
API void __stdcall SetLastError(u32);
API int __stdcall SetLocalTime(const void *);
API int __stdcall LockFile(HANDLE, u32, u32, u32, u32);
API int __stdcall UnlockFile(HANDLE, u32, u32, u32, u32);
struct Overlap { u32 internal, moved, offset, high; HANDLE event; };
API int __stdcall LockFileEx(HANDLE, u32, u32, u32, u32, Overlap *);
API int __stdcall UnlockFileEx(HANDLE, u32, u32, u32, Overlap *);
API int __stdcall OpenFile(const char *, void *, u32);
typedef unsigned short u16;
API HBITMAP __stdcall CreateBitmap(int, int, u32, u32, const void *);
API HANDLE __stdcall GlobalAlloc(u32, u32);
API void *__stdcall GlobalLock(HANDLE);
API u32 __stdcall GlobalSize(HANDLE);
API int __stdcall IsClipboardFormatAvailable(u32);
API int __stdcall CountClipboardFormats();
API u32 __stdcall EnumClipboardFormats(u32);
API u32 __stdcall RegisterClipboardFormatA(const char *);
API int __stdcall GetClipboardFormatNameW(u32, wchar_t *, int);
API int __stdcall OpenClipboard(void *);
API int __stdcall CloseClipboard();
API int __stdcall EmptyClipboard();
API HANDLE __stdcall GetClipboardData(u32);
API HANDLE __stdcall SetClipboardData(u32, HANDLE);
API int __stdcall AllocConsole();
API int __stdcall ReadConsoleOutputCharacterW(HANDLE, WCHAR *, u32, u32, u32 *);
API int __stdcall SetConsoleCursorPosition(HANDLE, u32);
API int __stdcall FreeConsole();
API HANDLE __stdcall GetConsoleWindow();
API int __stdcall SetConsoleMode(HANDLE, u32);
API int __stdcall GetConsoleMode(HANDLE, u32 *);
API u32 __stdcall GetConsoleOutputCP();
API int __stdcall GetConsoleScreenBufferInfo(HANDLE, void *);
API int __stdcall SetConsoleTitleA(const char *);
API int __stdcall WriteConsoleW(HANDLE, const void *, u32, u32 *, void *);
API HANDLE __stdcall GetStdHandle(u32);
API int __stdcall SetThreadAffinityMask(HANDLE, u32);
API int __stdcall SetStdHandle(u32, HANDLE);
API int __stdcall PeekNamedPipe(HANDLE, void *, u32, u32 *, u32 *, u32 *);
API int __stdcall HeapValidate(HANDLE, u32, const void *);
API u32 __stdcall HeapCompact(HANDLE, u32);
API int __stdcall HeapWalk(HANDLE, void *);
API HANDLE __stdcall GetTopWindow(HANDLE);
API HANDLE __stdcall GetWindow(HANDLE, u32);
API int __stdcall UnregisterClassA(const char *, HANDLE);
API int __stdcall ChangeDisplaySettingsA(void *, u32);
API int __stdcall GetTextCharsetInfo(HDC, void *, u32);
API HANDLE __stdcall LoadLibraryA(const char *);
API void *__stdcall GetProcAddress(HANDLE, const char *);
API int __stdcall EnumFontFamiliesA(HDC, const char *, void *, long);
API int __stdcall SetStretchBltMode(HDC, int);
API HDC __stdcall CreateCompatibleDC(HDC);
API int __stdcall DeleteDC(HDC);
API HBITMAP __stdcall CreateCompatibleBitmap(HDC, int, int);
API HGDIOBJ __stdcall SelectObject(HDC, HGDIOBJ);
API int __stdcall DeleteObject(HGDIOBJ);
API u32 __stdcall GetPixel(HDC, int, int);
API HBITMAP __stdcall CreateDIBSection(HDC, const void *, u32, void **, HANDLE, u32);
API int __stdcall SetDIBits(HDC, HBITMAP, u32, u32, const void *, const void *, u32);
API u32 __stdcall FormatMessageW(u32, const void *, u32, u32, void *, u32, void *);
API HANDLE __stdcall LocalFree(HANDLE);
API int __stdcall GetStringTypeExW(u32, u32, const WCHAR *, int, WORD *);
API u32 __stdcall SetEnvironmentVariableA(const char *, const char *);
API u32 __stdcall SetEnvironmentVariableW(const WCHAR *, const WCHAR *);
API char *__stdcall GetEnvironmentStringsA();
API WCHAR *__stdcall GetEnvironmentStringsW();
API int __stdcall FreeEnvironmentStringsA(char *);
API int __stdcall FreeEnvironmentStringsW(WCHAR *);
API u32 __stdcall GetAdaptersInfo(void *, u32 *);
API u32 __stdcall ExtractIconA(HANDLE, const char *, u32);
API int __stdcall PropVariantClear(void *);
API u32 __stdcall SymGetOptions();
API u32 __stdcall SymSetOptions(u32);
API int __stdcall SymGetModuleInfo64(HANDLE, long long, void *);
API U64 __stdcall VerSetConditionMask(U64, u32, u32);
API int __stdcall VerifyVersionInfoA(void *, u32, U64);
API int __stdcall GetVersionExA(void *);

static const HANDLE BAD_HANDLE = (HANDLE)0xffffffffu;
#define WIDE(text) ((const WCHAR *)(text))

enum : u32 {
    GENERIC_WRITE = 0x40000000u, GENERIC_READ = 0x80000000u,
    CREATE_ALWAYS = 2, OPEN_EXISTING = 3, FILE_SHARE_READ = 1, FILE_SHARE_WRITE = 2,
    ERROR_SUCCESS = 0, ERROR_FILE_NOT_FOUND = 2, ERROR_ACCESS_DENIED = 5, ERROR_INVALID_HANDLE = 6,
    ERROR_NOT_ENOUGH_MEMORY = 8, ERROR_NOT_SUPPORTED = 50, ERROR_INVALID_PARAMETER = 87,
    ERROR_CALL_NOT_IMPLEMENTED = 120, ERROR_LOCK_VIOLATION = 33, ERROR_NOT_LOCKED = 158,
    ERROR_NO_MORE_ITEMS = 259, ERROR_BUFFER_OVERFLOW = 111, ERROR_NO_DATA = 232,
    ERROR_PRIVILEGE_NOT_HELD = 1314, ERROR_OLD_WIN_VERSION = 1150,
    FILE_MAP_WRITE = 2, DIB_RGB_COLORS = 0, BI_RGB = 0,
    OF_EXIST = 0x4000, OF_PARSE = 0x100,
    FORMAT_MESSAGE_ALLOCATE_BUFFER = 0x100, CT_CTYPE1 = 1,
    C1_UPPER = 1, C1_LOWER = 2, C1_DIGIT = 4, C1_SPACE = 8, C1_PUNCT = 0x10,
    C1_CNTRL = 0x20, C1_BLANK = 0x40, C1_XDIGIT = 0x80, C1_ALPHA = 0x100,
    STD_OUTPUT_HANDLE = 0xfffffff5u,
    VER_MINORVERSION = 1, VER_MAJORVERSION = 2, VER_BUILDNUMBER = 4, VER_PLATFORMID = 8,
    VER_EQUAL = 1, VER_GREATER_EQUAL = 3,
};

static void check(const char *what, bool ok)
{
    say(what, ok);
    if (!ok) say_number("        last error 0x", GetLastError());
}

static bool weq(const WCHAR *a, const WCHAR *b)
{
    const volatile WCHAR *x = a, *y = b;
    u32 i = 0;
    while (x[i] && x[i] == y[i]) ++i;
    return x[i] == y[i];
}

struct SystemTime { WORD year, month, day_of_week, day, hour, minute, second, milliseconds; };
static_assert(sizeof(SystemTime) == 16, "SYSTEMTIME is 16 bytes");
struct OfStruct { BYTE cBytes, fixed; WORD err, r1, r2; char path[128]; };
static_assert(sizeof(OfStruct) == 136, "OFSTRUCT is 136 bytes");
struct BitmapInfoHeader {
    u32 size; int width, height; WORD planes, bit_count; u32 compression, size_image, xppm, yppm, clr_used, clr_important;
};
static_assert(sizeof(BitmapInfoHeader) == 40, "BITMAPINFOHEADER is 40 bytes");
struct BitmapInfo { BitmapInfoHeader header; u32 colors[1]; };
static_assert(sizeof(BitmapInfo) == 44, "BITMAPINFO is 44 bytes");
typedef struct IpAddrString {
    IpAddrString *next;
    char address[16];
    char mask[16];
    IpAddrString *context;
} IpAddrString;
static_assert(sizeof(IpAddrString) == 40, "IP_ADDR_STRING is 40 bytes");
struct IpAdapterInfo {
    IpAdapterInfo *next;
    u32 combo_index;
    char name[260];
    char description[132];
    u32 address_length;
    BYTE address[8];
    u32 index, type, dhcp_enabled;
    void *current_address;
    IpAddrString address_list, gateway_list, dhcp_server;
    int have_wins;
    IpAddrString primary_wins, secondary_wins;
    long lease_obtained, lease_expires;
};
static_assert(sizeof(IpAdapterInfo) == 640, "IP_ADAPTER_INFO is 640 bytes");
struct OsVersionInfoA { u32 size, major, minor, build, platform; char csd[128]; };
static_assert(sizeof(OsVersionInfoA) == 148, "OSVERSIONINFOA is 148 bytes");
struct PlainTime { WCHAR year, month, day_of_week, day, hour, minute, second, millis; };
static_assert(sizeof(PlainTime) == 16, "SYSTEMTIME is 16 bytes");

static void fill(void *to, BYTE value, u32 size)
{
    volatile BYTE *p = (volatile BYTE *)to;
    for (u32 i = 0; i < size; ++i) p[i] = value;
}
static bool all_bytes(const void *from, BYTE value, u32 size)
{
    const volatile BYTE *p = (const volatile BYTE *)from;
    for (u32 i = 0; i < size; ++i) if (p[i] != value) return false;
    return true;
}
static u32 sk_len(const char *text)
{
    const volatile char *p = text;
    u32 length = 0;
    while (p[length]) ++length;
    return length;
}
static void sk_copy(char *to, const char *from)
{
    u32 i = 0;
    for (; from[i]; ++i) to[i] = from[i];
    to[i] = 0;
}
static void sk_cat(char *to, const char *from)
{
    sk_copy(to + sk_len(to), from);
}
static bool sk_equal(const char *a, const char *b)
{
    const volatile char *x = a, *y = b;
    u32 i = 0;
    while (x[i] && x[i] == y[i]) ++i;
    return x[i] == y[i];
}
static bool contains_a(const char *block, const char *entry)
{
    if (!block) return false;
    for (const char *p = block; *p; p += 1 + sk_len(p)) {
        if (sk_equal(p, entry)) return true;
    }
    return false;
}
static bool contains_w(const WCHAR *block, const WCHAR *entry)
{
    if (!block) return false;
    const volatile WCHAR *p = block;
    while (*p) {
        if (weq((const WCHAR *)p, entry)) return true;
        while (*p) ++p;
        ++p;
    }
    return false;
}

static char temp_a[260], file_a[260], file2_a[260], missing_a[260];

static void time_and_locks()
{
    PlainTime now = {};
    SetLastError(0);
    check("SetLocalTime fails without the privilege", !SetLocalTime(&now) && GetLastError() == ERROR_PRIVILEGE_NOT_HELD);

    u32 pid = GetCurrentProcessId();
    if (GetTempPathA(260, temp_a) == 0) {
        check("temp path", false);
        return;
    }
    file_a[0] = 0;
    file2_a[0] = 0;
    sk_cat(file_a, temp_a);
    sk_cat(file_a, "hp_stub_lock_");
    char digits[12] = {};
    int count = 0;
    u32 value = pid;
    do { digits[count++] = (char)('0' + value % 10); value /= 10; } while (value);
    for (int i = count - 1; i >= 0; --i) {
        u32 length = sk_len(file_a);
        file_a[length] = digits[i];
        file_a[length + 1] = 0;
    }
    sk_cat(file_a, ".txt");
    sk_copy(file2_a, file_a);
    sk_cat(file2_a, ".lock");

    HANDLE first = CreateFileA(file_a, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                               CREATE_ALWAYS, 0, nullptr);
    HANDLE second = CreateFileA(file_a, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                OPEN_EXISTING, 0, nullptr);
    check("lock setup handles", first != BAD_HANDLE && second != BAD_HANDLE);
    if (first == BAD_HANDLE || second == BAD_HANDLE) return;
    check("LockFile locks a range", LockFile(first, 0, 0, 4, 0));
    SetLastError(0);
    check("LockFile refuses an overlapping range on another handle",
          !LockFile(second, 0, 0, 4, 0) && GetLastError() == ERROR_LOCK_VIOLATION);
    check("LockFile accepts a disjoint range", LockFile(second, 4, 0, 4, 0));
    SetLastError(0);
    check("LockFile refuses an overlapping lock on the same handle",
          !LockFile(first, 2, 0, 4, 0) && GetLastError() == ERROR_LOCK_VIOLATION);
    check("UnlockFile releases a range", UnlockFile(first, 0, 0, 4, 0));
    check("the second handle can lock the released range", LockFile(second, 0, 0, 4, 0));
    check("UnlockFile releases the second handle", UnlockFile(second, 0, 0, 4, 0) && UnlockFile(second, 4, 0, 4, 0));
    SetLastError(0);
    check("UnlockFile refuses a range that was not locked", !UnlockFile(first, 0, 0, 4, 0) && GetLastError() == ERROR_NOT_LOCKED);
    SetLastError(0);
    check("LockFile refuses a bad handle", !LockFile((HANDLE)0x1234, 0, 0, 1, 0) && GetLastError() == ERROR_INVALID_HANDLE);
    enum : u32 { AT_ONCE = 1, ALONE = 2, ALL = 0xffffffff };
    Overlap at = {7, 7, 0, 0, nullptr}, whole = {};
    check("LockFileEx shares a range", LockFileEx(first, AT_ONCE, 0, 4, 0, &at) && !at.internal && LockFileEx(second, AT_ONCE, 0, 4, 0, &at));
    SetLastError(0);
    check("LockFileEx lets nobody write there", !LockFileEx(second, AT_ONCE | ALONE, 0, 4, 0, &at) && GetLastError() == ERROR_LOCK_VIOLATION);
    check("UnlockFileEx releases both", UnlockFileEx(first, 0, 4, 0, &at) && UnlockFileEx(second, 0, 4, 0, &at));
    check("LockFileEx locks a whole file", LockFileEx(first, ALONE, 0, ALL, ALL, &whole) && !LockFileEx(second, AT_ONCE, 0, 4, 0, &at));
    HANDLE other = CreateFileA(file2_a, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, CREATE_ALWAYS, 0, nullptr);
    check("the same range of another file is free", other != BAD_HANDLE && LockFile(other, 0, 0, 4, 0));
    CloseHandle(other);
    check("the other file goes", DeleteFileA(file2_a));
    check("UnlockFileEx releases a whole file", UnlockFileEx(first, 0, ALL, ALL, &whole) && LockFileEx(second, AT_ONCE | ALONE, 0, 4, 0, &at));
    CloseHandle(first);
    CloseHandle(second);
    check("lock cleanup", DeleteFileA(file_a));

    HANDLE made = CreateFileA(file2_a, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (made != BAD_HANDLE) CloseHandle(made);
    OfStruct info;
    fill(&info, 0xa5, sizeof info);
    int hf = OpenFile(file2_a, &info, OF_PARSE);
    check("OpenFile OF_PARSE fills OFSTRUCT", hf == 0 && info.cBytes == sizeof info && info.path[0] && info.err == 0);
    hf = OpenFile(file2_a, &info, OF_EXIST);
    check("OpenFile OF_EXIST finds the file", hf == 1);
    missing_a[0] = 0;
    sk_cat(missing_a, temp_a);
    sk_cat(missing_a, "hp_stub_missing_file_");
    sk_cat(missing_a, ".txt");
    fill(&info, 0xa5, sizeof info);
    hf = OpenFile(missing_a, &info, 0 /* OF_READ */);
    check("OpenFile fails on a missing file", hf == -1 && info.err == ERROR_FILE_NOT_FOUND);
    check("OpenFile cleanup", DeleteFileA(file2_a));
}

static void clipboard_and_console()
{
    SetLastError(0);
    check("the clipboard has to be open", !CloseClipboard() && GetLastError() == 1418 && !EmptyClipboard() && !GetClipboardData(1) && !SetClipboardData(1, nullptr));
    HANDLE block = GlobalAlloc(2, 6);
    char *text = (char *)GlobalLock(block);
    for (int i = 0; i < 6; ++i) text[i] = "hello"[i];
    check("text goes to the clipboard", OpenClipboard(nullptr) && EmptyClipboard() && SetClipboardData(1, block) == block && CloseClipboard() && IsClipboardFormatAvailable(13));
    check("and comes back wide", OpenClipboard(nullptr) && GlobalSize(GetClipboardData(13)) == 12 && ((u16 *)GlobalLock(GetClipboardData(13)))[4] == 'o' && ((char *)GlobalLock(GetClipboardData(1)))[1] == 'e');
    HBITMAP bitmap = CreateBitmap(2, 1, 1, 32, nullptr);
    check("and so does a picture", EmptyClipboard() && SetClipboardData(2, bitmap) == (HANDLE)bitmap && ((u32 *)GlobalLock(GetClipboardData(8)))[1] == 2 && GetClipboardData(2) == (HANDLE)bitmap && EnumClipboardFormats(0) == 2);
    const u32 own = RegisterClipboardFormatA("Kit stubs");
    wchar_t name[16];
    check("a format with a name", own >= 0xc000 && GetClipboardFormatNameW(own, name, 16) == 9 && name[4] == 's' && EmptyClipboard() && !CountClipboardFormats() && CloseClipboard());

    check("GetConsoleWindow is null", !GetConsoleWindow());
    SetLastError(0);
    check("FreeConsole without one", !FreeConsole() && GetLastError() == ERROR_INVALID_PARAMETER);
    u32 mode = 0;
    SetLastError(0);
    check("GetConsoleMode fails without a console", !GetConsoleMode(nullptr, &mode) && GetLastError() == ERROR_INVALID_HANDLE);
    SetLastError(0);
    check("SetConsoleMode fails without a console", !SetConsoleMode(nullptr, 0) && GetLastError() == ERROR_INVALID_HANDLE);
    check("GetConsoleOutputCP reports the text code page", GetConsoleOutputCP() == 437);
    BYTE csbi[22];
    fill(csbi, 0x5a, sizeof csbi);
    SetLastError(0);
    check("GetConsoleScreenBufferInfo fails without a console",
          !GetConsoleScreenBufferInfo(nullptr, csbi) && GetLastError() == ERROR_INVALID_HANDLE && all_bytes(csbi, 0, sizeof csbi));
    SetLastError(0);
    check("SetConsoleTitleA fails without a console", !SetConsoleTitleA("x") && GetLastError() == ERROR_INVALID_HANDLE);
    u32 written = 0;
    SetLastError(0);
    check("WriteConsoleW fails without a console",
          !WriteConsoleW(nullptr, WIDE(u"x"), 1, &written, nullptr) && GetLastError() == ERROR_INVALID_HANDLE);
    check("GetStdHandle starts null", !GetStdHandle(STD_OUTPUT_HANDLE));
    check("SetStdHandle stores a handle", SetStdHandle(STD_OUTPUT_HANDLE, (HANDLE)0x1234) &&
          GetStdHandle(STD_OUTPUT_HANDLE) == (HANDLE)0x1234);
    SetStdHandle(STD_OUTPUT_HANDLE, nullptr);

    check("a console of its own", AllocConsole() && !AllocConsole() && GetStdHandle(STD_OUTPUT_HANDLE));
    HANDLE screen = CreateFileA("CONOUT$", 0xc0000000u, 3, nullptr, 3, 0, nullptr);
    WCHAR seen[4] = {};
    check("its screen keeps what is written", GetConsoleMode(screen, &mode) && mode == 3 && WriteConsoleW(screen, WIDE(u"ab\ncd"), 5, &written, nullptr) && written == 5 &&
          GetConsoleScreenBufferInfo(screen, csbi) && csbi[0] == 80 && csbi[4] == 2 && csbi[6] == 1);
    check("a place is one word", ReadConsoleOutputCharacterW(screen, seen, 2, 1 << 16 /* line 1 */, &written) && written == 2 && weq(seen, WIDE(u"cd")) &&
          SetConsoleCursorPosition(screen, 5 | 7 << 16) && GetConsoleScreenBufferInfo(screen, csbi) && csbi[4] == 5 && csbi[6] == 7);
    check("and it goes again", CloseHandle(screen) && FreeConsole() && !SetConsoleTitleA("x"));
    SetStdHandle((u32)-10, nullptr), SetStdHandle(STD_OUTPUT_HANDLE, nullptr), SetStdHandle((u32)-12, nullptr);

    u32 got = 0, total = 0, left = 0;
    SetLastError(0);
    check("PeekNamedPipe fails honestly", !PeekNamedPipe(nullptr, nullptr, 0, &got, &total, &left) &&
          GetLastError() == ERROR_INVALID_HANDLE);

    check("HeapValidate accepts the guest heap", HeapValidate(nullptr, 0, nullptr) != 0);
    SetLastError(0);
    check("HeapCompact is not implemented", HeapCompact(nullptr, 0) == 0 && GetLastError() == ERROR_CALL_NOT_IMPLEMENTED);
    BYTE entry[32];
    fill(entry, 0, sizeof entry);
    int blocks = 0;
    SetLastError(0);
    while (blocks < 100000 && HeapWalk(nullptr, entry)) ++blocks;
    check("HeapWalk gives the blocks and then the end", blocks > 0 && blocks < 100000 && GetLastError() == ERROR_NO_MORE_ITEMS);
    SetLastError(0);
    check("SetThreadAffinityMask is not supported", !SetThreadAffinityMask(nullptr, 1) && GetLastError() == ERROR_NOT_SUPPORTED);
    check("GetTopWindow has no window to report", !GetTopWindow(nullptr));
    check("GetWindow has no window to report", !GetWindow(nullptr, 2));
    SetLastError(0);
    check("UnregisterClassA does not know the class", !UnregisterClassA("x", nullptr) && GetLastError() == 1411 /* ERROR_CLASS_DOES_NOT_EXIST */);
    check("ChangeDisplaySettingsA restores the current mode", ChangeDisplaySettingsA(nullptr, 0) == 0);
    u32 mode_info[39] = {}; // DEVMODEA: its size, which fields count, and the size of the screen
    reinterpret_cast<unsigned short *>(mode_info)[18] = sizeof mode_info, mode_info[10] = 0x180000, mode_info[27] = 123, mode_info[28] = 45;
    check("ChangeDisplaySettingsA refuses a mode that no screen has", ChangeDisplaySettingsA(mode_info, 0) == -2);
}

static int __stdcall count_font(const void *font, const void *, u32, long count)
{
    if (font) ++*reinterpret_cast<int *>(count);
    return 1;
}
static void text_calls()
{
    WCHAR message[32] = {};
    enum : u32 { FROM_TEXT = 0x400, LISTED = 0x2000 };
    const u32 list[] = {(u32)(unsigned long)WIDE(u"one"), 42, (u32)(unsigned long)"two"}, *also = list;
    check("FormatMessageW puts numbers and texts in", FormatMessageW(FROM_TEXT | LISTED, WIDE(u"%1 %2!03d! %3!S!"), 0, 0, message, 32, (void *)list) == 11 && weq(message, WIDE(u"one 042 two")));
    check("also from a va_list", FormatMessageW(FROM_TEXT, WIDE(u"%2!x!%n"), 0, 0, message, 32, &also) == 4 && weq(message, WIDE(u"2a\r\n")));
    check("FormatMessageW without a source", !FormatMessageW(0, nullptr, 5, 0, message, 32, nullptr) && GetLastError() == ERROR_INVALID_PARAMETER);
    WCHAR small[4];
    fill(small, 0x5a, sizeof small);
    check("FormatMessageW reports a small buffer", FormatMessageW(0x1000, nullptr, 5, 0, small, 4, nullptr) == 0);
    WCHAR *allocated = nullptr;
    u32 length = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FROM_TEXT, WIDE(u"Error 9"), 0, 0, &allocated, 0, nullptr);
    check("FormatMessageW allocates a guest buffer", length == 7 && allocated && weq(allocated, WIDE(u"Error 9")));
    if (allocated) LocalFree(allocated);
    enum : u32 { FROM_SYSTEM = 0x1000, NO_LINES = 0xff };
    WCHAR words[64] = {};
    check("a system error in words", FormatMessageW(FROM_SYSTEM, nullptr, 5, 0, words, 64, nullptr) == 19 && weq(words, WIDE(u"Access is denied.\r\n")));
    check("and from an HRESULT, on one line", FormatMessageW(FROM_SYSTEM | NO_LINES, nullptr, 0x80070005u, 0, words, 64, nullptr) == 18 && weq(words, WIDE(u"Access is denied. ")));
    SetLastError(0);
    check("an unknown one has none", FormatMessageW(FROM_SYSTEM, nullptr, 0x20001234u, 0, words, 64, nullptr) == 0 && GetLastError() == 317);

    WORD types[8] = {};
    check("GetStringTypeExW classifies letters and digits",
          GetStringTypeExW(0x409, CT_CTYPE1, WIDE(u"Aa1 !"), 5, types) &&
          types[0] == (C1_UPPER | C1_ALPHA | C1_XDIGIT) && types[1] == (C1_LOWER | C1_ALPHA | C1_XDIGIT) &&
          types[2] == (C1_DIGIT | C1_XDIGIT) && types[3] == (C1_SPACE | C1_BLANK) &&
          (types[4] & C1_PUNCT));
    SetLastError(0);
    check("GetStringTypeExW refuses an unknown type table",
          !GetStringTypeExW(0x409, 3, WIDE(u"A"), 1, types) && GetLastError() == ERROR_INVALID_PARAMETER);

    check("SetEnvironmentVariableA", SetEnvironmentVariableA("HP_STUBS_ENV", "one"));
    check("SetEnvironmentVariableW", SetEnvironmentVariableW(WIDE(u"HP_STUBS_WIDE"), WIDE(u"caf\u00e9")));
    char *block = GetEnvironmentStringsA();
    WCHAR *wide_block = GetEnvironmentStringsW();
    check("GetEnvironmentStringsA holds the variables", block && contains_a(block, "HP_STUBS_ENV=one"));
    check("GetEnvironmentStringsW holds the wide variables", wide_block && contains_w(wide_block, WIDE(u"HP_STUBS_WIDE=caf\u00e9")));
    if (block) check("FreeEnvironmentStringsA", FreeEnvironmentStringsA(block));
    if (wide_block) check("FreeEnvironmentStringsW", FreeEnvironmentStringsW(wide_block));

    PlainTime dummy_time = {};
    check("SetLocalTime fails without the privilege",
          !SetLocalTime(&dummy_time) && GetLastError() == ERROR_PRIVILEGE_NOT_HELD);

    BYTE charset[24];
    fill(charset, 0xaa, sizeof charset);
    check("GetTextCharsetInfo reports ANSI and clears the signature",
          GetTextCharsetInfo(nullptr, charset, 0) == 0 && all_bytes(charset, 0, sizeof charset));
    HANDLE reports = LoadLibraryA("dbghelp.dll");
    check("the library for reports of crashes is there", reports && GetProcAddress(reports, "MiniDumpWriteDump"));
    HDC dc = CreateCompatibleDC(nullptr);
    int families = 0;
    check("EnumFontFamiliesA tells of each font", EnumFontFamiliesA(dc, nullptr, reinterpret_cast<void *>(count_font), reinterpret_cast<long>(&families)) == 1 && families >= 2);
    check("stretch mode setup", dc != nullptr);
    if (dc) {
        check("SetStretchBltMode returns the previous mode", SetStretchBltMode(dc, 3 /* COLORONCOLOR */) == 1 &&
              SetStretchBltMode(dc, 4 /* HALFTONE */) == 3);
        SetLastError(0);
        check("SetStretchBltMode refuses an invalid mode", SetStretchBltMode(dc, 9) == 0 && GetLastError() == ERROR_INVALID_PARAMETER);
        DeleteDC(dc);
    }

    u32 first = SymSetOptions(0x10); // it gives the options as they are now
    u32 second = SymSetOptions(0x20);
    check("SymSetOptions and SymGetOptions keep the flags", first == 0x10 && second == 0x20 && SymGetOptions() == 0x20);
    SymSetOptions(0);
    SetLastError(0);
    check("SymGetModuleInfo64 wants SymInitialize first", !SymGetModuleInfo64(nullptr, 0, nullptr) && GetLastError() == 6);

    OsVersionInfoA version = {};
    check("GetVersionExA reports Windows 10", GetVersionExA(&version) && version.major == 10 && version.build == 19045);
    version.size = sizeof version;
    version.major = 10;
    version.minor = 0;
    version.build = 19045;
    version.platform = 2;
    U64 mask = VerSetConditionMask(0, VER_MAJORVERSION, VER_GREATER_EQUAL);
    SetLastError(0);
    check("VerifyVersionInfoA accepts Windows 10", VerifyVersionInfoA(&version, VER_MAJORVERSION, mask) != 0);
    version.major = 99;
    SetLastError(0);
    check("VerifyVersionInfoA refuses a newer major version",
          !VerifyVersionInfoA(&version, VER_MAJORVERSION, mask) && GetLastError() == ERROR_OLD_WIN_VERSION);
    version.major = 10;
    version.build = 19045;
    U64 build_mask = VerSetConditionMask(0, VER_BUILDNUMBER, VER_EQUAL);
    check("VerifyVersionInfoA checks the build number", VerifyVersionInfoA(&version, VER_BUILDNUMBER, build_mask) != 0);
    version.build = 1234;
    check("VerifyVersionInfoA refuses another build", VerifyVersionInfoA(&version, VER_BUILDNUMBER, build_mask) == 0);
}

static void dib_and_variants()
{
    BitmapInfo info = {};
    info.header.size = sizeof info.header;
    info.header.width = 2;
    info.header.height = 2;
    info.header.planes = 1;
    info.header.bit_count = 32;
    info.header.compression = BI_RGB;

    void *bits = (void *)0x1234;
    SetLastError(0);
    HBITMAP section = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    check("CreateDIBSection gives pixels the program can write", section && bits && ((u32 *)bits)[3] == 0 && (((u32 *)bits)[3] = 5) == 5 && DeleteObject(section));
    bits = (void *)0x1234;
    check("CreateDIBSection fails without a format", !CreateDIBSection(nullptr, nullptr, DIB_RGB_COLORS, &bits, nullptr, 0) && bits == nullptr);
    section = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, nullptr, nullptr, 0);
    check("CreateDIBSection without a bits pointer works", section != nullptr);
    if (section) check("DIB section can be deleted", DeleteObject(section));

    HDC dc = CreateCompatibleDC(nullptr);
    HBITMAP bitmap = dc ? CreateCompatibleBitmap(dc, 2, 2) : nullptr;
    check("SetDIBits setup", dc && bitmap);
    if (!dc || !bitmap) return;
    /* 32-bit DIB pixels are B, G, R, 0. Bottom-up rows: blue, white then red, green. */
    static u32 pixels[4] = {0x000000ffu /* blue */, 0x00ffffffu, 0x00ff0000u /* red */, 0x0000ff00u /* green */};
    int lines = SetDIBits(dc, bitmap, 0, 2, pixels, &info, DIB_RGB_COLORS);
    check("SetDIBits copies the scan lines", lines == 2);
    HGDIOBJ old = SelectObject(dc, bitmap);
    check("SetDIBits pixels reach the bitmap",
          GetPixel(dc, 0, 0) == 0x000000ffu /* red */ && GetPixel(dc, 1, 0) == 0x0000ff00u /* green */ &&
          GetPixel(dc, 0, 1) == 0x00ff0000u /* blue */ && GetPixel(dc, 1, 1) == 0x00ffffffu /* white */);
    SelectObject(dc, old);
    DeleteObject(bitmap);
    DeleteDC(dc);

    BYTE variant[24];
    fill(variant, 0xaa, sizeof variant);
    check("PropVariantClear clears the variant's 16 bytes, not what is beside it", PropVariantClear(variant) == 0 && all_bytes(variant, 0, 16) && all_bytes(variant + 16, 0xaa, 8));
}

static void adapters_and_icons()
{
    static BYTE storage[8192];
    u32 size = 0;
    u32 result = GetAdaptersInfo(nullptr, &size);
    if (result == ERROR_NO_DATA) {
        check("GetAdaptersInfo reports no adapters or finds the loopback", size == 0);
    } else {
        check("GetAdaptersInfo asks for room", result == ERROR_BUFFER_OVERFLOW && size >= sizeof(IpAdapterInfo) && size <= sizeof storage);
        if (size <= sizeof storage) {
            fill(storage, 0x5a, size < sizeof storage ? size : sizeof storage);
            result = GetAdaptersInfo(storage, &size);
            IpAdapterInfo *first = (IpAdapterInfo *)storage;
            check("GetAdaptersInfo fills the list", result == 0 && first->name[0] != 0 &&
                  first->address_list.address[0] != 0 && first->index != 0 && first->type != 0);
            bool chained = true;
            u32 seen = 0;
            for (IpAdapterInfo *adapter = first; adapter && seen < 16; adapter = adapter->next) {
                if ((BYTE *)adapter < storage || (BYTE *)adapter + sizeof(IpAdapterInfo) > storage + sizeof storage) chained = false;
                ++seen;
            }
            check("GetAdaptersInfo points inside the buffer", chained && seen >= 1);
        }
    }

    SetLastError(0);
    check("ExtractIconA fails honestly", !ExtractIconA(nullptr, "x.exe", 0) && GetLastError() == ERROR_NOT_SUPPORTED);
}

extern "C" void __stdcall start()
{
    time_and_locks();
    clipboard_and_console();
    text_calls();
    dib_and_variants();
    adapters_and_icons();
    ExitProcess(failures);
}
