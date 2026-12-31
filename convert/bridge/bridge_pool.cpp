// The thread pool, completion ports and calls that end in a routine of the program, for a 32-bit one. What they do stands in
// shared/thread_pool.h and shared/completion_ports.h.
#include "threads.h"
#include "bridge_pool.h"
#include "pipe_waits.h"

using Word = uint32_t;
static uint32_t call(Word function, const std::vector<Word> &arguments) { return guest_callback(function, arguments.data(), static_cast<int>(arguments.size())); }
static HANDLE object(Word number) { return number ? object_of(number) : nullptr; }
static Word number(HANDLE handle) { return number_of(handle); }
static Word word_at(Word address) { return M32(address); }
static uint32_t windows(const char *name, std::initializer_list<uint32_t> arguments) { return guest_callback(bridge_address(name), arguments.begin(), static_cast<int>(arguments.size())); }
static void leave_lock(Word lock) { windows("LeaveCriticalSection", {lock}); }
static void free_library(Word module) { windows("FreeLibrary", {module}); }
static BOOL move_file(Word file, Word data, uint32_t size, bool writes, Word at, DWORD *moved)
{
    HANDLE handle = object(file);
    OVERLAPPED place = {};
    place.Offset = M32(at + 8), place.OffsetHigh = M32(at + 12);
    const int pipe = handle ? rr95_pipe_descriptor(handle) : -1;
    const BOOL good = pipe >= 0 ? (writes ? pipes::write(pipe, pointer(data), size, moved) : pipes::read(pipe, pointer(data), size, moved))
        : writes ? WriteFile(handle, pointer(data), size, moved, &place) : ReadFile(handle, pointer(data), size, moved, &place);
    M32(at) = good ? 0 : GetLastError(), M32(at + 4) = *moved;
    return good;
}
#include "thread_pool.h"
#include "completion_ports.h"
SAME_LAYOUT(pool::Entry, 16);

void file_call_ended(uint32_t file, uint32_t error, uint32_t bytes, uint32_t overlapped)
{
    if (!(M32(overlapped + 16) & 1)) pool::io_told(file, error, bytes, overlapped); // the low bit of its event says that nobody shall hear of it
}
void file_goes(uint32_t file) { pool::io_closed(file), snapshot_goes(file); }

static void bridge_CloseHandle(Cpu *c)
{
    file_goes(argument(c, 0));
    finish(c, static_cast<uint32_t>(CloseHandle(object(argument(c, 0)))), 1);
}

#define POOL_CALL(name) {#name, automatic<&pool::name>},
#define POOL_CALL_AS(name, ...) {name, automatic<&pool::__VA_ARGS__>},
BRIDGE_TABLE(guest_bridge_pool) {
    POOL_CALLS(POOL_CALL) POOL_CALLS_BY_KIND(POOL_CALL_AS) COMPLETION_CALLS(POOL_CALL) COMPLETION_CALLS_BY_KIND(POOL_CALL_AS) OWN(CloseHandle), {nullptr, nullptr},
};
