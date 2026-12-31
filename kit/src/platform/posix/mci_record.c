/* Recording to an MCI wave, its format, taking a part out of it, and saving it. What is recorded is kept beside the wave until the
 * recording ends, and is then put into it. */
#include "internal.h"
#include "mci.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { RECORD_BUFFERS = 4 };

struct MciRecorder {
    MCIDEVICEID id;
    HWAVEIN input;
    WAVEHDR headers[RECORD_BUFFERS];
    uint8_t *sound;
    size_t count, room, most; /* most: 0 is until it is stopped */
    uint64_t at;
    int next; /* the header that is filled next */
    bool overwrite, stop;
    pthread_t thread;
};

/* Under the mutex. */
static void keep(MciRecorder *r, const uint8_t *data, size_t bytes)
{
    if (r->most && bytes > r->most - r->count) bytes = r->most - r->count;
    if (r->count + bytes > r->room) {
        const size_t room = (r->count + bytes) * 2;
        uint8_t *more = realloc(r->sound, room);
        if (!more) return;
        r->sound = more, r->room = room;
    }
    memcpy(r->sound + r->count, data, bytes);
    r->count += bytes;
}

static void *record_main(void *user)
{
    MciRecorder *r = user;
    for (;;) {
        WAVEHDR *h = &r->headers[r->next];
        pthread_mutex_lock(&mci_mutex);
        const bool stop = r->stop;
        pthread_mutex_unlock(&mci_mutex);
        if (stop) break;
        if (!(*(volatile DWORD *)&h->dwFlags & WHDR_DONE)) {
            usleep(5000);
            continue;
        }
        pthread_mutex_lock(&mci_mutex);
        keep(r, (const uint8_t *)h->lpData, h->dwBytesRecorded);
        const bool full = r->most && r->count >= r->most;
        MciDevice *d = mci_lookup(r->id);
        if (d) d->position = r->at + r->count;
        if (full && d) mci_finish(d); /* the sound is put in when the next command comes */
        pthread_mutex_unlock(&mci_mutex);
        if (full) break;
        h->dwBytesRecorded = 0;
        h->dwFlags &= ~(DWORD)WHDR_DONE;
        waveInAddBuffer(r->input, h, sizeof *h);
        r->next = (r->next + 1) % RECORD_BUFFERS;
    }
    return NULL;
}

static void discard(MciRecorder *r)
{
    if (r->input) {
        waveInReset(r->input);
        for (int i = 0; i < RECORD_BUFFERS; ++i) {
            if (r->headers[i].dwFlags & WHDR_PREPARED) waveInUnprepareHeader(r->input, &r->headers[i], sizeof r->headers[i]);
        }
        waveInClose(r->input);
    }
    for (int i = 0; i < RECORD_BUFFERS; ++i) free(r->headers[i].lpData);
    free(r->sound);
    free(r);
}

/* Without the mutex. */
MCIERROR mci_record(MCIDEVICEID id, DWORD_PTR flags, const MCI_RECORD_PARMS *p)
{
    if ((flags & (MCI_FROM | MCI_TO)) && !p) return MCIERR_NULL_PARAMETER_BLOCK;
    MciRecorder *r = calloc(1, sizeof *r);
    if (!r) return MCIERR_OUT_OF_MEMORY;
    pthread_mutex_lock(&mci_mutex);
    MciDevice *d = mci_lookup(id);
    if (!d || d->type != MCI_DEVTYPE_WAVEFORM_AUDIO || !d->source) {
        pthread_mutex_unlock(&mci_mutex);
        free(r);
        return d ? MCIERR_UNSUPPORTED_FUNCTION : MCIERR_INVALID_DEVICE_ID;
    }
    r->id = id;
    r->at = flags & MCI_FROM ? mci_bytes_for(d, p->dwFrom) : d->position;
    const uint64_t to = flags & MCI_TO ? mci_bytes_for(d, p->dwTo) : 0;
    r->at -= r->at % d->block;
    r->overwrite = (flags & MCI_RECORD_OVERWRITE) != 0;
    if (r->at > d->bytes || (flags & MCI_TO && to <= r->at)) {
        pthread_mutex_unlock(&mci_mutex);
        free(r);
        return MCIERR_OUTOFRANGE;
    }
    r->most = flags & MCI_TO ? (size_t)(to - to % d->block - r->at) : 0;
    const WORD bits = (WORD)SDL_AUDIO_BITSIZE(d->spec.format);
    WAVEFORMATEX format = {SDL_AUDIO_ISFLOAT(d->spec.format) ? WAVE_FORMAT_IEEE_FLOAT : WAVE_FORMAT_PCM, (WORD)d->spec.channels, (DWORD)d->spec.freq,
                           d->byte_rate, (WORD)d->block, bits, 0};
    const DWORD part = (d->byte_rate / 20 / d->block + 1) * d->block; /* a twentieth of a second */
    pthread_mutex_unlock(&mci_mutex);
    MMRESULT error = waveInOpen(&r->input, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL);
    for (int i = 0; i < RECORD_BUFFERS && !error; ++i) {
        r->headers[i].lpData = malloc(part);
        r->headers[i].dwBufferLength = part;
        if (!r->headers[i].lpData) error = MMSYSERR_NOMEM;
        if (!error) error = waveInPrepareHeader(r->input, &r->headers[i], sizeof r->headers[i]);
        if (!error) error = waveInAddBuffer(r->input, &r->headers[i], sizeof r->headers[i]);
    }
    if (!error) error = waveInStart(r->input);
    if (error) {
        mci_log("nothing to record from (%u)", (unsigned)error);
        discard(r);
        return error == WAVERR_BADFORMAT ? MCIERR_WAVE_INPUTSUNSUITABLE : error == MMSYSERR_ALLOCATED ? MCIERR_WAVE_INPUTSINUSE : MCIERR_WAVE_INPUTSUNSUITABLE;
    }
    pthread_mutex_lock(&mci_mutex);
    if (!(d = mci_lookup(id)) || d->recorder) {
        pthread_mutex_unlock(&mci_mutex);
        discard(r);
        return MCIERR_INVALID_DEVICE_ID;
    }
    d->recorder = r;
    d->position = r->at;
    d->state = MCI_MODE_RECORD;
    d->notify_pending = (flags & MCI_NOTIFY) != 0;
    d->notify_window = d->notify_pending && p ? (HWND)(uintptr_t)p->dwCallback : NULL;
    const bool started = pthread_create(&r->thread, NULL, record_main, r) == 0;
    if (!started) d->recorder = NULL, d->state = MCI_MODE_STOP, d->notify_pending = false;
    pthread_mutex_unlock(&mci_mutex);
    if (!started) discard(r);
    return started ? MCIERR_SUCCESS : MCIERR_OUT_OF_MEMORY;
}

static void put_in(MciDevice *d, const MciRecorder *r)
{
    const uint64_t replaced = !r->overwrite ? 0 : r->count < d->bytes - r->at ? r->count : d->bytes - r->at;
    const uint64_t after = d->bytes - r->at - replaced, all = r->at + r->count + after;
    Uint8 *whole = SDL_malloc(all ? all : 1);
    if (!whole) return;
    if (r->at) memcpy(whole, d->data, r->at);
    if (r->count) memcpy(whole + r->at, r->sound, r->count);
    if (after) memcpy(whole + r->at + r->count, d->data + r->at + replaced, after);
    SDL_free(d->data);
    d->data = whole, d->bytes = d->play_end = all;
    d->position = r->at + r->count;
}

void mci_stop_recording(MCIDEVICEID id)
{
    pthread_mutex_lock(&mci_mutex);
    MciDevice *d = mci_lookup(id);
    MciRecorder *r = d ? d->recorder : NULL;
    if (r) r->stop = true;
    pthread_mutex_unlock(&mci_mutex);
    if (!r) return;
    pthread_join(r->thread, NULL);
    /* The buffers that were not full yet come back with what they have. */
    waveInReset(r->input);
    pthread_mutex_lock(&mci_mutex);
    for (int i = 0; i < RECORD_BUFFERS; ++i) {
        const WAVEHDR *h = &r->headers[(r->next + i) % RECORD_BUFFERS];
        if (h->dwFlags & WHDR_DONE) keep(r, (const uint8_t *)h->lpData, h->dwBytesRecorded);
    }
    d = mci_lookup(id);
    if (d && d->recorder == r) {
        put_in(d, r);
        d->recorder = NULL;
        if (d->state == MCI_MODE_RECORD) d->state = MCI_MODE_STOP;
    }
    pthread_mutex_unlock(&mci_mutex);
    discard(r);
}

/* -- The wave as a file */

static void number(uint8_t *at, uint32_t value, int bytes) { while (bytes--) *at++ = (uint8_t)value, value >>= 8; }

MCIERROR mci_save(MCIDEVICEID id, const char *file)
{
    char native[4096];
    pthread_mutex_lock(&mci_mutex);
    MciDevice *d = mci_lookup(id);
    MCIERROR error = !d ? MCIERR_INVALID_DEVICE_ID : d->type != MCI_DEVTYPE_WAVEFORM_AUDIO ? MCIERR_UNSUPPORTED_FUNCTION : MCIERR_SUCCESS;
    if (!error && (!file || !*file)) file = d->is_new ? NULL : d->file; /* where it came from */
    if (!error && !file) error = MCIERR_UNNAMED_RESOURCE;
    if (!error && (d->bytes > 0xffffff00u || !rr95_native_path(file, native, sizeof native))) error = MCIERR_FILE_NOT_SAVED;
    if (error) return pthread_mutex_unlock(&mci_mutex), error;
    uint8_t head[44] = "RIFF....WAVEfmt ";
    const uint32_t bytes = (uint32_t)d->bytes;
    number(head + 4, 36 + bytes + (bytes & 1), 4);
    number(head + 16, 16, 4);
    number(head + 20, SDL_AUDIO_ISFLOAT(d->spec.format) ? WAVE_FORMAT_IEEE_FLOAT : WAVE_FORMAT_PCM, 2);
    number(head + 22, (uint32_t)d->spec.channels, 2);
    number(head + 24, (uint32_t)d->spec.freq, 4);
    number(head + 28, d->byte_rate, 4);
    number(head + 32, d->block, 2);
    number(head + 34, SDL_AUDIO_BITSIZE(d->spec.format), 2);
    memcpy(head + 36, "data", 4);
    number(head + 40, bytes, 4);
    /* Beside it first: a full disk must not cost the wave that was there. */
    char beside[4096 + 16];
    snprintf(beside, sizeof beside, "%s.saving", native);
    FILE *f = fopen(beside, "wb");
    bool good = f && fwrite(head, 1, sizeof head, f) == sizeof head && fwrite(d->data ? d->data : head, 1, bytes, f) == bytes;
    if (good && bytes & 1) good = fputc(0, f) == 0;
    if (f) good = fclose(f) == 0 && good;
    good = good && rename(beside, native) == 0;
    if (!good && f) unlink(beside);
    if (good && d->is_new) {
        char *name = strdup(file);
        if (name) free(d->file), d->file = name, d->is_new = false;
    }
    pthread_mutex_unlock(&mci_mutex);
    return good ? MCIERR_SUCCESS : MCIERR_FILE_NOT_SAVED;
}

/* The format is fixed as soon as something is in the wave. Without a data rate or alignment of its own a setting takes the others along. */
MCIERROR mci_wave_set(MciDevice *d, DWORD_PTR flags, const MCI_WAVE_SET_PARMS *p)
{
    const DWORD_PTR about_format = MCI_WAVE_SET_FORMATTAG | MCI_WAVE_SET_CHANNELS | MCI_WAVE_SET_SAMPLESPERSEC | MCI_WAVE_SET_BITSPERSAMPLE |
                                   MCI_WAVE_SET_AVGBYTESPERSEC | MCI_WAVE_SET_BLOCKALIGN;
    if (flags & MCI_WAVE_INPUT && p->wInput != 0 && p->wInput != (UINT)WAVE_MAPPER && p->wInput >= waveInGetNumDevs()) return MCIERR_OUTOFRANGE;
    if (flags & MCI_WAVE_OUTPUT && p->wOutput != 0 && p->wOutput != (UINT)WAVE_MAPPER && p->wOutput >= waveOutGetNumDevs()) return MCIERR_OUTOFRANGE;
    if (!(flags & about_format)) return MCIERR_SUCCESS;
    if (!d->is_new || d->bytes || d->recorder) return MCIERR_NONAPPLICABLE_FUNCTION;
    if (flags & MCI_WAVE_SET_FORMATTAG && p->wFormatTag != WAVE_FORMAT_PCM) return MCIERR_WAVE_OUTPUTSUNSUITABLE;
    const WORD channels = flags & MCI_WAVE_SET_CHANNELS ? p->nChannels : (WORD)d->spec.channels;
    const DWORD rate = flags & MCI_WAVE_SET_SAMPLESPERSEC ? p->nSamplesPerSec : (DWORD)d->spec.freq;
    const WORD bits = flags & MCI_WAVE_SET_BITSPERSAMPLE ? p->wBitsPerSample : (WORD)SDL_AUDIO_BITSIZE(d->spec.format);
    return mci_wave_format(d, channels, rate, bits) ? MCIERR_SUCCESS : MCIERR_WAVE_OUTPUTSUNSUITABLE;
}

MCIERROR mci_wave_delete(MciDevice *d, DWORD_PTR flags, const MCI_PLAY_PARMS *p)
{
    if (d->type != MCI_DEVTYPE_WAVEFORM_AUDIO) return MCIERR_UNSUPPORTED_FUNCTION;
    if ((flags & (MCI_FROM | MCI_TO)) && !p) return MCIERR_NULL_PARAMETER_BLOCK;
    uint64_t from = flags & MCI_FROM ? mci_bytes_for(d, p->dwFrom) : d->position, to = flags & MCI_TO ? mci_bytes_for(d, p->dwTo) : d->bytes;
    from -= from % d->block, to -= to % d->block;
    if (from > to || to > d->bytes) return MCIERR_OUTOFRANGE;
    if (to > from) memmove(d->data + from, d->data + to, d->bytes - to);
    d->bytes -= to - from;
    d->play_end = d->bytes, d->position = from;
    return MCIERR_SUCCESS;
}
