// Window classes, windows made from them, and the values that a program keeps with either.
#include "bridge_windows.h"
#include "bridge_controls.h"
#include "bridge_dialogs.h"

#include <map>

extern "C" LRESULT CALLBACK kit_dialog_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
extern "C" void kit_thread_ended(DWORD thread); // kit/src/window/window_tree.c

namespace {

enum Field { STYLE, PROCEDURE, CLASS_EXTRA, WINDOW_EXTRA, INSTANCE, ICON, CURSOR, BACKGROUND, MENU, NAME, FIELDS }; // of WNDCLASSA
struct GuestClass { uint32_t fields[FIELDS], small_icon; bool wide; };
std::map<ATOM, GuestClass> classes;
std::map<HWND, GuestWindow> windows;

const uint32_t FIRST_KIT_PROCEDURE = 0x6df00001u;
std::vector<WNDPROC> kit_procedures;

GuestWindow *known_window(HWND hwnd)
{
    if (GetWindowLongPtrA(hwnd, GWLP_WNDPROC) != reinterpret_cast<LONG_PTR>(guest_window_procedure)) return nullptr;
    auto found = windows.find(hwnd);
    if (found == windows.end()) { // it has not had a message yet
        auto kind = classes.find(static_cast<ATOM>(GetClassLongPtrA(hwnd, GCW_ATOM)));
        found = windows.emplace(hwnd, kind == classes.end() ? GuestWindow{0, false} : GuestWindow{kind->second.fields[PROCEDURE], kind->second.wide}).first;
    }
    return &found->second;
}

template <uint32_t Skip, bool Wide> void register_class(Cpu *c) // WNDCLASSEXA has its size in front, and a small icon at the end
{
    GuestClass made = {};
    std::memcpy(made.fields, &M8(argument(c, 0) + Skip), sizeof made.fields);
    made.small_icon = Skip ? M32(argument(c, 0) + 44) : 0, made.wide = Wide;
    const uint32_t *f = made.fields;
    TextOrNumber menu(f[MENU], Wide), name(f[NAME], Wide);
    WNDCLASSA kit = {};
    kit.style = f[STYLE], kit.lpfnWndProc = kit_procedure(f[PROCEDURE]) ? kit_procedure(f[PROCEDURE]) : guest_window_procedure;
    kit.cbClsExtra = static_cast<int>(f[CLASS_EXTRA]), kit.cbWndExtra = static_cast<int>(f[WINDOW_EXTRA]), kit.hInstance = take<HINSTANCE>(f[INSTANCE]);
    kit.hIcon = take<HICON>(f[ICON]), kit.hCursor = take<HCURSOR>(f[CURSOR]), kit.hbrBackground = take<HBRUSH>(f[BACKGROUND]), kit.lpszMenuName = menu, kit.lpszClassName = name;
    ATOM atom = f[PROCEDURE] ? RegisterClassA(&kit) : static_cast<ATOM>(0);
    if (atom) {
        if (made.fields[NAME] >= 0x10000) made.fields[NAME] = Wide ? guest_wide(name) : guest_copy(kit.lpszClassName, std::strlen(kit.lpszClassName) + 1); // the program may reuse its own
        classes[atom] = made;
    }
    finish(c, atom, 1);
}

template <bool Wide> void unregister_class(Cpu *c)
{
    TextOrNumber name(argument(c, 0), Wide);
    WNDCLASSA about;
    auto instance = take<HINSTANCE>(argument(c, 1));
    auto atom = static_cast<ATOM>(GetClassInfoA(instance, name, &about));
    BOOL done = UnregisterClassA(name, instance);
    auto found = classes.find(atom);
    if (done && found != classes.end()) {
        if (found->second.fields[NAME] >= 0x10000) guest_free(found->second.fields[NAME]);
        classes.erase(found);
    }
    finish(c, static_cast<uint32_t>(done), 2);
}

// One of the kit's own, such as BUTTON, looks like any other: programs make classes of their own from what they get here.
template <uint32_t Skip, bool Wide> void get_class_info(Cpu *c)
{
    TextOrNumber name(argument(c, 1), Wide);
    WNDCLASSA about;
    uint32_t out = argument(c, 2), small_icon = 0;
    auto atom = static_cast<ATOM>(GetClassInfoA(take<HINSTANCE>(argument(c, 0)), name, &about));
    if (atom && out) {
        auto found = classes.find(atom);
        uint32_t fields[FIELDS] = {about.style, procedure_number(about.lpfnWndProc), static_cast<uint32_t>(about.cbClsExtra), static_cast<uint32_t>(about.cbWndExtra), argument(c, 0),
                                   number_of(about.hIcon), number_of(about.hCursor), number_of(about.hbrBackground), 0, 0};
        if (found != classes.end()) std::memcpy(fields, found->second.fields, sizeof fields), small_icon = found->second.small_icon;
        fields[NAME] = argument(c, 1);
        std::memcpy(&M8(out + Skip), fields, sizeof fields);
        if (Skip) M32(out + 44) = small_icon;
    }
    finish(c, atom, 3);
}

template <bool Wide> void create_window(Cpu *c)
{
    auto a = [&](size_t i) { return argument(c, i); };
    auto n = [&](size_t i) { return static_cast<int>(argument(c, i)); };
    TextOrNumber kind(a(1), Wide), title(a(2), Wide);
    auto menu = static_cast<HMENU>(object_or_number(a(9))); // a child's own number, or a menu
    finish(c, number_of(CreateWindowExA(a(0), kind, title, a(3), n(4), n(5), n(6), n(7), take<HWND>(a(8)), menu, take<HINSTANCE>(a(10)), pointer(a(11)))), 12);
}

template <bool Wide> void get_class_name(Cpu *c)
{
    char name[256] = "";
    int count = GetClassNameA(take<HWND>(argument(c, 0)), Wide ? name : pointer<char>(argument(c, 1)), Wide ? static_cast<int>(sizeof name) : static_cast<int>(argument(c, 2)));
    if (Wide && count) count = static_cast<int>(put_wide(name, argument(c, 1), argument(c, 2)));
    finish(c, static_cast<uint32_t>(count), 3);
}

// A dialog's own three values have 4 bytes each in the program and 8 in the kit: its answer, its procedure and the program's number.
enum { ANSWER = 0, DIALOG_PROCEDURE = 4, NUMBER_OF_ITS_OWN = 8 };
bool of_dialog(HWND hwnd, int index) { return (index == ANSWER || index == DIALOG_PROCEDURE || index == NUMBER_OF_ITS_OWN) && kit_window_is_dialog(hwnd); }
bool is_object(int index) { return index == GWLP_HWNDPARENT || index == GWLP_HINSTANCE || index == GWLP_ID; }

void bridge_GetWindowLongA(Cpu *c)
{
    HWND hwnd = take<HWND>(argument(c, 0));
    int index = static_cast<int>(argument(c, 1));
    uint32_t value;
    if (index == GWLP_WNDPROC) {
        const GuestWindow *own = known_window(hwnd);
        value = own ? own->procedure : procedure_number(reinterpret_cast<WNDPROC>(GetWindowLongPtrA(hwnd, index)));
    } else if (of_dialog(hwnd, index)) value = index == DIALOG_PROCEDURE ? guest_dialog_procedure(hwnd) : static_cast<uint32_t>(GetWindowLongPtrA(hwnd, 2 * index));
    else if (is_object(index)) value = number_of(reinterpret_cast<void *>(GetWindowLongPtrA(hwnd, index)));
    else value = static_cast<uint32_t>(GetWindowLongA(hwnd, index));
    finish(c, value, 2);
}

template <bool Wide> void set_window_long(Cpu *c)
{
    HWND hwnd = take<HWND>(argument(c, 0));
    int index = static_cast<int>(argument(c, 1));
    uint32_t value = argument(c, 2), before;
    if (index == GWLP_WNDPROC) {
        const GuestWindow *own = known_window(hwnd);
        before = own ? own->procedure : procedure_number(reinterpret_cast<WNDPROC>(GetWindowLongPtrA(hwnd, index)));
        WNDPROC kit = kit_procedure(value);
        if (kit) windows.erase(hwnd);
        else if (value && IsWindow(hwnd)) windows[hwnd] = {value, Wide}, kit = guest_window_procedure;
        if (kit) SetWindowLongPtrA(hwnd, index, reinterpret_cast<LONG_PTR>(kit));
    } else if (of_dialog(hwnd, index)) {
        before = index == DIALOG_PROCEDURE ? guest_dialog_procedure(hwnd) : static_cast<uint32_t>(SetWindowLongPtrA(hwnd, 2 * index, static_cast<int32_t>(value)));
        if (index == DIALOG_PROCEDURE) guest_dialog_is(hwnd, value);
    } else if (is_object(index)) before = number_of(reinterpret_cast<void *>(SetWindowLongPtrA(hwnd, index, reinterpret_cast<LONG_PTR>(object_or_number(value)))));
    else before = static_cast<uint32_t>(SetWindowLongA(hwnd, index, static_cast<int32_t>(value)));
    finish(c, before, 3);
}

bool is_class_object(int index) { return index == GCLP_HICON || index == GCLP_HICONSM || index == GCLP_HCURSOR || index == GCLP_HBRBACKGROUND || index == GCLP_HMODULE; }
uint32_t class_value(HWND hwnd, int index)
{
    auto found = classes.find(static_cast<ATOM>(GetClassLongPtrA(hwnd, GCW_ATOM)));
    if (index == GCLP_WNDPROC || index == GCLP_MENUNAME) {
        if (found != classes.end()) return found->second.fields[index == GCLP_WNDPROC ? PROCEDURE : MENU];
        return index == GCLP_WNDPROC ? procedure_number(reinterpret_cast<WNDPROC>(GetClassLongPtrA(hwnd, index))) : 0;
    }
    ULONG_PTR value = GetClassLongPtrA(hwnd, index);
    return is_class_object(index) ? number_of(reinterpret_cast<void *>(value)) : static_cast<uint32_t>(value);
}
void bridge_GetClassLongA(Cpu *c) { finish(c, class_value(take<HWND>(argument(c, 0)), static_cast<int>(argument(c, 1))), 2); }
void bridge_SetClassLongA(Cpu *c)
{
    HWND hwnd = take<HWND>(argument(c, 0));
    int index = static_cast<int>(argument(c, 1));
    uint32_t value = argument(c, 2), before = class_value(hwnd, index);
    if (index == GCLP_WNDPROC) { // for the windows that are made from now on
        auto found = classes.find(static_cast<ATOM>(GetClassLongPtrA(hwnd, GCW_ATOM)));
        WNDPROC kit = kit_procedure(value);
        if (found != classes.end()) found->second.fields[PROCEDURE] = value;
        if (kit || found != classes.end()) SetClassLongPtrA(hwnd, index, reinterpret_cast<LONG_PTR>(kit ? kit : guest_window_procedure));
    } else SetClassLongPtrA(hwnd, index, is_class_object(index) ? reinterpret_cast<LONG_PTR>(object_or_number(value)) : static_cast<int32_t>(value));
    finish(c, before, 3);
}

template <bool Wide> void call_window_procedure(Cpu *c)
{
    uint32_t procedure = argument(c, 0), result = 0;
    if (WNDPROC kit = kit_procedure(procedure)) {
        UINT message = argument(c, 2);
        auto hwnd = take<HWND>(argument(c, 1));
        if (!IsWindow(hwnd)) SetLastError(ERROR_INVALID_WINDOW_HANDLE); // some libraries forget a window's handle while it is destroyed
        else if (!control_message(kit, true, hwnd, message, argument(c, 3), argument(c, 4), &result)) {
            FromGuest values(message, argument(c, 3), argument(c, 4), Wide);
            result = message_result(message, kit(hwnd, message, values.wparam, values.lparam));
        }
    } else if (procedure) {
        const uint32_t arguments[] = {argument(c, 1), argument(c, 2), argument(c, 3), argument(c, 4)};
        result = guest_callback(procedure, arguments, 4);
    }
    finish(c, result, 5);
}
void bridge_IsWindowUnicode(Cpu *c)
{
    const GuestWindow *own = known_window(take<HWND>(argument(c, 0)));
    finish(c, own && own->wide, 1);
}

} // namespace

const GuestWindow *guest_window(HWND hwnd)
{
    const GuestWindow *own = known_window(hwnd);
    return own && own->procedure ? own : nullptr;
}
uint32_t procedure_number(WNDPROC procedure)
{
    if (!procedure) return 0;
    size_t i = 0;
    while (i < kit_procedures.size() && kit_procedures[i] != procedure) ++i;
    if (i == kit_procedures.size()) kit_procedures.push_back(procedure);
    return FIRST_KIT_PROCEDURE + static_cast<uint32_t>(i) * 4;
}
WNDPROC kit_procedure(uint32_t number)
{
    uint32_t i = (number - FIRST_KIT_PROCEDURE) / 4;
    return number >= FIRST_KIT_PROCEDURE && i < kit_procedures.size() && number == FIRST_KIT_PROCEDURE + i * 4 ? kit_procedures[i] : nullptr;
}

// The windows of a thread that ends go with it. The program hears nothing of that, as the thread its procedures would run on has gone.
static DWORD ended;
bool of_ended_thread(HWND hwnd) { return ended && GetWindowThreadProcessId(hwnd, nullptr) == ended; }
void thread_windows_end(uint32_t thread)
{
    const DWORD before = ended;
    ended = thread;
    kit_thread_ended(thread);
    ended = before;
}

LRESULT CALLBACK guest_window_procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (of_ended_thread(hwnd)) {
        if (message == WM_NCDESTROY) windows.erase(hwnd);
        const auto kit = reinterpret_cast<WNDPROC>(GetClassLongPtrA(hwnd, GCLP_WNDPROC)); // one of the kit's controls has to give its memory back
        return (kit && kit != guest_window_procedure ? kit : DefWindowProcA)(hwnd, message, wparam, lparam);
    }
    const GuestWindow *own = known_window(hwnd);
    if (!own || !own->procedure) return DefWindowProcA(hwnd, message, wparam, lparam);
    LRESULT result = deliver(own->procedure, own->wide, hwnd, message, wparam, lparam);
    if (message == WM_NCDESTROY) windows.erase(hwnd); // another window may get the same handle
    return result;
}

BRIDGE_TABLE(guest_bridge_classes) {
    {"RegisterClassA", register_class<0, false>}, {"RegisterClassExA", register_class<4, false>}, {"RegisterClassW", register_class<0, true>}, {"RegisterClassExW", register_class<4, true>},
    {"UnregisterClassA", unregister_class<false>}, {"UnregisterClassW", unregister_class<true>}, {"GetClassInfoA", get_class_info<0, false>}, {"GetClassInfoW", get_class_info<0, true>},
    {"GetClassInfoExA", get_class_info<4, false>}, {"GetClassInfoExW", get_class_info<4, true>}, {"GetClassNameA", get_class_name<false>}, {"GetClassNameW", get_class_name<true>},
    {"CreateWindowExA", create_window<false>}, {"CreateWindowExW", create_window<true>}, CALL(DestroyWindow),
    OWN(GetWindowLongA), {"GetWindowLongW", bridge_GetWindowLongA}, {"SetWindowLongA", set_window_long<false>}, {"SetWindowLongW", set_window_long<true>},
    OWN(GetClassLongA), {"GetClassLongW", bridge_GetClassLongA}, OWN(SetClassLongA), {"SetClassLongW", bridge_SetClassLongA},
    {"CallWindowProcA", call_window_procedure<false>}, {"CallWindowProcW", call_window_procedure<true>}, OWN(IsWindowUnicode),
    {nullptr, nullptr},
};
