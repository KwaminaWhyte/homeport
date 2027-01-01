// Media Foundation for 64-bit programs. The kit has it all; here its work gets a thread that takes turns with the program's, and
// calls the program's own objects: a stream that it reads a film from, and the callback that gets the pictures.
#include "bridge64_calls.h"
#include "threads64.h"

#include "../../kit/src/mf/host.h"
#include "../../kit/src/window/clock.h"

static uint64_t method_at(const void *object, int slot) { return (*static_cast<const uint64_t *const *>(object))[slot]; }

static uint64_t call_method(void *object, int slot, const uint64_t *a, int count)
{
    const uint64_t method = method_at(object, slot);
    if (guest_module_at64(method) >= 0) {
        uint64_t words[7] = {reinterpret_cast<uint64_t>(object)};
        std::copy_n(a, std::min(count, 6), words + 1);
        return guest_callback64(method, words, count + 1).whole;
    }
    using Method = uint64_t (*)(void *, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
    uint64_t all[6] = {};
    std::copy_n(a, std::min(count, 6), all);
    return reinterpret_cast<Method>(method)(object, all[0], all[1], all[2], all[3], all[4], all[5]);
}
static void start_work(void (*loop)(void)) { guest_helper([loop]() -> uint32_t { return loop(), 0; }); }
static void wait_for_work(bool (*ready)(void)) { guest_wait([=] { return ready(); }, INFINITE, {"films to read"}); }
static const KitMfHost turns = {call_method, [](void *object, const void *iid) { com_seen_iid64(*static_cast<const GUID *>(iid), object); },
    start_work, wait_for_work, [] {}, std::malloc, std::free};
static const bool takes_turns = (kit_mf_use_host(&turns), true);
