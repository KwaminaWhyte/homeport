// What each of the program's threads waits for, kept where another thread may read it at any time: see kit/src/window/quiet.h.
#ifndef CONVERT_WAITS_H
#define CONVERT_WAITS_H

#include <atomic>
#include <cstdint>

// One thread's place in the list. Written by the program's threads, read by the kit's. Each part is whole by itself; a
// report that catches two parts from different moments is a little wrong, and nothing worse.
struct WaitPlace {
    std::atomic<uint32_t> id{0}, limit{0}, from{0};
    std::atomic<uint64_t> number{0}, owner{0};
    std::atomic<const char *> what{nullptr}; // none: it does not wait
    std::atomic<uint64_t> since{0};
    std::atomic<bool> suspended{false}, helper{false};
    std::atomic<const char *> name{nullptr}; // what the program calls the thread; never freed
};

// What a thread is about to wait for: text that is never freed, with "%x" or "%u" where the numbers go,
// which may have 64 bits. With an object, the
// text is found only when the thread really has to wait.
struct Wait {
    const char *what = nullptr;
    uint64_t number = 0, owner = 0;
    void *object = nullptr;
};

WaitPlace *wait_place_for(uint32_t id, bool helper); // null when the list is full
void wait_place_done(WaitPlace *place);
void wait_place_named(WaitPlace *place, const char *name);
void wait_begins(WaitPlace *place, const Wait &wait, uint32_t milliseconds, uint32_t from);
void wait_ends(WaitPlace *place);
void wait_running(WaitPlace *place); // the thread that has the turn

#endif
