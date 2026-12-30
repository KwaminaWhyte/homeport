/* Pipes, for the bridges: there a program's threads take turns, so waiting is theirs, and these calls move what can be moved at once. */
#ifndef KIT_PIPES_H
#define KIT_PIPES_H

#include <windows.h>
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif

int rr95_file_descriptor(HANDLE handle);       /* -1 when it is no file */
HANDLE rr95_descriptor_handle(int descriptor); /* a handle with a descriptor of its own for the same file, or INVALID_HANDLE_VALUE */
bool rr95_descriptor_is_pipe(int fd);
int rr95_pipe_descriptor(HANDLE handle); /* -1 when it is no pipe */
/* Whether a call would not wait. The other end being gone counts too: then the call says so. */
bool rr95_pipe_ready(int fd, bool to_write);
/* What is there, up to `size`; it waits only when nothing is. False with a last error, ERROR_BROKEN_PIPE when nothing comes any more. */
bool rr95_pipe_read(int fd, void *out, DWORD size, DWORD *moved);
/* What there is room for: *moved can be less than `size`. */
bool rr95_pipe_write(int fd, const void *from, DWORD size, DWORD *moved);
bool rr95_pipe_peek(int fd, void *out, DWORD size, DWORD *copied, DWORD *there, DWORD *left);

#ifdef __cplusplus
}
#endif
#endif
