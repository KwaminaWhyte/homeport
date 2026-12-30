/* Waveform audio output (WinMM waveOut).
 * waveOut plays queued WAVEHDR buffers through an SDL audio stream on the shared kit output device.
 * Buffers are copied when written, so the application may reuse its memory once WHDR_DONE is set.
 * Loops follow Microsoft's WAVEHDR/WAVEHDR documentation: WHDR_BEGINLOOP and WHDR_ENDLOOP may mark
 * several queued buffers, dwLoops in the first buffer is the number of times the loop plays, and
 * looped buffers are returned to the application only after the last iteration.
 * Completions are reported from a small notification thread, as Windows reports them from a system thread. */
#include "internal.h"

#include <SDL3/SDL.h>
#include <mmsystem.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "../../window/sound_shared.h"
#include "wave_common.h"

enum { WAVE_DEVICES = 16 };

typedef struct WaveBuffer {
    WAVEHDR *header;
    uint8_t *data;
    uint32_t bytes;
    uint32_t offset;
    uint32_t loops;
    struct WaveBuffer *next;
} WaveBuffer;

typedef void (*KitWaveNotify)(void *user, UINT message, WAVEHDR *header, DWORD flags);
typedef void (*WaveOutProc)(HWAVEOUT hwo, UINT message, DWORD_PTR instance, DWORD_PTR first, DWORD_PTR second);

typedef struct WaveDevice {
    bool used, open;
    bool closing, clearing, paused;
    uint32_t token;
    uint32_t rate, block, bytes_per_sec;
    uint16_t channels, bits;
    bool packed24, is_float;
    uint64_t position;
    SDL_AudioStream *stream;
    WaveBuffer *head, *tail;
    WaveBuffer *loop_start, *loop_end;
    uint32_t loop_left;
    bool loop_infinite;
    UINT cb_type;
    DWORD_PTR cb_value;
    DWORD_PTR instance;
    KitWaveNotify notify;
    void *notify_user;
} WaveDevice;

typedef struct WaveNotice {
    HWAVEOUT hwo;
    UINT message;
    UINT cb_type;
    DWORD_PTR cb_value;
    DWORD_PTR instance;
    KitWaveNotify notify;
    void *notify_user;
    WAVEHDR *header;
    DWORD flags;
    struct WaveNotice *next;
} WaveNotice;

static pthread_mutex_t wave_mutex = PTHREAD_MUTEX_INITIALIZER;
static WaveDevice devices[WAVE_DEVICES];
static uintptr_t next_token = 0x5000;
static DWORD wave_volume = 0xffffffffu;

static pthread_mutex_t notice_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t notice_cond = PTHREAD_COND_INITIALIZER;
static WaveNotice *notice_head, *notice_tail;
static pthread_t notice_thread;
static bool notice_started;
static pthread_cond_t told_cond = PTHREAD_COND_INITIALIZER;
static uint64_t notices_queued, notices_told;

static void *notice_main(void *argument)
{
    (void)argument;
    for (;;) {
        pthread_mutex_lock(&notice_mutex);
        while (!notice_head) pthread_cond_wait(&notice_cond, &notice_mutex);
        WaveNotice *n = notice_head;
        notice_head = n->next;
        if (!notice_head) notice_tail = NULL;
        pthread_mutex_unlock(&notice_mutex);
        WPARAM handle = (WPARAM)(uintptr_t)n->hwo;
        LPARAM header = (LPARAM)(uintptr_t)n->header;
        if (n->notify) {
            n->notify(n->notify_user, n->message, n->header, n->flags);
        } else if (n->cb_type == CALLBACK_FUNCTION) {
            _Static_assert(sizeof(WaveOutProc) == sizeof(DWORD_PTR), "callback pointer and DWORD_PTR differ");
            WaveOutProc fn = NULL;
            memcpy(&fn, &n->cb_value, sizeof fn);
            if (fn) fn(n->hwo, n->message, n->instance, (DWORD_PTR)(uintptr_t)n->header, 0);
        } else if (n->cb_type == CALLBACK_EVENT) {
            if (n->cb_value) SetEvent((HANDLE)(uintptr_t)n->cb_value);
        } else if (n->cb_type == CALLBACK_WINDOW) {
            if (n->cb_value) PostMessageA((HWND)(uintptr_t)n->cb_value, n->message, handle, header);
        } else if (n->cb_type == CALLBACK_THREAD) {
            if (n->cb_value) kit_sound_post_thread_message((DWORD)n->cb_value, n->message, handle, header);
        }
        free(n);
        pthread_mutex_lock(&notice_mutex);
        ++notices_told;
        pthread_cond_broadcast(&told_cond);
        pthread_mutex_unlock(&notice_mutex);
    }
    return NULL;
}

/* Until the program has heard all that was queued so far. A device that is closed calls back no more: programs free what their
 * callback uses right after closing. Not in the callback itself, and not for ever, in case the program holds a lock that it wants. */
static void finish_notices(void)
{
    struct timespec limit;
    clock_gettime(CLOCK_REALTIME, &limit);
    limit.tv_sec += 1;
    pthread_mutex_lock(&notice_mutex);
    const uint64_t last = notices_queued;
    if (notice_started && !pthread_equal(pthread_self(), notice_thread))
        while (notices_told < last && !pthread_cond_timedwait(&told_cond, &notice_mutex, &limit)) {}
    pthread_mutex_unlock(&notice_mutex);
}

/* Under wave_mutex. */
static void queue_notice_locked(WaveDevice *d, UINT message, WAVEHDR *header, DWORD flags)
{
    if (d->notify && kit_sound_by_clock()) return d->notify(d->notify_user, message, header, flags); /* at once: a thread's time is real */
    WaveNotice *n = calloc(1, sizeof *n);
    if (!n) return;
    n->hwo = (HWAVEOUT)(uintptr_t)d->token;
    n->message = message;
    n->cb_type = d->cb_type;
    n->cb_value = d->cb_value;
    n->instance = d->instance;
    n->notify = d->notify;
    n->notify_user = d->notify_user;
    n->header = header;
    n->flags = flags;
    pthread_mutex_lock(&notice_mutex);
    if (!notice_started && pthread_create(&notice_thread, NULL, notice_main, NULL) == 0) notice_started = true;
    if (notice_tail) notice_tail->next = n;
    else notice_head = n;
    notice_tail = n;
    ++notices_queued;
    pthread_cond_signal(&notice_cond);
    pthread_mutex_unlock(&notice_mutex);
}

static WaveDevice *device_locked(HWAVEOUT handle)
{
    uintptr_t token = (uintptr_t)handle;
    if (!token) return NULL;
    for (int i = 0; i < WAVE_DEVICES; ++i) {
        if (devices[i].open && (uintptr_t)devices[i].token == token) return &devices[i];
    }
    return NULL;
}

static float volume_gain(DWORD volume)
{
    float left = (float)(volume & 0xffffu) / 65535.0f;
    float right = (float)((volume >> 16) & 0xffffu) / 65535.0f;
    return (left + right) * 0.5f;
}

static bool volume_target_locked(HWAVEOUT handle)
{
    if (device_locked(handle)) return true;
    uintptr_t v = (uintptr_t)handle;
    return v == 0 || v == 0xffffffffu || v == UINTPTR_MAX || v == (UINT_PTR)(UINT)-1;
}

/* Under wave_mutex. */
static void finish_buffer_locked(WaveDevice *d, WaveBuffer *b)
{
    b->header->dwFlags &= ~(DWORD)WHDR_INQUEUE;
    b->header->dwFlags |= WHDR_DONE;
    queue_notice_locked(d, WOM_DONE, b->header, b->header->dwFlags);
    free(b->data);
    free(b);
}

static void SDLCALL wave_feed(void *user, SDL_AudioStream *stream, int additional, int total)
{
    (void)total;
    WaveDevice *d = user;
    uint8_t chunk[8192], converted[16384];
    int left = additional;
    if (left <= 0) return;
    pthread_mutex_lock(&wave_mutex);
    while (left > 0) {
        if (!d->open || d->closing || d->clearing || d->paused) break;
        WaveBuffer *b = d->head;
        if (!b) break;
        if (!d->loop_start && b->offset == 0 && (b->header->dwFlags & WHDR_BEGINLOOP)) {
            WaveBuffer *end = NULL;
            for (WaveBuffer *q = b; q; q = q->next) {
                if (q->header->dwFlags & WHDR_ENDLOOP) {
                    end = q;
                    break;
                }
            }
            if (end) {
                d->loop_start = b;
                d->loop_end = end;
                d->loop_infinite = b->loops == 0xffffffffu;
                d->loop_left = d->loop_infinite ? 0xffffffffu : (b->loops ? b->loops : 1);
            }
        }
        uint32_t remaining = b->bytes - b->offset;
        if (!remaining) break;
        if (d->packed24) {
            uint32_t frame = d->block ? d->block : (uint32_t)d->channels * 3;
            int room_frames = (int)(sizeof converted / ((size_t)d->channels * 4));
            int max_frames = left / ((int)d->channels * 4);
            uint32_t avail_frames = remaining / frame;
            int frames = max_frames < room_frames ? max_frames : room_frames;
            if ((uint32_t)frames > avail_frames) frames = (int)avail_frames;
            if (frames <= 0) {
                if (avail_frames == 0 && remaining < frame) {
                    b->offset = b->bytes; /* a partial final frame cannot be converted */
                } else break;
            } else {
                int in_bytes = frames * (int)frame;
                int out_bytes = kit_wave_pcm24_to_s32(b->data + b->offset, in_bytes, converted, (int)sizeof converted);
                b->offset += (uint32_t)in_bytes;
                d->position += (uint64_t)in_bytes;
                left -= out_bytes;
                if (!SDL_PutAudioStreamData(stream, converted, out_bytes)) {
                    /* Still finish the buffer if the data was accounted for; the stream is gone. */
                }
            }
        } else {
            int take = left < (int)sizeof chunk ? left : (int)sizeof chunk;
            if ((uint32_t)take > remaining) take = (int)remaining;
            if (take <= 0) break;
            memcpy(chunk, b->data + b->offset, (size_t)take);
            b->offset += (uint32_t)take;
            d->position += (uint64_t)take;
            left -= take;
            if (!SDL_PutAudioStreamData(stream, chunk, take)) break;
        }
        if (b->offset >= b->bytes) {
            if (d->loop_start) {
                if (b == d->loop_end) {
                    bool again = d->loop_infinite || d->loop_left > 1;
                    if (again) {
                        if (!d->loop_infinite) --d->loop_left;
                        for (WaveBuffer *q = d->loop_start;; q = q->next) {
                            q->offset = 0;
                            if (q == d->loop_end) break;
                        }
                        d->head = d->loop_start;
                    } else {
                        WaveBuffer *q = d->loop_start;
                        WaveBuffer *after = d->loop_end->next;
                        while (q) {
                            WaveBuffer *next = q->next;
                            bool last = q == d->loop_end;
                            finish_buffer_locked(d, q);
                            if (last) break;
                            q = next;
                        }
                        d->head = after;
                        if (!after) d->tail = NULL;
                        d->loop_start = d->loop_end = NULL;
                    }
                } else {
                    d->head = b->next;
                    if (!d->head) d->tail = NULL;
                }
            } else {
                d->head = b->next;
                if (!d->head) d->tail = NULL;
                finish_buffer_locked(d, b);
            }
        }
    }
    pthread_mutex_unlock(&wave_mutex);
}

static MMRESULT wave_open_common(LPHWAVEOUT out, UINT device, LPCWAVEFORMATEX format, DWORD_PTR callback,
                                 DWORD_PTR instance, DWORD flags, KitWaveNotify notify, void *notify_user)
{
    const DWORD known = CALLBACK_TYPEMASK | WAVE_FORMAT_QUERY | WAVE_ALLOWSYNC | WAVE_MAPPED | WAVE_FORMAT_DIRECT |
                        WAVE_MAPPED_DEFAULT_COMMUNICATION_DEVICE;
    if (out) *out = NULL;
    if (flags & ~known) return MMSYSERR_INVALFLAG;
    UINT type = flags & CALLBACK_TYPEMASK;
    if (type != CALLBACK_NULL && type != CALLBACK_FUNCTION && type != CALLBACK_EVENT &&
        type != CALLBACK_WINDOW && type != CALLBACK_THREAD) return MMSYSERR_NOTSUPPORTED;
    if (!(flags & WAVE_FORMAT_QUERY) && !out) return MMSYSERR_INVALPARAM;
    if (device != WAVE_MAPPER && device != 0) return MMSYSERR_BADDEVICEID;
    if (!format) return MMSYSERR_INVALPARAM;
    KitWaveFormat parsed;
    memset(&parsed, 0, sizeof parsed);
    if (!kit_wave_parse_format(format, &parsed)) return WAVERR_BADFORMAT;
    if (flags & WAVE_FORMAT_QUERY) return MMSYSERR_NOERROR;
    if (type != CALLBACK_NULL && !callback) return MMSYSERR_INVALPARAM;

    if (!kit_sound_there()) return MMSYSERR_NODRIVER;
    SDL_AudioSpec spec = {.format = kit_wave_sdl_format(&parsed), .channels = (int)parsed.channels,
                          .freq = (int)parsed.rate};
    SDL_AudioStream *stream = SDL_CreateAudioStream(&spec, NULL);
    if (!stream) return MMSYSERR_NOMEM;

    pthread_mutex_lock(&wave_mutex);
    WaveDevice *d = NULL;
    for (int i = 0; i < WAVE_DEVICES && !d; ++i) {
        if (!devices[i].used) d = &devices[i];
    }
    if (!d) {
        pthread_mutex_unlock(&wave_mutex);
        kit_sound_end(stream);
        return MMSYSERR_ALLOCATED;
    }
    memset(d, 0, sizeof *d);
    d->used = true;
    d->open = false;
    d->closing = true;
    d->token = (uint32_t)next_token;
    next_token += 4;
    if (next_token < 0x5000 || next_token > 0x7fffffffu) next_token = 0x5000;
    d->channels = parsed.channels;
    d->bits = parsed.bits;
    d->rate = parsed.rate;
    d->block = parsed.block;
    d->bytes_per_sec = parsed.bytes_per_sec;
    d->packed24 = parsed.packed24;
    d->is_float = parsed.is_float;
    d->stream = stream;
    d->cb_type = type;
    d->cb_value = callback;
    d->instance = instance;
    d->notify = notify;
    d->notify_user = notify_user;
    float gain = volume_gain(wave_volume);
    pthread_mutex_unlock(&wave_mutex);

    bool ready = SDL_SetAudioStreamGetCallback(stream, wave_feed, d);
    if (ready) SDL_SetAudioStreamGain(stream, gain);
    ready = ready && kit_sound_play(stream);
    if (!ready) {
        kit_sound_end(stream);
        pthread_mutex_lock(&wave_mutex);
        d->used = false;
        d->stream = NULL;
        d->closing = false;
        pthread_mutex_unlock(&wave_mutex);
        return MMSYSERR_NODRIVER;
    }
    pthread_mutex_lock(&wave_mutex);
    d->open = true;
    d->closing = false;
    queue_notice_locked(d, WOM_OPEN, NULL, 0);
    *out = (HWAVEOUT)(uintptr_t)d->token;
    pthread_mutex_unlock(&wave_mutex);
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI waveOutOpen(LPHWAVEOUT out, UINT device, LPCWAVEFORMATEX format, DWORD_PTR callback,
                            DWORD_PTR instance, DWORD flags)
{
    return wave_open_common(out, device, format, callback, instance, flags, NULL, NULL);
}

MMRESULT kit_waveOutOpenNotify(LPHWAVEOUT out, UINT device, LPCWAVEFORMATEX format, DWORD_PTR callback,
                               DWORD_PTR instance, DWORD flags, KitWaveNotify notify, void *user)
{
    return wave_open_common(out, device, format, callback, instance, flags, notify, user);
}

UINT WINAPI waveOutGetNumDevs(void)
{
    return 1;
}

static bool caps_device_valid_locked(UINT_PTR device)
{
    if (device == 0) return true;
    if (device == (UINT_PTR)(UINT)-1 || device == (UINT_PTR)(UINT32_MAX) || device == (UINT_PTR)(int)-1) return true;
    return device_locked((HWAVEOUT)device) != NULL;
}

MMRESULT WINAPI waveOutGetDevCapsA(UINT_PTR device, LPWAVEOUTCAPSA caps, UINT size)
{
    if (!caps && size) return MMSYSERR_INVALPARAM;
    pthread_mutex_lock(&wave_mutex);
    bool valid = caps_device_valid_locked(device);
    pthread_mutex_unlock(&wave_mutex);
    if (!valid) return MMSYSERR_BADDEVICEID;
    if (!size) return MMSYSERR_NOERROR;
    WAVEOUTCAPSA full;
    memset(&full, 0, sizeof full);
    full.wMid = 1;
    full.wPid = 1;
    full.vDriverVersion = 0x0100;
    strncpy(full.szPname, "rr95 Wave Output", sizeof full.szPname - 1);
    full.dwFormats = kit_wave_formats();
    full.wChannels = 2;
    full.dwSupport = WAVECAPS_VOLUME | WAVECAPS_LRVOLUME;
    UINT copy = size < sizeof full ? size : sizeof full;
    memcpy(caps, &full, copy);
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI waveOutGetDevCapsW(UINT_PTR device, LPWAVEOUTCAPSW caps, UINT size)
{
    if (!caps && size) return MMSYSERR_INVALPARAM;
    pthread_mutex_lock(&wave_mutex);
    bool valid = caps_device_valid_locked(device);
    pthread_mutex_unlock(&wave_mutex);
    if (!valid) return MMSYSERR_BADDEVICEID;
    if (!size) return MMSYSERR_NOERROR;
    WAVEOUTCAPSW full;
    memset(&full, 0, sizeof full);
    full.wMid = 1;
    full.wPid = 1;
    full.vDriverVersion = 0x0100;
    const char *name = "rr95 Wave Output";
    for (size_t i = 0; i + 1 < sizeof full.szPname / sizeof full.szPname[0] && name[i]; ++i) full.szPname[i] = (WCHAR)(unsigned char)name[i];
    full.dwFormats = kit_wave_formats();
    full.wChannels = 2;
    full.dwSupport = WAVECAPS_VOLUME | WAVECAPS_LRVOLUME;
    UINT copy = size < sizeof full ? size : sizeof full;
    memcpy(caps, &full, copy);
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI waveOutPrepareHeader(HWAVEOUT out, LPWAVEHDR header, UINT size)
{
    pthread_mutex_lock(&wave_mutex);
    WaveDevice *d = device_locked(out);
    if (!d) {
        pthread_mutex_unlock(&wave_mutex);
        return MMSYSERR_INVALHANDLE;
    }
    if (!header || size != sizeof *header) {
        pthread_mutex_unlock(&wave_mutex);
        return MMSYSERR_INVALPARAM;
    }
    if (!(header->dwFlags & WHDR_PREPARED)) header->dwFlags |= WHDR_PREPARED;
    pthread_mutex_unlock(&wave_mutex);
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI waveOutUnprepareHeader(HWAVEOUT out, LPWAVEHDR header, UINT size)
{
    pthread_mutex_lock(&wave_mutex);
    WaveDevice *d = device_locked(out);
    if (!d) {
        pthread_mutex_unlock(&wave_mutex);
        return MMSYSERR_INVALHANDLE;
    }
    if (!header || size != sizeof *header) {
        pthread_mutex_unlock(&wave_mutex);
        return MMSYSERR_INVALPARAM;
    }
    if (header->dwFlags & WHDR_INQUEUE) {
        pthread_mutex_unlock(&wave_mutex);
        return WAVERR_STILLPLAYING;
    }
    if (header->dwFlags & WHDR_PREPARED) header->dwFlags &= ~(DWORD)WHDR_PREPARED;
    pthread_mutex_unlock(&wave_mutex);
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI waveOutWrite(HWAVEOUT out, LPWAVEHDR header, UINT size)
{
    kit_sound_up_to_now();
    pthread_mutex_lock(&wave_mutex);
    WaveDevice *d = device_locked(out);
    if (!d) {
        pthread_mutex_unlock(&wave_mutex);
        return MMSYSERR_INVALHANDLE;
    }
    if (!header || size != sizeof *header) {
        pthread_mutex_unlock(&wave_mutex);
        return MMSYSERR_INVALPARAM;
    }
    if (!(header->dwFlags & WHDR_PREPARED)) {
        pthread_mutex_unlock(&wave_mutex);
        return WAVERR_UNPREPARED;
    }
    if (header->dwFlags & WHDR_INQUEUE) {
        pthread_mutex_unlock(&wave_mutex);
        return MMSYSERR_INVALPARAM;
    }
    for (WaveBuffer *queued = d->head; queued; queued = queued->next) {
        if (queued->header == header) {
            pthread_mutex_unlock(&wave_mutex);
            return MMSYSERR_INVALPARAM;
        }
    }
    if (header->dwBufferLength && !header->lpData) {
        pthread_mutex_unlock(&wave_mutex);
        return MMSYSERR_INVALPARAM;
    }
    WaveBuffer *buffer = NULL;
    if (header->dwBufferLength) {
        buffer = calloc(1, sizeof *buffer);
        if (!buffer) {
            pthread_mutex_unlock(&wave_mutex);
            return MMSYSERR_NOMEM;
        }
        buffer->data = malloc(header->dwBufferLength);
        if (!buffer->data) {
            free(buffer);
            pthread_mutex_unlock(&wave_mutex);
            return MMSYSERR_NOMEM;
        }
        memcpy(buffer->data, header->lpData, header->dwBufferLength);
        buffer->bytes = header->dwBufferLength;
        buffer->header = header;
        buffer->loops = header->dwLoops;
    }
    header->dwFlags &= ~(DWORD)WHDR_DONE;
    header->dwFlags |= WHDR_INQUEUE;
    if (!header->dwBufferLength) {
        header->dwFlags &= ~(DWORD)WHDR_INQUEUE;
        header->dwFlags |= WHDR_DONE;
        queue_notice_locked(d, WOM_DONE, header, header->dwFlags);
    } else {
        if (d->tail) d->tail->next = buffer;
        else d->head = buffer;
        d->tail = buffer;
    }
    pthread_mutex_unlock(&wave_mutex);
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI waveOutReset(HWAVEOUT out)
{
    kit_sound_up_to_now();
    pthread_mutex_lock(&wave_mutex);
    WaveDevice *d = device_locked(out);
    if (!d) {
        pthread_mutex_unlock(&wave_mutex);
        return MMSYSERR_INVALHANDLE;
    }
    d->paused = false;
    d->position = 0;
    d->clearing = true;
    d->loop_start = d->loop_end = NULL;
    d->loop_infinite = false;
    WaveBuffer *list = d->head;
    d->head = d->tail = NULL;
    SDL_AudioStream *stream = d->stream;
    while (list) {
        WaveBuffer *next = list->next;
        list->header->dwFlags &= ~(DWORD)WHDR_INQUEUE;
        list->header->dwFlags |= WHDR_DONE;
        queue_notice_locked(d, WOM_DONE, list->header, list->header->dwFlags);
        free(list->data);
        free(list);
        list = next;
    }
    pthread_mutex_unlock(&wave_mutex);
    if (stream) SDL_ClearAudioStream(stream);
    pthread_mutex_lock(&wave_mutex);
    d->clearing = false;
    pthread_mutex_unlock(&wave_mutex);
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI waveOutPause(HWAVEOUT out)
{
    kit_sound_up_to_now();
    pthread_mutex_lock(&wave_mutex);
    WaveDevice *d = device_locked(out);
    if (!d) {
        pthread_mutex_unlock(&wave_mutex);
        return MMSYSERR_INVALHANDLE;
    }
    d->paused = true;
    pthread_mutex_unlock(&wave_mutex);
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI waveOutRestart(HWAVEOUT out)
{
    kit_sound_up_to_now();
    pthread_mutex_lock(&wave_mutex);
    WaveDevice *d = device_locked(out);
    if (!d) {
        pthread_mutex_unlock(&wave_mutex);
        return MMSYSERR_INVALHANDLE;
    }
    d->paused = false;
    pthread_mutex_unlock(&wave_mutex);
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI waveOutBreakLoop(HWAVEOUT out)
{
    pthread_mutex_lock(&wave_mutex);
    WaveDevice *d = device_locked(out);
    if (!d) {
        pthread_mutex_unlock(&wave_mutex);
        return MMSYSERR_INVALHANDLE;
    }
    /* Blocks making up the loop play to the end before the loop stops. */
    if (d->loop_start) {
        d->loop_infinite = false;
        d->loop_left = 1;
    }
    for (WaveBuffer *q = d->head; q; q = q->next) {
        if (q->header->dwFlags & WHDR_BEGINLOOP) q->loops = 1;
    }
    pthread_mutex_unlock(&wave_mutex);
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI waveOutGetPosition(HWAVEOUT out, LPMMTIME time, UINT size)
{
    kit_sound_up_to_now();
    pthread_mutex_lock(&wave_mutex);
    WaveDevice *d = device_locked(out);
    if (!d) {
        pthread_mutex_unlock(&wave_mutex);
        return MMSYSERR_INVALHANDLE;
    }
    if (!time || size != sizeof *time) {
        pthread_mutex_unlock(&wave_mutex);
        return MMSYSERR_INVALPARAM;
    }
    uint64_t bytes = d->position;
    uint32_t block = d->block;
    uint32_t bytes_per_sec = d->bytes_per_sec;
    pthread_mutex_unlock(&wave_mutex);
    switch (time->wType) {
    case TIME_BYTES:
        time->u.cb = (DWORD)bytes;
        return MMSYSERR_NOERROR;
    case TIME_SAMPLES:
        time->u.sample = block ? (DWORD)(bytes / block) : 0;
        return MMSYSERR_NOERROR;
    case TIME_MS:
        time->u.ms = bytes_per_sec ? (DWORD)((bytes * 1000u) / bytes_per_sec) : 0;
        return MMSYSERR_NOERROR;
    case TIME_SMPTE: {
        uint32_t ms = bytes_per_sec ? (DWORD)((bytes * 1000u) / bytes_per_sec) : 0;
        uint32_t fps = 30;
        time->u.smpte.hour = (BYTE)(ms / 3600000u);
        ms %= 3600000u;
        time->u.smpte.min = (BYTE)(ms / 60000u);
        ms %= 60000u;
        time->u.smpte.sec = (BYTE)(ms / 1000u);
        ms %= 1000u;
        time->u.smpte.frame = (BYTE)((ms * fps) / 1000u);
        time->u.smpte.fps = (BYTE)fps;
        time->u.smpte.dummy = 0;
        time->u.smpte.pad[0] = time->u.smpte.pad[1] = 0;
        return MMSYSERR_NOERROR;
    }
    default:
        time->wType = TIME_MS;
        time->u.ms = bytes_per_sec ? (DWORD)((bytes * 1000u) / bytes_per_sec) : 0;
        return MMSYSERR_NOERROR;
    }
}

MMRESULT WINAPI waveOutGetVolume(HWAVEOUT out, LPDWORD volume)
{
    pthread_mutex_lock(&wave_mutex);
    bool valid = volume_target_locked(out);
    if (!valid) {
        pthread_mutex_unlock(&wave_mutex);
        return MMSYSERR_INVALHANDLE;
    }
    DWORD value = wave_volume;
    pthread_mutex_unlock(&wave_mutex);
    if (!volume) return MMSYSERR_INVALPARAM;
    *volume = value;
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI waveOutSetVolume(HWAVEOUT out, DWORD volume)
{
    SDL_AudioStream *streams[WAVE_DEVICES];
    int count = 0;
    pthread_mutex_lock(&wave_mutex);
    bool valid = volume_target_locked(out);
    if (!valid) {
        pthread_mutex_unlock(&wave_mutex);
        return MMSYSERR_INVALHANDLE;
    }
    wave_volume = volume;
    for (int i = 0; i < WAVE_DEVICES; ++i) {
        if (devices[i].open && devices[i].stream) streams[count++] = devices[i].stream;
    }
    pthread_mutex_unlock(&wave_mutex);
    float gain = volume_gain(volume);
    for (int i = 0; i < count; ++i) SDL_SetAudioStreamGain(streams[i], gain);
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI waveOutClose(HWAVEOUT out)
{
    pthread_mutex_lock(&wave_mutex);
    WaveDevice *d = device_locked(out);
    if (!d) {
        pthread_mutex_unlock(&wave_mutex);
        return MMSYSERR_INVALHANDLE;
    }
    if (d->head) {
        pthread_mutex_unlock(&wave_mutex);
        return WAVERR_STILLPLAYING;
    }
    d->open = false;
    d->closing = true;
    d->loop_start = d->loop_end = NULL;
    SDL_AudioStream *stream = d->stream;
    d->stream = NULL;
    queue_notice_locked(d, WOM_CLOSE, NULL, 0);
    pthread_mutex_unlock(&wave_mutex);
    if (stream) {
        SDL_SetAudioStreamGetCallback(stream, NULL, NULL);
        kit_sound_end(stream);
    }
    pthread_mutex_lock(&wave_mutex);
    d->used = false;
    d->closing = false;
    pthread_mutex_unlock(&wave_mutex);
    finish_notices();
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI waveOutMessage(HWAVEOUT out, UINT message, DWORD_PTR first, DWORD_PTR second)
{
    (void)out, (void)message, (void)first, (void)second;
    return MMSYSERR_NOTSUPPORTED;
}
