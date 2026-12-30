// DirectSound's sounds at places in a room, the one who hears them, and events at places in a sound.
#include "bridge_dsound.h"

#include <dsound8.h>
#include <vector>

COM_INTERFACE(IDirectSoundBuffer8)
COM_INTERFACE(IDirectSound3DBuffer)
COM_INTERFACE(IDirectSound3DListener)
COM_INTERFACE(IDirectSoundNotify)
SAME_LAYOUT(D3DVECTOR, 12);
SAME_LAYOUT(DS3DBUFFER, 64);
SAME_LAYOUT(DS3DLISTENER, 64);

#define UNKNOWN(I) {#I "::QueryInterface", com_query}, METHOD(I, AddRef), {#I "::Release", com_release}

static void bridge_IDirectSoundBuffer8_SetFX(Cpu *c) // the kit has no effects: it only takes "none"
{
    auto *buffer = static_cast<IDirectSoundBuffer8 *>(com_object(argument(c, 0)));
    finish(c, static_cast<uint32_t>(buffer->SetFX(argument(c, 1), nullptr, nullptr)), 4);
}
static void bridge_IDirectSoundBuffer8_GetObjectInPath(Cpu *c)
{
    if (argument(c, 4)) M32(argument(c, 4)) = 0;
    finish(c, static_cast<uint32_t>(DSERR_OBJECTNOTFOUND), 5);
}

static void bridge_IDirectSoundNotify_SetNotificationPositions(Cpu *c)
{
    const uint32_t count = argument(c, 1), list = argument(c, 2);
    if (count > 100000 || (count && !list)) return finish(c, static_cast<uint32_t>(DSERR_INVALIDPARAM), 3); // DSBNOTIFICATIONS_MAX
    std::vector<DSBPOSITIONNOTIFY> places(count);
    for (uint32_t i = 0; i < count; ++i) places[i] = {M32(list + 8 * i), take<HANDLE>(M32(list + 8 * i + 4))};
    finish(c, static_cast<uint32_t>(static_cast<IDirectSoundNotify *>(com_object(argument(c, 0)))->SetNotificationPositions(count, places.data())), 3);
}

// The methods of each interface must be here in their order: this is what its table is made from.
BRIDGE_TABLE(guest_bridge_sound_3d) {
    UNKNOWN(IDirectSoundBuffer8), METHOD(IDirectSoundBuffer8, GetCaps), METHOD(IDirectSoundBuffer8, GetCurrentPosition), METHOD(IDirectSoundBuffer8, GetFormat), METHOD(IDirectSoundBuffer8, GetVolume),
    METHOD(IDirectSoundBuffer8, GetPan), METHOD(IDirectSoundBuffer8, GetFrequency), METHOD(IDirectSoundBuffer8, GetStatus), METHOD(IDirectSoundBuffer8, Initialize),
    {"IDirectSoundBuffer8::Lock", bridge_IDirectSoundBuffer_Lock}, METHOD(IDirectSoundBuffer8, Play), METHOD(IDirectSoundBuffer8, SetCurrentPosition), METHOD(IDirectSoundBuffer8, SetFormat),
    METHOD(IDirectSoundBuffer8, SetVolume), METHOD(IDirectSoundBuffer8, SetPan), METHOD(IDirectSoundBuffer8, SetFrequency), METHOD(IDirectSoundBuffer8, Stop),
    {"IDirectSoundBuffer8::Unlock", bridge_IDirectSoundBuffer_Unlock}, METHOD(IDirectSoundBuffer8, Restore), OWN_METHOD(IDirectSoundBuffer8, SetFX), METHOD(IDirectSoundBuffer8, AcquireResources),
    OWN_METHOD(IDirectSoundBuffer8, GetObjectInPath),
    UNKNOWN(IDirectSound3DBuffer), METHOD(IDirectSound3DBuffer, GetAllParameters), METHOD(IDirectSound3DBuffer, GetConeAngles), METHOD(IDirectSound3DBuffer, GetConeOrientation),
    METHOD(IDirectSound3DBuffer, GetConeOutsideVolume), METHOD(IDirectSound3DBuffer, GetMaxDistance), METHOD(IDirectSound3DBuffer, GetMinDistance), METHOD(IDirectSound3DBuffer, GetMode),
    METHOD(IDirectSound3DBuffer, GetPosition), METHOD(IDirectSound3DBuffer, GetVelocity), METHOD(IDirectSound3DBuffer, SetAllParameters), METHOD(IDirectSound3DBuffer, SetConeAngles),
    METHOD(IDirectSound3DBuffer, SetConeOrientation), METHOD(IDirectSound3DBuffer, SetConeOutsideVolume), METHOD(IDirectSound3DBuffer, SetMaxDistance), METHOD(IDirectSound3DBuffer, SetMinDistance),
    METHOD(IDirectSound3DBuffer, SetMode), METHOD(IDirectSound3DBuffer, SetPosition), METHOD(IDirectSound3DBuffer, SetVelocity),
    UNKNOWN(IDirectSound3DListener), METHOD(IDirectSound3DListener, GetAllParameters), METHOD(IDirectSound3DListener, GetDistanceFactor), METHOD(IDirectSound3DListener, GetDopplerFactor),
    METHOD(IDirectSound3DListener, GetOrientation), METHOD(IDirectSound3DListener, GetPosition), METHOD(IDirectSound3DListener, GetRolloffFactor), METHOD(IDirectSound3DListener, GetVelocity),
    METHOD(IDirectSound3DListener, SetAllParameters), METHOD(IDirectSound3DListener, SetDistanceFactor), METHOD(IDirectSound3DListener, SetDopplerFactor), METHOD(IDirectSound3DListener, SetOrientation),
    METHOD(IDirectSound3DListener, SetPosition), METHOD(IDirectSound3DListener, SetRolloffFactor), METHOD(IDirectSound3DListener, SetVelocity), METHOD(IDirectSound3DListener, CommitDeferredSettings),
    UNKNOWN(IDirectSoundNotify), OWN_METHOD(IDirectSoundNotify, SetNotificationPositions),
    {nullptr, nullptr},
};
