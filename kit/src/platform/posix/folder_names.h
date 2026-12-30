/* The names in a folder, in the order that NTFS keeps them. */
#ifndef RR95_FOLDER_NAMES_H
#define RR95_FOLDER_NAMES_H

#include <stdbool.h>
#include <stddef.h>

typedef struct RRNames {
    char **all;
    size_t count, next;
} RRNames;

int rr95_wild_match(const char *pattern, const char *name); /* both in UTF-8 */
bool rr95_names_read(RRNames *names, const char *folder); /* false with errno */
const char *rr95_names_next(RRNames *names);              /* NULL at the end */
void rr95_names_free(RRNames *names);

#endif
