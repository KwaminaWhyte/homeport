/* The letters of a device context's font as flat shapes: for wglUseFontOutlines and D3DXCreateText. The lines come from
 * GetGlyphOutline, and the tessellator of Apple's GLU cuts them into triangles. */
#ifndef KIT_LETTERS_H
#define KIT_LETTERS_H

#include <stdbool.h>
#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Measures are parts of the font's height (its em square is 1), from the letter's place on the baseline, up and to the right. */
typedef struct KitLetter {
    POINTFLOAT *points;    /* the outlines, one closed row after the other. The letter is on the left of each line */
    int *rows, row_count;  /* how many points each has */
    POINTFLOAT *triangles; /* three points each, against the clock */
    int triangle_points;
    GLYPHMETRICSFLOAT metrics;
} KitLetter;
typedef struct KitLetters KitLetters;

/* deviation: how far the straight lines may be from the font's curves, as a part of its height. NULL when it is no font with outlines
 * or there is no tessellator. */
KitLetters *kit_letters_open(HDC dc, float deviation);
bool kit_letters_read(KitLetters *letters, WCHAR code, KitLetter *out); /* it stays until the next one is read */
void kit_letters_close(KitLetters *letters);
/* The direction of the side of an outline at one end of a line, out of the letter: round corners are smooth, sharp ones are not. */
POINTFLOAT kit_letter_normal(const POINTFLOAT *row, int count, int line, bool at_end);

#ifdef __cplusplus
}
#endif
#endif
