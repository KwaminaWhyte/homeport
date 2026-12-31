// A 32-bit Windows program that reads and shakes a controller through XInput and every version of DirectInput. It expects the
// kit's test pad, with A held, the left stick half to the right, and triggers that show how strongly it shakes.
// Its exit code is the number of failures.
#include "report.h"

typedef unsigned short u16;
typedef unsigned char u8;
struct Guid { u32 a; u16 b, c; u8 d[8]; };
static bool operator==(const Guid &a, const Guid &b)
{
    for (int i = 0; i < 4; ++i) if (((u32 *)&a)[i] != ((u32 *)&b)[i]) return false;
    return true;
}
struct Pad { u32 packet; u16 buttons; u8 left, right; short lx, ly, rx, ry; };
struct Shake { u16 low, high; };
API u32 __stdcall XInputGetState(u32, Pad *);
API u32 __stdcall XInputSetState(u32, Shake *);
API HANDLE __stdcall LoadLibraryA(const char *);
API void *__stdcall GetProcAddress(HANDLE, const char *);
API HANDLE __stdcall GetModuleHandleA(const char *);
API long __stdcall DirectInput8Create(HANDLE, u32, const Guid *, void **, void *);
API long __stdcall DirectInputCreateA(HANDLE, u32, void **, void *);
API long __stdcall DirectInputCreateEx(HANDLE, u32, const Guid *, void **, void *);
API long __stdcall DispatchMessageA(const Message *);
API int __stdcall PeekMessageA(Message *, HANDLE, u32, u32, u32);
struct WindowClass { u32 style; void *procedure; int extra, more; HANDLE program, icon, cursor, brush; const char *menu, *name; };
API u16 __stdcall RegisterClassA(const WindowClass *);
API HANDLE __stdcall CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API long __stdcall DefWindowProcA(HANDLE, u32, u32, long);
API u32 __stdcall MapVirtualKeyA(u32, u32);

template <class... A> static long call(void *object, int slot, A... a) { return (*(long(__stdcall ***)(void *, A...))object)[slot](object, a...); }
enum { QUERY = 0, RELEASE = 2, CREATE_DEVICE = 3, ENUM_DEVICES = 4, FIND_DEVICE = 8, CREATE_DEVICE_EX = 9 };
enum { CAPS = 3, ENUM_OBJECTS = 4, GET_PROPERTY = 5, SET_PROPERTY = 6, ACQUIRE = 7, UNACQUIRE = 8, STATE = 9, FORMAT = 11, LEVEL = 13, OBJECT_INFO = 14, DEVICE_INFO = 15,
       CREATE_EFFECT = 18, ENUM_EFFECTS = 19, FORCE_COMMAND = 22, ENUM_CREATED = 23, POLL = 25 };
enum { GET_PARAMETERS = 5, SET_PARAMETERS = 6, START = 7, STOP = 8, STATUS = 9 };

static const Guid INPUT8A = {0xbf798030, 0x483a, 0x4da2, {0xaa, 0x99, 0x5d, 0x64, 0xed, 0x36, 0x97, 0x00}}, INPUT8W = {0xbf798031, 0x483a, 0x4da2, {0xaa, 0x99, 0x5d, 0x64, 0xed, 0x36, 0x97, 0x00}};
static const Guid INPUT7A = {0x9a4cb684, 0x236d, 0x11d3, {0x8e, 0x9d, 0x00, 0xc0, 0x4f, 0x68, 0x44, 0xae}}, DEVICE7A = {0x57d7c6bc, 0x2356, 0x11d3, {0x8e, 0x9d, 0x00, 0xc0, 0x4f, 0x68, 0x44, 0xae}};
static const Guid DEVICE2A = {0x5944e682, 0xc92e, 0x11cf, {0xbf, 0xc7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
static const Guid CONSTANT = {0x13541c20, 0x8e33, 0x11d0, {0x9a, 0xd0, 0x00, 0xa0, 0xc9, 0xa0, 0x6e, 0x35}};

template <class Letter> struct DeviceInfo { u32 size; Guid instance, product; u32 type; Letter name[260], product_name[260]; Guid driver; u16 page, usage; };
template <class Letter> struct ObjectInfo { u32 size; Guid type; u32 offset, kind, flags; Letter name[260]; u32 force, resolution; u16 numbers[4]; u32 dimension; u16 more[2]; };
template <class Letter> struct EffectInfo { u32 size; Guid guid; u32 type, fixed, dynamic; Letter name[260]; };
static_assert(sizeof(DeviceInfo<char>) == 580 && sizeof(DeviceInfo<u16>) == 1100 && sizeof(ObjectInfo<char>) == 316 && sizeof(ObjectInfo<u16>) == 576, "as on Windows");
struct Envelope { u32 size, attack_level, attack_time, fade_level, fade_time; };
struct Effect { u32 size, flags, duration, sample, gain, trigger, repeat, axes; u32 *axis; int *direction; Envelope *envelope; u32 own_size; void *own; u32 delay; };
struct Property { u32 size, header, object, how, value; };
struct ObjectFormat { const Guid *guid; u32 offset, type, flags; };
struct Format { u32 size, object_size, flags, data_size, count; ObjectFormat *objects; };

template <class Letter> static bool is_pad(const Letter *name)
{
    const char *wanted = "Test pad";
    int i = 0;
    while (wanted[i] && name[i] == (Letter)wanted[i]) ++i;
    return !wanted[i] && !name[i];
}
template <class Letter> static int __stdcall keep(const DeviceInfo<Letter> *found, void *out)
{
    if (is_pad(found->product_name)) memcpy(out, found, sizeof *found);
    return 1;
}
template <class Letter> static int __stdcall count_object(const ObjectInfo<Letter> *found, void *out)
{
    if (found->size == sizeof *found && found->flags & 1 && found->name[1] == ' ') ++*(int *)out; // "X Axis"
    return 1;
}
template <class Letter> static int __stdcall count_effect(const EffectInfo<Letter> *found, void *out)
{
    if (found->size == sizeof *found && found->name[0]) ++*(int *)out;
    return 1;
}
static int __stdcall count_created(void *effect, void *out)
{
    *(void **)out = effect;
    return 1;
}

static void pump()
{
    Message m;
    while (PeekMessageA(&m, nullptr, 0, 0, 1)) DispatchMessageA(&m);
}
static void xinput()
{
    Pad pad = {}, again = {};
    say("XInputGetState by number", XInputGetState(0, &pad) == 0);
    say("A is held", pad.buttons == 0x1000);
    say("the stick is to the right", pad.lx == 16384 && pad.ly == -1);
    say("no controller at 1 and 4", XInputGetState(1, &again) == 1167 && XInputGetState(4, &again) == 160);
    Shake shake = {0xffff, 0};
    say("XInputSetState", XInputSetState(0, &shake) == 0);
    XInputGetState(0, &pad);
    say("it shakes", pad.left == 255 && pad.right == 0);
    shake = {0, 0};
    XInputSetState(0, &shake);
    HANDLE library = LoadLibraryA("xinput1_4.dll");
    say("loaded while it runs", library != nullptr);
    auto state = (u32(__stdcall *)(u32, Pad *))GetProcAddress(library, "XInputGetState"), secret = (u32(__stdcall *)(u32, Pad *))GetProcAddress(library, (const char *)100);
    say("found by name and by number", state && secret && state(0, &pad) == 0 && secret(0, &pad) == 0 && pad.left == 0);
    say("a library that is not there", LoadLibraryA("no_such_library.dll") == nullptr);
}

struct Stick { long x, y, left, right; u8 buttons[16]; };
static ObjectFormat objects[8];
static Format format = {24, 16, 1, sizeof(Stick), 8, objects};
static HANDLE window;

// The same steps with every version: only the names have other letters.
template <class Letter> static void device_steps(void *device)
{
    for (u32 i = 0; i < 4; ++i) objects[i] = {nullptr, i * 4, 0x80000003u | (i < 2 ? i : i + 2) << 8, 0};
    for (u32 i = 0; i < 4; ++i) objects[4 + i] = {nullptr, 16 + i, 0x8000000cu | i << 8, 0};
    say("SetDataFormat", call(device, FORMAT, &format) == 0);
    DeviceInfo<Letter> info = {sizeof info};
    say("GetDeviceInfo", call(device, DEVICE_INFO, &info) == 0 && is_pad(info.name) && info.usage == 5 && info.size == sizeof info);
    ObjectInfo<Letter> object = {sizeof object};
    say("GetObjectInfo", call(device, OBJECT_INFO, &object, 4u, 1u) == 0 && object.name[0] == 'Y');
    int found = 0;
    say("two axes with motors", call(device, ENUM_OBJECTS, (void *)count_object<Letter>, &found, 0x01000003u) == 0 && found == 2);
    Property buffer = {20, 16, 0, 0, 32}, gain = {20, 16, 0, 0, 0};
    say("SetProperty", call(device, SET_PROPERTY, 1u, &buffer) == 0 && call(device, GET_PROPERTY, 7u, &gain) == 0 && gain.value == 10000);
    say("SetCooperativeLevel", call(device, LEVEL, window, 1u | 8u) == 0);
    say("Acquire", call(device, ACQUIRE) == 0);
    Stick stick = {};
    call(device, POLL);
    say("GetDeviceState", call(device, STATE, (u32)sizeof stick, &stick) == 0 && stick.x == 49152 && stick.buttons[0] == 0x80 && stick.left == 0);

    int kinds = 0;
    say("EnumEffects", call(device, ENUM_EFFECTS, (void *)count_effect<Letter>, &kinds, 0u) == 0 && kinds == 11);
    u32 axes[2] = {0, 4}, status = 0;
    int direction[2] = {1, 0}, push = 10000;
    Effect effect = {sizeof effect, 0x12, 0xffffffffu, 0, 5000, 0xffffffffu, 0, 2, axes, direction, nullptr, 4, &push, 0};
    static_assert(sizeof effect == 56, "as on Windows");
    void *shaker = nullptr, *same = nullptr;
    say("CreateEffect", call(device, CREATE_EFFECT, &CONSTANT, &effect, &shaker, nullptr) == 0 && shaker);
    if (!shaker) return;
    say("the device lists it", call(device, ENUM_CREATED, (void *)count_created, &same, 0u) == 0 && same == shaker);
    say("Start", call(shaker, START, 1u, 0u) == 0 && call(shaker, STATUS, &status) == 0 && status == 1);
    for (int i = 0; i < 2; ++i) call(device, POLL);
    call(device, STATE, (u32)sizeof stick, &stick);
    say("it shakes at half strength", stick.left > 32700 && stick.left < 32800 && stick.right == 0);
    u32 back_axes[4] = {};
    int back_direction[4] = {}, back_push = 0;
    Effect back = {sizeof back, 0, 0, 0, 0, 0, 0, 4, back_axes, back_direction, nullptr, 4, &back_push, 9};
    say("GetParameters", call(shaker, GET_PARAMETERS, &back, 0x37fu) == 0 && back.axes == 2 && back.gain == 5000 && back_axes[1] == 4 && back_push == 10000 && back.delay == 0 && back.flags == 0x12);
    say("Stop", call(shaker, STOP) == 0);
    for (int i = 0; i < 2; ++i) call(device, POLL);
    call(device, STATE, (u32)sizeof stick, &stick);
    say("it is still", stick.left == 0);
    say("STOPALL", call(device, FORCE_COMMAND, 2u) == 0);
    say("the effect is let go", call(shaker, RELEASE) == 0);
    call(device, UNACQUIRE);
}

// Effects out of a file, which the device writes first. The structure has 8-bit letters for both kinds of program.
struct FileEffect { u32 size; Guid guid; Effect *effect; char name[260]; };
static_assert(sizeof(FileEffect) == 284, "as on Windows");
static int __stdcall from_file(const FileEffect *found, void *out)
{
    const Effect *e = found->effect;
    *(bool *)out = found->size == sizeof *found && found->guid == CONSTANT && found->name[0] == 'P' && !found->name[4] && e->size == 56 && e->duration == 70000 && e->axes == 2 && e->axis[1] == 4
        && e->direction[0] == -3 && e->envelope->fade_time == 9000 && e->own_size == 4 && *(int *)e->own == 1234 && e->delay == 11;
    return 1;
}
template <class Letter> static void effect_file(void *device)
{
    static const Letter name[] = {'p', 'u', 's', 'h', '.', 'f', 'f', 'e', 0};
    u32 axes[2] = {0, 4};
    int direction[2] = {-3, 1}, push = 1234;
    Envelope envelope = {20, 1, 2, 3, 9000};
    Effect effect = {sizeof effect, 0x12, 70000, 0, 5000, 0xffffffffu, 0, 2, axes, direction, &envelope, 4, &push, 11};
    FileEffect file = {sizeof file, CONSTANT, &effect, "Push"};
    bool good = false;
    say("WriteEffectToFile", call(device, 28, name, 1u, &file, 0u) == 0);
    say("EnumEffectsInFile", call(device, 27, name, (void *)from_file, &good, 0u) == 0 && good);
}

template <class Letter> static void directinput8(const Guid &version)
{
    void *input = nullptr, *device = nullptr;
    say(sizeof(Letter) == 1 ? "DirectInput 8" : "DirectInput 8, wide", DirectInput8Create(GetModuleHandleA(nullptr), 0x800, &version, &input, nullptr) == 0 && input);
    DeviceInfo<Letter> found = {};
    say("EnumDevices", call(input, ENUM_DEVICES, 4u, (void *)keep<Letter>, &found, 0x101u) == 0 && is_pad(found.product_name) && (found.type & 0xff) == 0x15);
    say("CreateDevice", call(input, CREATE_DEVICE, &found.instance, &device, nullptr) == 0 && device);
    device_steps<Letter>(device);
    effect_file<Letter>(device);
    say("Release", call(device, RELEASE) == 0 && call(input, RELEASE) == 0);
}

static void older()
{
    void *input = nullptr, *newer = nullptr, *device = nullptr, *second = nullptr;
    say("DirectInput 5", DirectInputCreateA(GetModuleHandleA(nullptr), 0x500, &input, nullptr) == 0 && input);
    DeviceInfo<char> found = {};
    say("EnumDevices", call(input, ENUM_DEVICES, 4u, (void *)keep<char>, &found, 1u) == 0 && is_pad(found.product_name) && (found.type & 0xffff) == 0x404);
    say("CreateDevice", call(input, CREATE_DEVICE, &found.instance, &device, nullptr) == 0);
    say("its second interface", call(device, QUERY, &DEVICE2A, &second) == 0 && second);
    call(device, RELEASE);
    device_steps<char>(second);
    call(second, RELEASE);
    say("version 7 of the first one", call(input, QUERY, &INPUT7A, &newer) == 0 && newer);
    call(input, RELEASE), call(newer, RELEASE);

    say("DirectInput 7", DirectInputCreateEx(GetModuleHandleA(nullptr), 0x700, &INPUT7A, &input, nullptr) == 0 && input);
    Guid same = {};
    say("FindDevice", call(input, FIND_DEVICE, &found.product, nullptr, &same) == 0 && same == found.instance);
    say("CreateDeviceEx", call(input, CREATE_DEVICE_EX, &found.instance, &DEVICE7A, &device, nullptr) == 0 && device);
    call(device, RELEASE), call(input, RELEASE);
}

extern "C" void __stdcall start()
{
    WindowClass kind = {0, (void *)DefWindowProcA, 0, 0, nullptr, nullptr, nullptr, nullptr, nullptr, "pads"};
    RegisterClassA(&kind);
    window = CreateWindowExA(0, "pads", "", 0x10000000, 0, 0, 100, 100, nullptr, nullptr, nullptr, nullptr);
    pump();
    xinput();
    say("keyboard Return translates both ways", MapVirtualKeyA(0x1c, 1) == 0x0d && MapVirtualKeyA(0x1c, 3) == 0x0d && MapVirtualKeyA(0x0d, 0) == 0x1c);
    say("W and arrows translate", MapVirtualKeyA(0x11, 1) == 'W' && MapVirtualKeyA(0x11, 3) == 'W'
        && MapVirtualKeyA(0x48, 3) == 0x26 && MapVirtualKeyA(0x26, 0) == 0x48);
    directinput8<char>(INPUT8A);
    directinput8<u16>(INPUT8W);
    older();
    ExitProcess(failures);
}
