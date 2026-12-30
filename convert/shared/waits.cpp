#include "waits.h"

#include "../../kit/src/window/quiet.h"

#include <cstdio>
#include <cstring>
#include <string>

enum { PLACES = 128, NO_LIMIT = 0xffffffff };
static WaitPlace places[PLACES];
static std::atomic<const WaitPlace *> running{nullptr};
static std::atomic<uint32_t> without; // threads that found no place

WaitPlace *wait_place_for(uint32_t id, bool helper)
{
    for (WaitPlace &place : places) {
        if (place.id) continue;
        place.what = nullptr, place.suspended = false, place.helper = helper, place.name = nullptr;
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
void wait_place_named(WaitPlace *place, const char *name)
{
    if (!place || !name || !*name) return;
    if (const char *before = place->name; before && !std::strncmp(before, name, 40)) return;
    place->name = strndup(name, 40); // the one before may be in a report just now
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

static std::string filled(const char *words, const uint64_t *numbers)
{
    std::string out;
    for (; *words; ++words) {
        if (*words != '%') { out += *words; continue; }
        char number[24];
        std::snprintf(number, sizeof number, *++words == 'x' ? "%llx" : "%llu", static_cast<unsigned long long>(*numbers++));
        out += number;
    }
    return out;
}
static void tell(void (*line)(const char *text))
{
    const uint64_t now = kit_quiet_now();
    for (const WaitPlace &place : places) {
        const uint32_t id = place.id, limit = place.limit, from = place.from;
        if (!id) continue;
        char text[460], most[48] = "", caller[48] = "", called[48] = "";
        if (const char *name = place.name) std::snprintf(called, sizeof called, " \"%s\"", name);
        const char *words = place.what.load(std::memory_order_acquire), *kind = place.helper ? "the kit's own thread" : "thread";
        if (place.suspended) std::snprintf(text, sizeof text, "  %s 0x%x%s is held until the game lets it go on", kind, id, called);
        else if (words) {
            const uint64_t numbers[] = {place.number, place.owner};
            if (limit != NO_LIMIT) std::snprintf(most, sizeof most, ", at most %u ms", limit);
            if (from) std::snprintf(caller, sizeof caller, ", asked for at 0x%x", from);
            const uint64_t since = place.since;
            std::snprintf(text, sizeof text, "  %s 0x%x%s waits for %s%s (for %.1f seconds so far%s)", kind, id, called, filled(words, numbers).c_str(), most, now > since ? static_cast<double>(now - since) / 1000 : 0, caller);
        } else if (&place == running.load()) std::snprintf(text, sizeof text, "  %s 0x%x%s has the turn: it is what the main thread is in", kind, id, called);
        else std::snprintf(text, sizeof text, "  %s 0x%x%s could go on, and waits for its turn", kind, id, called);
        line(text);
    }
    if (const uint32_t more = without) {
        char text[64];
        std::snprintf(text, sizeof text, "  and %u more", more);
        line(text);
    }
}
static const bool told_the_kit = (kit_quiet_threads = tell, true);
