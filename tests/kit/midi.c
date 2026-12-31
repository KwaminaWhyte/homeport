/* MIDI output is heard: the pitch, the time and the loudness of notes, and streams with their tempo, notices and positions. */
#include <windows.h>
#include <mmsystem.h>
#include <string.h>
#include "heard.h"

const char kit_program_name[] = "midi-test";
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)
static const char output[] = "midi_test.raw";
enum { SQUARE = 80, ORGAN = 16, LOUD = 250, DRY = 0xb0 | 91 << 8 };

static bool near_to(double a, double b, double off)
{
    if (fabs(a - b) <= off) return true;
    return fprintf(stderr, "%f is not near %f\n", a, b), false;
}

static volatile int opened, closed, done, placed;
static volatile DWORD places[8];
static MIDIHDR *volatile last_done;
static void CALLBACK hear(HMIDIOUT out, UINT message, DWORD_PTR instance, DWORD_PTR first, DWORD_PTR second)
{
    (void)out, (void)second;
    CHECK(instance == 77);
    if (message == MOM_OPEN) ++opened;
    if (message == MOM_CLOSE) ++closed;
    if (message == MOM_DONE) last_done = (MIDIHDR *)first, ++done;
    if (message == MOM_POSITIONCB && placed < 8) places[placed] = ((MIDIHDR *)first)->dwOffset, ++placed;
}

static void test_notes(void)
{
    HMIDIOUT one = NULL, two = NULL;
    MIDIOUTCAPSA caps;
    CHECK(midiOutGetDevCapsA(0, &caps, sizeof caps) == MMSYSERR_NOERROR && caps.dwSupport & MIDICAPS_STREAM);
    CHECK(midiOutOpen(&one, 5, 0, 0, 0) == MMSYSERR_BADDEVICEID);
    CHECK(midiOutOpen(&one, MIDI_MAPPER, (DWORD_PTR)hear, 77, CALLBACK_FUNCTION) == MMSYSERR_NOERROR);
    CHECK(midiOutOpen(&two, 0, 0, 0, CALLBACK_NULL) == MMSYSERR_NOERROR && one != two);
    CHECK(midiOutShortMsg(one, 0xc0 | SQUARE << 8) == MMSYSERR_NOERROR);
    CHECK(midiOutShortMsg(one, DRY) == MMSYSERR_NOERROR);
    CHECK(midiOutShortMsg(two, 0xc0 | ORGAN << 8) == MMSYSERR_NOERROR); /* its channels are its own */
    int from = heard_frames(output);
    Sleep(100);
    midiOutShortMsg(one, 0x90 | 69 << 8 | 100 << 16);
    Sleep(600);
    midiOutShortMsg(one, 0x80 | 69 << 8);
    Sleep(500);
    Heard h = heard_since(output, from);
    double start = 0;
    CHECK(heard_starts(&h, LOUD, &start, 1) == 1);
    CHECK(near_to(heard_pitch(&h, start + 0.1, start + 0.4), 440, 3));
    const double full = heard_level(&h, 0, start + 0.1, start + 0.4);
    CHECK(full > 200);
    CHECK(heard_level(&h, 0, start + 0.95, start + 1.05) < full / 10); /* it ended */
    free(h.data);

    DWORD volume = 0;
    CHECK(midiOutSetVolume(one, 0x4000ffff) == MMSYSERR_NOERROR && midiOutGetVolume(one, &volume) == MMSYSERR_NOERROR && volume == 0x4000ffff);
    from = heard_frames(output);
    midiOutShortMsg(one, 0x90 | 57 << 8 | 100 << 16);
    Sleep(500);
    CHECK(midiOutReset(one) == MMSYSERR_NOERROR);
    Sleep(500);
    h = heard_since(output, from);
    CHECK(heard_starts(&h, LOUD, &start, 1) == 1);
    CHECK(near_to(heard_pitch(&h, start + 0.1, start + 0.35), 220, 2));
    CHECK(near_to(heard_level(&h, 1, start + 0.1, start + 0.35) / heard_level(&h, 0, start + 0.1, start + 0.35), 0.25, 0.08));
    CHECK(heard_level(&h, 0, start + 0.85, start + 0.95) < heard_level(&h, 0, start + 0.1, start + 0.35) / 10); /* a reset ends all notes */
    free(h.data);

    static BYTE master[] = {0xf0, 0x7e, 0x7f, 0x09, 0x01, 0xf7}; /* General MIDI on */
    MIDIHDR header = {.lpData = (LPSTR)master, .dwBufferLength = sizeof master};
    CHECK(midiOutLongMsg(one, &header, sizeof header) == MIDIERR_UNPREPARED);
    CHECK(midiOutPrepareHeader(one, &header, sizeof header) == MMSYSERR_NOERROR);
    CHECK(midiOutLongMsg(one, &header, sizeof header) == MMSYSERR_NOERROR && header.dwFlags & MHDR_DONE);
    CHECK(midiOutUnprepareHeader(one, &header, sizeof header) == MMSYSERR_NOERROR);
    CHECK(midiOutClose(one) == MMSYSERR_NOERROR && midiOutClose(one) == MMSYSERR_INVALHANDLE);
    CHECK(opened == 1 && done == 1 && closed == 1 && last_done == &header);
    CHECK(midiOutClose(two) == MMSYSERR_NOERROR && midiOutShortMsg(two, 0x90) == MMSYSERR_INVALHANDLE);
}

static DWORD song[256];
static DWORD event(DWORD at, DWORD delta, DWORD what)
{
    song[at] = delta, song[at + 1] = 0, song[at + 2] = what;
    return at + 3;
}
static DWORD note(DWORD at, DWORD delta, DWORD key, DWORD lasts, DWORD more)
{
    at = event(at, delta, 0x90 | key << 8 | 110 << 16 | more);
    return event(at, lasts, 0x80 | key << 8);
}

static void test_stream(void)
{
    HMIDISTRM stream = NULL;
    UINT device = MIDI_MAPPER;
    opened = done = closed = 0;
    CHECK(midiStreamOpen(&stream, &device, 1, (DWORD_PTR)hear, 77, CALLBACK_FUNCTION) == MMSYSERR_NOERROR && device == 0);
    MIDIPROPTIMEDIV division = {sizeof division, 0};
    MIDIPROPTEMPO tempo = {sizeof tempo, 250000};
    CHECK(midiStreamProperty(stream, (LPBYTE)&division, MIDIPROP_GET | MIDIPROP_TIMEDIV) == MMSYSERR_NOERROR && division.dwTimeDiv == 96);
    division.dwTimeDiv = 480;
    CHECK(midiStreamProperty(stream, (LPBYTE)&division, MIDIPROP_SET | MIDIPROP_TIMEDIV) == MMSYSERR_NOERROR);
    CHECK(midiStreamProperty(stream, (LPBYTE)&tempo, MIDIPROP_SET | MIDIPROP_TEMPO) == MMSYSERR_NOERROR);

    /* A quarter note is 250 ms: notes at 0 and 250 ms, then half the speed: at 500 and 1000 ms. The second buffer goes on after the first. */
    DWORD at = event(event(0, 0, DRY), 0, 0xc0 | SQUARE << 8), first;
    at = note(at, 0, 69, 240, 0);
    first = at;
    at = note(at, 240, 81, 240, MEVT_F_CALLBACK);
    MIDIHDR one = {.lpData = (LPSTR)song, .dwBufferLength = sizeof song, .dwBytesRecorded = at * 4}, two = {.lpData = (LPSTR)(song + at), .dwBufferLength = 1024 - at * 4};
    const DWORD begin = at;
    at = event(at, 240, (DWORD)MEVT_TEMPO << 24 | 500000);
    at = note(at, 0, 69, 240, 0);
    at = note(at, 240, 57, 240, MEVT_F_CALLBACK);
    two.dwBytesRecorded = (at - begin) * 4;
    CHECK(midiStreamOut(stream, &one, sizeof one) == MIDIERR_UNPREPARED);
    CHECK(midiOutPrepareHeader((HMIDIOUT)stream, &one, sizeof one) == MMSYSERR_NOERROR && midiOutPrepareHeader((HMIDIOUT)stream, &two, sizeof two) == MMSYSERR_NOERROR);
    CHECK(midiStreamOut(stream, &one, sizeof one) == MMSYSERR_NOERROR && midiStreamOut(stream, &two, sizeof two) == MMSYSERR_NOERROR);
    CHECK(midiStreamOut(stream, &one, sizeof one) == MIDIERR_STILLPLAYING);
    int from = heard_frames(output);
    Sleep(200);
    Heard h = heard_since(output, from);
    double starts[8] = {0};
    CHECK(heard_starts(&h, LOUD, starts, 8) == 0 && !done); /* it opens paused */
    free(h.data);
    from = heard_frames(output);
    CHECK(midiStreamRestart(stream) == MMSYSERR_NOERROR);
    for (int i = 0; i < 100 && done < 1; ++i) Sleep(10);
    MMTIME time = {.wType = TIME_TICKS};
    CHECK(midiStreamPosition(stream, &time, sizeof time) == MMSYSERR_NOERROR && time.wType == TIME_TICKS && time.u.ticks >= 710 && time.u.ticks < 960);
    for (int i = 0; i < 300 && done < 2; ++i) Sleep(10);
    CHECK(done == 2 && last_done == &two && one.dwFlags & MHDR_DONE && !(two.dwFlags & MHDR_INQUEUE));
    time.wType = TIME_MS;
    CHECK(midiStreamPosition(stream, &time, sizeof time) == MMSYSERR_NOERROR && time.wType == TIME_MS && near_to(time.u.ms, 1250, 3)); /* the end of the last event */
    Sleep(400);
    h = heard_since(output, from);
    CHECK(heard_starts(&h, LOUD, starts, 8) == 4);
    if (getenv("HEARD")) fprintf(stderr, "starts %f %f %f %f\n", starts[0], starts[1], starts[2], starts[3]);
    CHECK(near_to(starts[1] - starts[0], 0.25, 0.006) && near_to(starts[2] - starts[0], 0.5, 0.006) && near_to(starts[3] - starts[0], 1, 0.006));
    CHECK(near_to(heard_pitch(&h, starts[0] + 0.03, starts[0] + 0.11), 440, 5) && near_to(heard_pitch(&h, starts[1] + 0.03, starts[1] + 0.11), 880, 10));
    CHECK(near_to(heard_pitch(&h, starts[3] + 0.05, starts[3] + 0.2), 220, 3));
    free(h.data);
    CHECK(placed == 2 && places[0] == first * 4 && places[1] == two.dwBytesRecorded - 24);

    /* Stopped in the middle: the buffer comes back, and the position starts anew. */
    CHECK(midiStreamOut(stream, &two, sizeof two) == MMSYSERR_NOERROR);
    Sleep(100);
    CHECK(midiStreamClose(stream) == MIDIERR_STILLPLAYING);
    CHECK(midiStreamStop(stream) == MMSYSERR_NOERROR && two.dwFlags & MHDR_DONE);
    CHECK(midiStreamPosition(stream, &time, sizeof time) == MMSYSERR_NOERROR && time.u.ms == 0);
    CHECK(midiStreamClose(stream) == MMSYSERR_NOERROR && opened == 1 && done == 3 && closed == 1);
}

int main(void)
{
    remove(output);
    SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "SDL_AUDIO_DRIVER", "disk", true);
    SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "SDL_AUDIO_DISK_OUTPUT_FILE", output, true);
    unsetenv("RR95_SOUNDFONT");
    test_notes();
    test_stream();
    if (!failures) remove(output);
    printf(failures ? "midi: %d failures\n" : "midi: ok\n", failures);
    return failures != 0;
}
