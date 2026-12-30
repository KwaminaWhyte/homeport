/* The program's own 8-bit letters. Windows takes the page from the language that it is set to; here the converted program says its
 * page itself, in kit_code_page. 1252, what Western Europe and America use, has no table here: the calls that know it go on as they
 * are, and kit_own_page() is NULL. This header has plain types, as the Mac's headers and the Windows ones cannot meet in one file. */
#ifndef KIT_CODE_PAGE_H
#define KIT_CODE_PAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct CodePage {
    unsigned number, oem, language; /* language: 0 when several have the page */
    const char *name;               /* as the C library names the language */
    unsigned char leads[4];         /* the first bytes of letters of two: from, to, from, to */
    uint16_t *wide;                 /* of one byte: [byte]; of two: [first << 8 | second]; NO_LETTER where there is none */
    uint16_t *bytes;                /* the other way: 0 where the page lacks the letter */
} CodePage;
enum { NO_LETTER = 0xffff };

const CodePage *kit_page(unsigned number); /* NULL for 1252, and for one that is not known */
const CodePage *kit_own_page(void);
static inline bool kit_page_lead(const CodePage *page, unsigned char byte)
{
    return page && ((byte >= page->leads[0] && byte <= page->leads[1] && page->leads[1]) || (byte >= page->leads[2] && byte <= page->leads[3] && page->leads[3]));
}
/* How many bytes the letter takes; `wide` is NO_LETTER for one that does not exist. */
int kit_page_read(const CodePage *page, const char *text, int available, uint16_t *wide);
int kit_page_write(const CodePage *page, uint16_t wide, char *out); /* 1 or 2, or 0 when the page lacks it */
int kit_letter_size(const char *text, int available);               /* in the program's own page */
/* A second byte may look like a backslash. */
char *kit_last_slash(const char *text, const char *slashes); /* NULL when none of them is in there */
bool kit_ends_in_slash(const char *text);

uint16_t kit_upper(uint16_t letter);
uint16_t kit_lower(uint16_t letter);
bool kit_letter_is(uint16_t letter, char kind); /* u capital, l small, a any letter, d digit, s space, p other sign */

/* File names. The Mac may keep a letter and its mark apart, which Windows does not. */
size_t kit_compose(uint16_t *text, size_t count);
bool kit_same_name(const char *a, const char *b); /* UTF-8, without regard to case or to how marks are kept */

/* While this is above 0 for a thread, the calls that take 8-bit names get UTF-8: the wide calls hand it on to them. */
int kit_utf8_names(int change);

#ifdef __cplusplus
}
#endif
#endif
