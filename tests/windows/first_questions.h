// What a larger game asks when it starts: the version of Windows, room on the disk, the processors' speed, who else is running. For both sizes.
#pragma once
extern "C" {
__declspec(dllimport) void *__stdcall LoadLibraryA(const char *);
__declspec(dllimport) void *__stdcall GetProcAddress(void *, const char *);
}

template <class F> static F *asked(const char *library, const char *name) { return reinterpret_cast<F *>(GetProcAddress(LoadLibraryA(library), name)); }

static void first_questions()
{
    enum : u32 { MINOR = 1, MAJOR = 2, PACK = 0x20, AT_LEAST = 3, LESS = 4 };
    struct WideVersion { u32 size, major, minor, build, platform; u16 text[128], pack, pack_minor, suites; u8 kind, more; };
    static_assert(sizeof(WideVersion) == 284, "as on Windows");
    auto condition = asked<unsigned long long __stdcall(unsigned long long, u32, u8)>("kernel32.dll", "VerSetConditionMask");
    auto verify = asked<int __stdcall(WideVersion *, u32, unsigned long long)>("kernel32.dll", "VerifyVersionInfoW");
    auto is = [&](u32 major, u32 minor, u16 pack, u8 how) {
        WideVersion version = {sizeof(WideVersion), major, minor, 0, 0, {}, pack, 0, 0, 0, 0};
        return verify(&version, MAJOR | MINOR | PACK, condition(condition(condition(0, MAJOR, how), MINOR, how), PACK, how)) != 0;
    };
    say("10.0 is later than 6.1, and than XP with its third service pack", is(6, 1, 0, AT_LEAST) && is(5, 1, 3, AT_LEAST) && is(10, 0, 0, AT_LEAST));
    say("and not than 10.1", !is(10, 1, 0, AT_LEAST) && GetLastError() == 1150 && is(10, 1, 0, LESS) && !is(6, 1, 0, LESS));

    const u16 here[] = {'.', 0}, event[] = {'r', 'u', 'n', 's', 0}, layout[] = {'0', '0', '0', '0', '0', '4', '0', '9', 0};
    auto room = asked<int __stdcall(const u16 *, unsigned long long *, unsigned long long *, unsigned long long *)>("kernel32.dll", "GetDiskFreeSpaceExW");
    unsigned long long mine = 0, whole = 0, unused = 0;
    say("room on the disk", room(here, &mine, &whole, &unused) && mine && mine <= whole && unused <= whole && room(nullptr, &mine, nullptr, nullptr));

    struct Processor { u32 number, most, now, limit, deepest, idle; } each[64] = {};
    auto power = asked<int __stdcall(int, void *, u32, void *, u32)>("powrprof.dll", "CallNtPowerInformation");
    say("the processors' speed", !power(11, nullptr, 0, each, sizeof each) && each[0].number == 0 && each[0].most > 1000 && each[0].now && power(11, nullptr, 0, each, 4) == static_cast<int>(0xc0000023) && power(0, nullptr, 0, each, sizeof each) < 0);

    auto make = asked<HANDLE __stdcall(void *, int, int, const char *)>("kernel32.dll", "CreateEventA");
    auto open = asked<HANDLE __stdcall(u32, int, const u16 *)>("kernel32.dll", "OpenEventW");
    auto semaphore = asked<HANDLE __stdcall(u32, int, const char *)>("kernel32.dll", "OpenSemaphoreA");
    say("no other one runs yet", !open(2, 0, event) && GetLastError() == 2);
    HANDLE first = make(nullptr, 1, 1, "runs"), second = open(2, 0, event);
    say("now one does, and it is an event", first && second && !semaphore(2, 0, "runs") && GetLastError() == 6);
    CloseHandle(second), CloseHandle(first);

    u16 name[16] = {};
    auto load = asked<void *__stdcall(const u16 *, u32)>("user32.dll", "LoadKeyboardLayoutW");
    auto key = asked<u32 __stdcall(u32, u32, void *)>("user32.dll", "MapVirtualKeyExW");
    auto named = asked<int __stdcall(u16 *)>("user32.dll", "GetKeyboardLayoutNameW");
    void *const keys = load(layout, 0);
    say("the keyboard", keys && key('A', 0, keys) == 0x1e && named(name) && name[6] == '0' && name[7] == '9' && !name[8]);

    auto keep = asked<int __stdcall(const u16 *, const u16 *, const u16 *)>("kernel32.dll", "WriteProfileStringW");
    auto kept = asked<u32 __stdcall(const u16 *, const u16 *, const u16 *, u16 *, u32)>("kernel32.dll", "GetProfileStringW");
    say("WIN.INI", keep(event, here, layout) && kept(event, here, nullptr, name, 16) == 8 && name[5] == '4' && keep(event, nullptr, nullptr) && !kept(event, here, nullptr, name, 16));

    u16 clock[9] = {};
    char day[9] = "";
    auto time = asked<int __cdecl(u16 *, __SIZE_TYPE__)>("msvcrt.dll", "_wstrtime_s");
    auto date = asked<int __cdecl(char *, __SIZE_TYPE__)>("msvcrt.dll", "_strdate_s");
    say("the time and the day, with room for them", !time(clock, 9) && clock[2] == ':' && clock[5] == ':' && !clock[8] && time(clock, 8) == 34 && !clock[0] && !date(day, 9) && day[2] == '/' && day[5] == '/' && date(nullptr, 9) == 22);
    auto print_p = asked<int __cdecl(char *, __SIZE_TYPE__, const char *, __builtin_va_list)>("msvcrt.dll", "_vsprintf_p");
    auto by_number = [&](const char *format, ...) {
        static char out[64];
        __builtin_va_list rest;
        __builtin_va_start(rest, format);
        const int n = print_p(out, 64, format, rest);
        __builtin_va_end(rest);
        return n < 0 ? "refused" : static_cast<const char *>(out);
    };
    auto same_text = [](const char *a, const char *b) { while (*a && *a == *b) ++a, ++b; return *a == *b; };
    say("printf by numbers, where large ones take two places", same_text(by_number("%3$s %1$.2f %2$I64d %4$d|%3$s", 0.25, 1ll << 40, "x", 7), "x 0.25 1099511627776 7|x"));
    const char *const broad = by_number("%1$-64d|%2$d", 5, 6); // more than the 64 letters there is room for
    say("a width of 64 is no large number, and has no room", same_text(broad, "refused") && same_text(by_number("%1$-4d|%2$d", 5, 6), "5   |6"));
    say("both kinds in one are refused", same_text(by_number("%1$d %d", 5, 6), "refused"));

    auto days = asked<int __stdcall(u16, u16, double *)>("oleaut32.dll", "DosDateTimeToVariantTime");
    auto dos = asked<int __stdcall(double, u16 *, u16 *)>("oleaut32.dll", "VariantTimeToDosDateTime");
    double when = 0;
    u16 dos_day = 0, dos_time = 0;
    say("the time of MS-DOS in days", days(0x2c21 /* 1 January 2002 */, 0x6000 /* noon */, &when) && when == 37257.5 && dos(when, &dos_day, &dos_time) && dos_day == 0x2c21 && dos_time == 0x6000 && !days(0, 0, &when) && !dos(100, &dos_day, &dos_time));
    say("29 February", days(0x285d /* 2000 */, 0, &when) && when == 36585 && days(0x2861, 0, &when) && when == 36586);

    auto key_make = asked<long __stdcall(HANDLE, const char *, HANDLE *)>("advapi32.dll", "RegCreateKeyA");
    auto key_open = asked<long __stdcall(HANDLE, const char *, HANDLE *)>("advapi32.dll", "RegOpenKeyA");
    auto key_gone = asked<long __stdcall(HANDLE, const char *)>("shlwapi.dll", "SHDeleteKeyA");
    HANDLE const mine_all = reinterpret_cast<HANDLE>(static_cast<__INTPTR_TYPE__>(static_cast<int>(0x80000001)));
    HANDLE made_key = nullptr, found_key = nullptr;
    say("a key with all in it goes", !key_make(mine_all, "Software\\first questions\\one\\two", &made_key) && !key_gone(mine_all, "Software\\first questions") && key_open(mine_all, "Software\\first questions\\one", &found_key) == 2);

    auto begin = asked<int __stdcall(u32, const u16 *)>("d3d9.dll", "D3DPERF_BeginEvent");
    auto end = asked<int __stdcall()>("d3d9.dll", "D3DPERF_EndEvent");
    say("no graphics debugger", !begin(0, event) && !end() && !asked<u32 __stdcall()>("d3d9.dll", "D3DPERF_GetStatus")());
    say("nobody hears of a fault", asked<int __stdcall(void *, u32)>("faultrep.dll", "ReportFault")(nullptr, 0) == 3);
}
