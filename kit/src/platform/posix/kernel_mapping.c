#include "kernel_files.h"

#include <stdlib.h>
#include <sys/mman.h>
#include "system_alloc.h"

/* A file as memory, or memory without a file that a program shares with itself by name. Other programs see nothing of it:
 * a converted game is alone. */
typedef struct RRMapping {
    RRObject base;
    int fd;
    uint64_t size;
    bool writable;
    bool memory; /* made without a file */
    bool named;
} RRMapping;

typedef struct MappedView {
    void *address;
    size_t length;
    bool placed; /* its place belongs to somebody, who gets it back empty */
    RRMapping *mapping; /* a view keeps what it shows, and its name, after the handle is closed */
    struct MappedView *next;
} MappedView;

enum { WINDOWS_PAGE = 0x1000, GRAIN = 0x10000, NO_SUCH_ALIGNMENT = 1132 /* ERROR_MAPPED_ALIGNMENT */ };

static MappedView *views;
static pthread_mutex_t views_mutex = PTHREAD_MUTEX_INITIALIZER;

static void mapping_destroy(RRObject *object)
{
    RRMapping *mapping = (RRMapping *)object;
    if (mapping->named) rr95_forget_named(object);
    if (mapping->fd >= 0) close(mapping->fd);
}

/* Memory that several views can show. Its name is gone at once, so nothing is left behind when the game ends. */
static int shared_memory(uint64_t size)
{
    static int count;
    char name[32];
    snprintf(name, sizeof name, "/kit.%d.%d", (int)getpid(), __atomic_add_fetch(&count, 1, __ATOMIC_SEQ_CST));
    int fd = shm_open(name, O_RDWR | O_CREAT | O_EXCL, 0600);
    if (fd < 0) return -1;
    shm_unlink(name);
    if (!ftruncate(fd, (off_t)size)) return fd;
    int error = errno;
    close(fd);
    errno = error;
    return -1;
}

HANDLE WINAPI CreateFileMappingA(HANDLE handle, LPSECURITY_ATTRIBUTES security, DWORD protect, DWORD size_high,
                                 DWORD size_low, LPCSTR name)
{
    (void)security;
    const bool memory = handle == INVALID_HANDLE_VALUE, named = name && *name;
    const DWORD kind = protect & 0xff;
    const bool writable = kind == PAGE_READWRITE || kind == PAGE_EXECUTE_READWRITE;
    uint64_t size = ((uint64_t)size_high << 32) | size_low;
    RRFile *file = memory ? NULL : rr95_file_from(handle);
    if (!memory && !file) return NULL;
    if ((memory && !size) || size > INT64_MAX) return SetLastError(ERROR_INVALID_PARAMETER), NULL;
    if (named) {
        bool stop;
        RRObject *existing = rr95_open_named(name, RR_OBJECT_MAPPING, &stop);
        if (stop) return existing;
    }
    if (file) {
        struct stat info;
        if (fstat(file->fd, &info)) return rr95_set_errno_error(errno), NULL;
        if (writable && (fcntl(file->fd, F_GETFL) & O_ACCMODE) != O_RDWR) return SetLastError(ERROR_ACCESS_DENIED), NULL;
        if (!size) size = (uint64_t)info.st_size;
        if (!size) return SetLastError(ERROR_FILE_INVALID), NULL;
        if (size > (uint64_t)info.st_size) { /* the file grows to what was asked for */
            if (!writable) return SetLastError(ERROR_NOT_ENOUGH_MEMORY), NULL;
            if (ftruncate(file->fd, (off_t)size)) return rr95_set_errno_error(errno), NULL;
        }
    }
    int fd = memory ? shared_memory(size) : dup(file->fd);
    if (fd < 0) return rr95_set_errno_error(errno), NULL;
    RRMapping *mapping = rr95_object_new(sizeof *mapping, RR_OBJECT_MAPPING, mapping_destroy);
    if (!mapping) return close(fd), NULL;
    mapping->fd = fd;
    mapping->size = size;
    mapping->writable = writable;
    mapping->memory = memory;
    mapping->named = named;
    if (named) rr95_remember_named(name, &mapping->base);
    SetLastError(ERROR_SUCCESS); /* a program asks whether it was there already */
    return mapping;
}

HANDLE WINAPI OpenFileMappingA(DWORD access, BOOL inherit, LPCSTR name)
{
    (void)access, (void)inherit;
    if (!name) return SetLastError(ERROR_INVALID_PARAMETER), NULL;
    const DWORD before = GetLastError();
    bool stop;
    RRObject *existing = rr95_open_named(name, RR_OBJECT_MAPPING, &stop);
    if (existing) SetLastError(before);
    else if (!stop) SetLastError(ERROR_FILE_NOT_FOUND);
    return existing;
}

/* How long a view would be, or 0 with the reason as the last error. */
SIZE_T rr95_view_length(HANDLE handle, DWORD access, uint64_t offset, SIZE_T bytes)
{
    RRMapping *mapping = (RRMapping *)rr95_object_from(handle, RR_OBJECT_MAPPING);
    if (!mapping) return SetLastError(ERROR_INVALID_HANDLE), 0;
    if (offset % GRAIN) return SetLastError(NO_SUCH_ALIGNMENT), 0;
    if (offset >= mapping->size) return SetLastError(ERROR_INVALID_PARAMETER), 0;
    const uint64_t left = mapping->size - offset;
    if ((access & FILE_MAP_WRITE && !mapping->writable) || bytes > ((left + WINDOWS_PAGE - 1) & ~(uint64_t)(WINDOWS_PAGE - 1)))
        return SetLastError(ERROR_ACCESS_DENIED), 0;
    if (!bytes && left > SIZE_MAX) return SetLastError(ERROR_NOT_ENOUGH_MEMORY), 0;
    return bytes ? bytes : (SIZE_T)left;
}

/* The Mac makes no private copy of shared memory, so that is one of its own. */
static void *copy_of_memory(RRMapping *mapping, uint64_t offset, size_t length, void *place, int fixed)
{
    void *from = mmap(NULL, length, PROT_READ, MAP_SHARED, mapping->fd, (off_t)offset);
    if (from == MAP_FAILED) return MAP_FAILED;
    void *address = mmap(place, length, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | fixed, -1, 0);
    if (address != MAP_FAILED) memcpy(address, from, length);
    munmap(from, length);
    return address;
}

LPVOID rr95_view_at(HANDLE handle, DWORD access, uint64_t offset, SIZE_T bytes, void *place)
{
    const size_t length = rr95_view_length(handle, access, offset, bytes);
    if (!length) return NULL;
    RRMapping *mapping = (RRMapping *)handle;
    const bool write = access & FILE_MAP_WRITE, copy = access & FILE_MAP_COPY && !write; /* FILE_MAP_ALL_ACCESS has both */
    const int fixed = place ? MAP_FIXED : 0;
    MappedView *view = malloc(sizeof *view);
    if (!view) return SetLastError(ERROR_NOT_ENOUGH_MEMORY), NULL;
    void *address;
    if (copy && mapping->memory) address = copy_of_memory(mapping, offset, length, place, fixed);
    else address = mmap(place, length, write || copy ? PROT_READ | PROT_WRITE : PROT_READ,
                        (copy || !(mapping->writable || mapping->memory) ? MAP_PRIVATE : MAP_SHARED) | fixed, mapping->fd, (off_t)offset);
    if (address == MAP_FAILED) {
        rr95_set_errno_error(errno);
        free(view);
        return NULL;
    }
    rr95_object_retain(&mapping->base);
    pthread_mutex_lock(&views_mutex);
    *view = (MappedView){address, length, place != NULL, mapping, views};
    views = view;
    pthread_mutex_unlock(&views_mutex);
    return address;
}

LPVOID WINAPI MapViewOfFile(HANDLE handle, DWORD access, DWORD offset_high, DWORD offset_low, SIZE_T bytes)
{
    return rr95_view_at(handle, access, ((uint64_t)offset_high << 32) | offset_low, bytes, NULL);
}

BOOL WINAPI UnmapViewOfFile(LPCVOID address)
{
    pthread_mutex_lock(&views_mutex);
    MappedView **link = &views;
    while (*link && (*link)->address != address) link = &(*link)->next;
    MappedView *view = *link;
    if (view) *link = view->next;
    pthread_mutex_unlock(&views_mutex);
    if (!view) return SetLastError(ERROR_INVALID_ADDRESS), FALSE;
    if (view->placed) mmap(view->address, view->length, PROT_NONE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE | MAP_FIXED, -1, 0);
    else munmap(view->address, view->length);
    rr95_object_release(&view->mapping->base);
    free(view);
    return TRUE;
}
