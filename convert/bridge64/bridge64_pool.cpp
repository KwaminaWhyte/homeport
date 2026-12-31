// The thread pool, completion ports and calls that end in a routine of the program, for a 64-bit one. What they do stands in
// shared/thread_pool.h and shared/completion_ports.h.
#include "bridge64_net.h"

using Word = uint64_t;
static uint32_t call(Word function, const std::vector<Word> &arguments) { return static_cast<uint32_t>(guest_callback64(function, arguments.data(), static_cast<int>(arguments.size())).whole); }
static HANDLE object(Word number) { return reinterpret_cast<HANDLE>(number); }
static Word number(HANDLE handle) { return reinterpret_cast<Word>(handle); }
static Word word_at(Word address) { return M64(address); }
static void leave_lock(Word lock) { guest_callback64(bridge_address64("LeaveCriticalSection"), &lock, 1); }
static void free_library(Word module) { guest_callback64(bridge_address64("FreeLibrary"), &module, 1); }
static BOOL move_file(Word file, Word data, uint32_t size, bool writes, Word at, DWORD *moved)
{
    auto told = reinterpret_cast<OVERLAPPED *>(at);
    OVERLAPPED place = {};
    place.Offset = told->Offset, place.OffsetHigh = told->OffsetHigh, place.hEvent = object(1); // no port hears of it, see port_tell64
    const uint64_t arguments[] = {file, data, size, reinterpret_cast<Word>(moved), reinterpret_cast<Word>(&place)};
    const BOOL good = guest_callback64(bridge_address64(writes ? "WriteFile" : "ReadFile"), arguments, 5).whole != 0;
    told->Internal = good ? 0 : GetLastError(), told->InternalHigh = *moved;
    return good;
}
#include "thread_pool.h"
#include "completion_ports.h"

void port_tell64(uint64_t handle, uint32_t error, uint32_t bytes, OVERLAPPED *overlapped)
{
    if (!(number(overlapped->hEvent) & 1)) pool::io_told(handle, error, bytes, reinterpret_cast<Word>(overlapped));
}
void port_close64(HANDLE handle) { pool::io_closed(number(handle)), snapshot_goes64(number(handle)); }

#define POOL_CALL(name) {#name, automatic64<&pool::name>, reinterpret_cast<const void *>(&pool::name)},
#define POOL_CALL_AS(name, ...) {name, automatic64<&pool::__VA_ARGS__>, reinterpret_cast<const void *>(&pool::__VA_ARGS__)},
BRIDGE_TABLE64(guest_pool64) {
    POOL_CALLS(POOL_CALL) POOL_CALLS_BY_KIND(POOL_CALL_AS) COMPLETION_CALLS(POOL_CALL) COMPLETION_CALLS_BY_KIND(POOL_CALL_AS) {nullptr, nullptr, nullptr},
};
