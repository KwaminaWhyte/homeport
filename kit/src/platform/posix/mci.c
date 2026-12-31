/* The Media Control Interface, after Microsoft's documentation: the open devices, and playing those that are sound only. What they play
 * from is in mci_sources.c (waves, MIDI songs) and mci_cd.c; films and compressed sound are dshow/mci_film.cpp's, which gets their commands
 * from here; mci_record.c records and saves; mci_string.c takes the commands as text. */
#include "internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include "../../window/sound_shared.h"
#include "mci.h"

enum { MCI_DEVICES = 32, MCI_TAIL_SECONDS = 2 };

typedef struct MciNotice {
    HWND window;
    WPARAM flags;
    LPARAM device;
    struct MciNotice *next;
} MciNotice;

pthread_mutex_t mci_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t mci_cond = PTHREAD_COND_INITIALIZER;
static MciDevice mci_devices[MCI_DEVICES];
static MCIDEVICEID next_mci_id = 1;

static pthread_mutex_t notice_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t notice_cond = PTHREAD_COND_INITIALIZER;
static MciNotice *notice_head, *notice_tail;
static pthread_t notice_thread;
static bool notice_started;

void mci_log(const char *format, ...)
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
void mci_post_notify(HWND window, WPARAM flags, MCIDEVICEID device)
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

void mci_abort_notify(MciDevice *d)
{
    if (!d->notify_pending) return;
    HWND window = d->notify_window;
    d->notify_pending = false;
    d->notify_window = NULL;
    mci_post_notify(window, MCI_NOTIFY_ABORTED, d->id);
}

void mci_finish(MciDevice *d)
{
    d->state = MCI_MODE_STOP;
    if (d->source && d->source->tail) d->tail_left = d->byte_rate * MCI_TAIL_SECONDS;
    if (d->notify_pending) {
        HWND window = d->notify_window;
        d->notify_pending = false;
        d->notify_window = NULL;
        mci_post_notify(window, MCI_NOTIFY_SUCCESSFUL, d->id);
    }
    pthread_cond_broadcast(&mci_cond);
}

MciDevice *mci_lookup(MCIDEVICEID id)
{
    for (int i = 0; i < MCI_DEVICES; ++i) {
        if (mci_devices[i].used && !mci_devices[i].closing && mci_devices[i].id == id) return &mci_devices[i];
    }
    return NULL;
}

static MciDevice *mci_lookup_alias(const char *alias)
{
    if (!alias || !*alias) return NULL;
    for (int i = 0; i < MCI_DEVICES; ++i) {
        if (mci_devices[i].used && !mci_devices[i].closing && !strcasecmp(mci_devices[i].alias, alias)) return &mci_devices[i];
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
    _Alignas(float) uint8_t chunk[8192];
    pthread_mutex_lock(&mci_mutex);
    for (int left = additional; left > 0;) {
        if (!d->used || d->closing || d->clearing) break;
        uint32_t take = left < (int)sizeof chunk ? (uint32_t)left : (uint32_t)sizeof chunk;
        take -= take % d->block;
        if (!take) break;
        if (d->state == MCI_MODE_PLAY) {
            uint64_t end = d->play_end < d->bytes ? d->play_end : d->bytes;
            end -= end % d->block;
            take = d->source->read(d, chunk, take, end);
            if (d->position >= end || !take) {
                if (d->repeats && d->repeat_from < end) {
                    d->position = d->repeat_from;
                    if (d->source->seek) d->source->seek(d);
                } else mci_finish(d);
            }
        } else if (d->state == MCI_MODE_STOP && d->tail_left) {
            if (take > d->tail_left) take = d->tail_left - d->tail_left % d->block;
            d->source->tail(d, chunk, take);
            d->tail_left = take ? d->tail_left - take : 0;
        } else break;
        mute_channels(d, chunk, (int)take);
        if (!SDL_PutAudioStreamData(stream, chunk, (int)take)) break;
        left -= (int)take;
    }
    pthread_mutex_unlock(&mci_mutex);
}

/* Without the mutex: what was given to the stream before is not to be heard any more. */
static void mci_clear(MciDevice *d)
{
    SDL_AudioStream *stream = d->stream;
    if (stream) SDL_ClearAudioStream(stream);
}

static void mci_loudness(MciDevice *d)
{
    if (!d->stream) return;
    SDL_SetAudioStreamGain(d->stream, (float)d->volume / 1000);
    SDL_SetAudioStreamFrequencyRatio(d->stream, (float)d->speed / 1000);
}

static bool mci_ensure_stream(MciDevice *d)
{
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
    mci_loudness(d);
    pthread_mutex_unlock(&mci_mutex);
    return true;
}

uint64_t mci_bytes_for(const MciDevice *d, DWORD value)
{
    uint64_t bytes;
    if (d->type == MCI_DEVTYPE_CD_AUDIO) return mci_cd_bytes(d, value);
    if (mci_song_time(d, value, &bytes)) return bytes;
    if (d->time_format == MCI_FORMAT_BYTES) return value;
    if (d->time_format == MCI_FORMAT_SAMPLES) return (uint64_t)value * d->block;
    bytes = (uint64_t)value * d->byte_rate / 1000u;
    return bytes;
}

DWORD mci_value_for(const MciDevice *d, uint64_t bytes)
{
    DWORD other;
    if (d->type == MCI_DEVTYPE_CD_AUDIO) return mci_cd_value(d, bytes);
    if (mci_song_value(d, bytes, &other)) return other;
    const uint64_t value = d->time_format == MCI_FORMAT_BYTES ? bytes : d->time_format == MCI_FORMAT_SAMPLES ? bytes / d->block : bytes * 1000u / d->byte_rate;
    return value > 0xffffffffu ? 0xffffffffu : (DWORD)value;
}

static uint64_t mci_length(const MciDevice *d)
{
    uint64_t length = d->bytes;
    return length - length % d->block;
}

/* -- Opening */

static const struct { const char *name; UINT type; } device_names[] = {
    {"waveaudio", MCI_DEVTYPE_WAVEFORM_AUDIO}, {"sequencer", MCI_DEVTYPE_SEQUENCER}, {"cdaudio", MCI_DEVTYPE_CD_AUDIO},
    {"avivideo", MCI_DEVTYPE_DIGITAL_VIDEO}, {"mpegvideo", MCI_DEVTYPE_DIGITAL_VIDEO}, {"digitalvideo", MCI_DEVTYPE_DIGITAL_VIDEO},
    {"wave", MCI_DEVTYPE_WAVEFORM_AUDIO}, {"wav", MCI_DEVTYPE_WAVEFORM_AUDIO}};
static const struct { const char *extension, *name; } extensions[] = {
    {".wav", "waveaudio"}, {".wave", "waveaudio"}, {".mid", "sequencer"}, {".midi", "sequencer"}, {".rmi", "sequencer"}, {".cda", "cdaudio"},
    {".avi", "avivideo"}, {".mpg", "mpegvideo"}, {".mpeg", "mpegvideo"}, {".mpe", "mpegvideo"}, {".m1v", "mpegvideo"}, {".mp2", "mpegvideo"},
    {".mp3", "mpegvideo"}, {".mpa", "mpegvideo"}, {".mpv", "mpegvideo"}, {".mp4", "mpegvideo"}, {".m4a", "mpegvideo"}, {".m4v", "mpegvideo"},
    {".mov", "mpegvideo"}, {".qt", "mpegvideo"}, {".wma", "mpegvideo"}, {".wmv", "mpegvideo"}, {".asf", "mpegvideo"}, {".au", "mpegvideo"},
    {".snd", "mpegvideo"}, {".aif", "mpegvideo"}, {".aiff", "mpegvideo"}, {".aifc", "mpegvideo"}, {".flac", "mpegvideo"}};

static const char *name_of_type(const char *name, size_t length, UINT *type)
{
    for (size_t i = 0; i < sizeof device_names / sizeof *device_names; ++i) {
        if (strlen(device_names[i].name) != length || strncasecmp(device_names[i].name, name, length)) continue;
        return *type = device_names[i].type, device_names[i].name;
    }
    return NULL;
}

static bool device_installed(UINT type)
{
    return type == MCI_DEVTYPE_WAVEFORM_AUDIO || type == MCI_DEVTYPE_SEQUENCER || type == MCI_DEVTYPE_DIGITAL_VIDEO || (type == MCI_DEVTYPE_CD_AUDIO && mci_cd_there());
}

static void forget(MciDevice *d) /* without the mutex, and unused by anything else */
{
    if (d->film) mci_film_close(d->film);
    if (d->source && d->source->close) d->source->close(d);
    SDL_free(d->data);
    free(d->file);
}

/* What is in the file decides, as with DirectShow, which Microsoft's driver for MPEG files hands them to: it plays songs and waves too. */
static MCIERROR open_digital(MciDevice *d, DWORD_PTR flags, const MCI_OPEN_PARMSA *p, const char *native, bool frames)
{
    char first[4] = "";
    FILE *f = fopen(native, "rb");
    if (f) {
        if (fread(first, 1, 4, f) != 4) first[0] = 0;
        fclose(f);
    }
    if (!memcmp(first, "MThd", 4) && !mci_open_song(d, native)) return d->time_format = MCI_FORMAT_MILLISECONDS, MCIERR_SUCCESS;
    const bool more = (flags & (MCI_DGV_OPEN_WS | MCI_DGV_OPEN_PARENT)) != 0; /* then the program's block is the longer one */
    d->film = mci_film_open(d->id, d->file, frames, flags, more ? (const MCI_DGV_OPEN_PARMSA *)(const void *)p : NULL);
    if (d->film) return MCIERR_SUCCESS;
    return mci_open_wave(d, native);
}

static MCIERROR mci_do_open(DWORD_PTR flags, MCI_OPEN_PARMSA *p)
{
    if (!p) return MCIERR_NULL_PARAMETER_BLOCK;
    const char *element = p->lpstrElementName, *alias = p->lpstrAlias, *name = NULL;
    UINT type = 0;
    if (flags & MCI_OPEN_TYPE_ID) {
        type = LOWORD((DWORD)(uintptr_t)p->lpstrDeviceType);
        for (size_t i = 0; i < sizeof device_names / sizeof *device_names && !name; ++i) if (device_names[i].type == type) name = device_names[i].name;
    } else if (p->lpstrDeviceType && *p->lpstrDeviceType) {
        const char *whole = p->lpstrDeviceType, *mark = strchr(whole, '!'), *dot = strrchr(whole, '.');
        name = name_of_type(whole, mark ? (size_t)(mark - whole) : strlen(whole), &type);
        if (name && mark && (!element || !*element)) element = mark + 1;
        /* A file in the place of the type: its extension tells the device. */
        if (!name && dot && (!element || !*element)) element = whole;
        else if (!name) return mci_log("no device \"%s\"", whole), flags & MCI_OPEN_TYPE && element ? MCIERR_DEVICE_NOT_INSTALLED : MCIERR_INVALID_DEVICE_NAME;
    }
    if (!name) {
        const char *ext = element ? strrchr(element, '.') : NULL;
        if (flags & MCI_OPEN_TYPE_ID) return mci_log("no device of type %u", type), MCIERR_DEVICE_NOT_INSTALLED;
        if (!ext || strpbrk(ext, "\\/")) return MCIERR_DEVICE_TYPE_REQUIRED;
        for (size_t i = 0; i < sizeof extensions / sizeof *extensions && !name; ++i) if (!strcasecmp(extensions[i].extension, ext)) name = extensions[i].name;
        if (!name) return MCIERR_EXTENSION_NOT_FOUND;
        name_of_type(name, strlen(name), &type);
    }
    const bool compound = type != MCI_DEVTYPE_CD_AUDIO; /* the disc drive needs no file; what is named is the drive */
    const bool made = type == MCI_DEVTYPE_WAVEFORM_AUDIO && flags & MCI_OPEN_ELEMENT && (!element || !*element); /* "new" */
    if (!made && compound && (!element || !*element)) return MCIERR_FILENAME_REQUIRED;
    if (!alias || !*alias) alias = compound && !made ? element : name;

    pthread_mutex_lock(&mci_mutex);
    MCIERROR error = mci_lookup_alias(alias) && p->lpstrAlias && *p->lpstrAlias ? MCIERR_DUPLICATE_ALIAS : MCIERR_SUCCESS;
    MciDevice *d = NULL;
    for (int i = 0; i < MCI_DEVICES; ++i) {
        MciDevice *other = &mci_devices[i];
        if (!other->used) { if (!d) d = other; continue; }
        /* A file can be open under several aliases: programs play a sound over itself so. */
        const bool same = compound ? !strcasecmp(other->alias, alias) : other->type == type;
        if (!error && same && (!(flags & MCI_OPEN_SHAREABLE) || !other->shareable)) error = compound ? MCIERR_DEVICE_OPEN : MCIERR_MUST_USE_SHAREABLE;
    }
    if (!error && !d) error = MCIERR_OUT_OF_MEMORY;
    if (error) return pthread_mutex_unlock(&mci_mutex), mci_log("open \"%s\": %u", alias, (unsigned)error), error;
    memset(d, 0, sizeof *d);
    d->used = d->closing = true; /* taken, but nobody finds it yet */
    const MCIDEVICEID id = d->id = next_mci_id++;
    if (next_mci_id >= MCI_ALL_DEVICE_ID) next_mci_id = 1;
    pthread_mutex_unlock(&mci_mutex);

    char native[4096];
    d->type = type;
    d->audio_left = d->audio_right = true;
    d->volume = d->speed = 1000;
    d->state = MCI_MODE_STOP;
    if (made) mci_new_wave(d);
    else if (!compound) error = mci_open_cd(d);
    else if (!(d->file = strdup(element))) error = MCIERR_OUT_OF_MEMORY;
    else if (!rr95_native_path(element, native, sizeof native) || access(native, R_OK)) error = MCIERR_FILE_NOT_FOUND;
    else if (type == MCI_DEVTYPE_WAVEFORM_AUDIO) error = mci_open_wave(d, native);
    else if (type == MCI_DEVTYPE_SEQUENCER) error = mci_open_song(d, native);
    else error = open_digital(d, flags, p, native, !strcmp(name, "avivideo"));
    if (error) forget(d);
    pthread_mutex_lock(&mci_mutex);
    if (error) memset(d, 0, sizeof *d);
    else {
        snprintf(d->alias, sizeof d->alias, "%s", alias);
        d->play_end = d->bytes;
        d->shareable = (flags & MCI_OPEN_SHAREABLE) != 0;
        d->closing = false;
        p->wDeviceID = id;
    }
    pthread_mutex_unlock(&mci_mutex);
    mci_log("open \"%s\" as \"%s\" of %s: %u", element ? element : "", alias, name, (unsigned)error);
    if (!error && flags & MCI_NOTIFY) mci_post_notify((HWND)(uintptr_t)p->dwCallback, MCI_NOTIFY_SUCCESSFUL, id);
    return error;
}

static MCIERROR mci_do_close(MCIDEVICEID id, DWORD_PTR flags, MCI_GENERIC_PARMS *p)
{
    pthread_mutex_lock(&mci_mutex);
    MciDevice *d = mci_lookup(id);
    if (!d) {
        pthread_mutex_unlock(&mci_mutex);
        return MCIERR_INVALID_DEVICE_ID;
    }
    mci_abort_notify(d);
    d->closing = true;
    d->state = MCI_MODE_STOP;
    SDL_AudioStream *stream = d->stream;
    d->stream = NULL;
    pthread_mutex_unlock(&mci_mutex);
    if (stream) {
        SDL_SetAudioStreamGetCallback(stream, NULL, NULL);
        kit_sound_end(stream);
    }
    forget(d);
    pthread_mutex_lock(&mci_mutex);
    memset(d, 0, sizeof *d);
    pthread_cond_broadcast(&mci_cond);
    pthread_mutex_unlock(&mci_mutex);
    if ((flags & MCI_NOTIFY) && p) mci_post_notify((HWND)(uintptr_t)p->dwCallback, MCI_NOTIFY_SUCCESSFUL, id);
    return MCIERR_SUCCESS;
}

static MCIERROR mci_do_play(MCIDEVICEID id, DWORD_PTR flags, MCI_PLAY_PARMS *p)
{
    if (!p) return MCIERR_NULL_PARAMETER_BLOCK;
    kit_sound_up_to_now();
    if ((flags & (MCI_WAIT | MCI_NOTIFY)) == (MCI_WAIT | MCI_NOTIFY)) return MCIERR_FLAGS_NOT_COMPATIBLE;
    pthread_mutex_lock(&mci_mutex);
    MciDevice *d = mci_lookup(id);
    if (!d) {
        pthread_mutex_unlock(&mci_mutex);
        return MCIERR_INVALID_DEVICE_ID;
    }
    uint64_t length = mci_length(d);
    uint64_t start = (flags & MCI_FROM) ? mci_bytes_for(d, p->dwFrom) : d->position;
    uint64_t end = (flags & MCI_TO) ? mci_bytes_for(d, p->dwTo) : length;
    if (start > length || end > length || end < start || start < d->begin) {
        pthread_mutex_unlock(&mci_mutex);
        return MCIERR_OUTOFRANGE;
    }
    start -= start % d->block;
    end -= end % d->block;
    if (flags & MCI_NOTIFY && d->notify_pending) {
        d->notify_pending = false;
        mci_post_notify(d->notify_window, MCI_NOTIFY_SUPERSEDED, d->id);
    }
    mci_abort_notify(d);
    const bool goes_on = d->state == MCI_MODE_PAUSE && d->position == start;
    d->state = MCI_MODE_STOP; /* until the stream is empty, nothing more goes into it */
    d->repeats = (flags & MCI_DGV_PLAY_REPEAT) != 0 && d->type == MCI_DEVTYPE_DIGITAL_VIDEO, d->repeat_from = flags & MCI_FROM ? start : d->begin;
    d->position = start;
    d->play_end = end;
    d->tail_left = 0;
    if (d->source->seek && !goes_on) d->source->seek(d);
    HWND window = (flags & MCI_NOTIFY) ? (HWND)(uintptr_t)p->dwCallback : NULL;
    if (start >= end) {
        d->state = MCI_MODE_STOP;
        if (flags & MCI_NOTIFY) mci_post_notify(window, MCI_NOTIFY_SUCCESSFUL, d->id);
        pthread_cond_broadcast(&mci_cond);
        pthread_mutex_unlock(&mci_mutex);
        return MCIERR_SUCCESS;
    }
    d->clearing = true;
    pthread_mutex_unlock(&mci_mutex);
    if (!mci_ensure_stream(d)) {
        pthread_mutex_lock(&mci_mutex);
        d->clearing = false;
        pthread_mutex_unlock(&mci_mutex);
        return MCIERR_HARDWARE;
    }
    mci_clear(d);
    pthread_mutex_lock(&mci_mutex);
    d->clearing = false;
    d->state = MCI_MODE_PLAY;
    d->notify_pending = (flags & MCI_NOTIFY) != 0;
    d->notify_window = window;
    if (flags & MCI_WAIT) {
        while (d->used && d->state == MCI_MODE_PLAY) {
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
    pthread_mutex_lock(&mci_mutex);
    MciDevice *d = mci_lookup(id);
    if (!d) {
        pthread_mutex_unlock(&mci_mutex);
        return MCIERR_INVALID_DEVICE_ID;
    }
    uint64_t target;
    if (flags & MCI_SEEK_TO_START) target = d->begin;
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
    if (target > mci_length(d) || target < d->begin) {
        pthread_mutex_unlock(&mci_mutex);
        return MCIERR_OUTOFRANGE;
    }
    target -= target % d->block;
    mci_abort_notify(d);
    d->position = target;
    d->play_end = mci_length(d);
    d->tail_left = 0;
    d->state = MCI_MODE_STOP;
    d->clearing = true;
    MCIDEVICEID device_id = d->id;
    pthread_cond_broadcast(&mci_cond);
    pthread_mutex_unlock(&mci_mutex);
    mci_clear(d);
    pthread_mutex_lock(&mci_mutex);
    d->clearing = false;
    pthread_mutex_unlock(&mci_mutex);
    if ((flags & MCI_NOTIFY) && p) mci_post_notify((HWND)(uintptr_t)p->dwCallback, MCI_NOTIFY_SUCCESSFUL, device_id);
    return MCIERR_SUCCESS;
}

static MCIERROR mci_do_status(MCIDEVICEID id, DWORD_PTR flags, MCI_STATUS_PARMS *p)
{
    if (!p) return MCIERR_NULL_PARAMETER_BLOCK;
    kit_sound_up_to_now();
    if ((flags & (MCI_WAIT | MCI_NOTIFY)) == (MCI_WAIT | MCI_NOTIFY)) return MCIERR_FLAGS_NOT_COMPATIBLE;
    pthread_mutex_lock(&mci_mutex);
    MciDevice *d = mci_lookup(id);
    if (!d) {
        pthread_mutex_unlock(&mci_mutex);
        return MCIERR_INVALID_DEVICE_ID;
    }
    DWORD_PTR result = 0;
    MCIERROR error = MCIERR_SUCCESS;
    const bool wave = d->source->type == MCI_DEVTYPE_WAVEFORM_AUDIO;
    if (d->type != MCI_DEVTYPE_CD_AUDIO && flags & MCI_TRACK && p->dwTrack != 1) error = MCIERR_OUTOFRANGE;
    else switch (p->dwItem) {
    case MCI_STATUS_MODE: result = d->state; break;
    case MCI_STATUS_READY: result = 1; break;
    case MCI_STATUS_TIME_FORMAT: result = d->time_format; break;
    case MCI_STATUS_MEDIA_PRESENT: result = 1; break;
    case MCI_DGV_STATUS_VOLUME: /* and MCI_WAVE_, MCI_SEQ_ numbers that stop below it */
        if (d->type == MCI_DEVTYPE_DIGITAL_VIDEO) result = d->volume;
        else error = MCIERR_UNSUPPORTED_FUNCTION;
        break;
    default:
        if (d->type == MCI_DEVTYPE_CD_AUDIO) { error = mci_cd_status(d, flags, p->dwItem, p->dwTrack, &result); break; }
        if (p->dwItem == MCI_STATUS_LENGTH) { result = mci_value_for(d, mci_length(d)); break; }
        if (p->dwItem == MCI_STATUS_POSITION) { result = flags & (MCI_STATUS_START | MCI_TRACK) ? 0 : mci_value_for(d, d->position); break; }
        if (p->dwItem == MCI_STATUS_NUMBER_OF_TRACKS || p->dwItem == MCI_STATUS_CURRENT_TRACK) { result = 1; break; }
        if (!wave) { error = d->type == MCI_DEVTYPE_SEQUENCER ? mci_song_status(d, p->dwItem, &result) : MCIERR_UNSUPPORTED_FUNCTION; break; }
        switch (p->dwItem) {
        case MCI_WAVE_STATUS_FORMATTAG: result = SDL_AUDIO_ISFLOAT(d->spec.format) ? WAVE_FORMAT_IEEE_FLOAT : WAVE_FORMAT_PCM; break;
        case MCI_WAVE_STATUS_CHANNELS: result = (DWORD)d->spec.channels; break;
        case MCI_WAVE_STATUS_SAMPLESPERSEC: result = (DWORD)d->spec.freq; break;
        case MCI_WAVE_STATUS_AVGBYTESPERSEC: result = d->byte_rate; break;
        case MCI_WAVE_STATUS_BLOCKALIGN: result = d->block; break;
        case MCI_WAVE_STATUS_BITSPERSAMPLE: result = SDL_AUDIO_BITSIZE(d->spec.format); break;
        case MCI_WAVE_STATUS_LEVEL: result = 0; break;
        default: error = MCIERR_UNSUPPORTED_FUNCTION;
        }
    }
    if (error) {
        mci_log("status item 0x%x: %u", (unsigned)p->dwItem, (unsigned)error);
        pthread_mutex_unlock(&mci_mutex);
        return error;
    }
    p->dwReturn = result;
    MCIDEVICEID device_id = d->id;
    pthread_mutex_unlock(&mci_mutex);
    if ((flags & MCI_NOTIFY) && p) mci_post_notify((HWND)(uintptr_t)p->dwCallback, MCI_NOTIFY_SUCCESSFUL, device_id);
    return MCIERR_SUCCESS;
}

static MCIERROR mci_do_getdevcaps(MCIDEVICEID id, DWORD_PTR flags, MCI_GETDEVCAPS_PARMS *p)
{
    if (!p) return MCIERR_NULL_PARAMETER_BLOCK;
    if ((flags & (MCI_WAIT | MCI_NOTIFY)) == (MCI_WAIT | MCI_NOTIFY)) return MCIERR_FLAGS_NOT_COMPATIBLE;
    (void)flags;
    pthread_mutex_lock(&mci_mutex);
    MciDevice *d = mci_lookup(id);
    const UINT type = d ? d->type : 0;
    pthread_mutex_unlock(&mci_mutex);
    if (!d) return MCIERR_INVALID_DEVICE_ID;
    const bool wave = type == MCI_DEVTYPE_WAVEFORM_AUDIO, digital = type == MCI_DEVTYPE_DIGITAL_VIDEO;
    DWORD result;
    switch (p->dwItem) {
    case MCI_GETDEVCAPS_CAN_RECORD: result = wave; break;
    case MCI_GETDEVCAPS_HAS_AUDIO: result = 1; break;
    case MCI_GETDEVCAPS_HAS_VIDEO: result = digital; break;
    case MCI_GETDEVCAPS_DEVICE_TYPE: result = type; break;
    case MCI_GETDEVCAPS_USES_FILES: result = type != MCI_DEVTYPE_CD_AUDIO; break;
    case MCI_GETDEVCAPS_COMPOUND_DEVICE: result = type != MCI_DEVTYPE_CD_AUDIO; break;
    case MCI_GETDEVCAPS_CAN_EJECT: result = type == MCI_DEVTYPE_CD_AUDIO; break;
    case MCI_GETDEVCAPS_CAN_PLAY: result = 1; break;
    case MCI_GETDEVCAPS_CAN_SAVE: result = wave; break;
    case MCI_WAVE_GETDEVCAPS_INPUTS: result = wave ? waveInGetNumDevs() : 0; break;
    case MCI_WAVE_GETDEVCAPS_OUTPUTS: result = wave ? waveOutGetNumDevs() : 0; break;
    default:
        mci_log("getdevcaps item %u is not supported", (unsigned)p->dwItem);
        return MCIERR_UNSUPPORTED_FUNCTION;
    }
    p->dwReturn = result;
    if ((flags & MCI_NOTIFY) && p) mci_post_notify((HWND)(uintptr_t)p->dwCallback, MCI_NOTIFY_SUCCESSFUL, id);
    return MCIERR_SUCCESS;
}

static bool time_format_fits(const MciDevice *d, DWORD format)
{
    if (format == MCI_FORMAT_MILLISECONDS) return true;
    if (d->type == MCI_DEVTYPE_CD_AUDIO) return format == MCI_FORMAT_MSF || format == MCI_FORMAT_TMSF;
    if (d->type == MCI_DEVTYPE_SEQUENCER) return format == MCI_SEQ_FORMAT_SONGPTR || (format >= MCI_FORMAT_SMPTE_24 && format <= MCI_FORMAT_SMPTE_30DROP);
    return d->type == MCI_DEVTYPE_WAVEFORM_AUDIO && (format == MCI_FORMAT_BYTES || format == MCI_FORMAT_SAMPLES);
}

static MCIERROR mci_do_set(MCIDEVICEID id, DWORD_PTR flags, MCI_SET_PARMS *p)
{
    if (!p) return MCIERR_NULL_PARAMETER_BLOCK;
    if ((flags & (MCI_WAIT | MCI_NOTIFY)) == (MCI_WAIT | MCI_NOTIFY)) return MCIERR_FLAGS_NOT_COMPATIBLE;
    pthread_mutex_lock(&mci_mutex);
    MciDevice *d = mci_lookup(id);
    if (!d) {
        pthread_mutex_unlock(&mci_mutex);
        return MCIERR_INVALID_DEVICE_ID;
    }
    bool handled = false;
    if (flags & MCI_SET_TIME_FORMAT) {
        DWORD format = p->dwTimeFormat;
        if (!time_format_fits(d, format)) {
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
    MCIERROR own = MCIERR_SUCCESS;
    const DWORD_PTR rest = flags & ~(DWORD_PTR)(MCI_NOTIFY | MCI_WAIT | MCI_SET_TIME_FORMAT | MCI_SET_AUDIO | MCI_SET_ON | MCI_SET_OFF);
    if (d->type == MCI_DEVTYPE_WAVEFORM_AUDIO && rest) own = mci_wave_set(d, rest, (const MCI_WAVE_SET_PARMS *)(const void *)p), handled = true;
    else if (d->type == MCI_DEVTYPE_SEQUENCER && rest) own = mci_song_set(d, rest, (const MCI_SEQ_SET_PARMS *)(const void *)p), handled = true;
    else if (rest & (MCI_SET_DOOR_OPEN | MCI_SET_DOOR_CLOSED)) handled = true; /* there is no door, and the disc stays */
    else if (d->type == MCI_DEVTYPE_DIGITAL_VIDEO && rest & MCI_DGV_SET_SPEED) {
        d->speed = ((const MCI_DGV_SET_PARMS *)(const void *)p)->dwSpeed, handled = true;
        if (d->speed < 10 || d->speed > 100000) d->speed = 1000, own = MCIERR_OUTOFRANGE;
        mci_loudness(d);
    }
    if (own) {
        pthread_mutex_unlock(&mci_mutex);
        return own;
    }
    if (!handled) {
        pthread_mutex_unlock(&mci_mutex);
        mci_log("set flags 0x%x are not supported", (unsigned)flags);
        return MCIERR_UNSUPPORTED_FUNCTION;
    }
    MCIDEVICEID device_id = d->id;
    pthread_mutex_unlock(&mci_mutex);
    if ((flags & MCI_NOTIFY) && p) mci_post_notify((HWND)(uintptr_t)p->dwCallback, MCI_NOTIFY_SUCCESSFUL, device_id);
    return MCIERR_SUCCESS;
}

static MCIERROR mci_do_info(MCIDEVICEID id, DWORD_PTR flags, MCI_INFO_PARMSA *p)
{
    if (!p) return MCIERR_NULL_PARAMETER_BLOCK;
    if ((flags & (MCI_WAIT | MCI_NOTIFY)) == (MCI_WAIT | MCI_NOTIFY)) return MCIERR_FLAGS_NOT_COMPATIBLE;
    pthread_mutex_lock(&mci_mutex);
    MciDevice *d = mci_lookup(id);
    if (!d) {
        pthread_mutex_unlock(&mci_mutex);
        return MCIERR_INVALID_DEVICE_ID;
    }
    const char *text = NULL;
    if (flags & MCI_INFO_PRODUCT) text = d->film ? "Digital Video" : d->source->product;
    else if (flags & MCI_INFO_FILE) text = d->file ? d->file : "";
    if (!text) {
        pthread_mutex_unlock(&mci_mutex);
        mci_log("info flags 0x%x are not supported", (unsigned)flags);
        return MCIERR_UNSUPPORTED_FUNCTION;
    }
    if (p->lpstrReturn && p->dwRetSize) snprintf(p->lpstrReturn, p->dwRetSize, "%s", text);
    MCIDEVICEID device_id = d->id;
    pthread_mutex_unlock(&mci_mutex);
    if ((flags & MCI_NOTIFY) && p) mci_post_notify((HWND)(uintptr_t)p->dwCallback, MCI_NOTIFY_SUCCESSFUL, device_id);
    return MCIERR_SUCCESS;
}

static MCIERROR mci_do_transport(MCIDEVICEID id, UINT message, DWORD_PTR flags, MCI_GENERIC_PARMS *p)
{
    if ((flags & (MCI_WAIT | MCI_NOTIFY)) == (MCI_WAIT | MCI_NOTIFY)) return MCIERR_FLAGS_NOT_COMPATIBLE;
    pthread_mutex_lock(&mci_mutex);
    MciDevice *d = mci_lookup(id);
    if (!d) {
        pthread_mutex_unlock(&mci_mutex);
        return MCIERR_INVALID_DEVICE_ID;
    }
    if (message == MCI_STOP) {
        d->state = MCI_MODE_STOP;
        d->tail_left = 0;
        mci_abort_notify(d);
        d->clearing = true;
        pthread_cond_broadcast(&mci_cond);
        pthread_mutex_unlock(&mci_mutex);
        mci_clear(d);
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
    if ((flags & MCI_NOTIFY) && p) mci_post_notify((HWND)(uintptr_t)p->dwCallback, MCI_NOTIFY_SUCCESSFUL, id);
    return MCIERR_SUCCESS;
}

static MCIERROR mci_do_volume(MCIDEVICEID id, DWORD_PTR flags, const MCI_DGV_SETAUDIO_PARMS *p)
{
    if (!p) return MCIERR_NULL_PARAMETER_BLOCK;
    pthread_mutex_lock(&mci_mutex);
    MciDevice *d = mci_lookup(id);
    MCIERROR error = !d ? MCIERR_INVALID_DEVICE_ID : d->type != MCI_DEVTYPE_DIGITAL_VIDEO ? MCIERR_UNSUPPORTED_FUNCTION : MCIERR_SUCCESS;
    if (!error && flags & MCI_DGV_SETAUDIO_ITEM && p->dwItem != MCI_DGV_SETAUDIO_VOLUME) error = MCIERR_UNSUPPORTED_FUNCTION;
    if (!error && flags & MCI_DGV_SETAUDIO_VALUE && p->dwValue > 1000) error = MCIERR_OUTOFRANGE;
    if (!error) {
        if (flags & MCI_DGV_SETAUDIO_VALUE) d->volume = p->dwValue;
        if (flags & (MCI_SET_ON | MCI_SET_OFF)) {
            const bool on = (flags & MCI_SET_ON) != 0, left = (flags & MCI_DGV_SETAUDIO_LEFT) != 0, right = (flags & MCI_DGV_SETAUDIO_RIGHT) != 0;
            if (left || !right) d->audio_left = on;
            if (right || !left) d->audio_right = on;
        }
        mci_loudness(d);
    }
    pthread_mutex_unlock(&mci_mutex);
    return error;
}

MCIDEVICEID mci_named(const char *name)
{
    pthread_mutex_lock(&mci_mutex);
    MciDevice *d = mci_lookup_alias(name);
    const MCIDEVICEID id = d ? d->id : 0;
    pthread_mutex_unlock(&mci_mutex);
    return id;
}

/* What a command did not find finished: a recording that came to its end is put into its wave, and a device that a command opened by
 * itself goes when it has played. */
static void tidy(void)
{
    MCIDEVICEID recorded[MCI_DEVICES], played[MCI_DEVICES];
    int records = 0, plays = 0;
    pthread_mutex_lock(&mci_mutex);
    for (int i = 0; i < MCI_DEVICES; ++i) {
        const MciDevice *d = &mci_devices[i];
        if (!d->used || d->closing) continue;
        if (d->recorder && d->state != MCI_MODE_RECORD) recorded[records++] = d->id;
        if (d->by_itself && d->state == MCI_MODE_STOP && !d->tail_left) played[plays++] = d->id;
    }
    pthread_mutex_unlock(&mci_mutex);
    while (records) mci_stop_recording(recorded[--records]);
    while (plays) mci_do_close(played[--plays], 0, NULL);
}

/* The open devices of a type (0: all), or the n-th one's name, counted from 1. */
DWORD mci_open_count(UINT type, DWORD number, char *name, size_t size)
{
    DWORD count = 0;
    tidy();
    pthread_mutex_lock(&mci_mutex);
    for (int i = 0; i < MCI_DEVICES; ++i) {
        const MciDevice *d = &mci_devices[i];
        if (d->used && !d->closing && (!type || d->type == type) && ++count == number && name) snprintf(name, size, "%s", d->alias);
    }
    pthread_mutex_unlock(&mci_mutex);
    return count;
}

const char *mci_type_name(size_t index, UINT *type, bool *there)
{
    if (index >= 6) return NULL; /* the rest are other names of these */
    *type = device_names[index].type;
    *there = device_installed(*type);
    return device_names[index].name;
}

void mci_closes_itself(MCIDEVICEID id)
{
    pthread_mutex_lock(&mci_mutex);
    MciDevice *d = mci_lookup(id);
    if (d) d->by_itself = true;
    pthread_mutex_unlock(&mci_mutex);
}

MCIERROR mci_do(MCIDEVICEID id, UINT message, DWORD_PTR flags, void *parms)
{
    MCI_GENERIC_PARMS *any = parms;
    if ((flags & (MCI_WAIT | MCI_NOTIFY)) == (MCI_WAIT | MCI_NOTIFY)) return MCIERR_FLAGS_NOT_COMPATIBLE;
    tidy();
    if (message == MCI_OPEN) return mci_do_open(flags, parms);
    if (message == MCI_CLOSE && id == MCI_ALL_DEVICE_ID) {
        MCIDEVICEID ids[MCI_DEVICES];
        int count = 0;
        pthread_mutex_lock(&mci_mutex);
        for (int i = 0; i < MCI_DEVICES; ++i) if (mci_devices[i].used && !mci_devices[i].closing) ids[count++] = mci_devices[i].id;
        pthread_mutex_unlock(&mci_mutex);
        while (count) mci_do(ids[--count], MCI_CLOSE, 0, NULL);
        return MCIERR_SUCCESS;
    }
    pthread_mutex_lock(&mci_mutex);
    MciDevice *d = mci_lookup(id);
    MciFilm *film = d ? d->film : NULL;
    const bool records = d && d->recorder;
    pthread_mutex_unlock(&mci_mutex);
    if (!d) return MCIERR_INVALID_DEVICE_ID;
    if (records && message != MCI_STATUS && message != MCI_GETDEVCAPS && message != MCI_INFO) mci_stop_recording(id);
    if (film && message != MCI_CLOSE && message != MCI_GETDEVCAPS && message != MCI_INFO && message != MCI_BREAK) return mci_film_command(id, film, message, flags, parms);
    MCIERROR error = MCIERR_SUCCESS;
    switch (message) {
    case MCI_CLOSE: return mci_do_close(id, flags, any);
    case MCI_PLAY: return mci_do_play(id, flags, parms);
    case MCI_SEEK: return mci_do_seek(id, flags, parms);
    case MCI_STATUS: return mci_do_status(id, flags, parms);
    case MCI_GETDEVCAPS: return mci_do_getdevcaps(id, flags, parms);
    case MCI_SET: return mci_do_set(id, flags, parms);
    case MCI_INFO: return mci_do_info(id, flags, parms);
    case MCI_STOP:
    case MCI_PAUSE:
    case MCI_RESUME: return mci_do_transport(id, message, flags, any);
    case MCI_RECORD: return mci_record(id, flags, parms); /* the end of it notifies */
    case MCI_SAVE: error = mci_save(id, parms ? ((const MCI_SAVE_PARMS *)parms)->lpfilename : NULL); break;
    case MCI_SETAUDIO: error = mci_do_volume(id, flags, parms); break;
    case MCI_DELETE:
        pthread_mutex_lock(&mci_mutex);
        d = mci_lookup(id);
        error = d ? mci_wave_delete(d, flags, parms) : MCIERR_INVALID_DEVICE_ID;
        pthread_mutex_unlock(&mci_mutex);
        break;
    case MCI_CUE: /* these begin at once anyway */
    case MCI_BREAK: break; /* the key only cancels a command that waits; there is no console here */
    default:
        mci_log("command 0x%x is not supported", (unsigned)message);
        return MCIERR_UNSUPPORTED_FUNCTION;
    }
    if (!error && flags & MCI_NOTIFY && any) mci_post_notify((HWND)(uintptr_t)any->dwCallback, MCI_NOTIFY_SUCCESSFUL, id);
    return error;
}
