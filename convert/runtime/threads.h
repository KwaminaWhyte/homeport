// What the bridge needs from the program's threads.
#ifndef CONVERT_THREADS_H
#define CONVERT_THREADS_H

#include "bridge.h"
#include "waits.h"

#include <deque>
#include <functional>

// Lets other threads run until ready says so (true) or the time is over (false). ready can be asked from any thread.
// wait says what for, in the report about a program that stopped answering.
bool guest_wait(std::function<bool()> ready, uint32_t milliseconds, const Wait &wait = {});
// Says that this thread waits for something outside the program, such as the network. Then a virtual clock gives it real
// time to answer, and a wait without end is not a mistake. Also works from inside ready.
void guest_waits_outside(bool outside);

// A thread of the bridge's own, that takes turns with the program's and does not keep it from ending.
void guest_helper(std::function<uint32_t()> run);
std::vector<uint32_t> thread_numbers(); // the program's own that run
void guest_thread_begins(); // the program's DLLs hear of the running thread, as of one that Windows made for them. That it ends they always hear

void thread_windows_end(uint32_t thread); // bridge_classes.cpp: Windows takes a thread's windows away with it

// Calls that a thread gets when it waits and lets itself be interrupted. thread_is_called asks for the thread that has the turn.
void thread_call_later(uint32_t thread, uint32_t function, std::vector<uint32_t> arguments, std::function<bool(bool begins)> still = {}); // still says no when the call was taken back
std::function<bool()> thread_is_called();
enum : uint32_t { NAMES_A_THREAD = 0x406d1388 }; // an exception: 0x1000, the name, the thread's number
void thread_named(uint32_t id, const char *name); // for the report about a program that stopped answering
bool thread_calls_run(); // false: there were none

struct ThreadMessage { uint32_t message, wparam, lparam; };
bool on_main_thread();
std::deque<ThreadMessage> &thread_messages(); // PostThreadMessage to a thread without windows

#endif
