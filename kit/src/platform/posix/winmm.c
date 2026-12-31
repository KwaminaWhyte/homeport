#include "internal.h"

#include <digitalv.h>
#include <errno.h>
#include <fcntl.h>
#include <mmsystem.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "system_alloc.h"

DWORD WINAPI timeGetTime(void)
{
    return GetTickCount();
}

MMRESULT WINAPI timeGetSystemTime(LPMMTIME time, UINT size)
{
    if (!time || size < sizeof *time) return TIMERR_STRUCT;
    time->wType = TIME_MS;
    time->u.ms = timeGetTime();
    return TIMERR_NOERROR;
}

MMRESULT WINAPI timeGetDevCaps(LPTIMECAPS caps, UINT size)
{
    if (!caps || size < sizeof *caps) return TIMERR_STRUCT;
    caps->wPeriodMin = 1;
    caps->wPeriodMax = 1000000;
    return TIMERR_NOERROR;
}

MMRESULT WINAPI timeBeginPeriod(UINT period)
{
    return period ? TIMERR_NOERROR : TIMERR_NOCANDO;
}

MMRESULT WINAPI timeEndPeriod(UINT period)
{
    return period ? TIMERR_NOERROR : TIMERR_NOCANDO;
}

typedef struct Timer {
    UINT id;
    UINT delay;
    UINT flags;
    LPTIMECALLBACK callback;
    DWORD_PTR user;
    pthread_t thread;
    bool stopping;
    bool finished;
    struct Timer *next;
} Timer;

static pthread_mutex_t timers_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t timers_cond = PTHREAD_COND_INITIALIZER;
static Timer *timers;
static UINT next_timer = 1;
static __thread Timer *running_timer;

static void *timer_main(void *parameter)
{
    Timer *timer = parameter;
    running_timer = timer;
    uint64_t next = rr95_monotonic_ns() + (uint64_t)timer->delay * 1000000u;
    for (;;) {
        pthread_mutex_lock(&timers_mutex);
        while (!timer->stopping) {
            uint64_t now = rr95_monotonic_ns();
            if (now >= next) break;
            struct timespec until;
            clock_gettime(CLOCK_REALTIME, &until);
            uint64_t wait = next - now;
            until.tv_sec += (time_t)(wait / 1000000000u);
            until.tv_nsec += (long)(wait % 1000000000u);
            if (until.tv_nsec >= 1000000000L) {
                until.tv_nsec -= 1000000000L;
                ++until.tv_sec;
            }
            pthread_cond_timedwait(&timers_cond, &timers_mutex, &until);
        }
        bool stop = timer->stopping;
        pthread_mutex_unlock(&timers_mutex);
        if (stop) break;
        if (timer->flags & TIME_CALLBACK_EVENT_SET) {
            SetEvent((HANDLE)timer->callback);
        } else if (timer->flags & TIME_CALLBACK_EVENT_PULSE) {
            PulseEvent((HANDLE)timer->callback);
        } else {
            timer->callback(timer->id, 0, timer->user, 0, 0);
        }
        if (!(timer->flags & TIME_PERIODIC)) break;
        next += (uint64_t)(timer->delay ? timer->delay : 1) * 1000000u;
        uint64_t now = rr95_monotonic_ns();
        if (next + 100000000u < now) next = now;
    }
    pthread_mutex_lock(&timers_mutex);
    timer->finished = true;
    pthread_cond_broadcast(&timers_cond);
    pthread_mutex_unlock(&timers_mutex);
    return NULL;
}

MMRESULT WINAPI timeSetEvent(UINT delay, UINT resolution, LPTIMECALLBACK callback, DWORD_PTR user, UINT flags)
{
    (void)resolution;
    if (!callback) return 0;
    Timer *timer = calloc(1, sizeof *timer);
    if (!timer) return 0;
    timer->delay = delay;
    timer->flags = flags;
    timer->callback = callback;
    timer->user = user;
    pthread_mutex_lock(&timers_mutex);
    timer->id = next_timer++;
    if (!next_timer) next_timer = 1;
    timer->next = timers;
    timers = timer;
    pthread_mutex_unlock(&timers_mutex);
    if (pthread_create(&timer->thread, NULL, timer_main, timer)) {
        pthread_mutex_lock(&timers_mutex);
        for (Timer **link = &timers; *link; link = &(*link)->next) {
            if (*link == timer) {
                *link = timer->next;
                break;
            }
        }
        pthread_mutex_unlock(&timers_mutex);
        free(timer);
        return 0;
    }
    return timer->id;
}

MMRESULT WINAPI timeKillEvent(UINT id)
{
    pthread_mutex_lock(&timers_mutex);
    Timer *timer = NULL;
    for (Timer **link = &timers; *link; link = &(*link)->next) {
        if ((*link)->id == id) {
            timer = *link;
            *link = timer->next;
            break;
        }
    }
    if (!timer) {
        pthread_mutex_unlock(&timers_mutex);
        return MMSYSERR_INVALPARAM;
    }
    timer->stopping = true;
    pthread_cond_broadcast(&timers_cond);
    pthread_mutex_unlock(&timers_mutex);
    if (running_timer == timer) {
        pthread_detach(timer->thread);
        return TIMERR_NOERROR;
    }
    pthread_join(timer->thread, NULL);
    free(timer);
    return TIMERR_NOERROR;
}

typedef struct Mmio {
    MMIOINFO info;
    char *buffer;
    bool own_buffer;
    int fd;
    bool memory;
    char *memory_data;
    LONG memory_size;
} Mmio;

static LRESULT CALLBACK dos_io(LPSTR raw, UINT message, LPARAM first, LPARAM second)
{
    MMIOINFO *info = (MMIOINFO *)raw;
    Mmio *file = (Mmio *)info->hmmio;
    switch (message) {
    case MMIOM_OPEN: return 0;
    case MMIOM_READ: {
        if (second < 0) return -1;
        ssize_t got;
        do {
            got = read(file->fd, (void *)first, (size_t)second);
        } while (got < 0 && errno == EINTR);
        if (got < 0) return -1;
        info->lDiskOffset += (LONG)got;
        return (LRESULT)got;
    }
    case MMIOM_WRITE:
    case MMIOM_WRITEFLUSH: {
        ssize_t put = write(file->fd, (const void *)first, (size_t)second);
        if (put < 0) return -1;
        info->lDiskOffset += (LONG)put;
        return (LRESULT)put;
    }
    case MMIOM_SEEK: {
        int whence = second == SEEK_CUR ? SEEK_CUR : second == SEEK_END ? SEEK_END : SEEK_SET;
        off_t position = lseek(file->fd, (off_t)(LONG)first, whence);
        if (position < 0) return -1;
        info->lDiskOffset = (LONG)position;
        return (LRESULT)position;
    }
    case MMIOM_CLOSE:
        if (file->fd >= 0) close(file->fd);
        file->fd = -1;
        return 0;
    default: return -1;
    }
}

static LRESULT CALLBACK memory_io(LPSTR raw, UINT message, LPARAM first, LPARAM second)
{
    MMIOINFO *info = (MMIOINFO *)raw;
    Mmio *file = (Mmio *)info->hmmio;
    switch (message) {
    case MMIOM_OPEN:
    case MMIOM_CLOSE: return 0;
    case MMIOM_READ: {
        LONG available = file->memory_size - info->lDiskOffset;
        LONG count = (LONG)second < available ? (LONG)second : available;
        if (count < 0) count = 0;
        memcpy((void *)first, file->memory_data + info->lDiskOffset, (size_t)count);
        info->lDiskOffset += count;
        return count;
    }
    case MMIOM_WRITE:
    case MMIOM_WRITEFLUSH: {
        if (second < 0 || second > file->memory_size - info->lDiskOffset) return -1; /* it does not grow */
        memcpy(file->memory_data + info->lDiskOffset, (const void *)first, (size_t)second);
        info->lDiskOffset += (LONG)second;
        return second;
    }
    case MMIOM_SEEK: {
        LONG base = second == SEEK_CUR ? info->lDiskOffset : second == SEEK_END ? file->memory_size : 0;
        LONG target = base + (LONG)first;
        if (target < 0 || target > file->memory_size) return -1;
        info->lDiskOffset = target;
        return target;
    }
    default: return -1;
    }
}

static LRESULT call_proc(Mmio *file, UINT message, LPARAM first, LPARAM second)
{
    return file->info.pIOProc((LPSTR)&file->info, message, first, second);
}

static Mmio *mmio_of(HMMIO handle)
{
    return (Mmio *)handle;
}

LRESULT WINAPI mmioSendMessage(HMMIO handle, UINT message, LPARAM first, LPARAM second)
{
    Mmio *file = mmio_of(handle);
    return file ? call_proc(file, message, first, second) : (LRESULT)MMSYSERR_INVALHANDLE;
}

static LONG logical_position(const Mmio *file)
{
    if (!file->info.pchBuffer) return file->info.lDiskOffset;
    return file->info.lBufOffset + (LONG)(file->info.pchNext - file->info.pchBuffer);
}

HMMIO WINAPI mmioOpenA(LPSTR path, LPMMIOINFO info_in, DWORD flags)
{
    Mmio *file = calloc(1, sizeof *file);
    if (!file) {
        if (info_in) info_in->wErrorRet = MMIOERR_OUTOFMEMORY;
        return NULL;
    }
    file->fd = -1;
    if (info_in) file->info = *info_in;
    file->info.hmmio = (HMMIO)file;
    file->info.dwFlags = flags;
    file->info.wErrorRet = 0;
    file->info.lDiskOffset = 0;
    if (info_in && info_in->pIOProc) {
    } else if (info_in && info_in->fccIOProc == FOURCC_MEM) {
        file->memory = true;
        file->memory_data = info_in->pchBuffer;
        file->memory_size = info_in->cchBuffer;
        file->info.pIOProc = memory_io;
        file->info.pchBuffer = NULL;
        file->info.cchBuffer = 0;
    } else {
        char native[4096];
        if (!path || !rr95_native_path(path, native, sizeof native)) {
            if (info_in) info_in->wErrorRet = MMIOERR_FILENOTFOUND;
            free(file);
            return NULL;
        }
        if (flags & MMIO_EXIST) {
            bool present = access(native, F_OK) == 0;
            free(file);
            return present ? (HMMIO)(uintptr_t)1 : NULL;
        }
        int mode = (flags & MMIO_READWRITE) ? O_RDWR : (flags & MMIO_WRITE) ? O_WRONLY : O_RDONLY;
        if (flags & MMIO_CREATE) mode |= O_CREAT | O_TRUNC;
        file->fd = open(native, mode | O_CLOEXEC, 0666);
        if (file->fd < 0) {
            if (info_in) info_in->wErrorRet = errno == ENOENT ? MMIOERR_FILENOTFOUND : MMIOERR_CANNOTOPEN;
            free(file);
            return NULL;
        }
        file->info.pIOProc = dos_io;
        file->info.fccIOProc = FOURCC_DOS;
    }
    if ((flags & MMIO_ALLOCBUF) || (info_in && info_in->cchBuffer && !file->memory)) {
        LONG size = info_in && info_in->cchBuffer ? info_in->cchBuffer : MMIO_DEFAULTBUFFER;
        if (info_in && info_in->pchBuffer && !(flags & MMIO_ALLOCBUF) && !file->memory) {
            file->buffer = info_in->pchBuffer;
        } else {
            file->buffer = malloc((size_t)size);
            file->own_buffer = true;
        }
        if (!file->buffer) {
            if (file->fd >= 0) close(file->fd);
            free(file);
            if (info_in) info_in->wErrorRet = MMIOERR_OUTOFMEMORY;
            return NULL;
        }
        file->info.cchBuffer = size;
        file->info.pchBuffer = file->buffer;
        file->info.pchNext = file->buffer;
        file->info.pchEndRead = file->buffer;
        file->info.pchEndWrite = file->buffer + size;
        file->info.lBufOffset = 0;
    } else if (!file->memory) {
        file->info.pchBuffer = NULL;
        file->info.cchBuffer = 0;
    }
    if (call_proc(file, MMIOM_OPEN, (LPARAM)path, 0)) {
        if (info_in) info_in->wErrorRet = MMIOERR_CANNOTOPEN;
        if (file->own_buffer) free(file->buffer);
        if (file->fd >= 0) close(file->fd);
        free(file);
        return NULL;
    }
    return (HMMIO)file;
}

/* Writes what the program or mmioWrite put in the buffer: all before pchNext. The place in the file stays the same. */
static bool write_buffer(Mmio *file)
{
    MMIOINFO *info = &file->info;
    if (!(info->dwFlags & MMIO_DIRTY)) return true;
    info->dwFlags &= ~(DWORD)MMIO_DIRTY;
    const LONG size = info->pchBuffer ? (LONG)(info->pchNext - info->pchBuffer) : 0, position = info->lBufOffset;
    if (size <= 0) return true;
    info->lBufOffset = position + size;
    info->pchNext = info->pchEndRead = info->pchBuffer;
    if (info->lDiskOffset != position && call_proc(file, MMIOM_SEEK, position, SEEK_SET) < 0) return false;
    return call_proc(file, MMIOM_WRITE, (LPARAM)info->pchBuffer, size) == size;
}

MMRESULT WINAPI mmioClose(HMMIO handle, UINT flags)
{
    (void)flags;
    Mmio *file = mmio_of(handle);
    if (!file || handle == (HMMIO)(uintptr_t)1) return MMSYSERR_INVALHANDLE;
    const bool written = write_buffer(file);
    LRESULT result = call_proc(file, MMIOM_CLOSE, 0, 0);
    if (file->own_buffer) free(file->buffer);
    if (file->fd >= 0) close(file->fd);
    free(file);
    return !written ? MMIOERR_CANNOTWRITE : result ? MMIOERR_CANNOTCLOSE : MMSYSERR_NOERROR;
}

static bool refill(Mmio *file)
{
    if (!write_buffer(file)) return false;
    LONG position = logical_position(file);
    if (file->info.lDiskOffset != position && call_proc(file, MMIOM_SEEK, position, SEEK_SET) < 0) return false;
    LRESULT got = call_proc(file, MMIOM_READ, (LPARAM)file->info.pchBuffer, file->info.cchBuffer);
    if (got < 0) {
        file->info.lBufOffset = position;
        file->info.pchNext = file->info.pchEndRead = file->info.pchBuffer;
        return false;
    }
    file->info.lBufOffset = position;
    file->info.pchNext = file->info.pchBuffer;
    file->info.pchEndRead = file->info.pchBuffer + got;
    return true;
}

LONG WINAPI mmioRead(HMMIO handle, HPSTR buffer, LONG bytes)
{
    Mmio *file = mmio_of(handle);
    if (!file || bytes < 0 || (!buffer && bytes)) return -1;
    if (!file->info.pchBuffer) {
        LRESULT got = call_proc(file, MMIOM_READ, (LPARAM)buffer, bytes);
        return got < 0 ? -1 : (LONG)got;
    }
    if (!write_buffer(file)) return -1;
    LONG done = 0;
    while (done < bytes) {
        LONG available = (LONG)(file->info.pchEndRead - file->info.pchNext);
        if (available <= 0) {
            if (!refill(file)) return done ? done : -1;
            available = (LONG)(file->info.pchEndRead - file->info.pchNext);
            if (available <= 0) break;
        }
        LONG count = bytes - done < available ? bytes - done : available;
        memcpy(buffer + done, file->info.pchNext, (size_t)count);
        file->info.pchNext += count;
        done += count;
    }
    return done;
}

LONG WINAPI mmioWrite(HMMIO handle, const char *buffer, LONG bytes)
{
    Mmio *file = mmio_of(handle);
    if (!file || bytes < 0) return -1;
    if (file->info.pchBuffer) {
        if (!write_buffer(file)) return -1;
        LONG position = logical_position(file);
        if (file->info.lDiskOffset != position) call_proc(file, MMIOM_SEEK, position, SEEK_SET);
        file->info.lBufOffset = position;
        file->info.pchNext = file->info.pchEndRead = file->info.pchBuffer;
    }
    LRESULT put = call_proc(file, MMIOM_WRITE, (LPARAM)buffer, bytes);
    if (put > 0 && file->info.pchBuffer) file->info.lBufOffset += (LONG)put;
    return put < 0 ? -1 : (LONG)put;
}

LONG WINAPI mmioSeek(HMMIO handle, LONG offset, int origin)
{
    Mmio *file = mmio_of(handle);
    if (!file || !write_buffer(file)) return -1;
    LONG current = logical_position(file);
    LONG target;
    if (origin == SEEK_SET) {
        target = offset;
    } else if (origin == SEEK_CUR) {
        target = current + offset;
    } else if (origin == SEEK_END) {
        LRESULT end = call_proc(file, MMIOM_SEEK, 0, SEEK_END);
        if (end < 0) return -1;
        target = (LONG)end - offset;
    } else {
        return -1;
    }
    if (target < 0) return -1;
    if (!file->info.pchBuffer) {
        LRESULT result = call_proc(file, MMIOM_SEEK, target, SEEK_SET);
        return result < 0 ? -1 : (LONG)result;
    }
    LONG start = file->info.lBufOffset;
    LONG end = start + (LONG)(file->info.pchEndRead - file->info.pchBuffer);
    if (target >= start && target <= end) {
        file->info.pchNext = file->info.pchBuffer + (target - start);
        return target;
    }
    if (call_proc(file, MMIOM_SEEK, target, SEEK_SET) < 0) return -1;
    file->info.lBufOffset = target;
    file->info.pchNext = file->info.pchEndRead = file->info.pchBuffer;
    return target;
}

MMRESULT WINAPI mmioGetInfo(HMMIO handle, LPMMIOINFO info, UINT flags)
{
    (void)flags;
    Mmio *file = mmio_of(handle);
    if (!file || !info) return MMSYSERR_INVALHANDLE;
    *info = file->info;
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI mmioSetInfo(HMMIO handle, LPCMMIOINFO info, UINT flags)
{
    (void)flags;
    Mmio *file = mmio_of(handle);
    if (!file || !info) return MMSYSERR_INVALHANDLE;
    if (info->pchBuffer == file->info.pchBuffer && info->pchNext >= file->info.pchBuffer &&
        info->pchNext <= file->info.pchBuffer + file->info.cchBuffer) {
        file->info.pchNext = info->pchNext;
        if (info->pchEndRead >= file->info.pchNext && info->pchEndRead <= file->info.pchBuffer + file->info.cchBuffer) {
            file->info.pchEndRead = info->pchEndRead;
        }
    }
    file->info.dwFlags = (file->info.dwFlags & ~(DWORD)MMIO_DIRTY) | (info->dwFlags & MMIO_DIRTY);
    memcpy(file->info.adwInfo, info->adwInfo, sizeof file->info.adwInfo);
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI mmioSetBuffer(HMMIO handle, LPSTR buffer, LONG bytes, UINT flags)
{
    (void)flags;
    Mmio *file = mmio_of(handle);
    if (!file) return MMSYSERR_INVALHANDLE;
    if (!write_buffer(file)) return MMIOERR_CANNOTWRITE;
    LONG position = logical_position(file);
    if (file->own_buffer) free(file->buffer);
    file->own_buffer = false;
    file->buffer = NULL;
    if (bytes > 0) {
        file->buffer = buffer ? buffer : malloc((size_t)bytes);
        file->own_buffer = !buffer;
        if (!file->buffer) return MMIOERR_OUTOFMEMORY;
    }
    file->info.pchBuffer = file->buffer;
    file->info.cchBuffer = file->buffer ? bytes : 0;
    file->info.lBufOffset = position;
    file->info.pchNext = file->info.pchEndRead = file->buffer;
    file->info.pchEndWrite = file->buffer ? file->buffer + bytes : NULL;
    if (!file->buffer && file->info.lDiskOffset != position) call_proc(file, MMIOM_SEEK, position, SEEK_SET);
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI mmioFlush(HMMIO handle, UINT flags)
{
    (void)flags;
    Mmio *file = mmio_of(handle);
    return !file ? MMSYSERR_INVALHANDLE : write_buffer(file) ? MMSYSERR_NOERROR : MMIOERR_CANNOTWRITE;
}

MMRESULT WINAPI mmioAdvance(HMMIO handle, LPMMIOINFO info, UINT flags)
{
    Mmio *file = mmio_of(handle);
    if (!file || !file->info.pchBuffer) return MMIOERR_UNBUFFERED;
    if (info) mmioSetInfo(handle, info, 0);
    if (flags == MMIO_READ || !(flags & MMIO_WRITE)) {
        if (!refill(file)) {
            if (info) mmioGetInfo(handle, info, 0);
            return MMIOERR_CANNOTREAD;
        }
    } else if (!write_buffer(file)) {
        if (info) mmioGetInfo(handle, info, 0);
        return MMIOERR_CANNOTWRITE;
    }
    if (info) mmioGetInfo(handle, info, 0);
    return MMSYSERR_NOERROR;
}

static bool read_exact(HMMIO handle, void *buffer, LONG bytes)
{
    return mmioRead(handle, buffer, bytes) == bytes;
}

MMRESULT WINAPI mmioDescend(HMMIO handle, LPMMCKINFO chunk, const MMCKINFO *parent, UINT flags)
{
    Mmio *file = mmio_of(handle);
    if (!file || !chunk) return MMSYSERR_INVALPARAM;
    FOURCC wanted_id = chunk->ckid, wanted_type = chunk->fccType;
    LONG limit = parent ? (LONG)(parent->dwDataOffset + parent->cksize) : 0x7fffffff;
    for (;;) {
        LONG start = logical_position(file);
        if (parent && start + 8 > limit) return MMIOERR_CHUNKNOTFOUND;
        DWORD header[2];
        if (!read_exact(handle, header, sizeof header)) return MMIOERR_CHUNKNOTFOUND;
        chunk->ckid = header[0];
        chunk->cksize = header[1];
        chunk->fccType = 0;
        chunk->dwFlags = 0;
        bool container = chunk->ckid == FOURCC_RIFF || chunk->ckid == FOURCC_LIST;
        if (container) {
            if (!read_exact(handle, &chunk->fccType, sizeof chunk->fccType)) return MMIOERR_CHUNKNOTFOUND;
        }
        chunk->dwDataOffset = (DWORD)(start + 8);
        bool match = true;
        if (flags & MMIO_FINDCHUNK) match = chunk->ckid == wanted_id;
        else if (flags & MMIO_FINDRIFF) match = chunk->ckid == FOURCC_RIFF && chunk->fccType == wanted_type;
        else if (flags & MMIO_FINDLIST) match = chunk->ckid == FOURCC_LIST && chunk->fccType == wanted_type;
        if (match) {
            if (container && !(flags & (MMIO_FINDRIFF | MMIO_FINDLIST)) && !(flags & MMIO_FINDCHUNK)) {
            }
            return MMSYSERR_NOERROR;
        }
        uint64_t next = (uint64_t)chunk->dwDataOffset + chunk->cksize + (chunk->cksize & 1);
        if (next > 0x7fffffffu || mmioSeek(handle, (LONG)next, SEEK_SET) < 0) return MMIOERR_CHUNKNOTFOUND;
    }
}

MMRESULT WINAPI mmioAscend(HMMIO handle, LPMMCKINFO chunk, UINT flags)
{
    (void)flags;
    if (!mmio_of(handle) || !chunk) return MMSYSERR_INVALPARAM;
    if (chunk->dwFlags & MMIO_DIRTY) { /* one that mmioCreateChunk began: it ends here, and its size is known now */
        const LONG at = mmioSeek(handle, 0, SEEK_CUR);
        if (at < 0) return MMIOERR_CANNOTSEEK;
        const DWORD size = (DWORD)at - chunk->dwDataOffset;
        if (size & 1 && mmioWrite(handle, "", 1) != 1) return MMIOERR_CANNOTWRITE;
        if (size != chunk->cksize) {
            if (mmioSeek(handle, (LONG)chunk->dwDataOffset - 4, SEEK_SET) < 0) return MMIOERR_CANNOTSEEK;
            if (mmioWrite(handle, (const char *)&size, sizeof size) != sizeof size) return MMIOERR_CANNOTWRITE;
            chunk->cksize = size;
        }
        chunk->dwFlags &= ~(DWORD)MMIO_DIRTY;
    }
    uint64_t end = (uint64_t)chunk->dwDataOffset + chunk->cksize + (chunk->cksize & 1);
    if (end > 0x7fffffffu || mmioSeek(handle, (LONG)end, SEEK_SET) < 0) return MMIOERR_CANNOTSEEK;
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI mmioCreateChunk(HMMIO handle, LPMMCKINFO chunk, UINT flags)
{
    if (!mmio_of(handle) || !chunk) return MMSYSERR_INVALPARAM;
    const bool container = flags & (MMIO_CREATERIFF | MMIO_CREATELIST);
    if (container) chunk->ckid = flags & MMIO_CREATERIFF ? FOURCC_RIFF : FOURCC_LIST;
    const LONG start = mmioSeek(handle, 0, SEEK_CUR);
    if (start < 0) return MMIOERR_CANNOTSEEK;
    const DWORD header[3] = {chunk->ckid, chunk->cksize, chunk->fccType};
    const LONG size = container ? 12 : 8;
    if (mmioWrite(handle, (const char *)header, size) != size) return MMIOERR_CANNOTWRITE;
    chunk->dwDataOffset = (DWORD)start + 8;
    chunk->dwFlags = MMIO_DIRTY;
    return MMSYSERR_NOERROR;
}

FOURCC WINAPI mmioStringToFOURCCA(LPCSTR text, UINT flags)
{
    char code[4] = {' ', ' ', ' ', ' '};
    for (int i = 0; i < 4 && text && text[i]; ++i) {
        code[i] = (flags & MMIO_TOUPPER) && text[i] >= 'a' && text[i] <= 'z' ? (char)(text[i] - 32) : text[i];
    }
    return mmioFOURCC(code[0], code[1], code[2], code[3]);
}

LPMMIOPROC WINAPI mmioInstallIOProcA(FOURCC fcc, LPMMIOPROC proc, DWORD flags)
{
    (void)fcc;
    (void)flags;
    return proc;
}
