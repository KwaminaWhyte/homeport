#include "waits.h"

#include "../kit/src/window/quiet.h"

#include <cstdio>

enum { PLACES = 128, NO_LIMIT = 0xffffffff };
static WaitPlace places[PLACES];
static std::atomic<const WaitPlace *> running{nullptr};
static std::atomic<uint32_t> without; // threads that found no place

WaitPlace *wait_place_for(uint32_t id, bool helper)
{
    for (WaitPlace &place : places) {
        if (place.id) continue;
        place.what = nullptr, place.suspended = false, place.helper = helper;
        place.id = id;
        return &place;
    }
    ++without;
    return nullptr;
}
void wait_place_done(WaitPlace *place)
{
    if (place) place->id = 0;
    else --without;
}
void wait_begins(WaitPlace *place, const Wait &wait, uint32_t milliseconds, uint32_t from)
{
    if (!place) return;
    place->number.store(wait.number, std::memory_order_relaxed);
    place->owner.store(wait.owner, std::memory_order_relaxed);
    place->limit.store(milliseconds, std::memory_order_relaxed);
    place->from.store(from, std::memory_order_relaxed);
    place->since.store(kit_quiet_now(), std::memory_order_relaxed);
    place->what.store(wait.what, std::memory_order_release);
}
void wait_ends(WaitPlace *place) { if (place) place->what.store(nullptr, std::memory_order_relaxed); }
void wait_running(WaitPlace *place) { running.store(place, std::memory_order_relaxed); }

static void tell(void (*line)(const char *text))
{
    const uint64_t now = kit_quiet_now();
    for (const WaitPlace &place : places) {
        const uint32_t id = place.id, limit = place.limit, from = place.from;
        if (!id) continue;
        char text[400], what[160], most[48] = "", caller[48] = "";
        const char *words = place.what.load(std::memory_order_acquire), *kind = place.helper ? "the kit's own thread" : "thread";
        if (place.suspended) std::snprintf(text, sizeof text, "  %s 0x%x is held until the game lets it go on", kind, id);
        else if (words) {
            std::snprintf(what, sizeof what, words, place.number.load(), place.owner.load());
            if (limit != NO_LIMIT) std::snprintf(most, sizeof most, ", at most %u ms", limit);
            if (from) std::snprintf(caller, sizeof caller, ", asked for at 0x%x", from);
            const uint64_t since = place.since;
            std::snprintf(text, sizeof text, "  %s 0x%x waits for %s%s (for %.1f seconds so far%s)", kind, id, what, most, now > since ? static_cast<double>(now - since) / 1000 : 0, caller);
        } else if (&place == running.load()) std::snprintf(text, sizeof text, "  %s 0x%x has the turn: it is what the main thread is in", kind, id);
        else std::snprintf(text, sizeof text, "  %s 0x%x could go on, and waits for its turn", kind, id);
        line(text);
    }
    if (const uint32_t more = without) {
        char text[64];
        std::snprintf(text, sizeof text, "  and %u more", more);
        line(text);
    }
}
static const bool told_the_kit = (kit_quiet_threads = tell, true);
