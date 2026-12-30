// DirectSound's structures, for bridge_media.cpp and bridge_sound_3d.cpp.
#ifndef CONVERT_BRIDGE_DSOUND_H
#define CONVERT_BRIDGE_DSOUND_H

#include "bridge.h"

#include <dsound.h>

extern "C" void rr_sound_use_memory(void *(*take)(uint32_t bytes), void (*give)(void *memory)); // kit/src/dsound/mixer.h

void bridge_IDirectSoundBuffer_Lock(Cpu *c);
void bridge_IDirectSoundBuffer_Unlock(Cpu *c);

SAME_LAYOUT(WAVEFORMATEX, 18);
SAME_LAYOUT(DSBCAPS, 20);
SAME_LAYOUT(DSCAPS, 96);

template <> struct Argument<LPCDSBUFFERDESC, false> {
    uint32_t value;
    DSBUFFERDESC desc = {};
    LPCDSBUFFERDESC get()
    {
        if (!value) return nullptr;
        desc.dwSize = sizeof desc, desc.dwFlags = M32(value + 4), desc.dwBufferBytes = M32(value + 8);
        desc.lpwfxFormat = M32(value + 16) ? pointer<WAVEFORMATEX>(M32(value + 16)) : nullptr;
        return &desc;
    }
    void done() {}
};

#endif
