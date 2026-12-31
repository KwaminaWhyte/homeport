#pragma once
/* What the files about Windows' file calls share: kernel_files.c opens, reads and writes, kernel_file_changes.c deletes, moves and
 * marks, kernel_find.c looks into folders, kernel_folders.c has the places, kernel_mapping.c files as memory. */
#include "internal.h"

#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>

/* Hidden, system and archive have no POSIX bits, so they live in an extended attribute. */
#define STORED_ATTRIBUTES (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_ARCHIVE)
#define ATTRIBUTE_XATTR "user.rr95.attributes"

typedef struct RRFile {
    RRObject base;
    int fd;
    bool directory;
    bool delete_on_close;
    int console; /* 1: what is typed there, 2: its screen; see console.c */
    dev_t device;
    ino_t inode;
    unsigned access;
    DWORD share;
    struct RRFile *next_open;
    char path[4096];
} RRFile;

#define NATIVE_OR_FAIL(path, buffer, failure)                                    \
    char buffer[4096];                                                           \
    if (!(path) || !rr95_native_path(path, buffer, sizeof buffer)) {             \
        SetLastError((path) ? ERROR_PATH_NOT_FOUND : ERROR_INVALID_PARAMETER);   \
        return failure;                                                          \
    }

void rr95_set_path_error(const char *native, int error);
DWORD rr95_attributes_of(const char *native, const struct stat *info);
RRFile *rr95_file_from(HANDLE handle); /* or a last error */
bool rr95_narrow_path(LPCWSTR wide, char *out, size_t size);
