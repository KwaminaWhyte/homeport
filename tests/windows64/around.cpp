// Calls around a game: jobs, rights, Windows Runtime's strings, the desktop, dates and error texts. All found by name, as programs that
// also run on older Windows do.
#include "report.h"
#include "../windows/first_questions.h"

template <class F> static F *ask(const char *library, const char *name)
{
    void *found = GetProcAddress(LoadLibraryA(library), name);
    if (!found) say(name, false), ExitProcess(1);
    return (F *)found;
}
static bool same(const wchar_t *a, const wchar_t *b) { while (*a && *a == *b) ++a, ++b; return *a == *b; }
API HANDLE GetCurrentProcess();
API void *CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, void *, void *, void *, void *);
API int DestroyWindow(void *);

static void jobs()
{
    auto create = ask<HANDLE(void *, const wchar_t *)>("kernel32.dll", "CreateJobObjectW");
    auto assign = ask<int(HANDLE, HANDLE)>("kernel32.dll", "AssignProcessToJobObject");
    auto set = ask<int(HANDLE, int, void *, u32)>("kernel32.dll", "SetInformationJobObject");
    auto query = ask<int(HANDLE, int, void *, u32, u32 *)>("kernel32.dll", "QueryInformationJobObject");
    auto in_job = ask<int(HANDLE, HANDLE, int *)>("kernel32.dll", "IsProcessInJob");
    int in = 1;
    HANDLE job = create(nullptr, nullptr);
    say("a program starts outside every job", job && in_job(GetCurrentProcess(), nullptr, &in) && !in);
    u32 limits[36] = {}, back[36] = {}, used = 0;
    limits[4] = 0x2000; // end the processes when the job is closed
    say("a job keeps its limits", set(job, 9, limits, sizeof limits) && query(job, 9, back, sizeof back, &used) && used == 144 && back[4] == 0x2000);
    say("a program can join a job", assign(job, GetCurrentProcess()) && in_job(GetCurrentProcess(), job, &in) && in);
    SetLastError(0);
    say("what is no job is refused", !assign((HANDLE)0x7777, GetCurrentProcess()) && GetLastError() == 6);
}

static void rights()
{
    auto open = ask<int(HANDLE, u32, HANDLE *)>("advapi32.dll", "OpenProcessToken");
    auto about = ask<int(HANDLE, int, void *, u32, u32 *)>("advapi32.dll", "GetTokenInformation");
    auto value = ask<int(const wchar_t *, const wchar_t *, u64 *)>("advapi32.dll", "LookupPrivilegeValueW");
    auto adjust = ask<int(HANDLE, int, const void *, u32, void *, u32 *)>("advapi32.dll", "AdjustTokenPrivileges");
    HANDLE token = nullptr;
    u32 elevated = 7, size = 0;
    say("not an administrator", open(GetCurrentProcess(), 8, &token) && about(token, 20, &elevated, 4, &size) && elevated == 0 && size == 4);
    alignas(8) u8 user[64];
    SetLastError(0);
    const bool asked = !about(token, 1, nullptr, 0, &size) && GetLastError() == 122 && size <= sizeof user;
    say("the user has a name in numbers", asked && about(token, 1, user, sizeof user, &size) && *(u8 **)user == user + 16 && user[16] == 1 && user[17] == 5);
    struct { u32 count; u32 id[2]; u32 on; } want = {1, {}, 2};
    u64 id = 0;
    const int found = value(nullptr, L"SeDebugPrivilege", &id);
    memcpy(want.id, &id, 8);
    say("a right that the user lacks", found && adjust(token, 0, &want, 0, nullptr, nullptr) && GetLastError() == 1300);
    say("a token closes", CloseHandle(token));
}

// PhysFS asks for the user's folder this way, and every program made with Go for the rest.
static void beginnings()
{
    auto open = ask<int(HANDLE, u32, HANDLE *)>("advapi32.dll", "OpenProcessToken");
    auto folder = ask<int(HANDLE, wchar_t *, u32 *)>("userenv.dll", "GetUserProfileDirectoryW");
    auto narrow_folder = ask<int(HANDLE, char *, u32 *)>("userenv.dll", "GetUserProfileDirectoryA");
    HANDLE token = nullptr;
    wchar_t path[260] = {};
    char narrow[260] = {};
    u32 size = 0, wanted = 0, again = 260;
    open(GetCurrentProcess(), 8, &token);
    SetLastError(0);
    say("the size of the user's folder", !folder(token, nullptr, &size) && GetLastError() == 122 && size > 4);
    wanted = size;
    bool good = folder(token, path, &size) && size == wanted && path[1] == ':' && path[2] == '\\' && !path[size - 1] && path[size - 2] && path[size - 2] != '\\';
    good = good && narrow_folder(token, narrow, &again) && again == wanted;
    for (u32 i = 0; i < wanted; ++i) good = good && narrow[i] == (char)path[i];
    say("the user's folder", good);
    CloseHandle(token);

    u8 noise[32] = {};
    u32 set = 0;
    say("random numbers", ask<int(void *, u64)>("bcryptprimitives.dll", "ProcessPrng")(noise, sizeof noise));
    for (u8 one : noise) set += one != 0;
    say("they are random", set > 20);

    auto mode = ask<u32()>("kernel32.dll", "GetErrorMode");
    auto set_mode = ask<u32(u32)>("kernel32.dll", "SetErrorMode");
    set_mode(0x8003);
    say("how errors are shown", mode() == 0x8003 && mode() == 0x8003);
    say("what is reported of them", !ask<int(u32)>("wer.dll", "WerSetFlags")(4) && !ask<int(HANDLE, u32 *)>("wer.dll", "WerGetFlags")(GetCurrentProcess(), &set) && set == 4);

    // This test runs with a silent driver for the kit's SDL. A game's own SDL would look for one of that name in Windows.
    char driver[40];
    say("the kit's drivers are its own", !ask<u32(const char *, char *, u32)>("kernel32.dll", "GetEnvironmentVariableA")("SDL_VIDEO_DRIVER", driver, sizeof driver));

    u32 major = 0, minor = 7, build = 0;
    ask<void(u32 *, u32 *, u32 *)>("ntdll.dll", "RtlGetNtVersionNumbers")(&major, &minor, &build);
    say("the version in numbers", major == 10 && !minor && build == (0xf0000000u | 19045));
    struct Version { u32 size, major, minor, build, platform; wchar_t pack[128]; u16 more[4]; } want = {sizeof(Version), 10, 0, 14393};
    auto mask = ask<u64(u64, u32, u8)>("kernel32.dll", "VerSetConditionMask");
    auto verify = ask<u32(Version *, u32, u64)>("ntdll.dll", "RtlVerifyVersionInfo");
    const u64 at_least = mask(mask(mask(0, 2, 3), 1, 3), 4, 3);
    say("Windows 10 of 2016 or later", !verify(&want, 7, at_least));
    want.build = 22000;
    say("not Windows 11", verify(&want, 7, at_least) == 0xc0000059u);
    const u64 block = (u64)ask<void *()>("ntdll.dll", "RtlGetCurrentPeb")();
    say("the process block", *(void **)(block + 0x10) == GetModuleHandleA(nullptr));
}

static void runtime()
{
    auto start = ask<int(int)>("combase.dll", "RoInitialize");
    auto make = ask<int(const wchar_t *, u32, void **)>("combase.dll", "WindowsCreateString");
    auto refer = ask<int(const wchar_t *, u32, void *, void **)>("combase.dll", "WindowsCreateStringReference");
    auto text = ask<const wchar_t *(void *, u32 *)>("combase.dll", "WindowsGetStringRawBuffer");
    auto free = ask<int(void *)>("combase.dll", "WindowsDeleteString");
    auto factory = ask<int(void *, const void *, void **)>("combase.dll", "RoGetActivationFactory");
    void *one = nullptr, *two = nullptr, *none = &one, *object = &one;
    u32 length = 0;
    alignas(8) u8 header[24];
    static const u8 id[16] = {};
    say("Windows Runtime starts", start(1) >= 0);
    say("one of its strings", make(L"Windows.Gaming", 7, &one) == 0 && same(text(one, &length), L"Windows") && length == 7);
    say("one around a text of the program", refer(L"Gaming", 6, header, &two) == 0 && same(text(two, &length), L"Gaming") && length == 6);
    say("a reference must end where its text ends", refer(L"Gaming", 3, header, &two) == (int)0x80070057);
    say("an empty one is null", make(L"", 0, &none) == 0 && !none && *text(nullptr, &length) == 0 && length == 0);
    say("its classes are not there", factory(one, id, &object) == (int)0x80040154 && !object);
    say("a string goes", free(one) == 0 && free(nullptr) == 0);
}

static void desktop()
{
    auto class_name = ask<int(void *, wchar_t *, int)>("user32.dll", "GetClassNameW");
    auto class_name_a = ask<int(void *, char *, int)>("user32.dll", "GetClassNameA");
    auto adjust = ask<int(int *, u32, int, u32, u32)>("user32.dll", "AdjustWindowRectExForDpi");
    auto plain = ask<int(int *, u32, int, u32)>("user32.dll", "AdjustWindowRectEx");
    auto aware = ask<u64(u64)>("user32.dll", "SetThreadDpiAwarenessContext");
    auto bounds = ask<int(void *, u32, void *, u32)>("dwmapi.dll", "DwmGetWindowAttribute");
    auto key = ask<short(wchar_t, void *)>("user32.dll", "VkKeyScanExW");
    void *window = CreateWindowExA(0, "STATIC", "words", 0x10000000, 0, 0, 200, 100, nullptr, nullptr, nullptr, nullptr);
    wchar_t name[16] = {};
    char small[4] = {};
    say("a window's class", class_name(window, name, 16) == 6 && (name[0] | 32) == 's' && (name[5] | 32) == 'c');
    say("cut short", class_name_a(window, small, 4) == 3 && !small[3] && class_name(window, name, 4) == 3 && !name[3]);
    SetLastError(0);
    say("of no window", class_name((void *)0x7777, name, 16) == 0 && GetLastError() == 1400);
    int a[4] = {0, 0, 300, 200}, b[4] = {0, 0, 300, 200}, place[4] = {};
    say("a frame for a screen's points", adjust(a, 0xcf0000, 0, 0, 96) && plain(b, 0xcf0000, 0, 0) && a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3]);
    const u64 before = aware((u64)-4);
    say("a thread's way with points", before && aware(before) == (u64)-4 && aware(0) == 0);
    say("where the desktop draws a window", bounds(window, 9, place, 16) == 0 && place[2] > place[0]);
    say("a key for a letter", key(L'a', nullptr) == 0x41 && key(L'A', nullptr) == 0x141 && key(0x4e00, nullptr) == -1);
    auto count = ask<int(void *)>("comctl32.dll", "ImageList_GetImageCount"), gone = ask<int(void *)>("comctl32.dll", "ImageList_Destroy");
    auto size = ask<int(void *, int *, int *)>("comctl32.dll", "ImageList_GetIconSize");
    ask<void()>("comctl32.dll", (const char *)17)();
    int wide = 0, high = 0;
    void *list = ask<void *(int, int, u32, int, int)>("comctl32.dll", "ImageList_Create")(24, 12, 0x20, 1, 1);
    void *other = ask<void *(void *)>("comctl32.dll", "ImageList_Duplicate")(list);
    say("a list of pictures, and one like it", list && other && other != list && count(list) == 0 && size(other, &wide, &high) && wide == 24 && high == 12 && gone(list) && gone(other));
    DestroyWindow(window);
}

static void machine()
{
    struct Info { void *base; u32 size; void *entry; } info = {};
    auto modules = ask<int(HANDLE, void **, u32, u32 *)>("psapi.dll", "EnumProcessModules");
    auto about = ask<int(HANDLE, void *, Info *, u32)>("psapi.dll", "GetModuleInformation");
    auto name = ask<u32(HANDLE, void *, wchar_t *, u32)>("psapi.dll", "GetModuleBaseNameW");
    void *first = nullptr;
    u32 needs = 0;
    wchar_t text[64] = {};
    say("the first module is the program", modules(GetCurrentProcess(), &first, 8, &needs) && needs >= 8 && first == GetModuleHandleA(nullptr));
    say("how large it is", about(GetCurrentProcess(), first, &info, sizeof info) && info.base == first && (u64)&failures - (u64)first < info.size);
    // The last part of the program's own path: "around.exe" in an app, the name of the runner in a test.
    wchar_t path[260] = {};
    const wchar_t *own = path;
    ask<u32(void *, wchar_t *, u32)>("kernel32.dll", "GetModuleFileNameW")(nullptr, path, 260);
    for (const wchar_t *at = path; *at; ++at) if (*at == '\\') own = at + 1;
    u32 length = 0;
    while (own[length]) ++length;
    say("what it is called", own != path && length > 6 && name(GetCurrentProcess(), first, text, 64) == length && same(text, own));
    char plain[8] = {};
    say("and in narrow text, cut", ask<u32(HANDLE, void *, char *, u32)>("kernel32.dll", "K32GetModuleBaseNameA")(GetCurrentProcess(), nullptr, plain, 7) == 6 && plain[0] == (char)own[0] && plain[5] == (char)own[5] && !plain[6]);
    void *none = &none;
    say("no class of another program", ask<u32(const void *, u32, void *, const void *, void **)>("ole32.dll", "CoGetClassObject")("sixteen letters", 1, nullptr, "sixteen letters", &none) == 0x80040154 && !none);
    say("no console at first", !ask<u32(u32 *, u32)>("kernel32.dll", "GetConsoleProcessList")(&needs, 1) && GetLastError() == 6);
    struct Place { short x, y; };
    u32 done = 0;
    wchar_t seen[4] = {};
    say("a console of its own", ask<int()>("kernel32.dll", "AllocConsole")() && ask<u32(u32 *, u32)>("kernel32.dll", "GetConsoleProcessList")(&needs, 1) == 1);
    HANDLE screen = ask<HANDLE(u32)>("kernel32.dll", "GetStdHandle")(~0u - 10);
    say("that keeps what is written", ask<int(HANDLE, const wchar_t *, u32, u32 *, void *)>("kernel32.dll", "WriteConsoleW")(screen, L"ab\ncd", 5, &done, nullptr) && done == 5 &&
        ask<int(HANDLE, wchar_t *, u32, Place, u32 *)>("kernel32.dll", "ReadConsoleOutputCharacterW")(screen, seen, 2, {0, 1}, &done) && same(seen, L"cd"));
    say("until it goes", ask<int()>("kernel32.dll", "FreeConsole")() && !ask<int()>("kernel32.dll", "FreeConsole")());
    u64 idle = 0, kernel = 0, user = 0;
    say("what the processor did", ask<int(u64 *, u64 *, u64 *)>("kernel32.dll", "GetSystemTimes")(&idle, &kernel, &user) && kernel >= idle && user);
    void *object = &object;
    static const u8 id[16] = {};
    say("no Direct3D 12 yet", ask<int(void *, u32, const void *, void **)>("d3d12.dll", "D3D12CreateDevice")(nullptr, 0xb000, id, &object) < 0 && !object);
    say("not from the store", ask<int(u32 *, void *)>("kernel32.dll", "GetCurrentPackageId")(&needs, nullptr) == 15700);
}

static void texts()
{
    struct Time { u16 year, month, weekday, day, hour, minute, second, thousandth; } time = {2003, 2, 0, 8, 15, 4, 9, 0};
    using Format = int(u32, u32, const Time *, const wchar_t *, wchar_t *, int);
    auto date = ask<Format>("kernel32.dll", "GetDateFormatW"), clock = ask<Format>("kernel32.dll", "GetTimeFormatW");
    auto message = ask<u32(u32, const void *, u32, u32, wchar_t *, u32, void *)>("kernel32.dll", "FormatMessageW");
    wchar_t text[64] = {};
    say("a date in the program's own form", date(0x409, 0, &time, L"ddd, yyyy-MM-dd", text, 64) == 16 && same(text, L"Sat, 2003-02-08"));
    say("in German", date(0x407, 0, &time, L"d. MMMM", text, 64) == 11 && same(text, L"8. Februar"));
    say("a time in the program's own form", clock(0x409, 0, &time, L"HH'h'mm", text, 64) == 6 && same(text, L"15h04"));
    say("an error in words", message(0x1200, nullptr, 2, 0, text, 64, nullptr) == 44 && same(text, L"The system cannot find the file specified.\r\n"));
    auto narrow = ask<u32(u32, const void *, u32, u32, char *, u32, void *)>("kernel32.dll", "FormatMessageA");
    say("and none without a place for it", !message(0x1300, nullptr, 2, 0, nullptr, 0, nullptr) && !narrow(0x1100, nullptr, 0x78, 0x400, nullptr, 0, nullptr));
}

extern "C" void start()
{
    jobs();
    rights();
    beginnings();
    runtime();
    desktop();
    machine();
    texts();
    first_questions();
    ExitProcess(failures);
}
