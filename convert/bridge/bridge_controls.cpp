// The structures of tree views, list views, tabs, progress bars and rich edit controls, between their 32-bit form and the kit's.
#include "bridge_controls.h"
#include "bridge_windows.h"

#include <commctrl.h>
#include <richedit.h>

#include <algorithm>
#include <cstring>
#include <vector>

extern "C" {
LRESULT CALLBACK kit_edit_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
LRESULT CALLBACK kit_list_view_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
LRESULT CALLBACK kit_tabs_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
LRESULT CALLBACK kit_progress_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
LRESULT CALLBACK kit_tool_tip_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
LRESULT CALLBACK kit_status_bar_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
LRESULT CALLBACK kit_tool_bar_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
LRESULT CALLBACK kit_up_down_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
LRESULT CALLBACK kit_tree_view_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
LRESULT CALLBACK kit_rich_edit_10(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
LRESULT CALLBACK kit_rich_edit_20a(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
LRESULT CALLBACK kit_rich_edit_20w(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
}

namespace {

enum : UINT { TCM_GETITEMW_ = TCM_FIRST + 60, TCM_SETITEMW_ = TCM_FIRST + 61, TCM_INSERTITEMW_ = TCM_FIRST + 62 };
enum : uint32_t { ITEM_OF_TREE = 40, NOTICE_HEAD = 12 };

int at(uint32_t block, int index) { return static_cast<int>(M32(block + static_cast<uint32_t>(index) * 4)); }
void put(uint32_t block, int index, int64_t value) { M32(block + static_cast<uint32_t>(index) * 4) = static_cast<uint32_t>(value); }
// A text of the program, or the number that means "ask me".
char *text_at(uint32_t address) { return address == 0xffffffffu ? reinterpret_cast<char *>(-1) : pointer<char>(address); }
HTREEITEM tree_item(uint32_t value) { return reinterpret_cast<HTREEITEM>(static_cast<intptr_t>(static_cast<int32_t>(value))); } // TVI_ROOT and the like are below 0
uint32_t number(HTREEITEM item) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(item)); }

// How a message goes on once it has what the kit wants.
struct Way {
    WNDPROC kit;
    bool direct;
    HWND hwnd;
    LRESULT send(UINT message, WPARAM w, LPARAM l) const { return direct ? kit(hwnd, message, w, l) : SendMessageA(hwnd, message, w, l); }
    LRESULT send(UINT message, WPARAM w, const void *l) const { return send(message, w, reinterpret_cast<LPARAM>(l)); }
};

// The program's functions, which the kit calls with this as their value.
struct Compare { uint32_t function, data; };
int CALLBACK compare(LPARAM one, LPARAM other, LPARAM with)
{
    auto by = reinterpret_cast<const Compare *>(with);
    const uint32_t arguments[] = {static_cast<uint32_t>(one), static_cast<uint32_t>(other), by->data};
    return static_cast<int>(guest_callback(by->function, arguments, 3));
}

struct Stream { uint32_t function, cookie, room, size; };
DWORD CALLBACK stream(DWORD_PTR with, LPBYTE buffer, LONG size, LONG *done, bool out)
{
    auto by = reinterpret_cast<Stream *>(with);
    if (by->size < static_cast<uint32_t>(size) + 4) {
        if (by->room) guest_free(by->room);
        by->room = guest_alloc(by->size = static_cast<uint32_t>(size) + 4);
    }
    M32(by->room) = 0;
    if (out) std::memcpy(&M8(by->room + 4), buffer, static_cast<size_t>(size));
    const uint32_t arguments[] = {by->cookie, by->room + 4, static_cast<uint32_t>(size), by->room};
    DWORD error = guest_callback(by->function, arguments, 4);
    *done = static_cast<LONG>(M32(by->room));
    if (!out && *done > 0) std::memcpy(buffer, &M8(by->room + 4), static_cast<size_t>(std::min(*done, size)));
    return error;
}
DWORD CALLBACK stream_in(DWORD_PTR with, LPBYTE buffer, LONG size, LONG *done) { return stream(with, buffer, size, done, false); }
DWORD CALLBACK stream_out(DWORD_PTR with, LPBYTE buffer, LONG size, LONG *done) { return stream(with, buffer, size, done, true); }

// Tree views

TVITEMA tree_item_at(uint32_t in)
{
    TVITEMA item = {};
    item.mask = M32(in), item.hItem = tree_item(M32(in + 4)), item.state = M32(in + 8), item.stateMask = M32(in + 12), item.pszText = text_at(M32(in + 16));
    item.cchTextMax = at(in, 5), item.iImage = at(in, 6), item.iSelectedImage = at(in, 7), item.cChildren = at(in, 8), item.lParam = at(in, 9);
    return item;
}
void put_tree_item(uint32_t out, const TVITEMA &item) // all but the text, whose place the program knows
{
    M32(out) = item.mask, M32(out + 4) = number(item.hItem), M32(out + 8) = item.state, M32(out + 12) = item.stateMask;
    put(out, 6, item.iImage), put(out, 7, item.iSelectedImage), put(out, 8, item.cChildren), put(out, 9, item.lParam);
}

bool tree_view(const Way &way, UINT message, uint32_t w, uint32_t l, LRESULT &result)
{
    switch (message) {
    case TVM_INSERTITEMA: case TVM_INSERTITEMW: {
        TVINSERTSTRUCTA what = {tree_item(M32(l)), tree_item(M32(l + 4)), {}};
        const TVITEMA item = tree_item_at(l + 8);
        std::memcpy(&what.itemex, &item, sizeof item);
        if (item.mask & TVIF_INTEGRAL) what.itemex.iIntegral = at(l + 8, 10);
        result = way.send(message, w, &what);
        return true;
    }
    case TVM_GETITEMA: case TVM_GETITEMW: case TVM_SETITEMA: case TVM_SETITEMW: {
        TVITEMA item = tree_item_at(l);
        result = way.send(message, w, &item);
        if (result && (message == TVM_GETITEMA || message == TVM_GETITEMW)) put_tree_item(l, item);
        return true;
    }
    case TVM_GETITEMRECT: {
        union { RECT place; HTREEITEM item; } both = {};
        both.item = tree_item(M32(l));
        result = way.send(message, w, &both);
        if (result) std::memcpy(&M8(l), &both.place, sizeof both.place);
        return true;
    }
    case TVM_HITTEST: {
        TVHITTESTINFO about = {{at(l, 0), at(l, 1)}, 0, nullptr};
        result = way.send(message, w, &about);
        M32(l + 8) = about.flags, M32(l + 12) = number(about.hItem);
        return true;
    }
    case TVM_SORTCHILDRENCB: {
        const Compare by = {M32(l + 4), M32(l + 8)};
        const TVSORTCB sort = {tree_item(M32(l)), compare, reinterpret_cast<LPARAM>(&by)};
        result = by.function ? way.send(message, w, &sort) : 0;
        return true;
    }
    case TVM_SETIMAGELIST: result = number_of(reinterpret_cast<void *>(way.send(message, w, object_or_number(l)))); return true;
    case TVM_GETIMAGELIST: result = number_of(reinterpret_cast<void *>(way.send(message, w, nullptr))); return true;
    default: return false;
    }
}

// List views

LVITEMA list_item_at(uint32_t in)
{
    LVITEMA item = {};
    item.mask = M32(in), item.iItem = at(in, 1), item.iSubItem = at(in, 2), item.state = M32(in + 12), item.stateMask = M32(in + 16), item.pszText = text_at(M32(in + 20));
    item.cchTextMax = at(in, 6), item.iImage = at(in, 7), item.lParam = at(in, 8);
    return item;
}
void put_list_item(uint32_t out, const LVITEMA &item) // all but the text
{
    M32(out) = item.mask, put(out, 1, item.iItem), put(out, 2, item.iSubItem), M32(out + 12) = item.state, M32(out + 16) = item.stateMask;
    put(out, 6, item.cchTextMax), put(out, 7, item.iImage), put(out, 8, item.lParam);
}

bool list_view(const Way &way, UINT message, uint32_t w, uint32_t l, LRESULT &result)
{
    switch (message) {
    case LVM_INSERTCOLUMNA: case LVM_INSERTCOLUMNW: case LVM_SETCOLUMNA: case LVM_SETCOLUMNW: case LVM_GETCOLUMNA: case LVM_GETCOLUMNW: {
        LVCOLUMNA column = {};
        column.mask = M32(l), column.fmt = at(l, 1), column.cx = at(l, 2), column.pszText = text_at(M32(l + 12)), column.cchTextMax = at(l, 4), column.iSubItem = at(l, 5);
        result = way.send(message, w, &column);
        if (message == LVM_GETCOLUMNA || message == LVM_GETCOLUMNW) put(l, 1, column.fmt), put(l, 2, column.cx), put(l, 5, column.iSubItem);
        return true;
    }
    // A rectangle, a point and a place under the mouse have the same form on both sides.
    case LVM_GETITEMRECT: case LVM_GETITEMPOSITION: case LVM_SETITEMPOSITION32: case LVM_HITTEST: case LVM_SUBITEMHITTEST:
        result = way.send(message, static_cast<WPARAM>(static_cast<int32_t>(w)), pointer(l));
        return true;
    case LVM_INSERTITEMA: case LVM_INSERTITEMW: case LVM_SETITEMA: case LVM_SETITEMW: case LVM_SETITEMTEXTA: case LVM_SETITEMTEXTW: case LVM_SETITEMSTATE:
    case LVM_GETITEMA: case LVM_GETITEMW: case LVM_GETITEMTEXTA: case LVM_GETITEMTEXTW: {
        LVITEMA item = list_item_at(l);
        result = way.send(message, w, &item);
        if (message == LVM_GETITEMA || message == LVM_GETITEMW) M32(l + 12) = item.state, put(l, 7, item.iImage), put(l, 8, item.lParam);
        return true;
    }
    case LVM_SETIMAGELIST: result = number_of(reinterpret_cast<void *>(way.send(message, w, object_or_number(l)))); return true;
    case LVM_GETIMAGELIST: result = number_of(reinterpret_cast<void *>(way.send(message, w, nullptr))); return true;
    case LVM_FINDITEMA: case LVM_FINDITEMW: {
        LVFINDINFOA what = {};
        what.flags = M32(l), what.psz = text_at(M32(l + 4)), what.lParam = at(l, 2), what.pt = {at(l, 3), at(l, 4)}, what.vkDirection = M32(l + 20);
        result = way.send(message, static_cast<WPARAM>(static_cast<int32_t>(w)), &what);
        return true;
    }
    case LVM_SORTITEMS: {
        const Compare by = {l, w};
        result = l ? way.send(message, reinterpret_cast<WPARAM>(&by), reinterpret_cast<LPARAM>(compare)) : 0;
        return true;
    }
    default: return false;
    }
}

// Tabs

bool tabs(const Way &way, UINT message, uint32_t w, uint32_t l, LRESULT &result)
{
    if (message == TCM_ADJUSTRECT) return result = way.send(message, w, pointer(l)), true;
    const bool wide = message == TCM_INSERTITEMW_ || message == TCM_SETITEMW_ || message == TCM_GETITEMW_, get = message == TCM_GETITEMA || message == TCM_GETITEMW_;
    if (!wide && !get && message != TCM_INSERTITEMA && message != TCM_SETITEMA) return false;
    TCITEMA item = {};
    std::string text;
    char room[256] = "";
    item.mask = M32(l), item.pszText = pointer<char>(M32(l + 12)), item.cchTextMax = at(l, 4), item.iImage = at(l, 5), item.lParam = at(l, 6);
    if (get && item.mask & TCIF_TEXT) item.pszText = room, item.cchTextMax = sizeof room;
    else if (wide && item.mask & TCIF_TEXT) text = ansi_text(M32(l + 12)), item.pszText = text.data();
    result = way.send(get ? TCM_GETITEMA : message == TCM_INSERTITEMA || message == TCM_INSERTITEMW_ ? TCM_INSERTITEMA : TCM_SETITEMA, w, &item);
    if (!get || !result) return true;
    const uint32_t out = M32(l + 12), size = M32(l + 16);
    if (item.mask & TCIF_PARAM) put(l, 6, item.lParam);
    if (item.mask & TCIF_TEXT && out && size) {
        if (wide) put_wide(room, out, size);
        else strlcpy(pointer<char>(out), room, size);
    }
    return true;
}

// Tool tips

bool tool_tip(const Way &way, UINT message, uint32_t w, uint32_t l, LRESULT &result)
{
    switch (message) {
    case TTM_ADDTOOLA: case TTM_ADDTOOLW: case TTM_DELTOOLA: case TTM_DELTOOLW: case TTM_NEWTOOLRECTA: case TTM_NEWTOOLRECTW: case TTM_GETTOOLINFOA: case TTM_GETTOOLINFOW:
    case TTM_SETTOOLINFOA: case TTM_SETTOOLINFOW: case TTM_GETTEXTA: case TTM_GETTEXTW: case TTM_UPDATETIPTEXTA: case TTM_UPDATETIPTEXTW: case TTM_ENUMTOOLSA:
    case TTM_ENUMTOOLSW: case TTM_GETCURRENTTOOLA: case TTM_GETCURRENTTOOLW: case TTM_TRACKACTIVATE: break;
    default: return false;
    }
    const bool gives = message == TTM_GETTOOLINFOA || message == TTM_GETTOOLINFOW || message == TTM_ENUMTOOLSA || message == TTM_ENUMTOOLSW || message == TTM_GETCURRENTTOOLA ||
                       message == TTM_GETCURRENTTOOLW;
    const uint32_t size = M32(l), text = M32(l + 36);
    if (size < 40) return result = 0, true;
    TOOLINFOA about = {};
    about.cbSize = size > 40 ? sizeof about : static_cast<UINT>(TTTOOLINFOA_V1_SIZE), about.uFlags = M32(l + 4), about.hwnd = static_cast<HWND>(object_or_number(M32(l + 8)));
    about.uId = about.uFlags & TTF_IDISHWND ? reinterpret_cast<UINT_PTR>(object_or_number(M32(l + 12))) : M32(l + 12), about.rect = {at(l, 4), at(l, 5), at(l, 6), at(l, 7)};
    about.hinst = static_cast<HINSTANCE>(object_or_number(M32(l + 32))), about.lpszText = text_at(text), about.lParam = size > 40 ? at(l, 10) : 0;
    result = way.send(message, w, &about);
    if (!result || !gives) return true;
    M32(l + 4) = about.uFlags, M32(l + 8) = number_of(about.hwnd), M32(l + 12) = about.uFlags & TTF_IDISHWND ? number_of(reinterpret_cast<void *>(about.uId)) : static_cast<uint32_t>(about.uId);
    std::memcpy(&M8(l + 16), &about.rect, sizeof about.rect), M32(l + 32) = number_of(about.hinst);
    if (about.lpszText != text_at(text)) M32(l + 36) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(about.lpszText)); // -1, or a resource's number
    if (size > 40) put(l, 10, about.lParam);
    return true;
}

// Status bars, tool bars and up-down controls

bool status_bar(const Way &way, UINT message, uint32_t w, uint32_t l, LRESULT &result)
{
    switch (message) {
    case SB_SETTEXTA: case SB_SETTEXTW: result = way.send(message, w, w & SBT_OWNERDRAW ? static_cast<LPARAM>(static_cast<int32_t>(l)) : reinterpret_cast<LPARAM>(pointer(l))); return true;
    case SB_GETTEXTA: case SB_GETTEXTW: case SB_SETPARTS: case SB_GETPARTS: case SB_GETBORDERS: case SB_GETRECT: result = way.send(message, w, pointer(l)); return true;
    default: return false;
    }
}

bool up_down(const Way &way, UINT message, uint32_t w, uint32_t l, LRESULT &result)
{
    switch (message) {
    case UDM_GETRANGE32: result = way.send(message, reinterpret_cast<WPARAM>(pointer(w)), pointer(l)); return true;
    case UDM_GETPOS32: case UDM_SETACCEL: case UDM_GETACCEL: result = way.send(message, w, pointer(l)); return true;
    case UDM_SETBUDDY: result = number_of(reinterpret_cast<void *>(way.send(message, reinterpret_cast<WPARAM>(object_or_number(w)), nullptr))); return true;
    case UDM_GETBUDDY: result = number_of(reinterpret_cast<void *>(way.send(message, 0, nullptr))); return true;
    default: return false;
    }
}

} // namespace
enum : uint32_t { BUTTON_SIZE = 20 };
TBBUTTON tool_button_at(uint32_t in)
{
    TBBUTTON button = {};
    const uint32_t name = M32(in + 16);
    button.iBitmap = at(in, 0), button.idCommand = at(in, 1), button.fsState = M8(in + 8), button.fsStyle = M8(in + 9), button.dwData = M32(in + 12);
    button.iString = static_cast<int32_t>(name) == -1 ? -1 : name > 0xffff ? reinterpret_cast<INT_PTR>(pointer(name)) : static_cast<INT_PTR>(name);
    return button;
}
namespace {
bool tool_bar(const Way &way, UINT message, uint32_t w, uint32_t l, LRESULT &result)
{
    std::vector<TBBUTTON> buttons;
    switch (message) {
    case TB_ADDBUTTONSA: case TB_ADDBUTTONSW: case TB_INSERTBUTTONA: case TB_INSERTBUTTONW:
        for (uint32_t i = 0; i < (message == TB_ADDBUTTONSA || message == TB_ADDBUTTONSW ? w : 1); ++i) buttons.push_back(tool_button_at(l + i * BUTTON_SIZE));
        result = way.send(message, w, buttons.data());
        return true;
    case TB_GETBUTTON: {
        TBBUTTON button = {};
        result = way.send(message, w, &button);
        if (result) put(l, 0, button.iBitmap), put(l, 1, button.idCommand), M32(l + 8) = button.fsState | static_cast<uint32_t>(button.fsStyle) << 8, put(l, 3, static_cast<int64_t>(button.dwData)), put(l, 4, button.iString);
        return true;
    }
    case TB_ADDBITMAP: {
        const uint32_t instance = M32(l), number = M32(l + 4);
        const TBADDBITMAP from = {instance == 0xffffffffu ? HINST_COMMCTRL : static_cast<HINSTANCE>(object_or_number(instance)), instance ? number : reinterpret_cast<UINT_PTR>(object_or_number(number))};
        result = way.send(message, w, &from);
        return true;
    }
    case TB_ADDSTRINGA: case TB_ADDSTRINGW:
        result = way.send(message, reinterpret_cast<WPARAM>(object_or_number(w)), l > 0xffff ? pointer(l) : reinterpret_cast<void *>(static_cast<uintptr_t>(l)));
        return true;
    case TB_GETBUTTONTEXTA: case TB_GETBUTTONTEXTW: case TB_GETITEMRECT: case TB_GETRECT: case TB_HITTEST: result = way.send(message, w, pointer(l)); return true;
    case TB_SETIMAGELIST: result = number_of(reinterpret_cast<void *>(way.send(message, w, object_or_number(l)))); return true;
    case TB_SETPARENT: case TB_SETTOOLTIPS: result = number_of(reinterpret_cast<void *>(way.send(message, reinterpret_cast<WPARAM>(object_or_number(w)), nullptr))); return true;
    case TB_GETIMAGELIST: case TB_GETTOOLTIPS: result = number_of(reinterpret_cast<void *>(way.send(message, w, nullptr))); return true;
    default: return false;
    }
}

// Rich edit controls

bool rich_edit(const Way &way, UINT message, uint32_t w, uint32_t l, LRESULT &result)
{
    void *there = pointer(l);
    const auto first = reinterpret_cast<WPARAM>(pointer(w));
    switch (message) {
    case EM_GETSEL: result = way.send(message, first, there); return true;
    case EM_POSFROMCHAR: result = way.send(message, first, static_cast<LPARAM>(static_cast<int32_t>(l))); return true; // these are the same on both sides
    case EM_CHARFROMPOS: case EM_EXGETSEL: case EM_EXSETSEL: case EM_GETSELTEXT: case EM_GETCHARFORMAT: case EM_SETCHARFORMAT: case EM_GETPARAFORMAT: case EM_SETPARAFORMAT:
        result = l ? way.send(message, w, there) : 0;
        return true;
    case EM_SETTEXTEX: case EM_GETTEXTLENGTHEX: result = w ? way.send(message, first, there) : 0; return true;
    case EM_GETTEXTEX: {
        const GETTEXTEX how = {M32(w), M32(w + 4), M32(w + 8), nullptr, nullptr};
        result = way.send(message, reinterpret_cast<WPARAM>(&how), there);
        return true;
    }
    case EM_GETTEXTRANGE: {
        const TEXTRANGEA range = {{at(l, 0), at(l, 1)}, pointer<char>(M32(l + 8))};
        result = way.send(message, w, &range);
        return true;
    }
    case EM_FINDTEXT: case EM_FINDTEXTW: case EM_FINDTEXTEX: case EM_FINDTEXTEXW: {
        FINDTEXTEXA what = {{at(l, 0), at(l, 1)}, pointer<char>(M32(l + 8)), {-1, -1}};
        result = way.send(message, w, &what);
        if (message == EM_FINDTEXTEX || message == EM_FINDTEXTEXW) put(l, 3, what.chrgText.cpMin), put(l, 4, what.chrgText.cpMax);
        return true;
    }
    case EM_STREAMIN: case EM_STREAMOUT: {
        Stream by = {M32(l + 8), M32(l), 0, 0};
        EDITSTREAM both = {reinterpret_cast<DWORD_PTR>(&by), 0, by.function ? message == EM_STREAMIN ? stream_in : stream_out : nullptr};
        result = way.send(message, w, &both);
        M32(l + 4) = both.dwError;
        if (by.room) guest_free(by.room);
        return true;
    }
    default: return false;
    }
}

const NMTREEVIEWA *of_tree(const NMHDR *from) { return reinterpret_cast<const NMTREEVIEWA *>(from); }
bool is_wide_notice(UINT code) { return code <= TVN_SELCHANGINGA - TVN_WIDE && code >= TVN_SELCHANGINGA - TVN_WIDE - 10; }
bool tip_asks(UINT code) { return code == TTN_GETDISPINFOA || code == TTN_GETDISPINFOW; }
bool list_asks(UINT code) { return code == LVN_GETDISPINFOA || code == LVN_GETDISPINFOW; }
bool asks(UINT code) { return code == TVN_GETDISPINFOA || code == TVN_GETDISPINFOA - TVN_WIDE || list_asks(code); }

} // namespace

bool control_message(WNDPROC kit, bool direct, HWND hwnd, UINT message, uint32_t w, uint32_t l, uint32_t *out)
{
    const Way way = {kit, direct, hwnd};
    LRESULT result = 0;
    bool done = false;
    if (kit == kit_tree_view_proc) done = (l >= 0x10000 || message == TVM_GETIMAGELIST || message == TVM_SETIMAGELIST) && tree_view(way, message, w, l, result);
    else if (kit == kit_list_view_proc) done = (l >= 0x10000 || message == LVM_GETIMAGELIST || message == LVM_SETIMAGELIST) && list_view(way, message, w, l, result);
    else if (kit == kit_tool_tip_proc) done = l >= 0x10000 && tool_tip(way, message, w, l, result);
    else if (kit == kit_status_bar_proc) done = status_bar(way, message, w, l, result);
    else if (kit == kit_tool_bar_proc) done = tool_bar(way, message, w, l, result);
    else if (kit == kit_up_down_proc) done = up_down(way, message, w, l, result);
    else if (kit == kit_tabs_proc) done = l >= 0x10000 && tabs(way, message, w, l, result);
    else if (kit == kit_rich_edit_10 || kit == kit_rich_edit_20a || kit == kit_rich_edit_20w) done = rich_edit(way, message, w, l, result);
    else if (kit == kit_edit_proc && message == EM_GETSEL) result = way.send(message, reinterpret_cast<WPARAM>(pointer(w)), pointer(l)), done = true;
    else if (kit == kit_progress_proc && message == PBM_GETRANGE) result = way.send(message, w, pointer(l)), done = true;
    if (done) *out = static_cast<uint32_t>(result);
    return done;
}

// NMTTDISPINFO: the text's address, 80 letters of room for it, a library, flags and the tool's own value.
static uint32_t tip_notice(const NMHDR *from)
{
    const uint32_t letters = from->code == TTN_GETDISPINFOW ? 160 : 80, block = guest_alloc(NOTICE_HEAD + 4 + letters + 12), rest = block + NOTICE_HEAD + 4 + letters;
    std::memset(&M8(block), 0, NOTICE_HEAD + 4 + letters + 12);
    auto narrow = reinterpret_cast<const NMTTDISPINFOA *>(from);
    auto wide = reinterpret_cast<const NMTTDISPINFOW *>(from);
    const UINT flags = letters == 160 ? wide->uFlags : narrow->uFlags;
    M32(block) = number_of(from->hwndFrom), M32(block + 4) = flags & TTF_IDISHWND ? number_of(reinterpret_cast<void *>(from->idFrom)) : static_cast<uint32_t>(from->idFrom);
    M32(block + 8) = from->code, M32(block + 12) = block + 16, M32(rest + 4) = flags, put(rest, 2, letters == 160 ? wide->lParam : narrow->lParam);
    return block;
}
static void tip_notice_back(NMHDR *to, uint32_t from)
{
    const uint32_t text = M32(from + 12);
    const bool ours = text == from + 16; // the block goes, so its letters are copied
    if (to->code == TTN_GETDISPINFOW) {
        auto out = reinterpret_cast<NMTTDISPINFOW *>(to);
        std::memcpy(out->szText, &M8(from + 16), sizeof out->szText - sizeof(WCHAR));
        out->hinst = static_cast<HINSTANCE>(object_or_number(M32(from + 16 + 160))), out->lpszText = ours ? out->szText : pointer<WCHAR>(text);
    } else {
        auto out = reinterpret_cast<NMTTDISPINFOA *>(to);
        std::memcpy(out->szText, &M8(from + 16), sizeof out->szText - 1);
        out->hinst = static_cast<HINSTANCE>(object_or_number(M32(from + 16 + 80))), out->lpszText = ours ? out->szText : pointer<char>(text);
    }
}

uint32_t control_notice(const NMHDR *from)
{
    const UINT code = from->code;
    if (tip_asks(code)) return tip_notice(from);
    char kind[32] = "";
    const bool tree = code <= TVN_FIRST - 1 && code >= TVN_FIRST - 60;
    if (code <= NM_FIRST - 1 && code > NM_FIRST - 100) GetClassNameA(from->hwndFrom, kind, sizeof kind);
    const bool list = (code <= LVN_FIRST && code > LVN_FIRST - 100) || !strcasecmp(kind, WC_LISTVIEWA); // it says with every one which row it is about
    if (!tree && !list && code != EN_SELCHANGE && code != EN_MSGFILTER && code != UDN_DELTAPOS && code != TBN_DROPDOWN) return 0;
    const uint32_t block = guest_alloc(NOTICE_HEAD + 96 + (asks(code) ? 1024 : 0)), body = block + NOTICE_HEAD;
    std::memset(&M8(block), 0, NOTICE_HEAD + 96);
    M32(block) = number_of(from->hwndFrom), M32(block + 4) = static_cast<uint32_t>(from->idFrom), M32(block + 8) = code;
    if (list_asks(code)) {
        const LVITEMA &item = reinterpret_cast<const NMLVDISPINFOA *>(from)->item;
        put_list_item(body, item);
        M32(body + 20) = item.pszText ? body + 96 : 0, M16(body + 96) = 0;
    } else if (code == LVN_KEYDOWN) {
        auto of = reinterpret_cast<const NMLVKEYDOWN *>(from);
        M16(body) = of->wVKey, M32(body + 2) = of->flags;
    } else if (list) {
        auto of = reinterpret_cast<const NMLISTVIEW *>(from);
        const int64_t values[] = {of->iItem, of->iSubItem, of->uNewState, of->uOldState, of->uChanged, of->ptAction.x, of->ptAction.y, of->lParam};
        for (int i = 0; i < 8; ++i) put(body, i, values[i]);
    } else if (code == UDN_DELTAPOS) {
        put(body, 0, reinterpret_cast<const NMUPDOWN *>(from)->iPos), put(body, 1, reinterpret_cast<const NMUPDOWN *>(from)->iDelta);
    } else if (code == TBN_DROPDOWN) {
        put(body, 0, reinterpret_cast<const NMTOOLBARA *>(from)->iItem);
    } else if (code == EN_SELCHANGE) {
        auto of = reinterpret_cast<const SELCHANGE *>(from);
        put(body, 0, of->chrg.cpMin), put(body, 1, of->chrg.cpMax), M16(body + 8) = of->seltyp;
    } else if (code == EN_MSGFILTER) {
        auto of = reinterpret_cast<const MSGFILTER *>(from);
        put(body, 0, of->msg), put(body, 1, static_cast<int64_t>(of->wParam)), put(body, 2, of->lParam);
    } else if (code == TVN_KEYDOWN) {
        auto of = reinterpret_cast<const NMTVKEYDOWN *>(from);
        M16(body) = of->wVKey, M32(body + 2) = of->flags;
    } else if (asks(code)) {
        const TVITEMA &item = reinterpret_cast<const NMTVDISPINFOA *>(from)->item;
        put_tree_item(body, item);
        M32(body + 16) = body + 96, put(body, 5, item.cchTextMax), M16(body + 96) = 0;
    } else {
        auto of = of_tree(from);
        M32(body) = of->action, put_tree_item(body + 4, of->itemOld), put_tree_item(body + 4 + ITEM_OF_TREE, of->itemNew);
        put(body, 21, of->ptDrag.x), put(body, 22, of->ptDrag.y);
    }
    return block;
}

// The program wrote its answer into the block, or gives a text of its own.
static void answered_text(char *room, int size, uint32_t text, bool wide)
{
    if (!room || size <= 0) return;
    if (!wide) return void(strlcpy(room, text ? pointer<char>(text) : "", static_cast<size_t>(size)));
    auto out = reinterpret_cast<WCHAR *>(room);
    uint32_t i = 0;
    for (; text && i + 1 < static_cast<uint32_t>(size) && M16(text + i * 2); ++i) out[i] = M16(text + i * 2);
    out[i] = 0;
}

void control_notice_back(NMHDR *to, uint32_t from)
{
    const uint32_t body = from + NOTICE_HEAD;
    if (tip_asks(to->code)) return tip_notice_back(to, from);
    if (list_asks(to->code)) {
        LVITEMA &item = reinterpret_cast<NMLVDISPINFOA *>(to)->item;
        const UINT asked = item.mask;
        item.mask = M32(body), item.state = M32(body + 12), item.iImage = at(body, 7);
        if (asked & LVIF_TEXT) answered_text(item.pszText, item.cchTextMax, M32(body + 20), to->code == LVN_GETDISPINFOW);
        return;
    }
    if (to->code == UDN_DELTAPOS) reinterpret_cast<NMUPDOWN *>(to)->iDelta = at(body, 1); // the program may have changed it
    if (!asks(to->code)) return;
    TVITEMA &item = reinterpret_cast<NMTVDISPINFOA *>(to)->item;
    item.mask = M32(body), item.iImage = at(body, 6), item.iSelectedImage = at(body, 7), item.cChildren = at(body, 8), item.state = M32(body + 8);
    if (item.mask & TVIF_TEXT) answered_text(item.pszText, item.cchTextMax, M32(body + 16), is_wide_notice(to->code));
}
