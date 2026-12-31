/* Compressed sound that macOS decodes for the audio codecs of msacm.h. No Windows types here: the Mac's headers use some of the same names.
 * codec_darwin.c has it; elsewhere there is none (codec_none.c). */
#ifndef KIT_CODEC_H
#define KIT_CODEC_H

#include <stddef.h>
#include <stdint.h>

typedef enum CodecKind { CODEC_GSM, CODEC_MP3 } CodecKind;
typedef struct Codec Codec;

enum { CODEC_MOST_FRAMES = 1152 }; /* that one packet gives */

Codec *codec_open(CodecKind kind, unsigned rate, unsigned channels); /* NULL when it is not to be had */
void codec_close(Codec *codec);
void codec_reset(Codec *codec);
/* One packet in, 16-bit frames out: 0 for the first ones of some kinds, below 0 when it is broken. `out` has room for CODEC_MOST_FRAMES. */
int codec_decode(Codec *codec, const uint8_t *packet, size_t bytes, int16_t *out);

#endif
