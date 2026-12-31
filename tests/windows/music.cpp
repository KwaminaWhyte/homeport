// MIDI: notes, streams that keep the program's time and call back, and buffers that come back. For 32 and 64 bits.
#include "report.h"
#include "between_pictures.h"

#pragma pack(push, 1) // as Windows' own header has it
struct Header { char *data; u32 bytes, recorded; void *user; u32 flags; Header *next; void *reserved; u32 offset; void *more[8]; };
#pragma pack(pop)
struct Time { u32 type, value, more; };
struct Property { u32 size, value; };
enum : u32 { FUNCTION = 0x30000, EVENT = 0x50000, DONE = 1, QUEUED = 4, MS = 1, TICKS = 0x20, SET = 0x80000000, DIVISION = 1, TEMPO = 2, CALLS_BACK = 0x40000000, OPENED = 0x3c7, CLOSED = 0x3c8, PLAYED = 0x3c9, REACHED = 0x3ca };

template <class F> static F mm(const char *name) { return find<F>("winmm.dll", name); }
static u32 with(const char *name, HANDLE out, Header *header) { return mm<u32(__stdcall *)(HANDLE, Header *, u32)>(name)(out, header, sizeof *header); }
static u32 alone(const char *name, HANDLE out) { return mm<u32(__stdcall *)(HANDLE)>(name)(out); }

static volatile u32 opened, closed, played, reached, played_at[4], reached_at, reached_offset;
static Header *volatile last;
static int mine;
static void __stdcall hears(HANDLE, u32 message, void *instance, Header *header, void *)
{
    if (instance != &mine) say("the callback gets the program's own value", false);
    if (message == OPENED) opened = opened + 1;
    if (message == CLOSED) closed = closed + 1;
    if (message == REACHED) reached_at = GetTickCount(), reached_offset = header->offset, reached = reached + 1;
    if (message != PLAYED) return;
    if (played < 4) played_at[played] = GetTickCount();
    last = header, played = played + 1;
}
static bool near_to(const char *what, u32 is, u32 expected)
{
    const bool right = time_is_real() ? is < 5000 : is + 10 >= expected && is <= expected + 15;
    if (!right) say_number(what, is);
    return right;
}
static void wait_for(volatile u32 *number, u32 value) { for (int i = 0; i < 5000 && *number < value; ++i) Sleep(1); }

static u32 song[64];
static u32 put(u32 at, u32 delta, u32 what) { return song[at] = delta, song[at + 1] = 0, song[at + 2] = what, at + 3; }

extern "C" void __stdcall start()
{
    auto open = mm<u32(__stdcall *)(HANDLE *, u32, const void *, void *, u32)>("midiOutOpen");
    auto say_note = mm<u32(__stdcall *)(HANDLE, u32)>("midiOutShortMsg");
    HANDLE out = nullptr;
    say("there is a device", mm<u32(__stdcall *)()>("midiOutGetNumDevs")() >= 1);
    say("it opens", open(&out, 0xffffffffu, (const void *)hears, &mine, FUNCTION) == 0 && out);
    say("a note", say_note(out, 0x643c90) == 0 && say_note(out, 0x3c80) == 0);
    static char on[] = {char(0xf0), 0x7e, 0x7f, 9, 1, char(0xf7)};
    Header message = {on, sizeof on};
    say("a long message", with("midiOutPrepareHeader", out, &message) == 0 && with("midiOutLongMsg", out, &message) == 0);
    wait_for(&played, 1);
    say("it calls back for it", opened == 1 && played == 1 && last == &message && message.flags & DONE);
    say("it is given back", with("midiOutUnprepareHeader", out, &message) == 0);
    say("it closes, and has called back by then", alone("midiOutClose", out) == 0 && closed == 1);
    say("a closed one takes no notes", say_note(out, 0x643c90) != 0);

    auto open_stream = mm<u32(__stdcall *)(HANDLE *, u32 *, u32, const void *, void *, u32)>("midiStreamOpen");
    auto property = mm<u32(__stdcall *)(HANDLE, void *, u32)>("midiStreamProperty");
    auto position = mm<u32(__stdcall *)(HANDLE, Time *, u32)>("midiStreamPosition");
    u32 device = 0;
    opened = closed = played = 0;
    say("a stream opens", open_stream(&out, &device, 1, (const void *)hears, &mine, FUNCTION) == 0);
    Property division = {sizeof division, 100}, tempo = {sizeof tempo, 100000}; // a tick is a millisecond
    say("it takes its time from the program", property(out, &division, SET | DIVISION) == 0 && property(out, &tempo, SET | TEMPO) == 0);
    u32 at = put(0, 0, 0x643c90);
    at = put(at, 60, 0x3c80 | CALLS_BACK);
    const u32 half = put(at, 40, 2u << 24); // nothing, at 100
    at = put(half, 0, 1u << 24 | 200000); // half as fast
    at = put(at, 50, 2u << 24); // at 200
    Header first = {reinterpret_cast<char *>(song), u32(sizeof song), half * 4}, second = {reinterpret_cast<char *>(song + half), u32(sizeof song - half * 4), (at - half) * 4};
    say("two buffers", with("midiOutPrepareHeader", out, &first) == 0 && with("midiOutPrepareHeader", out, &second) == 0 && with("midiStreamOut", out, &first) == 0 && with("midiStreamOut", out, &second) == 0);
    say("they wait", first.flags & QUEUED && second.flags & QUEUED);
    const u32 start = GetTickCount();
    say("it runs", alone("midiStreamRestart", out) == 0);
    wait_for(&played, 1);
    Time now = {TICKS, 0, 0};
    say("the place in ticks", position(out, &now, sizeof now) == 0 && now.type == TICKS && near_to("  ticks", now.value, 100));
    wait_for(&played, 2);
    say("both come back", played == 2 && last == &second && first.flags & DONE && second.flags & DONE && !(second.flags & QUEUED));
    say("in time", near_to("  first", played_at[0] - start, 100) && near_to("  second", played_at[1] - start, 200));
    say("a place that calls back", reached == 1 && reached_offset == 12 && near_to("  reached", reached_at - start, 60));
    say("one again", with("midiStreamOut", out, &first) == 0);
    say("a stop gives them back at once", alone("midiStreamStop", out) == 0 && first.flags & DONE);
    wait_for(&played, 3);
    say("and tells it", played == 3);
    say("it closes", with("midiOutUnprepareHeader", out, &first) == 0 && with("midiOutUnprepareHeader", out, &second) == 0 && alone("midiStreamClose", out) == 0 && closed == 1);

    HANDLE done = find<HANDLE(__stdcall *)(void *, int, int, const char *)>("kernel32.dll", "CreateEventA")(nullptr, 0, 0, nullptr);
    // A stop has given all of them back when it returns, however late the program is told of it.
    say("a stream without a callback", open_stream(&out, &device, 1, nullptr, nullptr, 0) == 0 && with("midiOutPrepareHeader", out, &first) == 0);
    int late = 0;
    for (int i = 0; i < 2000; ++i) late += with("midiStreamOut", out, &first) != 0 || !(first.flags & QUEUED) || alone("midiStreamStop", out) != 0 || first.flags & QUEUED || !(first.flags & DONE);
    if (late) say_number("times that a buffer was not back", (u32)late);
    say("a stop always gives them back at once", !late);
    alone("midiStreamClose", out);
    say("a device with an event", open(&out, 0, done, nullptr, EVENT) == 0 && WaitForSingleObject(done, 5000) == 0 && alone("midiOutClose", out) == 0);
    ExitProcess(failures);
}
