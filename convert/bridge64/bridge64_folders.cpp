// Folders as the shell names them, by a list of items. Here such a list has one item: a mark of our own and the whole path.
#include "bridge64_calls.h"

#include <shlobj.h>

#include <cstring>
#include <string>

extern "C" bool kit_choose_folder(HWND owner, const char *title, const char *start, char *out, size_t size);

static const WORD ITEM_MARK = 0x6b69;
struct List { WORD size, mark; char path[]; }; // then a size of 0, which ends the list

static List *list_of(const char *path)
{
    const size_t length = std::strlen(path) + 1;
    if (length > MAX_PATH) return nullptr;
    auto list = static_cast<List *>(CoTaskMemAlloc(length + 6));
    if (!list) return nullptr;
    list->size = static_cast<WORD>(length + 4), list->mark = ITEM_MARK;
    std::memcpy(list->path, path, length), std::memset(list->path + length, 0, 2);
    return list;
}
static const char *path_of(const List *list) { return list && list->size > 4 && list->mark == ITEM_MARK ? list->path : nullptr; }
static void give_name(char *out, const char *text) { strlcpy(out, text, MAX_PATH); }
static void give_name(WCHAR *out, const char *text) { if (!MultiByteToWideChar(CP_ACP, 0, text, -1, out, MAX_PATH)) *out = 0; }

template <class T> static BOOL path_from_list(const List *list, T *out)
{
    const char *path = path_of(list);
    if (!out || !path) return out ? void(*out = 0) : void(), SetLastError(list && out ? ERROR_INVALID_HANDLE : ERROR_INVALID_PARAMETER), FALSE;
    return give_name(out, path), TRUE;
}
static std::string plain(const char *text) { return text ? text : ""; }
static std::string plain(const WCHAR *text) { return text ? narrow64(text) : ""; }

template <class T> struct Browse { HWND owner; const List *root; T *name; const T *title; UINT flags; uint64_t procedure; LPARAM parameter; int image; };
static_assert(sizeof(Browse<WCHAR>) == 64, "BROWSEINFO");
template <class T> static List *browse_for_folder(Browse<T> *about)
{
    char path[MAX_PATH] = "";
    if (!about || !kit_choose_folder(about->owner, plain(about->title).c_str(), nullptr, path, sizeof path)) return nullptr;
    const char *last = std::strrchr(path, '\\');
    if (about->name) give_name(about->name, last && last[1] ? last + 1 : path);
    about->image = 0;
    return list_of(path);
}
static HRESULT own_SHGetSpecialFolderLocation(HWND, int folder, List **out)
{
    char path[MAX_PATH] = "";
    *out = nullptr;
    if (const HRESULT result = SHGetFolderPathA(nullptr, folder, nullptr, 0, path); result != S_OK) return result;
    return (*out = list_of(path)) ? S_OK : E_OUTOFMEMORY;
}
static List *own_ILCreateFromPathA(const char *path) { return path ? list_of(path) : nullptr; }
static List *own_ILCreateFromPathW(const WCHAR *path) { return path ? list_of(narrow64(path).c_str()) : nullptr; }
static void own_ILFree(List *list) { CoTaskMemFree(list); }

#define FORM64(name, ...) {name, automatic64<&__VA_ARGS__>, reinterpret_cast<const void *>(&__VA_ARGS__)}
BRIDGE_TABLE64(guest_folders64) {
    FORM64("SHGetPathFromIDListA", path_from_list<char>), FORM64("SHGetPathFromIDListW", path_from_list<WCHAR>),
    FORM64("SHBrowseForFolderA", browse_for_folder<char>), FORM64("SHBrowseForFolderW", browse_for_folder<WCHAR>), OWN64(SHGetSpecialFolderLocation),
    OWN64(ILCreateFromPathA), OWN64(ILCreateFromPathW), OWN64(ILFree), FORM64("SHELL32#155", own_ILFree), FORM64("SHELL32#190", own_ILCreateFromPathW),
    {nullptr, nullptr, nullptr},
};
