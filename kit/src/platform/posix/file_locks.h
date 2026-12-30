#pragma once
#include "internal.h"

#include <sys/stat.h>

typedef struct RRLockable {
    const void *owner; /* the handle's object */
    int fd;
    bool directory;
    dev_t device;
    ino_t inode;
} RRLockable;
bool rr95_lockable_file(HANDLE handle, RRLockable *out); /* or a last error */
void rr95_unlock_file_ranges(const void *owner);
