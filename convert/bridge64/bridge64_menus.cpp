// Menus that a 64-bit program builds or changes with 16-bit texts (kit/src/window/menu_items.c has the calls with 8-bit ones), and the
// themes of Windows, which are off, as in its classic look.
#include "bridge64.h"

#include <algorithm>

namespace {

// What stands for an item's text: a text, a bitmap, or the program's own number.
struct ItemText {
    ItemText(UINT flags, const WCHAR *given) : plain(given && !(flags & (MF_BITMAP | MF_OWNERDRAW | MF_SEPARATOR))), text(plain ? narrow64(given) : ""),
        value(plain ? text.c_str() : reinterpret_cast<const char *>(given)) {}
    bool plain;
    std::string text;
    const char *value;
};
int give(const char *text, WCHAR *out, int room) // gives how many letters were written
{
    if (!out || room <= 0) return 0;
    std::vector<WCHAR> wide(std::strlen(text) + 1);
    const int length = std::min(std::max(MultiByteToWideChar(CP_ACP, 0, text, -1, wide.data(), static_cast<int>(wide.size())) - 1, 0), room - 1);
    std::memcpy(out, wide.data(), static_cast<size_t>(length) * sizeof(WCHAR)), out[length] = 0;
    return length;
}

BOOL own_AppendMenuW(HMENU menu, UINT flags, UINT_PTR id, const WCHAR *text) { return AppendMenuA(menu, flags, id, ItemText(flags, text).value); }
BOOL own_InsertMenuW(HMENU menu, UINT at, UINT flags, UINT_PTR id, const WCHAR *text) { return InsertMenuA(menu, at, flags, id, ItemText(flags, text).value); }
BOOL own_ModifyMenuW(HMENU menu, UINT at, UINT flags, UINT_PTR id, const WCHAR *text) { return ModifyMenuA(menu, at, flags, id, ItemText(flags, text).value); }
int own_GetMenuStringW(HMENU menu, UINT item, WCHAR *out, int room, UINT flags)
{
    char text[1024] = "";
    const int length = GetMenuStringA(menu, item, text, sizeof text, flags);
    return out && room > 0 ? give(text, out, room) : length;
}

// MENUITEMINFOW differs only in the kind of its text. Windows 95 had it without the last bitmap.
using Item = MENUITEMINFOA;
enum : UINT { LONG_SIZE = 80, SHORT_SIZE = 72 };
static_assert(sizeof(Item) == LONG_SIZE, "MENUITEMINFO of a 64-bit program");
bool good_size(const Item *item) { return item && (item->cbSize == LONG_SIZE || item->cbSize == SHORT_SIZE) ? true : (SetLastError(ERROR_INVALID_PARAMETER), false); }

template <auto F> BOOL put_item(HMENU menu, UINT at, BOOL by_place, const Item *given)
{
    if (!good_size(given)) return FALSE;
    Item item = {};
    std::memcpy(&item, given, given->cbSize);
    item.cbSize = sizeof item;
    const UINT type = item.fMask & (MIIM_TYPE | MIIM_FTYPE) ? item.fType : 0;
    const bool words = item.fMask & (MIIM_TYPE | MIIM_STRING);
    const ItemText text(type, words ? reinterpret_cast<const WCHAR *>(item.dwTypeData) : nullptr);
    item.dwTypeData = const_cast<char *>(text.value);
    return F(menu, at, by_place, &item);
}

BOOL own_GetMenuItemInfoW(HMENU menu, UINT at, BOOL by_place, Item *out)
{
    if (!good_size(out)) return FALSE;
    char text[1024] = "";
    const UINT size = out->cbSize, mask = out->fMask, room = out->cch;
    auto words = reinterpret_cast<WCHAR *>(out->dwTypeData);
    Item item = {};
    std::memcpy(&item, out, size);
    item.cbSize = sizeof item, item.dwTypeData = text, item.cch = sizeof text;
    if (!GetMenuItemInfoA(menu, at, by_place, &item)) return FALSE;
    const bool told = mask & (MIIM_TYPE | MIIM_STRING), plain = item.dwTypeData == text;
    item.cbSize = size, item.cch = room;
    if (!told || plain) item.dwTypeData = reinterpret_cast<char *>(words);
    if (told && plain) item.cch = words && room ? static_cast<UINT>(give(text, words, static_cast<int>(room))) : static_cast<UINT>(std::strlen(text));
    std::memcpy(out, &item, size);
    return TRUE;
}

// No theme: a program draws its controls in the classic way then.
using U = uint64_t;
template <DWORD Answer, class... A> DWORD answers(A...) { return Answer; }
template <class... A> uint64_t nothing(A...) { return 0; }
enum : DWORD { NO_THEME = 0x80070006 /* E_HANDLE */, NOT_THERE = 0x80004005 /* E_FAIL */ };
DWORD own_GetThemeSysColor(U, int index) { return GetSysColor(index); }

} // namespace

#define REPLY64(name, ...) {name, automatic64<&__VA_ARGS__>, reinterpret_cast<const void *>(&__VA_ARGS__)}
BRIDGE_TABLE64(guest_menus64) {
    OWN64(AppendMenuW), OWN64(InsertMenuW), OWN64(ModifyMenuW), OWN64(GetMenuStringW), OWN64(GetMenuItemInfoW),
    REPLY64("InsertMenuItemW", put_item<InsertMenuItemA>), REPLY64("SetMenuItemInfoW", put_item<SetMenuItemInfoA>),

    REPLY64("IsAppThemed", answers<FALSE>), REPLY64("IsThemeActive", answers<FALSE>), REPLY64("OpenThemeData", nothing<U, U>), REPLY64("GetWindowTheme", nothing<U>),
    REPLY64("CloseThemeData", answers<NO_THEME, U>), REPLY64("GetCurrentThemeName", answers<NOT_THERE, U, U, U, U, U, U>), REPLY64("GetThemeColor", answers<NO_THEME, U, U, U, U, U>),
    REPLY64("GetThemePartSize", answers<NO_THEME, U, U, U, U, U, U, U>), REPLY64("DrawThemeText", answers<NO_THEME, U, U, U, U, U, U, U, U, U>), REPLY64("DrawThemeBackground", answers<NO_THEME, U, U, U, U, U, U>),
    REPLY64("DrawThemeParentBackground", answers<NO_THEME, U, U, U>), REPLY64("IsThemeBackgroundPartiallyTransparent", answers<FALSE, U, U, U>), OWN64(GetThemeSysColor),
    {nullptr, nullptr, nullptr},
};
