/* Pictures with holes in them, as icons, cursors and image lists have. */
#ifndef KIT_PICTURE_H
#define KIT_PICTURE_H

#include "window.h"

/* With `alpha` the colors alone say what shows, and `clear` is only kept. Without it a point shows the picture's color where
 * `clear` is 0; elsewhere the color turns the ground's bits round, and black leaves it. */
typedef struct KitPicture {
    int width, height;
    bool alpha;      /* the colors' highest byte says how much of the ground they cover */
    uint32_t *color; /* 0xAARRGGBB */
    uint8_t *clear;
} KitPicture;

typedef struct KitPictureUse {
    bool mask, image;  /* the two halves of the work, which a program may ask for one by one */
    COLORREF blend;    /* mixed into the picture's colors */
    int part;          /* so many of 256 parts of it */
} KitPictureUse;

bool kit_picture_new(KitPicture *picture, int width, int height); /* all of it a hole */
void kit_picture_free(KitPicture *picture);
/* Copies a bitmap's points to a place in the picture. A mask bitmap, or a color, says where the holes are; neither: there are none. */
bool kit_picture_take(KitPicture *picture, int x, int y, HBITMAP color, HBITMAP mask, const COLORREF *key);
void kit_picture_draw(HDC dc, RECT to, const KitPicture *picture, RECT from, KitPictureUse use); /* `to` in the DC's own coordinates */
HBITMAP kit_picture_color(const KitPicture *picture); /* what a bitmap of it would be, with black in the holes */
HBITMAP kit_picture_mask(const KitPicture *picture);  /* white in the holes */

/* icons.c */
const KitPicture *kit_icon_picture(HICON icon); /* NULL: no such icon */
HICON kit_icon_from(const KitPicture *picture, RECT part, const POINT *hot); /* a copy; no hot spot: an icon, not a cursor */
void kit_show_cursor_shape(HCURSOR cursor);
uint32_t kit_cursor_point(const KitPicture *picture, size_t at); /* 0xAARRGGBB, as the Mac's pointer has it */
HICON kit_load_icon(HINSTANCE instance, LPCSTR name, bool cursor, int width, int height); /* a size of 0: that of the first in the group */
HICON kit_icon_file(LPCSTR name, int width, int height);

#endif
