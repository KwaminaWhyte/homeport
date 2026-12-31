/* What acm.c needs to know of two public formats: G.711 (ITU-T) and the header of an MP3 packet (ISO 11172-3 and 13818-3). */
#ifndef KIT_ACM_LAWS_H
#define KIT_ACM_LAWS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* So many samples from one byte each to 16 bits, or the other way when it packs. */
void kit_law_convert(bool a_law, bool packs, const uint8_t *in, uint8_t *out, size_t samples);
/* The length of the packet whose four first bytes these are; 0 when they begin none of this rate. */
size_t mp3_packet(const uint8_t *head, uint32_t rate);

#endif
