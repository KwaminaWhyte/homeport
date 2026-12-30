// Work for other threads, timers in a queue, sound that tells when it is done, names of files, versions, the registry's sizes.
#include "own_folder.h"
struct Time { u16 year, month, weekday, day, hour, minute, second, thousandth; };
struct Format { u16 tag, channels; u32 rate, bytes; u16 align, bits, more; };
struct Header { char *data; u32 size, recorded; u64 user; u32 flags, loops; void *next; u64 reserved; };
#include "../windows/time_zones.h"
API HANDLE CreateEventA(void *, int, int, const char *);
API int SetEvent(HANDLE);
API int ResetEvent(HANDLE);
API u32 WaitForSingleObject(HANDLE, u32);
API HANDLE CreateThread(void *, u64, u32 (*)(void *), void *, u32, u32 *);
API u32 GetCurrentThreadId();
API int QueueUserWorkItem(u32 (*)(void *), void *, u32);
API void *CreateThreadpoolWork(void (*)(void *, void *, void *), void *, void *);
API void SubmitThreadpoolWork(void *);
API void WaitForThreadpoolWorkCallbacks(void *, int);
API void CloseThreadpoolWork(void *);
API void *CreateThreadpoolWait(void (*)(void *, void *, void *, u32), void *, void *);
API void SetThreadpoolWait(void *, HANDLE, const long long *);
API void WaitForThreadpoolWaitCallbacks(void *, int);
API void CloseThreadpoolWait(void *);
API int RegisterWaitForSingleObject(HANDLE *, HANDLE, void (*)(void *, u8), void *, u32, u32);
API int UnregisterWaitEx(HANDLE, HANDLE);
API int CreateTimerQueueTimer(void **, void *, void (*)(void *, u8), void *, u32, u32, u32);
API int DeleteTimerQueueTimer(void *, void *, HANDLE);
API HANDLE CreateFileA(const char *, u32, u32, void *, u32, u32, HANDLE);
API int WriteFile(HANDLE, const void *, u32, u32 *, void *);
API int GetFileInformationByHandleEx(HANDLE, int, void *, u32);
API int SetFileInformationByHandle(HANDLE, int, const void *, u32);
API u32 GetFinalPathNameByHandleW(HANDLE, wchar_t *, u32, u32);
API HANDLE CreateMutexW(void *, int, const wchar_t *);
API HANDLE OpenMutexW(u32, int, const wchar_t *);
API int GetDiskFreeSpaceExW(const wchar_t *, u64 *, u64 *, u64 *);
API int GetLogicalProcessorInformationEx(int, void *, u32 *);
API int K32GetProcessMemoryInfo(HANDLE, void *, u32);
API int GetDateFormatW(u32, u32, const Time *, const wchar_t *, wchar_t *, int);
API wchar_t *lstrcpynW(wchar_t *, const wchar_t *, int);
API wchar_t *CharUpperW(wchar_t *);
API int CreateDirectoryA(const char *, void *);
API int RemoveDirectoryA(const char *);
API u32 waveOutOpen(HANDLE *, u32, const Format *, u64, u64, u32);
API u32 waveOutPrepareHeader(HANDLE, Header *, u32);
API u32 waveOutUnprepareHeader(HANDLE, Header *, u32);
API u32 waveOutWrite(HANDLE, Header *, u32);
API u32 waveOutReset(HANDLE);
API u32 waveOutClose(HANDLE);
API char *PathCombineA(char *, const char *, const char *);
API wchar_t *PathCombineW(wchar_t *, const wchar_t *, const wchar_t *);
API int PathAppendW(wchar_t *, const wchar_t *);
API int PathCanonicalizeW(wchar_t *, const wchar_t *);
API wchar_t *PathFindFileNameW(const wchar_t *);
API char *PathFindExtensionA(const char *);
API int PathRemoveFileSpecW(wchar_t *);
API void PathRemoveExtensionA(char *);
API int PathStripToRootA(char *);
API int PathMatchSpecW(const wchar_t *, const wchar_t *);
API int PathIsRelativeW(const wchar_t *);
API int PathQuoteSpacesA(char *);
API int PathFileExistsW(const wchar_t *);
API int PathIsDirectoryW(const wchar_t *);
API wchar_t *StrStrIW(const wchar_t *, const wchar_t *);
API int StrCmpNIA(const char *, const char *, int);
API int SHDeleteKeyW(u64, const wchar_t *);
API int RegCreateKeyExA(u64, const char *, u32, char *, u32, u32, void *, u64 *, u32 *);
API int RegOpenKeyExA(u64, const char *, u32, u32, u64 *);
API int RegCloseKey(u64);
API u32 GetFileVersionInfoSizeW(const wchar_t *, u32 *);
API int GetFileVersionInfoW(const wchar_t *, u32, u32, void *);
API int VerQueryValueW(const void *, const wchar_t *, void **, u32 *);

template <class T> static bool same(const T *a, const T *b)
{
    while (*a && *a == *b) ++a, ++b;
    return *a == *b;
}

static HANDLE done;
static u32 main_thread, worked, worked_on;
static u32 item(void *value) { return worked_on = GetCurrentThreadId(), worked += (u32)(u64)value, SetEvent(done), 0; }
static void of_pool(void *, void *context, void *work) { Sleep(5), *(int *)context += work != nullptr; }
struct Waited { int ready, late; bool right; };
static void of_wait(void *, void *context, void *wait, u32 result)
{
    auto w = (Waited *)context;
    w->ready += result == 0, w->late += result == 258, w->right = wait != nullptr;
    SetEvent(done);
}
static void of_object(void *context, u8 late) { ++*(late ? &((Waited *)context)->late : &((Waited *)context)->ready), SetEvent(done); }
static void waits()
{
    Waited w = {};
    HANDLE object = CreateEventA(nullptr, 0, 0, nullptr);
    void *wait = CreateThreadpoolWait(of_wait, &w, nullptr);
    SetThreadpoolWait(wait, object, nullptr);
    Sleep(20);
    const bool nothing = !w.ready && !w.late;
    SetEvent(object);
    say("the pool waits for an object", nothing && WaitForSingleObject(done, 3000) == 0 && w.ready == 1 && w.right);
    SetEvent(object), Sleep(20);
    say("once for each time it is set", w.ready == 1 && WaitForSingleObject(object, 0) == 0);
    const long long soon = -200000; // 20 ms
    SetThreadpoolWait(wait, object, &soon);
    say("or until the time is up", WaitForSingleObject(done, 3000) == 0 && w.late == 1 && w.ready == 1);
    SetThreadpoolWait(wait, object, nullptr), SetThreadpoolWait(wait, nullptr, nullptr);
    SetEvent(object), Sleep(20);
    say("and not when it is taken back", w.ready == 1 && w.late == 1);
    WaitForThreadpoolWaitCallbacks(wait, 1), CloseThreadpoolWait(wait);
    ResetEvent(object);

    HANDLE registered = nullptr;
    w = {};
    const bool made = RegisterWaitForSingleObject(&registered, object, of_object, &w, ~0u, 0);
    for (int i = 0; i < 2; ++i) SetEvent(object), WaitForSingleObject(done, 3000);
    say("a wait that goes on", made && w.ready == 2 && !w.late && UnregisterWaitEx(registered, (HANDLE)~0ull));
    SetEvent(object), Sleep(20);
    say("until it is ended", w.ready == 2 && WaitForSingleObject(object, 0) == 0);
    RegisterWaitForSingleObject(&registered, object, of_object, &w, 10, 8);
    Sleep(60), ResetEvent(done);
    say("a wait for one time", w.late == 1 && UnregisterWaitEx(registered, (HANDLE)~0ull));
}

static void of_timer(void *count, u8 fired) { if (fired && ++*(int *)count == 3) SetEvent(done); }

static void work()
{
    done = CreateEventA(nullptr, 0, 0, nullptr);
    say("work for another thread", QueueUserWorkItem(item, (void *)7, 0) && WaitForSingleObject(done, 3000) == 0 && worked == 7 && worked_on != main_thread);
    int count = 0;
    void *pool = CreateThreadpoolWork(of_pool, &count, nullptr);
    for (int i = 0; i < 4; ++i) SubmitThreadpoolWork(pool);
    WaitForThreadpoolWorkCallbacks(pool, 0);
    say("four times the same work", pool && count == 4);
    CloseThreadpoolWork(pool);
    void *timer = nullptr;
    count = 0;
    say("a timer three times", CreateTimerQueueTimer(&timer, nullptr, of_timer, &count, 10, 10, 0) && WaitForSingleObject(done, 3000) == 0 && count >= 3);
    say("and it stops", DeleteTimerQueueTimer(nullptr, timer, (HANDLE)~0ull) && (count = 0, Sleep(50), count == 0));
    waits();
    HANDLE mutex = CreateMutexW(nullptr, 0, L"more test"), again = OpenMutexW(0x1f0001, 0, L"more test");
    say("a lock by its name", mutex && again && !OpenMutexW(0x1f0001, 0, L"no such test"));
}

static u32 opened, closed, played, sound_thread;
static u64 sound_value;
static Header *last_played;
static void on_sound(HANDLE, u32 message, u64 value, Header *header, u64)
{
    sound_value = value, sound_thread = GetCurrentThreadId();
    if (message == 0x3bb) ++opened;
    if (message == 0x3bd) ++played, last_played = header, SetEvent(done);
    if (message == 0x3bc) ++closed, SetEvent(done);
}
static void sound()
{
    static char silence[4410];
    const Format format = {1, 1, 22050, 44100, 2, 16, 0};
    Header header = {silence, sizeof silence};
    HANDLE out = nullptr;
    say("sound opens", waveOutOpen(&out, ~0u, &format, (u64)on_sound, 0x123456789abcull, 0x30000) == 0 && out);
    waveOutPrepareHeader(out, &header, sizeof header), waveOutWrite(out, &header, sizeof header);
    say("and tells what it played", WaitForSingleObject(done, 5000) == 0 && opened == 1 && played == 1 && last_played == &header && header.flags & 1);
    say("with the program's value, on another thread", sound_value == 0x123456789abcull && sound_thread != main_thread);
    waveOutUnprepareHeader(out, &header, sizeof header), waveOutReset(out);
    say("and that it closed", waveOutClose(out) == 0 && WaitForSingleObject(done, 5000) == 0 && closed == 1);

    // Closing waits for the last news: SDL2 frees what its callback reads as soon as waveOutClose has returned.
    Header many[8] = {};
    played = closed = 0;
    waveOutOpen(&out, ~0u, &format, (u64)on_sound, 0, 0x30000);
    for (Header &one : many) one.data = silence, one.size = sizeof silence, waveOutPrepareHeader(out, &one, sizeof one), waveOutWrite(out, &one, sizeof one);
    const u32 failed = waveOutReset(out) | waveOutClose(out), heard = played, ended = closed;
    say("nothing comes after it has closed", !failed && heard == 8 && ended == 1);
}

static void names()
{
    char text[260];
    wchar_t wide[260];
    say("a folder and a file", same(PathCombineA(text, "C:\\game", "data\\one.txt"), "C:\\game\\data\\one.txt") && same(PathCombineA(text, "C:\\game\\", "..\\two"), "C:\\two") &&
        same(PathCombineA(text, "C:\\game", "D:\\two"), "D:\\two") && same(PathCombineA(text, "C:\\game", "\\two"), "C:\\two") && same(PathCombineW(wide, L"a", L"b"), L"a\\b"));
    say("dots in a name", PathCanonicalizeW(wide, L"C:\\a\\.\\b\\..\\c") && same(wide, L"C:\\a\\c") && PathAppendW(wide, L"d") && same(wide, L"C:\\a\\c\\d"));
    say("the parts of a name", same(PathFindFileNameW(L"C:\\a\\b.c"), L"b.c") && same(PathFindExtensionA("a.b\\c.txt"), ".txt") && !*PathFindExtensionA("a.b\\c") && PathRemoveFileSpecW(wide) && same(wide, L"C:\\a\\c"));
    PathCombineA(text, "C:\\my game", "one.txt"), PathRemoveExtensionA(text);
    say("without its end", same(text, "C:\\my game\\one") && PathQuoteSpacesA(text) && same(text, "\"C:\\my game\\one\""));
    PathCombineA(text, "C:\\a", "b");
    say("only the drive", PathStripToRootA(text) && same(text, "C:\\") && PathIsRelativeW(L"a\\b") && !PathIsRelativeW(L"\\a"));
    say("names that fit", PathMatchSpecW(L"Level01.DAT", L"*.txt;level??.dat") && !PathMatchSpecW(L"level1.dat", L"level??.dat") && PathMatchSpecW(L"any", L"*.*"));
    CreateDirectoryA("more_test", nullptr);
    say("a folder that is there", PathFileExistsW(L"more_test") && PathIsDirectoryW(L"more_test") && RemoveDirectoryA("more_test") && !PathFileExistsW(L"more_test"));
    const wchar_t *hay = L"One Needle";
    say("text in text", StrStrIW(hay, L"needle") == hay + 4 && !StrStrIW(hay, L"pin") && !StrCmpNIA("ABCd", "abcE", 3) && StrCmpNIA("ABCd", "abcE", 4) < 0);
    wchar_t letters[] = L"h\u00e9 a";
    say("large letters", same(CharUpperW(letters), L"H\u00c9 A") && CharUpperW((wchar_t *)'b') == (wchar_t *)'B' && same(lstrcpynW(wide, L"12345", 4), L"123"));
}

struct Rename { u32 how, none; void *folder; u32 bytes; wchar_t name[20]; };
static void by_handle()
{
    u32 done = 0;
    u8 yes = 1;
    HANDLE file = CreateFileA("more_one.tmp", 0xc0010000, 7, nullptr, 2, 0x80, nullptr);
    WriteFile(file, "12345678", 8, &done, nullptr);
    const u64 end = 5;
    u64 standard[3] = {};
    say("a file's size by its handle", SetFileInformationByHandle(file, 6, &end, 8) && GetFileInformationByHandleEx(file, 1, standard, sizeof standard) && standard[1] == 5);
    Rename to = {1, 0, nullptr, 24, L"more_two.tmp"};
    say("its name", SetFileInformationByHandle(file, 3, &to, sizeof to) && PathFileExistsW(L"more_two.tmp") && !PathFileExistsW(L"more_one.tmp"));
    wchar_t name[300];
    say("and where it is", GetFinalPathNameByHandleW(file, name, 300, 0) > 14 && StrStrIW(name, L"\\more_two.tmp"));
    say("it goes when it is closed", SetFileInformationByHandle(file, 4, &yes, 1) && PathFileExistsW(L"more_two.tmp") && CloseHandle(file) && !PathFileExistsW(L"more_two.tmp"));
}

static void computer()
{
    u64 mine = 0, total = 0, unused = 0, counters[10] = {};
    say("room on the disk", GetDiskFreeSpaceExW(L"C:\\", &mine, &total, &unused) && mine && total >= mine);
    u32 size = 0;
    static u8 cores[0x4000];
    say("its processors", !GetLogicalProcessorInformationEx(0, nullptr, &size) && GetLastError() == 122 && size && size <= sizeof cores && GetLogicalProcessorInformationEx(0, cores, &size) &&
        *(u32 *)(cores + 4) == 48 && *(u16 *)(cores + 30) == 1 && *(u64 *)(cores + 32) == 1);
    say("its memory", K32GetProcessMemoryInfo((HANDLE)~0ull, counters, 72) && counters[2] > 0x10000);
    const Time time = {2003, 2, 0, 28, 23, 30, 5, 0};
    wchar_t text[40];
    zones::check_zones();
    say("a date as text", GetDateFormatW(0x409, 0, &time, nullptr, text, 40) == 10 && same(text, L"2/28/2003"));
    u64 key = 0, inner = 0;
    RegCreateKeyExA(0xffffffff80000001ull, "Software\\Kit64More", 0, nullptr, 0, 0xf003f, nullptr, &key, nullptr);
    RegCreateKeyExA(key, "one\\two", 0, nullptr, 0, 0xf003f, nullptr, &inner, nullptr), RegCloseKey(inner), RegCloseKey(key);
    say("a key with all that is in it", SHDeleteKeyW(0xffffffff80000001ull, L"Software\\Kit64More") == 0 && RegOpenKeyExA(0xffffffff80000001ull, "Software\\Kit64More", 0, 1, &key) == 2);
    static u8 version[0x2000];
    void *found = nullptr;
    size = GetFileVersionInfoSizeW(L"kernel32.dll", nullptr);
    say("a library's version", size && size <= sizeof version && GetFileVersionInfoW(L"kernel32.dll", 0, size, version) && VerQueryValueW(version, L"\\", &found, &size) && size == 52 && *(u32 *)found == 0xfeef04bd);
}

// Two threads in catch blocks at the same time, and the first is done first.
static int alive;
struct Thrown { int value; Thrown(int v) : value(v) { ++alive; } Thrown(const Thrown &o) : value(o.value) { ++alive; } ~Thrown() { --alive, value = -1; } };
static HANDLE inside;
static NOINLINE void throws(int value) { throw Thrown(value); }
static u32 catcher(void *how_long)
{
    u32 got = 0;
    try { throws((int)(u64)how_long); }
    catch (const Thrown &t) { SetEvent(inside), Sleep((u32)(u64)how_long), got = (u32)t.value; }
    return got == (u64)how_long ? worked++, 0 : 1;
}
static void two_catch()
{
    inside = CreateEventA(nullptr, 0, 0, nullptr), worked = 0;
    HANDLE one = CreateThread(nullptr, 0, catcher, (void *)40, 0, nullptr);
    WaitForSingleObject(inside, 1000);
    HANDLE two = CreateThread(nullptr, 0, catcher, (void *)120, 0, nullptr);
    say("two threads catch at once", WaitForSingleObject(one, 3000) == 0 && WaitForSingleObject(two, 3000) == 0 && worked == 2 && alive == 0);
}

// Threads have an error number of their own, and their own place in a text they take apart.
static int *(*error_place)();
static char *(*next_word)(char *, const char *);
static int *others_place;
static u32 other_thread(void *)
{
    char text[] = "x y";
    others_place = error_place(), *others_place = 7;
    next_word(text, " ");
    return 0;
}
static void own_values()
{
    void *runtime = LoadLibraryA("ucrtbase.dll");
    error_place = (int *(*)())GetProcAddress(runtime, "_errno"), next_word = (char *(*)(char *, const char *))GetProcAddress(runtime, "strtok");
    char text[] = "one two";
    *error_place() = 3;
    char *first = next_word(text, " ");
    HANDLE thread = CreateThread(nullptr, 0, other_thread, nullptr, 0, nullptr);
    WaitForSingleObject(thread, 3000);
    char *second = next_word(nullptr, " ");
    say("each thread has its own errno", *error_place() == 3 && others_place && others_place != error_place());
    say("and its own place in strtok", first == text && second == text + 4);
}

struct Wanted { u32 size, flags; const char *source; u16 processor, language; const char *folder, *resource, *application; void *module; };
API HANDLE CreateActCtxA(const Wanted *);
API int ActivateActCtx(HANDLE, u64 *);
API int DeactivateActCtx(u32, u64);
API int QueryActCtxW(u32, HANDLE, void *, u32, void *, u64, u64 *);
static void contexts() // as programs do that would like the newer look of the dialogs
{
    const Wanted wanted = {sizeof wanted, 8, "shell32.dll", 0, 0, nullptr, (const char *)124, nullptr, nullptr};
    u64 cookie = 0, needed = 0;
    struct { HANDLE context; u32 flags; } now = {(HANDLE)1, 1};
    SetLastError(0);
    say("a manifest that is not there", CreateActCtxA(&wanted) == (HANDLE)~0ull && GetLastError() == 1813);
    say("no context can be the active one", ActivateActCtx(nullptr, &cookie) && cookie && DeactivateActCtx(0, cookie));
    say("which context there is", QueryActCtxW(0, nullptr, nullptr, 1, &now, sizeof now, &needed) && !now.context && !now.flags && needed == 16);
}

extern "C" void start()
{
    main_thread = GetCurrentThreadId();
    work();
    two_catch();
    own_values();
    sound();
    { OwnFolder folder; names(); by_handle(); }
    computer();
    contexts();
    ExitProcess(failures);
}
