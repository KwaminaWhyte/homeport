/* Minimal Media Control Interface: the waveaudio device over SDL audio.
 * OPEN/PLAY/STOP/PAUSE/RESUME/SEEK/STATUS/GETDEVCAPS/SET/INFO/CLOSE follow Microsoft's MCI
 * documentation, including MCI_WAIT, MCI_NOTIFY (MM_MCINOTIFY to a window) and MCI_WAVE commands.
 * AVI, digital video, CD audio and sequencer devices have no decoder in the kit: they report
 * MCIERR_DEVICE_NOT_INSTALLED and log the request under GUEST_TRACE. */
#include "internal.h"

#include <SDL3/SDL.h>
#include <mmsystem.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include "../../window/sound_shared.h"

enum { MCI_DEVICES = 16 };
#define MCIERR_SUCCESS 0u

typedef struct MciDevice {
    bool used, closing, clearing;
    bool shareable;
    MCIDEVICEID id;
    char alias[64];
    char *file;
    Uint8 *data;
    uint32_t bytes;
    SDL_AudioSpec spec;
    uint32_t block, byte_rate;
    uint64_t position;
    uint64_t play_end;
    DWORD time_format;
    DWORD state;
    SDL_AudioStream *stream;
    HWND notify_window;
    bool notify_pending;
    bool audio_left, audio_right;
} MciDevice;

typedef struct MciNotice {
    HWND window;
    WPARAM flags;
    LPARAM device;
    struct MciNotice *next;
} MciNotice;

static pthread_mutex_t mci_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t mci_cond;
static pthread_once_t mci_once = PTHREAD_ONCE_INIT;
static MciDevice mci_devices[MCI_DEVICES];
static MCIDEVICEID next_mci_id = 1;

static pthread_mutex_t notice_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t notice_cond = PTHREAD_COND_INITIALIZER;
static MciNotice *notice_head, *notice_tail;
static pthread_t notice_thread;
static bool notice_started;

static void mci_setup(void)
{
    pthread_cond_init(&mci_cond, NULL);
}

static void mci_init(void)
{
    pthread_once(&mci_once, mci_setup);
}

static void mci_log(const char *format, ...) __attribute__((format(printf, 1, 2)));
static void mci_log(const char *format, ...)
{
    if (!getenv("GUEST_TRACE")) return;
    va_list args;
    va_start(args, format);
    fprintf(stderr, "mci: ");
    vfprintf(stderr, format, args);
    fprintf(stderr, "\n");
    va_end(args);
}

static void *notice_main(void *argument)
{
    (void)argument;
    for (;;) {
        pthread_mutex_lock(&notice_mutex);
        while (!notice_head) pthread_cond_wait(&notice_cond, &notice_mutex);
        MciNotice *n = notice_head;
        notice_head = n->next;
        if (!notice_head) notice_tail = NULL;
        pthread_mutex_unlock(&notice_mutex);
        if (n->window) PostMessageA(n->window, MM_MCINOTIFY, n->flags, n->device);
        free(n);
    }
    return NULL;
}

/* Posts MM_MCINOTIFY with wParam = MCI_NOTIFY_* and lParam = device id, as Microsoft documents. */
static void post_notify(HWND window, WPARAM flags, MCIDEVICEID device)
{
    if (!window) return;
    if (kit_sound_by_clock()) return (void)PostMessageA(window, MM_MCINOTIFY, flags, (LPARAM)device); /* at once: a thread's time is real */
    MciNotice *n = calloc(1, sizeof *n);
    if (!n) return;
    n->window = window;
    n->flags = flags;
    n->device = (LPARAM)device;
    pthread_mutex_lock(&notice_mutex);
    if (!notice_started && pthread_create(&notice_thread, NULL, notice_main, NULL) == 0) notice_started = true;
    if (notice_tail) notice_tail->next = n;
    else notice_head = n;
    notice_tail = n;
    pthread_cond_signal(&notice_cond);
    pthread_mutex_unlock(&notice_mutex);
}

/* Under mci_mutex: a pending play notification whose conditions were broken. */
static void abort_notify_locked(MciDevice *d)
{
    if (!d->notify_pending) return;
    HWND window = d->notify_window;
    d->notify_pending = false;
    d->notify_window = NULL;
    post_notify(window, MCI_NOTIFY_ABORTED, d->id);
}

/* Under mci_mutex: playback reached its end, successful. */
static void finish_play_locked(MciDevice *d)
{
    d->state = MCI_MODE_STOP;
    if (d->notify_pending) {
        HWND window = d->notify_window;
        d->notify_pending = false;
        d->notify_window = NULL;
        post_notify(window, MCI_NOTIFY_SUCCESSFUL, d->id);
    }
    pthread_cond_broadcast(&mci_cond);
}

static MciDevice *mci_lookup(MCIDEVICEID id)
{
    for (int i = 0; i < MCI_DEVICES; ++i) {
        if (mci_devices[i].used && mci_devices[i].id == id) return &mci_devices[i];
    }
    return NULL;
}

static MciDevice *mci_lookup_alias(const char *alias)
{
    if (!alias || !*alias) return NULL;
    for (int i = 0; i < MCI_DEVICES; ++i) {
        if (mci_devices[i].used && !strcasecmp(mci_devices[i].alias, alias)) return &mci_devices[i];
    }
    return NULL;
}

static void mute_channels(const MciDevice *d, uint8_t *chunk, int bytes)
{
    if (d->audio_left && d->audio_right) return;
    int channels = d->spec.channels, per = SDL_AUDIO_BYTESIZE(d->spec.format);
    int frame = (int)d->block;
    if (channels < 1 || per <= 0 || frame <= 0) return;
    for (int at = 0; at + frame <= bytes; at += frame) {
        for (int c = 0; c < channels; ++c) {
            bool on = channels == 1 ? (d->audio_left || d->audio_right)
                                    : c == 0 ? d->audio_left : c == 1 ? d->audio_right : true;
            if (!on) memset(chunk + at + c * per, 0, (size_t)per);
        }
    }
}

static void SDLCALL mci_feed(void *user, SDL_AudioStream *stream, int additional, int total)
{
    (void)total;
    MciDevice *d = user;
    uint8_t chunk[8192];
    int left = additional;
    if (left <= 0) return;
    pthread_mutex_lock(&mci_mutex);
    while (left > 0) {
        if (!d->used || d->closing || d->clearing || d->state != MCI_MODE_PLAY) break;
        uint64_t end = d->play_end < d->bytes ? d->play_end : d->bytes;
        end -= end % d->block;
        if (d->position >= end) {
            finish_play_locked(d);
            break;
        }
        uint64_t avail = end - d->position;
        int take = left < (int)sizeof chunk ? left : (int)sizeof chunk;
        if ((uint64_t)take > avail) take = (int)avail;
        if (d->block > 1) take -= take % (int)d->block;
        if (take <= 0) break;
        memcpy(chunk, d->data + d->position, (size_t)take);
        mute_channels(d, chunk, take);
        d->position += (uint64_t)take;
        bool done = d->position >= end;
        if (done) finish_play_locked(d);
        if (!SDL_PutAudioStreamData(stream, chunk, take)) break;
        left -= take;
    }
    pthread_mutex_unlock(&mci_mutex);
}

static bool mci_ensure_stream(MciDevice *d)
{
    mci_init();
    pthread_mutex_lock(&mci_mutex);
    bool exists = d->stream != NULL;
    pthread_mutex_unlock(&mci_mutex);
    if (exists) return true;
    if (!kit_sound_there()) return false;
    SDL_AudioStream *stream = SDL_CreateAudioStream(&d->spec, NULL);
    if (!stream) return false;
    if (!SDL_SetAudioStreamGetCallback(stream, mci_feed, d)) {
        kit_sound_end(stream);
        return false;
    }
    if (!kit_sound_play(stream)) {
        SDL_SetAudioStreamGetCallback(stream, NULL, NULL);
        kit_sound_end(stream);
        return false;
    }
    pthread_mutex_lock(&mci_mutex);
    if (d->closing || !d->used) {
        pthread_mutex_unlock(&mci_mutex);
        SDL_SetAudioStreamGetCallback(stream, NULL, NULL);
        kit_sound_end(stream);
        return false;
    }
    d->stream = stream;
    pthread_mutex_unlock(&mci_mutex);
    return true;
}

static uint64_t mci_bytes_for(const MciDevice *d, DWORD value)
{
    switch (d->time_format) {
    case MCI_FORMAT_BYTES:
        return value;
    case MCI_FORMAT_SAMPLES:
        return (uint64_t)value * d->block;
    default:
        return (uint64_t)value * d->byte_rate / 1000u;
    }
}

static DWORD mci_value_for(const MciDevice *d, uint64_t bytes)
{
    uint64_t value;
    switch (d->time_format) {
    case MCI_FORMAT_BYTES:
        value = bytes;
        break;
    case MCI_FORMAT_SAMPLES:
        value = d->block ? bytes / d->block : 0;
        break;
    default:
        value = d->byte_rate ? bytes * 1000u / d->byte_rate : 0;
        break;
    }
    return value > 0xffffffffu ? 0xffffffffu : (DWORD)value;
}

static uint64_t mci_length(const MciDevice *d)
{
    uint64_t length = d->bytes;
    return length - length % d->block;
}

static char *copy_text(const char *text)
{
    if (!text) return NULL;
    size_t size = strlen(text) + 1;
    char *out = malloc(size);
    if (out) memcpy(out, text, size);
    return out;
}

static const char *file_extension(const char *path)
{
    if (!path) return "";
    const char *dot = strrchr(path, '.');
    return dot ? dot : "";
}

static MCIERROR mci_do_open(DWORD_PTR flags, MCI_OPEN_PARMSA *p)
{
    if (!p) return MCIERR_NULL_PARAMETER_BLOCK;
    const char *type = p->lpstrDeviceType;
    const char *element = p->lpstrElementName;
    const char *alias = p->lpstrAlias;
    bool waveaudio = false;
    if (flags & MCI_OPEN_TYPE_ID) {
        uintptr_t id = (uintptr_t)type;
        if ((uint32_t)id == MCI_DEVTYPE_WAVEFORM_AUDIO) waveaudio = true;
        else {
            mci_log("open type id %u is not supported (no driver installed)", (unsigned)id);
            return MCIERR_DEVICE_NOT_INSTALLED;
        }
    } else if (type && *type) {
        if (!strcasecmp(type, "waveaudio") || !strcasecmp(type, "wave") || !strcasecmp(type, "wav")) waveaudio = true;
        else {
            mci_log("open device type \"%s\" is not supported (no driver installed)", type);
            return MCIERR_DEVICE_NOT_INSTALLED;
        }
    }
    if (!waveaudio) {
        if (flags & MCI_OPEN_TYPE) return MCIERR_DEVICE_NOT_INSTALLED;
        const char *ext = file_extension(element);
        if (!strcasecmp(ext, ".wav") || !strcasecmp(ext, ".wave")) waveaudio = true;
        else if (!strcasecmp(ext, ".avi") || !strcasecmp(ext, ".mpg") || !strcasecmp(ext, ".mpeg") || !strcasecmp(ext, ".mid") ||
                 !strcasecmp(ext, ".rmi") || !strcasecmp(ext, ".mp3")) {
            mci_log("digital video or sequencer file \"%s\" is not supported (no driver installed)", element ? element : "");
            return MCIERR_DEVICE_NOT_INSTALLED;
        } else if (!ext || !*ext) {
            return MCIERR_DEVICE_TYPE_REQUIRED;
        } else {
            return MCIERR_EXTENSION_NOT_FOUND;
        }
    }
    if (!element || !*element) return MCIERR_FILENAME_REQUIRED;
    mci_init();
    pthread_mutex_lock(&mci_mutex);
    if (alias && *alias && mci_lookup_alias(alias)) {
        pthread_mutex_unlock(&mci_mutex);
        return MCIERR_DUPLICATE_ALIAS;
    }
    for (int i = 0; i < MCI_DEVICES; ++i) {
        MciDevice *other = &mci_devices[i];
        if (!other->used || !other->file || strcasecmp(other->file, element)) continue;
        if (!(flags & MCI_OPEN_SHAREABLE) || !other->shareable) {
            pthread_mutex_unlock(&mci_mutex);
            mci_log("open \"%s\": file is open and not shareable", element);
            return MCIERR_MUST_USE_SHAREABLE;
        }
    }
    pthread_mutex_unlock(&mci_mutex);
    char native[4096];
    if (!rr95_native_path(element, native, sizeof native) || access(native, R_OK)) return MCIERR_FILE_NOT_FOUND;
    SDL_IOStream *io = SDL_IOFromFile(native, "rb");
    if (!io) return MCIERR_FILE_NOT_FOUND;
    SDL_AudioSpec spec;
    Uint8 *data = NULL;
    Uint32 bytes = 0;
    memset(&spec, 0, sizeof spec);
    if (!SDL_LoadWAV_IO(io, true, &spec, &data, &bytes)) return MCIERR_INVALID_FILE;
    if (!data || !bytes || (spec.channels != 1 && spec.channels != 2) || spec.freq <= 0) {
        SDL_free(data);
        return MCIERR_INVALID_FILE;
    }
    uint32_t block = SDL_AUDIO_BYTESIZE(spec.format) * (uint32_t)spec.channels;
    if (!block) {
        SDL_free(data);
        return MCIERR_INVALID_FILE;
    }
    char *file = copy_text(element);
    uint32_t byte_rate = (uint32_t)spec.freq * block;
    mci_init();
    pthread_mutex_lock(&mci_mutex);
    MciDevice *d = NULL;
    for (int i = 0; i < MCI_DEVICES && !d; ++i) {
        if (!mci_devices[i].used) d = &mci_devices[i];
    }
    if (!d) {
        pthread_mutex_unlock(&mci_mutex);
        free(file);
        SDL_free(data);
        return MCIERR_OUT_OF_MEMORY;
    }
    memset(d, 0, sizeof *d);
    d->used = true;
    d->id = next_mci_id++;
    if (!next_mci_id) next_mci_id = 1;
    if (alias && *alias) snprintf(d->alias, sizeof d->alias, "%s", alias);
    d->file = file;
    d->data = data;
    d->bytes = bytes;
    d->spec = spec;
    d->block = block;
    d->byte_rate = byte_rate;
    d->position = 0;
    d->play_end = d->bytes;
    d->time_format = MCI_FORMAT_MILLISECONDS;
    d->state = MCI_MODE_STOP;
    d->shareable = (flags & MCI_OPEN_SHAREABLE) != 0;
    d->audio_left = d->audio_right = true;
    p->wDeviceID = d->id;
    MCIDEVICEID id = d->id;
    pthread_mutex_unlock(&mci_mutex);
    if (flags & MCI_NOTIFY) post_notify((HWND)(uintptr_t)p->dwCallback, MCI_NOTIFY_SUCCESSFUL, id);
    return MCIERR_SUCCESS;
}

static MCIERROR mci_do_close(MCIDEVICEID id, DWORD_PTR flags, MCI_GENERIC_PARMS *p)
{
    mci_init();
    pthread_mutex_lock(&mci_mutex);
    MciDevice *d = mci_lookup(id);
    if (!d) {
        pthread_mutex_unlock(&mci_mutex);
        return MCIERR_INVALID_DEVICE_ID;
    }
    abort_notify_locked(d);
    d->closing = true;
    d->state = MCI_MODE_STOP;
    SDL_AudioStream *stream = d->stream;
    d->stream = NULL;
    pthread_mutex_unlock(&mci_mutex);
    if (stream) {
        SDL_SetAudioStreamGetCallback(stream, NULL, NULL);
        kit_sound_end(stream);
    }
    pthread_mutex_lock(&mci_mutex);
    free(d->data);
    free(d->file);
    memset(d, 0, sizeof *d);
    pthread_cond_broadcast(&mci_cond);
    pthread_mutex_unlock(&mci_mutex);
    if ((flags & MCI_NOTIFY) && p) post_notify((HWND)(uintptr_t)p->dwCallback, MCI_NOTIFY_SUCCESSFUL, id);
    return MCIERR_SUCCESS;
}

static MCIERROR mci_do_play(MCIDEVICEID id, DWORD_PTR flags, MCI_PLAY_PARMS *p)
{
    if (!p) return MCIERR_NULL_PARAMETER_BLOCK;
    kit_sound_up_to_now();
    if ((flags & (MCI_WAIT | MCI_NOTIFY)) == (MCI_WAIT | MCI_NOTIFY)) return MCIERR_FLAGS_NOT_COMPATIBLE;
    mci_init();
    pthread_mutex_lock(&mci_mutex);
    MciDevice *d = mci_lookup(id);
    if (!d) {
        pthread_mutex_unlock(&mci_mutex);
        return MCIERR_INVALID_DEVICE_ID;
    }
    uint64_t length = mci_length(d);
    uint64_t start = (flags & MCI_FROM) ? mci_bytes_for(d, p->dwFrom) : d->position;
    uint64_t end = (flags & MCI_TO) ? mci_bytes_for(d, p->dwTo) : length;
    if (start > length || end > length || end < start) {
        pthread_mutex_unlock(&mci_mutex);
        return MCIERR_OUTOFRANGE;
    }
    start -= start % d->block;
    end -= end % d->block;
    abort_notify_locked(d);
    d->position = start;
    d->play_end = end;
    HWND window = (flags & MCI_NOTIFY) ? (HWND)(uintptr_t)p->dwCallback : NULL;
    if (start >= end) {
        d->state = MCI_MODE_STOP;
        if (flags & MCI_NOTIFY) post_notify(window, MCI_NOTIFY_SUCCESSFUL, d->id);
        pthread_cond_broadcast(&mci_cond);
        pthread_mutex_unlock(&mci_mutex);
        return MCIERR_SUCCESS;
    }
    d->clearing = true;
    SDL_AudioStream *stream = d->stream;
    pthread_mutex_unlock(&mci_mutex);
    if (!mci_ensure_stream(d)) {
        pthread_mutex_lock(&mci_mutex);
        d->clearing = false;
        pthread_mutex_unlock(&mci_mutex);
        return MCIERR_HARDWARE;
    }
    pthread_mutex_lock(&mci_mutex);
    stream = d->stream;
    pthread_mutex_unlock(&mci_mutex);
    if (stream) SDL_ClearAudioStream(stream);
    pthread_mutex_lock(&mci_mutex);
    d->clearing = false;
    d->state = MCI_MODE_PLAY;
    d->notify_pending = (flags & MCI_NOTIFY) != 0;
    d->notify_window = window;
    if (flags & MCI_WAIT) {
        while (d->state == MCI_MODE_PLAY) {
            if (!kit_sound_by_clock()) {
                pthread_cond_wait(&mci_cond, &mci_mutex);
                continue;
            }
            pthread_mutex_unlock(&mci_mutex);
            rr95_sleep_ms(5);
            pthread_mutex_lock(&mci_mutex);
        }
    }
    pthread_mutex_unlock(&mci_mutex);
    return MCIERR_SUCCESS;
}

static MCIERROR mci_do_seek(MCIDEVICEID id, DWORD_PTR flags, MCI_SEEK_PARMS *p)
{
    if ((flags & (MCI_WAIT | MCI_NOTIFY)) == (MCI_WAIT | MCI_NOTIFY)) return MCIERR_FLAGS_NOT_COMPATIBLE;
    mci_init();
    pthread_mutex_lock(&mci_mutex);
    MciDevice *d = mci_lookup(id);
    if (!d) {
        pthread_mutex_unlock(&mci_mutex);
        return MCIERR_INVALID_DEVICE_ID;
    }
    uint64_t target;
    if (flags & MCI_SEEK_TO_START) target = 0;
    else if (flags & MCI_SEEK_TO_END) target = mci_length(d);
    else if (flags & MCI_TO) {
        if (!p) {
            pthread_mutex_unlock(&mci_mutex);
            return MCIERR_NULL_PARAMETER_BLOCK;
        }
        target = mci_bytes_for(d, p->dwTo);
    } else {
        pthread_mutex_unlock(&mci_mutex);
        return MCIERR_MISSING_PARAMETER;
    }
    if (target > mci_length(d)) {
        pthread_mutex_unlock(&mci_mutex);
        return MCIERR_OUTOFRANGE;
    }
    target -= target % d->block;
    abort_notify_locked(d);
    d->position = target;
    d->play_end = mci_length(d);
    d->state = MCI_MODE_STOP;
    d->clearing = true;
    SDL_AudioStream *stream = d->stream;
    MCIDEVICEID device_id = d->id;
    pthread_cond_broadcast(&mci_cond);
    pthread_mutex_unlock(&mci_mutex);
    if (stream) SDL_ClearAudioStream(stream);
    pthread_mutex_lock(&mci_mutex);
    d->clearing = false;
    pthread_mutex_unlock(&mci_mutex);
    if ((flags & MCI_NOTIFY) && p) post_notify((HWND)(uintptr_t)p->dwCallback, MCI_NOTIFY_SUCCESSFUL, device_id);
    return MCIERR_SUCCESS;
}

static MCIERROR mci_do_status(MCIDEVICEID id, DWORD_PTR flags, MCI_STATUS_PARMS *p)
{
    if (!p) return MCIERR_NULL_PARAMETER_BLOCK;
    kit_sound_up_to_now();
    if ((flags & (MCI_WAIT | MCI_NOTIFY)) == (MCI_WAIT | MCI_NOTIFY)) return MCIERR_FLAGS_NOT_COMPATIBLE;
    mci_init();
    pthread_mutex_lock(&mci_mutex);
    MciDevice *d = mci_lookup(id);
    if (!d) {
        pthread_mutex_unlock(&mci_mutex);
        return MCIERR_INVALID_DEVICE_ID;
    }
    DWORD result = 0;
    switch (p->dwItem) {
    case MCI_STATUS_LENGTH: result = mci_value_for(d, mci_length(d)); break;
    case MCI_STATUS_POSITION: result = mci_value_for(d, d->position); break;
    case MCI_STATUS_MODE: result = d->state; break;
    case MCI_STATUS_READY: result = 1; break;
    case MCI_STATUS_TIME_FORMAT: result = d->time_format; break;
    case MCI_STATUS_NUMBER_OF_TRACKS: result = 1; break;
    case MCI_STATUS_MEDIA_PRESENT: result = 1; break;
    case MCI_STATUS_CURRENT_TRACK: result = 1; break;
    case MCI_WAVE_STATUS_FORMATTAG: result = SDL_AUDIO_ISFLOAT(d->spec.format) ? WAVE_FORMAT_IEEE_FLOAT : WAVE_FORMAT_PCM; break;
    case MCI_WAVE_STATUS_CHANNELS: result = (DWORD)d->spec.channels; break;
    case MCI_WAVE_STATUS_SAMPLESPERSEC: result = (DWORD)d->spec.freq; break;
    case MCI_WAVE_STATUS_AVGBYTESPERSEC: result = d->byte_rate; break;
    case MCI_WAVE_STATUS_BLOCKALIGN: result = d->block; break;
    case MCI_WAVE_STATUS_BITSPERSAMPLE: result = SDL_AUDIO_BITSIZE(d->spec.format); break;
    case MCI_WAVE_STATUS_LEVEL: result = 0; break;
    default:
        mci_log("status item 0x%x is not supported", (unsigned)p->dwItem);
        pthread_mutex_unlock(&mci_mutex);
        return MCIERR_UNSUPPORTED_FUNCTION;
    }
    p->dwReturn = result;
    MCIDEVICEID device_id = d->id;
    pthread_mutex_unlock(&mci_mutex);
    if ((flags & MCI_NOTIFY) && p) post_notify((HWND)(uintptr_t)p->dwCallback, MCI_NOTIFY_SUCCESSFUL, device_id);
    return MCIERR_SUCCESS;
}

static MCIERROR mci_do_getdevcaps(MCIDEVICEID id, DWORD_PTR flags, MCI_GETDEVCAPS_PARMS *p)
{
    if (!p) return MCIERR_NULL_PARAMETER_BLOCK;
    if ((flags & (MCI_WAIT | MCI_NOTIFY)) == (MCI_WAIT | MCI_NOTIFY)) return MCIERR_FLAGS_NOT_COMPATIBLE;
    (void)flags;
    mci_init();
    pthread_mutex_lock(&mci_mutex);
    MciDevice *d = mci_lookup(id);
    pthread_mutex_unlock(&mci_mutex);
    if (!d) return MCIERR_INVALID_DEVICE_ID;
    DWORD result;
    switch (p->dwItem) {
    case MCI_GETDEVCAPS_CAN_RECORD: result = 0; break;
    case MCI_GETDEVCAPS_HAS_AUDIO: result = 1; break;
    case MCI_GETDEVCAPS_HAS_VIDEO: result = 0; break;
    case MCI_GETDEVCAPS_DEVICE_TYPE: result = MCI_DEVTYPE_WAVEFORM_AUDIO; break;
    case MCI_GETDEVCAPS_USES_FILES: result = 1; break;
    case MCI_GETDEVCAPS_COMPOUND_DEVICE: result = 0; break;
    case MCI_GETDEVCAPS_CAN_EJECT: result = 0; break;
    case MCI_GETDEVCAPS_CAN_PLAY: result = 1; break;
    case MCI_GETDEVCAPS_CAN_SAVE: result = 0; break;
    case MCI_WAVE_GETDEVCAPS_INPUTS: result = 0; break;
    case MCI_WAVE_GETDEVCAPS_OUTPUTS: result = 1; break;
    default:
        mci_log("getdevcaps item %u is not supported", (unsigned)p->dwItem);
        return MCIERR_UNSUPPORTED_FUNCTION;
    }
    p->dwReturn = result;
    if ((flags & MCI_NOTIFY) && p) post_notify((HWND)(uintptr_t)p->dwCallback, MCI_NOTIFY_SUCCESSFUL, d->id);
    return MCIERR_SUCCESS;
}

static MCIERROR mci_do_set(MCIDEVICEID id, DWORD_PTR flags, MCI_SET_PARMS *p)
{
    if (!p) return MCIERR_NULL_PARAMETER_BLOCK;
    if ((flags & (MCI_WAIT | MCI_NOTIFY)) == (MCI_WAIT | MCI_NOTIFY)) return MCIERR_FLAGS_NOT_COMPATIBLE;
    mci_init();
    pthread_mutex_lock(&mci_mutex);
    MciDevice *d = mci_lookup(id);
    if (!d) {
        pthread_mutex_unlock(&mci_mutex);
        return MCIERR_INVALID_DEVICE_ID;
    }
    bool handled = false;
    if (flags & MCI_SET_TIME_FORMAT) {
        DWORD format = p->dwTimeFormat;
        if (format != MCI_FORMAT_MILLISECONDS && format != MCI_FORMAT_BYTES && format != MCI_FORMAT_SAMPLES) {
            pthread_mutex_unlock(&mci_mutex);
            return MCIERR_BAD_TIME_FORMAT;
        }
        d->time_format = format;
        handled = true;
    }
    if (flags & MCI_SET_AUDIO) {
        bool on = (flags & MCI_SET_ON) != 0, off = (flags & MCI_SET_OFF) != 0;
        if (on == off) {
            pthread_mutex_unlock(&mci_mutex);
            return MCIERR_FLAGS_NOT_COMPATIBLE;
        }
        switch (p->dwAudio) {
        case MCI_SET_AUDIO_ALL: d->audio_left = d->audio_right = on; break;
        case MCI_SET_AUDIO_LEFT: d->audio_left = on; break;
        case MCI_SET_AUDIO_RIGHT: d->audio_right = on; break;
        default:
            pthread_mutex_unlock(&mci_mutex);
            return MCIERR_UNSUPPORTED_FUNCTION;
        }
        handled = true;
    }
    if (!handled) {
        pthread_mutex_unlock(&mci_mutex);
        mci_log("set flags 0x%x are not supported", (unsigned)flags);
        return MCIERR_UNSUPPORTED_FUNCTION;
    }
    MCIDEVICEID device_id = d->id;
    pthread_mutex_unlock(&mci_mutex);
    if ((flags & MCI_NOTIFY) && p) post_notify((HWND)(uintptr_t)p->dwCallback, MCI_NOTIFY_SUCCESSFUL, device_id);
    return MCIERR_SUCCESS;
}

static MCIERROR mci_do_info(MCIDEVICEID id, DWORD_PTR flags, MCI_INFO_PARMSA *p)
{
    if (!p) return MCIERR_NULL_PARAMETER_BLOCK;
    if ((flags & (MCI_WAIT | MCI_NOTIFY)) == (MCI_WAIT | MCI_NOTIFY)) return MCIERR_FLAGS_NOT_COMPATIBLE;
    mci_init();
    pthread_mutex_lock(&mci_mutex);
    MciDevice *d = mci_lookup(id);
    if (!d) {
        pthread_mutex_unlock(&mci_mutex);
        return MCIERR_INVALID_DEVICE_ID;
    }
    const char *text = NULL;
    if (flags & MCI_INFO_PRODUCT) text = "rr95 waveaudio";
    else if (flags & MCI_INFO_FILE) text = d->file ? d->file : "";
    if (!text) {
        pthread_mutex_unlock(&mci_mutex);
        mci_log("info flags 0x%x are not supported", (unsigned)flags);
        return MCIERR_UNSUPPORTED_FUNCTION;
    }
    if (p->lpstrReturn && p->dwRetSize) snprintf(p->lpstrReturn, p->dwRetSize, "%s", text);
    MCIDEVICEID device_id = d->id;
    pthread_mutex_unlock(&mci_mutex);
    if ((flags & MCI_NOTIFY) && p) post_notify((HWND)(uintptr_t)p->dwCallback, MCI_NOTIFY_SUCCESSFUL, device_id);
    return MCIERR_SUCCESS;
}

static MCIERROR mci_do_transport(MCIDEVICEID id, UINT message, DWORD_PTR flags, MCI_GENERIC_PARMS *p)
{
    if ((flags & (MCI_WAIT | MCI_NOTIFY)) == (MCI_WAIT | MCI_NOTIFY)) return MCIERR_FLAGS_NOT_COMPATIBLE;
    mci_init();
    pthread_mutex_lock(&mci_mutex);
    MciDevice *d = mci_lookup(id);
    if (!d) {
        pthread_mutex_unlock(&mci_mutex);
        return MCIERR_INVALID_DEVICE_ID;
    }
    SDL_AudioStream *stream = d->stream;
    if (message == MCI_STOP) {
        d->state = MCI_MODE_STOP;
        abort_notify_locked(d);
        d->clearing = true;
        pthread_cond_broadcast(&mci_cond);
        pthread_mutex_unlock(&mci_mutex);
        if (stream) SDL_ClearAudioStream(stream);
        pthread_mutex_lock(&mci_mutex);
        d->clearing = false;
        pthread_mutex_unlock(&mci_mutex);
    } else if (message == MCI_PAUSE) {
        if (d->state == MCI_MODE_PLAY) d->state = MCI_MODE_PAUSE;
        pthread_mutex_unlock(&mci_mutex);
    } else {
        if (d->state == MCI_MODE_PAUSE) d->state = MCI_MODE_PLAY;
        pthread_mutex_unlock(&mci_mutex);
    }
    if ((flags & MCI_NOTIFY) && p) post_notify((HWND)(uintptr_t)p->dwCallback, MCI_NOTIFY_SUCCESSFUL, id);
    return MCIERR_SUCCESS;
}

MCIERROR WINAPI mciSendCommandA(MCIDEVICEID device, UINT message, DWORD_PTR flags, DWORD_PTR parameter)
{
    void *parms = (void *)(uintptr_t)parameter;
    if ((flags & (MCI_WAIT | MCI_NOTIFY)) == (MCI_WAIT | MCI_NOTIFY)) return MCIERR_FLAGS_NOT_COMPATIBLE;
    switch (message) {
    case MCI_OPEN:
        return mci_do_open(flags, (MCI_OPEN_PARMSA *)parms);
    case MCI_CLOSE:
        if (device == MCI_ALL_DEVICE_ID) {
            mci_init();
            MCIDEVICEID ids[MCI_DEVICES];
            int count = 0;
            pthread_mutex_lock(&mci_mutex);
            for (int i = 0; i < MCI_DEVICES; ++i) {
                if (mci_devices[i].used) ids[count++] = mci_devices[i].id;
            }
            pthread_mutex_unlock(&mci_mutex);
            for (int i = 0; i < count; ++i) mci_do_close(ids[i], 0, NULL);
            return MCIERR_SUCCESS;
        }
        return mci_do_close(device, flags, (MCI_GENERIC_PARMS *)parms);
    case MCI_PLAY:
        return mci_do_play(device, flags, (MCI_PLAY_PARMS *)parms);
    case MCI_SEEK:
        return mci_do_seek(device, flags, (MCI_SEEK_PARMS *)parms);
    case MCI_STATUS:
        return mci_do_status(device, flags, (MCI_STATUS_PARMS *)parms);
    case MCI_GETDEVCAPS:
        return mci_do_getdevcaps(device, flags, (MCI_GETDEVCAPS_PARMS *)parms);
    case MCI_SET:
        return mci_do_set(device, flags, (MCI_SET_PARMS *)parms);
    case MCI_INFO:
        return mci_do_info(device, flags, (MCI_INFO_PARMSA *)parms);
    case MCI_STOP:
    case MCI_PAUSE:
    case MCI_RESUME:
        return mci_do_transport(device, message, flags, (MCI_GENERIC_PARMS *)parms);
    case MCI_BREAK: {
        /* The break key only cancels a blocking MCI_WAIT on Windows; there is no console break here. */
        MCI_BREAK_PARMS *p = (MCI_BREAK_PARMS *)parms;
        if ((flags & (MCI_WAIT | MCI_NOTIFY)) == (MCI_WAIT | MCI_NOTIFY)) return MCIERR_FLAGS_NOT_COMPATIBLE;
        if ((flags & MCI_NOTIFY) && p) post_notify((HWND)(uintptr_t)p->dwCallback, MCI_NOTIFY_SUCCESSFUL, device);
        return MCIERR_SUCCESS;
    }
    default:
        mci_log("command 0x%x is not supported", (unsigned)message);
        return MCIERR_UNSUPPORTED_FUNCTION;
    }
}

MCIDEVICEID WINAPI mciGetDeviceIDA(LPCSTR device)
{
    mci_init();
    pthread_mutex_lock(&mci_mutex);
    MciDevice *d = mci_lookup_alias(device);
    MCIDEVICEID id = d ? d->id : 0;
    pthread_mutex_unlock(&mci_mutex);
    return id;
}

BOOL WINAPI mciGetErrorStringA(MCIERROR error, LPSTR text, UINT size)
{
    if (!text || !size) return FALSE;
    const char *message;
    switch (error) {
    case MCIERR_SUCCESS: message = "The command completed successfully."; break;
    case MCIERR_INVALID_DEVICE_ID: message = "The specified device is not open or is not recognized by MCI."; break;
    case MCIERR_UNRECOGNIZED_KEYWORD: message = "The command contains an unrecognized keyword."; break;
    case MCIERR_UNRECOGNIZED_COMMAND: message = "The command is not recognized."; break;
    case MCIERR_HARDWARE: message = "The device cannot play audio."; break;
    case MCIERR_INVALID_DEVICE_NAME: message = "The specified device name is not recognized."; break;
    case MCIERR_MISSING_COMMAND_STRING: message = "The command string is missing."; break;
    case MCIERR_UNSUPPORTED_FUNCTION: message = "The function is not supported."; break;
    case MCIERR_FILE_NOT_FOUND: message = "The file was not found."; break;
    case MCIERR_DEVICE_NOT_INSTALLED: message = "The device driver was not installed."; break;
    case MCIERR_INVALID_FILE: message = "The file is not a valid wave file."; break;
    case MCIERR_FILENAME_REQUIRED: message = "A filename is required."; break;
    case MCIERR_DEVICE_TYPE_REQUIRED: message = "A device type is required."; break;
    case MCIERR_EXTENSION_NOT_FOUND: message = "The file extension is not recognized."; break;
    case MCIERR_OUTOFRANGE: message = "The value is out of range."; break;
    case MCIERR_BAD_TIME_FORMAT: message = "The time format is not supported."; break;
    case MCIERR_DUPLICATE_ALIAS: message = "The alias is already in use."; break;
    case MCIERR_MISSING_PARAMETER: message = "A required parameter is missing."; break;
    case MCIERR_BAD_INTEGER: message = "An integer parameter is invalid."; break;
    case MCIERR_FLAGS_NOT_COMPATIBLE: message = "The flags are mutually incompatible."; break;
    case MCIERR_MUST_USE_SHAREABLE: message = "The file is open and must be shared."; break;
    case MCIERR_NONAPPLICABLE_FUNCTION: message = "The function is not applicable to this device."; break;
    default: snprintf(text, size, "MCI error %lu", (unsigned long)error); return TRUE;
    }
    snprintf(text, size, "%s", message);
    return error != MCIERR_SUCCESS;
}
