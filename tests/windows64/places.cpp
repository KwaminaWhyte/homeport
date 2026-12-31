// A game saves outside its own folder, as a Unity game does and as many others do: see tests/python/test_places.py.
#include "report.h"

struct Guid { u32 a; u16 b, c; u8 d[8]; };
API int SHGetKnownFolderPath(const Guid *, u32, HANDLE, wchar_t **);
API int CreateDirectoryW(const wchar_t *, void *);
API HANDLE CreateFileW(const wchar_t *, u32, u32, void *, u32, u32, HANDLE);
API int WriteFile(HANDLE, const void *, u32, u32 *, void *);
API int CloseHandle(HANDLE);
static const Guid LOCAL_LOW = {0xA520A1A4, 0x1780, 0x4FF6, {0xBD, 0x18, 0x16, 0x73, 0x43, 0xC5, 0xAF, 0x16}};
static const Guid DOCUMENTS = {0xFDD39AD0, 0x238F, 0x46AF, {0xAD, 0xB4, 0x6C, 0x85, 0x48, 0x03, 0x69, 0xC7}};

static bool save(const Guid *in, const wchar_t *first, const wchar_t *second, const wchar_t *name)
{
    wchar_t *folder = nullptr, path[400];
    if (SHGetKnownFolderPath(in, 0, nullptr, &folder)) return false;
    int length = 0;
    for (const wchar_t *p = folder; *p; ++p) path[length++] = *p;
    const wchar_t *parts[] = {first, second};
    for (const wchar_t *part : parts) {
        path[length++] = '\\';
        while (*part) path[length++] = *part++;
        path[length] = 0;
        CreateDirectoryW(path, nullptr);
    }
    path[length++] = '\\';
    while (*name) path[length++] = *name++;
    path[length] = 0;
    HANDLE file = CreateFileW(path, 0x40000000, 0, nullptr, 2, 0, nullptr);
    u32 done = 0;
    return file != (HANDLE)-1 && WriteFile(file, "saved", 5, &done, nullptr) && done == 5 && CloseHandle(file);
}

extern "C" void start()
{
    say("what Unity calls persistentDataPath", save(&LOCAL_LOW, L"A Company", L"A Game", L"user1.dat"));
    say("a folder in Documents", save(&DOCUMENTS, L"My Games", L"Another G\u00e4me", L"one.sav"));
    ExitProcess(failures);
}
