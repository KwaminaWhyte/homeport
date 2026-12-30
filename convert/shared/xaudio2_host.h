// XAudio2's passes in a converted program, 32-bit or 64-bit: on a thread that takes turns with the program's own, because they
// call its functions. Include it after threads.h or threads64.h.
#ifndef CONVERT_XAUDIO2_HOST_H
#define CONVERT_XAUDIO2_HOST_H

#include "../../kit/src/window/clock.h"
#include "../../kit/src/xaudio2/pump.h"

static void start_passes(void (*loop)(void))
{
    guest_helper([loop]() -> uint32_t { return loop(), 0; });
}
static void wait_for_pass(bool (*ready)(void *), void *context, uint32_t milliseconds, bool playing)
{
    guest_wait([=] {
        guest_waits_outside(playing && !kit_clock_is_virtual()); // the sound device is what moves it on
        return ready(context);
    }, milliseconds, {"sound to play"});
}

#endif
