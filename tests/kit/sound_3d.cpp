/* 3D sound: loudness, side and pitch of a sound, and the listener that outlives its last Release. */
#include "../../kit/src/dsound/spatial.h"

#include <math.h>
#include <stdio.h>

extern "C" const char kit_program_name[] = "sound_3d_test";

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "line %d: %s\n", __LINE__, #condition); return 1; } } while (0)

int main(void)
{
    DS3DLISTENER listener = {sizeof listener, {0, 0, 0}, {0, 0, 0}, {0, 0, 1}, {0, 1, 0}, 1, 1, 1};
    DS3DBUFFER sound = {};
    sound.dwSize = sizeof sound, sound.dwInsideConeAngle = sound.dwOutsideConeAngle = 360, sound.vConeOrientation = {0, 0, 1};
    sound.flMinDistance = 10, sound.flMaxDistance = 1000;

    /* Full volume up to the nearest distance, then 6 decibels less for each doubling. */
    sound.vPosition = {0, 0, 5};
    CHECK(kit_heard(listener, sound, false).volume == 0 && kit_heard(listener, sound, false).pan == 0);
    sound.vPosition = {0, 0, 20};
    CHECK(labs(kit_heard(listener, sound, false).volume + 602) < 3);
    /* Beyond the farthest distance it stays as it is, or goes quiet when the buffer was made so. */
    sound.vPosition = {0, 0, 5000};
    CHECK(labs(kit_heard(listener, sound, false).volume + 4000) < 3 && kit_heard(listener, sound, true).volume == DSBVOLUME_MIN);
    /* Right is right, until the listener turns round. */
    sound.vPosition = {5, 0, 0};
    LONG right = kit_heard(listener, sound, false).pan;
    listener.vOrientFront = {0, 0, -1};
    CHECK(right > 500 && kit_heard(listener, sound, false).pan == -right);
    listener.vOrientFront = {0, 0, 1};
    /* A cone pointing away is heard at its outside volume, half way between at half of it. */
    sound.vPosition = {0, 0, 5}, sound.dwInsideConeAngle = 60, sound.dwOutsideConeAngle = 120, sound.lConeOutsideVolume = -1000;
    CHECK(kit_heard(listener, sound, false).volume == -1000);
    sound.vConeOrientation = {0, 0, -1};
    CHECK(kit_heard(listener, sound, false).volume == 0);
    sound.vConeOrientation = {(float)sin(M_PI / 4), 0, -(float)cos(M_PI / 4)};
    CHECK(labs(kit_heard(listener, sound, false).volume + 500) < 3);
    /* Coming nearer sounds higher, going away lower. */
    sound.vVelocity = {0, 0, -34};
    CHECK(kit_heard(listener, sound, false).pitch > 1.08f && kit_heard(listener, sound, false).pitch < 1.13f);
    sound.vVelocity = {0, 0, 34};
    CHECK(kit_heard(listener, sound, false).pitch < 0.93f);
    sound.dwMode = DS3DMODE_DISABLE;
    CHECK(kit_heard(listener, sound, false).pitch == 1 && kit_heard(listener, sound, false).volume == 0);

    IDirectSound8 *device = NULL;
    IDirectSoundBuffer *primary = NULL, *again = NULL;
    IDirectSound3DListener *ear = NULL;
    DSBUFFERDESC desc = {};
    desc.dwSize = sizeof desc, desc.dwFlags = DSBCAPS_PRIMARYBUFFER | DSBCAPS_CTRL3D;
    CHECK(DirectSoundCreate8(NULL, &device, NULL) == DS_OK && device->SetCooperativeLevel((HWND)(UINT_PTR)1, DSSCL_PRIORITY) == DS_OK);
    CHECK(device->CreateSoundBuffer(&desc, &primary, NULL) == DS_OK && primary->QueryInterface(IID_IDirectSound3DListener, (void **)&ear) == S_OK);
    CHECK(ear->SetPosition(1, 2, 3, DS3D_DEFERRED) == DS_OK);
    D3DVECTOR at;
    CHECK(ear->GetPosition(&at) == DS_OK && at.x == 0);
    CHECK(ear->CommitDeferredSettings() == DS_OK && ear->GetPosition(&at) == DS_OK && at.x == 1 && at.z == 3);
    /* The sound card keeps both, so letting go once too often does no harm. */
    primary->Release(), primary->Release(), ear->Release();
    CHECK(device->CreateSoundBuffer(&desc, &again, NULL) == DS_OK && again == primary && again->Release() == 0);
    device->Release();
    return 0;
}
