/* Waveform audio input (WinMM waveIn).
 * Capture uses SDL's recording API when a real recording driver is present. Under the dummy and
 * disk SDL audio drivers (tests and headless runs without a file to record) there is no input device: waveInGetNumDevs
 * reports 0 and calls that need a device return MMSYSERR_NODRIVER, which keeps runs deterministic.
 * Buffers are filled in place, as Windows does, and returned with WIM_DATA when full, stopped or reset. */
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

enum { WAVE_IN_DEVICES = 16, WAVE_IN_MAX_INPUTS = 16 };

typedef struct WaveInBuffer {
    WAVEHDR *header;
    struct WaveInBuffer *next;
} WaveInBuffer;

typedef void (*KitWaveInNotify)(void *user, UINT message, WAVEHDR *header, DWORD flags);
typedef void (*WaveInProc)(HWAVEIN hwi, UINT message, DWORD_PTR instance, DWORD_PTR first, DWORD_PTR second);

typedef struct WaveInDevice {
    bool used, open, closing, clearing, recording;
    uint32_t token;
    uint32_t rate, block, bytes_per_sec, wire_block;
    uint16_t channels, bits;
    bool packed24, is_float;
    uint64_t position;
    SDL_AudioStream *stream;
    WaveInBuffer *head, *tail;
    UINT cb_type;
    DWORD_PTR cb_value;
    DWORD_PTR instance;
    KitWaveInNotify notify;
    void *notify_user;
} WaveInDevice;

typedef struct WaveInNotice {
    HWAVEIN hwi;
    UINT message;
    UINT cb_type;
    DWORD_PTR cb_value;
    DWORD_PTR instance;
    KitWaveInNotify notify;
    void *notify_user;
    WAVEHDR *header;
    DWORD flags;
    struct WaveInNotice *next;
} WaveInNotice;

static pthread_mutex_t wavein_mutex = PTHREAD_MUTEX_INITIALIZER;
static WaveInDevice in_devices[WAVE_IN_DEVICES];
static uintptr_t next_in_token = 0x5800;

static pthread_mutex_t in_notice_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t in_notice_cond = PTHREAD_COND_INITIALIZER;
static WaveInNotice *in_notice_head, *in_notice_tail;
static pthread_t in_notice_thread;
static bool in_notice_started;
static pthread_cond_t in_told_cond = PTHREAD_COND_INITIALIZER;
static uint64_t in_notices_queued, in_notices_told;

static void *in_notice_main(void *argument)
{
    (void)argument;
    for (;;) {
        pthread_mutex_lock(&in_notice_mutex);
        while (!in_notice_head) pthread_cond_wait(&in_notice_cond, &in_notice_mutex);
        WaveInNotice *n = in_notice_head;
        in_notice_head = n->next;
        if (!in_notice_head) in_notice_tail = NULL;
        pthread_mutex_unlock(&in_notice_mutex);
        WPARAM handle = (WPARAM)(uintptr_t)n->hwi;
        LPARAM header = (LPARAM)(uintptr_t)n->header;
        if (n->notify) {
            n->notify(n->notify_user, n->message, n->header, n->flags);
        } else if (n->cb_type == CALLBACK_FUNCTION) {
            _Static_assert(sizeof(WaveInProc) == sizeof(DWORD_PTR), "callback pointer and DWORD_PTR differ");
            WaveInProc fn = NULL;
            memcpy(&fn, &n->cb_value, sizeof fn);
            if (fn) fn(n->hwi, n->message, n->instance, (DWORD_PTR)(uintptr_t)n->header, 0);
        } else if (n->cb_type == CALLBACK_EVENT) {
            if (n->cb_value) SetEvent((HANDLE)(uintptr_t)n->cb_value);
        } else if (n->cb_type == CALLBACK_WINDOW) {
            if (n->cb_value) PostMessageA((HWND)(uintptr_t)n->cb_value, n->message, handle, header);
        } else if (n->cb_type == CALLBACK_THREAD) {
            if (n->cb_value) kit_sound_post_thread_message((DWORD)n->cb_value, n->message, handle, header);
        }
        free(n);
        pthread_mutex_lock(&in_notice_mutex);
        ++in_notices_told;
        pthread_cond_broadcast(&in_told_cond);
        pthread_mutex_unlock(&in_notice_mutex);
    }
    return NULL;
}

/* Until the program has heard all that was queued so far. A device that is closed calls back no more: programs free what their
 * callback uses right after closing. Not in the callback itself, and not for ever, in case the program holds a lock that it wants. */
static void in_finish_notices(void)
{
    struct timespec limit;
    clock_gettime(CLOCK_REALTIME, &limit);
    limit.tv_sec += 1;
    pthread_mutex_lock(&in_notice_mutex);
    const uint64_t last = in_notices_queued;
    if (in_notice_started && !pthread_equal(pthread_self(), in_notice_thread))
        while (in_notices_told < last && !pthread_cond_timedwait(&in_told_cond, &in_notice_mutex, &limit)) {}
    pthread_mutex_unlock(&in_notice_mutex);
}

/* Under wavein_mutex. */
static void queue_in_notice_locked(WaveInDevice *d, UINT message, WAVEHDR *header, DWORD flags)
{
    WaveInNotice *n = calloc(1, sizeof *n);
    if (!n) return;
    n->hwi = (HWAVEIN)(uintptr_t)d->token;
    n->message = message;
    n->cb_type = d->cb_type;
    n->cb_value = d->cb_value;
    n->instance = d->instance;
    n->notify = d->notify;
    n->notify_user = d->notify_user;
    n->header = header;
    n->flags = flags;
    pthread_mutex_lock(&in_notice_mutex);
    if (!in_notice_started && pthread_create(&in_notice_thread, NULL, in_notice_main, NULL) == 0) in_notice_started = true;
    if (in_notice_tail) in_notice_tail->next = n;
    else in_notice_head = n;
    in_notice_tail = n;
    ++in_notices_queued;
    pthread_cond_signal(&in_notice_cond);
    pthread_mutex_unlock(&in_notice_mutex);
}

static WaveInDevice *in_device_locked(HWAVEIN handle)
{
    uintptr_t token = (uintptr_t)handle;
    if (!token) return NULL;
    for (int i = 0; i < WAVE_IN_DEVICES; ++i) {
        if (in_devices[i].open && (uintptr_t)in_devices[i].token == token) return &in_devices[i];
    }
    return NULL;
}

/* Real SDL recording devices. The dummy driver of the tests has none, and the disk driver only when it was given a file to record. */
static int input_ids(SDL_AudioDeviceID *out, int max)
{
    if (!SDL_WasInit(SDL_INIT_AUDIO) && !SDL_InitSubSystem(SDL_INIT_AUDIO)) return 0;
    const char *driver = SDL_GetCurrentAudioDriver();
    if (!driver || !strcmp(driver, "dummy") || (!strcmp(driver, "disk") && !SDL_getenv("SDL_AUDIO_DISK_INPUT_FILE"))) return 0;
    int count = 0;
    SDL_AudioDeviceID *ids = SDL_GetAudioRecordingDevices(&count);
    if (!ids) return 0;
    int n = 0;
    for (int i = 0; i < count && n < max; ++i) {
        if (ids[i]) out[n++] = ids[i];
    }
    SDL_free(ids);
    return n;
}

static bool input_id_valid(UINT device, int count)
{
    if (device == WAVE_MAPPER) return true;
    return device < (UINT)(count > 0 ? count : 1);
}

static void fill_in_caps(WAVEINCAPSA *caps, const char *name)
{
    memset(caps, 0, sizeof *caps);
    caps->wMid = 1;
    caps->wPid = 1;
    caps->vDriverVersion = 0x0100;
    snprintf(caps->szPname, sizeof caps->szPname, "%s", name && *name ? name : "rr95 Wave Input");
    caps->dwFormats = kit_wave_formats();
    caps->wChannels = 2;
}

UINT WINAPI waveInGetNumDevs(void)
{
    SDL_AudioDeviceID ids[WAVE_IN_MAX_INPUTS];
    return (UINT)input_ids(ids, WAVE_IN_MAX_INPUTS);
}

MMRESULT WINAPI waveInGetDevCapsA(UINT_PTR device, LPWAVEINCAPSA caps, UINT size)
{
    if (!caps && size) return MMSYSERR_INVALPARAM;
    SDL_AudioDeviceID ids[WAVE_IN_MAX_INPUTS];
    int count = input_ids(ids, WAVE_IN_MAX_INPUTS);
    if (device != (UINT_PTR)(UINT)WAVE_MAPPER && !input_id_valid((UINT)device, count)) return MMSYSERR_BADDEVICEID;
    if (!count) return MMSYSERR_NODRIVER;
    if (!size) return MMSYSERR_NOERROR;
    UINT index = device == (UINT_PTR)(UINT)WAVE_MAPPER || device == 0 ? 0 : (UINT)device;
    if (index >= (UINT)count) return MMSYSERR_BADDEVICEID;
    const char *name = SDL_GetAudioDeviceName(ids[index]);
    WAVEINCAPSA full;
    fill_in_caps(&full, name);
    UINT copy = size < sizeof full ? size : sizeof full;
    memcpy(caps, &full, copy);
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI waveInGetDevCapsW(UINT_PTR device, LPWAVEINCAPSW caps, UINT size)
{
    if (!caps && size) return MMSYSERR_INVALPARAM;
    SDL_AudioDeviceID ids[WAVE_IN_MAX_INPUTS];
    int count = input_ids(ids, WAVE_IN_MAX_INPUTS);
    if (device != (UINT_PTR)(UINT)WAVE_MAPPER && !input_id_valid((UINT)device, count)) return MMSYSERR_BADDEVICEID;
    if (!count) return MMSYSERR_NODRIVER;
    if (!size) return MMSYSERR_NOERROR;
    UINT index = device == (UINT_PTR)(UINT)WAVE_MAPPER || device == 0 ? 0 : (UINT)device;
    if (index >= (UINT)count) return MMSYSERR_BADDEVICEID;
    const char *name = SDL_GetAudioDeviceName(ids[index]);
    if (!name || !*name) name = "rr95 Wave Input";
    WAVEINCAPSW full;
    memset(&full, 0, sizeof full);
    full.wMid = 1;
    full.wPid = 1;
    full.vDriverVersion = 0x0100;
    for (size_t i = 0; i + 1 < sizeof full.szPname / sizeof full.szPname[0] && name[i]; ++i)
        full.szPname[i] = (WCHAR)(unsigned char)name[i];
    full.dwFormats = kit_wave_formats();
    full.wChannels = 2;
    UINT copy = size < sizeof full ? size : sizeof full;
    memcpy(caps, &full, copy);
    return MMSYSERR_NOERROR;
}

static void complete_in_buffer_locked(WaveInDevice *d, WaveInBuffer *node)
{
    if (d->head == node) d->head = node->next;
    else {
        for (WaveInBuffer *q = d->head; q; q = q->next) {
            if (q->next == node) {
                q->next = node->next;
                break;
            }
        }
    }
    if (d->tail == node) d->tail = NULL;
    node->header->dwFlags &= ~(DWORD)WHDR_INQUEUE;
    node->header->dwFlags |= WHDR_DONE;
    queue_in_notice_locked(d, WIM_DATA, node->header, node->header->dwFlags);
    free(node);
}

static void SDLCALL wavein_capture(void *user, SDL_AudioStream *stream, int additional, int total)
{
    (void)total;
    WaveInDevice *d = user;
    uint8_t wire[4096], app[8192];
    int left = additional;
    if (left <= 0) return;
    pthread_mutex_lock(&wavein_mutex);
    while (left > 0) {
        if (!d->used || d->closing || d->clearing || !d->recording || !d->stream) break;
        int want = left < (int)sizeof wire ? left : (int)sizeof wire;
        if (d->wire_block > 1) want -= want % (int)d->wire_block;
        if (want <= 0) break;
        int got = SDL_GetAudioStreamData(stream, wire, want);
        if (got <= 0) break;
        left -= got;
        uint8_t *data = wire;
        int bytes = got;
        if (d->packed24) {
            bytes = kit_wave_s32_to_pcm24(wire, got, app, (int)sizeof app);
            data = app;
        }
        int at = 0;
        while (at < bytes) {
            WaveInBuffer *node = d->head;
            if (!node) break;
            WAVEHDR *header = node->header;
            uint32_t room = header->dwBytesRecorded < header->dwBufferLength
                                ? header->dwBufferLength - header->dwBytesRecorded : 0;
            if (!room) {
                complete_in_buffer_locked(d, node);
                continue;
            }
            int take = bytes - at < (int)room ? bytes - at : (int)room;
            if (take > 0) memcpy(header->lpData + header->dwBytesRecorded, data + at, (size_t)take);
            header->dwBytesRecorded += (DWORD)take;
            d->position += (uint64_t)take;
            at += take;
            if (header->dwBytesRecorded >= header->dwBufferLength) complete_in_buffer_locked(d, node);
        }
    }
    pthread_mutex_unlock(&wavein_mutex);
}

static MMRESULT wavein_open_common(LPHWAVEIN out, UINT device, LPCWAVEFORMATEX format, DWORD_PTR callback,
                                   DWORD_PTR instance, DWORD flags, KitWaveInNotify notify, void *notify_user)
{
    const DWORD known = CALLBACK_TYPEMASK | WAVE_FORMAT_QUERY | WAVE_ALLOWSYNC | WAVE_MAPPED | WAVE_FORMAT_DIRECT |
                        WAVE_MAPPED_DEFAULT_COMMUNICATION_DEVICE;
    if (out) *out = NULL;
    SDL_AudioDeviceID ids[WAVE_IN_MAX_INPUTS];
    int count = input_ids(ids, WAVE_IN_MAX_INPUTS);
    if (flags & ~known) return MMSYSERR_INVALFLAG;
    UINT type = flags & CALLBACK_TYPEMASK;
    if (type != CALLBACK_NULL && type != CALLBACK_FUNCTION && type != CALLBACK_EVENT &&
        type != CALLBACK_WINDOW && type != CALLBACK_THREAD) return MMSYSERR_NOTSUPPORTED;
    if (!(flags & WAVE_FORMAT_QUERY) && !out) return MMSYSERR_INVALPARAM;
    if (!input_id_valid(device, count)) return MMSYSERR_BADDEVICEID;
    if (!format) return MMSYSERR_INVALPARAM;
    KitWaveFormat parsed;
    memset(&parsed, 0, sizeof parsed);
    if (!kit_wave_parse_format(format, &parsed)) return WAVERR_BADFORMAT;
    if (flags & WAVE_FORMAT_QUERY) return count ? MMSYSERR_NOERROR : MMSYSERR_NODRIVER;
    if (type != CALLBACK_NULL && !callback) return MMSYSERR_INVALPARAM;
    if (!count) return MMSYSERR_NODRIVER;

    pthread_mutex_lock(&wavein_mutex);
    WaveInDevice *d = NULL;
    for (int i = 0; i < WAVE_IN_DEVICES && !d; ++i) {
        if (!in_devices[i].used) d = &in_devices[i];
    }
    if (!d) {
        pthread_mutex_unlock(&wavein_mutex);
        return MMSYSERR_ALLOCATED;
    }
    memset(d, 0, sizeof *d);
    d->used = true;
    d->open = false;
    d->closing = true;
    d->token = (uint32_t)next_in_token;
    next_in_token += 4;
    if (next_in_token < 0x5800 || next_in_token > 0x7fffffffu) next_in_token = 0x5800;
    d->channels = parsed.channels;
    d->bits = parsed.bits;
    d->rate = parsed.rate;
    d->block = parsed.block;
    d->bytes_per_sec = parsed.bytes_per_sec;
    d->packed24 = parsed.packed24;
    d->is_float = parsed.is_float;
    d->wire_block = parsed.packed24 ? (uint32_t)parsed.channels * 4u : parsed.block;
    d->cb_type = type;
    d->cb_value = callback;
    d->instance = instance;
    d->notify = notify;
    d->notify_user = notify_user;
    pthread_mutex_unlock(&wavein_mutex);

    UINT index = device == WAVE_MAPPER ? 0 : device;
    SDL_AudioSpec spec = {.format = kit_wave_sdl_format(&parsed), .channels = (int)parsed.channels,
                          .freq = (int)parsed.rate};
    SDL_AudioStream *stream = SDL_OpenAudioDeviceStream(ids[index], &spec, wavein_capture, d);
    if (!stream) {
        pthread_mutex_lock(&wavein_mutex);
        d->used = false;
        d->closing = false;
        pthread_mutex_unlock(&wavein_mutex);
        return MMSYSERR_NODRIVER;
    }
    pthread_mutex_lock(&wavein_mutex);
    d->stream = stream;
    d->open = true;
    d->closing = false;
    queue_in_notice_locked(d, WIM_OPEN, NULL, 0);
    if (out) *out = (HWAVEIN)(uintptr_t)d->token;
    pthread_mutex_unlock(&wavein_mutex);
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI waveInOpen(LPHWAVEIN out, UINT device, LPCWAVEFORMATEX format, DWORD_PTR callback,
                           DWORD_PTR instance, DWORD flags)
{
    return wavein_open_common(out, device, format, callback, instance, flags, NULL, NULL);
}

MMRESULT kit_waveInOpenNotify(LPHWAVEIN out, UINT device, LPCWAVEFORMATEX format, DWORD_PTR callback,
                              DWORD_PTR instance, DWORD flags, KitWaveInNotify notify, void *user)
{
    return wavein_open_common(out, device, format, callback, instance, flags, notify, user);
}

MMRESULT WINAPI waveInPrepareHeader(HWAVEIN in, LPWAVEHDR header, UINT size)
{
    pthread_mutex_lock(&wavein_mutex);
    WaveInDevice *d = in_device_locked(in);
    if (!d) {
        pthread_mutex_unlock(&wavein_mutex);
        return MMSYSERR_INVALHANDLE;
    }
    if (!header || size != sizeof *header) {
        pthread_mutex_unlock(&wavein_mutex);
        return MMSYSERR_INVALPARAM;
    }
    if (!(header->dwFlags & WHDR_PREPARED)) header->dwFlags |= WHDR_PREPARED;
    pthread_mutex_unlock(&wavein_mutex);
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI waveInUnprepareHeader(HWAVEIN in, LPWAVEHDR header, UINT size)
{
    pthread_mutex_lock(&wavein_mutex);
    WaveInDevice *d = in_device_locked(in);
    if (!d) {
        pthread_mutex_unlock(&wavein_mutex);
        return MMSYSERR_INVALHANDLE;
    }
    if (!header || size != sizeof *header) {
        pthread_mutex_unlock(&wavein_mutex);
        return MMSYSERR_INVALPARAM;
    }
    if (header->dwFlags & WHDR_INQUEUE) {
        pthread_mutex_unlock(&wavein_mutex);
        return WAVERR_STILLPLAYING;
    }
    if (header->dwFlags & WHDR_PREPARED) header->dwFlags &= ~(DWORD)WHDR_PREPARED;
    pthread_mutex_unlock(&wavein_mutex);
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI waveInAddBuffer(HWAVEIN in, LPWAVEHDR header, UINT size)
{
    pthread_mutex_lock(&wavein_mutex);
    WaveInDevice *d = in_device_locked(in);
    if (!d) {
        pthread_mutex_unlock(&wavein_mutex);
        return MMSYSERR_INVALHANDLE;
    }
    if (!header || size != sizeof *header) {
        pthread_mutex_unlock(&wavein_mutex);
        return MMSYSERR_INVALPARAM;
    }
    if (!(header->dwFlags & WHDR_PREPARED)) {
        pthread_mutex_unlock(&wavein_mutex);
        return WAVERR_UNPREPARED;
    }
    if (header->dwFlags & WHDR_INQUEUE) {
        pthread_mutex_unlock(&wavein_mutex);
        return MMSYSERR_INVALPARAM;
    }
    for (WaveInBuffer *q = d->head; q; q = q->next) {
        if (q->header == header) {
            pthread_mutex_unlock(&wavein_mutex);
            return MMSYSERR_INVALPARAM;
        }
    }
    if (header->dwBufferLength && !header->lpData) {
        pthread_mutex_unlock(&wavein_mutex);
        return MMSYSERR_INVALPARAM;
    }
    header->dwBytesRecorded = 0;
    header->dwFlags &= ~(DWORD)WHDR_DONE;
    if (!header->dwBufferLength) {
        header->dwFlags |= WHDR_DONE;
        queue_in_notice_locked(d, WIM_DATA, header, header->dwFlags);
        pthread_mutex_unlock(&wavein_mutex);
        return MMSYSERR_NOERROR;
    }
    WaveInBuffer *node = calloc(1, sizeof *node);
    if (!node) {
        pthread_mutex_unlock(&wavein_mutex);
        return MMSYSERR_NOMEM;
    }
    node->header = header;
    header->dwFlags |= WHDR_INQUEUE;
    if (d->tail) d->tail->next = node;
    else d->head = node;
    d->tail = node;
    pthread_mutex_unlock(&wavein_mutex);
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI waveInStart(HWAVEIN in)
{
    pthread_mutex_lock(&wavein_mutex);
    WaveInDevice *d = in_device_locked(in);
    if (!d) {
        pthread_mutex_unlock(&wavein_mutex);
        return MMSYSERR_INVALHANDLE;
    }
    if (d->recording) {
        pthread_mutex_unlock(&wavein_mutex);
        return MMSYSERR_NOERROR;
    }
    SDL_AudioStream *stream = d->stream;
    d->recording = true;
    pthread_mutex_unlock(&wavein_mutex);
    if (!stream) {
        pthread_mutex_lock(&wavein_mutex);
        d->recording = false;
        pthread_mutex_unlock(&wavein_mutex);
        return MMSYSERR_NODRIVER;
    }
    if (!SDL_ResumeAudioStreamDevice(stream)) {
        pthread_mutex_lock(&wavein_mutex);
        d->recording = false;
        pthread_mutex_unlock(&wavein_mutex);
        return MMSYSERR_NODRIVER;
    }
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI waveInStop(HWAVEIN in)
{
    pthread_mutex_lock(&wavein_mutex);
    WaveInDevice *d = in_device_locked(in);
    if (!d) {
        pthread_mutex_unlock(&wavein_mutex);
        return MMSYSERR_INVALHANDLE;
    }
    if (!d->recording) {
        pthread_mutex_unlock(&wavein_mutex);
        return MMSYSERR_NOERROR;
    }
    d->recording = false;
    if (d->head) complete_in_buffer_locked(d, d->head);
    SDL_AudioStream *stream = d->stream;
    pthread_mutex_unlock(&wavein_mutex);
    if (stream) {
        SDL_PauseAudioStreamDevice(stream);
        SDL_ClearAudioStream(stream);
    }
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI waveInReset(HWAVEIN in)
{
    pthread_mutex_lock(&wavein_mutex);
    WaveInDevice *d = in_device_locked(in);
    if (!d) {
        pthread_mutex_unlock(&wavein_mutex);
        return MMSYSERR_INVALHANDLE;
    }
    d->recording = false;
    d->clearing = true;
    WaveInBuffer *list = d->head;
    d->head = d->tail = NULL;
    d->position = 0;
    while (list) {
        WaveInBuffer *next = list->next;
        list->header->dwFlags &= ~(DWORD)WHDR_INQUEUE;
        list->header->dwFlags |= WHDR_DONE;
        queue_in_notice_locked(d, WIM_DATA, list->header, list->header->dwFlags);
        free(list);
        list = next;
    }
    SDL_AudioStream *stream = d->stream;
    pthread_mutex_unlock(&wavein_mutex);
    if (stream) {
        SDL_PauseAudioStreamDevice(stream);
        SDL_ClearAudioStream(stream);
    }
    pthread_mutex_lock(&wavein_mutex);
    d->clearing = false;
    pthread_mutex_unlock(&wavein_mutex);
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI waveInGetPosition(HWAVEIN in, LPMMTIME time, UINT size)
{
    pthread_mutex_lock(&wavein_mutex);
    WaveInDevice *d = in_device_locked(in);
    if (!d) {
        pthread_mutex_unlock(&wavein_mutex);
        return MMSYSERR_INVALHANDLE;
    }
    if (!time || size != sizeof *time) {
        pthread_mutex_unlock(&wavein_mutex);
        return MMSYSERR_INVALPARAM;
    }
    uint64_t bytes = d->position;
    uint32_t block = d->block, bytes_per_sec = d->bytes_per_sec;
    pthread_mutex_unlock(&wavein_mutex);
    switch (time->wType) {
    case TIME_BYTES: time->u.cb = (DWORD)bytes; return MMSYSERR_NOERROR;
    case TIME_SAMPLES: time->u.sample = block ? (DWORD)(bytes / block) : 0; return MMSYSERR_NOERROR;
    case TIME_MS: time->u.ms = bytes_per_sec ? (DWORD)((bytes * 1000u) / bytes_per_sec) : 0; return MMSYSERR_NOERROR;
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

MMRESULT WINAPI waveInClose(HWAVEIN in)
{
    pthread_mutex_lock(&wavein_mutex);
    WaveInDevice *d = in_device_locked(in);
    if (!d) {
        pthread_mutex_unlock(&wavein_mutex);
        return MMSYSERR_INVALHANDLE;
    }
    if (d->head) {
        pthread_mutex_unlock(&wavein_mutex);
        return WAVERR_STILLPLAYING;
    }
    d->open = false;
    d->closing = true;
    d->recording = false;
    d->clearing = true;
    SDL_AudioStream *stream = d->stream;
    d->stream = NULL;
    queue_in_notice_locked(d, WIM_CLOSE, NULL, 0);
    pthread_mutex_unlock(&wavein_mutex);
    if (stream) SDL_DestroyAudioStream(stream);
    pthread_mutex_lock(&wavein_mutex);
    d->used = false;
    d->closing = false;
    d->clearing = false;
    pthread_mutex_unlock(&wavein_mutex);
    in_finish_notices();
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI waveInMessage(HWAVEIN in, UINT message, DWORD_PTR first, DWORD_PTR second)
{
    (void)message, (void)first, (void)second;
    pthread_mutex_lock(&wavein_mutex);
    bool found = in_device_locked(in) != NULL;
    pthread_mutex_unlock(&wavein_mutex);
    return found ? MMSYSERR_NOTSUPPORTED : MMSYSERR_INVALHANDLE;
}
