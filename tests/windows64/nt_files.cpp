// Files by the calls of ntdll that .NET uses, and a file that takes the place of another.
#include "report.h"

typedef long long i64;
struct Status { u64 status, information; };
struct Text { u16 bytes, room; const wchar_t *text; };
struct Named { u32 size; HANDLE folder; const Text *name; u32 attributes; void *security, *quality; };
struct Entry { u32 next, index; i64 times[4], size, allocated; u32 attributes, name_bytes, extra; wchar_t name[1]; };
API u32 NtCreateFile(HANDLE *, u32, const Named *, Status *, const i64 *, u32, u32, u32, u32, void *, u32);
API u32 NtQueryDirectoryFile(HANDLE, HANDLE, void *, void *, Status *, void *, u32, u32, u8, const Text *, u8);
API u32 RtlNtStatusToDosError(u32);
API int CreateDirectoryW(const wchar_t *, void *);
API int RemoveDirectoryW(const wchar_t *);
API int DeleteFileW(const wchar_t *);
API u32 GetFileAttributesW(const wchar_t *);
API int ReplaceFileW(const wchar_t *, const wchar_t *, const wchar_t *, u32, void *, void *);
API HANDLE CreateFileW(const wchar_t *, u32, u32, void *, u32, u32, HANDLE);
API int WriteFile(HANDLE, const void *, u32, u32 *, void *);
API int ReadFile(HANDLE, void *, u32, u32 *, void *);
API u32 GetFullPathNameW(const wchar_t *, u32, wchar_t *, wchar_t **);

static void write(const wchar_t *name, const char *text, u32 size)
{
    HANDLE file = CreateFileW(name, 0x40000000, 0, nullptr, 2, 0x80, nullptr);
    u32 put = 0;
    WriteFile(file, text, size, &put, nullptr), CloseHandle(file);
}
static bool holds(const wchar_t *name, char first)
{
    char got = 0;
    u32 count = 0;
    HANDLE file = CreateFileW(name, 0x80000000, 1, nullptr, 3, 0, nullptr);
    return file != (HANDLE)-1 && (ReadFile(file, &got, 1, &count, nullptr), CloseHandle(file), count == 1 && got == first);
}
static bool named(const Entry *e, const wchar_t *name)
{
    u32 n = 0;
    while (name[n]) ++n;
    if (e->name_bytes != 2 * n) return false;
    for (u32 i = 0; i < n; ++i) if (e->name[i] != name[i]) return false;
    return true;
}
static int seen, right; // bits: a, b, c, "."
static void look(const u8 *at)
{
    for (;;) {
        auto e = (const Entry *)at;
        if (named(e, L"a.txt")) seen |= 1, right += e->size == 3 && !(e->attributes & 16) && e->times[2] > 0;
        if (named(e, L"longer name.dat")) seen |= 2, right += e->size == 5;
        if (named(e, L"inner")) seen |= 4, right += (e->attributes & 16) != 0;
        if (!e->next) return;
        at += e->next;
    }
}

static void clean() // also what a run left that was stopped
{
    static const wchar_t *const names[] = {L"nt\\old", L"nt\\new", L"nt\\kept", L"nt\\made.txt", L"nt\\a.txt", L"nt\\longer name.dat", L"nt\\inner\\deep.txt"};
    for (const wchar_t *name : names) DeleteFileW(name);
}

extern "C" void start()
{
    clean();
    CreateDirectoryW(L"nt", nullptr), CreateDirectoryW(L"nt\\inner", nullptr);
    write(L"nt\\a.txt", "abc", 3), write(L"nt\\longer name.dat", "12345", 5), write(L"nt\\inner\\deep.txt", "x", 1);

    HANDLE folder = CreateFileW(L"nt", 1, 7, nullptr, 3, 0x02000000 /* FILE_FLAG_BACKUP_SEMANTICS */, nullptr);
    alignas(8) static u8 room[4096];
    Status status = {};
    u32 result, calls = 0;
    while (!(result = NtQueryDirectoryFile(folder, nullptr, nullptr, nullptr, &status, room, sizeof room, 2, 0, nullptr, 0)) && ++calls < 10) look(room);
    say("the whole folder", result == 0x80000006 && seen == 7 && right == 3);
    seen = right = 0, calls = 0;
    while (!(result = NtQueryDirectoryFile(folder, nullptr, nullptr, nullptr, &status, room, 120, 2, 0, nullptr, calls == 0)) && ++calls < 10) look(room);
    say("again, a little at a time", result == 0x80000006 && seen == 7 && right == 3 && calls >= 3);
    say("one by one", !NtQueryDirectoryFile(folder, nullptr, nullptr, nullptr, &status, room, sizeof room, 2, 1, nullptr, 1) && !((Entry *)room)->next);
    const Text only = {10, 10, L"a.txt"}, none = {10, 10, L"z.txt"};
    seen = 0;
    say("by a name", !NtQueryDirectoryFile(folder, nullptr, nullptr, nullptr, &status, room, sizeof room, 2, 0, &only, 1) && (look(room), seen == 1));
    say("a name that is not there", NtQueryDirectoryFile(folder, nullptr, nullptr, nullptr, &status, room, sizeof room, 2, 0, &none, 1) == 0xc000000f);
    say("too little room", NtQueryDirectoryFile(folder, nullptr, nullptr, nullptr, &status, room, 72, 2, 0, &only, 1) == 0x80000005);

    const Text inner = {10, 10, L"inner"}, lost = {8, 8, L"lost"};
    Named asks = {sizeof asks, folder, &inner, 0x40, nullptr, nullptr};
    HANDLE child = nullptr;
    seen = 0;
    say("a folder within it", !NtCreateFile(&child, 0x100001, &asks, &status, nullptr, 0, 7, 1, 0x4021, nullptr, 0) && status.information == 1 &&
        !NtQueryDirectoryFile(child, nullptr, nullptr, nullptr, &status, room, sizeof room, 2, 0, nullptr, 0));
    CloseHandle(child);
    asks.name = &lost;
    result = NtCreateFile(&child, 0x100001, &asks, &status, nullptr, 0, 7, 1, 0x4021, nullptr, 0);
    say("one that is not there", result == 0xc0000034 && RtlNtStatusToDosError(result) == 2 && !child);
    CloseHandle(folder);
    static wchar_t full[300] = L"\\??\\";
    const u32 letters = GetFullPathNameW(L"nt\\made.txt", 290, full + 4, nullptr) + 4;
    const Text whole = {(u16)(2 * letters), (u16)(2 * letters), full};
    asks = {sizeof asks, nullptr, &whole, 0x40, nullptr, nullptr};
    say("a new file by its whole name", !NtCreateFile(&child, 0x40000000, &asks, &status, nullptr, 0x80, 0, 2, 0x60, nullptr, 0) && status.information == 2 && CloseHandle(child));
    say("not a second time", NtCreateFile(&child, 0x40000000, &asks, &status, nullptr, 0x80, 0, 2, 0x60, nullptr, 0) == 0xc0000035);

    write(L"nt\\new", "n", 1), write(L"nt\\old", "o", 1);
    say("a file takes the place of another", ReplaceFileW(L"nt\\old", L"nt\\new", nullptr, 0, nullptr, nullptr) && holds(L"nt\\old", 'n') && GetFileAttributesW(L"nt\\new") == ~0u);
    write(L"nt\\new", "2", 1);
    say("and the old one is kept", ReplaceFileW(L"nt\\old", L"nt\\new", L"nt\\kept", 2, nullptr, nullptr) && holds(L"nt\\old", '2') && holds(L"nt\\kept", 'n'));
    say("nothing to replace", !ReplaceFileW(L"nt\\not there", L"nt\\old", nullptr, 0, nullptr, nullptr) && GetLastError() == 2 && holds(L"nt\\old", '2'));
    clean();
    RemoveDirectoryW(L"nt\\inner");
    say("all of it goes", RemoveDirectoryW(L"nt"));
    ExitProcess(failures);
}
