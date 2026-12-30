/* Letters that the kit's own font files lack: those of the program's code page, from the Mac's fonts. Only for programs whose page
 * is not 1252. */
#ifndef RR95_COMPAT_GDI_PAGE_FONTS_H
#define RR95_COMPAT_GDI_PAGE_FONTS_H

#include "../platform/posix/code_page.h"
#include "gdi_native.h"
#include "gdi_truetype.h"

/* A font of the Windows in Japanese, Chinese or Korean. In all of them the em is the whole cell. */
typedef struct GdiPageFace {
    unsigned page;
    const char *name, *own_name; /* in UTF-8 */
    bool fixed, serif;           /* fixed: a letter of two bytes is as wide as two of one byte */
    double ascent;               /* of the em */
} GdiPageFace;

/* The face that a font asks for, or that Windows would give it. NULL for a western one, and for a page with one byte for each letter. */
const GdiPageFace *gdi_page_face(const RRGdiLogFont *log);
const GdiPageFace *gdi_page_face_at(int index); /* those of the program's page, one after the other */
uint8_t gdi_page_charset(void);                 /* 0 for 1252 */

/* A letter from the Mac's fonts: its lines as tt_outline gives them, `size` to the em, and its natural width. False when no font
 * has it, which the log then tells once. */
bool gdi_mac_letter(uint16_t letter, bool serif, bool bold, double size, double skew, TtOutline *out, double *width);

/* Whether one of the names in the file, in any language, is the one that the program asks for in its own page. */
bool gdi_file_has_name(const TtFont *font, const char *face);

#endif
