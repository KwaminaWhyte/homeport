// What the 64-bit bridge needs from the program's threads. The same as threads.h.
#ifndef CONVERT_THREADS64_H
#define CONVERT_THREADS64_H

#include "bridge64.h"
#include "waits.h"

#include <deque>
#include <functional>

bool guest_wait(std::function<bool()> ready, uint32_t milliseconds, const Wait &wait = {});
void guest_waits_outside(bool outside);
void guest_helper(std::function<uint32_t()> run);
void guest_asked64(unsigned times, unsigned nanoseconds_each); // the program asks what time it is, or gives its turn away

struct ThreadMessage { uint32_t message, wparam, lparam; };

#endif
