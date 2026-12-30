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
void thread_windows_end(uint32_t thread); // bridge64_user.cpp: Windows takes a thread's windows away with it
void guest_asked64(unsigned times, unsigned nanoseconds_each); // the program asks what time it is, or gives its turn away

// Calls that a thread gets when it waits and lets itself be interrupted. thread_is_called asks for the thread that has the turn.
void thread_call_later(uint32_t thread, uint64_t function, std::vector<uint64_t> arguments);
std::function<bool()> thread_is_called();
enum : uint32_t { NAMES_A_THREAD = 0x406d1388 }; // an exception: 0x1000, the name, the thread's number
void thread_named(uint32_t id, const char *name); // for the report about a program that stopped answering
bool thread_calls_run(); // false: there were none

struct ThreadMessage { uint32_t message, wparam, lparam; };

#endif
