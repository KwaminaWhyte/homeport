#include "acm_laws.h"

#include <string.h>

/* Both laws: a sign, three bits that say which of eight ranges, and four for the place in it. A-law keeps its bytes with every other bit
 * turned over, mu-law with all of them. */
static int from_a_law(uint8_t code)
{
    code ^= 0x55;
    const int range = code >> 4 & 7, place = (code & 15) << 4;
    const int value = range ? (place + 0x108) << (range - 1) : place + 8;
    return code & 0x80 ? value : -value;
}
static int from_mu_law(uint8_t code)
{
    code = (uint8_t)~code;
    const int value = ((((code & 15) << 3) + 0x84) << (code >> 4 & 7)) - 0x84;
    return code & 0x80 ? -value : value;
}

static int range_of(int value, int first) /* first is where the second range begins */
{
    int range = 0;
    for (; range < 7 && value >= first << range; ++range) {}
    return range;
}
static uint8_t to_a_law(int value)
{
    const bool above = value >= 0;
    if (!above) value = -value - 1;
    const int range = range_of(value, 0x100);
    return (uint8_t)(((above ? 0x80 : 0) | range << 4 | (value >> (range ? range + 3 : 4) & 15)) ^ 0x55);
}
static uint8_t to_mu_law(int value)
{
    const bool below = value < 0;
    value = (below ? -value : value) + 0x84;
    if (value > 0x7fff) value = 0x7fff;
    const int range = range_of(value, 0x100);
    return (uint8_t)~((below ? 0x80 : 0) | range << 4 | (value >> (range + 3) & 15));
}

void kit_law_convert(bool a_law, bool packs, const uint8_t *in, uint8_t *out, size_t samples)
{
    for (size_t i = 0; i < samples; ++i) {
        int16_t sample;
        if (packs) memcpy(&sample, in + i * 2, 2), out[i] = a_law ? to_a_law(sample) : to_mu_law(sample);
        else sample = (int16_t)(a_law ? from_a_law(in[i]) : from_mu_law(in[i])), memcpy(out + i * 2, &sample, 2);
    }
}

size_t mp3_packet(const uint8_t *head, uint32_t rate)
{
    static const uint16_t kilobits[2][16] = {{0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0}, {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0}};
    static const uint32_t rates[3] = {44100, 48000, 32000};
    const int version = head[1] >> 3 & 3, place = head[2] >> 2 & 3; /* 3 is MPEG-1, 2 is MPEG-2, 0 is what goes below it */
    if (head[0] != 0xff || head[1] < 0xe0 || version == 1 || (head[1] >> 1 & 3) != 1 || place == 3) return 0;
    const uint32_t its = rates[place] >> (version == 3 ? 0 : version == 2 ? 1 : 2), bits = kilobits[version != 3][head[2] >> 4];
    if (its != rate || !bits) return 0;
    return (version == 3 ? 144 : 72) * bits * 1000 / its + (head[2] >> 1 & 1);
}
