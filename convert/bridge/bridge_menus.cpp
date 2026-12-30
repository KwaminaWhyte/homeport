// Menus that a program builds or changes: kit/src/window/menu_items.c.
#include "bridge_windows.h"

namespace {

// The number of an item is a menu's handle for one that opens another menu, and its text may be a bitmap or the program's own number.
uintptr_t item_number(uint32_t flags, uint32_t id) { return flags & MF_POPUP ? reinterpret_cast<uintptr_t>(object_of(id)) : id; }
struct ItemText {
    ItemText(uint32_t flags, uint32_t at, bool wide) : text(flags & (MF_BITMAP | MF_OWNERDRAW | MF_SEPARATOR) ? 0 : at, wide),
        value(flags & MF_BITMAP ? static_cast<const char *>(object_or_number(at)) : flags & MF_OWNERDRAW ? reinterpret_cast<const char *>(static_cast<uintptr_t>(at)) : text) {}
    TextOrNumber text;
    const char *value;
};
template <bool Wide> void append_menu(Cpu *c)
{
    uint32_t flags = argument(c, 1);
    finish(c, static_cast<uint32_t>(AppendMenuA(take<HMENU>(argument(c, 0)), flags, item_number(flags, argument(c, 2)), ItemText(flags, argument(c, 3), Wide).value)), 4);
}
template <auto F, bool Wide> void change_menu(Cpu *c)
{
    uint32_t flags = argument(c, 2);
    finish(c, static_cast<uint32_t>(F(take<HMENU>(argument(c, 0)), argument(c, 1), flags, item_number(flags, argument(c, 3)), ItemText(flags, argument(c, 4), Wide).value)), 5);
}
template <bool Wide> void get_menu_string(Cpu *c)
{
    char text[1024] = "";
    int room = static_cast<int>(argument(c, 3)), count = GetMenuStringA(take<HMENU>(argument(c, 0)), argument(c, 1), text, sizeof text, argument(c, 4));
    if (argument(c, 2) && room > 0) {
        if (Wide) count = static_cast<int>(put_wide(text, argument(c, 2), argument(c, 3)));
        else count = std::min(count, room - 1), text[count] = 0, std::memcpy(&M8(argument(c, 2)), text, static_cast<size_t>(count) + 1);
    }
    finish(c, static_cast<uint32_t>(count), 5);
}

enum Field : uint32_t { SIZE_ = 0, MASK = 4, TYPE = 8, STATE = 12, ID = 16, SUBMENU = 20, CHECKED = 24, UNCHECKED = 28, DATA = 32, TEXT_ = 36, COUNT = 40, BITMAP_ = 44 };
enum : uint32_t { SHORT_SIZE = 44, LONG_SIZE = 48 }; // before and since Windows 98
bool good_size(uint32_t at) { return at && (M32(at) == SHORT_SIZE || M32(at) == LONG_SIZE); }

template <auto F, bool Wide> void put_item(Cpu *c) // InsertMenuItemA, SetMenuItemInfoA
{
    uint32_t at = argument(c, 3);
    BOOL done = FALSE;
    if (good_size(at)) {
        uint32_t mask = M32(at + MASK), type = mask & (MIIM_TYPE | MIIM_FTYPE) ? M32(at + TYPE) : 0;
        bool words = mask & (MIIM_TYPE | MIIM_STRING);
        ItemText text(type, words ? M32(at + TEXT_) : 0, Wide);
        MENUITEMINFOA item = {};
        item.cbSize = sizeof item, item.fMask = mask, item.fType = M32(at + TYPE), item.fState = M32(at + STATE), item.wID = M32(at + ID);
        if (mask & MIIM_SUBMENU) item.hSubMenu = take<HMENU>(M32(at + SUBMENU));
        if (mask & MIIM_CHECKMARKS) item.hbmpChecked = take<HBITMAP>(M32(at + CHECKED)), item.hbmpUnchecked = take<HBITMAP>(M32(at + UNCHECKED));
        item.dwItemData = M32(at + DATA), item.dwTypeData = const_cast<char *>(text.value), item.cch = M32(at + COUNT);
        if (mask & MIIM_BITMAP && M32(at) == LONG_SIZE) item.hbmpItem = static_cast<HBITMAP>(object_or_number(M32(at + BITMAP_)));
        done = F(take<HMENU>(argument(c, 0)), argument(c, 1), static_cast<BOOL>(argument(c, 2)), &item);
    } else SetLastError(ERROR_INVALID_PARAMETER);
    finish(c, static_cast<uint32_t>(done), 4);
}
template <bool Wide> void get_item(Cpu *c)
{
    uint32_t at = argument(c, 3);
    BOOL done = FALSE;
    if (good_size(at)) {
        char text[1024] = "";
        uint32_t mask = M32(at + MASK), out = M32(at + TEXT_), room = M32(at + COUNT);
        MENUITEMINFOA item = {};
        item.cbSize = sizeof item, item.fMask = mask, item.dwTypeData = text, item.cch = sizeof text;
        done = GetMenuItemInfoA(take<HMENU>(argument(c, 0)), argument(c, 1), static_cast<BOOL>(argument(c, 2)), &item);
        if (done) {
            if (mask & (MIIM_TYPE | MIIM_FTYPE)) M32(at + TYPE) = item.fType;
            if (mask & MIIM_STATE) M32(at + STATE) = item.fState;
            if (mask & MIIM_ID) M32(at + ID) = item.wID;
            if (mask & MIIM_SUBMENU) M32(at + SUBMENU) = number_of(item.hSubMenu);
            if (mask & MIIM_CHECKMARKS) M32(at + CHECKED) = number_of(item.hbmpChecked), M32(at + UNCHECKED) = number_of(item.hbmpUnchecked);
            if (mask & MIIM_DATA) M32(at + DATA) = static_cast<uint32_t>(item.dwItemData);
            if (mask & MIIM_BITMAP && M32(at) == LONG_SIZE) M32(at + BITMAP_) = number_of(item.hbmpItem);
            if (mask & (MIIM_TYPE | MIIM_STRING)) {
                if (item.dwTypeData != text) M32(at + TEXT_) = number_of(item.dwTypeData); // a bitmap, or the program's number
                else {
                    std::string whole = text;
                    M32(at + COUNT) = static_cast<uint32_t>(whole.size());
                    if (out && room && Wide) M32(at + COUNT) = put_wide(text, out, room);
                    else if (out && room) whole.resize(std::min<size_t>(whole.size(), room - 1)), std::memcpy(&M8(out), whole.c_str(), whole.size() + 1), M32(at + COUNT) = static_cast<uint32_t>(whole.size());
                }
            }
        }
    } else SetLastError(ERROR_INVALID_PARAMETER);
    finish(c, static_cast<uint32_t>(done), 4);
}

} // namespace

BRIDGE_TABLE(guest_bridge_menus) {
    CALL(CreateMenu), CALL(CreatePopupMenu), CALL(IsMenu), {"AppendMenuA", append_menu<false>}, {"AppendMenuW", append_menu<true>}, {"InsertMenuA", change_menu<InsertMenuA, false>},
    {"InsertMenuW", change_menu<InsertMenuA, true>}, {"ModifyMenuA", change_menu<ModifyMenuA, false>}, {"ModifyMenuW", change_menu<ModifyMenuA, true>}, CALL(RemoveMenu), CALL(GetMenuItemID),
    {"GetMenuStringA", get_menu_string<false>}, {"GetMenuStringW", get_menu_string<true>}, {"InsertMenuItemA", put_item<InsertMenuItemA, false>}, {"InsertMenuItemW", put_item<InsertMenuItemA, true>},
    {"SetMenuItemInfoA", put_item<SetMenuItemInfoA, false>}, {"SetMenuItemInfoW", put_item<SetMenuItemInfoA, true>}, {"GetMenuItemInfoA", get_item<false>}, {"GetMenuItemInfoW", get_item<true>},
    CALL(SetMenuDefaultItem), CALL(GetMenuDefaultItem), CALL(CheckMenuRadioItem), CALL(SetMenuItemBitmaps), CALL(GetMenuCheckMarkDimensions), CALL(HiliteMenuItem),
    {nullptr, nullptr},
};
