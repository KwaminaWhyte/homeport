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
std::vector<uint32_t> thread_numbers(); // the program's own that run
void guest_thread_begins(); // the program's DLLs hear of the running thread, as of one that Windows made for them. That it ends they always hear
void thread_windows_end(uint32_t thread); // bridge64_user.cpp: Windows takes a thread's windows away with it
// When a runtime of the Mac's own is in the process: each thread of the program has one of the Mac's (own_threads.h). A bridge goes out
// before it calls that runtime and comes back after it. guest_callback64 lets in who is outside.
void guest_come_back64();
// Around a call that stops other threads, wherever they are, and around the one that lets them go on. Between the two the running
// thread keeps its turn as long as it does not wait, and when it does, no stopped thread gets it.
void guest_hold_turns64(bool held, const std::function<void()> &change);
void guest_each_stack64(void (*found)(void *from, void *to)); // where the program may keep references, for a garbage collector
void guest_asked64(unsigned times, unsigned nanoseconds_each); // the program asks what time it is, or gives its turn away

// Calls that a thread gets when it waits and lets itself be interrupted. thread_is_called asks for the thread that has the turn.
void thread_call_later(uint32_t thread, uint64_t function, std::vector<uint64_t> arguments, std::function<bool(bool begins)> still = {}); // still says no when the call was taken back
std::function<bool()> thread_is_called();
enum : uint32_t { NAMES_A_THREAD = 0x406d1388 }; // an exception: 0x1000, the name, the thread's number
void thread_named(uint32_t id, const char *name); // for the report about a program that stopped answering
bool thread_calls_run(); // false: there were none

struct ThreadMessage { uint32_t message, wparam, lparam; };

#endif
