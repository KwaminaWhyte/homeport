/* Who runs XAudio2's passes, and when. By default a thread of the kit does. In a converted program, whose threads take turns,
 * the bridge gives a thread of that kind, so that a pass can call the program's code. */
#ifndef KIT_XAUDIO2_PUMP_H
#define KIT_XAUDIO2_PUMP_H

#include <stdbool.h>
#include <stdint.h>
#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct KitXAudio2Host {
    void (*start)(void (*loop)(void)); /* runs it, for good, on a thread that may call the program */
    /* Waits until ready(context) or for so many milliseconds. playing: an engine runs, so sound will wake somebody up. */
    void (*wait)(bool (*ready)(void *context), void *context, uint32_t milliseconds, bool playing);
    /* For 32-bit programs, or null: a voice ended, and where an address in a volume meter's levels is. */
    void (*voice_gone)(void *voice);
    void *(*place)(uint32_t address);
} KitXAudio2Host;
void kit_xaudio2_host(const KitXAudio2Host *host);

int kit_xaudio2_version(IUnknown *engine); /* 0 to 9 for 2.0 to 2.9, or -1: its voices' tables depend on it */

/* For tests: no device and no thread, and each call runs one pass. Returns the samples of the mastering voice. */
void kit_xaudio2_offline(bool offline);
uint32_t kit_xaudio2_pass(IUnknown *engine, float *out, uint32_t room);

#ifdef __cplusplus
}
#endif
#endif
