/* A Standard MIDI File (.mid, or .rmi: the same in a RIFF file) and a player for it. Times are frames at MIDI_RATE. */
#ifndef RR95_POSIX_MIDI_SONG_H
#define RR95_POSIX_MIDI_SONG_H

#include "midi_synth.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct MidiEvent {
    uint32_t tick;
    uint32_t message; /* a short one as midiOutShortMsg takes it; or 0xf0, 0xff51: a tempo */
    uint32_t value;   /* where the long one is in `bytes`, or the microseconds of a quarter note */
    uint32_t length;
    double frame;     /* its time, with all tempos before it */
} MidiEvent;

typedef struct MidiSong {
    MidiEvent *events;
    size_t count, room;
    uint8_t *bytes;
    size_t bytes_count, bytes_room;
    uint32_t division, format, tracks, last_tick;
    double frames; /* to the end of the longest track */
} MidiSong;

enum { MIDI_EVENT_LONG = 0xf0, MIDI_EVENT_TEMPO = 0xff51, MIDI_FIRST_TEMPO = 500000 };

MidiSong *midi_song_read(const void *data, size_t size); /* NULL when it is no such file */
void midi_song_free(MidiSong *song);
/* For songs made by other means: events in any order, then `midi_song_finish`. */
MidiSong *midi_song_new(uint32_t division);
bool midi_song_add(MidiSong *song, uint32_t tick, uint32_t message, uint32_t value);
bool midi_song_add_long(MidiSong *song, uint32_t tick, const uint8_t *data, uint32_t length);
void midi_song_finish(MidiSong *song, uint32_t last_tick);
double midi_song_frame_of(const MidiSong *song, double tick);
double midi_song_tick_of(const MidiSong *song, double frame);

typedef struct MidiPlayer {
    const MidiSong *song;
    MidiSynth *synth;
    size_t next;
    double frame, speed; /* 1: as the song says */
} MidiPlayer;

void midi_player_start(MidiPlayer *player, const MidiSong *song, MidiSynth *synth);
/* To a moment. The instruments, controllers and so on are set as if all before it had been played, without its notes. */
void midi_player_seek(MidiPlayer *player, double frame);
/* Adds the sound, and plays on to `end` at most. Gives how many frames were played, fewer than asked at the end. */
uint32_t midi_player_mix(MidiPlayer *player, float *stereo, uint32_t frames, double end);

#ifdef __cplusplus
}
#endif

#endif
