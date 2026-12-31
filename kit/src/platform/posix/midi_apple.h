/* macOS's own MIDI synthesizer. Compiled without the kit's flags: the Mac's headers and the Windows ones cannot meet in one file. */
#ifndef RR95_POSIX_MIDI_APPLE_H
#define RR95_POSIX_MIDI_APPLE_H

#include <stdbool.h>
#include <stdint.h>

enum { MIDI_APPLE_PART = 512 }; /* the most frames of one midi_apple_render */

void *midi_apple_open(const char *bank, double rate); /* NULL: the sounds of macOS */
void midi_apple_close(void *synth);
void midi_apple_message(void *synth, uint8_t status, uint8_t first, uint8_t second);
void midi_apple_exclusive(void *synth, const uint8_t *data, uint32_t bytes);
bool midi_apple_render(void *synth, float *left, float *right, uint32_t frames);

#endif
