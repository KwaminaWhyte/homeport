// A 32-bit Windows program that drives with a steering wheel: through DirectInput 8, by naming actions, and through the old joystick
// calls. It expects the kit's test wheel, turned half to the right with button 3 held; later the gas goes down, and then button 1.
// Its exit code is the number of failures.
#include "report.h"

typedef unsigned short u16;
typedef unsigned char u8;
struct Guid { u32 a; u16 b, c; u8 d[8]; };
template <class Letter> struct Caps { u16 maker, product; Letter name[32]; u32 x[2], y[2], z[2], buttons, period[2], r[2], u[2], v[2], caps, most_axes, axes, most_buttons; Letter key[32], driver[260]; };
static_assert(sizeof(Caps<char>) == 404 && sizeof(Caps<u16>) == 728, "as on Windows");
struct Position { u32 size, flags, x, y, z, r, u, v, buttons, button_count, hat, more[2]; };
struct OldPosition { u32 x, y, z, buttons; };
API u32 __stdcall joyGetNumDevs();
API u32 __stdcall joyGetDevCapsA(u32, Caps<char> *, u32);
API u32 __stdcall joyGetDevCapsW(u32, Caps<u16> *, u32);
API u32 __stdcall joyGetPos(u32, OldPosition *);
API u32 __stdcall joyGetPosEx(u32, Position *);
API u32 __stdcall joyGetThreshold(u32, u32 *);
API u32 __stdcall joySetThreshold(u32, u32);
API u32 __stdcall joySetCapture(HANDLE, u32, u32, int);
API u32 __stdcall joyReleaseCapture(u32);
API HANDLE __stdcall GetModuleHandleA(const char *);
API long __stdcall DirectInput8Create(HANDLE, u32, const Guid *, void **, void *);
struct WindowClass { u32 style; void *procedure; int extra, more; HANDLE program, icon, cursor, brush; const char *menu, *name; };
API u16 __stdcall RegisterClassA(const WindowClass *);
API HANDLE __stdcall CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API long __stdcall DefWindowProcA(HANDLE, u32, u32, long);
API long __stdcall DispatchMessageA(const Message *);
API int __stdcall PeekMessageA(Message *, HANDLE, u32, u32, u32);

template <class... A> static long call(void *object, int slot, A... a) { return (*(long(__stdcall ***)(void *, A...))object)[slot](object, a...); }
enum { ADD = 1, RELEASE = 2, CREATE_DEVICE = 3, ENUM_DEVICES = 4, FIND_DEVICE = 8, BY_ACTIONS = 9, CONFIGURE = 10 };
enum { GET_PROPERTY = 5, SET_PROPERTY = 6, ACQUIRE = 7, UNACQUIRE = 8, STATE = 9, EVENTS = 10, LEVEL = 13, POLL = 25, EFFECTS_IN_FILE = 27, BUILD_MAP = 29, SET_MAP = 30, IMAGE = 31 };
static const Guid INPUT8A = {0xbf798030, 0x483a, 0x4da2, {0xaa, 0x99, 0x5d, 0x64, 0xed, 0x36, 0x97, 0x00}}, INPUT8W = {0xbf798031, 0x483a, 0x4da2, {0xaa, 0x99, 0x5d, 0x64, 0xed, 0x36, 0x97, 0x00}};
template <class Letter> struct DeviceInfo { u32 size; Guid instance, product; u32 type; Letter name[260], product_name[260]; Guid driver; u16 page, usage; };
template <class Letter> struct Action { u32 own, semantic, flags; const Letter *name; Guid device; u32 object, how; };
template <class Letter> struct Actions { u32 size, action_size, data_size, count; Action<Letter> *actions; Guid map; u32 genre, buffer; int low, high; HANDLE strings; u32 time[2], sum; Letter name[260]; };
static_assert(sizeof(Action<char>) == 40 && sizeof(Actions<char>) == 328 && sizeof(Actions<u16>) == 588, "as on Windows");
struct Event { u32 offset, data, time, order, own; };
struct Property { u32 size, header, object, how, value; };
enum : u32 { UNSUPPORTED = 0x80004001u, UNMAPPED = 0, DEFAULT = 8, UNPLUGGED = 167, WHEEL_TYPE = 0x16 };

static HANDLE window;

static void old_calls()
{
    Caps<char> caps = {};
    Caps<u16> wide = {};
    Position now = {sizeof now, 0xff};
    OldPosition old = {};
    u32 threshold = 1;
    say("joyGetNumDevs", joyGetNumDevs() == 16);
    say("joyGetDevCapsA", joyGetDevCapsA(0, &caps, sizeof caps) == 0 && caps.name[0] == 'T' && caps.name[5] == 'w' && caps.product == 0xc24f && caps.axes == 4 && caps.x[1] == 65535 && caps.buttons == 25);
    say("joyGetDevCapsW", joyGetDevCapsW(0, &wide, sizeof wide) == 0 && wide.name[5] == 'w' && wide.axes == 4 && wide.key[0] == 'D');
    say("the registry's name alone", joyGetDevCapsA(0xffffffffu, &caps, sizeof caps) == 0 && caps.key[0] == 'D');
    say("joyGetPosEx", joyGetPosEx(0, &now) == 0 && now.x == 49152 && now.buttons == 8 && now.hat == 65535);
    say("no pedal is pressed", now.y == 65535 && now.r == 65535 && now.z == 65535);
    say("joyGetPos", joyGetPos(0, &old) == 0 && old.x == 49152 && old.y == 65535 && old.buttons == 8);
    now.size = 20;
    say("a structure that is too short", joyGetPosEx(0, &now) == 165);
    say("no second one", joyGetPos(1, &old) == UNPLUGGED);
    say("the threshold", joySetThreshold(0, 100) == 0 && joyGetThreshold(0, &threshold) == 0 && threshold == 100);
}

static void old_messages()
{
    say("joySetCapture", joySetCapture(window, 0, 20, 1) == 0);
    Message m;
    bool gas = false, button = false;
    const u32 began = GetTickCount();
    while (!(gas && button) && GetTickCount() - began < 20000 && GetMessageA(&m, nullptr, 0, 0) > 0) {
        if (m.message == 0x3a0 /* MM_JOY1MOVE */ && m.lparam == 49152) gas = true;                 // x half to the right, y all the way
        if (m.message == 0x3b5 /* MM_JOY1BUTTONDOWN */ && m.wparam == (0x200 | 0x8 | 0x2)) button = true; // the second changed, the fourth is held too
        DispatchMessageA(&m);
    }
    say("MM_JOY1MOVE", gas);
    say("MM_JOY1BUTTONDOWN", button);
    say("joyReleaseCapture", joyReleaseCapture(0) == 0);
}

template <class Letter> struct Seen { DeviceInfo<Letter> wheel; void *device; u32 fits; int count; };
template <class Letter> static int __stdcall keep(const DeviceInfo<Letter> *found, void *device, u32 fits, u32, void *out)
{
    auto seen = (Seen<Letter> *)out;
    ++seen->count;
    if ((found->type & 0xff) != WHEEL_TYPE) return 1; // the others are not kept
    memcpy(&seen->wheel, found, sizeof *found);
    seen->device = device, seen->fits = fits;
    call(device, ADD);
    return 1;
}

template <class Letter> static void by_actions(const Guid &version)
{
    static const Letter steer[] = {'S', 0}, title[] = {'T', 0};
    void *input = nullptr;
    say(sizeof(Letter) == 1 ? "action mapping" : "action mapping, wide", DirectInput8Create(GetModuleHandleA(nullptr), 0x800, &version, &input, nullptr) == 0 && input);
    Action<Letter> actions[] = {{11, 0x01008A01, 0, steer}, {12, 0x01039202, 0, steer}, {13, 0x01041203, 0, steer}, {14, 0x01000C01, 0, steer}, {15, 0x01000C02, 0, steer}, {16, 0x01000C03, 0, steer},
                                {17, 0x01000C04, 0, steer}, {18, 0x810004C8, 0, steer}};
    Actions<Letter> list = {sizeof list, sizeof actions[0], 8 * 4, 8, actions, {1}, 0x01000000, 16, -1000, 1000};
    list.name[0] = title[0];
    Seen<Letter> seen = {};
    say("EnumDevicesBySemantics", call(input, BY_ACTIONS, (const Letter *)nullptr, &list, (void *)keep<Letter>, &seen, 0u) == 0 && seen.count == 2 && seen.device && seen.fits == 1);
    say("its name", seen.wheel.product_name[0] == 'T' && seen.wheel.product_name[5] == 'w' && (seen.wheel.type >> 8 & 0xff) == 4);
    void *wheel = seen.device;
    if (!wheel) return;
    say("BuildActionMap", call(wheel, BUILD_MAP, &list, (const Letter *)nullptr, 0u) == 0);
    say("steering, gas and brake", actions[0].how == DEFAULT && actions[1].how == DEFAULT && actions[2].how == DEFAULT && (actions[1].object >> 8 & 0xffff) == 1 && (actions[2].object >> 8 & 0xffff) == 5);
    say("a key is not on the wheel", actions[7].how == UNMAPPED && actions[0].name == steer && actions[0].own == 11);
    say("SetActionMap", call(wheel, SET_MAP, &list, (const Letter *)nullptr, 0u) == 0 && call(wheel, LEVEL, window, 2u | 8u) == 0 && call(wheel, ACQUIRE) == 0);
    int state[8] = {};
    call(wheel, POLL);
    say("GetDeviceState", call(wheel, STATE, (u32)sizeof state, state) == 0 && state[0] == 500 && state[1] == 1000 && state[2] == 1000 && !state[3] && state[6] == 0x80);
    Property zone = {20, 16, 0, 0, 5000}, back = {20, 16, 0, 0, 0};
    say("a dead zone", call(wheel, SET_PROPERTY, 5u, &zone) == 0 && call(wheel, GET_PROPERTY, 5u, &back) == 0 && back.value == 5000);
    Event events[4];
    u32 count = 4;
    say("its event has the program's number", call(wheel, POLL) == 0 && call(wheel, EVENTS, (u32)sizeof events[0], events, &count, 0u) == 0 && count >= 1 && events[0].own == 11 && events[0].offset == 0);
    call(wheel, UNACQUIRE);

    say("an effect file that is not there", (u32)call(wheel, EFFECTS_IN_FILE, steer, (void *)keep<Letter>, (void *)nullptr, 0u) == 0x80070002u);
    say("pictures", (u32)call(wheel, IMAGE, (void *)&list) == UNSUPPORTED);
    say("ConfigureDevices", (u32)call(input, CONFIGURE, (void *)nullptr, (void *)&list, 0u, (void *)nullptr) == UNSUPPORTED);
    Guid same = {};
    say("FindDevice", call(input, FIND_DEVICE, &seen.wheel.product, (const Letter *)nullptr, &same) == 0 && same.a == seen.wheel.instance.a);
    say("a name nobody has", call(input, FIND_DEVICE, &seen.wheel.product, title, &same) != 0);
    say("Release", call(wheel, RELEASE) == 0 && call(input, RELEASE) == 0);
}

extern "C" void __stdcall start()
{
    WindowClass kind = {0, (void *)DefWindowProcA, 0, 0, nullptr, nullptr, nullptr, nullptr, nullptr, "wheels"};
    RegisterClassA(&kind);
    window = CreateWindowExA(0, "wheels", "", 0x10000000, 0, 0, 100, 100, nullptr, nullptr, nullptr, nullptr);
    Message m;
    while (PeekMessageA(&m, nullptr, 0, 0, 1)) DispatchMessageA(&m);
    old_calls();
    by_actions<char>(INPUT8A);
    by_actions<u16>(INPUT8W);
    old_messages();
    ExitProcess(failures);
}
