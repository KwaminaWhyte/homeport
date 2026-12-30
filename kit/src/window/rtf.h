/* Rich text as plain text, and plain text as rich text. */
#ifndef KIT_RTF_H
#define KIT_RTF_H

#include <stdbool.h>
#include <stddef.h>

char *kit_rtf_text(const char *rtf, size_t length); /* for free; NULL when it is no rich text */
char *kit_text_rtf(const char *text);

/* Whether what has come so far of a stream holds the end of its outer group, or cannot be rich text. Starts as all zeros. */
typedef struct RtfEnd { size_t at; int depth; bool found; } RtfEnd;
bool kit_rtf_ended(RtfEnd *end, const char *rtf, size_t length);

#endif
