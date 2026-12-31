/* Where the kit has no decoder for compressed sound. */
#include "codec.h"

Codec *codec_open(CodecKind kind, unsigned rate, unsigned channels) { (void)kind, (void)rate, (void)channels; return NULL; }
void codec_close(Codec *codec) { (void)codec; }
void codec_reset(Codec *codec) { (void)codec; }
int codec_decode(Codec *codec, const uint8_t *packet, size_t bytes, int16_t *out) { (void)codec, (void)packet, (void)bytes, (void)out; return -1; }
