/* Pipes without a name. A pair of connected sockets stands for one, as it can also be looked into without taking anything out, which
 * PeekNamedPipe does. A program that this one starts gets its end as a standard handle: see processes.c. Named pipes are refused. */
#include "kernel_files.h"
#include "console.h"
#include "pipes.h"

#include <fcntl.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/socket.h>

BOOL WINAPI CreatePipe(PHANDLE read_end, PHANDLE write_end, LPSECURITY_ATTRIBUTES security, DWORD size)
{
    enum { LEAST = 65536 }; /* Windows makes room for 4096 bytes and more when it is needed; the Mac's own 8192 do not grow */
    (void)security;
    if (!read_end || !write_end) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    *read_end = *write_end = NULL;
    int ends[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, ends)) return rr95_set_errno_error(errno), FALSE;
    const int room = size > LEAST && size < 1u << 20 ? (int)size : LEAST;
    HANDLE handles[2];
    for (int i = 0; i < 2; ++i) {
        setsockopt(ends[i], SOL_SOCKET, SO_SNDBUF, &room, sizeof room);
        setsockopt(ends[i], SOL_SOCKET, SO_RCVBUF, &room, sizeof room);
        handles[i] = rr95_descriptor_handle(ends[i]);
        close(ends[i]);
    }
    if (handles[0] == INVALID_HANDLE_VALUE || handles[1] == INVALID_HANDLE_VALUE) {
        for (int i = 0; i < 2; ++i) if (handles[i] != INVALID_HANDLE_VALUE) CloseHandle(handles[i]);
        return SetLastError(ERROR_TOO_MANY_OPEN_FILES), FALSE;
    }
    *read_end = handles[0], *write_end = handles[1];
    return TRUE;
}

bool rr95_descriptor_is_pipe(int fd)
{
    struct stat info;
    return fd >= 0 && !fstat(fd, &info) && (S_ISSOCK(info.st_mode) || S_ISFIFO(info.st_mode));
}

int rr95_pipe_descriptor(HANDLE handle)
{
    const int fd = kit_is_console(handle) ? -1 : rr95_file_descriptor(handle); /* its screen has to hear of what is written */
    return rr95_descriptor_is_pipe(fd) ? fd : -1;
}

bool rr95_pipe_ready(int fd, bool to_write)
{
    struct pollfd one = {.fd = fd, .events = to_write ? POLLOUT : POLLIN};
    return poll(&one, 1, 0) != 0;
}

bool rr95_pipe_read(int fd, void *out, DWORD size, DWORD *moved)
{
    ssize_t got;
    *moved = 0;
    if (!size) return true;
    do got = read(fd, out, size); while (got < 0 && errno == EINTR);
    if (got > 0) return *moved = (DWORD)got, true;
    if (!got || errno == ECONNRESET) return SetLastError(ERROR_BROKEN_PIPE), false;
    return rr95_set_errno_error(errno), false;
}

/* The Mac waits for room even with MSG_DONTWAIT. Only for this call is the socket one that does not wait: the C library's FILEs, which
 * write to it too, would lose what does not fit. */
static ssize_t send_now(int fd, const char *from, size_t size)
{
    const int how = fcntl(fd, F_GETFL);
    fcntl(fd, F_SETFL, how | O_NONBLOCK);
    const ssize_t put = send(fd, from, size, 0);
    const int error = errno;
    fcntl(fd, F_SETFL, how);
    errno = error;
    return put;
}

bool rr95_pipe_write(int fd, const void *from, DWORD size, DWORD *moved)
{
    *moved = 0;
    while (*moved < size) {
        const char *next = (const char *)from + *moved;
        const DWORD rest = size - *moved;
        ssize_t put = send_now(fd, next, rest);
        if (put < 0 && errno == ENOTSOCK) { /* a pipe of the Mac, which has room for 512 bytes when it has any */
            if (*moved && !rr95_pipe_ready(fd, true)) return true;
            put = write(fd, next, rest < 512 ? rest : 512);
        }
        if (put < 0 && errno == EINTR) continue;
        if (put < 0 && errno == EAGAIN) return true;
        if (put < 0) return errno == EPIPE || errno == ECONNRESET ? SetLastError(ERROR_BROKEN_PIPE) : rr95_set_errno_error(errno), false;
        *moved += (DWORD)put;
    }
    return true;
}

bool rr95_pipe_peek(int fd, void *out, DWORD size, DWORD *copied, DWORD *there, DWORD *left)
{
    int waiting = 0;
    char byte;
    ssize_t got = 0;
    if (!rr95_descriptor_is_pipe(fd)) return SetLastError(ERROR_INVALID_FUNCTION), false;
    ioctl(fd, FIONREAD, &waiting);
    if (!waiting) { /* nothing yet, or nothing more */
        struct pollfd one = {.fd = fd, .events = POLLIN};
        if (poll(&one, 1, 0) > 0 && recv(fd, &byte, 1, MSG_PEEK | MSG_DONTWAIT) <= 0) {
            ioctl(fd, FIONREAD, &waiting); /* it may have come in between */
            if (!waiting) return SetLastError(ERROR_BROKEN_PIPE), false;
        }
    }
    if (out && size && waiting > 0) got = recv(fd, out, size, MSG_PEEK | MSG_DONTWAIT); /* fails for a pipe of the Mac: it only tells how much there is */
    if (copied) *copied = got > 0 ? (DWORD)got : 0;
    if (there) *there = (DWORD)waiting;
    if (left) *left = 0; /* of this message: such a pipe has none */
    return true;
}

BOOL WINAPI PeekNamedPipe(HANDLE handle, LPVOID out, DWORD size, LPDWORD copied, LPDWORD there, LPDWORD left)
{
    RRFile *file = rr95_file_from(handle);
    return file && rr95_pipe_peek(file->fd, out, size, copied, there, left);
}
