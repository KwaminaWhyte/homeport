// Windows' functions, and those of the program's converted DLLs, for managed code. Mono asks for them by library and name, and its
// compiled code calls what it gets the way of the Mac. Here each is a few instructions that name the function and go to
// guest_managed_entry64 (direct64.cpp), which calls it as the program's own code would.
#include "bridge64.h"

#include <libkern/OSCacheControl.h>
#include <pthread.h>
#include <sys/mman.h>

#include <mutex>
#include <thread>

extern "C" void guest_managed_entry64();
uint64_t guest_load64(const std::string &path);                   // bridge64_core.cpp
uint64_t guest_export64(uint64_t library, const char *name);

// A library that Mono asks for: Windows' own or a converted one. 0 when it is neither.
uint64_t guest_managed_library64(const char *name) { return name ? guest_load64(name) : 0; }

void *guest_managed_function64(uint64_t library, const char *name)
{
    enum { WORDS = 8, ROOM = 1 << 20 };
    static std::mutex &one = *new std::mutex; // any of Mono's threads may ask
    static std::unordered_map<uint64_t, void *> &made = *new std::unordered_map<uint64_t, void *>;
    static uint32_t *place, *end;
    const std::lock_guard<std::mutex> lock(one);
    const uint64_t function = guest_export64(library, name);
    if (!function) return nullptr;
    void *&entry = made[function];
    if (entry) return entry;
    if (place == end) {
        void *room = mmap(nullptr, ROOM, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANON | MAP_JIT, -1, 0);
        if (room == MAP_FAILED) return nullptr;
        place = static_cast<uint32_t *>(room), end = place + ROOM / sizeof *place;
    }
    const auto target = reinterpret_cast<uint64_t>(&guest_managed_entry64);
    // A thread may either write such memory or run it. Mono can be writing its own here, and the Mac does not tell: so another thread writes.
    std::thread([&] {
        pthread_jit_write_protect_np(false);
        place[0] = 0x58000090, place[1] = 0x580000b1, place[2] = 0xd61f0220, place[3] = 0xd503201f; // ldr x16, function; ldr x17, target; br x17
        std::memcpy(place + 4, &function, sizeof function), std::memcpy(place + 6, &target, sizeof target);
        pthread_jit_write_protect_np(true);
    }).join();
    sys_icache_invalidate(place, WORDS * sizeof *place);
    entry = place, place += WORDS;
    return entry;
}
