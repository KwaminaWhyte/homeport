/* What an MCI device of sound plays from: a wave in memory, and a song for the sequencer. */
#include "internal.h"
#include "mci.h"
#include "midi_song.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* -- Waves */

static uint32_t wave_read(MciDevice *d, uint8_t *out, uint32_t bytes, uint64_t end)
{
    if (d->position >= end) return 0;
    if (bytes > end - d->position) bytes = (uint32_t)(end - d->position);
    memcpy(out, d->data + d->position, bytes);
    d->position += bytes;
    return bytes;
}

static const MciSource wave_source = {MCI_DEVTYPE_WAVEFORM_AUDIO, "Wave audio", wave_read, NULL, NULL, NULL};

static bool wave_spec(MciDevice *d, const SDL_AudioSpec *spec)
{
    if ((spec->channels != 1 && spec->channels != 2) || spec->freq <= 0) return false;
    d->spec = *spec;
    d->block = SDL_AUDIO_BYTESIZE(spec->format) * (uint32_t)spec->channels;
    d->byte_rate = (uint32_t)spec->freq * d->block;
    return true;
}

MCIERROR mci_open_wave(MciDevice *d, const char *native)
{
    SDL_AudioSpec spec = {0};
    Uint32 bytes = 0;
    if (!SDL_LoadWAV(native, &spec, &d->data, &bytes) || !d->data || !bytes || !wave_spec(d, &spec)) return MCIERR_INVALID_FILE;
    d->source = &wave_source;
    d->bytes = bytes - bytes % d->block;
    d->time_format = MCI_FORMAT_MILLISECONDS;
    return MCIERR_SUCCESS;
}

bool mci_wave_format(MciDevice *d, WORD channels, DWORD rate, WORD bits)
{
    SDL_AudioSpec spec = {bits == 8 ? SDL_AUDIO_U8 : bits == 16 ? SDL_AUDIO_S16LE : bits == 32 ? SDL_AUDIO_S32LE : 0, channels, (int)rate};
    return spec.format && rate <= 384000 && wave_spec(d, &spec);
}

/* Nothing is in it yet. Until something is, `set` may change its format from this one. */
void mci_new_wave(MciDevice *d)
{
    mci_wave_format(d, 1, 11025, 8);
    d->source = &wave_source;
    d->is_new = true;
    d->time_format = MCI_FORMAT_MILLISECONDS;
}

/* -- Songs. Their sound is counted in bytes like all sound here, their places in the program's time format go by the song's tempos. */

enum { SONG_BLOCK = 2 * sizeof(float) };

typedef struct Song {
    MidiSong *song;
    MidiPlayer player;
    DWORD tempo, offset; /* tempo: 0 is the song's own */
    DWORD port;
} Song;

static uint32_t song_read(MciDevice *d, uint8_t *out, uint32_t bytes, uint64_t end)
{
    Song *s = d->media;
    uint32_t frames = bytes / SONG_BLOCK;
    if (d->position >= end) return 0;
    memset(out, 0, frames * SONG_BLOCK);
    const uint32_t got = midi_player_mix(&s->player, (float *)(void *)out, frames, (double)(end / SONG_BLOCK));
    d->position = (uint64_t)s->player.frame * SONG_BLOCK; /* not `got`: the tempo may have been set */
    if (got < frames || d->position >= end) { /* the last frame of a song can be a part of one */
        d->position = end;
        rr95_midi_synth_notes_off(s->player.synth);
    }
    return got * SONG_BLOCK;
}

static void song_seek(MciDevice *d)
{
    Song *s = d->media;
    midi_player_seek(&s->player, (double)(d->position / SONG_BLOCK));
}

static void song_tail(MciDevice *d, uint8_t *out, uint32_t bytes)
{
    Song *s = d->media;
    memset(out, 0, bytes);
    rr95_midi_synth_mix(s->player.synth, (float *)(void *)out, bytes / SONG_BLOCK);
}

static void song_close(MciDevice *d)
{
    Song *s = d->media;
    rr95_midi_synth_close(s->player.synth);
    midi_song_free(s->song);
    free(s);
}

static const MciSource song_source = {MCI_DEVTYPE_SEQUENCER, "MIDI Sequencer", song_read, song_seek, song_tail, song_close};

static bool song_is_smpte(const Song *s) { return (s->song->division & 0x8000) != 0; }
static unsigned smpte_rate(DWORD format) { return format == MCI_FORMAT_SMPTE_24 ? 24 : format == MCI_FORMAT_SMPTE_25 ? 25 : 30; }

static DWORD song_division(const Song *s)
{
    if (!song_is_smpte(s)) return MCI_SEQ_DIV_PPQN;
    switch (-(int8_t)(s->song->division >> 8)) {
    case 24: return MCI_SEQ_DIV_SMPTE_24;
    case 25: return MCI_SEQ_DIV_SMPTE_25;
    case 29: return MCI_SEQ_DIV_SMPTE_30DROP;
    default: return MCI_SEQ_DIV_SMPTE_30;
    }
}

MCIERROR mci_open_song(MciDevice *d, const char *native)
{
    size_t size = 0;
    void *data = SDL_LoadFile(native, &size);
    if (!data) return MCIERR_FILE_NOT_FOUND;
    MidiSong *song = midi_song_read(data, size);
    SDL_free(data);
    if (!song) return MCIERR_INVALID_FILE;
    Song *s = calloc(1, sizeof *s);
    if (!s) return midi_song_free(song), MCIERR_OUT_OF_MEMORY;
    s->song = song;
    s->port = MCI_SEQ_MAPPER;
    midi_player_start(&s->player, song, rr95_midi_synth_open(NULL));
    if (!s->player.synth) mci_log("no sounds for MIDI: \"%s\" plays silently", native);
    d->media = s;
    d->source = &song_source;
    d->spec = (SDL_AudioSpec){SDL_AUDIO_F32LE, 2, MIDI_RATE};
    d->block = SONG_BLOCK;
    d->byte_rate = MIDI_RATE * SONG_BLOCK;
    d->bytes = (uint64_t)ceil(song->frames) * SONG_BLOCK;
    static const DWORD smpte[] = {MCI_FORMAT_SMPTE_24, MCI_FORMAT_SMPTE_25, MCI_FORMAT_SMPTE_30DROP, MCI_FORMAT_SMPTE_30};
    d->time_format = song_is_smpte(s) ? smpte[song_division(s) - MCI_SEQ_DIV_SMPTE_24] : MCI_SEQ_FORMAT_SONGPTR;
    return MCIERR_SUCCESS;
}

/* A song pointer counts sixteenth notes; a SMPTE place is hour, minute, second and frame, a byte each from the lowest. */
bool mci_song_time(const MciDevice *d, DWORD value, uint64_t *bytes)
{
    if (d->source != &song_source) return false;
    const Song *s = d->media;
    double frame;
    if (d->time_format == MCI_SEQ_FORMAT_SONGPTR) {
        frame = midi_song_frame_of(s->song, (double)value * s->song->division / 4);
    } else if (d->time_format >= MCI_FORMAT_SMPTE_24 && d->time_format <= MCI_FORMAT_SMPTE_30DROP) {
        const double seconds = (value & 0xff) * 3600.0 + (value >> 8 & 0xff) * 60.0 + (value >> 16 & 0xff);
        frame = (seconds + (double)(value >> 24) / smpte_rate(d->time_format)) * MIDI_RATE;
    } else return false;
    *bytes = (uint64_t)llround(frame) * SONG_BLOCK;
    return true;
}

bool mci_song_value(const MciDevice *d, uint64_t bytes, DWORD *value)
{
    if (d->source != &song_source) return false;
    const Song *s = d->media;
    const double frame = (double)(bytes / SONG_BLOCK);
    if (d->time_format == MCI_SEQ_FORMAT_SONGPTR) {
        /* The end of the song and a place that was asked for lie a part of a frame beside their tick. */
        *value = (DWORD)floor(midi_song_tick_of(s->song, frame) * 4 / s->song->division + 0.001);
    } else if (d->time_format >= MCI_FORMAT_SMPTE_24 && d->time_format <= MCI_FORMAT_SMPTE_30DROP) {
        const unsigned rate = smpte_rate(d->time_format);
        const uint64_t all = (uint64_t)floor(frame * rate / MIDI_RATE + 0.001), seconds = all / rate;
        *value = (DWORD)(seconds / 3600 | (seconds / 60 % 60) << 8 | (seconds % 60) << 16 | (all % rate) << 24);
    } else return false;
    return true;
}

MCIERROR mci_song_status(const MciDevice *d, DWORD item, DWORD_PTR *result)
{
    const Song *s = d->media;
    switch (item) {
    case MCI_SEQ_STATUS_TEMPO: {
        if (s->tempo) return *result = s->tempo, MCIERR_SUCCESS;
        if (song_is_smpte(s)) return *result = (DWORD)-(int8_t)(s->song->division >> 8), MCIERR_SUCCESS; /* frames in a second */
        const double at = midi_song_tick_of(s->song, (double)(d->position / SONG_BLOCK));
        const double quarter = midi_song_frame_of(s->song, at + s->song->division) - midi_song_frame_of(s->song, at);
        return *result = quarter > 0 ? (DWORD)lround(60.0 * MIDI_RATE / quarter) : 120, MCIERR_SUCCESS;
    }
    case MCI_SEQ_STATUS_PORT: return *result = s->port, MCIERR_SUCCESS;
    case MCI_SEQ_STATUS_SLAVE: return *result = MCI_SEQ_FILE, MCIERR_SUCCESS;
    case MCI_SEQ_STATUS_MASTER: return *result = MCI_SEQ_NONE, MCIERR_SUCCESS;
    case MCI_SEQ_STATUS_OFFSET: return *result = s->offset, MCIERR_SUCCESS;
    case MCI_SEQ_STATUS_DIVTYPE: return *result = song_division(s), MCIERR_SUCCESS;
    default: return MCIERR_UNSUPPORTED_FUNCTION;
    }
}

/* A new tempo: the places stay those of the song's own time, and the player goes through them faster or slower. */
MCIERROR mci_song_set(MciDevice *d, DWORD_PTR flags, const MCI_SEQ_SET_PARMS *p)
{
    Song *s = d->media;
    if (flags & (MCI_SEQ_SET_SLAVE | MCI_SEQ_SET_MASTER)) return MCIERR_UNSUPPORTED_FUNCTION; /* another device as the clock */
    if (flags & MCI_SEQ_SET_TEMPO) {
        if (!p->dwTempo) return MCIERR_OUTOFRANGE;
        DWORD_PTR own = 0;
        s->tempo = 0;
        mci_song_status(d, MCI_SEQ_STATUS_TEMPO, &own);
        s->tempo = p->dwTempo;
        s->player.speed = own ? (double)p->dwTempo / (double)own : 1;
    }
    if (flags & MCI_SEQ_SET_PORT) s->port = p->dwPort; /* all lead to the one synthesizer */
    if (flags & MCI_SEQ_SET_OFFSET) s->offset = p->dwOffset;
    return MCIERR_SUCCESS;
}
