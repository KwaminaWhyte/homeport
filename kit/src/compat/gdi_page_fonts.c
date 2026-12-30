#include "gdi_page_fonts.h"

#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#ifdef __APPLE__
#include <CoreText/CoreText.h>
#endif

static const GdiPageFace faces[] = { /* the first of each page stands for those that Windows chooses itself */
    {932, "MS UI Gothic", "MS UI Gothic", false, false, 0.859},
    {932, "MS Gothic", "\uff2d\uff33 \u30b4\u30b7\u30c3\u30af", true, false, 0.859},
    {932, "MS PGothic", "\uff2d\uff33 \uff30\u30b4\u30b7\u30c3\u30af", false, false, 0.859},
    {932, "MS Mincho", "\uff2d\uff33 \u660e\u671d", true, true, 0.859},
    {932, "MS PMincho", "\uff2d\uff33 \uff30\u660e\u671d", false, true, 0.859},
    {936, "SimSun", "\u5b8b\u4f53", true, true, 0.859},
    {936, "NSimSun", "\u65b0\u5b8b\u4f53", true, true, 0.859},
    {936, "SimHei", "\u9ed1\u4f53", true, false, 0.859},
    {949, "Gulim", "\uad74\ub9bc", false, false, 0.859},
    {949, "GulimChe", "\uad74\ub9bc\uccb4", true, false, 0.859},
    {949, "Dotum", "\ub3cb\uc6c0", false, false, 0.859},
    {949, "DotumChe", "\ub3cb\uc6c0\uccb4", true, false, 0.859},
    {949, "Batang", "\ubc14\ud0d5", false, true, 0.859},
    {949, "BatangChe", "\ubc14\ud0d5\uccb4", true, true, 0.859},
    {950, "PMingLiU", "\u65b0\u7d30\u660e\u9ad4", false, true, 0.8},
    {950, "MingLiU", "\u7d30\u660e\u9ad4", true, true, 0.8},
};
enum { FACES = sizeof faces / sizeof *faces };

/* The Unicode number of the letter at *at, which moves on. */
static uint32_t next_of_utf8(const char **at)
{
    const unsigned char *p = (const unsigned char *)*at;
    const int more = *p < 0x80 ? 0 : *p < 0xe0 ? 1 : *p < 0xf0 ? 2 : 3;
    uint32_t letter = more ? *p & (0x3fu >> more) : *p;
    for (int i = 1; i <= more; ++i) letter = letter << 6 | (p[i] & 0x3f);
    *at += more + 1;
    return letter;
}

static bool same_name(const char *in_page, const char *utf8)
{
    while (*in_page && *utf8) {
        uint16_t letter;
        in_page += kit_page_read(kit_own_page(), in_page, 2, &letter);
        if (kit_lower(letter) != kit_lower((uint16_t)next_of_utf8(&utf8))) return false;
    }
    return !*in_page && !*utf8;
}

uint8_t gdi_page_charset(void)
{
    static const unsigned short sets[][2] = {{932, 128}, {936, 134}, {949, 129}, {950, 136}, {874, 222}, {1250, 238}, {1251, 204},
                                             {1253, 161}, {1254, 162}, {1255, 177}, {1256, 178}, {1257, 186}, {1258, 163}};
    const CodePage *page = kit_own_page();
    for (size_t i = 0; page && i < sizeof sets / sizeof *sets; ++i) if (sets[i][0] == page->number) return (uint8_t)sets[i][1];
    return 0;
}

const GdiPageFace *gdi_page_face_at(int index)
{
    const CodePage *page = kit_own_page();
    for (int i = 0; page && i < FACES; ++i) if (faces[i].page == page->number && !index--) return &faces[i];
    return NULL;
}

const GdiPageFace *gdi_page_face(const RRGdiLogFont *log)
{
    static const char *const by_default[] = {"", "System", "MS Shell Dlg", "MS Shell Dlg 2", "MS Sans Serif", "Helv", "Terminal", "Fixedsys", NULL};
    const GdiPageFace *found = gdi_page_face_at(0);
    if (!found) return NULL;
    const char *face = log->face + (log->face[0] == '@');
    for (int i = 0; i < FACES; ++i) if (same_name(face, faces[i].name) || same_name(face, faces[i].own_name)) return &faces[i];
    bool chosen = log->char_set == gdi_page_charset(), plain = true;
    for (const char *p = face; *p; ++p) plain = plain && (unsigned char)*p < 0x80;
    for (int i = 0; by_default[i]; ++i) if (!strcasecmp(face, by_default[i])) chosen = true;
    if (!chosen && plain) return NULL;
    static const char *const western[] = {"Arial", "Times", "Courier", "Tahoma", "Verdana", "Georgia", "Trebuchet", "Comic", "Impact", "Lucida", "Consolas", NULL};
    for (int i = 0; western[i]; ++i) if (!strncasecmp(face, western[i], strlen(western[i]))) return NULL;
    const bool fixed = (log->pitch_and_family & 3) == 1 || !strcasecmp(face, "Terminal") || !strcasecmp(face, "Fixedsys"), serif = (log->pitch_and_family & 0xf0) == 0x10;
    const GdiPageFace *best = found, *one;
    int score = -1;
    for (int i = 0; (one = gdi_page_face_at(i)); ++i) {
        const int fits = (one->fixed == fixed) * 2 + (one->serif == serif);
        if (fits > score) best = one, score = fits;
    }
    return best;
}

bool gdi_file_has_name(const TtFont *font, const char *face)
{
    if (!kit_own_page() || !*face) return false;
    const uint8_t *data = font->data;
#define TWO(at) ((uint32_t)data[at] << 8 | data[(at) + 1])
    size_t table = 0;
    for (size_t i = 0, count = TWO(4); i < count && 12 + i * 16 + 16 <= font->size; ++i) {
        const size_t record = 12 + i * 16;
        if (!memcmp(data + record, "name", 4)) table = (size_t)TWO(record + 8) << 16 | TWO(record + 10);
    }
    if (!table || table + 6 > font->size) return false;
    const size_t count = TWO(table + 2), strings = table + TWO(table + 4);
    for (size_t i = 0; i < count && table + 6 + (i + 1) * 12 <= font->size; ++i) {
        const size_t record = table + 6 + i * 12, id = TWO(record + 6), bytes = TWO(record + 8), text = strings + TWO(record + 10);
        if (TWO(record) != 3 || (id != 1 && id != 4) || text + bytes > font->size) continue;
        const char *p = face;
        size_t n = 0;
        for (uint16_t letter; *p && n + 1 < bytes; n += 2) {
            p += kit_page_read(kit_own_page(), p, 2, &letter);
            if (kit_lower(letter) != kit_lower((uint16_t)TWO(text + n))) break;
        }
        if (!*p && n == bytes) return true;
    }
#undef TWO
    return false;
}

#ifdef __APPLE__
typedef struct Lines {
    TtOutline *out;
    double size, skew;
    CGPoint first, last; /* of the em, up */
} Lines;

static void line_to(Lines *l, CGPoint p)
{
    TtOutline *out = l->out;
    if (out->count == out->capacity) {
        const int room = out->capacity ? out->capacity * 2 : 256;
        TtEdge *grown = realloc(out->edges, (size_t)room * sizeof *grown);
        if (!grown) return;
        out->edges = grown, out->capacity = room;
    }
    out->edges[out->count++] = (TtEdge){(float)((l->last.x + l->last.y * l->skew) * l->size), (float)(-l->last.y * l->size),
                                        (float)((p.x + p.y * l->skew) * l->size), (float)(-p.y * l->size)};
    l->last = p;
}

static void add_part(void *context, const CGPathElement *part)
{
    Lines *l = context;
    const CGPoint *p = part->points, from = l->last;
    if (part->type == kCGPathElementMoveToPoint) l->first = l->last = p[0];
    if (part->type == kCGPathElementAddLineToPoint) line_to(l, p[0]);
    if (part->type == kCGPathElementCloseSubpath && (from.x != l->first.x || from.y != l->first.y)) line_to(l, l->first);
    if (part->type != kCGPathElementAddQuadCurveToPoint && part->type != kCGPathElementAddCurveToPoint) return;
    const bool cubic = part->type == kCGPathElementAddCurveToPoint;
    const CGPoint end = p[cubic ? 2 : 1];
    const double length = (fabs(end.x - from.x) + fabs(end.y - from.y)) * l->size;
    const int steps = 2 + (int)fmin(sqrt(length) * 2, 30);
    for (int i = 1; i <= steps; ++i) {
        const double t = (double)i / steps, u = 1 - t;
        const double a = cubic ? u * u * u : u * u, b = cubic ? 3 * u * u * t : 2 * u * t, c = cubic ? 3 * u * t * t : 0, d = cubic ? t * t * t : t * t;
        line_to(l, i == steps ? end : (CGPoint){a * from.x + b * p[0].x + c * p[1].x + d * end.x, a * from.y + b * p[0].y + c * p[1].y + d * end.y});
    }
}

/* The Mac's own fonts for a page: the first that is there. */
static CTFontRef font_for(unsigned page, bool serif, bool bold)
{
    static const struct { unsigned page; bool serif; const char *names[3], *bold[3]; } known[] = {
        {932, false, {"HiraginoSans-W3", "HiraKakuProN-W3", "Osaka"}, {"HiraginoSans-W6", "HiraKakuProN-W6"}},
        {932, true, {"HiraMinProN-W3", "HiraMinPro-W3"}, {"HiraMinProN-W6", "HiraMinPro-W6"}},
        {936, false, {"STHeitiSC-Light", "PingFangSC-Regular"}, {"STHeitiSC-Medium", "PingFangSC-Semibold"}},
        {936, true, {"STSongti-SC-Regular", "STSong"}, {"STSongti-SC-Bold"}},
        {949, false, {"AppleSDGothicNeo-Regular", "AppleGothic"}, {"AppleSDGothicNeo-Bold"}},
        {949, true, {"AppleMyungjo"}, {NULL}},
        {950, false, {"STHeitiTC-Light", "PingFangTC-Regular"}, {"STHeitiTC-Medium", "PingFangTC-Semibold"}},
        {950, true, {"STSongti-TC-Regular", "LiSongPro"}, {"STSongti-TC-Bold"}},
    };
    for (size_t i = 0; i < sizeof known / sizeof *known; ++i) {
        if (known[i].page != page || known[i].serif != serif) continue;
        for (int n = 0; n < 6; ++n) {
            const char *name = n < 3 ? (bold ? known[i].bold[n] : NULL) : known[i].names[n - 3];
            if (!name) continue;
            CFStringRef wanted = CFStringCreateWithCString(NULL, name, kCFStringEncodingUTF8);
            CTFontRef font = wanted ? CTFontCreateWithName(wanted, 1, NULL) : NULL;
            CFStringRef given = font ? CTFontCopyPostScriptName(font) : NULL;
            const bool there = given && CFEqual(given, wanted);
            if (given) CFRelease(given);
            if (wanted) CFRelease(wanted);
            if (there) return font;
            if (font) CFRelease(font);
        }
        fprintf(stderr, "fonts: this Mac has none of its fonts for code page %u, another stands in\n", page);
    }
    return CTFontCreateWithName(bold ? CFSTR("Helvetica-Bold") : CFSTR("Helvetica"), 1, NULL);
}

bool gdi_mac_letter(uint16_t letter, bool serif, bool bold, double size, double skew, TtOutline *out, double *width)
{
    static pthread_mutex_t one_at_a_time = PTHREAD_MUTEX_INITIALIZER;
    static CTFontRef fonts[2][2];
    const CodePage *page = kit_own_page();
    if (!page) return false;
    pthread_mutex_lock(&one_at_a_time);
    CTFontRef *own = &fonts[serif][bold];
    if (!*own) *own = font_for(page->number, serif, bold);
    const UniChar character = letter;
    CGGlyph glyph = 0;
    CTFontRef font = *own ? CFRetain(*own) : NULL;
    if (font && !CTFontGetGlyphsForCharacters(font, &character, &glyph, 1)) {
        CFStringRef text = CFStringCreateWithCharacters(NULL, &character, 1);
        CTFontRef other = text ? CTFontCreateForString(font, text, CFRangeMake(0, 1)) : NULL;
        if (text) CFRelease(text);
        CFRelease(font);
        font = other;
        CFStringRef name = font ? CTFontCopyPostScriptName(font) : NULL;
        if (!font || !CTFontGetGlyphsForCharacters(font, &character, &glyph, 1) || !name || CFStringFind(name, CFSTR("LastResort"), 0).location != kCFNotFound) glyph = 0;
        if (name) CFRelease(name);
    }
    if (glyph) {
        *width = CTFontGetAdvancesForGlyphs(font, kCTFontOrientationHorizontal, &glyph, NULL, 1) * size;
        CGPathRef path = CTFontCreatePathForGlyph(font, glyph, NULL); /* a space has none */
        Lines lines = {out, size, skew, {0, 0}, {0, 0}};
        if (path) CGPathApply(path, &lines, add_part), CGPathRelease(path);
    } else {
        static uint8_t told[0x2000];
        if (!(told[letter >> 3] & 1 << (letter & 7))) fprintf(stderr, "fonts: no font of this Mac has the letter U+%04X\n", letter);
        told[letter >> 3] |= (uint8_t)(1 << (letter & 7));
    }
    if (font) CFRelease(font);
    pthread_mutex_unlock(&one_at_a_time);
    return glyph != 0;
}
#else
bool gdi_mac_letter(uint16_t letter, bool serif, bool bold, double size, double skew, TtOutline *out, double *width)
{
    return (void)letter, (void)serif, (void)bold, (void)size, (void)skew, (void)out, (void)width, false;
}
#endif
