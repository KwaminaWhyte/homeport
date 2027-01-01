// A 32-bit Windows program that asks about the PC and uses the older and rarer parts of Windows. What is not here must say so in the way
// that Windows does. Its exit code is the number of failures.
#include "report.h"

typedef unsigned short u16;
typedef unsigned char u8;
struct Url { u32 size; char *scheme; u32 scheme_length; int kind; char *host; u32 host_length; u16 port; char *user; u32 user_length; char *password; u32 password_length; char *path; u32 path_length; char *extra; u32 extra_length; };
struct Version { u32 size, major, minor, build, platform; u16 text[128]; };
struct Midi { char *data; u32 size, recorded, user, flags; void *next; u32 reserved, offset, more[8]; };
struct OpenFile_ { u8 size, fixed; u16 error, reserved[2]; char path[128]; };
struct Dialog { u32 size; HANDLE owner, program; const char *filter; char *custom; u32 custom_size, index; char *file; u32 file_size; u32 rest[12]; };
struct Guid { u32 a; u16 b, c; u8 d[8]; };
static_assert(sizeof(Url) == 60 && sizeof(Version) == 276 && sizeof(Midi) == 64 && sizeof(OpenFile_) == 136, "as on Windows");

API const char *__stdcall GetCommandLineA();
API const u16 *__stdcall GetCommandLineW();
API u32 __stdcall GetProcessVersion(u32);
API void __stdcall SetFileApisToANSI();
API void __stdcall SetFileApisToOEM();
API int __stdcall AreFileApisANSI();
API int __stdcall GetVersionExW(Version *);
API int __stdcall GetComputerNameW(u16 *, u32 *);
API int __stdcall GetProcessAffinityMask(HANDLE, u32 *, u32 *);
API HANDLE __stdcall GetCurrentProcess();
API int __stdcall FileTimeToDosDateTime(const u32 *, u16 *, u16 *);
API int __stdcall DosDateTimeToFileTime(u32, u32, u32 *);
API u32 __stdcall GetLogicalDriveStringsW(u32, u16 *);
API int __stdcall ReadProcessMemory(HANDLE, const void *, void *, u32, u32 *);
API int __stdcall IsBadStringPtrA(const char *, u32);
API int __stdcall _lcreat(const char *, int);
API int __stdcall _lopen(const char *, int);
API u32 __stdcall _lwrite(int, const void *, u32);
API u32 __stdcall _lread(int, void *, u32);
API long __stdcall _llseek(int, long, int);
API int __stdcall _lclose(int);
API int __stdcall OpenFile(const char *, OpenFile_ *, u32);
API int __stdcall DeleteFileA(const char *);
API HANDLE __stdcall CreateMutexW(void *, int, const u16 *);
API int __stdcall FoldStringW(u32, const u16 *, int, u16 *, int);
API int __stdcall EnumCalendarInfoA(int(__stdcall *)(char *), u32, u32, u32);
API int __stdcall GetModuleHandleExA(u32, const char *, HANDLE *);
API HANDLE __stdcall GetModuleHandleA(const char *);
API HANDLE __stdcall CreateFileMappingA(HANDLE, void *, u32, u32, u32, const char *);
API void *__stdcall MapViewOfFile(HANDLE, u32, u32, u32, u32);
API int __stdcall FlushViewOfFile(const void *, u32);
API int __stdcall UnmapViewOfFile(const void *);
API int __stdcall SetConsoleCursorPosition(HANDLE, u32);

API long __stdcall RegCreateKeyA(HANDLE, const char *, HANDLE *);
API long __stdcall RegSetValueExA(HANDLE, const char *, u32, u32, const void *, u32);
API long __stdcall RegQueryInfoKeyA(HANDLE, char *, u32 *, u32 *, u32 *, u32 *, u32 *, u32 *, u32 *, u32 *, u32 *, void *);
API long __stdcall RegDeleteKeyA(HANDLE, const char *);
API long __stdcall RegCloseKey(HANDLE);
API int __stdcall OpenProcessToken(HANDLE, u32, HANDLE *);
API int __stdcall CryptAcquireContextA(HANDLE *, const char *, const char *, u32, u32);
API int __stdcall CryptCreateHash(HANDLE, u32, HANDLE, u32, HANDLE *);
API int __stdcall CryptHashData(HANDLE, const void *, u32, u32);
API int __stdcall CryptGetHashParam(HANDLE, u32, void *, u32 *, u32);
API int __stdcall CryptDestroyHash(HANDLE);

API int __stdcall EnumPrintersA(u32, const char *, u32, void *, u32, u32 *, u32 *);
API int __stdcall OpenPrinterA(const char *, HANDLE *, void *);
API int __stdcall StartPage(HANDLE);
API HANDLE __stdcall SetWinMetaFileBits(u32, const void *, HANDLE, const void *);
API u32 __stdcall DdeInitializeA(u32 *, void *, u32, u32);
API int __stdcall IsClipboardFormatAvailable(u32);
API u32 __stdcall mixerGetNumDevs();
API u32 __stdcall mixerOpen(HANDLE *, u32, u32, u32, u32);
API u32 __stdcall midiOutOpen(HANDLE *, u32, u32, u32, u32);
API u32 __stdcall midiOutPrepareHeader(HANDLE, Midi *, u32);
API u32 __stdcall midiOutLongMsg(HANDLE, Midi *, u32);
API u32 __stdcall midiOutUnprepareHeader(HANDLE, Midi *, u32);
API u32 __stdcall midiOutClose(HANDLE);
API int __stdcall ImmReleaseContext(HANDLE, HANDLE);
API HANDLE __stdcall ImmAssociateContext(HANDLE, HANDLE);
API int __stdcall ImmSetCompositionWindow(HANDLE, const int *);
API int __stdcall ImmGetCompositionWindow(HANDLE, int *);
API HANDLE __stdcall ImmGetContext(HANDLE);
API HANDLE __stdcall CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API int __stdcall DestroyWindow(HANDLE);

API int __stdcall GetOpenFileNameA(Dialog *);
API int __stdcall PrintDlgA(void *);
API u32 __stdcall CommDlgExtendedError();
API short __stdcall GetFileTitleA(const char *, char *, u16);
API u32 __stdcall GetFileVersionInfoSizeW(const u16 *, u32 *);
API long __stdcall SHGetMalloc(void **);

API HANDLE __stdcall InternetOpenA(const char *, u32, const char *, const char *, u32);
API HANDLE __stdcall InternetOpenUrlA(HANDLE, const char *, const char *, u32, u32, u32);
API HANDLE __stdcall InternetConnectA(HANDLE, const char *, u16, const char *, const char *, u32, u32, u32);
API HANDLE __stdcall HttpOpenRequestA(HANDLE, const char *, const char *, const char *, const char *, const char **, u32, u32);
API int __stdcall InternetReadFile(HANDLE, void *, u32, u32 *);
API int __stdcall InternetCrackUrlA(const char *, u32, u32, Url *);
API int __stdcall InternetGetConnectedState(u32 *, u32);
API int __stdcall InternetCloseHandle(HANDLE);
extern "C" __declspec(dllimport) void *__cdecl ldap_init(const char *, u32);
extern "C" __declspec(dllimport) const char *__cdecl ldap_err2string(u32);
extern "C" __declspec(dllimport) u32 __cdecl ldap_simple_bind_s(void *, const char *, const char *);

API long __stdcall CreateStreamOnHGlobal(HANDLE, int, void **);
API long __stdcall GetHGlobalFromStream(void *, HANDLE *);
API u32 __stdcall GlobalSize(HANDLE);
API int __stdcall StringFromGUID2(const Guid *, u16 *, int);
API int __stdcall IsEqualGUID(const Guid *, const Guid *);
API long __stdcall RegisterDragDrop(HANDLE, void *);
API u16 *__stdcall SysAllocString(const u16 *);
API int __stdcall SysReAllocStringLen(u16 **, const u16 *, u32);
API void __stdcall SysFreeString(u16 *);
API long __stdcall VarBstrFromCy(long long, u32, u32, u16 **);

enum : u32 { NOT_THERE = 12163, HKCU = 0x80000001 };
template <int Slot, class... A> static long call(void *object, A... arguments) { return (*reinterpret_cast<long(__stdcall ***)(void *, A...)>(object))[Slot](object, arguments...); }
static bool same(const char *a, const char *b)
{
    while (*a && *a == *b) ++a, ++b;
    return *a == *b;
}
static bool starts(const char *a, const char *b, u32 length)
{
    for (u32 i = 0; i < length; ++i) if (a[i] != b[i]) return false;
    return !b[length];
}
static bool wide_same(const u16 *a, const char *b)
{
    while (*b && *a == static_cast<u8>(*b)) ++a, ++b;
    return !*a && !*b;
}

static char day[16];
static int __stdcall first_day(char *text)
{
    for (int i = 0; i < 15 && text[i]; ++i) day[i] = text[i];
    return 1;
}

// The test is started with options of the kit (--clock, --press) between the program's own.
static void command_line()
{
    const char *line = GetCommandLineA(), *own = " --own 7 \"two words\" --press";
    const u16 *wide = GetCommandLineW();
    int name = 1;
    while (line[name] && line[name] != '"') ++name; // the program's name stands in quotes
    say("its own words, and not the kit's", line[0] == '"' && line[name] && same(line + name + 1, own));
    say("in both ways", wide[0] == '"' && wide_same(wide, line));
}

static void pc()
{
    Version version = {276, 0, 0, 0, 0, {}};
    say("made for which Windows", GetProcessVersion(0) >> 16 >= 4 && GetVersionExW(&version) && version.major == 10 && version.platform == 2);
    SetFileApisToOEM(), SetFileApisToANSI();
    say("file names in Windows' letters", AreFileApisANSI());
    u16 name[32];
    u32 room = 32, small = 1, process = 0, all = 0;
    say("the PC's name", GetComputerNameW(name, &room) && room > 0 && room < 32 && !GetComputerNameW(name, &small) && small == room + 1);
    say("its processors", GetProcessAffinityMask(GetCurrentProcess(), &process, &all) && process && process == all);
    say("its drives", GetLogicalDriveStringsW(32, name) >= 4 && name[1] == ':' && name[2] == '\\');
    u32 time[2] = {}, again[2] = {};
    u16 date = 0, clock = 0;
    say("a time as MS-DOS has it", DosDateTimeToFileTime(0x2c21 /* 1 January 2002 */, 0x6c42 /* 13:34:04 */, time) && FileTimeToDosDateTime(time, &date, &clock) && date == 0x2c21 && clock == 0x6c42 && !FileTimeToDosDateTime(again, &date, &clock));
    say("the days of the week", EnumCalendarInfoA(first_day, 0x409, 1, 7) && same(day, "Monday"));
    u32 number = 0x1234567, copy = 0, done = 0;
    say("its own memory", ReadProcessMemory(GetCurrentProcess(), &number, &copy, 4, &done) && copy == number && done == 4 && !ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void *>(0x10), &copy, 4, &done) && !done);
    say("a text that is one", !IsBadStringPtrA("yes", 10) && IsBadStringPtrA(reinterpret_cast<const char *>(0x20), 10));
    const u16 wide[] = {0xff21, 0xff11, 0}, lock[] = {'o', 'n', 'c', 'e', 0};
    u16 folded[4] = {};
    say("narrow letters for broad ones", FoldStringW(0x10, wide, -1, folded, 4) == 3 && wide_same(folded, "A1"));
    HANDLE one = CreateMutexW(nullptr, 0, lock), two = CreateMutexA(nullptr, 0, "once");
    say("one mutex by two calls", one && two && GetLastError() == 183);
    HANDLE module = nullptr;
    say("the program itself", GetModuleHandleExA(0, nullptr, &module) && module == GetModuleHandleA(nullptr));
    say("no console", !SetConsoleCursorPosition(reinterpret_cast<HANDLE>(7), 0) && GetLastError() == 6);
}

static void files()
{
    char text[8] = "";
    int file = _lcreat("old.txt", 0);
    say("a file as 16-bit Windows made them", file != -1 && _lwrite(file, "letters", 7) == 7 && _llseek(file, 3, 0) == 3 && !_lclose(file));
    file = _lopen("old.txt", 0);
    say("and read", file != -1 && _llseek(file, -4, 2) == 3 && _lread(file, text, 7) == 4 && same(text, "ters") && !_lclose(file));
    OpenFile_ about = {};
    file = OpenFile("old.txt", &about, 2 /* read and write */);
    HANDLE map = CreateFileMappingA(reinterpret_cast<HANDLE>(file), nullptr, 4, 0, 0, nullptr);
    char *view = static_cast<char *>(map ? MapViewOfFile(map, 2, 0, 0, 0) : nullptr);
    if (view) view[0] = 'L';
    say("a view of it, written now", view && FlushViewOfFile(view, 0) && !_llseek(file, 0, 0) && _lread(file, text, 1) == 1 && text[0] == 'L' && UnmapViewOfFile(view));
    CloseHandle(map), _lclose(file);
    say("and none of that name", DeleteFileA("old.txt") && _lopen("old.txt", 0) == -1);
}

#include "first_questions.h"
#include "shared_memory.h"

static void file_memory()
{
    OpenFile_ about = {};
    int file = OpenFile("grows.txt", &about, 0x1002 /* a new one, to read and write */);
    _lwrite(file, "abc", 3);
    file_as_memory(reinterpret_cast<HANDLE>(file));
    char text = 0;
    say("and the file has it", _llseek(file, 0, 2) == 0x18000 && _llseek(file, 0x10000, 0) == 0x10000 && _lread(file, &text, 1) == 1 && text == 'x');
    _lclose(file), DeleteFileA("grows.txt");
}

static void security()
{
    HANDLE key = nullptr, provider = nullptr, hash = nullptr, token = nullptr;
    u32 keys = 9, values = 0, longest = 0, largest = 0, size = 20;
    RegCreateKeyA(reinterpret_cast<HANDLE>(HKCU), "Software\\the_pc test", &key);
    RegSetValueExA(key, "short", 0, 4, &size, 4), RegSetValueExA(key, "a longer one", 0, 1, "text and more", 14);
    say("what a key holds", !RegQueryInfoKeyA(key, nullptr, nullptr, nullptr, &keys, nullptr, nullptr, &values, &longest, &largest, nullptr, nullptr) && !keys && values == 2 && longest == 12 && largest == 14);
    RegCloseKey(key), RegDeleteKeyA(reinterpret_cast<HANDLE>(HKCU), "Software\\the_pc test");
    u8 digest[20] = {};
    say("SHA-1", CryptAcquireContextA(&provider, nullptr, nullptr, 1, 0xf0000000) && CryptCreateHash(provider, 0x8004, nullptr, 0, &hash) && CryptHashData(hash, "abc", 3, 0) && CryptGetHashParam(hash, 2, digest, &size, 0) && digest[0] == 0xa9 && digest[19] == 0x9d && CryptDestroyHash(hash));
    say("no rights to ask for", !OpenProcessToken(GetCurrentProcess(), 0x28, &token) && GetLastError());
}

static void not_here()
{
    u32 bytes = 9, count = 9, dde = 0;
    HANDLE printer = reinterpret_cast<HANDLE>(1);
    say("no printers", EnumPrintersA(6, nullptr, 5, nullptr, 0, &bytes, &count) && !bytes && !count && !OpenPrinterA("LaserJet", &printer, nullptr) && !printer && StartPage(nullptr) == -1);
    say("no metafiles", !SetWinMetaFileBits(4, "abcd", nullptr, nullptr));
    say("no programs to talk to", DdeInitializeA(&dde, nullptr, 0, 0) == 0x400f && !IsClipboardFormatAvailable(1) && RegisterDragDrop(nullptr, nullptr) < 0);
    say("no mixer", !mixerGetNumDevs() && mixerOpen(&printer, 0, 0, 0, 0) == 2);
    HANDLE desk = CreateWindowExA(0, "STATIC", "", 0, 0, 0, 20, 20, nullptr, nullptr, nullptr, nullptr), context = ImmGetContext(desk);
    int form[7] = {2, 30, 40}, back[7] = {};
    say("a window has an input context, and no window has none", context && !ImmGetContext(nullptr) && ImmReleaseContext(desk, context));
    say("which keeps what it is told", ImmSetCompositionWindow(context, form) && ImmGetCompositionWindow(context, back) && back[0] == 2 && back[2] == 40);
    say("it can be taken away, and given back", ImmAssociateContext(desk, nullptr) == context && !ImmGetContext(desk) && !ImmAssociateContext(desk, context) && ImmGetContext(desk) == context);
    DestroyWindow(desk);
    say("no printer dialog, and why", !PrintDlgA(&bytes) && CommDlgExtendedError() == 0x1008);
    char file[64] = "saved.dat", title[16] = "";
    Dialog dialog = {76, nullptr, nullptr, "Games\0*.sav\0All\0*.*\0", nullptr, 0, 1, file, 64, {}};
    say("a file dialog that nobody answers", !GetOpenFileNameA(&dialog) && !CommDlgExtendedError() && same(file, "saved.dat"));
    say("the last part of a name", !GetFileTitleA("C:\\Games\\one.sav", title, 16) && same(title, "one.sav") && GetFileTitleA("C:\\Games\\one.sav", title, 2) == 8);
    HANDLE out = nullptr;
    char all_off[] = "\xf0\x7e\x7f\x09\x01\xf7";
    Midi message = {all_off, 6, 0, 0, 0, nullptr, 0, 0, {}};
    say("a long MIDI message", !midiOutOpen(&out, 0xffffffff, 0, 0, 0) && !midiOutPrepareHeader(out, &message, sizeof message) && message.flags == 2 && !midiOutLongMsg(out, &message, sizeof message) && message.flags == 3 && !midiOutUnprepareHeader(out, &message, sizeof message));
    midiOutClose(out);
}

static void internet()
{
    HANDLE session = InternetOpenA("test", 0, nullptr, nullptr, 0);
    u32 flags = 0, got = 1;
    say("a session, but no connection", session && !InternetOpenUrlA(session, "http://localhost/", nullptr, 0, 0, 0) && GetLastError() == NOT_THERE);
    say("to anywhere", !InternetConnectA(session, "localhost", 80, nullptr, nullptr, 3, 0, 0) && !HttpOpenRequestA(session, "GET", "/", nullptr, nullptr, nullptr, 0, 0) && GetLastError() == NOT_THERE);
    say("and nothing to read", !InternetReadFile(session, &got, 4, &got) && !got && !InternetGetConnectedState(&flags, 0));
    const char address[] = "http://me:word@example.org:8080/a/b.php?x=1";
    char host[32] = "";
    Url url = {};
    url.size = 60, url.host = host, url.host_length = 32, url.path_length = url.extra_length = url.user_length = 1;
    say("an address taken apart", InternetCrackUrlA(address, 0, 0, &url) && url.kind == 3 && url.port == 8080 && same(host, "example.org") && url.host_length == 11 && url.path == address + 31 && starts(url.path, "/a/b.php", url.path_length) && starts(url.extra, "?x=1", url.extra_length) && starts(url.user, "me", url.user_length));
    say("not any text", !InternetCrackUrlA("no address", 0, 0, &url) && GetLastError() == 12006 && InternetCloseHandle(session));
}

API int __stdcall GetProcessWorkingSetSize(HANDLE, u32 *, u32 *);
API int __stdcall SetProcessWorkingSetSize(HANDLE, u32, u32);
static void working_set()
{
    HANDLE self = reinterpret_cast<HANDLE>(-1);
    u32 least = 0, most = 0, now = 0, top = 0;
    bool known = GetProcessWorkingSetSize(self, &least, &most) && least && least < most;
    bool kept = SetProcessWorkingSetSize(self, least * 2, most * 2) && SetProcessWorkingSetSize(self, ~0u, ~0u) && GetProcessWorkingSetSize(self, &now, &top) && now == least * 2 && top == most * 2;
    say("the memory kept at hand", known && kept && !SetProcessWorkingSetSize(self, most, least));
}

static void directory()
{
    u32 error = ldap_simple_bind_s(nullptr, "me", "word");
    say("no directory server", !ldap_init("localhost", 389) && error == 0x51 && same(ldap_err2string(error), "Server Down"));
}

static void objects()
{
    void *stream = nullptr, *copy = nullptr, *memory = nullptr;
    HANDLE block = nullptr;
    u32 done = 0;
    long long place = 0;
    char text[8] = "";
    say("a stream in memory", !CreateStreamOnHGlobal(nullptr, 1, &stream) && stream && !call<4>(stream, "abcdef", 6u, &done) && done == 6);
    say("read from its middle", !call<5>(stream, 2ll, 0u, &place) && place == 2 && !call<3>(stream, text, 7u, &done) && done == 4 && same(text, "cdef"));
    say("a second reader", !call<13>(stream, &copy) && !call<5>(copy, 0ll, 0u, nullptr) && !call<3>(copy, text, 2u, &done) && text[0] == 'a');
    u32 stat[18] = {};
    say("how long it is", !call<12>(stream, stat, 1u) && stat[1] == 2 && stat[2] == 6 && !GetHGlobalFromStream(stream, &block) && GlobalSize(block) >= 6);
    say("let go", call<2>(copy) == 0 && call<2>(stream) == 0);
    say("the shell's memory", !SHGetMalloc(&memory) && memory);
    void *piece = reinterpret_cast<void *>(call<3>(memory, 100u));
    say("which gives and takes", piece && !call<5>(memory, piece));
    const Guid id = {0x12345678, 0x9abc, 0xdef0, {1, 2, 3, 4, 5, 6, 7, 8}}, twin = id;
    u16 name[40];
    say("an identifier in letters", StringFromGUID2(&id, name, 40) == 39 && wide_same(name, "{12345678-9ABC-DEF0-0102-030405060708}") && !StringFromGUID2(&id, name, 10) && IsEqualGUID(&id, &twin));
    const u16 letters[] = {'o', 'n', 'e', 't', 'w', 'o', 0};
    u16 *string = SysAllocString(letters), *money = nullptr;
    say("a shorter text", SysReAllocStringLen(&string, string + 3, 3) && wide_same(string, "two"));
    say("money", !VarBstrFromCy(-12500ll, 0x409, 0, &money) && wide_same(money, "-1.25"));
    SysFreeString(string), SysFreeString(money);
    u32 zero = 0;
    const u16 none[] = {'n', 'o', 'n', 'e', '.', 'd', 'l', 'l', 0};
    say("no version of a file that is not there", !GetFileVersionInfoSizeW(none, &zero));
}

extern "C" void start()
{
    command_line(), pc(), first_questions(), files(), shared_memory(), file_memory(), security(), not_here(), internet(), directory(), working_set(), objects();
    ExitProcess(failures);
}
