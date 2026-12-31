// DirectSound's recording side for 64-bit programs: kit/src/dsound/capture.cpp.
#include "bridge64.h"

#include <dsound.h>

namespace {
#define UNKNOWN64(I) METHOD64(I, QueryInterface), METHOD64(I, AddRef), METHOD64(I, Release)
#define BUFFER64(I) UNKNOWN64(I), METHOD64(I, GetCaps), METHOD64(I, GetCurrentPosition), METHOD64(I, GetFormat), METHOD64(I, GetStatus), \
    METHOD64(I, Initialize), METHOD64(I, Lock), METHOD64(I, Start), METHOD64(I, Stop), METHOD64(I, Unlock)
template <> const Interface64 *interface64<IDirectSoundCaptureBuffer>();
INTERFACE64(IDirectSoundCapture, &IID_IDirectSoundCapture, UNKNOWN64(IDirectSoundCapture), METHOD64(IDirectSoundCapture, CreateCaptureBuffer), METHOD64(IDirectSoundCapture, GetCaps),
    METHOD64(IDirectSoundCapture, Initialize))
INTERFACE64(IDirectSoundCaptureBuffer, &IID_IDirectSoundCaptureBuffer, BUFFER64(IDirectSoundCaptureBuffer))
INTERFACE64(IDirectSoundCaptureBuffer8, &IID_IDirectSoundCaptureBuffer8, BUFFER64(IDirectSoundCaptureBuffer8), METHOD64(IDirectSoundCaptureBuffer8, GetObjectInPath),
    METHOD64(IDirectSoundCaptureBuffer8, GetFXStatus))
}

void bridge_objects_capture64()
{
    static const Interface64 *const all[] = {interface64<IDirectSoundCapture>(), interface64<IDirectSoundCaptureBuffer>(), interface64<IDirectSoundCaptureBuffer8>()};
    com_interfaces64(all, 3);
}

#define SAME64(name, other) {name, automatic64<&other>, reinterpret_cast<const void *>(&other)}

BRIDGE_TABLE64(guest_capture64) {
    CALL64(DirectSoundCaptureCreate), CALL64(DirectSoundCaptureCreate8), CALL64(DirectSoundCaptureEnumerateA), CALL64(DirectSoundCaptureEnumerateW),
    SAME64("DSOUND#6", DirectSoundCaptureCreate), SAME64("DSOUND#12", DirectSoundCaptureCreate8), SAME64("DSOUND#7", DirectSoundCaptureEnumerateA), SAME64("DSOUND#8", DirectSoundCaptureEnumerateW),
    {nullptr, nullptr, nullptr}};
