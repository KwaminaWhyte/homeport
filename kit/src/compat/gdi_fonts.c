#include "gdi_fonts.h"
#include "gdi_page_fonts.h"
#include "gdi_symbols.h"
#include "gdi_truetype.h"

#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct FontFile {
    char path[260];
    uint8_t *data;
    size_t size;
    TtFont tt;
    int refs;
    bool shareable;
    struct FontFile *next;
} FontFile;

typedef struct BakedIndex {
    GdiFontKey key;
    const uint8_t *record;
    size_t size;
} BakedIndex;

enum { SYMBOL_NONE, SYMBOL_ARROWS };

typedef struct Letter { /* of two bytes, or one that the font's file lacks */
    unsigned letter;
    int advance;
    GdiGlyph glyph;
    uint8_t *cells;
    struct Letter *next;
} Letter;

struct GdiRealFont {
    GdiFontKey key;
    RRGdiTextMetrics tm, logical_tm;
    int16_t advance[256], extent[256];
    int8_t *kerning;
    int8_t overhang[256][2];
    bool gray;
    const BakedIndex *baked;
    const FontFile *file;
    int symbols;
    double ppem, scale_x, scale_y;
    int embolden;
    const CodePage *page; /* NULL for 1252, as the letters below */
    const GdiPageFace *face;
    int half;             /* the width of a letter of one byte in such a face, when all have the same */
    double page_scale;    /* how much wider than high the Mac's letters are drawn */
    Letter *letters[128];
    uint8_t in_file[256]; /* of the single bytes: 0 not asked yet, 1 yes, 2 no */
    GdiGlyph glyphs[256];
    uint8_t *cells[256];
    bool ready[256];
    struct GdiRealFont *next;
};

static RRGdiReadFile file_reader;
static RRGdiLog log_sink;
static RRGdiFontMode mode = RR_GDI_FONTS_SHAREABLE;
static FontFile *files;
static uint8_t *baked_owned;
static const uint8_t *baked_data;
static size_t baked_size;
static BakedIndex *baked_index;
static size_t baked_count;
static GdiRealFont *realized;
static char missing_file[260];
static char **missing_seen;
static size_t missing_count;

static const char *const shareable_names[] = {"LiberationSans-Regular.ttf", "LiberationSans-Bold.ttf",
                                              "LiberationMono-Regular.ttf", "LiberationMono-Bold.ttf"};

void gdi_log(const char *format, ...)
{
    if (!log_sink) return;
    char message[512];
    va_list args;
    va_start(args, format);
    vsnprintf(message, sizeof message, format, args);
    va_end(args);
    log_sink(message);
}

void rr_gdi_set_file_reader(RRGdiReadFile reader) { file_reader = reader; }
void rr_gdi_set_log(RRGdiLog log) { log_sink = log; }

static bool read_whole(const char *path, uint8_t **data, size_t *size)
{
    if (file_reader) return file_reader(path, data, size);
    *data = NULL;
    *size = 0;
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    bool ok = !fseek(file, 0, SEEK_END);
    long length = ok ? ftell(file) : -1;
    ok = ok && length > 0 && length < (64L << 20) && !fseek(file, 0, SEEK_SET);
    uint8_t *buffer = ok ? malloc((size_t)length) : NULL;
    ok = buffer && fread(buffer, 1, (size_t)length, file) == (size_t)length;
    fclose(file);
    if (!ok) {
        free(buffer);
        return false;
    }
    *data = buffer;
    *size = (size_t)length;
    return true;
}

static uint32_t get32(const uint8_t *in) { return (uint32_t)in[0] | (uint32_t)in[1] << 8 | (uint32_t)in[2] << 16 | (uint32_t)in[3] << 24; }
static uint16_t get16(const uint8_t *in) { return (uint16_t)(in[0] | in[1] << 8); }

static bool same_face(const char *a, const char *b)
{
    for (; *a || *b; ++a, ++b)
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return false;
    return true;
}

/* Road Rash registers these faces from the four font DLLs in TEXT. */
bool gdi_game_face(const char *face)
{
    return same_face(face, "Badloc") || same_face(face, "Futura Condensed Regular") ||
           same_face(face, "Futura Condensed Bold") || same_face(face, "Futura Condensed Demi Regular");
}

bool gdi_same_key(const GdiFontKey *a, const GdiFontKey *b)
{
    const RRGdiLogFont *x = &a->log, *y = &b->log;
    return x->height == y->height && x->width == y->width && x->escapement == y->escapement &&
           x->orientation == y->orientation && x->weight == y->weight && x->italic == y->italic &&
           x->underline == y->underline && x->strike_out == y->strike_out && x->char_set == y->char_set &&
           x->out_precision == y->out_precision && x->pitch_and_family == y->pitch_and_family &&
           a->quality_class == b->quality_class && a->scale_num == b->scale_num && a->scale_den == b->scale_den &&
           same_face(x->face, y->face);
}

static void free_realized(void)
{
    while (realized) {
        GdiRealFont *next = realized->next;
        for (int i = 0; i < 256; ++i) free(realized->cells[i]);
        for (int i = 0; i < 128; ++i)
            for (Letter *one = realized->letters[i], *after; one; one = after) after = one->next, free(one->cells), free(one);
        free(realized->kerning);
        free(realized);
        realized = next;
    }
}

static void drop_baked(void)
{
    free(baked_index);
    baked_index = NULL;
    baked_count = 0;
    free(baked_owned);
    baked_owned = NULL;
    baked_data = NULL;
    baked_size = 0;
}

static bool index_baked(const uint8_t *data, size_t size)
{
    if (size < GDI_BAKED_HEADER || memcmp(data, "RR95GDIF", 8) || get32(data + 8) != GDI_BAKED_VERSION) return false;
    uint32_t count = get32(data + 12);
    if (count > 100000 || (uint64_t)GDI_BAKED_HEADER + (uint64_t)count * 4 > size) return false;
    BakedIndex *index = calloc(count ? count : 1, sizeof *index);
    if (!index) return false;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t at = get32(data + GDI_BAKED_HEADER + i * 4);
        uint32_t end = i + 1 < count ? get32(data + GDI_BAKED_HEADER + (i + 1) * 4) : (uint32_t)size;
        if (at > size || end > size || end < at || end - at < GDI_RECORD_DATA || !gdi_read_key(data + at, &index[i].key)) {
            free(index);
            return false;
        }
        index[i].record = data + at;
        index[i].size = end - at;
        uint32_t kern_at = get32(index[i].record + GDI_RECORD_KERNING), kern_count = get32(index[i].record + GDI_RECORD_KERNING + 4);
        if (kern_count && (kern_at > index[i].size || kern_count > (index[i].size - kern_at) / 4)) {
            free(index);
            return false;
        }
        for (int g = 0; g < 256; ++g) {
            const uint8_t *entry = index[i].record + GDI_RECORD_GLYPHS + g * 16;
            uint32_t offset = get32(entry + 8), bytes = get32(entry + 12);
            if (offset > index[i].size || bytes > index[i].size - offset) {
                free(index);
                return false;
            }
        }
    }
    baked_index = index;
    baked_count = count;
    baked_data = data;
    baked_size = size;
    return true;
}

bool rr_gdi_use_baked_fonts(const uint8_t *data, size_t size)
{
    free_realized();
    drop_baked();
    if (!data || !index_baked(data, size)) {
        mode = RR_GDI_FONTS_SHAREABLE;
        return false;
    }
    mode = RR_GDI_FONTS_WINDOWS;
    return true;
}

static FontFile *find_file(const char *path)
{
    for (FontFile *file = files; file; file = file->next)
        if (same_face(file->path, path)) return file;
    return NULL;
}

static FontFile *load_file(const char *path, bool shareable)
{
    FontFile *file = find_file(path);
    if (file) {
        ++file->refs;
        return file;
    }
    file = calloc(1, sizeof *file);
    if (!file) return NULL;
    snprintf(file->path, sizeof file->path, "%s", path);
    if (!read_whole(path, &file->data, &file->size) || !tt_open(&file->tt, file->data, file->size)) {
        free(file->data);
        free(file);
        return NULL;
    }
    file->refs = 1;
    file->shareable = shareable;
    file->next = files;
    files = file;
    return file;
}

int rr_gdi_add_font_file(const char *path)
{
    if (!path) return 0;
    if (load_file(path, false)) return 1;
    if (mode != RR_GDI_FONTS_WINDOWS) gdi_log("fonts: cannot read %s", path);
    return mode == RR_GDI_FONTS_WINDOWS ? 1 : 0;
}

bool rr_gdi_remove_font_file(const char *path)
{
    FontFile **link = &files;
    for (; *link; link = &(*link)->next) {
        if (!same_face((*link)->path, path)) continue;
        FontFile *file = *link;
        if (--file->refs > 0) return true;
        *link = file->next;
        for (GdiRealFont *font = realized; font; font = font->next)
            if (font->file == file) font->file = NULL;
        free(file->data);
        free(file);
        return true;
    }
    return mode == RR_GDI_FONTS_WINDOWS;
}

void rr_gdi_fonts_reset(void)
{
    free_realized();
    drop_baked();
    while (files) {
        FontFile *next = files->next;
        free(files->data);
        free(files);
        files = next;
    }
    for (size_t i = 0; i < missing_count; ++i) free(missing_seen[i]);
    free(missing_seen);
    missing_seen = NULL;
    missing_count = 0;
    missing_file[0] = 0;
    mode = RR_GDI_FONTS_SHAREABLE;
}

RRGdiFontMode rr_gdi_font_mode(RRGdiFontMode wanted, const char *baked_path, const char *shareable_folder,
                               const char *missing_path)
{
    free_realized();
    drop_baked();
    mode = RR_GDI_FONTS_SHAREABLE;
    snprintf(missing_file, sizeof missing_file, "%s", missing_path ? missing_path : "");
    if (shareable_folder) {
        for (size_t i = 0; i < sizeof shareable_names / sizeof shareable_names[0]; ++i) {
            char path[300];
            size_t length = strlen(shareable_folder);
            const char *slash = length && shareable_folder[length - 1] != '/' && shareable_folder[length - 1] != '\\' ? "/" : "";
            snprintf(path, sizeof path, "%s%s%s", shareable_folder, slash, shareable_names[i]);
            if (!find_file(path) && !load_file(path, true)) gdi_log("fonts: shareable font missing: %s", path);
        }
    }
    if (wanted == RR_GDI_FONTS_WINDOWS) {
        uint8_t *data = NULL;
        size_t size = 0;
        if (baked_path && read_whole(baked_path, &data, &size) &&
            gdi_unpack_fonts(&data, &size) && index_baked(data, size)) {
            baked_owned = data;
            mode = RR_GDI_FONTS_WINDOWS;
            gdi_log("fonts: windows mode, %zu baked fonts from %s", baked_count, baked_path);
        } else {
            free(data);
            gdi_log("fonts: no usable baked font file at %s, using shareable fonts", baked_path ? baked_path : "(none)");
        }
    }
    if (mode == RR_GDI_FONTS_SHAREABLE) gdi_log("fonts: shareable mode");
    return mode;
}

RRGdiFontMode rr_gdi_font_mode_in_use(void) { return mode; }

static void note_missing(const GdiFontKey *key)
{
    char line[256];
    gdi_format_key(key, line, sizeof line);
    for (size_t i = 0; i < missing_count; ++i)
        if (!strcmp(missing_seen[i], line)) return;
    char **grown = realloc(missing_seen, (missing_count + 1) * sizeof *grown);
    if (!grown) return;
    missing_seen = grown;
    missing_seen[missing_count] = malloc(strlen(line) + 1);
    if (!missing_seen[missing_count]) return;
    strcpy(missing_seen[missing_count++], line);
    gdi_log("fonts: not in the baked file, drawn with shareable fonts: %s", line);
    if (missing_file[0]) {
        FILE *out = fopen(missing_file, "a");
        if (out) {
            fprintf(out, "%s\n", line);
            fclose(out);
        }
    }
}

static const FontFile *shareable_file(const char *name)
{
    for (const FontFile *file = files; file; file = file->next) {
        const char *base = strrchr(file->path, '/');
        const char *back = strrchr(file->path, '\\');
        if (back > base) base = back;
        base = base ? base + 1 : file->path;
        if (file->shareable && same_face(base, name)) return file;
    }
    return NULL;
}

static bool face_is(const char *face, const char *const *names)
{
    for (; *names; ++names)
        if (same_face(face, *names)) return true;
    return false;
}

static const FontFile *pick_source(const RRGdiLogFont *log, int *symbols)
{
    *symbols = SYMBOL_NONE;
    static const char *const wingdings[] = {"Wingdings", NULL};
    if (face_is(log->face, wingdings) || log->char_set == RR_GDI_SYMBOL_CHARSET) {
        *symbols = SYMBOL_ARROWS;
        return NULL;
    }
    for (const FontFile *file = files; file; file = file->next) {
        if (file->shareable) continue;
        char full[100];
        snprintf(full, sizeof full, "%s %s", file->tt.family, file->tt.subfamily);
        if (same_face(file->tt.family, log->face) || same_face(full, log->face) || gdi_file_has_name(&file->tt, log->face)) return file;
    }
    static const char *const mono[] = {"Courier New", "New Courier", "New Courier Bold", "Courier", "Fixedsys",
                                       "Terminal", "Lucida Console", "Consolas", NULL};
    bool bold = log->weight >= 600;
    const FontFile *file = NULL;
    if (face_is(log->face, mono) || ((log->pitch_and_family & 3) == 1 && !face_is(log->face, (const char *const[]){"Arial", NULL})))
        file = shareable_file(bold ? "LiberationMono-Bold.ttf" : "LiberationMono-Regular.ttf");
    if (!file) file = shareable_file(bold ? "LiberationSans-Bold.ttf" : "LiberationSans-Regular.ttf");
    if (!file) file = shareable_file("LiberationSans-Regular.ttf");
    return file;
}

/* Where the program has a page of its own, a letter of two bytes comes from a file only when that is the program's. */
static uint16_t file_glyph(const GdiRealFont *font, unsigned letter)
{
    if (!font->file) return 0;
    const TtFont *tt = &font->file->tt;
    if (!font->page || (tt->symbol && letter < 0x100)) return tt_glyph(tt, (uint8_t)letter);
    const uint16_t code = font->page->wide[letter];
    return code == NO_LETTER || (letter > 0xff && font->file->shareable) ? 0 : tt_glyph_of_code(tt, code);
}

static bool from_the_mac(const GdiRealFont *font, unsigned letter)
{
    return font->page && !font->baked && !font->symbols && letter > 0x7f && !file_glyph(font, letter);
}

/* The lines are only made when `out` is there. */
static bool mac_letter(const GdiRealFont *font, uint16_t code, bool two, TtOutline *out, int *advance)
{
    const RRGdiLogFont *log = &font->key.log;
    const bool serif = font->face ? font->face->serif : (log->pitch_and_family & 0xf0) == 0x10, bold = log->weight >= 600;
    TtOutline lines = {0};
    double width = font->ppem;
    if (code == NO_LETTER) code = font->page->number == 932 ? 0x30fb : '?'; /* as the conversion does it */
    const bool found = gdi_mac_letter(code, serif, bold, font->ppem, log->italic ? 0.2 : 0, &lines, &width);
    double scale = font->page_scale, across = 0;
    *advance = (int)floor(width * scale + 0.5);
    if (font->half) {
        *advance = two ? 2 * font->half : font->half;
        if (width * scale > *advance) scale = *advance / width;
        across = (*advance - width * scale) / 2;
    }
    for (int i = 0; i < lines.count; ++i) {
        lines.edges[i].x0 = (float)(lines.edges[i].x0 * scale + across);
        lines.edges[i].x1 = (float)(lines.edges[i].x1 * scale + across);
    }
    if (out) *out = lines;
    else tt_outline_free(&lines);
    return found;
}

bool gdi_font_mac_letter(const GdiRealFont *font, uint32_t code, TtOutline *out, int *advance)
{
    char bytes[2];
    if (!font->page || !code || code >= NO_LETTER) return false;
    const int size = kit_page_write(font->page, (uint16_t)code, bytes);
    if (size == 1 && !from_the_mac(font, (uint8_t)bytes[0])) return false;
    if (size == 2 && !from_the_mac(font, (unsigned)(uint8_t)bytes[0] << 8 | (uint8_t)bytes[1])) return false;
    if (!size && (font->baked || font->symbols || (font->file && tt_glyph_of_code(&font->file->tt, code)))) return false;
    return mac_letter(font, (uint16_t)code, size != 1, out, advance);
}

static int round_half_up(double value) { return (int)floor(value + 0.5); }

static void logical_metrics(GdiRealFont *font)
{
    font->logical_tm = font->tm;
    if (font->key.scale_num != font->key.scale_den) {
        const RRGdiTextMetrics *tm = &font->tm;
        RRGdiTextMetrics *l = &font->logical_tm;
        double back = (double)font->key.scale_den / font->key.scale_num;
        l->height = round_half_up(tm->height * back);
        l->ascent = round_half_up(tm->ascent * back);
        l->descent = l->height - l->ascent;
        l->internal_leading = round_half_up(tm->internal_leading * back);
        l->external_leading = round_half_up(tm->external_leading * back);
        l->ave_char_width = round_half_up(tm->ave_char_width * back);
        l->max_char_width = round_half_up(tm->max_char_width * back);
    }
}

static void symbol_metrics(GdiRealFont *font)
{
    const RRGdiLogFont *log = &font->key.log;
    int ppem = gdi_symbol_ppem(log->height, font->key.scale_num, font->key.scale_den);
    GdiSymbolSize size;
    gdi_symbol_size(ppem, &size);
    RRGdiTextMetrics *tm = &font->tm;
    memset(tm, 0, sizeof *tm);
    font->ppem = ppem;
    font->scale_x = font->scale_y = ppem / 1000.0;
    tm->ascent = size.ascent;
    tm->descent = size.descent;
    tm->height = size.ascent + size.descent;
    tm->internal_leading = tm->height > ppem ? tm->height - ppem : 0;
    tm->ave_char_width = size.ave_char_width;
    tm->max_char_width = size.max_char_width;
    tm->weight = log->weight ? log->weight : 400;
    tm->digitized_aspect_x = tm->digitized_aspect_y = 96;
    tm->first_char = 30;
    tm->last_char = 255;
    tm->default_char = 31;
    tm->break_char = 32;
    tm->italic = log->italic;
    tm->underlined = log->underline;
    tm->struck_out = log->strike_out;
    tm->pitch_and_family = 7;
    tm->char_set = RR_GDI_SYMBOL_CHARSET;
    for (int c = 0; c < 256; ++c) {
        font->advance[c] = (int16_t)(c < 0x20 && c != 1 ? 0 : gdi_symbol_advance(&size, (uint8_t)c));
        font->extent[c] = (int16_t)gdi_symbol_advance(&size, (uint8_t)c);
    }
    logical_metrics(font);
}

static void kerning_of(GdiRealFont *font)
{
    if (!font->file || !font->file->tt.positioning || !font->file->tt.kern_count) return;
    font->kerning = calloc(65536, 1);
    uint16_t glyphs[256];
    for (int c = 0; c < 256; ++c) glyphs[c] = file_glyph(font, (unsigned)c);
    for (int a = 0x20; font->kerning && a < 256; ++a)
        for (int b = 0x20; b < 256; ++b) {
            int value = tt_kerning(&font->file->tt, glyphs[a], glyphs[b]);
            if (value) font->kerning[a << 8 | b] = (int8_t)round_half_up(value * font->scale_x);
        }
}

/* A Japanese, Chinese or Korean face: the cell is the em. */
static void page_metrics(GdiRealFont *font)
{
    const RRGdiLogFont *log = &font->key.log;
    const double scale = (double)font->key.scale_num / font->key.scale_den, height = log->height * scale;
    const TtFont *tt = font->file ? &font->file->tt : NULL;
    int ppem = round_half_up(height ? fabs(height) : 12 * scale);
    if (ppem < 1) ppem = 1;
    int half = log->width > 0 ? round_half_up(log->width * scale) : (ppem + 1) / 2;
    if (half < 1) half = 1;
    const double natural = tt ? tt_advance(tt, tt_glyph_of_code(tt, 'x')) : 0;
    font->ppem = ppem;
    font->scale_y = tt ? (double)ppem / tt->units_per_em : 1;
    font->page_scale = log->width > 0 ? 2.0 * half / ppem : 1;
    font->scale_x = font->face->fixed && natural > 0 ? half / natural : font->scale_y * font->page_scale;
    font->half = font->face->fixed ? half : 0;
    RRGdiTextMetrics *tm = &font->tm;
    memset(tm, 0, sizeof *tm);
    tm->height = ppem;
    tm->ascent = round_half_up(ppem * font->face->ascent);
    tm->descent = ppem - tm->ascent;
    tm->ave_char_width = half;
    tm->max_char_width = 2 * half;
    tm->weight = log->weight ? log->weight : 400;
    tm->digitized_aspect_x = tm->digitized_aspect_y = 96;
    tm->first_char = 30, tm->last_char = 255, tm->default_char = 31, tm->break_char = 32;
    tm->italic = log->italic, tm->underlined = log->underline, tm->struck_out = log->strike_out;
    tm->pitch_and_family = (uint8_t)((font->face->serif ? 0x10 : font->face->fixed ? 0x30 : 0x20) | 0x06 | (font->face->fixed ? 0 : 1));
    tm->char_set = gdi_page_charset();
    for (unsigned c = 0; c < 256; ++c) {
        const uint16_t glyph = file_glyph(font, c);
        font->extent[c] = (int16_t)(font->half ? font->half : tt ? round_half_up(tt_advance(tt, glyph) * font->scale_x) : half);
        font->advance[c] = c < 0x20 && c != 1 ? 0 : font->extent[c];
    }
    if (!font->half) kerning_of(font);
    logical_metrics(font);
}

static void shareable_metrics(GdiRealFont *font)
{
    if (font->symbols) {
        symbol_metrics(font);
        return;
    }
    if (font->face) {
        page_metrics(font);
        return;
    }
    const RRGdiLogFont *log = &font->key.log;
    double scale = (double)font->key.scale_num / font->key.scale_den;
    double height = log->height * scale;
    RRGdiTextMetrics *tm = &font->tm;
    memset(tm, 0, sizeof *tm);
    double upem = 1000, win_ascent = 880, win_descent = 120, avg = 820, max_width = 1000, gap = 0;
    if (font->file) {
        const TtFont *tt = &font->file->tt;
        upem = tt->units_per_em;
        win_ascent = tt->win_ascent;
        win_descent = tt->win_descent;
        avg = tt->x_avg_char_width;
        max_width = tt->advance_max;
        double hhea_total = tt->hhea_ascender - tt->hhea_descender;
        gap = tt->hhea_line_gap - ((win_ascent + win_descent) - hhea_total);
        if (gap < 0) gap = 0;
    }
    if (height > 0) height = round_half_up(height);
    double cell = win_ascent + win_descent;
    double ppem = height > 0 ? round_half_up(height * upem / cell) : height < 0 ? -height : 12 * scale;
    /* Match the Arial Bold substitution on the splash by fitting the em and line gap. */
    bool splash = height > 0 && font->file && font->file->shareable && same_face(log->face, "Arial Narrow");
    if (splash) ppem = floor(height * upem / (cell + gap));
    if (ppem < 1) ppem = 1;
    font->ppem = ppem;
    font->scale_y = ppem / upem;
    font->scale_x = font->scale_y;
    double metric_scale = height > 0 ? height / cell : font->scale_y;
    tm->ascent = round_half_up(win_ascent * metric_scale);
    tm->descent = round_half_up(win_descent * metric_scale);
    tm->height = tm->ascent + tm->descent;
    tm->internal_leading = tm->height - round_half_up(ppem);
    if (tm->internal_leading < 0) tm->internal_leading = 0;
    tm->external_leading = round_half_up(gap * font->scale_y);
    tm->ave_char_width = round_half_up(avg * font->scale_x);
    tm->max_char_width = round_half_up(max_width * font->scale_x);
    bool bold_face = font->file && font->file->tt.weight_class >= 600;
    font->embolden = log->weight >= 600 && !bold_face ? 1 : 0;
    tm->weight = log->weight ? log->weight : 400;
    tm->overhang = 0;
    tm->digitized_aspect_x = tm->digitized_aspect_y = 96;
    tm->first_char = 30;
    tm->last_char = 255;
    tm->default_char = 31;
    tm->break_char = 32;
    tm->italic = log->italic;
    tm->underlined = log->underline;
    tm->struck_out = log->strike_out;
    tm->pitch_and_family = (uint8_t)((log->pitch_and_family & 0xf0) | 0x06 | ((log->pitch_and_family & 3) == 1 ? 0 : 1));
    tm->char_set = font->page && log->char_set <= 1 && font->file && !font->file->tt.symbol ? gdi_page_charset() : log->char_set;
    if (height > 0 && !splash && font->file && !tt_has_device_advances(&font->file->tt, (int)ppem))
        font->scale_x = font->scale_y = height / cell;
    /* Keep the fallback face's natural proportions unless GDI requests a width. */
    bool explicit_width = log->width > 0 && avg > 0;
    if (explicit_width) {
        font->scale_x = log->width * scale / avg;
        tm->ave_char_width = round_half_up(avg * font->scale_x);
        tm->max_char_width = round_half_up(max_width * font->scale_x);
    }
    for (int c = 0; c < 256; ++c) {
        int advance;
        if (font->file) {
            uint16_t glyph = file_glyph(font, (unsigned)c);
            int device = ppem == floor(ppem) && !explicit_width ? tt_device_advance(&font->file->tt, glyph, (int)ppem) : -1;
            advance = device >= 0 ? device : round_half_up(tt_advance(&font->file->tt, glyph) * font->scale_x);
        } else {
            advance = tm->ave_char_width;
        }
        font->advance[c] = (int16_t)(advance + font->embolden);
        font->extent[c] = font->advance[c];
        if (c < 0x20 && c != 1) font->advance[c] = 0;
    }
    if (font->embolden) tm->ave_char_width += 1;
    font->page_scale = font->scale_y > 0 ? font->scale_x / font->scale_y : 1;
    kerning_of(font);
    logical_metrics(font);
}

static void baked_metrics(GdiRealFont *font)
{
    const uint8_t *record = font->baked->record;
    gdi_read_metrics(record + GDI_RECORD_TM, &font->tm);
    gdi_read_metrics(record + GDI_RECORD_LOGICAL_TM, &font->logical_tm);
    for (int c = 0; c < 256; ++c) {
        font->advance[c] = (int16_t)get16(record + GDI_RECORD_ADVANCE + c * 2);
        font->extent[c] = (int16_t)get16(record + GDI_RECORD_EXTENT + c * 2);
        font->overhang[c][0] = (int8_t)record[GDI_RECORD_OVERHANG + c * 2];
        font->overhang[c][1] = (int8_t)record[GDI_RECORD_OVERHANG + c * 2 + 1];
    }
    uint32_t offset = get32(record + GDI_RECORD_KERNING), count = get32(record + GDI_RECORD_KERNING + 4);
    if (count && offset <= font->baked->size && count <= (font->baked->size - offset) / 4) {
        font->kerning = calloc(65536, 1);
        for (uint32_t i = 0; font->kerning && i < count; ++i) {
            const uint8_t *pair = record + offset + i * 4;
            font->kerning[pair[0] << 8 | pair[1]] = (int8_t)pair[2];
        }
    }
}

const GdiRealFont *gdi_realize(const GdiFontKey *key)
{
    for (GdiRealFont *font = realized; font; font = font->next)
        if (gdi_same_key(&font->key, key)) return font;
    GdiRealFont *font = calloc(1, sizeof *font);
    if (!font) return NULL;
    font->key = *key;
    font->gray = key->quality_class != GDI_MONO;
    font->page = kit_own_page();
    if (mode == RR_GDI_FONTS_WINDOWS && !gdi_game_face(key->log.face)) {
        for (size_t i = 0; i < baked_count; ++i)
            if (gdi_same_key(&baked_index[i].key, key)) {
                font->baked = &baked_index[i];
                break;
            }
        if (!font->baked) note_missing(key);
    }
    if (font->baked) {
        baked_metrics(font);
    } else {
        font->file = pick_source(&key->log, &font->symbols);
        if (font->page && !font->symbols && (!font->file || font->file->shareable)) font->face = gdi_page_face(&key->log);
        if (font->face) {
            const char *base = font->face->fixed ? "LiberationMono" : "LiberationSans";
            char name[40];
            snprintf(name, sizeof name, "%s-%s.ttf", base, key->log.weight >= 600 ? "Bold" : "Regular");
            const FontFile *file = shareable_file(name);
            if (file) font->file = file;
        }
        shareable_metrics(font);
    }
    font->next = realized;
    realized = font;
    return font;
}

const RRGdiTextMetrics *gdi_font_metrics(const GdiRealFont *font) { return &font->tm; }
const RRGdiTextMetrics *gdi_font_logical_metrics(const GdiRealFont *font) { return &font->logical_tm; }
unsigned gdi_letter_at(const char *text, int available, int *size)
{
    *size = kit_letter_size(text, available);
    return *size == 2 ? (unsigned)(uint8_t)text[0] << 8 | (uint8_t)text[1] : (uint8_t)text[0];
}
static const Letter *letter_of(const GdiRealFont *font, unsigned letter);
int gdi_font_advance(const GdiRealFont *font, unsigned letter)
{
    const Letter *own = font->page ? letter_of(font, letter) : NULL;
    return own ? own->advance : font->advance[letter & 0xff];
}
int gdi_font_extent(const GdiRealFont *font, unsigned letter)
{
    const Letter *own = font->page ? letter_of(font, letter) : NULL;
    return own ? own->advance : font->extent[letter & 0xff];
}
int gdi_font_kerning(const GdiRealFont *font, uint8_t left, uint8_t right)
{
    return font->kerning ? font->kerning[left << 8 | right] : 0;
}
bool gdi_font_gray(const GdiRealFont *font) { return font->gray; }

void gdi_font_overhang(const GdiRealFont *font, unsigned letter, int *left, int *right)
{
    if (font->baked) {
        *left = font->overhang[letter & 0xff][0];
        *right = font->overhang[letter & 0xff][1];
        return;
    }
    const GdiGlyph *glyph = gdi_font_glyph(font, letter);
    *left = glyph->width && glyph->left < 0 ? glyph->left : 0;
    int beyond = glyph->left + glyph->width - gdi_font_advance(font, letter);
    *right = glyph->width && beyond > 0 ? beyond : 0;
}

bool gdi_font_outlines(const GdiRealFont *font, GdiOutlineFont *out)
{
    if (!font->file) return false;
    const TtFont *tt = &font->file->tt;
    *out = (GdiOutlineFont){tt, font->ppem, font->scale_x, font->scale_y, font->key.log.italic && !tt->italic ? 0.2 : 0, font->embolden};
    return true;
}

const TtFont *gdi_font_file(int index, bool *own)
{
    const FontFile *file = files;
    while (file && index--) file = file->next;
    if (file) *own = !file->shareable;
    return file ? &file->tt : NULL;
}

const TtFont *gdi_font_at(const char *path)
{
    const FontFile *file = find_file(path);
    return file ? &file->tt : NULL;
}

static bool baked_glyph(GdiRealFont *font, uint8_t ch)
{
    const uint8_t *entry = font->baked->record + GDI_RECORD_GLYPHS + ch * 16;
    GdiGlyph *glyph = &font->glyphs[ch];
    glyph->left = (int16_t)get16(entry);
    glyph->top = (int16_t)get16(entry + 2);
    glyph->width = get16(entry + 4);
    glyph->height = get16(entry + 6);
    size_t count = (size_t)glyph->width * glyph->height;
    if (!count) return true;
    uint8_t *cells = malloc(count);
    if (!cells) return false;
    uint32_t offset = get32(entry + 8), bytes = get32(entry + 12);
    if (!gdi_decode_cells(font->baked->record + offset, bytes, cells, count)) {
        free(cells);
        glyph->width = glyph->height = 0;
        return false;
    }
    font->cells[ch] = cells;
    glyph->levels = cells;
    return true;
}

static void draw_outline(const GdiRealFont *font, TtOutline outline, bool ok, bool one_bit, bool fine, int embolden, GdiGlyph *glyph, uint8_t **owned);

static void shareable_glyph(GdiRealFont *font, uint8_t ch)
{
    TtOutline outline = {0};
    bool ok, one_bit = false;
    if (font->symbols) ok = gdi_symbol_outline((int)font->ppem, font->gray, font->tm.ascent, ch, &outline, &one_bit);
    else if (font->file) ok = tt_outline(&font->file->tt, file_glyph(font, ch), font->scale_x, font->scale_y,
                                       font->key.log.italic && !font->file->tt.italic ? 0.2 : 0, &outline);
    else ok = false;
    draw_outline(font, outline, ok, one_bit, false, font->embolden, &font->glyphs[ch], &font->cells[ch]);
}

/* Takes the outline. `fine`: a letter of many thin lines, which Windows has as a picture made by hand in small sizes. It gets
 * darker there, or it would fade away. */
static void draw_outline(const GdiRealFont *font, TtOutline outline, bool ok, bool one_bit, bool fine, int embolden, GdiGlyph *glyph, uint8_t **owned)
{
    if (!ok || !outline.count) {
        tt_outline_free(&outline);
        return;
    }
    double minx = outline.edges[0].x0, maxx = minx, miny = outline.edges[0].y0, maxy = miny;
    for (int i = 0; i < outline.count; ++i) {
        const TtEdge *e = &outline.edges[i];
        double xs[2] = {e->x0, e->x1}, ys[2] = {e->y0, e->y1};
        for (int k = 0; k < 2; ++k) {
            if (xs[k] < minx) minx = xs[k];
            if (xs[k] > maxx) maxx = xs[k];
            if (ys[k] < miny) miny = ys[k];
            if (ys[k] > maxy) maxy = ys[k];
        }
    }
    int ascent = font->tm.ascent;
    int left = (int)floor(minx), right = (int)ceil(maxx) + embolden;
    int top = (int)floor(miny + ascent), bottom = (int)ceil(maxy + ascent);
    int width = right - left, height = bottom - top;
    if (width <= 0 || height <= 0 || width > 4096 || height > 4096) {
        tt_outline_free(&outline);
        return;
    }
    int samples = fine || (font->gray && !one_bit) ? 4 : 1;
    uint8_t *cells = malloc((size_t)width * height);
    if (cells) {
        tt_rasterize(&outline, -left, ascent - top, width, height, samples, cells);
        if (font->gray && one_bit)
            for (size_t i = 0; i < (size_t)width * height; ++i) cells[i] = cells[i] ? 15 : 0;
        else if (font->gray)
            for (size_t i = 0; i < (size_t)width * height; ++i) cells[i] = cells[i] >= 2 ? (uint8_t)(cells[i] - 1) : 0;
        for (size_t i = 0; fine && i < (size_t)width * height; ++i) {
            if (!font->gray) cells[i] = cells[i] >= 6;
            else if (font->ppem < 24) cells[i] = (uint8_t)(cells[i] * 8 / 5);
        }
        if (embolden)
            for (int y = 0; y < height; ++y)
                for (int x = width - 1; x > 0; --x) {
                    uint8_t *cell = &cells[(size_t)y * width + x];
                    if (cell[-1] > *cell) *cell = cell[-1];
                }
        for (size_t i = 0; i < (size_t)width * height; ++i)
            if (cells[i] > 15) cells[i] = 15;
        glyph->left = (int16_t)left;
        glyph->top = (int16_t)top;
        glyph->width = (uint16_t)width;
        glyph->height = (uint16_t)height;
        glyph->levels = cells;
        *owned = cells;
    }
    tt_outline_free(&outline);
}

/* NULL for a letter that the arrays for single bytes have. */
static const Letter *letter_of(const GdiRealFont *constant, unsigned letter)
{
    GdiRealFont *font = (GdiRealFont *)constant;
    if (letter < 0x80 || font->baked || font->symbols || (letter < 0x100 && font->in_file[letter] == 1)) return NULL;
    Letter **chain = &font->letters[(letter ^ letter >> 8) & 127];
    for (Letter *one = *chain; one; one = one->next) if (one->letter == letter) return one;
    const bool mac = from_the_mac(font, letter);
    if (letter < 0x100) font->in_file[letter] = mac ? 2 : 1;
    Letter *one = mac || letter > 0xff ? calloc(1, sizeof *one) : NULL;
    if (!one) return NULL;
    one->letter = letter;
    TtOutline outline = {0};
    bool drawn;
    if (mac) {
        drawn = mac_letter(font, font->page->wide[letter], letter > 0xff, &outline, &one->advance);
    } else {
        const TtFont *tt = &font->file->tt;
        const uint16_t glyph = file_glyph(font, letter);
        one->advance = round_half_up(tt_advance(tt, glyph) * font->scale_x) + font->embolden;
        drawn = tt_outline(tt, glyph, font->scale_x, font->scale_y, font->key.log.italic && !tt->italic ? 0.2 : 0, &outline);
    }
    draw_outline(font, outline, drawn, false, mac, mac ? 0 : font->embolden, &one->glyph, &one->cells);
    one->next = *chain;
    return *chain = one;
}

const GdiGlyph *gdi_font_glyph(const GdiRealFont *constant, unsigned letter)
{
    GdiRealFont *font = (GdiRealFont *)constant;
    const Letter *own = font->page ? letter_of(font, letter) : NULL;
    if (own) return &own->glyph;
    const uint8_t ch = (uint8_t)letter;
    if (!font->ready[ch]) {
        font->ready[ch] = true;
        if (font->baked) baked_glyph(font, ch);
        else shareable_glyph(font, ch);
    }
    return &font->glyphs[ch];
}
