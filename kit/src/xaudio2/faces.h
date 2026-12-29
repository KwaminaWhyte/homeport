/* The objects that programs hold: the tables of each version in front of the engine and its voices. */
#ifndef KIT_XAUDIO2_FACES_H
#define KIT_XAUDIO2_FACES_H

#include "engine.h"

namespace xaudio2 {

Engine *engine_of(IUnknown *object); /* null when it is no engine of the kit's */

/* effects.cpp and reverb.cpp. new_layout: the parameters that CreateFX of 2.8 and later added. */
IUnknown *make_volume_meter(REFCLSID clsid);
IUnknown *make_reverb(REFCLSID clsid);
IUnknown *make_equalizer(REFCLSID clsid);
IUnknown *make_limiter(REFCLSID clsid);
IUnknown *make_echo(REFCLSID clsid);
IUnknown *make_small_reverb(REFCLSID clsid);

} // namespace xaudio2

#endif
