/* A General MIDI synthesizer: FluidSynth when a SoundFont is there, else macOS's own with the sounds that every Mac has. */
#ifndef RR95_POSIX_MIDI_SYNTH_H
#define RR95_POSIX_MIDI_SYNTH_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { MIDI_RATE = 44100, MIDI_CHANNELS = 16 };

typedef struct MidiSynth MidiSynth;

/* `bank` is the Mac's path of an .sf2 or .dls file, NULL for the General MIDI sounds. NULL when there is nothing to play with. */
MidiSynth *rr95_midi_synth_open(const char *bank);
void rr95_midi_synth_close(MidiSynth *synth);
/* These do nothing with a NULL synthesizer. Any thread may call them. */
void rr95_midi_synth_short(MidiSynth *synth, uint32_t message);
void rr95_midi_synth_long(MidiSynth *synth, const uint8_t *data, uint32_t bytes); /* one whole F0 ... F7 */
void rr95_midi_synth_reset(MidiSynth *synth); /* as after opening */
void rr95_midi_synth_notes_off(MidiSynth *synth);
void rr95_midi_synth_mix(MidiSynth *synth, float *stereo, uint32_t frames); /* added to what is there */

#ifdef __cplusplus
}
#endif

#endif
