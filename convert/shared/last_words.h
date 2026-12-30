/* Why a program ended, for whoever reads the output: Homeport, or a person with a log. For both machines, 32-bit and 64-bit. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
void kit_tell(const char *format, ...) __attribute__((format(printf, 1, 2))); /* see kit/src/window/kit.h */
void kit_process_says_code(uint32_t code); /* see kit/src/platform/posix/processes.h */
extern void (*kit_before_exit)(void); /* there too */
extern void (*kit_program_missing)(const char *file, bool listens); /* and there */
/* The program writes where nobody reads: a program with a window has no standard handles, and no console. */
void last_words_lost(const void *text, size_t size);
void last_words_lost_wide(const void *text, size_t count);
/* GetProcAddress or LoadLibrary did not find it. Programs ask for much that they do without, so it is told only when one stops. */
void last_words_missing(const char *name);
const char *last_words_not_found(void); /* "", or the last names as part of a sentence */
/* Just before the program ends by its own will. It tells about it unless the code is 0. */
void last_words(int code);
#ifdef __cplusplus
}
#endif
