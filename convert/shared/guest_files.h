/* The files of the converted DLLs, by their contents. Written by left_out.py's file_table into program.c. */
#ifndef CONVERT_GUEST_FILES_H
#define CONVERT_GUEST_FILES_H

#include <stdbool.h>
#include <stdint.h>

typedef struct GuestFile { uint32_t module; const char *sha256; } GuestFile;

#ifdef __cplusplus
extern "C" {
#endif
extern const GuestFile guest_files[]; /* ended by one without a SHA-256 */

/* The program ends because of something at this address. When that is in a converted DLL, Homeport may try it without. */
void guest_stopped_at(uint32_t address);
void guest_stopped_at64(uint64_t address);
void guest_dll_stopped(const char *name);
void guest_start_unknown(uint32_t address, const unsigned char *code); /* of the program itself, as --start counts, and 16 bytes: for Homeport */
void guest_program_missing(const char *file, bool listens); /* a program of the game that was not converted, for Homeport */
#ifdef __cplusplus
}
#endif

#endif
