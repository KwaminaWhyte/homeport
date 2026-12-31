/* A film file as pictures and sound. film_darwin.m reads it with macOS; elsewhere no film opens.
 * No Windows types here: the Mac's own headers use some of the same names. */
#ifndef KIT_FILM_H
#define KIT_FILM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { FILM_RATE = 48000, FILM_CHANNELS = 2 }; /* the sound always comes as 16-bit samples like this */

typedef struct Film Film;
typedef struct FilmFacts { int width, height; double seconds, picture_seconds; bool picture, sound; uint32_t picture_kind; bool old_colors; } FilmFacts; /* the kind: four letters, or 0; the colors: BT.601, not BT.709 */
typedef struct FilmPicture {
    const uint8_t *pixels; /* blue, green, red, unused; or the light alone, after film_in_planes */
    int width, height, stride;
    const uint8_t *colors; /* then: two numbers for each four pixels */
    int colors_stride;
} FilmPicture;

Film *film_open(const char *path, FilmFacts *facts); /* NULL when it cannot be read */
void film_close(Film *film);
bool film_seek(Film *film, double seconds);
bool film_in_planes(Film *film); /* pictures as NV12 from here on, and from the beginning; false when it has none like that */
/* The newest picture up to that moment, good until the next call. False when the last one still stands. */
bool film_picture(Film *film, double seconds, FilmPicture *out);
double film_next_picture(Film *film); /* when it is due; below 0 after the last one */
size_t film_sound(Film *film, void *out, size_t size); /* 0 at the end */

/* Over a window that Direct3D draws on. The place is in parts of the window. NULL takes the film away. */
void film_show(void *window, const FilmPicture *picture, double left, double top, double width, double height);

#ifdef __cplusplus
}
#endif

#endif
