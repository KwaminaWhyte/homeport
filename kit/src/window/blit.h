/* What bitmap.c and blit.c share. */
#ifndef KIT_BLIT_H
#define KIT_BLIT_H

#include "window.h"
#include "../compat/gdi_internal.h"

bool kit_rop_without_source(DWORD rop);
/* Any raster operation, a point at a time, in the points of the bitmaps. Where the mask is 0 it is the other operation. */
BOOL kit_rop_blt(HDC dest, RECT area, HDC source, int sx, int sy, HBITMAP mask, int mx, int my, unsigned rop, unsigned other);
bool kit_point_shows(const GdiDC *dc, int x, int y); /* not outside the clip area */

#endif
