/* No such synthesizer outside macOS. */
#include "midi_apple.h"

#include <stddef.h>

void *midi_apple_open(const char *bank, double rate) { return (void)bank, (void)rate, NULL; }
void midi_apple_close(void *synth) { (void)synth; }
void midi_apple_message(void *synth, uint8_t status, uint8_t first, uint8_t second) { (void)synth, (void)status, (void)first, (void)second; }
void midi_apple_exclusive(void *synth, const uint8_t *data, uint32_t bytes) { (void)synth, (void)data, (void)bytes; }
bool midi_apple_render(void *synth, float *left, float *right, uint32_t frames) { return (void)synth, (void)left, (void)right, (void)frames, false; }
