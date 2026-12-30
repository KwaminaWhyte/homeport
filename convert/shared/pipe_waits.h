// Pipes in a converted program, whose threads take turns: one that waits for the other end lets the others run. Include the threads.h or
// threads64.h of the program's size first.
#ifndef CONVERT_PIPE_WAITS_H
#define CONVERT_PIPE_WAITS_H

#include "../../kit/src/platform/posix/pipes.h"
#include "../../kit/src/platform/posix/processes.h"
#include "../../kit/src/window/quiet.h"

namespace pipes {

inline void wait(int fd, bool to_write)
{
    if (rr95_pipe_ready(fd, to_write)) return;
    guest_waits_outside(true);
    const bool orders = !to_write && fd == kit_process_standard(0); // from the program that started this one: it may take its time
    guest_wait([=] {
        if (orders) kit_quiet_alive();
        return rr95_pipe_ready(fd, to_write);
    }, INFINITE, {to_write ? "room in a pipe" : "something from a pipe"});
    guest_waits_outside(false);
}
// ReadFile and WriteFile. False with a last error.
inline bool read(int fd, void *out, DWORD size, DWORD *moved)
{
    if (size) wait(fd, false);
    return rr95_pipe_read(fd, out, size, moved);
}
inline bool write(int fd, const void *from, DWORD size, DWORD *moved)
{
    *moved = 0;
    while (*moved < size) {
        DWORD part = 0;
        wait(fd, true);
        const bool good = rr95_pipe_write(fd, static_cast<const char *>(from) + *moved, size - *moved, &part);
        *moved += part;
        if (!good) return false;
    }
    return true;
}

} // namespace pipes

#endif
