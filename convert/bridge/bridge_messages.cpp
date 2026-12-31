// Messages between the program's window procedures and the kit's, with what they carry.
#include "sent_messages.h"
#include "threads.h"
#include "bridge_windows.h"
#include "bridge_controls.h"
#include "bridge_dialogs.h"

#include <commctrl.h>

#include <algorithm>
#include <list>
#include <map>

std::string ansi_text(uint32_t wide)
{
    if (!wide) return "";
    auto from = pointer<WCHAR>(wide);
    int size = WideCharToMultiByte(CP_ACP, 0, from, -1, nullptr, 0, nullptr, nullptr);
    std::string text(static_cast<size_t>(std::max(size, 1)), 0);
    WideCharToMultiByte(CP_ACP, 0, from, -1, text.data(), size, nullptr, nullptr);
    text.pop_back();
    return text;
}
uint32_t guest_wide(const char *text)
{
    int size = MultiByteToWideChar(CP_ACP, 0, text, -1, nullptr, 0);
    uint32_t block = guest_alloc(static_cast<uint32_t>(std::max(size, 1)) * 2);
    M16(block) = 0;
    MultiByteToWideChar(CP_ACP, 0, text, -1, pointer<WCHAR>(block), size);
    return block;
}
uint32_t put_wide(const char *text, uint32_t out, uint32_t room)
{
    if (!out || !room) return 0;
    uint32_t whole = guest_wide(text), count = 0;
    for (; count + 1 < room && M16(whole + count * 2); ++count) M16(out + count * 2) = M16(whole + count * 2);
    M16(out + count * 2) = 0;
    guest_free(whole);
    return count;
}

// A structure sent with a message, while the program looks at its 32-bit copy.
struct Sent { UINT message; uint32_t guest; LPARAM host; };
static std::list<Sent> sent;

enum Kind { NUMBER, HANDLE_, CREATE, POSITION, SAME, TIMER_PROC, NOTICE, TEXT_IN, TEXT_OUT, DRAW, MEASURE, DELETED, KEY };
struct Shape { Kind wparam, lparam; uint32_t size; };

enum : UINT { EM_LINE = 0xc4, LB_TEXT = 0x189, CB_TEXT = 0x148, BM_IMAGE_OF = 0xf6, BM_IMAGE = 0xf7, QUERY_DRAG_ICON = 0x37 };
static Shape shape_of(UINT message)
{
    switch (message) {
    case WM_NCCREATE: case WM_CREATE: return {NUMBER, CREATE, 0};
    case WM_SETTEXT: case WM_SETTINGCHANGE: case EM_REPLACESEL:
    case CB_ADDSTRING: case 0x14a /* CB_INSERTSTRING */: case 0x14c: case 0x14d: case 0x158: // find, select and find exactly
    case LB_ADDSTRING: case 0x181: case 0x18c: case 0x18f: case 0x1a2: return {NUMBER, TEXT_IN, 0};
    case WM_GETTEXT: case LB_TEXT: case CB_TEXT: case EM_LINE: return {NUMBER, TEXT_OUT, 0};
    case WM_WINDOWPOSCHANGING: case WM_WINDOWPOSCHANGED: return {NUMBER, POSITION, 0};
    case WM_GETMINMAXINFO: return {NUMBER, SAME, 40};
    case SBM_SETSCROLLINFO: case SBM_GETSCROLLINFO: return {NUMBER, SAME, 28};
    case WM_NCCALCSIZE: case 0xb2: case 0xb3: case 0xb4: case 0x152: case 0x198: return {NUMBER, SAME, 16}; // and the rectangles of edit controls and lists
    case WM_ERASEBKGND: case WM_SETFOCUS: case WM_KILLFOCUS: case WM_SETCURSOR: case WM_INITDIALOG: case WM_SETFONT: case WM_PAINT: case WM_NCPAINT:
    case WM_INITMENU: case WM_INITMENUPOPUP: case WM_NEXTDLGCTL: case WM_PRINT: case WM_PRINTCLIENT: case WM_DROPFILES: case STM_SETICON:
    case WM_NOTIFYFORMAT: return {HANDLE_, NUMBER, 0};
    case WM_ACTIVATE: case WM_COMMAND: case WM_CAPTURECHANGED: case WM_HSCROLL: case WM_VSCROLL: case WM_SETICON: case STM_SETIMAGE: case BM_IMAGE:
    case WM_MENUSELECT: case WM_MENUCHAR: case WM_ENTERIDLE: return {NUMBER, HANDLE_, 0};
    case WM_NOTIFY: return {NUMBER, NOTICE, 0};
    case WM_DRAWITEM: return {NUMBER, DRAW, 0};
    case WM_MEASUREITEM: return {NUMBER, MEASURE, 0};
    case WM_DELETEITEM: return {NUMBER, DELETED, 0};
    case WM_CTLCOLORMSGBOX: case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: case WM_CTLCOLORBTN: case WM_CTLCOLORDLG: case WM_CTLCOLORSCROLLBAR:
    case WM_CTLCOLORSTATIC: return {HANDLE_, HANDLE_, 0};
    case WM_TIMER: return {NUMBER, TIMER_PROC, 0};
    case WM_GETDLGCODE: return {NUMBER, KEY, 0}; // the message that a dialog asks about
    default: return {NUMBER, NUMBER, 0};
    }
}
static bool gives_handle(UINT message)
{
    return (message >= WM_CTLCOLORMSGBOX && message <= WM_CTLCOLORSTATIC) || message == WM_SETICON || message == WM_GETICON || message == WM_GETFONT || message == QUERY_DRAG_ICON ||
           (message >= STM_SETICON && message <= 0x173 /* STM_GETIMAGE */) || message == BM_IMAGE || message == BM_IMAGE_OF;
}
static bool is_letter(UINT message) { return message == WM_CHAR || message == WM_DEADCHAR || message == WM_SYSCHAR; }
static WPARAM letter(WPARAM from, bool to_wide) // between Windows' code page and 16 bits
{
    char narrow = static_cast<char>(from);
    WCHAR wide = static_cast<WCHAR>(from);
    if (from < 0x80) return from;
    if (to_wide) return MultiByteToWideChar(CP_ACP, 0, &narrow, 1, &wide, 1) == 1 ? wide : from;
    return WideCharToMultiByte(CP_ACP, 0, &wide, 1, &narrow, 1, nullptr, nullptr) == 1 ? static_cast<unsigned char>(narrow) : '?';
}

static uint32_t guest_pointer_value(const void *p)
{
    if (!p) return 0;
    if (in_guest(p)) return guest_address(p);
    uintptr_t v = reinterpret_cast<uintptr_t>(p);
    return v <= 0xffffffffu ? static_cast<uint32_t>(v) : 0;
}
static bool is_the_kits(LPARAM value) // an address, and not a number that the program sent
{
    return value != static_cast<int32_t>(value) && value != static_cast<uint32_t>(value);
}

static std::map<std::pair<HWND, UINT_PTR>, uint32_t> timer_procedures;
void timer_calls(HWND hwnd, UINT_PTR id, uint32_t procedure) { timer_procedures[{hwnd, id}] = procedure; }
static uint32_t timer_procedure(HWND hwnd, WPARAM id, LPARAM lparam)
{
    auto found = timer_procedures.find({hwnd, id});
    return !lparam || found == timer_procedures.end() ? 0 : found->second;
}

static uint32_t text_for(const char *text, bool wide, std::vector<uint32_t> &blocks)
{
    if (!text || (reinterpret_cast<uintptr_t>(text) >> 16) == 0) return guest_pointer_value(text);
    if (in_guest(text) && !wide) return guest_address(text);
    blocks.push_back(wide ? guest_wide(text) : guest_copy(text, std::strlen(text) + 1));
    return blocks.back();
}
static uint32_t block_of(std::initializer_list<uint32_t> values, std::vector<uint32_t> &blocks)
{
    blocks.push_back(guest_copy(values.begin(), values.size() * 4));
    return blocks.back();
}

LRESULT deliver(uint32_t procedure, bool wide, HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    auto u = [](auto value) { return static_cast<uint32_t>(value); };
    Shape shape = shape_of(message);
    uint32_t w = shape.wparam == HANDLE_ ? number_of(reinterpret_cast<void *>(wparam)) : u(wparam), l = u(lparam);
    void *data = reinterpret_cast<void *>(lparam);
    std::vector<uint32_t> blocks;
    size_t room = 0;
    if (is_letter(message) && wide) w = u(letter(wparam, true));
    if (shape.lparam == HANDLE_) l = number_of(data);
    else if (shape.lparam == TIMER_PROC) l = timer_procedure(hwnd, wparam, lparam);
    else if (is_the_kits(lparam)) switch (shape.lparam) {
        case TEXT_IN: l = text_for(static_cast<const char *>(data), wide, blocks); break;
        case TEXT_OUT:
            if (in_guest(data) && !wide) { l = guest_address(data); break; }
            room = message == WM_GETTEXT ? wparam : message == EM_LINE ? *static_cast<const WORD *>(data) : 4096;
            blocks.push_back(l = guest_alloc(u(room + 1) * 2));
            M32(l) = 0;
            if (message == EM_LINE) M16(l) = static_cast<uint16_t>(room);
            break;
        case CREATE: {
            auto from = static_cast<const CREATESTRUCTA *>(data);
            uint32_t name = text_for(from->lpszName, wide, blocks), kind = text_for(from->lpszClass, wide, blocks);
            l = block_of({guest_pointer_value(from->lpCreateParams), number_of(from->hInstance), number_of(from->hMenu), number_of(from->hwndParent), u(from->cy), u(from->cx),
                          u(from->y), u(from->x), u(from->style), name, kind, from->dwExStyle}, blocks);
            break;
        }
        case NUMBER: guest_stop("message 0x%x carries a pointer, which the bridge does not convert yet", message);
        default:
            if (in_guest(data)) { l = guest_address(data); break; }
            if (shape.lparam == SAME) blocks.push_back(l = guest_copy(data, shape.size));
            else if (shape.lparam == NOTICE) blocks.push_back(l = guest_notice(data));
            else if (shape.lparam == KEY) blocks.push_back(l = guest_alloc(28)), give_message(l, *static_cast<const MSG *>(data), wide);
            else if (shape.lparam == POSITION) {
                auto from = static_cast<const WINDOWPOS *>(data);
                l = block_of({number_of(from->hwnd), number_of(from->hwndInsertAfter), u(from->x), u(from->y), u(from->cx), u(from->cy), from->flags}, blocks);
            } else if (shape.lparam == DRAW) {
                auto from = static_cast<const DRAWITEMSTRUCT *>(data);
                l = block_of({from->CtlType, from->CtlID, from->itemID, from->itemAction, from->itemState, number_of(from->hwndItem), number_of(from->hDC), u(from->rcItem.left),
                              u(from->rcItem.top), u(from->rcItem.right), u(from->rcItem.bottom), u(from->itemData)}, blocks);
            } else if (shape.lparam == MEASURE) {
                auto from = static_cast<const MEASUREITEMSTRUCT *>(data);
                l = block_of({from->CtlType, from->CtlID, from->itemID, from->itemWidth, from->itemHeight, u(from->itemData)}, blocks);
            } else {
                auto from = static_cast<const DELETEITEMSTRUCT *>(data);
                l = block_of({from->CtlType, from->CtlID, from->itemID, number_of(from->hwndItem), u(from->itemData)}, blocks);
            }
        }
    bool converted = !blocks.empty() && l == blocks.back();
    if (converted) sent.push_back({message, l, lparam});
    const uint32_t arguments[] = {number_of(hwnd), message, w, l};
    auto result = static_cast<LRESULT>(static_cast<int32_t>(guest_callback(procedure, arguments, 4)));
    if (converted) {
        if (shape.lparam == NOTICE) control_notice_back(static_cast<NMHDR *>(data), l);
        if (shape.lparam == SAME) std::memcpy(data, &M8(l), shape.size);
        if (shape.lparam == POSITION) {
            auto to = static_cast<WINDOWPOS *>(data);
            to->x = static_cast<int>(M32(l + 8)), to->y = static_cast<int>(M32(l + 12)), to->cx = static_cast<int>(M32(l + 16)), to->cy = static_cast<int>(M32(l + 20));
            to->flags = M32(l + 24), to->hwndInsertAfter = static_cast<HWND>(object_or_number(M32(l + 4)));
        }
        if (shape.lparam == MEASURE) static_cast<MEASUREITEMSTRUCT *>(data)->itemWidth = M32(l + 12), static_cast<MEASUREITEMSTRUCT *>(data)->itemHeight = M32(l + 16);
        if (shape.lparam == TEXT_OUT && room) {
            std::string text = wide ? ansi_text(l) : pointer<char>(l);
            size_t count = std::min(text.size(), room - (message != EM_LINE));
            std::memcpy(data, text.data(), count);
            if (message != EM_LINE) static_cast<char *>(data)[count] = 0;
        }
        sent.remove_if([l](const Sent &s) { return s.guest == l; });
    }
    for (uint32_t block : blocks) guest_free(block);
    return gives_handle(message) ? reinterpret_cast<LRESULT>(object_or_number(static_cast<uint32_t>(result))) : result;
}

uint32_t message_result(UINT message, LRESULT result)
{
    return gives_handle(message) && result ? number_of(reinterpret_cast<void *>(result)) : static_cast<uint32_t>(result);
}

FromGuest::FromGuest(UINT message_, uint32_t w, uint32_t l, bool wide_) : wparam(w), lparam(static_cast<int32_t>(l)), message(message_), guest(l), wide(wide_)
{
    const Kind carries = shape_of(message).lparam;
    const bool answers = carries == TEXT_OUT || carries == SAME || carries == POSITION; // written into the program's copy, which goes back from there
    for (const Sent &s : sent) {
        if (!answers && s.message == message && s.guest == l) { lparam = s.host, guest = 0; return; }
    }
    auto n = [&](uint32_t at) { return static_cast<int>(M32(l + at)); };
    Shape shape = shape_of(message);
    if (is_letter(message) && wide) wparam = letter(w, false);
    if (shape.wparam == HANDLE_) wparam = reinterpret_cast<WPARAM>(object_or_number(w));
    if (shape.lparam == HANDLE_) lparam = reinterpret_cast<LPARAM>(object_or_number(l));
    bool list = (message >= 0x0143 && message <= 0x0158) /* combo box */ || (message >= 0x0180 && message <= 0x01a2) /* list box */;
    if (l < 0x10000 || (shape.lparam == NUMBER && !list) || shape.lparam == HANDLE_ || shape.lparam == TIMER_PROC) return;
    lparam = reinterpret_cast<LPARAM>(pointer(l)); // the program's own structure, if it gets to one of its procedures
    if (shape.lparam == TEXT_IN && wide) name = ansi_text(l), lparam = reinterpret_cast<LPARAM>(name.c_str());
    if (shape.lparam == TEXT_OUT && wide) {
        text.resize(message == WM_GETTEXT ? std::max(w, 1u) : message == EM_LINE ? std::max<size_t>(M16(l), 2) : 4096);
        if (message == EM_LINE) std::memcpy(text.data(), &M8(l), 2);
        lparam = reinterpret_cast<LPARAM>(text.data());
    }
    if (shape.lparam == POSITION) {
        place = {static_cast<HWND>(object_or_number(M32(l))), static_cast<HWND>(object_or_number(M32(l + 4))), n(8), n(12), n(16), n(20), M32(l + 24)};
        lparam = reinterpret_cast<LPARAM>(&place);
    }
    if (shape.lparam == CREATE) {
        auto string = [&](uint32_t at, std::string &keep) { return wide && at >= 0x10000 ? (keep = ansi_text(at)).c_str() : pointer<char>(at); };
        create = {pointer(M32(l)), static_cast<HINSTANCE>(object_or_number(M32(l + 4))), static_cast<HMENU>(object_or_number(M32(l + 8))), static_cast<HWND>(object_or_number(M32(l + 12))),
                  n(16), n(20), n(24), n(28), n(32), string(M32(l + 36), name), string(M32(l + 40), kind), M32(l + 44)};
        lparam = reinterpret_cast<LPARAM>(&create);
    }
}
FromGuest::~FromGuest()
{
    if (!guest) return;
    if (lparam == reinterpret_cast<LPARAM>(&place)) {
        const uint32_t values[] = {static_cast<uint32_t>(place.x), static_cast<uint32_t>(place.y), static_cast<uint32_t>(place.cx), static_cast<uint32_t>(place.cy), place.flags};
        std::memcpy(&M8(guest + 8), values, sizeof values);
    }
    if (!text.empty()) {
        text.back() = 0;
        put_wide(text.data(), guest, static_cast<uint32_t>(message == LB_TEXT || message == CB_TEXT ? std::strlen(text.data()) + 1 : text.size()));
    }
}

void give_message(uint32_t out, const MSG &m, bool wide)
{
    Shape shape = shape_of(m.message);
    M32(out) = number_of(m.hwnd), M32(out + 4) = m.message;
    M32(out + 8) = shape.wparam == HANDLE_ ? number_of(reinterpret_cast<void *>(m.wParam)) : static_cast<uint32_t>(is_letter(m.message) && wide ? letter(m.wParam, true) : m.wParam);
    M32(out + 12) = m.message == WM_TIMER ? timer_procedure(m.hwnd, m.wParam, m.lParam)
                    : shape.lparam == HANDLE_ ? number_of(reinterpret_cast<void *>(m.lParam)) : static_cast<uint32_t>(m.lParam);
    M32(out + 16) = m.time, M32(out + 20) = static_cast<uint32_t>(m.pt.x), M32(out + 24) = static_cast<uint32_t>(m.pt.y);
}
MSG message_at(uint32_t in, bool wide)
{
    MSG m = {};
    m.hwnd = static_cast<HWND>(object_or_number(M32(in))), m.message = M32(in + 4), m.time = M32(in + 16);
    m.pt = {static_cast<LONG>(M32(in + 20)), static_cast<LONG>(M32(in + 24))};
    FromGuest values(m.message, M32(in + 8), M32(in + 12), wide && is_letter(m.message)); // what else is in a queue has no text
    m.wParam = values.wparam, m.lParam = shape_of(m.message).lparam == HANDLE_ ? values.lparam : static_cast<int32_t>(M32(in + 12));
    return m;
}

namespace {

void bridge_IsDialogMessageA(Cpu *c)
{
    MSG message = message_at(argument(c, 1), false);
    finish(c, IsDialogMessageA(take<HWND>(argument(c, 0)), &message), 2);
}
void bridge_TranslateAcceleratorA(Cpu *c)
{
    MSG message = message_at(argument(c, 2), false);
    finish(c, static_cast<uint32_t>(TranslateAcceleratorA(take<HWND>(argument(c, 0)), take<HACCEL>(argument(c, 1)), &message)), 3);
}
void bridge_TranslateMDISysAccel(Cpu *c)
{
    MSG message = message_at(argument(c, 1), false);
    finish(c, static_cast<uint32_t>(TranslateMDISysAccel(take<HWND>(argument(c, 0)), &message)), 2);
}
template <bool Wide> void get_message(Cpu *c)
{
    MSG m = {};
    BOOL result = GetMessageA(&m, take<HWND>(argument(c, 1)), argument(c, 2), argument(c, 3));
    give_message(argument(c, 0), m, Wide);
    finish(c, static_cast<uint32_t>(result), 4);
}
template <bool Wide> void peek_message(Cpu *c)
{
    MSG m = {};
    BOOL result = PeekMessageA(&m, take<HWND>(argument(c, 1)), argument(c, 2), argument(c, 3), argument(c, 4));
    if (result) give_message(argument(c, 0), m, Wide);
    finish(c, static_cast<uint32_t>(result), 5);
}
void bridge_TranslateMessage(Cpu *c)
{
    MSG m = message_at(argument(c, 0), false);
    finish(c, static_cast<uint32_t>(TranslateMessage(&m)), 1);
}
template <bool Wide> void dispatch_message(Cpu *c)
{
    uint32_t in = argument(c, 0), result = 0;
    if (M32(in + 4) == WM_TIMER && M32(in + 12)) {
        const uint32_t arguments[] = {M32(in), WM_TIMER, M32(in + 8), GetTickCount()};
        guest_callback(M32(in + 12), arguments, 4);
    } else {
        MSG m = message_at(in, Wide);
        result = message_result(m.message, DispatchMessageA(&m));
    }
    finish(c, result, 1);
}

template <auto F, bool Wide = false, bool Posted = false> void with_message(Cpu *c) // DefWindowProcA, PostMessageA
{
    UINT message = argument(c, 1);
    uint32_t result;
    if (Wide && !Posted && message == WM_NOTIFYFORMAT && argument(c, 3) == NF_QUERY) return finish(c, NFR_UNICODE, 4); // a window with 16-bit letters
    {
        FromGuest values(message, argument(c, 2), argument(c, 3), Wide);
        LPARAM l = Posted && shape_of(message).lparam != HANDLE_ ? static_cast<int32_t>(argument(c, 3)) : values.lparam;
        result = message_result(message, F(take<HWND>(argument(c, 0)), message, values.wparam, l));
    }
    finish(c, result, 4);
}

// One of the program's windows gets its message as it was sent, whatever it points to.
uint32_t send_here(HWND hwnd, UINT message, uint32_t w, uint32_t l, bool wide)
{
    const GuestWindow *to = guest_window(hwnd);
    if (to && (to->wide == wide || (shape_of(message).lparam != TEXT_IN && shape_of(message).lparam != TEXT_OUT && !is_letter(message)))) {
        const uint32_t arguments[] = {number_of(hwnd), message, w, l};
        return guest_callback(to->procedure, arguments, 4);
    }
    uint32_t result;
    if (!to && control_message(reinterpret_cast<WNDPROC>(GetWindowLongPtrA(hwnd, GWLP_WNDPROC)), false, hwnd, message, w, l, &result)) return result;
    FromGuest values(message, w, l, wide);
    return message_result(message, SendMessageA(hwnd, message, values.wparam, values.lparam));
}
uint32_t send(HWND hwnd, UINT message, uint32_t w, uint32_t l, bool wide)
{
    return static_cast<uint32_t>(at_its_thread(hwnd, [=] { return send_here(hwnd, message, w, l, wide); }));
}
template <bool Wide> void send_message(Cpu *c)
{
    uint32_t to = argument(c, 0), result = 1;
    UINT message = argument(c, 1);
    if (to == 0xffff) { // HWND_BROADCAST: the only programs here are this one's windows
        std::vector<HWND> all;
        EnumWindows([](HWND hwnd, LPARAM list) -> BOOL { return reinterpret_cast<std::vector<HWND> *>(list)->push_back(hwnd), TRUE; }, reinterpret_cast<LPARAM>(&all));
        for (HWND hwnd : all) if (IsWindow(hwnd)) send(hwnd, message, argument(c, 2), argument(c, 3), Wide);
    } else result = send(static_cast<HWND>(object_or_number(to)), message, argument(c, 2), argument(c, 3), Wide);
    finish(c, result, 4);
}
template <bool Wide> void send_message_timeout(Cpu *c)
{
    HWND hwnd = static_cast<HWND>(object_or_number(argument(c, 0)));
    const uint32_t message = argument(c, 1), w = argument(c, 2), l = argument(c, 3), out = argument(c, 6);
    LRESULT result = 0;
    if (!in_time_at_its_thread(hwnd, argument(c, 4), argument(c, 5), &result, [=] { return send_here(hwnd, message, w, l, Wide); })) return finish(c, 0, 7);
    if (out) M32(out) = static_cast<uint32_t>(result);
    finish(c, IsWindow(hwnd) || argument(c, 0) == 0xffff, 7);
}
template <bool Wide> void send_notify_message(Cpu *c)
{
    HWND hwnd = static_cast<HWND>(object_or_number(argument(c, 0)));
    const uint32_t message = argument(c, 1), w = argument(c, 2), l = argument(c, 3);
    if (argument(c, 0) == 0xffff) return send_message<Wide>(c);
    later_at_its_thread(hwnd, [=] { return send_here(hwnd, message, w, l, Wide); });
    finish(c, IsWindow(hwnd), 4);
}
void bridge_ReplyMessage(Cpu *c) { finish(c, thread_replies(static_cast<int32_t>(argument(c, 0))), 1); }
template <int Arguments> void in_send_message(Cpu *c)
{
    bool replied = false;
    finish(c, thread_was_sent(&replied) ? replied && Arguments ? 9 : 1 : 0, Arguments); // ISMEX_SEND, and ISMEX_REPLIED
}
template <auto Set, class Letter> void set_window_text(Cpu *c)
{
    HWND hwnd = take<HWND>(argument(c, 0));
    const Letter *text = pointer<Letter>(argument(c, 1));
    finish(c, at_its_thread(hwnd, [=] { return Set(hwnd, text); }) != 0, 2);
}
template <bool Wide> void send_item_message(Cpu *c)
{
    HWND item = GetDlgItem(take<HWND>(argument(c, 0)), static_cast<int>(argument(c, 1)));
    finish(c, item ? send(item, argument(c, 2), argument(c, 3), argument(c, 4), Wide) : 0, 5);
}
template <bool Wide> void frame_message(Cpu *c)
{
    UINT message = argument(c, 2);
    FromGuest values(message, argument(c, 3), argument(c, 4), Wide);
    finish(c, message_result(message, DefFrameProcA(take<HWND>(argument(c, 0)), take<HWND>(argument(c, 1)), message, values.wparam, values.lparam)), 5);
}

void CALLBACK timer_placeholder(HWND, UINT, UINT_PTR, DWORD) {}
void bridge_SetTimer(Cpu *c)
{
    HWND hwnd = take<HWND>(argument(c, 0));
    uint32_t procedure = argument(c, 3);
    UINT_PTR id = SetTimer(hwnd, argument(c, 1), argument(c, 2), procedure ? timer_placeholder : nullptr);
    if (id && procedure) timer_calls(hwnd, id, procedure);
    finish(c, id, 4);
}

} // namespace

BRIDGE_TABLE(guest_bridge_messages) {
    {"GetMessageA", get_message<false>}, {"GetMessageW", get_message<true>}, {"PeekMessageA", peek_message<false>}, {"PeekMessageW", peek_message<true>},
    OWN(IsDialogMessageA), {"IsDialogMessageW", bridge_IsDialogMessageA}, OWN(TranslateAcceleratorA), {"TranslateAcceleratorW", bridge_TranslateAcceleratorA}, OWN(TranslateMDISysAccel),
    OWN(TranslateMessage), {"DispatchMessageA", dispatch_message<false>}, {"DispatchMessageW", dispatch_message<true>},
    {"DefWindowProcA", with_message<DefWindowProcA>}, {"DefWindowProcW", with_message<DefWindowProcA, true>}, {"DefDlgProcA", with_message<DefDlgProcA>},
    {"DefDlgProcW", with_message<DefDlgProcA, true>}, {"DefMDIChildProcA", with_message<DefMDIChildProcA>}, {"DefMDIChildProcW", with_message<DefMDIChildProcA, true>}, {"DefFrameProcA", frame_message<false>},
    {"DefFrameProcW", frame_message<true>},
    {"PostMessageA", with_message<PostMessageA, false, true>}, {"PostMessageW", with_message<PostMessageA, true, true>},
    {"SendMessageA", send_message<false>}, {"SendMessageW", send_message<true>}, {"SendNotifyMessageA", send_notify_message<false>}, {"SendNotifyMessageW", send_notify_message<true>},
    OWN(ReplyMessage), {"InSendMessage", in_send_message<0>}, {"InSendMessageEx", in_send_message<1>}, {"SetWindowTextA", set_window_text<SetWindowTextA, char>},
    {"SetWindowTextW", set_window_text<SetWindowTextW, WCHAR>},
    {"SendMessageTimeoutA", send_message_timeout<false>}, {"SendMessageTimeoutW", send_message_timeout<true>},
    {"SendDlgItemMessageA", send_item_message<false>}, {"SendDlgItemMessageW", send_item_message<true>}, OWN(SetTimer),
    {nullptr, nullptr},
};
