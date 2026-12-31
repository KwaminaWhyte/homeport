/* MIDI output (WinMM midiOut and midiStream), played by a synthesizer into the shared output device.
 * Each open device has a synthesizer of its own, so that a program's music and its effects do not share channels.
 * A stream's events are played by the sound itself, to the sample: delta times count in ticks, and a quarter note has
 * MIDIPROP_TIMEDIV of them and lasts MIDIPROP_TEMPO microseconds. A stream is paused when it opens, as Microsoft documents. */
#include "internal.h"
#include "midi_synth.h"

#include <SDL3/SDL.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../window/sound_shared.h"

enum { MIDI_DEVICES = 16, PART = 512, TOKENS = 0x6000, MOST_STREAM_BYTES = 65536 };
#define PLAIN_TEMPO 500000 /* microseconds: 120 quarter notes in a minute */
#define PLAIN_DIVISION 96

typedef void (*KitMidiNotify)(void *user, UINT message, MIDIHDR *header);

typedef struct MidiBuffer {
    MIDIHDR *header;
    uint32_t bytes, at;
    struct MidiBuffer *next;
    uint32_t events[]; /* a copy: the program's memory is not read by the sound thread */
} MidiBuffer;

typedef struct MidiOut {
    uint32_t token; /* 0: free */
    bool stream, paused, waits; /* waits: `left` is the time to the next event */
    MidiSynth *synth;
    SDL_AudioStream *audio;
    DWORD volume;
    UINT type;
    DWORD_PTR callback, instance;
    KitMidiNotify notify;
    void *user;
    MidiBuffer *head, **tail;
    uint32_t division, tempo;
    double left, ticks; /* in ticks */
    uint64_t frames;
} MidiOut;

typedef struct Notice {
    UINT type, message;
    DWORD_PTR callback, instance;
    HMIDIOUT out;
    KitMidiNotify notify;
    void *user;
    MIDIHDR *header;
    struct Notice *next;
} Notice;

static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static MidiOut outs[MIDI_DEVICES];
static uint32_t next_token = TOKENS;
static DWORD device_volume = 0xffffffff;

static pthread_mutex_t notice_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t notice_cond = PTHREAD_COND_INITIALIZER, told_cond = PTHREAD_COND_INITIALIZER;
static Notice *notices, **notices_end = &notices;
static pthread_t notice_thread;
static bool notice_started;
static uint64_t queued, told;

static void *notice_main(void *argument)
{
    for (;;) {
        pthread_mutex_lock(&notice_mutex);
        while (!notices) pthread_cond_wait(&notice_cond, &notice_mutex);
        Notice *n = notices;
        if (!(notices = n->next)) notices_end = &notices;
        pthread_mutex_unlock(&notice_mutex);
        const DWORD_PTR header = (DWORD_PTR)(uintptr_t)n->header;
        if (n->notify) n->notify(n->user, n->message, n->header);
        else if (n->type == CALLBACK_FUNCTION) {
            void (*call)(HMIDIOUT, UINT, DWORD_PTR, DWORD_PTR, DWORD_PTR);
            memcpy(&call, &n->callback, sizeof call);
            call(n->out, n->message, n->instance, header, 0);
        } else if (n->type == CALLBACK_EVENT) SetEvent((HANDLE)(uintptr_t)n->callback);
        else if (n->type == CALLBACK_WINDOW) PostMessageA((HWND)(uintptr_t)n->callback, n->message, (WPARAM)(uintptr_t)n->out, (LPARAM)header);
        else if (n->type == CALLBACK_THREAD) kit_sound_post_thread_message((DWORD)n->callback, n->message, (WPARAM)(uintptr_t)n->out, (LPARAM)header);
        free(n);
        pthread_mutex_lock(&notice_mutex);
        ++told;
        pthread_cond_broadcast(&told_cond);
        pthread_mutex_unlock(&notice_mutex);
    }
    return argument;
}

/* Under the mutex. */
static void tell(MidiOut *d, UINT message, MIDIHDR *header)
{
    if (d->notify && kit_sound_by_clock()) return d->notify(d->user, message, header); /* at once: a thread's time is real */
    if (!d->notify && d->type == CALLBACK_NULL) return;
    Notice *n = malloc(sizeof *n);
    if (!n) return;
    *n = (Notice){d->type, message, d->callback, d->instance, (HMIDIOUT)(uintptr_t)d->token, d->notify, d->user, header, NULL};
    pthread_mutex_lock(&notice_mutex);
    if (!notice_started) notice_started = !pthread_create(&notice_thread, NULL, notice_main, NULL);
    *notices_end = n, notices_end = &n->next;
    ++queued;
    pthread_cond_signal(&notice_cond);
    pthread_mutex_unlock(&notice_mutex);
}

/* A device that is closed calls back no more. Not for ever, in case the program holds a lock that its callback wants. */
static void finish_notices(void)
{
    struct timespec limit;
    clock_gettime(CLOCK_REALTIME, &limit);
    limit.tv_sec += 1;
    pthread_mutex_lock(&notice_mutex);
    const uint64_t last = queued;
    if (notice_started && !pthread_equal(pthread_self(), notice_thread))
        while (told < last && !pthread_cond_timedwait(&told_cond, &notice_mutex, &limit)) {}
    pthread_mutex_unlock(&notice_mutex);
}

/* Under the mutex. */
static MidiOut *of(const void *handle)
{
    for (int i = 0; i < MIDI_DEVICES && handle; ++i) if (outs[i].token && outs[i].token == (uintptr_t)handle) return &outs[i];
    return NULL;
}

/* Under the mutex. */
static void finish_buffer(MidiOut *d)
{
    MidiBuffer *b = d->head;
    if (!(d->head = b->next)) d->tail = &d->head;
    b->header->dwFlags = (b->header->dwFlags & ~(DWORD)MHDR_INQUEUE) | MHDR_DONE;
    tell(d, MOM_DONE, b->header);
    free(b);
}

static double ticks_in_a_frame(const MidiOut *d)
{
    if (!(d->division & 0x8000)) return (double)d->division * 1e6 / ((double)d->tempo * MIDI_RATE);
    const int pictures = 256 - (d->division >> 8 & 255); /* SMPTE time: pictures in a second, ticks in a picture */
    return (pictures == 29 ? 30000.0 / 1001 : pictures) * (d->division & 255) / MIDI_RATE;
}

/* Under the mutex: the one at the head of the queue is due. */
static void play_event(MidiOut *d)
{
    MidiBuffer *b = d->head;
    const uint32_t *event = b->events + b->at / 4, what = event[2], long_bytes = what & MEVT_F_LONG ? what & 0xffffff : 0;
    const uint32_t start = b->at, whole = 12 + (long_bytes + 3) / 4 * 4;
    if (whole > b->bytes - b->at) return (void)(b->at = b->bytes); /* it is cut off */
    b->at += whole;
    if (what & MEVT_F_CALLBACK) b->header->dwOffset = start, tell(d, MOM_POSITIONCB, b->header);
    switch (MEVT_EVENTTYPE(what) & (BYTE)~(MEVT_F_CALLBACK >> 24)) {
    case MEVT_SHORTMSG: rr95_midi_synth_short(d->synth, what & 0xffffff); break;
    case MEVT_LONGMSG: rr95_midi_synth_long(d->synth, (const uint8_t *)(event + 3), long_bytes); break;
    case MEVT_TEMPO: if (what & 0xffffff) d->tempo = what & 0xffffff; break;
    }
}

/* Under the mutex. */
static void mix(MidiOut *d, float *stereo, uint32_t frames)
{
    while (frames) {
        uint32_t part = frames;
        if (d->stream && !d->paused) {
            const double step = ticks_in_a_frame(d);
            while (d->head) {
                if (!d->waits) {
                    if (d->head->bytes - d->head->at < 12) { finish_buffer(d); continue; }
                    d->left += d->head->events[d->head->at / 4], d->waits = true;
                }
                if (d->left >= step / 2) break;
                d->waits = false;
                play_event(d);
                if (ticks_in_a_frame(d) != step) break;
            }
            if (d->head && !d->waits) continue; /* another tempo */
            if (d->head) {
                part = (uint32_t)SDL_clamp(d->left / step + 0.5, 1, frames);
                d->left -= part * step, d->ticks += part * step, d->frames += part;
            }
        }
        rr95_midi_synth_mix(d->synth, stereo, part);
        stereo += part * 2, frames -= part;
    }
}

static void SDLCALL feed(void *user, SDL_AudioStream *audio, int needed, int total)
{
    MidiOut *d = user;
    float stereo[PART * 2];
    (void)total;
    for (int left = needed / (int)(2 * sizeof *stereo); left > 0;) {
        const uint32_t frames = (uint32_t)SDL_min(left, PART);
        memset(stereo, 0, sizeof stereo);
        pthread_mutex_lock(&mutex);
        const DWORD volume = d->volume;
        if (d->token) mix(d, stereo, frames);
        pthread_mutex_unlock(&mutex);
        for (uint32_t i = 0; i < frames * 2; ++i) stereo[i] *= (float)(i & 1 ? volume >> 16 : volume & 0xffff) / 65535.0f;
        if (!SDL_PutAudioStreamData(audio, stereo, (int)(frames * 2 * sizeof *stereo))) return;
        left -= (int)frames;
    }
}

MMRESULT kit_midiOutOpenNotify(LPHMIDIOUT out, UINT device, DWORD_PTR callback, DWORD_PTR instance, DWORD flags, bool stream,
                               KitMidiNotify notify, void *user)
{
    const UINT type = flags & CALLBACK_TYPEMASK;
    if (!out) return MMSYSERR_INVALPARAM;
    if (device != MIDI_MAPPER && device >= midiOutGetNumDevs()) return MMSYSERR_BADDEVICEID;
    if (type != CALLBACK_NULL && !callback) return MMSYSERR_INVALPARAM;
    if (type != CALLBACK_NULL && type != CALLBACK_FUNCTION && type != CALLBACK_EVENT && type != CALLBACK_WINDOW && type != CALLBACK_THREAD)
        return MMSYSERR_INVALFLAG;
    MidiSynth *synth = rr95_midi_synth_open(NULL); /* without one it is silent, as with the volume at 0 */
    const SDL_AudioSpec spec = {SDL_AUDIO_F32, 2, MIDI_RATE};
    SDL_AudioStream *audio = kit_sound_there() ? SDL_CreateAudioStream(&spec, NULL) : NULL;
    pthread_mutex_lock(&mutex);
    MidiOut *d = NULL;
    for (int i = 0; i < MIDI_DEVICES && !d; ++i) if (!outs[i].token) d = &outs[i];
    if (!d) {
        pthread_mutex_unlock(&mutex);
        kit_sound_end(audio);
        rr95_midi_synth_close(synth);
        return MMSYSERR_ALLOCATED;
    }
    *d = (MidiOut){.token = next_token, .stream = stream, .paused = true, .synth = synth, .audio = audio, .volume = device_volume, .type = type,
                   .callback = callback, .instance = instance, .notify = notify, .user = user, .division = PLAIN_DIVISION, .tempo = PLAIN_TEMPO};
    d->tail = &d->head;
    if ((next_token += 4) >= TOKENS + 0x1000) next_token = TOKENS;
    *out = (HMIDIOUT)(uintptr_t)d->token;
    tell(d, MOM_OPEN, NULL);
    pthread_mutex_unlock(&mutex);
    if (audio && SDL_SetAudioStreamGetCallback(audio, feed, d)) kit_sound_play(audio);
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI midiOutOpen(LPHMIDIOUT out, UINT device, DWORD_PTR callback, DWORD_PTR instance, DWORD flags)
{
    return kit_midiOutOpenNotify(out, device, callback, instance, flags, false, NULL, NULL);
}

static MMRESULT close_out(const void *handle, bool stream)
{
    kit_sound_up_to_now();
    pthread_mutex_lock(&mutex);
    MidiOut *d = of(handle);
    const MMRESULT error = !d || (stream && !d->stream) ? MMSYSERR_INVALHANDLE : d->head ? MIDIERR_STILLPLAYING : MMSYSERR_NOERROR;
    SDL_AudioStream *audio = d && !error ? d->audio : NULL;
    if (!error) d->audio = NULL;
    pthread_mutex_unlock(&mutex);
    if (error) return error;
    kit_sound_end(audio); /* waits for `feed`, which takes the mutex */
    pthread_mutex_lock(&mutex);
    rr95_midi_synth_close(d->synth);
    tell(d, MOM_CLOSE, NULL);
    memset(d, 0, sizeof *d);
    pthread_mutex_unlock(&mutex);
    finish_notices();
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI midiOutClose(HMIDIOUT out) { return close_out(out, false); }
MMRESULT WINAPI midiStreamClose(HMIDISTRM stream) { return close_out(stream, true); }

UINT WINAPI midiOutGetNumDevs(void) { return 1; }

MMRESULT WINAPI midiOutGetDevCapsA(UINT_PTR device, LPMIDIOUTCAPSA caps, UINT size)
{
    if (!caps || !size) return MMSYSERR_INVALPARAM;
    pthread_mutex_lock(&mutex);
    const bool known = device == 0 || device == (UINT_PTR)-1 || device == MIDI_MAPPER || of((const void *)device);
    pthread_mutex_unlock(&mutex);
    if (!known) return MMSYSERR_BADDEVICEID;
    MIDIOUTCAPSA own = {.szPname = "rr95 General MIDI", .wTechnology = MOD_SWSYNTH, .wVoices = 32, .wNotes = 32, .wChannelMask = 0xffff,
                        .dwSupport = MIDICAPS_VOLUME | MIDICAPS_LRVOLUME | MIDICAPS_STREAM};
    memcpy(caps, &own, SDL_min(size, sizeof own));
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI midiOutShortMsg(HMIDIOUT out, DWORD message)
{
    kit_sound_up_to_now();
    pthread_mutex_lock(&mutex);
    MidiOut *d = of(out);
    if (d) rr95_midi_synth_short(d->synth, message);
    pthread_mutex_unlock(&mutex);
    return d ? MMSYSERR_NOERROR : MMSYSERR_INVALHANDLE;
}

MMRESULT WINAPI midiOutLongMsg(HMIDIOUT out, LPMIDIHDR header, UINT size)
{
    if (!header || !header->lpData || size < offsetof(MIDIHDR, dwOffset)) return MMSYSERR_INVALPARAM;
    if (!(header->dwFlags & MHDR_PREPARED)) return MIDIERR_UNPREPARED;
    kit_sound_up_to_now();
    pthread_mutex_lock(&mutex);
    MidiOut *d = of(out);
    if (d) {
        rr95_midi_synth_long(d->synth, (const uint8_t *)header->lpData, header->dwBufferLength);
        header->dwFlags |= MHDR_DONE;
        tell(d, MOM_DONE, header);
    }
    pthread_mutex_unlock(&mutex);
    return d ? MMSYSERR_NOERROR : MMSYSERR_INVALHANDLE;
}

/* Under the mutex: all notes off, and the buffers back to the program. */
static void silence(MidiOut *d)
{
    while (d->head) finish_buffer(d);
    d->waits = false, d->left = 0;
    rr95_midi_synth_notes_off(d->synth);
}

MMRESULT WINAPI midiOutReset(HMIDIOUT out)
{
    kit_sound_up_to_now();
    pthread_mutex_lock(&mutex);
    MidiOut *d = of(out);
    if (d) silence(d);
    pthread_mutex_unlock(&mutex);
    return d ? MMSYSERR_NOERROR : MMSYSERR_INVALHANDLE;
}

MMRESULT WINAPI midiOutPrepareHeader(HMIDIOUT out, LPMIDIHDR header, UINT size)
{
    (void)out;
    if (!header || size < offsetof(MIDIHDR, dwOffset) || header->dwBufferLength > MOST_STREAM_BYTES) return MMSYSERR_INVALPARAM;
    header->dwFlags |= MHDR_PREPARED;
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI midiOutUnprepareHeader(HMIDIOUT out, LPMIDIHDR header, UINT size)
{
    (void)out;
    if (!header || size < offsetof(MIDIHDR, dwOffset)) return MMSYSERR_INVALPARAM;
    if (header->dwFlags & MHDR_INQUEUE) return MIDIERR_STILLPLAYING;
    header->dwFlags &= ~(DWORD)MHDR_PREPARED;
    return MMSYSERR_NOERROR;
}

/* These two take an open device or the number of one. */
MMRESULT WINAPI midiOutGetVolume(HMIDIOUT out, LPDWORD volume)
{
    if (!volume) return MMSYSERR_INVALPARAM;
    pthread_mutex_lock(&mutex);
    const MidiOut *d = of(out);
    *volume = d ? d->volume : device_volume;
    pthread_mutex_unlock(&mutex);
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI midiOutSetVolume(HMIDIOUT out, DWORD volume)
{
    kit_sound_up_to_now();
    pthread_mutex_lock(&mutex);
    MidiOut *d = of(out);
    if (d) d->volume = volume;
    else {
        device_volume = volume;
        for (int i = 0; i < MIDI_DEVICES; ++i) outs[i].volume = volume;
    }
    pthread_mutex_unlock(&mutex);
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI midiOutGetErrorTextA(MMRESULT error, LPSTR text, UINT size)
{
    if (!text || !size) return MMSYSERR_INVALPARAM;
    snprintf(text, size, "MIDI error %u", error);
    return MMSYSERR_NOERROR;
}

/* -- Streams -- */

MMRESULT WINAPI midiStreamOpen(LPHMIDISTRM stream, LPUINT device, DWORD count, DWORD_PTR callback, DWORD_PTR instance, DWORD flags)
{
    if (!stream || !device || count != 1) return MMSYSERR_INVALPARAM;
    const MMRESULT error = kit_midiOutOpenNotify((LPHMIDIOUT)stream, *device, callback, instance, flags, true, NULL, NULL);
    if (!error && *device == MIDI_MAPPER) *device = 0;
    return error;
}

MMRESULT WINAPI midiStreamOut(HMIDISTRM stream, LPMIDIHDR header, UINT size)
{
    if (!header || !header->lpData || size < sizeof *header) return MMSYSERR_INVALPARAM;
    if (header->dwBytesRecorded > header->dwBufferLength || header->dwBytesRecorded > MOST_STREAM_BYTES || header->dwBytesRecorded & 3) return MMSYSERR_INVALPARAM;
    if (!(header->dwFlags & MHDR_PREPARED)) return MIDIERR_UNPREPARED;
    if (header->dwFlags & MHDR_INQUEUE) return MIDIERR_STILLPLAYING;
    MidiBuffer *b = malloc(sizeof *b + header->dwBytesRecorded);
    if (!b) return MMSYSERR_NOMEM;
    *b = (MidiBuffer){.header = header, .bytes = header->dwBytesRecorded};
    memcpy(b->events, header->lpData, b->bytes);
    kit_sound_up_to_now();
    pthread_mutex_lock(&mutex);
    MidiOut *d = of(stream);
    if (!d || !d->stream) {
        pthread_mutex_unlock(&mutex);
        free(b);
        return MMSYSERR_INVALHANDLE;
    }
    header->dwFlags = (header->dwFlags & ~(DWORD)MHDR_DONE) | MHDR_INQUEUE | MHDR_ISSTRM;
    *d->tail = b, d->tail = &b->next;
    pthread_mutex_unlock(&mutex);
    return MMSYSERR_NOERROR;
}

/* The notes that sound end at a pause as well: nothing would end them until the music goes on. */
static MMRESULT set_running(HMIDISTRM stream, bool runs, bool stops)
{
    kit_sound_up_to_now();
    pthread_mutex_lock(&mutex);
    MidiOut *d = of(stream);
    if (d && !d->stream) d = NULL;
    if (d) {
        d->paused = !runs;
        if (stops) silence(d), d->ticks = 0, d->frames = 0;
        else if (!runs) rr95_midi_synth_notes_off(d->synth);
    }
    pthread_mutex_unlock(&mutex);
    return d ? MMSYSERR_NOERROR : MMSYSERR_INVALHANDLE;
}

MMRESULT WINAPI midiStreamPause(HMIDISTRM stream) { return set_running(stream, false, false); }
MMRESULT WINAPI midiStreamRestart(HMIDISTRM stream) { return set_running(stream, true, false); }
MMRESULT WINAPI midiStreamStop(HMIDISTRM stream) { return set_running(stream, false, true); }

MMRESULT WINAPI midiStreamPosition(HMIDISTRM stream, LPMMTIME time, UINT size)
{
    if (!time || size < sizeof *time) return MMSYSERR_INVALPARAM;
    kit_sound_up_to_now();
    pthread_mutex_lock(&mutex);
    const MidiOut *d = of(stream);
    if (d && d->stream) {
        if (time->wType == TIME_TICKS) time->u.ticks = (DWORD)d->ticks;
        else if (time->wType == TIME_SAMPLES) time->u.sample = (DWORD)d->frames;
        else if (time->wType == TIME_MIDI && !(d->division & 0x8000)) time->u.midi.songptrpos = (DWORD)(d->ticks * 4 / d->division);
        else time->wType = TIME_MS, time->u.ms = (DWORD)(d->frames * 1000 / MIDI_RATE);
    } else d = NULL;
    pthread_mutex_unlock(&mutex);
    return d ? MMSYSERR_NOERROR : MMSYSERR_INVALHANDLE;
}

MMRESULT WINAPI midiStreamProperty(HMIDISTRM stream, LPBYTE data, DWORD property)
{
    MIDIPROPTEMPO value; /* the one for the division looks the same */
    const DWORD which = property & ~(MIDIPROP_SET | MIDIPROP_GET);
    if (!data || !(property & MIDIPROP_SET) == !(property & MIDIPROP_GET) || (which != MIDIPROP_TIMEDIV && which != MIDIPROP_TEMPO)) return MMSYSERR_INVALPARAM;
    memcpy(&value, data, sizeof value);
    if (value.cbStruct < sizeof value) return MMSYSERR_INVALPARAM;
    kit_sound_up_to_now();
    pthread_mutex_lock(&mutex);
    MidiOut *d = of(stream);
    MMRESULT error = d && d->stream ? MMSYSERR_NOERROR : MMSYSERR_INVALHANDLE;
    if (!error) {
        uint32_t *held = which == MIDIPROP_TIMEDIV ? &d->division : &d->tempo;
        if (property & MIDIPROP_GET) value.dwTempo = *held;
        else if (!value.dwTempo || (which == MIDIPROP_TIMEDIV && (!d->paused || !(value.dwTempo & 0x7fff)))) error = MMSYSERR_INVALPARAM; /* the division only while stopped */
        else *held = value.dwTempo;
    }
    pthread_mutex_unlock(&mutex);
    if (!error) memcpy(data, &value, sizeof value);
    return error;
}
