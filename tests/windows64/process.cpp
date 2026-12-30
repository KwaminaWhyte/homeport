// What a program does with itself and beside others: locks on files, its own memory and modules, a value of the registry,
// addresses of the web, and the interface for secure connections, which has no package here.
#include "own_folder.h"

struct Overlapped { u64 a, b; u32 offset, high; HANDLE event; };
API HANDLE CreateFileA(const char *, u32, u32, void *, u32, u32, HANDLE);
API int DeleteFileA(const char *);
API int LockFile(HANDLE, u32, u32, u32, u32);
API int LockFileEx(HANDLE, u32, u32, u32, u32, Overlapped *);
API int UnlockFileEx(HANDLE, u32, u32, u32, Overlapped *);
API HANDLE CreateEventA(void *, int, int, const char *);
API HANDLE CreateThread(void *, u64, u32 (*)(void *), void *, u32, u32 *);
API u32 WaitForSingleObject(HANDLE, u32);
API HANDLE GetCurrentProcess();
API int ReadProcessMemory(HANDLE, const void *, void *, u64, u64 *);
API int WriteProcessMemory(HANDLE, void *, const void *, u64, u64 *);

template <class F> static F *ask(const char *library, const char *name)
{
    void *found = GetProcAddress(LoadLibraryA(library), name);
    if (!found) say(name, false), ExitProcess(1);
    return (F *)found;
}
static bool same(const wchar_t *a, const wchar_t *b) { while (*a && *a == *b) ++a, ++b; return *a == *b; }

enum : u32 { AT_ONCE = 1, ALONE = 2, VIOLATION = 33, NOT_LOCKED = 158, BAD_RANGE = 307, ALL = 0xffffffff };
static HANDLE open(const char *name) { return CreateFileA(name, 0xc0000000, 3, nullptr, 4, 0, nullptr); } // read and write, shared, made when it is not there
static bool lock(HANDLE file, u32 flags, u32 from, u32 size) { Overlapped at = {0, 0, from, 0, nullptr}; return LockFileEx(file, flags, 0, size, 0, &at); }
static bool unlock(HANDLE file, u32 from, u32 size) { Overlapped at = {0, 0, from, 0, nullptr}; return UnlockFileEx(file, 0, size, 0, &at); }
static bool refuses(HANDLE file, u32 flags, u32 from, u32 size) { SetLastError(0); return !lock(file, flags, from, size) && GetLastError() == VIOLATION; }

static HANDLE waiter_file;
static volatile int has_it;
static u32 waits(void *) { return has_it = lock(waiter_file, ALONE, 0, 10) ? 1 : 2, 0; }

static void locks()
{
    HANDLE one = open("a"), two = open("a"), other = open("b");
    say("two may read", lock(one, AT_ONCE, 0, 10) && lock(two, AT_ONCE, 5, 10));
    say("then nobody writes", refuses(one, AT_ONCE | ALONE, 0, 1) && refuses(two, AT_ONCE | ALONE, 9, 1));
    say("beside them it is free", lock(two, AT_ONCE | ALONE, 15, 1) && unlock(two, 15, 1));
    say("another file has locks of its own", lock(other, AT_ONCE | ALONE, 0, 10) && LockFile(other, 20, 0, 5, 0));
    say("both leave", unlock(one, 0, 10) && unlock(two, 5, 10) && !unlock(two, 5, 10) && GetLastError() == NOT_LOCKED);
    say("one writes, and may also read", lock(one, AT_ONCE | ALONE, 0, 10) && lock(one, AT_ONCE, 0, 10) && refuses(two, AT_ONCE, 0, 1));
    say("the first to go is the lock for writing", unlock(one, 0, 10) && lock(two, AT_ONCE, 0, 1) && unlock(two, 0, 1) && refuses(two, AT_ONCE | ALONE, 0, 1) && unlock(one, 0, 10));

    Overlapped all = {}, end = {0, 0, ALL, ALL, nullptr};
    say("a whole file, however large", LockFileEx(one, AT_ONCE | ALONE, 0, ALL, ALL, &all) && refuses(two, AT_ONCE, 5000, 1) && UnlockFileEx(one, 0, ALL, ALL, &all));
    say("no range ends behind the last byte", !LockFileEx(one, AT_ONCE, 0, 2, 0, &end) && GetLastError() == BAD_RANGE);
    all.a = 7, all.event = CreateEventA(nullptr, 1, 0, nullptr);
    say("its event tells of it", LockFileEx(one, ALONE, 0, 10, 0, &all) && !all.a && WaitForSingleObject(all.event, 0) == 0);

    waiter_file = two;
    HANDLE thread = CreateThread(nullptr, 0, waits, nullptr, 0, nullptr);
    Sleep(30);
    say("who may wait does", !has_it && WaitForSingleObject(thread, 0) == 258);
    say("until it is free", UnlockFileEx(one, 0, 10, 0, &all) && WaitForSingleObject(thread, 5000) == 0 && has_it == 1 && refuses(one, AT_ONCE, 0, 1));
    CloseHandle(two);
    say("a closed handle keeps nothing", lock(one, AT_ONCE | ALONE, 0, 10));
    CloseHandle(thread), CloseHandle(all.event), CloseHandle(one), CloseHandle(other);
    DeleteFileA("a"), DeleteFileA("b");
}

static void itself()
{
    u64 from = 0x1122334455667788, to = 0, moved = 9;
    HANDLE self = GetCurrentProcess();
    say("its own memory", ReadProcessMemory(self, &from, &to, 8, &moved) && to == from && moved == 8 && WriteProcessMemory(self, &to, &moved, 8, nullptr) && to == 8);
    say("where there is none", !ReadProcessMemory(self, (void *)16, &to, 8, &moved) && GetLastError() == 299 && !moved && !WriteProcessMemory(self, (void *)16, &to, 8, nullptr));

    void *modules[4] = {};
    u32 needs = 0;
    wchar_t text[260] = {}, path[260] = {};
    const u32 size = ask<u32(void *, wchar_t *, u32)>("kernel32.dll", "GetModuleFileNameW")(nullptr, path, 260);
    say("its modules", ask<int(HANDLE, void **, u32, u32 *, u32)>("kernel32.dll", "K32EnumProcessModulesEx")(self, modules, 32, &needs, 3) && needs >= 8 && modules[0] == GetModuleHandleA(nullptr));
    say("and their files", size && ask<u32(HANDLE, void *, wchar_t *, u32)>("psapi.dll", "GetModuleFileNameExW")(self, modules[0], text, 260) == size && same(text, path));

    struct { u32 size; u64 pages[10]; u32 handles, processes, threads; } about = {};
    auto performance = ask<int(void *, u32)>("kernel32.dll", "K32GetPerformanceInfo");
    say("the machine", sizeof about == 104 && performance(&about, sizeof about) && about.size == 104 && about.pages[3] > about.pages[4] && about.pages[3] * about.pages[9] >= 1u << 30 && !performance(&about, 8));
}

static void registry()
{
    void *user = (void *)0xffffffff80000001, *key = nullptr;
    auto set = ask<long(void *, const wchar_t *, const wchar_t *, u32, const void *, u32)>("advapi32.dll", "RegSetKeyValueW");
    auto open_key = ask<long(void *, const wchar_t *, u32, u32, void **)>("advapi32.dll", "RegOpenKeyExW");
    auto query = ask<long(void *, const wchar_t *, u32 *, u32 *, void *, u32 *)>("advapi32.dll", "RegQueryValueExW");
    u32 value = 42, back = 0, type = 0, size = 4;
    say("a value in a new key", !set(user, L"Software\\Homeport test\\process", L"answer", 4, &value, 4) && !open_key(user, L"Software\\Homeport test\\process", 0, 0xf003f, &key)
        && !query(key, L"answer", nullptr, &type, &back, &size) && type == 4 && back == 42);
    say("and in that key itself", !set(key, nullptr, L"answer", 4, &type, 4) && !query(key, L"answer", nullptr, &type, &back, &size) && back == 4);
}

static bool becomes(const wchar_t *from, u32 flags, const wchar_t *to)
{
    auto canonical = ask<u32(const wchar_t *, wchar_t *, u32 *, u32)>("shlwapi.dll", "UrlCanonicalizeW");
    wchar_t text[100];
    u32 size = 100, length = 0;
    while (to[length]) ++length;
    const bool good = !canonical(from, text, &size, flags) && size == length && same(text, to);
    size = length;
    return good && canonical(from, text, &size, flags) == 0x80004003 && size == length + 1;
}
static void addresses()
{
    wchar_t folder[20] = L"C:\\my game";
    say("a path with a space gets its signs", ask<int(wchar_t *)>("shlwapi.dll", "PathQuoteSpacesW")(folder) && same(folder, L"\"C:\\my game\""));
    enum : u32 { PERCENT = 0x1000, UTF8 = 0x40000, KEEP_EXTRA = 0x2000000, SPACES = 0x4000000, KEEP = 0x8000000, UNESCAPE = 0x10000000, UNSAFE = 0x20000000 };
    say("the way back is taken out", becomes(L"http://a.b/hello/cruel/../world/./x?y=/../z", 0, L"http://a.b/hello/world/x?y=/../z") && becomes(L"http://a.b/c/d/..", 0, L"http://a.b/c/"));
    say("not when it comes first", becomes(L"http://a.b/../c/file.htm", 0, L"http://a.b/../c/file.htm"));
    say("nor when it shall stay", becomes(L"http://a.b/c/../d", KEEP, L"http://a.b/c/../d"));
    say("letters that are not safe", becomes(L"http://a/b c<d>?e f#g", UNSAFE, L"http://a/b%20c%3Cd%3E?e%20f#g") && becomes(L"http://a/b c<d", SPACES | UNSAFE, L"http://a/b%20c<d"));
    say("only before the question", becomes(L"http://a/b c?d e", UNSAFE | KEEP_EXTRA, L"http://a/b%20c?d e"));
    say("percent signs", becomes(L"http://a/50%", PERCENT, L"http://a/50%25") && becomes(L"http://a/%41%3f%23%20", UNESCAPE, L"http://a/A%3f%23 "));
    say("letters of other languages", becomes(L"http://a/\u00e9\U0001f600", UTF8, L"http://a/%C3%A9%F0%9F%98%80"));
}

static void security()
{
    struct Table { u32 version; void *calls[26]; };
    const Table *table = ask<const Table *()>("secur32.dll", "InitSecurityInterfaceW")();
    bool all = table && table->version == 1;
    for (int i = 0; all && i < 26; ++i) all = !table->calls[i] == (i == 4 || i == 17 || i == 18 || i == 22); // the reserved ones
    say("the interface for secure connections", all);
    if (!all) return;
    u32 count = 9;
    void *packages = &count;
    using Acquire = u32(void *, const wchar_t *, u32, void *, void *, void *, void *, void *, void *);
    say("has no package", !((u32(*)(u32 *, void **))table->calls[0])(&count, &packages) && !count && !packages
        && ((Acquire *)table->calls[2])(nullptr, L"Microsoft Unified Security Protocol Provider", 2, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr) == 0x80090305);
    say("no store of certificates", !ask<void *(void *, u32, void *, u32, void *)>("crypt32.dll", "CertOpenStore")((void *)10, 0, nullptr, 0x10000, nullptr) && GetLastError() == 2);
}

extern "C" void start()
{
    { OwnFolder folder; locks(); }
    itself();
    registry();
    addresses();
    security();
    ExitProcess(failures);
}
