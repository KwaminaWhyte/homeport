/* Letters as shapes: see letters.h. */
#include "letters.h"
#include "gl.h"

#include <SDL3/SDL_stdinc.h>
#include <math.h>

enum { EM = 2048 }; /* the size that a letter is read at: most fonts are designed in as many steps */
enum { TESS_BEGIN = 100100, TESS_VERTEX, TESS_END, TESS_ERROR, TESS_EDGE_FLAG, TESS_COMBINE, DATA = 6 };
enum { TESS_WINDING = 100140, TESS_BOUNDARY = 100141, NOT_ZERO = 100131 };

/* The functions of GLU, whose header is Apple's own. */
typedef void (*TessFunction)(void);
static struct {
    void *(*make)(void);
    void (*drop)(void *), (*begin)(void *, void *), (*begin_row)(void *), (*vertex)(void *, double *, void *), (*end_row)(void *), (*end)(void *);
    void (*property)(void *, unsigned, double), (*normal)(void *, double, double, double), (*callback)(void *, unsigned, TessFunction);
} glu;

typedef struct List { void *items; int count, room; size_t size; } List;
struct KitLetters {
    HDC dc;
    HFONT font;
    HGDIOBJ old;
    float deviation;
    void *tessellator;
    bool failed, boundary;
    int row_start;
    List lines, rows, bytes, corners, marks, points, point_rows, triangles;
    double (*made)[3]; /* where lines cross */
    int made_count;
};
enum { MADE = 4096 };

static void *add(KitLetters *l, List *list, size_t size, int count)
{
    list->size = size;
    if (list->count + count > list->room) {
        const int room = max(list->room * 2, list->count + count + 64);
        void *more = SDL_realloc(list->items, (size_t)room * size);
        if (!more) return l->failed = true, NULL;
        list->items = more, list->room = room;
    }
    void *at = (char *)list->items + (size_t)list->count * size;
    list->count += count;
    return at;
}

static void on_begin(unsigned kind, void *data)
{
    KitLetters *l = data;
    (void)kind; /* rows of lines, or triangles alone because of on_edge */
    l->row_start = l->points.count;
}
static void on_vertex(void *vertex, void *data)
{
    KitLetters *l = data;
    const double *at = vertex;
    POINTFLOAT *out = add(l, l->boundary ? &l->points : &l->triangles, sizeof *out, 1);
    if (out) *out = (POINTFLOAT){(float)at[0], (float)at[1]};
}
static void on_end(void *data)
{
    KitLetters *l = data;
    int *row = l->boundary ? add(l, &l->point_rows, sizeof *row, 1) : NULL;
    if (row) *row = l->points.count - l->row_start;
}
static void on_error(unsigned error, void *data) { if ((void)error, data) ((KitLetters *)data)->failed = true; }
static void on_edge(unsigned char edge, void *data) { (void)edge, (void)data; }
static void on_combine(const double at[3], void *of[4], float weights[4], void **out, void *data)
{
    KitLetters *l = data;
    (void)weights;
    *out = of[0];
    if (l->made_count == MADE) return (void)(l->failed = true);
    double *made = l->made[l->made_count++];
    made[0] = at[0], made[1] = at[1], made[2] = 0, *out = made;
}

/* Marks the points between two that are needed to stay within the deviation. */
static void keep(const POINTFLOAT *p, int count, char *marks, int first, int last, float within)
{
    while (last - first > 1) {
        const POINTFLOAT a = p[first % count], b = p[last % count];
        const float x = b.x - a.x, y = b.y - a.y, length = sqrtf(x * x + y * y);
        float farthest = -1;
        int at = first;
        for (int i = first + 1; i < last; ++i) {
            const POINTFLOAT c = p[i % count];
            const float d = length > 0 ? fabsf((c.x - a.x) * y - (c.y - a.y) * x) / length : hypotf(c.x - a.x, c.y - a.y);
            if (d > farthest) farthest = d, at = i;
        }
        if (farthest <= within) return;
        marks[at % count] = 1;
        keep(p, count, marks, first, at, within);
        first = at;
    }
}

/* One closed row of the font's lines, with as few points as the deviation allows. */
static void simpler(KitLetters *l, int from)
{
    POINTFLOAT *p = (POINTFLOAT *)l->lines.items + from;
    int count = l->lines.count - from, far_one = 0, kept = 0;
    if (count > 1 && p[0].x == p[count - 1].x && p[0].y == p[count - 1].y) --count;
    float farthest = 0;
    for (int i = 1; i < count; ++i) if (hypotf(p[i].x - p[0].x, p[i].y - p[0].y) > farthest) farthest = hypotf(p[i].x - p[0].x, p[i].y - p[0].y), far_one = i;
    l->marks.count = 0;
    char *marks = count > 2 ? add(l, &l->marks, 1, count) : NULL;
    if (marks) {
        memset(marks, 0, (size_t)count);
        marks[0] = marks[far_one] = 1;
        keep(p, count, marks, 0, far_one, l->deviation * EM), keep(p, count, marks, far_one, count, l->deviation * EM);
        for (int i = 0; i < count; ++i) if (marks[i]) p[kept++] = p[i];
    }
    l->lines.count = from + (kept > 2 ? kept : 0);
    int *row = kept > 2 ? add(l, &l->rows, sizeof *row, 1) : NULL;
    if (row) *row = kept;
}

static float of_fixed(FIXED value) { return (float)(value.value + value.fract / 65536.0); }
static bool read_lines(KitLetters *l, WCHAR code, GLYPHMETRICS *metrics)
{
    static const MAT2 plain = {{0, 1}, {0, 0}, {0, 0}, {0, 1}};
    /* The program's own size may be one that the kit has as pictures alone; this one has outlines, when the font has any. */
    const DWORD size = GetGlyphOutlineW(l->dc, code, GGO_NATIVE, metrics, 0, NULL, &plain);
    if (size == GDI_ERROR) return false;
    l->lines.count = l->rows.count = l->bytes.count = 0;
    char *bytes = size ? add(l, &l->bytes, 1, (int)size) : NULL;
    if (!size) return true;
    if (!bytes || GetGlyphOutlineW(l->dc, code, GGO_NATIVE, metrics, size, bytes, &plain) == GDI_ERROR) return false;
    /* The kit's outlines come without their level lines, so a row that goes on at the same height is one with the last. When it was
     * another part of the letter, that adds a level line there and back, which changes nothing about what is inside. */
    int from = 0;
    for (DWORD at = 0; at + sizeof(TTPOLYGONHEADER) <= size;) {
        const TTPOLYGONHEADER *head = (const TTPOLYGONHEADER *)(bytes + at);
        const POINTFLOAT start = {of_fixed(head->pfxStart.x), of_fixed(head->pfxStart.y)};
        if (l->lines.count > from && ((POINTFLOAT *)l->lines.items)[l->lines.count - 1].y != start.y) simpler(l, from), from = l->lines.count;
        POINTFLOAT *p = add(l, &l->lines, sizeof *p, 1);
        if (!p) return false;
        *p = start;
        for (DWORD inside = sizeof *head; inside < head->cb;) { /* the kit gives straight lines alone, close together */
            const TTPOLYCURVE *curve = (const TTPOLYCURVE *)(bytes + at + inside);
            p = add(l, &l->lines, sizeof *p, curve->cpfx);
            if (!p) return false;
            for (int i = 0; i < curve->cpfx; ++i) p[i] = (POINTFLOAT){of_fixed(curve->apfx[i].x), of_fixed(curve->apfx[i].y)};
            inside += (DWORD)(sizeof *curve + (curve->cpfx - 1) * sizeof(POINTFX));
        }
        at += head->cb;
    }
    if (l->lines.count > from) simpler(l, from);
    return !l->failed;
}

static void tessellate(KitLetters *l, const POINTFLOAT *p, const int *rows, int count, float scale, bool boundary)
{
    int all = 0;
    for (int i = 0; i < count; ++i) all += rows[i];
    l->corners.count = 0, l->made_count = 0, l->boundary = boundary;
    double(*at)[3] = all ? add(l, &l->corners, sizeof *at, all) : NULL;
    if (!at) return;
    glu.property(l->tessellator, TESS_BOUNDARY, boundary);
    glu.callback(l->tessellator, TESS_EDGE_FLAG + DATA, boundary ? NULL : (TessFunction)on_edge);
    glu.begin(l->tessellator, l);
    for (int i = 0; i < count; ++i) {
        glu.begin_row(l->tessellator);
        for (int n = 0; n < rows[i]; ++n, ++at, ++p) at[0][0] = p->x * scale, at[0][1] = p->y * scale, at[0][2] = 0, glu.vertex(l->tessellator, *at, *at);
        glu.end_row(l->tessellator);
    }
    glu.end(l->tessellator);
}

bool kit_letters_read(KitLetters *l, WCHAR code, KitLetter *out)
{
    GLYPHMETRICS metrics;
    l->failed = false;
    l->points.count = l->point_rows.count = l->triangles.count = 0;
    if (!read_lines(l, code, &metrics)) return false;
    /* First the outlines alone, where parts of a letter may lie on each other, and out of them the triangles. */
    tessellate(l, l->lines.items, l->rows.items, l->rows.count, 1.0f / EM, true);
    if (!l->failed) tessellate(l, l->points.items, l->point_rows.items, l->point_rows.count, 1, false);
    if (l->failed) return false;
    *out = (KitLetter){l->points.items, l->point_rows.items, l->point_rows.count, l->triangles.items, l->triangles.count,
                       {(float)metrics.gmBlackBoxX / EM, (float)metrics.gmBlackBoxY / EM, {(float)metrics.gmptGlyphOrigin.x / EM, (float)metrics.gmptGlyphOrigin.y / EM},
                        (float)metrics.gmCellIncX / EM, (float)metrics.gmCellIncY / EM}};
    return true;
}

static bool find_glu(void)
{
    static const char *const names[] = {"gluNewTess", "gluDeleteTess", "gluTessBeginPolygon", "gluTessBeginContour", "gluTessVertex", "gluTessEndContour",
                                        "gluTessEndPolygon", "gluTessProperty", "gluTessNormal", "gluTessCallback"};
    void *found[SDL_arraysize(names)];
    SDL_COMPILE_TIME_ASSERT(glu, sizeof found == sizeof glu);
    for (size_t i = 0; i < SDL_arraysize(names); ++i) if (!(found[i] = kit_gl_function(names[i]))) return false;
    memcpy(&glu, found, sizeof glu);
    return true;
}

KitLetters *kit_letters_open(HDC dc, float deviation)
{
    LOGFONTW font;
    TEXTMETRICA metrics;
    if (!find_glu() || !GetTextMetricsA(dc, &metrics) || !GetObjectW(GetCurrentObject(dc, OBJ_FONT), sizeof font, &font)) return NULL;
    KitLetters *l = SDL_calloc(1, sizeof *l);
    if (!l) return NULL;
    const int height = max(metrics.tmHeight - metrics.tmInternalLeading, 1);
    font.lfHeight = -EM, font.lfWidth = MulDiv(font.lfWidth, EM, height), font.lfEscapement = font.lfOrientation = 0;
    l->dc = CreateCompatibleDC(dc), l->font = CreateFontIndirectW(&font), l->tessellator = glu.make(), l->made = SDL_malloc(MADE * sizeof *l->made);
    l->deviation = max(deviation, 1.0f / EM);
    if (!l->dc || !l->font || !l->tessellator || !l->made) return kit_letters_close(l), NULL;
    l->old = SelectObject(l->dc, l->font);
    glu.property(l->tessellator, TESS_WINDING, NOT_ZERO), glu.normal(l->tessellator, 0, 0, 1);
    static const TessFunction calls[] = {(TessFunction)on_begin, (TessFunction)on_vertex, (TessFunction)on_end, (TessFunction)on_error, NULL, (TessFunction)on_combine};
    for (unsigned i = 0; i < SDL_arraysize(calls); ++i) if (calls[i]) glu.callback(l->tessellator, TESS_BEGIN + DATA + i, calls[i]);
    return l;
}

void kit_letters_close(KitLetters *l)
{
    if (!l) return;
    if (l->old) SelectObject(l->dc, l->old);
    if (l->dc) DeleteDC(l->dc);
    if (l->font) DeleteObject(l->font);
    if (l->tessellator) glu.drop(l->tessellator);
    List *const lists[] = {&l->lines, &l->rows, &l->bytes, &l->corners, &l->marks, &l->points, &l->point_rows, &l->triangles};
    for (size_t i = 0; i < SDL_arraysize(lists); ++i) SDL_free(lists[i]->items);
    SDL_free(l->made), SDL_free(l);
}

POINTFLOAT kit_letter_normal(const POINTFLOAT *row, int count, int line, bool at_end)
{
    POINTFLOAT out[2];
    for (int i = 0; i < 2; ++i) { /* of this line, and of the one that it meets there */
        const int n = i ? (line + (at_end ? 1 : count - 1)) % count : line;
        const POINTFLOAT a = row[n], b = row[(n + 1) % count];
        const float x = b.x - a.x, y = b.y - a.y, length = sqrtf(x * x + y * y);
        out[i] = length > 0 ? (POINTFLOAT){y / length, -x / length} : (POINTFLOAT){0, 0};
    }
    if (out[0].x * out[1].x + out[0].y * out[1].y < 0.8f) return out[0];
    const float x = out[0].x + out[1].x, y = out[0].y + out[1].y, length = sqrtf(x * x + y * y);
    return (POINTFLOAT){x / length, y / length};
}
