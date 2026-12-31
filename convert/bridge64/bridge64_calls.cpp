// Windows calls that go straight from a 64-bit program to the kit, as the kit declares them. calls64.py found out which can.
#include "bridge64_calls.h"

namespace {
SHOWS64(IDirectDrawSurface, Blt) SHOWS64(IDirectDrawSurface, BltFast) SHOWS64(IDirectDrawSurface, Flip)
SHOWS64(IDirectDrawSurface2, Blt) SHOWS64(IDirectDrawSurface2, BltFast) SHOWS64(IDirectDrawSurface2, Flip)
SHOWS64(IDirectDrawSurface3, Blt) SHOWS64(IDirectDrawSurface3, BltFast) SHOWS64(IDirectDrawSurface3, Flip)
SHOWS64(IDirectDrawSurface4, Blt) SHOWS64(IDirectDrawSurface4, BltFast) SHOWS64(IDirectDrawSurface4, Flip)
SHOWS64(IDirectDrawSurface7, Blt) SHOWS64(IDirectDrawSurface7, BltFast) SHOWS64(IDirectDrawSurface7, Flip)
}
#include "interfaces64_direct.inc"
void bridge_objects_capture64(); // bridge64_capture.cpp
void bridge_objects64() { know_interfaces64_direct(), bridge_objects_capture64(); }

BRIDGE_TABLE64(guest_calls64) {
#include "calls64.inc"
    // By number. They make objects, so they have to be where the interfaces are known.
    {"DSOUND#1", automatic64<&DirectSoundCreate>, reinterpret_cast<const void *>(&DirectSoundCreate)},
    {"DSOUND#11", automatic64<&DirectSoundCreate8>, reinterpret_cast<const void *>(&DirectSoundCreate8)},
    {"SHLWAPI#12", automatic64<&SHCreateMemStream>, reinterpret_cast<const void *>(&SHCreateMemStream)},
    {nullptr, nullptr, nullptr},
};
