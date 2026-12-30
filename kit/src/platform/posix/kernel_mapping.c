#include "kernel_files.h"

#include <stdlib.h>
#include <sys/mman.h>
#include "system_alloc.h"

typedef struct RRMapping {
    RRObject base;
    int fd;
    uint64_t size;
    bool writable;
} RRMapping;

typedef struct MappedView {
    void *address;
    size_t length;
    struct MappedView *next;
} MappedView;

static MappedView *views;
static pthread_mutex_t views_mutex = PTHREAD_MUTEX_INITIALIZER;

static void mapping_destroy(RRObject *object)
{
    RRMapping *mapping = (RRMapping *)object;
    if (mapping->fd >= 0) close(mapping->fd);
}

HANDLE WINAPI CreateFileMappingA(HANDLE handle, LPSECURITY_ATTRIBUTES security, DWORD protect, DWORD size_high,
                                 DWORD size_low, LPCSTR name)
{
    (void)security;
    (void)name;
    RRFile *file = rr95_file_from(handle);
    if (!file) return NULL;
    struct stat info;
    if (fstat(file->fd, &info)) {
        rr95_set_errno_error(errno);
        return NULL;
    }
    uint64_t size = ((uint64_t)size_high << 32) | size_low;
    if (!size) size = (uint64_t)info.st_size;
    if (!size) {
        SetLastError(ERROR_FILE_INVALID);
        return NULL;
    }
    RRMapping *mapping = rr95_object_new(sizeof *mapping, RR_OBJECT_MAPPING, mapping_destroy);
    if (!mapping) return NULL;
    mapping->fd = dup(file->fd);
    mapping->size = size;
    mapping->writable = (protect & 0xff) == PAGE_READWRITE;
    if (mapping->fd < 0) {
        rr95_object_release(&mapping->base);
        rr95_set_errno_error(errno);
        return NULL;
    }
    return mapping;
}

LPVOID WINAPI MapViewOfFile(HANDLE handle, DWORD access, DWORD offset_high, DWORD offset_low, SIZE_T bytes)
{
    RRMapping *mapping = (RRMapping *)rr95_object_from(handle, RR_OBJECT_MAPPING);
    if (!mapping) {
        SetLastError(ERROR_INVALID_HANDLE);
        return NULL;
    }
    uint64_t offset = ((uint64_t)offset_high << 32) | offset_low;
    if (offset > mapping->size) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    size_t length = bytes ? (size_t)bytes : (size_t)(mapping->size - offset);
    bool write = (access & FILE_MAP_WRITE) && mapping->writable;
    int protection = write ? PROT_READ | PROT_WRITE : PROT_READ;
    int flags = (access & FILE_MAP_COPY) ? MAP_PRIVATE : (write ? MAP_SHARED : MAP_PRIVATE);
    void *address = mmap(NULL, length, protection, flags, mapping->fd, (off_t)offset);
    if (address == MAP_FAILED) {
        rr95_set_errno_error(errno);
        return NULL;
    }
    MappedView *view = malloc(sizeof *view);
    if (!view) {
        munmap(address, length);
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return NULL;
    }
    view->address = address;
    view->length = length;
    pthread_mutex_lock(&views_mutex);
    view->next = views;
    views = view;
    pthread_mutex_unlock(&views_mutex);
    return address;
}

BOOL WINAPI UnmapViewOfFile(LPCVOID address)
{
    pthread_mutex_lock(&views_mutex);
    for (MappedView **link = &views; *link; link = &(*link)->next) {
        if ((*link)->address == address) {
            MappedView *view = *link;
            *link = view->next;
            pthread_mutex_unlock(&views_mutex);
            munmap(view->address, view->length);
            free(view);
            return TRUE;
        }
    }
    pthread_mutex_unlock(&views_mutex);
    SetLastError(ERROR_INVALID_ADDRESS);
    return FALSE;
}
