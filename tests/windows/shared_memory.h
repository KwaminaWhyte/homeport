// Memory that a program shares with itself, as crash reporters and launchers do, and files as memory. For both sizes.
#pragma once
extern "C" {
__declspec(dllimport) void *__stdcall OpenFileMappingA(u32, int, const char *);
__declspec(dllimport) void *__stdcall OpenFileMappingW(u32, int, const u16 *);
__declspec(dllimport) void *__stdcall CreateFileMappingW(void *, void *, u32, u32, u32, const u16 *);
__declspec(dllimport) void *__stdcall MapViewOfFileEx(void *, u32, u32, u32, __SIZE_TYPE__, void *);
}

static void shared_memory()
{
    enum { WRITE = 2, READ = 4, COPY = 1, ALL = 0xf001f, SIZE = 0x30000 };
    void *const none = reinterpret_cast<void *>(static_cast<__INTPTR_TYPE__>(-1));
    const u16 wide[] = {'t', 'h', 'e', ' ', 'k', 'i', 't', 0};
    SetLastError(5);
    void *map = CreateFileMappingA(none, nullptr, 4, 0, SIZE, "the kit");
    say("memory without a file", map && GetLastError() == 0);
    say("but not of no size", !CreateFileMappingA(none, nullptr, 4, 0, 0, nullptr) && GetLastError() == 87);
    void *again = CreateFileMappingW(none, nullptr, 4, 0, SIZE, wide);
    say("the same name is the same memory", again && GetLastError() == 183);
    void *opened = OpenFileMappingA(ALL, 0, "the kit"), *opened_wide = OpenFileMappingW(READ, 0, wide);
    say("found by its name", opened && opened_wide);
    say("and nothing by another", !OpenFileMappingA(ALL, 0, "another") && GetLastError() == 2);

    char *one = static_cast<char *>(MapViewOfFile(map, ALL, 0, 0, 0)), *two = static_cast<char *>(MapViewOfFile(opened, WRITE, 0, 0x10000, 0x1000));
    const char *read = static_cast<char *>(MapViewOfFile(opened_wide, READ, 0, 0, 0));
    say("three views", one && two && read && one != two && one != read);
    if (!one || !two || !read) return;
    say("which begin empty", !one[0] && !one[SIZE - 1] && !two[0] && !read[7]);
    one[0x10000] = 'a', two[1] = 'b', one[SIZE - 1] = 'z';
    say("one writes and all see it", two[0] == 'a' && one[0x10001] == 'b' && read[0x10000] == 'a' && read[0x10001] == 'b' && read[SIZE - 1] == 'z');
    char *copy = static_cast<char *>(MapViewOfFile(map, COPY, 0, 0x10000, 0));
    say("a copy has what was there", copy && copy[0] == 'a' && copy[1] == 'b');
    if (copy) copy[0] = 'c';
    say("and keeps to itself", one[0x10000] == 'a' && UnmapViewOfFile(copy));
    say("a place inside a grain is refused", !MapViewOfFile(map, READ, 0, 0x1000, 0) && GetLastError() == 1132);
    say("and more than there is", !MapViewOfFile(map, READ, 0, 0x20000, 0x20000) && GetLastError() == 5);
    say("a view ends once", UnmapViewOfFile(two) && !UnmapViewOfFile(two) && GetLastError() == 487);

    CloseHandle(map), CloseHandle(again), CloseHandle(opened), CloseHandle(opened_wide);
    void *kept = OpenFileMappingA(READ, 0, "the kit");
    say("a view keeps the memory and its name", kept && one[0x10000] == 'a');
    CloseHandle(kept);
    say("the last views end", UnmapViewOfFile(one) && UnmapViewOfFile(read));
    say("and the name with them", !OpenFileMappingA(READ, 0, "the kit") && GetLastError() == 2);
    map = CreateFileMappingA(none, nullptr, 4, 0, SIZE, "the kit");
    one = static_cast<char *>(map ? MapViewOfFileEx(map, ALL, 0, 0, 0, nullptr) : nullptr);
    say("new memory of that name is empty", one && !one[0] && !one[0x10000]);
    UnmapViewOfFile(one), CloseHandle(map);

    map = CreateFileMappingA(none, nullptr, 2 /* only to be read */, 0, 0x1000, nullptr);
    say("no writing where only reading was asked for", map && !MapViewOfFile(map, WRITE, 0, 0, 0) && GetLastError() == 5);
    CloseHandle(map);
}

// A file with three bytes in it, open for reading and writing.
static void file_as_memory(void *file)
{
    void *map = CreateFileMappingA(file, nullptr, 4, 0, 0x18000, nullptr);
    char *one = static_cast<char *>(map ? MapViewOfFile(map, 2, 0, 0, 0) : nullptr), *two = static_cast<char *>(map ? MapViewOfFile(map, 4, 0, 0x10000, 0) : nullptr);
    say("a file grows to the size asked for", one && two && one[0] && !one[3] && !one[0x17fff]);
    if (!one || !two) return;
    one[0x10000] = 'x', one[0x17fff] = 'y';
    say("its views are one memory", two[0] == 'x' && two[0x7fff] == 'y');
    UnmapViewOfFile(one), UnmapViewOfFile(two), CloseHandle(map);
}
