/* FormatMessage without its buffer, for the kit's own calls and for 32-bit programs, whose lists are of another kind. */
#ifndef KIT_FORMAT_MESSAGE_H
#define KIT_FORMAT_MESSAGE_H

#include <windows.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct KitInserts {
    void *context;
    uint64_t (*number)(void *context, int index); /* counts from 0 */
    const void *(*text)(uint64_t value);          /* where such a one is, when it is an address */
    int pointer_digits;
} KitInserts;

#ifdef __cplusplus
extern "C" {
#endif
/* The text, to be freed: WCHARs when wide, as the source and the usual inserts are then. NULL: SetLastError is done. */
void *kit_format_message(DWORD flags, const void *source, DWORD id, const KitInserts *inserts, bool wide, size_t *length);
const char *kit_message(DWORD id); /* messages.c: the system's text without its line's end, or NULL */
#ifdef __cplusplus
}
#endif

#endif
