/* Standard MIDI Files, after the MIDI Association's description of them: MThd says the division, each MTrk is a list of events with the
 * ticks between them. Formats 0 and 1 play all tracks together; those of format 2 follow each other. */
#include "midi_song.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct Reader { const uint8_t *at, *end; } Reader;

static uint32_t big(const uint8_t *p, int bytes)
{
    uint32_t value = 0;
    while (bytes--) value = value << 8 | *p++;
    return value;
}
static bool variable(Reader *r, uint32_t *out)
{
    *out = 0;
    for (int i = 0; i < 4 && r->at < r->end; ++i) {
        *out = *out << 7 | (*r->at & 0x7f);
        if (!(*r->at++ & 0x80)) return true;
    }
    return false;
}

static bool more_room(void **data, size_t *room, size_t needed, size_t each)
{
    if (needed <= *room) return true;
    size_t next = *room ? *room * 2 : 256;
    while (next < needed) next *= 2;
    void *bigger = realloc(*data, next * each);
    if (!bigger) return false;
    *data = bigger, *room = next;
    return true;
}

MidiSong *midi_song_new(uint32_t division)
{
    MidiSong *song = calloc(1, sizeof *song);
    if (song) song->division = division ? division : 96, song->tracks = 1;
    return song;
}

void midi_song_free(MidiSong *song)
{
    if (!song) return;
    free(song->events);
    free(song->bytes);
    free(song);
}

bool midi_song_add(MidiSong *song, uint32_t tick, uint32_t message, uint32_t value)
{
    if (!more_room((void **)&song->events, &song->room, song->count + 1, sizeof *song->events)) return false;
    song->events[song->count++] = (MidiEvent){.tick = tick, .message = message, .value = value};
    return true;
}

bool midi_song_add_long(MidiSong *song, uint32_t tick, const uint8_t *data, uint32_t length)
{
    if (!more_room((void **)&song->bytes, &song->bytes_room, song->bytes_count + length, 1)) return false;
    memcpy(song->bytes + song->bytes_count, data, length);
    if (!midi_song_add(song, tick, MIDI_EVENT_LONG, (uint32_t)song->bytes_count)) return false;
    song->events[song->count - 1].length = length;
    song->bytes_count += length;
    return true;
}

static double frames_in_a_tick(uint32_t division, uint32_t tempo)
{
    if (!(division & 0x8000)) return (double)tempo * MIDI_RATE / (1e6 * division);
    const int pictures = 256 - (int)(division >> 8 & 255), ticks = division & 255; /* SMPTE time */
    return MIDI_RATE / ((pictures == 29 ? 30000.0 / 1001 : pictures) * (ticks ? ticks : 1));
}

/* Events of one time stay in their order: a sort that moves equal ones would play a note before its instrument is set. */
static void sort(MidiEvent *events, MidiEvent *spare, size_t count)
{
    const size_t half = count / 2;
    if (count < 2) return;
    sort(events, spare, half), sort(events + half, spare, count - half);
    memcpy(spare, events, half * sizeof *events);
    for (size_t a = 0, b = half, to = 0; a < half; ++to) events[to] = b < count && events[b].tick < spare[a].tick ? events[b++] : spare[a++];
}

void midi_song_finish(MidiSong *song, uint32_t last_tick)
{
    MidiEvent *spare = malloc((song->count / 2 + 1) * sizeof *spare);
    if (spare) sort(song->events, spare, song->count);
    free(spare);
    double each = frames_in_a_tick(song->division, MIDI_FIRST_TEMPO), frame = 0;
    uint32_t tick = 0;
    for (size_t i = 0; i < song->count; ++i) {
        MidiEvent *e = &song->events[i];
        frame += (e->tick - tick) * each, tick = e->tick, e->frame = frame;
        if (e->message == MIDI_EVENT_TEMPO) each = frames_in_a_tick(song->division, e->value);
    }
    song->last_tick = last_tick > tick ? last_tick : tick;
    song->frames = frame + (song->last_tick - tick) * each;
}

double midi_song_frame_of(const MidiSong *song, double tick)
{
    double each = frames_in_a_tick(song->division, MIDI_FIRST_TEMPO), frame = 0, at = 0;
    for (size_t i = 0; i < song->count && song->events[i].tick <= tick; ++i) {
        const MidiEvent *e = &song->events[i];
        if (e->message == MIDI_EVENT_TEMPO) each = frames_in_a_tick(song->division, e->value), frame = e->frame, at = e->tick;
    }
    return frame + (tick - at) * each;
}

double midi_song_tick_of(const MidiSong *song, double frame)
{
    double each = frames_in_a_tick(song->division, MIDI_FIRST_TEMPO), start = 0, at = 0;
    for (size_t i = 0; i < song->count && song->events[i].frame <= frame; ++i) {
        const MidiEvent *e = &song->events[i];
        if (e->message == MIDI_EVENT_TEMPO) each = frames_in_a_tick(song->division, e->value), start = e->frame, at = e->tick;
    }
    return at + (frame - start) / each;
}

/* One track from this tick on; gives the tick of its end. */
static bool read_track(MidiSong *song, Reader r, uint32_t start, uint32_t *end)
{
    uint32_t tick = start, delta, length;
    uint8_t running = 0;
    while (r.at < r.end) {
        if (!variable(&r, &delta)) break;
        if (delta > UINT32_MAX / 2 - tick) return false;
        tick += delta;
        if (r.at == r.end) break;
        const uint8_t status = *r.at & 0x80 ? *r.at++ : running;
        if (status == 0xff) {
            if (r.at == r.end) break;
            const uint8_t kind = *r.at++;
            if (!variable(&r, &length) || length > (size_t)(r.end - r.at)) break;
            if (kind == 0x51 && length >= 3 && big(r.at, 3) && !midi_song_add(song, tick, MIDI_EVENT_TEMPO, big(r.at, 3))) return false;
            r.at += length;
            if (kind == 0x2f) break;
        } else if (status == 0xf0 || status == 0xf7) {
            if (!variable(&r, &length) || length > (size_t)(r.end - r.at)) break;
            if (status == 0xf0 && length && r.at[length - 1] == 0xf7) {
                uint8_t *whole = malloc((size_t)length + 1);
                if (!whole) return false;
                whole[0] = 0xf0, memcpy(whole + 1, r.at, length);
                const bool added = midi_song_add_long(song, tick, whole, length + 1);
                free(whole);
                if (!added) return false;
            }
            r.at += length, running = 0;
        } else if (status >= 0x80 && status < 0xf0) {
            const int bytes = (status & 0xe0) == 0xc0 ? 1 : 2;
            if (r.end - r.at < bytes) break;
            running = status;
            if (!midi_song_add(song, tick, status | (r.at[0] & 0x7fu) << 8 | (bytes == 2 ? (r.at[1] & 0x7fu) << 16 : 0), 0)) return false;
            r.at += bytes;
        } else break; /* what is broken is played as far as it goes */
    }
    *end = tick;
    return true;
}

MidiSong *midi_song_read(const void *data, size_t size)
{
    Reader r = {data, (const uint8_t *)data + size};
    if (size >= 12 && !memcmp(r.at, "RIFF", 4) && !memcmp(r.at + 8, "RMID", 4)) {
        const uint8_t *found = NULL;
        for (r.at += 12; !found && r.end - r.at >= 8;) {
            const uint32_t length = r.at[4] | r.at[5] << 8 | r.at[6] << 16 | (uint32_t)r.at[7] << 24;
            const bool wanted = !memcmp(r.at, "data", 4);
            r.at += 8;
            if (length > (size_t)(r.end - r.at)) { if (!wanted) return NULL; }
            else if (wanted) r.end = r.at + length;
            if (wanted) found = r.at;
            else r.at += length + (length & 1 && length < (size_t)(r.end - r.at));
        }
        if (!found) return NULL;
        size = (size_t)(r.end - r.at);
    }
    if (size < 14 || memcmp(r.at, "MThd", 4) || big(r.at + 4, 4) < 6 || big(r.at + 4, 4) > size - 8) return NULL;
    MidiSong *song = midi_song_new(big(r.at + 12, 2));
    if (!song) return NULL;
    song->format = big(r.at + 8, 2);
    r.at += 8 + big(r.at + 4, 4);
    uint32_t last = 0, tracks = 0;
    while (r.end - r.at >= 8) {
        uint32_t length = big(r.at + 4, 4), end = 0;
        const bool track = !memcmp(r.at, "MTrk", 4);
        r.at += 8;
        if (length > (size_t)(r.end - r.at)) length = (uint32_t)(r.end - r.at); /* cut off */
        if (track) {
            if (!read_track(song, (Reader){r.at, r.at + length}, song->format == 2 ? last : 0, &end)) return midi_song_free(song), NULL;
            last = end > last ? end : last, ++tracks;
        }
        r.at += length;
    }
    if (!tracks) return midi_song_free(song), NULL;
    song->tracks = tracks;
    midi_song_finish(song, last);
    return song;
}

void midi_player_start(MidiPlayer *player, const MidiSong *song, MidiSynth *synth)
{
    *player = (MidiPlayer){song, synth, 0, 0, 1};
}

static void play(MidiPlayer *player, const MidiEvent *e)
{
    if (e->message == MIDI_EVENT_LONG) rr95_midi_synth_long(player->synth, player->song->bytes + e->value, e->length);
    else if (e->message != MIDI_EVENT_TEMPO) rr95_midi_synth_short(player->synth, e->message);
}

void midi_player_seek(MidiPlayer *player, double frame)
{
    const MidiSong *song = player->song;
    rr95_midi_synth_reset(player->synth);
    player->frame = frame;
    for (player->next = 0; player->next < song->count && song->events[player->next].frame < frame; ++player->next) {
        const MidiEvent *e = &song->events[player->next];
        if ((e->message & 0xe0) != 0x80 || e->message == MIDI_EVENT_TEMPO) play(player, e);
    }
}

uint32_t midi_player_mix(MidiPlayer *player, float *stereo, uint32_t frames, double end)
{
    const MidiSong *song = player->song;
    uint32_t played = 0;
    while (played < frames) {
        double next = end;
        while (player->next < song->count && song->events[player->next].frame < player->frame + player->speed / 2 && song->events[player->next].frame < end)
            play(player, &song->events[player->next++]);
        if (player->next < song->count) next = fmin(next, song->events[player->next].frame);
        if (player->frame + player->speed / 2 >= end) break;
        const double wait = ceil((next - player->frame) / player->speed - 0.5);
        const uint32_t part = wait < 1 ? 1 : wait < frames - played ? (uint32_t)wait : frames - played;
        rr95_midi_synth_mix(player->synth, stereo + played * 2, part);
        player->frame += part * player->speed, played += part;
    }
    return played;
}
