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

struct ThreadMessage { uint32_t message, wparam, lparam; };
bool on_main_thread();
std::deque<ThreadMessage> &thread_messages(); // PostThreadMessage to a thread without windows

#endif
