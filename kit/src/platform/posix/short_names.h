#ifndef RR95_SHORT_NAMES_H
#define RR95_SHORT_NAMES_H

#include <stdbool.h>
#include <stddef.h>

/* An entry of a folder of the Mac, both ways. False: it has no other name, or there is none like that. */
bool rr95_short_name(const char *folder, const char *name, char *out, size_t size);
bool rr95_long_name(const char *folder, const char *name, char *out, size_t size);
bool rr95_entry_exists(const char *path); /* paths.c */

#endif
