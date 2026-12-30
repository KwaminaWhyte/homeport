/* Fonts as outlines: their measures, single glyphs as pictures or lines, and which fonts there are. The outlines are the ones
 * that text is drawn with. */
#include "internal.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "../../compat/gdi_fonts.h"
#include "../../compat/gdi_page_fonts.h"
#include "../../compat/gdi_truetype.h"

static int rounded(double value) { return (int)floor(value + 0.5); }

static bool outlines_of(HDC handle, const GdiRealFont **font, GdiOutlineFont *out)
{
    GdiDC *dc = gdi_dc(handle);
    *font = dc ? gdi_dc_font(dc) : NULL;
    return *font && gdi_font_outlines(*font, out);
}

static int advance_of(const GdiOutlineFont *f, uint16_t glyph)
{
    int device = f->ppem == floor(f->ppem) && f->scale_x == f->scale_y ? tt_device_advance(f->tt, glyph, (int)f->ppem) : -1;
    return (device >= 0 ? device : rounded(tt_advance(f->tt, glyph) * f->scale_x)) + f->embolden;
}

/* The program's own code page. A letter of two bytes has the first above the second. */
static UINT code_of(UINT letter)
{
    WCHAR wide = 0;
    const char both[2] = {(char)(letter > 0xff ? letter >> 8 : letter), (char)letter};
    return MultiByteToWideChar(CP_ACP, 0, both, letter > 0xff ? 2 : 1, &wide, 1) == 1 ? wide : letter & 0xffff;
}
/* A program may hand over a char below zero as it is: 0xffffffe9 is the letter 0xe9. */
static UINT in_page(UINT character) { return kit_own_page() && character < 0xffffff00 ? character & 0xffff : (BYTE)character; }

DWORD WINAPI GetGlyphIndicesW(HDC dc, LPCWSTR text, int count, LPWORD glyphs, DWORD flags)
{
    const GdiRealFont *font;
    GdiOutlineFont f;
    if (!text || count < 0 || !outlines_of(dc, &font, &f)) return GDI_ERROR;
    for (int i = 0; glyphs && i < count; ++i) {
        glyphs[i] = tt_glyph_of_code(f.tt, text[i]);
        if (!glyphs[i] && flags & GGI_MARK_NONEXISTING_GLYPHS) glyphs[i] = 0xffff;
    }
    return (DWORD)count;
}

DWORD WINAPI GetGlyphIndicesA(HDC dc, LPCSTR text, int count, LPWORD glyphs, DWORD flags)
{
    DWORD made = 0;
    for (int i = 0, step; i < count; i += step, ++made) {
        WCHAR letter = (WCHAR)code_of(gdi_letter_at(text + i, count - i, &step));
        if (GetGlyphIndicesW(dc, &letter, 1, glyphs ? glyphs + made : NULL, flags) == GDI_ERROR) return GDI_ERROR;
    }
    return made;
}

/* Single glyphs */

typedef struct Box {
    int left, top, right, bottom; /* pixels from the baseline, down */
} Box;

static double number(FIXED value) { return value.value + value.fract / 65536.0; }
static FIXED fixed(double value)
{
    LONG whole = (LONG)floor(value * 65536 + 0.5);
    return (FIXED){(WORD)whole, (short)(whole >> 16)};
}

static void turn(TtOutline *outline, const MAT2 *m)
{
    double xx = number(m->eM11), xy = number(m->eM12), yx = number(m->eM21), yy = number(m->eM22);
    for (int i = 0; i < outline->count; ++i) {
        TtEdge *e = &outline->edges[i];
        double x0 = e->x0, y0 = -e->y0, x1 = e->x1, y1 = -e->y1;
        *e = (TtEdge){(float)(xx * x0 + yx * y0), (float)-(xy * x0 + yy * y0), (float)(xx * x1 + yx * y1), (float)-(xy * x1 + yy * y1)};
    }
}

static Box box_of(const TtOutline *outline)
{
    if (!outline->count) return (Box){0, 0, 0, 0};
    float left = outline->edges[0].x0, right = left, top = outline->edges[0].y0, bottom = top;
    for (int i = 0; i < outline->count; ++i) {
        const TtEdge *e = &outline->edges[i];
        left = fminf(left, fminf(e->x0, e->x1)), right = fmaxf(right, fmaxf(e->x0, e->x1));
        top = fminf(top, fminf(e->y0, e->y1)), bottom = fmaxf(bottom, fmaxf(e->y0, e->y1));
    }
    return (Box){(int)floorf(left), (int)floorf(top), (int)ceilf(right), (int)ceilf(bottom)};
}

/* Closed rows of straight lines: the curves are cut finely already. Without `out` it only counts. */
static DWORD native_lines(const TtOutline *outline, char *out)
{
    DWORD size = 0;
    for (int i = 0; i < outline->count;) {
        int last = i;
        while (last + 1 < outline->count && outline->edges[last].x1 == outline->edges[last + 1].x0 && outline->edges[last].y1 == outline->edges[last + 1].y0 &&
               (outline->edges[last].x1 != outline->edges[i].x0 || outline->edges[last].y1 != outline->edges[i].y0)) ++last;
        DWORD points = (DWORD)(last - i + 1), bytes = (DWORD)(sizeof(TTPOLYGONHEADER) + 4 + points * sizeof(POINTFX));
        if (out) {
            TTPOLYGONHEADER *head = (TTPOLYGONHEADER *)(out + size);
            TTPOLYCURVE *curve = (TTPOLYCURVE *)(head + 1);
            *head = (TTPOLYGONHEADER){bytes, TT_POLYGON_TYPE, {fixed(outline->edges[i].x0), fixed(-outline->edges[i].y0)}};
            curve->wType = TT_PRIM_LINE, curve->cpfx = (WORD)points;
            for (DWORD n = 0; n < points; ++n) curve->apfx[n] = (POINTFX){fixed(outline->edges[i + (int)n].x1), fixed(-outline->edges[i + (int)n].y1)};
        }
        size += bytes, i = last + 1;
    }
    return size;
}

/* Rows of whole 32-bit words: one bit for each pixel, or a byte that counts from 0 to levels. */
static void write_picture(const BYTE *cells, int width, int height, bool bits, BYTE *out)
{
    size_t row = bits ? (size_t)(width + 31) / 32 * 4 : (size_t)(width + 3) / 4 * 4;
    memset(out, 0, row * (size_t)height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            BYTE level = cells[y * width + x];
            if (!bits) out[(size_t)y * row + (size_t)x] = level;
            else if (level) out[(size_t)y * row + (size_t)x / 8] |= (BYTE)(0x80 >> x % 8);
        }
    }
}

static int samples_of(UINT kind) { return kind == GGO_GRAY8_BITMAP ? 8 : kind == GGO_GRAY4_BITMAP ? 4 : kind == GGO_GRAY2_BITMAP ? 2 : 1; }

DWORD WINAPI GetGlyphOutlineW(HDC dc, UINT character, UINT format, LPGLYPHMETRICS metrics, DWORD size, LPVOID out, const MAT2 *matrix)
{
    const GdiRealFont *font;
    GdiOutlineFont f;
    UINT kind = format & 0x7f;
    bool drawn = kind == GGO_BITMAP || (kind >= GGO_GRAY2_BITMAP && kind <= GGO_GRAY8_BITMAP);
    if (!metrics || !matrix || !outlines_of(dc, &font, &f) || (!drawn && kind != GGO_METRICS && kind != GGO_NATIVE)) return GDI_ERROR;
    TtOutline outline = {0};
    int advance = 0;
    const bool mac = !(format & GGO_GLYPH_INDEX) && gdi_font_mac_letter(font, character, &outline, &advance);
    uint16_t glyph = mac ? 0 : format & GGO_GLYPH_INDEX ? (uint16_t)character : tt_glyph_of_code(f.tt, character);
    if (glyph >= f.tt->num_glyphs) return GDI_ERROR;
    if (mac) f.embolden = 0;
    else advance = advance_of(&f, glyph);
    if (!mac && !tt_outline(f.tt, glyph, f.scale_x, f.scale_y, f.skew, &outline)) return tt_outline_free(&outline), GDI_ERROR;
    turn(&outline, matrix);
    Box box = box_of(&outline);
    if (box.right > box.left) box.right += f.embolden;
    int width = box.right - box.left, height = box.bottom - box.top;
    *metrics = (GLYPHMETRICS){(UINT)(width > 0 ? width : 1), (UINT)(height > 0 ? height : 1), {box.left, -box.top},
                              (short)rounded(advance * number(matrix->eM11)), (short)rounded(advance * number(matrix->eM12))};
    DWORD needed = 0, result;
    if (kind == GGO_NATIVE) needed = native_lines(&outline, NULL);
    else if (drawn && width > 0 && height > 0) needed = (DWORD)((kind == GGO_BITMAP ? (width + 31) / 32 * 4 : (width + 3) / 4 * 4) * height);
    if (kind == GGO_METRICS) result = 1;
    else if (!out || !size) result = needed;
    else if (size < needed) result = GDI_ERROR;
    else if (kind == GGO_NATIVE) result = native_lines(&outline, out);
    else {
        result = needed;
        BYTE *cells = needed ? calloc((size_t)width, (size_t)height) : NULL;
        if (cells) {
            tt_rasterize(&outline, -box.left, -box.top, width, height, samples_of(kind), cells);
            for (int i = width * height - 1; f.embolden && i > 0; --i) if (i % width && cells[i - 1] > cells[i]) cells[i] = cells[i - 1];
            write_picture(cells, width, height, kind == GGO_BITMAP, out);
            free(cells);
        }
    }
    tt_outline_free(&outline);
    return result;
}

DWORD WINAPI GetGlyphOutlineA(HDC dc, UINT character, UINT format, LPGLYPHMETRICS metrics, DWORD size, LPVOID out, const MAT2 *matrix)
{
    return GetGlyphOutlineW(dc, format & GGO_GLYPH_INDEX ? character : code_of(in_page(character)), format, metrics, size, out, matrix);
}

static bool widths_of(HDC dc, UINT character, UINT format, LPABC out)
{
    static const MAT2 plain = {{0, 1}, {0, 0}, {0, 0}, {0, 1}};
    GLYPHMETRICS m;
    if (GetGlyphOutlineW(dc, character, GGO_METRICS | format, &m, 0, NULL, &plain) == GDI_ERROR) return false;
    *out = (ABC){m.gmptGlyphOrigin.x, m.gmBlackBoxX, m.gmCellIncX - m.gmptGlyphOrigin.x - (int)m.gmBlackBoxX};
    return true;
}
BOOL WINAPI GetCharABCWidthsI(HDC dc, UINT first, UINT count, LPWORD glyphs, LPABC out)
{
    if (!out) return FALSE;
    for (UINT i = 0; i < count; ++i) if (!widths_of(dc, glyphs ? glyphs[i] : (WORD)(first + i), GGO_GLYPH_INDEX, out + i)) return FALSE;
    return TRUE;
}
BOOL WINAPI GetCharABCWidthsW(HDC dc, UINT first, UINT last, LPABC out)
{
    if (!out) return FALSE;
    for (UINT i = 0; first <= last && i <= last - first; ++i) if (!widths_of(dc, first + i, 0, out + i)) return FALSE; /* the last may be the last number there is */
    return TRUE;
}
BOOL WINAPI GetCharABCWidthsA(HDC dc, UINT first, UINT last, LPABC out)
{
    for (UINT i = 0; first <= last && i <= last - first; ++i) {
        const UINT letter = code_of(in_page(first + i));
        if (!GetCharABCWidthsW(dc, letter, letter, out + i)) return FALSE;
    }
    return TRUE;
}

/* The measures of a whole font */

static uint32_t big(const TtFont *tt, uint32_t at, int bytes)
{
    uint32_t value = 0;
    while (bytes--) value = value << 8 | (at < tt->size ? tt->data[at] : 0), ++at;
    return value;
}
static uint32_t table_of(const TtFont *tt, const char *tag, uint32_t least)
{
    for (uint32_t i = 0, count = big(tt, 4, 2); i < count; ++i) {
        uint32_t record = 12 + i * 16, at = big(tt, record + 8, 4), size = big(tt, record + 12, 4);
        if (record + 16 <= tt->size && !memcmp(tt->data + record, tag, 4)) return size >= least && at <= tt->size && size <= tt->size - at ? at : 0;
    }
    return 0;
}
static int part(const TtFont *tt, uint32_t table, uint32_t offset, double scale) { return table ? rounded((int16_t)big(tt, table + offset, 2) * scale) : 0; }

static void full_name(const TtFont *tt, char *out, size_t size)
{
    bool plain = !tt->subfamily[0] || !strcmp(tt->subfamily, "Regular");
    snprintf(out, size, "%s%s%s", tt->family, plain ? "" : " ", plain ? "" : tt->subfamily);
}

/* The kit's own files go by the names of the Windows fonts that they stand for. */
static const char *known_name(const TtFont *tt, bool own)
{
    return own ? tt->family : strstr(tt->family, "Mono") ? "Courier New" : "Arial";
}
static bool is_own(const TtFont *tt)
{
    bool own = true;
    const TtFont *at;
    for (int i = 0; (at = gdi_font_file(i, &own)) && at != tt; ++i) continue;
    return !at || own;
}

UINT WINAPI GetOutlineTextMetricsW(HDC dc, UINT size, LPOUTLINETEXTMETRICW out)
{
    const GdiRealFont *font;
    GdiOutlineFont f;
    TEXTMETRICA tm;
    if (!outlines_of(dc, &font, &f) || !GetTextMetricsA(dc, &tm)) return 0;
    const TtFont *tt = f.tt;
    char full[100];
    bool own = is_own(tt);
    const char *family = known_name(tt, own);
    if (own) full_name(tt, full, sizeof full);
    else snprintf(full, sizeof full, "%s%s", family, tt->weight_class >= 600 ? " Bold" : "");
    const char *names[4] = {family, family, tt->subfamily, full}; /* family, face, style, full */
    size_t needed = sizeof *out;
    for (int i = 0; i < 4; ++i) needed += (strlen(names[i]) + 1) * sizeof(WCHAR);
    if (!out) return (UINT)needed;
    if (size < sizeof *out) return 0;
    OUTLINETEXTMETRICW m;
    memset(&m, 0, sizeof m);
    double s = f.scale_y;
    uint32_t os2 = table_of(tt, "OS/2", 78), hhea = table_of(tt, "hhea", 36), head = table_of(tt, "head", 54), post = table_of(tt, "post", 16);
    m.otmSize = (UINT)needed;
    memcpy(&m.otmTextMetrics, &tm, offsetof(TEXTMETRICA, tmFirstChar));
    m.otmTextMetrics.tmFirstChar = tm.tmFirstChar, m.otmTextMetrics.tmLastChar = tm.tmLastChar;
    m.otmTextMetrics.tmDefaultChar = tm.tmDefaultChar, m.otmTextMetrics.tmBreakChar = tm.tmBreakChar;
    memcpy(&m.otmTextMetrics.tmItalic, &tm.tmItalic, 5);
    if (os2) {
        memcpy(&m.otmPanoseNumber, tt->data + os2 + 32, 10);
        m.otmfsSelection = big(tt, os2 + 62, 2), m.otmfsType = big(tt, os2 + 8, 2);
        m.otmptSubscriptSize = (POINT){part(tt, os2, 10, s), part(tt, os2, 12, s)}, m.otmptSubscriptOffset = (POINT){part(tt, os2, 14, s), part(tt, os2, 16, s)};
        m.otmptSuperscriptSize = (POINT){part(tt, os2, 18, s), part(tt, os2, 20, s)}, m.otmptSuperscriptOffset = (POINT){part(tt, os2, 22, s), part(tt, os2, 24, s)};
        m.otmsStrikeoutSize = (UINT)part(tt, os2, 26, s), m.otmsStrikeoutPosition = part(tt, os2, 28, s);
        m.otmAscent = part(tt, os2, 68, s), m.otmDescent = part(tt, os2, 70, s), m.otmLineGap = (UINT)part(tt, os2, 72, s);
        if (big(tt, os2, 2) >= 2) m.otmsXHeight = (UINT)part(tt, os2, 86, s), m.otmsCapEmHeight = (UINT)part(tt, os2, 88, s);
    }
    m.otmsCharSlopeRise = part(tt, hhea, 18, 1), m.otmsCharSlopeRun = part(tt, hhea, 20, 1);
    m.otmItalicAngle = post ? (int)((int32_t)big(tt, post + 4, 4) * 10.0 / 65536) : 0;
    m.otmEMSquare = tt->units_per_em, m.otmusMinimumPPEM = big(tt, head + 46, 2);
    m.otmrcFontBox = (RECT){part(tt, head, 36, s), part(tt, head, 42, s), part(tt, head, 40, s), part(tt, head, 38, s)};
    m.otmMacAscent = rounded(tt->hhea_ascender * s), m.otmMacDescent = rounded(tt->hhea_descender * s), m.otmMacLineGap = (UINT)rounded(tt->hhea_line_gap * s);
    m.otmsUnderscorePosition = part(tt, post, 8, s), m.otmsUnderscoreSize = part(tt, post, 10, s);
    size_t at = sizeof m;
    PSTR *places[4] = {&m.otmpFamilyName, &m.otmpFaceName, &m.otmpStyleName, &m.otmpFullName};
    for (int i = 0; i < 4; ++i) {
        size_t length = strlen(names[i]) + 1;
        *places[i] = (PSTR)at;
        for (size_t n = 0; n < length && size >= needed; ++n) ((WCHAR *)((char *)out + at))[n] = (BYTE)names[i][n];
        at += length * sizeof(WCHAR);
    }
    memcpy(out, &m, sizeof m);
    return size < needed ? sizeof m : (UINT)needed;
}

UINT WINAPI GetOutlineTextMetricsA(HDC dc, UINT size, LPOUTLINETEXTMETRICA out)
{
    UINT wide = GetOutlineTextMetricsW(dc, 0, NULL);
    OUTLINETEXTMETRICW *from = wide ? malloc(wide) : NULL;
    if (!from || !GetOutlineTextMetricsW(dc, wide, from)) return free(from), 0;
    const PSTR names[4] = {from->otmpFamilyName, from->otmpFaceName, from->otmpStyleName, from->otmpFullName};
    size_t needed = sizeof *out;
    for (int i = 0; i < 4; ++i) needed += (size_t)lstrlenW((WCHAR *)((char *)from + (size_t)names[i])) + 1;
    if (!out || size < needed) return free(from), out ? 0 : (UINT)needed;
    TEXTMETRICA tm;
    GetTextMetricsA(dc, &tm);
    out->otmSize = (UINT)needed, out->otmTextMetrics = tm, out->otmFiller = 0;
    memcpy(&out->otmPanoseNumber, &from->otmPanoseNumber, sizeof(PANOSE));
    memcpy(&out->otmfsSelection, &from->otmfsSelection, offsetof(OUTLINETEXTMETRICW, otmpFamilyName) - offsetof(OUTLINETEXTMETRICW, otmfsSelection));
    PSTR *places[4] = {&out->otmpFamilyName, &out->otmpFaceName, &out->otmpStyleName, &out->otmpFullName};
    for (size_t i = 0, at = sizeof *out; i < 4; ++i) {
        const WCHAR *name = (const WCHAR *)((char *)from + (size_t)names[i]);
        *places[i] = (PSTR)at;
        do ((char *)out)[at++] = (char)*name; while (*name++);
    }
    free(from);
    return (UINT)needed;
}

/* Which fonts there are: those of the program, and the two that stand for Windows' own. */

typedef struct Found {
    const TtFont *tt;
    const char *name;
    bool own;
    const GdiPageFace *face; /* one of the program's page, which has no file here */
    char in_page[LF_FACESIZE];
} Found;

static bool next_font(int *index, Found *out)
{
    for (bool own; (out->tt = gdi_font_file((*index)++, &own));) {
        out->own = own;
        out->face = NULL;
        out->name = known_name(out->tt, own);
        if (own || out->tt->weight_class < 600) return true; /* the bold ones belong to the same families */
    }
    int count = 0;
    for (bool own; gdi_font_file(count, &own);) ++count;
    out->own = false;
    out->face = gdi_page_face_at(*index - 1 - count);
    if (!out->face) return false;
    rr95_program_text(out->face->own_name, out->in_page, sizeof out->in_page);
    out->name = out->in_page;
    return true;
}

/* The character set that a font is listed with: that of the program's page, when the font can write it. */
static BYTE set_of(const Found *font)
{
    if (font->face) return gdi_page_charset();
    if (font->tt->symbol) return SYMBOL_CHARSET;
    const CodePage *page = kit_own_page();
    return page && !page->leads[1] ? gdi_page_charset() : ANSI_CHARSET;
}

static void describe_face(const Found *font, ENUMLOGFONTEXA *log, NEWTEXTMETRICEXA *tm)
{
    static const struct { BYTE set, bit; const char *script; } sets[] = {{128, 17, "Japanese"}, {134, 18, "CHINESE_GB2312"}, {129, 19, "Hangul"}, {136, 20, "CHINESE_BIG5"}};
    const GdiPageFace *face = font->face;
    memset(log, 0, sizeof *log), memset(tm, 0, sizeof *tm);
    LOGFONTA *f = &log->elfLogFont;
    f->lfHeight = 32, f->lfWidth = 16, f->lfWeight = 400, f->lfCharSet = set_of(font), f->lfOutPrecision = 3, f->lfClipPrecision = 2, f->lfQuality = 1;
    f->lfPitchAndFamily = (BYTE)((face->serif ? 0x10 : face->fixed ? 0x30 : 0x20) | (face->fixed ? 1 : 2));
    snprintf(f->lfFaceName, sizeof f->lfFaceName, "%s", font->name);
    snprintf((char *)log->elfFullName, sizeof log->elfFullName, "%s", font->name);
    snprintf((char *)log->elfStyle, sizeof log->elfStyle, "Regular");
    TEXTMETRICA *t = &tm->ntmTm;
    t->tmHeight = 32, t->tmAscent = rounded(32 * face->ascent), t->tmDescent = 32 - t->tmAscent, t->tmAveCharWidth = 16, t->tmMaxCharWidth = 32;
    t->tmWeight = 400, t->tmDigitizedAspectX = t->tmDigitizedAspectY = 96, t->tmFirstChar = 30, t->tmLastChar = 255, t->tmDefaultChar = 31, t->tmBreakChar = 32;
    t->tmPitchAndFamily = (BYTE)((f->lfPitchAndFamily & 0xf0) | 0x06 | (face->fixed ? 0 : 1)), t->tmCharSet = f->lfCharSet;
    tm->ntmFlags = 0x40, tm->ntmSizeEM = tm->ntmCellHeight = 256, tm->ntmAvgWidth = 128;
    for (size_t i = 0; i < sizeof sets / sizeof *sets; ++i) {
        if (sets[i].set != f->lfCharSet) continue;
        tm->ntmFontSig.fsCsb[0] = 1u << sets[i].bit | 1;
        snprintf((char *)log->elfScript, sizeof log->elfScript, "%s", sets[i].script);
    }
}

static void describe(const Found *font, ENUMLOGFONTEXA *log, NEWTEXTMETRICEXA *tm)
{
    if (font->face) return describe_face(font, log, tm);
    const TtFont *tt = font->tt;
    memset(log, 0, sizeof *log), memset(tm, 0, sizeof *tm);
    LOGFONTA *f = &log->elfLogFont;
    double s = 32.0 / (tt->win_ascent + tt->win_descent); /* Windows tells of a height that suits the screen */
    bool fixed_pitch = strstr(font->name, "Mono") || strstr(font->name, "Courier");
    f->lfHeight = 32, f->lfWidth = rounded(tt->x_avg_char_width * s), f->lfWeight = tt->weight_class, f->lfItalic = tt->italic;
    f->lfCharSet = set_of(font), f->lfOutPrecision = 3 /* OUT_STROKE_PRECIS */, f->lfClipPrecision = 2, f->lfQuality = 1;
    f->lfPitchAndFamily = fixed_pitch ? 0x31 : 0x22; /* FF_MODERN with one width, or FF_SWISS */
    snprintf(f->lfFaceName, sizeof f->lfFaceName, "%s", font->name);
    if (font->own) full_name(tt, (char *)log->elfFullName, sizeof log->elfFullName);
    else snprintf((char *)log->elfFullName, sizeof log->elfFullName, "%s", font->name);
    snprintf((char *)log->elfStyle, sizeof log->elfStyle, "%s", tt->subfamily);
    snprintf((char *)log->elfScript, sizeof log->elfScript, tt->symbol ? "Symbol" : "Western");
    TEXTMETRICA *t = &tm->ntmTm;
    t->tmHeight = 32, t->tmAscent = rounded(tt->win_ascent * s), t->tmDescent = 32 - t->tmAscent;
    t->tmInternalLeading = 32 - rounded(tt->units_per_em * s), t->tmAveCharWidth = f->lfWidth, t->tmMaxCharWidth = rounded(tt->advance_max * s);
    t->tmWeight = tt->weight_class, t->tmItalic = tt->italic, t->tmDigitizedAspectX = t->tmDigitizedAspectY = 96;
    t->tmFirstChar = 30, t->tmLastChar = 255, t->tmDefaultChar = 31, t->tmBreakChar = 32;
    t->tmPitchAndFamily = (BYTE)(fixed_pitch ? 0x36 : 0x27), t->tmCharSet = f->lfCharSet;
    tm->ntmFlags = tt->italic ? 1 : tt->weight_class >= 600 ? 0x20 : 0x40; /* NTM_ITALIC, NTM_BOLD, NTM_REGULAR */
    tm->ntmSizeEM = tt->units_per_em, tm->ntmCellHeight = (UINT)(tt->win_ascent + tt->win_descent), tm->ntmAvgWidth = (UINT)tt->x_avg_char_width;
    uint32_t os2 = table_of(tt, "OS/2", 86);
    for (uint32_t i = 0; os2 && i < 4; ++i) tm->ntmFontSig.fsUsb[i] = big(tt, os2 + 42 + i * 4, 4);
    for (uint32_t i = 0; os2 && big(tt, os2, 2) && i < 2; ++i) tm->ntmFontSig.fsCsb[i] = big(tt, os2 + 78 + i * 4, 4);
}

static bool wants(const char *face, BYTE char_set, const Found *font)
{
    const bool latin = char_set == ANSI_CHARSET && kit_own_page() && (font->face || !font->tt->symbol);
    const bool named = !face[0] || !lstrcmpiA(face, font->name) || (font->face && !lstrcmpiA(face, font->face->name));
    return named && (char_set == DEFAULT_CHARSET || char_set == set_of(font) || latin);
}

int WINAPI EnumFontFamiliesExA(HDC dc, LPLOGFONTA wanted, FONTENUMPROCA proc, LPARAM lparam, DWORD flags)
{
    (void)dc, (void)flags;
    int result = 1;
    Found font;
    ENUMLOGFONTEXA log;
    NEWTEXTMETRICEXA tm;
    for (int i = 0; result && wanted && next_font(&i, &font);) {
        if (!wants(wanted->lfFaceName, wanted->lfCharSet, &font)) continue;
        describe(&font, &log, &tm);
        result = proc(&log.elfLogFont, (const TEXTMETRICA *)&tm, TRUETYPE_FONTTYPE, lparam);
    }
    return result;
}

static void widen(const BYTE *from, WCHAR *out, int room)
{
    for (int i = 0; i < room; ++i) out[i] = from[i];
}

int WINAPI EnumFontFamiliesExW(HDC dc, LPLOGFONTW wanted, FONTENUMPROCW proc, LPARAM lparam, DWORD flags)
{
    (void)dc, (void)flags;
    int result = 1;
    Found font;
    ENUMLOGFONTEXA log;
    NEWTEXTMETRICEXA tm;
    char face[LF_FACESIZE * 2] = "";
    if (wanted && kit_own_page()) WideCharToMultiByte(CP_ACP, 0, wanted->lfFaceName, -1, face, LF_FACESIZE * 2 - 1, NULL, NULL);
    for (int i = 0; wanted && !kit_own_page() && i < LF_FACESIZE - 1; ++i) face[i] = (char)wanted->lfFaceName[i];
    for (int i = 0; result && wanted && next_font(&i, &font);) {
        if (!wants(face, wanted->lfCharSet, &font)) continue;
        describe(&font, &log, &tm);
        ENUMLOGFONTEXW wide;
        NEWTEXTMETRICEXW wide_tm;
        memset(&wide, 0, sizeof wide), memset(&wide_tm, 0, sizeof wide_tm);
        memcpy(&wide.elfLogFont, &log.elfLogFont, offsetof(LOGFONTA, lfFaceName));
        widen((const BYTE *)log.elfLogFont.lfFaceName, wide.elfLogFont.lfFaceName, LF_FACESIZE);
        widen(log.elfFullName, wide.elfFullName, 64), widen(log.elfStyle, wide.elfStyle, 32), widen(log.elfScript, wide.elfScript, 32);
        if (font.face) {
            MultiByteToWideChar(CP_ACP, 0, font.name, -1, wide.elfLogFont.lfFaceName, LF_FACESIZE);
            MultiByteToWideChar(CP_ACP, 0, font.name, -1, wide.elfFullName, 64);
        }
        memcpy(&wide_tm.ntmTm, &tm.ntmTm, offsetof(TEXTMETRICA, tmFirstChar));
        widen(&tm.ntmTm.tmFirstChar, &wide_tm.ntmTm.tmFirstChar, 4);
        memcpy(&wide_tm.ntmTm.tmItalic, &tm.ntmTm.tmItalic, 5);
        memcpy(&wide_tm.ntmFlags, &tm.ntmFlags, sizeof tm - offsetof(NEWTEXTMETRICEXA, ntmFlags));
        result = proc(&wide.elfLogFont, (const TEXTMETRICW *)&wide_tm, TRUETYPE_FONTTYPE, lparam);
    }
    return result;
}

/* The older forms name a family, and give each of all families when they name none. */
int WINAPI EnumFontFamiliesA(HDC dc, LPCSTR family, FONTENUMPROCA proc, LPARAM lparam)
{
    LOGFONTA wanted;
    memset(&wanted, 0, sizeof wanted);
    wanted.lfCharSet = DEFAULT_CHARSET;
    if (family) snprintf(wanted.lfFaceName, sizeof wanted.lfFaceName, "%s", family);
    return EnumFontFamiliesExA(dc, &wanted, proc, lparam, 0);
}
int WINAPI EnumFontFamiliesW(HDC dc, LPCWSTR family, FONTENUMPROCW proc, LPARAM lparam)
{
    LOGFONTW wanted;
    memset(&wanted, 0, sizeof wanted);
    wanted.lfCharSet = DEFAULT_CHARSET;
    if (family) for (int i = 0; i < LF_FACESIZE - 1 && family[i]; ++i) wanted.lfFaceName[i] = family[i];
    return EnumFontFamiliesExW(dc, &wanted, proc, lparam, 0);
}

/* Files of the program */

static bool narrow_path(LPCWSTR path, char *out, int size)
{
    return path && WideCharToMultiByte(CP_ACP, 0, path, -1, out, size, NULL, NULL) > 0;
}
int WINAPI AddFontResourceExW(LPCWSTR path, DWORD flags, PVOID reserved)
{
    char plain[MAX_PATH * 2];
    return narrow_path(path, plain, sizeof plain) ? AddFontResourceExA(plain, flags, reserved) : 0;
}
int WINAPI AddFontResourceW(LPCWSTR path) { return AddFontResourceExW(path, 0x10 /* FR_PRIVATE */, NULL); }
BOOL WINAPI RemoveFontResourceExW(LPCWSTR path, DWORD flags, PVOID reserved)
{
    char plain[MAX_PATH * 2];
    return narrow_path(path, plain, sizeof plain) && RemoveFontResourceExA(plain, flags, reserved);
}
BOOL WINAPI RemoveFontResourceW(LPCWSTR path) { return RemoveFontResourceExW(path, 0x10, NULL); }

/* What programs ask for a file that they have added: the fonts in it, as CreateFontIndirect takes them. */
BOOL WINAPI GetFontResourceInfoW(LPCWSTR path, LPDWORD size, LPVOID out, DWORD kind)
{
    char plain[MAX_PATH * 2];
    const TtFont *tt = narrow_path(path, plain, sizeof plain) ? gdi_font_at(plain) : NULL;
    if (!tt || !size || kind != 2) return FALSE;
    DWORD room = *size;
    *size = sizeof(LOGFONTW);
    if (!out) return TRUE;
    if (room < sizeof(LOGFONTW)) return FALSE;
    LOGFONTW *f = out;
    memset(f, 0, sizeof *f);
    f->lfWeight = tt->weight_class, f->lfItalic = tt->italic, f->lfCharSet = tt->symbol ? SYMBOL_CHARSET : ANSI_CHARSET;
    widen((const BYTE *)tt->family, f->lfFaceName, LF_FACESIZE - 1);
    return TRUE;
}
