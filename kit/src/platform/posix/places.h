/* What a program keeps outside its own folder: see places.c. The names are the Mac's. None of these changes errno. */
#ifndef KIT_PLACES_H
#define KIT_PLACES_H

void rr95_place_folder(const char *native); /* the program made it, or asked for it and it was there */
void rr95_place_file(const char *native);   /* the program opened it to write, or moved or copied something to it */
void rr95_place_chosen(const char *native); /* the player chose it in a dialog: it is not one of the program's */

#endif
