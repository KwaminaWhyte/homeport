// Dialogs of the program, property sheets and menus that open anywhere: kit/src/window/dialog.c, property_sheet.c and popup_menu.c.
#include "bridge_controls.h"
#include "bridge_dialogs.h"
#include "bridge_windows.h"

#include <commctrl.h>
#include <prsht.h>

#include <algorithm>
#include <map>

static std::map<HWND, GuestWindow> dialogs;
static GuestWindow opening_dialog; // whose window has had no message yet
static INT_PTR CALLBACK dialog_procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (of_ended_thread(hwnd)) return FALSE;
    const GuestWindow to = dialogs.emplace(hwnd, opening_dialog).first->second;
    return to.procedure ? deliver(to.procedure, to.wide, hwnd, message, wparam, lparam) : FALSE;
}
INT_PTR guest_dialog_message(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) { return dialog_procedure(hwnd, message, wparam, lparam); }
bool guest_dialog_known(HWND hwnd) { return dialogs.count(hwnd) != 0; }
void guest_dialog_is(HWND hwnd, uint32_t procedure) { dialogs[hwnd] = {procedure, false}; }
uint32_t guest_dialog_procedure(HWND hwnd) { return dialogs.count(hwnd) ? dialogs[hwnd].procedure : 0; }

// Dialogs that are still open stay known: one can be opened from another. A closed one's handle may be given to the next.
static void forget_closed()
{
    for (auto at = dialogs.begin(); at != dialogs.end();) at = IsWindow(at->first) ? std::next(at) : dialogs.erase(at);
}

namespace {

enum Kind { NAMED, NAMED_WIDE, INDIRECT, INDIRECT_WIDE };
template <Kind K, bool Modal> void open_dialog(Cpu *c)
{
    forget_closed();
    GuestWindow before = opening_dialog;
    bool wide = K == NAMED_WIDE || K == INDIRECT_WIDE, indirect = K == INDIRECT || K == INDIRECT_WIDE;
    opening_dialog = {argument(c, 3), wide};
    TextOrNumber name(indirect ? 0 : argument(c, 1), wide);
    auto instance = take<HINSTANCE>(argument(c, 0));
    auto table = pointer<DLGTEMPLATE>(argument(c, 1));
    auto parent = take<HWND>(argument(c, 2));
    LPARAM number = static_cast<int32_t>(argument(c, 4));
    uint32_t result;
    if constexpr (Modal) {
        result = static_cast<uint32_t>(indirect ? DialogBoxIndirectParamA(instance, table, parent, dialog_procedure, number) : DialogBoxParamA(instance, name, parent, dialog_procedure, number));
    } else {
        HWND made = indirect ? CreateDialogIndirectParamA(instance, table, parent, dialog_procedure, number) : CreateDialogParamA(instance, name, parent, dialog_procedure, number);
        if (made) dialogs.emplace(made, opening_dialog);
        result = number_of(made);
    }
    opening_dialog = before;
    forget_closed();
    finish(c, result, 5);
}

// Fields of the program's PROPSHEETPAGEA and PROPSHEETHEADERA, whose handles and addresses have 4 bytes.
enum PageField : uint32_t { P_FLAGS = 4, P_INSTANCE = 8, P_TEMPLATE = 12, P_TITLE = 20, P_PROCEDURE = 24, P_CALLBACK = 32, P_SIZE = 40 };
enum HeaderField : uint32_t { H_FLAGS = 4, H_PARENT = 8, H_INSTANCE = 12, H_CAPTION = 20, H_COUNT = 24, H_START = 28, H_PAGES = 32, H_CALLBACK = 36, H_SIZE = 40 };

// The program gets the address of its own page with WM_INITDIALOG; lParam of the kit's page has it.
INT_PTR CALLBACK page_procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_INITDIALOG) {
        auto page = static_cast<uint32_t>(reinterpret_cast<const PROPSHEETPAGEA *>(lparam)->lParam);
        guest_dialog_is(hwnd, M32(page + P_PROCEDURE));
        lparam = page;
    } else if (!guest_dialog_known(hwnd)) return FALSE; // not before that
    return guest_dialog_message(hwnd, message, wparam, lparam);
}

UINT CALLBACK page_event(HWND hwnd, UINT message, PROPSHEETPAGEA *kit)
{
    auto page = static_cast<uint32_t>(kit->lParam);
    uint32_t answer = 1;
    if (M32(page + P_FLAGS) & PSP_USECALLBACK && M32(page + P_CALLBACK)) {
        const uint32_t arguments[] = {number_of(hwnd), message, page};
        answer = guest_callback(M32(page + P_CALLBACK), arguments, 3);
    }
    if (message == PSPCB_RELEASE) guest_free(page);
    return answer;
}

HPROPSHEETPAGE make_page(uint32_t from)
{
    if (!from || M32(from) < P_SIZE - 8 || M32(from) > 0x10000) return nullptr;
    uint32_t page = guest_alloc(std::max(M32(from) + 0, P_SIZE + 0));
    std::memset(&M8(page), 0, P_SIZE);
    std::memcpy(&M8(page), &M8(from), M32(from));
    PROPSHEETPAGEA kit = {};
    kit.dwSize = sizeof kit, kit.dwFlags = M32(page + P_FLAGS) | PSP_USECALLBACK, kit.hInstance = take<HINSTANCE>(M32(page + P_INSTANCE));
    kit.pszTemplate = pointer<char>(M32(page + P_TEMPLATE)), kit.pszTitle = pointer<char>(M32(page + P_TITLE));
    kit.pfnDlgProc = page_procedure, kit.lParam = page, kit.pfnCallback = page_event;
    HPROPSHEETPAGE made = CreatePropertySheetPageA(&kit);
    if (!made) guest_free(page);
    return made;
}

void bridge_CreatePropertySheetPageA(Cpu *c) { finish(c, number_of(make_page(argument(c, 0))), 1); }
void bridge_DestroyPropertySheetPage(Cpu *c) { finish(c, DestroyPropertySheetPage(static_cast<HPROPSHEETPAGE>(object_of(argument(c, 0)))) != FALSE, 1); }

uint32_t opening; // the callback of the sheet that is being opened
int CALLBACK sheet_event(HWND hwnd, UINT message, LPARAM lparam)
{
    enum { HEAD = 18 }; // a DLGTEMPLATE, whose style the program may change
    uint32_t block = message == PSCB_PRECREATE ? guest_alloc(HEAD) : 0;
    if (block) std::memcpy(&M8(block), reinterpret_cast<void *>(lparam), HEAD);
    const uint32_t arguments[] = {number_of(hwnd), message, block};
    auto answer = static_cast<int>(guest_callback(opening, arguments, 3));
    if (block) std::memcpy(reinterpret_cast<void *>(lparam), &M8(block), 8), guest_free(block);
    return answer;
}

void bridge_PropertySheetA(Cpu *c)
{
    const uint32_t from = argument(c, 0), count = M32(from + H_COUNT), flags = M32(from + H_FLAGS);
    if (count > MAXPROPPAGES || M32(from) < H_SIZE - 4) return finish(c, UINT32_MAX, 1);
    std::vector<HPROPSHEETPAGE> pages;
    uint32_t at = M32(from + H_PAGES);
    for (uint32_t i = 0; i < count; ++i) {
        pages.push_back(flags & PSH_PROPSHEETPAGE ? make_page(at) : static_cast<HPROPSHEETPAGE>(object_of(M32(at))));
        at += flags & PSH_PROPSHEETPAGE ? M32(at) : 4;
    }
    PROPSHEETHEADERA kit = {};
    kit.dwSize = sizeof kit, kit.dwFlags = flags & ~static_cast<DWORD>(PSH_PROPSHEETPAGE), kit.hwndParent = take<HWND>(M32(from + H_PARENT));
    kit.hInstance = take<HINSTANCE>(M32(from + H_INSTANCE)), kit.pszCaption = pointer<char>(M32(from + H_CAPTION)), kit.nPages = count;
    if (flags & PSH_USEPSTARTPAGE) kit.pStartPage = pointer<char>(M32(from + H_START));
    else kit.nStartPage = M32(from + H_START);
    kit.phpage = pages.data();
    uint32_t before = opening;
    opening = M32(from) >= H_SIZE ? M32(from + H_CALLBACK) : 0;
    if (opening) kit.pfnCallback = sheet_event;
    else kit.dwFlags &= ~static_cast<DWORD>(PSH_USECALLBACK);
    INT_PTR result = PropertySheetA(&kit);
    opening = before;
    finish(c, flags & PSH_MODELESS && result != -1 ? number_of(reinterpret_cast<void *>(result)) : static_cast<uint32_t>(result), 1);
}

void bridge_TrackPopupMenuEx(Cpu *c) // the place that the menu should not cover is not looked at
{
    finish(c, static_cast<uint32_t>(TrackPopupMenuEx(take<HMENU>(argument(c, 0)), argument(c, 1), static_cast<int>(argument(c, 2)), static_cast<int>(argument(c, 3)), take<HWND>(argument(c, 4)), nullptr)), 6);
}

} // namespace

uint32_t guest_notice(const void *data)
{
    auto from = static_cast<const NMHDR *>(data);
    if (uint32_t block = control_notice(from)) return block;
    bool sheet = from->code <= PSN_FIRST && from->code > PSN_FIRST - 100, plain = from->code > NM_FIRST - 100 || (from->code <= TCN_FIRST && from->code > TCN_FIRST - 31) || from->code == TTN_SHOW || from->code == TTN_POP;
    if (!sheet && !plain) guest_stop("notification %d carries a structure that the bridge does not convert yet", static_cast<int>(from->code));
    uint32_t block = guest_alloc(16);
    M32(block) = number_of(from->hwndFrom), M32(block + 4) = static_cast<uint32_t>(from->idFrom), M32(block + 8) = from->code;
    M32(block + 12) = sheet ? static_cast<uint32_t>(reinterpret_cast<const PSHNOTIFY *>(data)->lParam) : 0;
    return block;
}

BRIDGE_TABLE(guest_bridge_dialogs) {
    {"DialogBoxParamA", open_dialog<NAMED, true>}, {"DialogBoxParamW", open_dialog<NAMED_WIDE, true>}, {"DialogBoxIndirectParamA", open_dialog<INDIRECT, true>},
    {"DialogBoxIndirectParamW", open_dialog<INDIRECT_WIDE, true>}, {"CreateDialogParamA", open_dialog<NAMED, false>}, {"CreateDialogParamW", open_dialog<NAMED_WIDE, false>},
    {"CreateDialogIndirectParamA", open_dialog<INDIRECT, false>}, {"CreateDialogIndirectParamW", open_dialog<INDIRECT_WIDE, false>},
    OWN(CreatePropertySheetPageA), OWN(DestroyPropertySheetPage), OWN(PropertySheetA), OWN(TrackPopupMenuEx),
    {nullptr, nullptr},
};
