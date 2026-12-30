/* The file with fonts that were drawn on Windows, as gdi_fonts.h describes it, and the line of text that names one. */
#include "gdi_fonts.h"

#include <lzma.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t get32(const uint8_t *in) { return (uint32_t)in[0] | (uint32_t)in[1] << 8 | (uint32_t)in[2] << 16 | (uint32_t)in[3] << 24; }

void gdi_write_key(uint8_t *out, const GdiFontKey *key)
{
    const RRGdiLogFont *log = &key->log;
    memset(out, 0, GDI_RECORD_KEY);
    put32(out, (uint32_t)log->height);
    put32(out + 4, (uint32_t)log->width);
    put32(out + 8, (uint32_t)log->escapement);
    put32(out + 12, (uint32_t)log->orientation);
    put32(out + 16, (uint32_t)log->weight);
    out[20] = log->italic;
    out[21] = log->underline;
    out[22] = log->strike_out;
    out[23] = log->char_set;
    out[24] = log->out_precision;
    out[25] = log->clip_precision;
    out[26] = log->quality;
    out[27] = log->pitch_and_family;
    memcpy(out + 28, log->face, RR_GDI_FACE_BYTES);
    out[59] = 0;
    out[60] = key->quality_class;
    put32(out + 64, (uint32_t)key->scale_num);
    put32(out + 68, (uint32_t)key->scale_den);
}

bool gdi_read_key(const uint8_t *in, GdiFontKey *key)
{
    memset(key, 0, sizeof *key);
    RRGdiLogFont *log = &key->log;
    log->height = (int32_t)get32(in);
    log->width = (int32_t)get32(in + 4);
    log->escapement = (int32_t)get32(in + 8);
    log->orientation = (int32_t)get32(in + 12);
    log->weight = (int32_t)get32(in + 16);
    log->italic = in[20];
    log->underline = in[21];
    log->strike_out = in[22];
    log->char_set = in[23];
    log->out_precision = in[24];
    log->clip_precision = in[25];
    log->quality = in[26];
    log->pitch_and_family = in[27];
    memcpy(log->face, in + 28, RR_GDI_FACE_BYTES);
    log->face[RR_GDI_FACE_BYTES - 1] = 0;
    key->quality_class = in[60];
    key->scale_num = (int32_t)get32(in + 64);
    key->scale_den = (int32_t)get32(in + 68);
    return key->quality_class <= GDI_SYSTEM && key->scale_num > 0 && key->scale_den > 0;
}

void gdi_write_metrics(uint8_t *out, const RRGdiTextMetrics *tm)
{
    const int32_t values[11] = {tm->height, tm->ascent, tm->descent, tm->internal_leading, tm->external_leading,
                                tm->ave_char_width, tm->max_char_width, tm->weight, tm->overhang,
                                tm->digitized_aspect_x, tm->digitized_aspect_y};
    memset(out, 0, GDI_TM_BYTES);
    for (int i = 0; i < 11; ++i) put32(out + i * 4, (uint32_t)values[i]);
    const uint8_t bytes[9] = {tm->first_char, tm->last_char, tm->default_char, tm->break_char, tm->italic,
                              tm->underlined, tm->struck_out, tm->pitch_and_family, tm->char_set};
    memcpy(out + 44, bytes, 9);
}

void gdi_read_metrics(const uint8_t *in, RRGdiTextMetrics *tm)
{
    int32_t *values[11] = {&tm->height, &tm->ascent, &tm->descent, &tm->internal_leading, &tm->external_leading,
                           &tm->ave_char_width, &tm->max_char_width, &tm->weight, &tm->overhang,
                           &tm->digitized_aspect_x, &tm->digitized_aspect_y};
    for (int i = 0; i < 11; ++i) *values[i] = (int32_t)get32(in + i * 4);
    uint8_t *bytes[9] = {&tm->first_char, &tm->last_char, &tm->default_char, &tm->break_char, &tm->italic,
                         &tm->underlined, &tm->struck_out, &tm->pitch_and_family, &tm->char_set};
    for (int i = 0; i < 9; ++i) *bytes[i] = in[44 + i];
}

size_t gdi_encode_cells(const uint8_t *cells, size_t count, uint8_t *out)
{
    size_t n = 0;
    for (size_t i = 0; i < count;) {
        uint8_t value = cells[i] & 15;
        size_t run = 1;
        while (i + run < count && run < 16 && (cells[i + run] & 15) == value) ++run;
        if (out) out[n] = (uint8_t)(value << 4 | (run - 1));
        ++n;
        i += run;
    }
    return n;
}

bool gdi_decode_cells(const uint8_t *in, size_t size, uint8_t *cells, size_t count)
{
    size_t at = 0;
    for (size_t i = 0; i < size; ++i) {
        size_t run = (size_t)(in[i] & 15) + 1;
        if (run > count - at) return false;
        memset(cells + at, in[i] >> 4, run);
        at += run;
    }
    return at == count;
}

void gdi_format_key(const GdiFontKey *key, char *out, size_t size)
{
    const RRGdiLogFont *f = &key->log;
    snprintf(out, size, "%s|%ld|%ld|%ld|%ld|%ld|%u|%u|%u|%u|%u|%u|%u|%u|%u|%ld/%ld", f->face, (long)f->height,
             (long)f->width, (long)f->escapement, (long)f->orientation, (long)f->weight, f->italic, f->underline,
             f->strike_out, f->char_set, f->out_precision, f->clip_precision, f->quality, f->pitch_and_family,
             key->quality_class, (long)key->scale_num, (long)key->scale_den);
}

bool gdi_parse_key(const char *line, GdiFontKey *key)
{
    memset(key, 0, sizeof *key);
    const char *bar = strchr(line, '|');
    if (!bar || bar == line || bar - line >= RR_GDI_FACE_BYTES) return false;
    memcpy(key->log.face, line, (size_t)(bar - line));
    long v[15], num, den;
    unsigned u[9];
    if (sscanf(bar + 1, "%ld|%ld|%ld|%ld|%ld|%u|%u|%u|%u|%u|%u|%u|%u|%u|%ld/%ld", &v[0], &v[1], &v[2], &v[3], &v[4],
               &u[0], &u[1], &u[2], &u[3], &u[4], &u[5], &u[6], &u[7], &u[8], &num, &den) != 16)
        return false;
    RRGdiLogFont *f = &key->log;
    f->height = (int32_t)v[0];
    f->width = (int32_t)v[1];
    f->escapement = (int32_t)v[2];
    f->orientation = (int32_t)v[3];
    f->weight = (int32_t)v[4];
    f->italic = (uint8_t)u[0];
    f->underline = (uint8_t)u[1];
    f->strike_out = (uint8_t)u[2];
    f->char_set = (uint8_t)u[3];
    f->out_precision = (uint8_t)u[4];
    f->clip_precision = (uint8_t)u[5];
    f->quality = (uint8_t)u[6];
    f->pitch_and_family = (uint8_t)u[7];
    key->quality_class = (uint8_t)u[8];
    key->scale_num = (int32_t)num;
    key->scale_den = (int32_t)den;
    return key->quality_class <= GDI_SYSTEM && num > 0 && den > 0;
}

bool gdi_unpack_fonts(uint8_t **data, size_t *size)
{
    if (*size < 8 || memcmp(*data, "RR95XZ01", 8)) return true;
    if (*size <= 12) return false;
    size_t length = get32(*data + 8);
    if (length < GDI_BAKED_HEADER || length >= (64u << 20)) return false;
    uint8_t *raw = malloc(length);
    if (!raw) return false;
    uint64_t limit = 32u << 20;
    size_t input = 12, output = 0;
    if (lzma_stream_buffer_decode(&limit, 0, NULL, *data, &input, *size, raw, &output, length) != LZMA_OK ||
        input != *size || output != length) {
        free(raw);
        return false;
    }
    free(*data);
    *data = raw;
    *size = length;
    return true;
}
