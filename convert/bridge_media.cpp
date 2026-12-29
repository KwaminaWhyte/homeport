// DirectSound and multimedia. The sound's memory is the kit's, outside the program's 4 GB, so a Lock lends a copy and Unlock brings it back.
#include "bridge.h"

#include <dsound.h>

COM_INTERFACE(IDirectSound)
COM_INTERFACE(IDirectSound8)
COM_INTERFACE(IDirectSoundBuffer)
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

static void bridge_IDirectSoundBuffer_Lock(Cpu *c)
{
    auto buffer = static_cast<IDirectSoundBuffer *>(com_object(argument(c, 0)));
    void *parts[2] = {};
    DWORD sizes[2] = {};
    HRESULT result = buffer->Lock(argument(c, 1), argument(c, 2), &parts[0], &sizes[0], &parts[1], &sizes[1], argument(c, 7));
    for (int i = 0; i < 2; ++i) {
        uint32_t copy = 0;
        if (SUCCEEDED(result) && parts[i] && sizes[i]) {
            copy = guest_alloc(sizes[i] + 16); // the kit's address goes after the sound, for Unlock
            std::memcpy(&M8(copy), parts[i], sizes[i]);
            M64(copy + sizes[i]) = reinterpret_cast<uint64_t>(parts[i]);
            M32(copy + sizes[i] + 8) = sizes[i];
        }
        if (argument(c, 3 + 2 * static_cast<size_t>(i))) M32(argument(c, 3 + 2 * static_cast<size_t>(i))) = copy;
        if (argument(c, 4 + 2 * static_cast<size_t>(i))) M32(argument(c, 4 + 2 * static_cast<size_t>(i))) = sizes[i];
    }
    finish(c, static_cast<uint32_t>(result), 8);
}
static void bridge_IDirectSoundBuffer_Unlock(Cpu *c)
{
    auto buffer = static_cast<IDirectSoundBuffer *>(com_object(argument(c, 0)));
    void *parts[2] = {};
    DWORD sizes[2] = {argument(c, 2), argument(c, 4)};
    for (int i = 0; i < 2; ++i) {
        uint32_t copy = argument(c, 1 + 2 * static_cast<size_t>(i));
        if (!copy) continue;
        uint32_t end = copy + guest_size(copy) - 16, size = std::min(static_cast<uint32_t>(M32(end + 8)), static_cast<uint32_t>(sizes[i]));
        parts[i] = reinterpret_cast<void *>(static_cast<uintptr_t>(M64(end)));
        std::memcpy(parts[i], &M8(copy), size);
        guest_free(copy);
    }
    finish(c, static_cast<uint32_t>(buffer->Unlock(parts[0], sizes[0], parts[1], sizes[1])), 5);
}

static void bridge_mmioOpenA(Cpu *c)
{
    if (argument(c, 1)) {
        for (uint32_t i = 0; i < 72; i += 4) {
            if (M32(argument(c, 1) + i)) guest_stop("mmioOpen with settings of its own");
        }
    }
    finish(c, number_of(mmioOpenA(pointer<char>(argument(c, 0)), nullptr, argument(c, 2))), 3);
}

static void bridge_DirectPlayCreate(Cpu *c)
{
    M32(argument(c, 1)) = 0;
    finish(c, 0x887700fau, 3); // DPERR_UNAVAILABLE, as the kit answers
}
static void bridge_DirectPlayEnumerateA(Cpu *c) { finish(c, 0, 2); } // no network services to list
// The primary device comes first, with no identifier, and then the devices there are: here one.
static void bridge_DirectSoundEnumerateA(Cpu *c)
{
    uint32_t callback = argument(c, 0), context = argument(c, 1);
    if (callback) {
        static const GUID primary = {0xdef00000, 0x9c6d, 0x47ed, {0xaa, 0xf1, 0x4d, 0xda, 0x8f, 0x2b, 0x5c, 0x03}};
        uint32_t guid = guest_copy(&primary, sizeof primary);
        uint32_t description = guest_copy("Primary Sound Driver", 21);
        uint32_t module = guest_copy("dsound.dll", 11);
        uint32_t speakers = guest_copy("Speakers", 9), none = guest_copy("", 1);
        const uint32_t first[] = {0, description, none, context}, second[] = {guid, speakers, module, context};
        if (guest_callback(callback, first, 4)) guest_callback(callback, second, 4);
        for (uint32_t text : {guid, description, module, speakers, none}) guest_free(text);
    }
    finish(c, callback ? 0 : 0x80070057u, 2); // DS_OK or DSERR_INVALIDPARAM
}

static void bridge_GetDeviceID(Cpu *c) // DSOUND#9
{
    uint32_t target = argument(c, 1);
    if (!target) return finish(c, 0x8878000au, 2); // DSERR_INVALIDPARAM
    std::memset(&M8(target), 0, 16);
    finish(c, 0, 2);
}

#define UNKNOWN(I) {#I "::QueryInterface", com_query}, METHOD(I, AddRef), {#I "::Release", com_release}

// The methods of each interface must be here in their order: this is what its table is made from.
BRIDGE_TABLE(guest_bridge_media) {
    UNKNOWN(IDirectSound), METHOD(IDirectSound, CreateSoundBuffer), METHOD(IDirectSound, GetCaps), METHOD(IDirectSound, DuplicateSoundBuffer),
    METHOD(IDirectSound, SetCooperativeLevel), METHOD(IDirectSound, Compact), METHOD(IDirectSound, GetSpeakerConfig),
    METHOD(IDirectSound, SetSpeakerConfig), METHOD(IDirectSound, Initialize),
    UNKNOWN(IDirectSound8), METHOD(IDirectSound8, CreateSoundBuffer), METHOD(IDirectSound8, GetCaps), METHOD(IDirectSound8, DuplicateSoundBuffer),
    METHOD(IDirectSound8, SetCooperativeLevel), METHOD(IDirectSound8, Compact), METHOD(IDirectSound8, GetSpeakerConfig),
    METHOD(IDirectSound8, SetSpeakerConfig), METHOD(IDirectSound8, Initialize), METHOD(IDirectSound8, VerifyCertification),
    UNKNOWN(IDirectSoundBuffer), METHOD(IDirectSoundBuffer, GetCaps), METHOD(IDirectSoundBuffer, GetCurrentPosition),
    METHOD(IDirectSoundBuffer, GetFormat), METHOD(IDirectSoundBuffer, GetVolume), METHOD(IDirectSoundBuffer, GetPan),
    METHOD(IDirectSoundBuffer, GetFrequency), METHOD(IDirectSoundBuffer, GetStatus), METHOD(IDirectSoundBuffer, Initialize),
    OWN_METHOD(IDirectSoundBuffer, Lock), METHOD(IDirectSoundBuffer, Play), METHOD(IDirectSoundBuffer, SetCurrentPosition),
    METHOD(IDirectSoundBuffer, SetFormat), METHOD(IDirectSoundBuffer, SetVolume), METHOD(IDirectSoundBuffer, SetPan),
    METHOD(IDirectSoundBuffer, SetFrequency), METHOD(IDirectSoundBuffer, Stop), OWN_METHOD(IDirectSoundBuffer, Unlock),
    METHOD(IDirectSoundBuffer, Restore),

    OWN(mmioOpenA), CALL(joyGetDevCapsA), CALL(joyGetDevCapsW), CALL(joyGetPos), CALL(joyGetPosEx), CALL(joyGetThreshold),
    CALL(DirectSoundCreate), CALL(DirectSoundCreate8),
    {"DSOUND#1", automatic<DirectSoundCreate>}, {"DSOUND#11", automatic<DirectSoundCreate8>},
    {"DSOUND#9", bridge_GetDeviceID}, {"GetDeviceID", bridge_GetDeviceID},
    {"DPLAYX#1", bridge_DirectPlayCreate}, {"DPLAYX#2", bridge_DirectPlayEnumerateA},
    OWN(DirectSoundEnumerateA), {"DSOUND#2", bridge_DirectSoundEnumerateA},
    {nullptr, nullptr},
};
