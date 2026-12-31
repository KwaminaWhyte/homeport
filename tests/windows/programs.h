// Programs that start each other: tests/python/test_programs.py runs it. Without words the program checks; with words, it is one that was
// started and does what they say. Include report.h first.
#pragma once

API int __stdcall CreateProcessA(const char *, char *, void *, void *, int, u32, void *, const char *, void *, void *);
API int __stdcall CreateProcessW(const wchar_t *, wchar_t *, void *, void *, int, u32, void *, const wchar_t *, void *, void *);
API int __stdcall GetExitCodeProcess(HANDLE, u32 *);
API int __stdcall TerminateProcess(HANDLE, u32);
API HANDLE __stdcall OpenProcess(u32, int, u32);
API u32 __stdcall GetProcessId(HANDLE);
API u32 __stdcall WinExec(const char *, u32);
API u32 __stdcall WaitForInputIdle(HANDLE, u32);
API u32 __stdcall GetCurrentProcessId();
API u32 __stdcall WaitForSingleObject(HANDLE, u32);
API HANDLE __stdcall CreateThread(void *, decltype(sizeof 0), u32(__stdcall *)(void *), void *, u32, u32 *);
API const char *__stdcall GetCommandLineA();
API u32 __stdcall GetModuleFileNameA(HANDLE, char *, u32);
API u32 __stdcall GetCurrentDirectoryA(u32, char *);
API int __stdcall CreateDirectoryA(const char *, void *);
API u32 __stdcall GetEnvironmentVariableA(const char *, char *, u32);
API int __stdcall SetEnvironmentVariableA(const char *, const char *);
API HANDLE __stdcall CreateFileA(const char *, u32, u32, void *, u32, u32, HANDLE);
API int __stdcall ReadFile(HANDLE, void *, u32, u32 *, void *);
API int __stdcall WriteFile(HANDLE, const void *, u32, u32 *, void *);
API int __stdcall DeleteFileA(const char *);
API int __stdcall CreatePipe(HANDLE *, HANDLE *, void *, u32);
API int __stdcall PeekNamedPipe(HANDLE, void *, u32, u32 *, u32 *, u32 *);
API HANDLE __stdcall GetStdHandle(u32);
API u32 __stdcall GetFileType(HANDLE);
API int __stdcall RegCreateKeyExA(HANDLE, const char *, u32, char *, u32, u32, void *, HANDLE *, u32 *);
API int __stdcall RegSetValueExA(HANDLE, const char *, u32, u32, const void *, u32);
API int __stdcall RegQueryValueExA(HANDLE, const char *, u32 *, u32 *, void *, u32 *);
API int __stdcall RegCloseKey(HANDLE);
API HANDLE __stdcall ShellExecuteA(HANDLE, const char *, const char *, const char *, const char *, int);
API int __stdcall ShellExecuteExW(void *);

API HANDLE __stdcall CreateToolhelp32Snapshot(u32, u32);
API int __stdcall Process32First(HANDLE, void *);
API u32 __stdcall ResumeThread(HANDLE);
API int __stdcall Process32Next(HANDLE, void *);
API int __stdcall QueryFullProcessImageNameA(HANDLE, u32, char *, u32 *);

namespace programs {

using Size = decltype(sizeof 0);
struct Info { HANDLE process, thread; u32 process_id, thread_id; };
struct Startup { u32 size; void *rest[17]; }; // 68 bytes, or 104 with the last four u32 in two places
struct Run { u32 size, mask; HANDLE window; const wchar_t *verb, *file, *words, *folder; int show; HANDLE instance; void *list; const wchar_t *type; HANDLE key; u32 hot; HANDLE icon, process; };
static_assert(sizeof(Run) == (sizeof(void *) == 8 ? 112 : 60), "SHELLEXECUTEINFO");
enum : u32 { ALWAYS = 0xffffffffu, STILL_ACTIVE = 259, NOT_YET = 258, NOT_FOUND = 2, WRONG_PARAMETER = 87, NOT_SUPPORTED = 50, WRONG_FOLDER = 267, BUSY = 1450, ACCESS_VIOLATION = 0xc0000005u, WIDE_ENVIRONMENT = 0x400 };

// Room for a few texts at a time: a large frame would need a function of the compiler's library.
enum { ROOM = 700, TEXTS = 64 };
template <class T> T *room() { static T all[TEXTS][ROOM]; static u32 next; return all[next++ % TEXTS]; }
struct Text { // joins texts and numbers
    char *const all = room<char>();
    u32 used = 0;
    Text() { *all = 0; }
    Text &operator<<(const char *text) { while (*text && used < ROOM - 1) all[used++] = *text++; all[used] = 0; return *this; }
    Text &operator<<(u32 number)
    {
        char digits[11];
        int i = 10;
        for (digits[10] = 0; i == 10 || number; number /= 10) digits[--i] = (char)('0' + number % 10);
        return *this << digits + i;
    }
    operator char *() { return all; }
};
struct Wide { // of plain letters, or those of the page 1252 that are the same in Unicode
    wchar_t *const all = room<wchar_t>();
    Wide(const char *text) { u32 i = 0; for (; text[i]; ++i) all[i] = (unsigned char)text[i]; all[i] = 0; }
    operator wchar_t *() { return all; }
};
static bool same(const char *one, const char *other) { while (*one && *one == *other) ++one, ++other; return *one == *other; }
static bool begins(const char *text, const char *with) { while (*with && *text == *with) ++text, ++with; return !*with; }
static u32 number(const char *text) { u32 value = 0; while (*text >= '0' && *text <= '9') value = value * 10 + (u32)(*text++ - '0'); return value; }
static const char *after(const char *text, char stop) { while (*text && *text != stop) ++text; return *text ? text + 1 : text; }

static char own[300]; // this program
static Text beside(const char *name) // a file next to it: any program of them may be started in another folder
{
    Text path;
    u32 length = 0;
    path << own;
    for (u32 i = 0; own[i]; ++i) if (own[i] == '\\') length = i + 1;
    path.all[path.used = length] = 0;
    return path << name;
}

static HANDLE open_file(const char *name, bool write) { return CreateFileA(name, write ? 0x40000000 : 0x80000000, 3, nullptr, write ? 2 : 3, 0, nullptr); }
static bool there(const char *name)
{
    HANDLE file = open_file(name, false);
    return file != (HANDLE)-1 && CloseHandle(file);
}
static void write(const char *name, const char *text)
{
    HANDLE file = open_file(name, true);
    u32 length = 0, done = 0;
    while (text[length]) ++length;
    WriteFile(file, text, length, &done, nullptr);
    CloseHandle(file);
}
static bool holds(const char *name, const char *text) // and it is gone after that
{
    char found[1200];
    u32 done = 0;
    HANDLE file = open_file(name, false);
    if (file == (HANDLE)-1) return false;
    ReadFile(file, found, sizeof found - 1, &done, nullptr);
    CloseHandle(file);
    found[done] = 0;
    if (!same(found, text)) OutputDebugStringA("found: "), OutputDebugStringA(found), OutputDebugStringA("\nwanted: "), OutputDebugStringA(text), OutputDebugStringA("\n");
    DeleteFileA(name);
    return same(found, text);
}
static HANDLE const CURRENT_USER = (HANDLE)(Size)(int)0x80000001;
static u32 shared(u32 set) // a number in the registry: gives what was there, and sets the next when it is not 0
{
    HANDLE key;
    u32 value = 0, size = 4;
    RegCreateKeyExA(CURRENT_USER, "Software\\Programs test", 0, nullptr, 0, 0xf003f, nullptr, &key, nullptr);
    RegQueryValueExA(key, "number", nullptr, nullptr, &value, &size);
    if (set) RegSetValueExA(key, "number", 0, 4, &set, 4);
    RegCloseKey(key);
    return value;
}

static bool start(const char *words, Info *info, void *environment = nullptr, const char *folder = nullptr)
{
    Text command;
    command << "\"" << own << "\" " << words;
    Startup startup = {sizeof startup};
    return CreateProcessA(nullptr, command, nullptr, nullptr, 0, 0, environment, folder, &startup, info);
}
static u32 end_of(Info &info)
{
    u32 code = 0;
    WaitForSingleObject(info.process, ALWAYS);
    GetExitCodeProcess(info.process, &code);
    CloseHandle(info.process), CloseHandle(info.thread);
    return code;
}
static u32 run(const char *words, void *environment = nullptr, const char *folder = nullptr)
{
    Info info;
    return start(words, &info, environment, folder) ? end_of(info) : 0xdead;
}

// Pipes, in this program and as the standard handles of another.
struct Handles { Size size; void *texts[3]; u32 places[7], flags; unsigned short show, more; void *rest; HANDLE in, out, error; };
static_assert(sizeof(Handles) == (sizeof(void *) == 8 ? 104 : 68), "STARTUPINFO");
enum : u32 { BROKEN_PIPE = 109, INPUT = (u32)-10, OUTPUT = (u32)-11, ERRORS = (u32)-12, USE_HANDLES = 0x100, MUCH = 300000 };
static bool put(HANDLE to, const char *text)
{
    u32 length = 0, done = 0;
    while (text[length]) ++length;
    return WriteFile(to, text, length, &done, nullptr) && done == length;
}
static bool gets(HANDLE from, const char *wanted) // exactly that, in as many pieces as it comes
{
    for (; *wanted; ++wanted) {
        char one = 0;
        u32 done = 0;
        if (!ReadFile(from, &one, 1, &done, nullptr) || !done || one != *wanted) return false;
    }
    return true;
}
static bool ends(HANDLE from)
{
    char one;
    u32 done = 9;
    SetLastError(0);
    return !ReadFile(from, &one, 1, &done, nullptr) && !done && GetLastError() == BROKEN_PIPE;
}
static u32 echo() // gives back all it gets, and how much it was
{
    static char some[5000];
    u32 done = 0, all = 0;
    if (GetFileType(GetStdHandle(INPUT)) != 3 || !put(GetStdHandle(ERRORS), "ready")) return 1;
    while (ReadFile(GetStdHandle(INPUT), some, sizeof some, &done, nullptr)) {
        if (!WriteFile(GetStdHandle(OUTPUT), some, done, &done, nullptr)) return 2;
        all += done;
    }
    return GetLastError() == BROKEN_PIPE ? all : 3;
}
static u32 __stdcall puts_much(void *to)
{
    static char some[MUCH];
    u32 done = 0;
    for (u32 i = 0; i < MUCH; ++i) some[i] = (char)(i % 251);
    WriteFile(to, some, MUCH, &done, nullptr);
    CloseHandle(to);
    return done;
}
static u32 __stdcall puts_later(void *to) { return Sleep(30), put(to, "later"); }
static void pipes()
{
    HANDLE from = nullptr, to = nullptr;
    char text[16] = {};
    u32 copied = 9, there = 9, left = 9, done = 0;
    say("a pipe", CreatePipe(&from, &to, nullptr, 0) && from && to && GetFileType(from) == 3);
    say("that is empty", PeekNamedPipe(from, text, sizeof text, &copied, &there, &left) && !copied && !there && !left);
    say("can be looked into", put(to, "one two") && PeekNamedPipe(from, text, 3, &copied, &there, nullptr) && copied == 3 && there == 7 && same(text, "one"));
    say("gives what is there, and does not wait for more", ReadFile(from, text, sizeof text, &done, nullptr) && done == 7 && begins(text, "one two"));
    CloseHandle(CreateThread(nullptr, 0, puts_later, to, 0, nullptr));
    say("lets other threads run while one waits", gets(from, "later"));
    put(to, "last"), CloseHandle(to);
    say("and ends when nobody can write any more", gets(from, "last") && ends(from) && !PeekNamedPipe(from, nullptr, 0, nullptr, &there, nullptr) && GetLastError() == BROKEN_PIPE);
    CloseHandle(from), CreatePipe(&from, &to, nullptr, 0), CloseHandle(from);
    SetLastError(0);
    say("or to read", !WriteFile(to, text, 4, &done, nullptr) && GetLastError() == BROKEN_PIPE);
    CloseHandle(to);

    Info info = {};
    Handles handles = {sizeof handles};
    HANDLE answers, errors;
    CreatePipe(&handles.in, &to, nullptr, 0), CreatePipe(&answers, &handles.out, nullptr, 0), CreatePipe(&errors, &handles.error, nullptr, 0);
    handles.flags = USE_HANDLES;
    say("a program gets them", CreateProcessA(nullptr, Text() << "\"" << own << "\" echo", nullptr, nullptr, 1, 0, nullptr, nullptr, &handles, &info));
    Info none = {};
    write(beside("engine.exe"), "MZ");
    say("one that is not in the app gets none", !CreateProcessA(beside("engine.exe"), nullptr, nullptr, nullptr, 1, 0, nullptr, nullptr, &handles, &none) && GetLastError() == NOT_SUPPORTED);
    DeleteFileA(beside("engine.exe"));
    CloseHandle(handles.in), CloseHandle(handles.out), CloseHandle(handles.error);
    say("and says something", gets(errors, "ready"));
    say("and answers", put(to, "are you there\n") && gets(answers, "are you there\n"));
    CloseHandle(CreateThread(nullptr, 0, puts_much, to, 0, nullptr));
    u32 good = 0;
    for (static char some[7000]; ReadFile(answers, some, sizeof some, &done, nullptr); ) for (u32 i = 0; i < done; ++i) good += some[i] == (char)(good % 251);
    say("much at the same time, both ways", good == MUCH);
    say("and ends with its input", end_of(info) == MUCH + 14);
    CloseHandle(answers), CloseHandle(errors);
}

// What a started one does.
static u32 child(const char *command, const char *words)
{
    Info info;
    if (begins(words, "code ")) return number(words + 5);
    if (begins(words, "stay")) for (;;) Sleep(1000);
    if (begins(words, "echo")) return echo();
    if (begins(words, "crash")) return *(volatile u32 *)16;
    if (begins(words, "end ")) return TerminateProcess((HANDLE)-1, number(words + 4)), 1;
    if (begins(words, "tell")) {
        char folder[300], value[100] = "none";
        GetCurrentDirectoryA(sizeof folder, folder);
        GetEnvironmentVariableA("PROGRAMS_TEST", value, sizeof value);
        write(beside("told.txt"), Text() << command << "|" << folder << "|" << value);
        return shared(43);
    }
    if (begins(words, "wait")) { // until the file is gone
        write(beside("waits.txt"), "");
        while (there(beside("waits.txt"))) Sleep(5);
        return 5;
    }
    if (begins(words, "round ")) { // starts itself and ends, again and again
        if (start(Text() << "round " << number(words + 6) + 1, &info)) return 0;
        const u32 error = GetLastError();
        write(beside("round.new"), Text() << number(words + 6) << "|" << error);
        write(beside("round.txt"), "");
        return 0;
    }
    if (begins(words, "deep")) { // each waits for the next: gives how many there were
        const u32 below = run("deep");
        return below == 0xdead ? 1 : below + 1;
    }
    if (begins(words, "peer ")) { // one that another program of the game started, as soon as it is there
        char path[300] = "";
        HANDLE peer = nullptr;
        while (!(peer = OpenProcess(0x101000, 0, number(words + 5)))) Sleep(5);
        u32 length = sizeof path;
        const bool named = peer && QueryFullProcessImageNameA(peer, 0, path, &length) && length > 11 && same(path + length - 11, "\\second.exe");
        return named && WaitForSingleObject(peer, 0) == NOT_YET && !TerminateProcess(peer, 1) ? 11 : 0;
    }
    if (begins(words, "parent ")) { // the one that started it, by its number
        HANDLE parent = OpenProcess(0x100000, 0, number(words + 7));
        return parent && WaitForSingleObject(parent, 0) == NOT_YET && !OpenProcess(0x100000, 0, 1) && GetLastError() == WRONG_PARAMETER ? 9 : 0;
    }
    return 0xbad;
}

static u32 parent_of(u32 id) // by the list of processes: 0 when it is not there
{
    static struct { u32 size, usage, id; Size heap; u32 module, threads, parent; int priority; u32 flags; char file[260]; } one;
    HANDLE all = CreateToolhelp32Snapshot(2, 0);
    u32 parent = 0;
    one.size = sizeof one;
    for (int more = Process32First(all, &one); more; more = Process32Next(all, &one)) if (one.id == id) parent = one.parent;
    CloseHandle(all);
    return parent;
}

static volatile u32 turns;
static char until_then[300];
static u32 __stdcall counts(void *) // it lets the one that waits go, after a while
{
    for (;;) if (Sleep(1), ++turns == 20) DeleteFileA(until_then);
}

using Spawn = Size(__cdecl *)(int, const char *, const char *, ...);
using SpawnList = Size(__cdecl *)(int, const char *, const char *const *);
static void check(const char *c_library)
{
    Info info = {};
    u32 code = 0;
    const u32 first = run("code 1");
    say("it starts itself", first == 1);
    if (first != 1) return say_number("error ", GetLastError());
    say("an exit code of 32 bits", run("code 3221225785") == 0xc0000139u && run("code 0") == 0 && run("code 259") == 259);
    say("a program that ends itself", run("end 305419896") == 0x12345678);
    say("one that falls over", run("crash") == ACCESS_VIOLATION);

    say("one that runs", start("wait", &info) && info.process && info.thread && info.process_id && info.process_id != GetCurrentProcessId() && GetProcessId(info.process) == info.process_id);
    if (!info.process) return;
    while (!there(beside("waits.txt"))) Sleep(5);
    say("is not over", GetExitCodeProcess(info.process, &code) && code == STILL_ACTIVE && WaitForSingleObject(info.process, 20) == NOT_YET && !WaitForInputIdle(info.process, 100));
    char path[300] = "";
    u32 room_for = sizeof path;
    say("and is in the list of processes, with this one before it", parent_of(info.process_id) == GetCurrentProcessId());
    say("and says which file it is", QueryFullProcessImageNameA(info.process, 0, path, &room_for) && same(path, own));
    HANDLE other = OpenProcess(0x1f0fff, 0, info.process_id);
    say("and has more than one handle", other && other != info.process && GetProcessId(other) == info.process_id);
    Text waits = beside("waits.txt");
    for (u32 i = 0; i <= waits.used; ++i) until_then[i] = waits.all[i];
    CreateThread(nullptr, 0, counts, nullptr, 0, nullptr);
    say("its end is waited for, while other threads go on", end_of(info) == 5 && !WaitForSingleObject(other, 0) && GetExitCodeProcess(other, &code) && code == 5);
    CloseHandle(other);

    Startup startup = {sizeof startup};
    write(beside("told.txt"), "nothing yet");
    say("one that is suspended", CreateProcessA(nullptr, Text() << "\"" << own << "\" tell", nullptr, nullptr, 0, 4, nullptr, nullptr, &startup, &info));
    say("does nothing", WaitForSingleObject(info.process, 300) == NOT_YET && holds(beside("told.txt"), "nothing yet"));
    say("until it is let go", ResumeThread(info.thread) == 1 && !ResumeThread(info.thread) && end_of(info) != 0xbad && there(beside("told.txt")));
    DeleteFileA(beside("told.txt"));
    say("and it can be ended before that", CreateProcessA(nullptr, Text() << "\"" << own << "\" stay", nullptr, nullptr, 0, 4, nullptr, nullptr, &startup, &info) && TerminateProcess(info.process, 78) && end_of(info) == 78);

    say("one that is ended", start("stay", &info) && TerminateProcess(info.process, 77) && end_of(info) == 77);

    // Command line, folder, environment, and the registry both ways.
    Text all;
    all << "\"" << own << "\" tell  \"two words\" \xe9 ";
    const Text elsewhere = beside("other");
    CreateDirectoryA(elsewhere.all, nullptr);
    char entries[] = "A=1\0PROGRAMS_TEST=b =c\0";
    shared(42);
    Wide own_wide(own), command(all), folder(elsewhere.all), tell(Text() << "\"" << own << "\" tell");
    char here[300];
    GetCurrentDirectoryA(sizeof here, here);
    say("CreateProcessW", CreateProcessW(own_wide, command, nullptr, nullptr, 0, 0, entries, folder, nullptr, &info) && end_of(info) == 42);
    say("what one is told", holds(beside("told.txt"), Text() << all << "|" << elsewhere.all << "|b =c"));
    say("the registry is the same", shared(42) == 43);
    SetEnvironmentVariableA("PROGRAMS_TEST", "handed on");
    say("CreateProcessA", run("tell") == 42 && holds(beside("told.txt"), Text() << "\"" << own << "\" tell|" << here << "|handed on"));
    Text bare; // the folder has a space
    bare << own << " tell";
    say("a name with a space and without quotes gets them", CreateProcessA(nullptr, bare, nullptr, nullptr, 0, 0, nullptr, nullptr, nullptr, &info) && end_of(info) == 43 &&
        holds(beside("told.txt"), Text() << "\"" << own << "\" tell|" << here << "|handed on"));
    wchar_t wide_entries[] = L"X=1\0PROGRAMS_TEST=wide\0";
    say("an environment of 16-bit letters", CreateProcessW(own_wide, tell, nullptr, nullptr, 0, WIDE_ENVIRONMENT, wide_entries, nullptr, nullptr, &info) && end_of(info) == 43 &&
        holds(beside("told.txt"), Text() << "\"" << own << "\" tell|" << here << "|wide"));

    // What does not work, and how it says so.
    SetLastError(0);
    char missing[] = "missing.exe -x", empty[] = "";
    say("a program that is not there", !CreateProcessA(nullptr, missing, nullptr, nullptr, 0, 0, nullptr, nullptr, nullptr, &info) && GetLastError() == NOT_FOUND && !info.process);
    write(beside("not_ours.exe"), "MZ");
    say("one that is not in the app", !CreateProcessA(beside("not_ours.exe"), nullptr, nullptr, nullptr, 0, 0, nullptr, nullptr, nullptr, &info) && GetLastError() == NOT_SUPPORTED);
    DeleteFileA(beside("not_ours.exe"));
    say("no name at all", !CreateProcessA(nullptr, empty, nullptr, nullptr, 0, 0, nullptr, nullptr, nullptr, &info) && GetLastError() == WRONG_PARAMETER);
    say("a folder that is not there", run("code 1", nullptr, beside("nowhere")) == 0xdead && GetLastError() == WRONG_FOLDER);
    say("WinExec", WinExec("missing.exe", 1) == 2 && WinExec(Text() << "\"" << own << "\" wait", 1) > 31);
    while (!there(beside("waits.txt"))) Sleep(5);
    DeleteFileA(beside("waits.txt"));
    say("the one that started it", run(Text() << "parent " << GetCurrentProcessId()) == 9);

    pipes();

    // The shell, and the list of the app's programs. The helper stays until this one has ended.
    Wide words("code 1234");
    Run shell = {sizeof shell, 0x40, nullptr, nullptr, own_wide, words, nullptr, 1};
    say("ShellExecuteExW", ShellExecuteExW(&shell) && (Size)shell.instance > 32 && shell.process);
    info.process = shell.process, info.thread = nullptr;
    say("gives something to wait for", end_of(info) == 1234);
    say("ShellExecuteA", (Size)ShellExecuteA(nullptr, "open", "missing.exe", nullptr, nullptr, 1) == 2);
    char helper[] = "tools\\second stay";
    say("a program of the list", CreateProcessA(nullptr, helper, nullptr, nullptr, 0, 0, nullptr, nullptr, nullptr, &info) && info.process);
    write(beside("helper.txt"), Text() << info.process_id);
    Info peer;
    say("a program that the same one started", start(Text() << "peer " << info.process_id, &peer) && end_of(peer) == 11);
    CloseHandle(info.process), CloseHandle(info.thread);

    // Microsoft's C library. The words are joined as they are, so a name with a space has its quotes.
    HANDLE library = LoadLibraryA(c_library);
    auto spawnl = (Spawn)GetProcAddress(library, "_spawnl");
    auto spawnv = (SpawnList)GetProcAddress(library, "_spawnv");
    const char *const list[] = {"first", "code", "8", nullptr};
    say("_spawnl waits", (u32)spawnl(0, own, "first", "code", "7", nullptr) == 7 && (u32)spawnv(0, own, list) == 8);
    info.process = (HANDLE)spawnl(1, own, "first", "code", "9", nullptr);
    say("_spawnl goes on", info.process != (HANDLE)-1 && end_of(info) == 9);
    say("_spawnl of nothing", spawnl(0, "missing", "missing", nullptr) == (Size)-1);

    // Round in a circle: it ends by itself.
    const u32 deep = run("deep");
    say_number("at the same time: ", deep);
    say("each waits for the next", deep >= 8 && deep <= 15); // and the helper and this one are there too
    say("each starts the next", !run("round 1"));
    while (!there(beside("round.txt"))) Sleep(5);
    say("until it goes round", holds(beside("round.new"), "20|1450") && DeleteFileA(beside("round.txt")));
}

static u32 all(const char *c_library)
{
    GetModuleFileNameA(nullptr, own, sizeof own);
    const char *command = GetCommandLineA(), *words = *command == '"' ? after(command + 1, '"') : after(command, ' ');
    while (*words == ' ') ++words;
    if (*words) return child(command, words);
    if (begins(command, "first")) return 0xbad;
    char given[8];
    if (!GetEnvironmentVariableA("PROGRAMS_CHECK", given, sizeof given)) return 0xbad; // started without words
    SetEnvironmentVariableA("PROGRAMS_CHECK", nullptr);
    check(c_library);
    return failures;
}

} // namespace programs
