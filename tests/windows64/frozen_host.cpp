// The runtime beside the program for frozen.cpp. It stops its thread as a garbage collector does: at once, wherever that is.
#include "threads64.h"

#include <mach/mach.h>
#include <pthread.h>

static uint64_t function;
static mach_port_t caller;

static void *calls(void *)
{
    for (;;) guest_callback64(function, nullptr, 0);
}
static void begin(Cpu64 *c, uint64_t)
{
    function = c->rcx;
    pthread_t thread;
    if (pthread_create(&thread, nullptr, calls, nullptr)) std::abort();
    caller = pthread_mach_thread_np(thread);
    finish64(c, 0);
}
static void stop(Cpu64 *c, uint64_t)
{
    guest_hold_turns64(true, [] { if (thread_suspend(caller)) std::abort(); });
    finish64(c, 0);
}
static void go_on(Cpu64 *c, uint64_t)
{
    guest_hold_turns64(false, [] { if (thread_resume(caller)) std::abort(); });
    finish64(c, 0);
}

// The kit asks for this when its own calls are there and before the program starts. That there is a name gives each thread one of the Mac's.
extern "C" const char *kit_mono_icall_name(int)
{
    guest_know64(0x7ff500000000, begin, "begin");
    guest_know64(0x7ff500000010, stop, "stop");
    guest_know64(0x7ff500000020, go_on, "go_on");
    return "a test";
}
