// A 32-bit Windows program that gives sounds a place, and a listener to hear them.
// Its exit code is the number of failures.
#include "report.h"

typedef float Number;
struct Guid { u32 a; unsigned short b, c; unsigned char d[8]; };
struct Vector { Number x, y, z; };
struct Place { u32 size; Vector position, velocity; u32 inside, outside; Vector orientation; long outside_volume; Number nearest, farthest; u32 mode; };
struct Ear { u32 size; Vector position, velocity, front, top; Number distance, rolloff, doppler; };
#pragma pack(push, 2)
struct Wave { unsigned short tag, channels; u32 rate, bytes; unsigned short align, bits, extra; };
#pragma pack(pop)
struct Wanted { u32 size, flags, bytes, reserved; const Wave *format; Guid algorithm; };
static_assert(sizeof(Place) == 64 && sizeof(Ear) == 64 && sizeof(Wanted) == 36, "as on Windows");

static const Guid IID_BUFFER8 = {0x6825a449, 0x7524, 0x4d82, {0x92, 0x0f, 0x50, 0xe3, 0x6a, 0xb3, 0xab, 0x1e}}, IID_PLACE = {0x279afa86, 0x4981, 0x11ce, {0xa5, 0x21, 0x00, 0x20, 0xaf, 0x0b, 0xe5, 0x60}},
                  IID_EAR = {0x279afa84, 0x4981, 0x11ce, {0xa5, 0x21, 0x00, 0x20, 0xaf, 0x0b, 0xe5, 0x60}}, IID_BUFFER = {0x279afa85, 0x4981, 0x11ce, {0xa5, 0x21, 0x00, 0x20, 0xaf, 0x0b, 0xe5, 0x60}};

// An object by its table of functions: call<slot>(object, arguments...).
template <int Slot, class... A> static long call(void *object, A... arguments) { return (*reinterpret_cast<long(__stdcall ***)(void *, A...)>(object))[Slot](object, arguments...); }
enum { QUERY, ADD_REF, RELEASE };
enum { CREATE = 3, LEVEL = 6 };
enum { LOCK = 11, PLAY = 12, STOP = 18, UNLOCK = 19, SET_FX = 21 };
enum { PLACE_ALL = 3, PLACE_POSITION = 10, PLACE_SET_ALL = 12, PLACE_SET_FARTHEST = 16, PLACE_SET_POSITION = 19 };
enum { EAR_ALL = 3, EAR_ROLLOFF = 8, EAR_SET_ORIENTATION = 13, EAR_SET_POSITION = 14, EAR_SET_ROLLOFF = 15, EAR_COMMIT = 17 };

API long __stdcall DirectSoundCreate8(const void *, void **, void *);

extern "C" void start()
{
    void *sound = nullptr, *primary = nullptr, *buffer = nullptr, *newer = nullptr, *place = nullptr, *ear = nullptr, *back = nullptr;
    say("a sound device", !DirectSoundCreate8(nullptr, &sound, nullptr) && sound);
    if (!sound) ExitProcess(failures);
    call<LEVEL>(sound, nullptr, 2u);
    const Wanted main = {sizeof main, 0x11 /* the primary one, in 3D */, 0, 0, nullptr, {}};
    say("the primary buffer", !call<CREATE>(sound, &main, &primary, nullptr) && primary);
    say("its listener", !call<QUERY>(primary, &IID_EAR, &ear) && ear);
    say("which stays when the program lets go of the buffer", call<RELEASE>(primary) >= 0);
    Ear hears = {};
    hears.size = sizeof hears;
    say("its settings", !call<EAR_ALL>(ear, &hears) && hears.front.z == 1 && hears.top.y == 1 && hears.rolloff == 1);
    call<EAR_SET_POSITION>(ear, 1.0f, 2.0f, 3.0f, 1u /* DS3D_DEFERRED */);
    call<EAR_SET_ORIENTATION>(ear, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1u);
    say("a new place waits", !call<EAR_ALL>(ear, &hears) && hears.position.x == 0);
    say("until it is asked for", !call<EAR_COMMIT>(ear) && !call<EAR_ALL>(ear, &hears) && hears.position.x == 1 && hears.position.z == 3 && hears.front.x == 1);
    Number rolloff = 0;
    say("one number", !call<EAR_SET_ROLLOFF>(ear, 2.5f, 0u) && !call<EAR_ROLLOFF>(ear, &rolloff) && rolloff == 2.5f);

    const Wave format = {1, 1, 22050, 44100, 2, 16, 0};
    const Wanted one = {sizeof one, 0x90 /* 3D and volume */, 4410, 0, &format, {}};
    say("a sound with a place", !call<CREATE>(sound, &one, &buffer, nullptr) && buffer);
    say("as version 8", !call<QUERY>(buffer, &IID_BUFFER8, &newer) && newer);
    void *first = nullptr, *second = nullptr;
    u32 bytes = 0, more = 0;
    say("which has the same methods", !call<LOCK>(newer, 0u, 4410u, &first, &bytes, &second, &more, 0u) && bytes == 4410 && !call<UNLOCK>(newer, first, bytes, second, more));
    say("and no effects", !call<SET_FX>(newer, 0u, nullptr, nullptr) && call<SET_FX>(newer, 1u, &one, nullptr) < 0);
    say("the place", !call<QUERY>(newer, &IID_PLACE, &place) && place);
    Place where = {};
    where.size = sizeof where;
    say("its first settings", !call<PLACE_ALL>(place, &where) && where.nearest == 1 && where.outside == 360);
    call<PLACE_SET_POSITION>(place, -4.0f, 0.5f, 8.0f, 0u);
    call<PLACE_SET_FARTHEST>(place, 50.0f, 0u);
    Vector at = {};
    say("and new ones", !call<PLACE_POSITION>(place, &at) && at.x == -4 && at.y == 0.5f && at.z == 8 && !call<PLACE_ALL>(place, &where) && where.farthest == 50);
    where.mode = 2;
    say("all together", !call<PLACE_SET_ALL>(place, &where, 0u));
    say("back to the sound", !call<QUERY>(place, &IID_BUFFER, &back) && back == buffer);
    say("which plays", !call<PLAY>(buffer, 0u, 0u, 1u) && !call<STOP>(buffer));
    call<RELEASE>(back), call<RELEASE>(newer), call<RELEASE>(buffer);
    say("the place holds the sound", !call<PLACE_POSITION>(place, &at));
    say("and is the last to go", call<RELEASE>(place) == 0);
    say("the listener too", call<RELEASE>(ear) == 0);
    ExitProcess(failures);
}
