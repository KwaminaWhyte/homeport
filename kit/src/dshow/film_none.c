/* Where the kit has no film decoder. */
#include "film.h"

Film *film_open(const char *path, FilmFacts *facts) { (void)path, (void)facts; return NULL; }
void film_close(Film *film) { (void)film; }
bool film_seek(Film *film, double seconds) { (void)film, (void)seconds; return false; }
bool film_in_planes(Film *film) { (void)film; return false; }
bool film_picture(Film *film, double seconds, FilmPicture *out) { (void)film, (void)seconds, (void)out; return false; }
double film_next_picture(Film *film) { (void)film; return -1; }
size_t film_sound(Film *film, void *out, size_t size) { (void)film, (void)out, (void)size; return 0; }
void film_show(void *window, const FilmPicture *picture, double left, double top, double width, double height)
{
    (void)window, (void)picture, (void)left, (void)top, (void)width, (void)height;
}
