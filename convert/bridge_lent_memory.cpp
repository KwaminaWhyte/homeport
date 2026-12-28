// Memory that Direct3D lets the program write to, taken from the program's own 4 GB. What Map or Lock answers is then an
// address the program can use as it is. Memory from anywhere else has to be copied to the program and back each time.
#include "bridge_lent_memory.h"

#include <map>
#include <mutex>
#include <pthread.h>

extern "C" void *(*kit_take_memory)(size_t size); // the kit's kit.h
extern "C" void (*kit_give_memory)(void *memory, size_t size);

// The drawing library gives memory back on threads of its own, so what comes back waits here for the next one who asks. Only
// the program's thread takes new room, because the list of the program's memory is that thread's.
// Never destroyed: the kit's threads may still come here while the program exits.
static std::mutex &mutex = *new std::mutex;
static std::multimap<uint32_t, uint32_t> &free_regions = *new std::multimap<uint32_t, uint32_t>; // size, address
static std::map<uint32_t, uint32_t> &region_sizes = *new std::map<uint32_t, uint32_t>;
static uint32_t lent;

enum : uint32_t { MOST_LENT = 0x18000000, LEFT_FOR_PROGRAM = 0x10000000 };

static void *take(size_t size, bool must)
{
    if (!size || size > 0x3e000000u) return nullptr;
    auto wanted = static_cast<uint32_t>((size + 0xffff) & ~size_t(0xffff));
    std::lock_guard<std::mutex> lock(mutex);
    auto found = free_regions.lower_bound(wanted);
    if (found != free_regions.end() && found->first / 2 <= wanted) {
        uint32_t address = found->second;
        free_regions.erase(found);
        std::memset(&M8(address), 0, region_sizes[address]);
        return &M8(address);
    }
    if (!pthread_main_np()) return nullptr;
    if (!must && (lent + uint64_t(wanted) > MOST_LENT || !guest_has_room(wanted + LEFT_FOR_PROGRAM))) return nullptr;
    uint32_t address = guest_reserve(wanted);
    if (!address) return nullptr;
    guest_commit(address, wanted);
    region_sizes[address] = wanted;
    lent += wanted;
    return &M8(address);
}

void *lent_take(size_t size) { return take(size, true); }
void lent_give(void *memory, size_t)
{
    std::lock_guard<std::mutex> lock(mutex);
    uint32_t address = guest_address(memory);
    free_regions.insert({region_sizes[address], address});
}

// DXVK does without when it has to, so it never gets what the program may still need.
static const bool offered = (kit_take_memory = [](size_t size) { return take(size, false); }, kit_give_memory = lent_give, true);
