/* Tables from the Mac's own text conversion, made when a page is first asked for. */
#include "code_page.h"

#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <wctype.h>
#ifdef __APPLE__
#include <CoreFoundation/CoreFoundation.h>
#include <xlocale.h>
#else
#include <locale.h>
#endif

extern const unsigned kit_code_page __attribute__((weak)); /* names.c of a converted game */

static CodePage pages[] = {
    {932, 932, 0x411, "Japanese_Japan", {0x81, 0x9f, 0xe0, 0xfc}, 0, 0}, {936, 936, 0x804, "Chinese_China", {0x81, 0xfe}, 0, 0},
    {949, 949, 0x412, "Korean_Korea", {0x81, 0xfe}, 0, 0}, {950, 950, 0x404, "Chinese_Taiwan", {0x81, 0xfe}, 0, 0},
    {874, 874, 0x41e, "Thai_Thailand", {0}, 0, 0}, {1250, 852, 0, "Polish_Poland", {0}, 0, 0}, {1251, 866, 0x419, "Russian_Russia", {0}, 0, 0},
    {1253, 737, 0x408, "Greek_Greece", {0}, 0, 0}, {1254, 857, 0x41f, "Turkish_Turkey", {0}, 0, 0}, {1255, 862, 0x40d, "Hebrew_Israel", {0}, 0, 0},
    {1256, 720, 0x401, "Arabic_Saudi Arabia", {0}, 0, 0}, {1257, 775, 0, "Lithuanian_Lithuania", {0}, 0, 0},
    {1258, 1258, 0x42a, "Vietnamese_Vietnam", {0}, 0, 0},
    /* never a program's own: what DOS programs wrote, and a few that are asked for by number */
    {437, 0, 0, 0, {0}, 0, 0}, {720, 0, 0, 0, {0}, 0, 0}, {737, 0, 0, 0, {0}, 0, 0}, {775, 0, 0, 0, {0}, 0, 0}, {850, 0, 0, 0, {0}, 0, 0},
    {852, 0, 0, 0, {0}, 0, 0}, {855, 0, 0, 0, {0}, 0, 0}, {857, 0, 0, 0, {0}, 0, 0}, {860, 0, 0, 0, {0}, 0, 0}, {861, 0, 0, 0, {0}, 0, 0},
    {862, 0, 0, 0, {0}, 0, 0}, {863, 0, 0, 0, {0}, 0, 0}, {865, 0, 0, 0, {0}, 0, 0}, {866, 0, 0, 0, {0}, 0, 0},
    {20866, 0, 0, 0, {0}, 0, 0}, {28591, 0, 0, 0, {0}, 0, 0}, {28592, 0, 0, 0, {0}, 0, 0}, {28595, 0, 0, 0, {0}, 0, 0},
};

#ifdef __APPLE__
static uint16_t decoded(CFStringEncoding encoding, const uint8_t *bytes, int count)
{
    UniChar letter = NO_LETTER;
    CFStringRef text = CFStringCreateWithBytes(NULL, bytes, count, encoding, false);
    if (!text) return letter;
    if (CFStringGetLength(text) == 1) CFStringGetCharacters(text, CFRangeMake(0, 1), &letter);
    CFRelease(text);
    return letter;
}

/* Some letters stand in a page twice. The way back leads to the place that the Mac, like Windows, prefers. */
static uint16_t encoded(CFStringEncoding encoding, uint16_t letter)
{
    uint8_t out[8];
    CFIndex used = 0;
    CFStringRef text = CFStringCreateWithCharacters(NULL, &letter, 1);
    if (!text) return 0;
    CFStringGetBytes(text, CFRangeMake(0, 1), encoding, 0, false, out, sizeof out, &used);
    CFRelease(text);
    return used == 1 ? out[0] : used == 2 ? (uint16_t)(out[0] << 8 | out[1]) : 0;
}

static bool fill(CodePage *page)
{
    CFStringEncoding encoding = CFStringConvertWindowsCodepageToEncoding(page->number);
    const size_t letters = page->leads[1] ? 0x10000 : 0x100;
    uint16_t *wide = malloc(letters * sizeof *wide), *bytes = calloc(0x10000, sizeof *bytes);
    if (encoding == kCFStringEncodingInvalidId || !wide || !bytes) return free(wide), free(bytes), false;
    memset(wide, 0xff, letters * sizeof *wide);
    for (unsigned byte = 0; byte < 256; ++byte) {
        const uint8_t one = (uint8_t)byte;
        if (kit_page_lead(page, one)) continue;
        uint16_t letter = byte < 0x80 ? (uint16_t)byte : decoded(encoding, &one, 1);
        if (letter == NO_LETTER && page->number == 936 && byte == 0x80) letter = 0x20ac;
        /* A byte without a letter: a control code, or one of Unicode's private letters. So it comes back as it was. */
        if (letter == NO_LETTER) letter = (uint16_t)(byte <= 0xa0 ? byte : 0xf800 + byte);
        wide[byte] = letter;
        bytes[letter] = (uint16_t)byte;
    }
    for (unsigned first = 0; first < 256 && letters > 0x100; ++first) {
        if (!kit_page_lead(page, (uint8_t)first)) continue;
        for (unsigned second = 0x40; second < 0xff; ++second) {
            const uint8_t two[2] = {(uint8_t)first, (uint8_t)second};
            const uint16_t letter = decoded(encoding, two, 2), pair = (uint16_t)(first << 8 | second);
            if (letter == NO_LETTER) continue;
            wide[pair] = letter;
            const uint16_t before = bytes[letter], better = before ? encoded(encoding, letter) : pair;
            if (!before || better == pair) bytes[letter] = pair;
        }
    }
    page->bytes = bytes;
    __atomic_store_n(&page->wide, wide, __ATOMIC_RELEASE);
    return true;
}
#else
static bool fill(CodePage *page) { return (void)page, false; } /* only the Mac's conversion is known here */
#endif

const CodePage *kit_page(unsigned number)
{
    static pthread_mutex_t one_at_a_time = PTHREAD_MUTEX_INITIALIZER;
    for (size_t i = 0; i < sizeof pages / sizeof *pages; ++i) {
        CodePage *page = &pages[i];
        if (page->number != number) continue;
        if (__atomic_load_n(&page->wide, __ATOMIC_ACQUIRE)) return page;
        pthread_mutex_lock(&one_at_a_time);
        const bool there = page->wide || fill(page);
        pthread_mutex_unlock(&one_at_a_time);
        return there ? page : NULL;
    }
    return NULL;
}

const CodePage *kit_own_page(void)
{
    static const CodePage *own;
    static int known;
    if (!__atomic_load_n(&known, __ATOMIC_ACQUIRE)) {
        const CodePage *page = &kit_code_page ? kit_page(kit_code_page) : NULL;
        own = page && page->oem ? page : NULL;
        __atomic_store_n(&known, 1, __ATOMIC_RELEASE);
    }
    return own;
}

int kit_page_read(const CodePage *page, const char *text, int available, uint16_t *wide)
{
    const unsigned char *p = (const unsigned char *)text;
    if (!kit_page_lead(page, *p)) return *wide = page->wide[*p], 1;
    if (available < 2 || !p[1]) return *wide = NO_LETTER, 1;
    return *wide = page->wide[p[0] << 8 | p[1]], 2;
}

int kit_page_write(const CodePage *page, uint16_t wide, char *out)
{
    const uint16_t bytes = page->bytes[wide];
    if (!bytes && wide) return 0;
    if (bytes < 0x100) return out[0] = (char)bytes, 1;
    return out[0] = (char)(bytes >> 8), out[1] = (char)bytes, 2;
}

int kit_letter_size(const char *text, int available)
{
    return available > 1 && !kit_utf8_names(0) && kit_page_lead(kit_own_page(), (unsigned char)*text) && text[1] ? 2 : 1;
}

char *kit_last_slash(const char *text, const char *slashes)
{
    const char *last = NULL;
    for (; *text; text += kit_letter_size(text, 2)) if (strchr(slashes, *text)) last = text;
    return (char *)last;
}
bool kit_ends_in_slash(const char *text)
{
    const char *last = kit_last_slash(text, "\\/");
    return last && !last[1];
}

static locale_t every_letter(void)
{
    static locale_t all;
    locale_t now = __atomic_load_n(&all, __ATOMIC_ACQUIRE);
    if (now) return now;
    now = newlocale(LC_CTYPE_MASK, "en_US.UTF-8", (locale_t)0);
    if (!now) now = newlocale(LC_CTYPE_MASK, "C", (locale_t)0);
    __atomic_store_n(&all, now, __ATOMIC_RELEASE);
    return now;
}
uint16_t kit_upper(uint16_t letter)
{
    const wint_t other = towupper_l(letter, every_letter());
    return other < 0x10000 ? (uint16_t)other : letter;
}
uint16_t kit_lower(uint16_t letter)
{
    const wint_t other = towlower_l(letter, every_letter());
    return other < 0x10000 ? (uint16_t)other : letter;
}
bool kit_letter_is(uint16_t letter, char kind)
{
    locale_t all = every_letter();
    switch (kind) {
    case 'u': return iswupper_l(letter, all);
    case 'l': return iswlower_l(letter, all);
    case 'a': return iswalpha_l(letter, all);
    case 'd': return iswdigit_l(letter, all);
    case 's': return iswspace_l(letter, all);
    default: return iswpunct_l(letter, all);
    }
}

int kit_utf8_names(int change)
{
    static _Thread_local int depth;
    return depth += change;
}

#ifdef __APPLE__
/* A mark that follows its letter, and the parts of Korean syllables. */
static bool joins(uint16_t letter)
{
    return (letter >= 0x300 && letter < 0x370) || letter == 0x3099 || letter == 0x309a || (letter >= 0x1161 && letter < 0x1200);
}
size_t kit_compose(uint16_t *text, size_t count)
{
    size_t made = 0;
    for (size_t i = 0; i < count; ++i) {
        text[made++] = text[i];
        if (made < 2 || !joins(text[made - 1])) continue;
        CFMutableStringRef pair = CFStringCreateMutable(NULL, 0);
        CFStringAppendCharacters(pair, text + made - 2, 2);
        CFStringNormalize(pair, kCFStringNormalizationFormC);
        if (CFStringGetLength(pair) == 1) text[--made - 1] = CFStringGetCharacterAtIndex(pair, 0);
        CFRelease(pair);
    }
    return made;
}
static bool plain(const char *text)
{
    while (*text > 0) ++text;
    return !*text;
}
bool kit_same_name(const char *a, const char *b)
{
    if (plain(a) || plain(b)) return !strcasecmp(a, b);
    CFStringRef left = CFStringCreateWithCString(NULL, a, kCFStringEncodingUTF8), right = CFStringCreateWithCString(NULL, b, kCFStringEncodingUTF8);
    const bool same = left && right && CFStringCompare(left, right, kCFCompareCaseInsensitive | kCFCompareNonliteral) == kCFCompareEqualTo;
    if (left) CFRelease(left);
    if (right) CFRelease(right);
    return same;
}
#else
size_t kit_compose(uint16_t *text, size_t count) { return (void)text, count; }
bool kit_same_name(const char *a, const char *b) { return !strcasecmp(a, b); }
#endif
