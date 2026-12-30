// A folder that the player chooses, and folders as the shell's lists. The test options answer the first question and not the second.
#include "report.h"

template <class T> struct Browse { HANDLE owner; const void *root; T *name; const T *title; u32 flags; void *procedure; u64 parameter; int image; };
API void *SHBrowseForFolderA(Browse<char> *);
API void *SHBrowseForFolderW(Browse<wchar_t> *);
API int SHGetPathFromIDListA(const void *, char *);
API int SHGetPathFromIDListW(const void *, wchar_t *);
API int SHGetSpecialFolderLocation(HANDLE, int, void **);
API int SHGetSpecialFolderPathA(HANDLE, char *, int, int);
API void *ILCreateFromPathW(const wchar_t *);
API void ILFree(void *);

template <class T> static bool same(const T *a, const T *b)
{
    while (*a && *a == *b) ++a, ++b;
    return *a == *b;
}

extern "C" void start()
{
    wchar_t name[260] = {}, path[260] = {};
    Browse<wchar_t> wide = {nullptr, nullptr, name, L"Where to"};
    void *place = SHBrowseForFolderW(&wide);
    say("a folder", place && SHGetPathFromIDListW(place, path) && path[1] == ':' && same(name, L"private") && same(path + 2, L"\\private"));
    ILFree(place);
    char narrow_name[260] = {}, narrow[260] = {}, known[260] = {};
    Browse<char> about = {nullptr, nullptr, narrow_name, "Another one"};
    say("nobody chooses", !SHBrowseForFolderA(&about) && !SHBrowseForFolderW(nullptr));
    say("a known folder", SHGetSpecialFolderLocation(nullptr, 0x1a /* CSIDL_APPDATA */, &place) == 0 && SHGetPathFromIDListA(place, narrow) &&
        SHGetSpecialFolderPathA(nullptr, known, 0x1a, 0) && same(narrow, known) && narrow[0]);
    ILFree(place);
    say("a list of a path", (place = ILCreateFromPathW(L"C:\\Some place")) && SHGetPathFromIDListW(place, path) && same(path, L"C:\\Some place"));
    ILFree(place);
    static const u16 foreign[4] = {6, 1, 2, 0};
    say("a list that is not ours", !SHGetPathFromIDListA(foreign, narrow) && !narrow[0] && !SHGetPathFromIDListW(nullptr, path) && !path[0]);
    ExitProcess(failures);
}
