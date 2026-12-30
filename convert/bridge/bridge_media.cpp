// DirectSound and multimedia.
#include "bridge_dsound.h"

#include <vector>

COM_INTERFACE(IDirectSound)
COM_INTERFACE(IDirectSound8)
COM_INTERFACE(IDirectSoundBuffer)

// Programs reckon from what Lock gives: the start of the sound is that far before it, a part that goes round the end begins
// there, and some write a little past their piece. So a sound lies in the program's memory, in one piece with room behind it.
enum : uint32_t { ROOM_BEHIND = 64 };
static void *take_sound(uint32_t bytes)
{
    const uint32_t block = guest_alloc(bytes + ROOM_BEHIND);
    return block ? &M8(block) : nullptr;
}
static void give_sound(void *memory) { guest_free(guest_address(memory)); }
[[maybe_unused]] static const bool sounds_placed = (rr_sound_use_memory(take_sound, give_sound), true);

void bridge_IDirectSoundBuffer_Lock(Cpu *c)
{
    auto buffer = static_cast<IDirectSoundBuffer *>(com_object(argument(c, 0)));
    void *parts[2] = {};
    DWORD sizes[2] = {};
    HRESULT result = buffer->Lock(argument(c, 1), argument(c, 2), &parts[0], &sizes[0], &parts[1], &sizes[1], argument(c, 7));
    for (size_t i = 0; i < 2; ++i) {
        const uint32_t part = argument(c, 3 + 2 * i), size = argument(c, 4 + 2 * i);
        if (part) M32(part) = parts[i] ? guest_address(parts[i]) : 0;
        if (size) M32(size) = sizes[i];
    }
    finish(c, static_cast<uint32_t>(result), 8);
}
void bridge_IDirectSoundBuffer_Unlock(Cpu *c)
{
    auto buffer = static_cast<IDirectSoundBuffer *>(com_object(argument(c, 0)));
    finish(c, static_cast<uint32_t>(buffer->Unlock(pointer<void>(argument(c, 1)), argument(c, 2), pointer<void>(argument(c, 3)), argument(c, 4))), 5);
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
template <class Letter> static uint32_t sound_text(const char *text)
{
    const size_t length = std::strlen(text) + 1;
    std::vector<Letter> wide(text, text + length);
    return guest_copy(wide.data(), static_cast<uint32_t>(length * sizeof(Letter)));
}
template <class Letter> static void sound_devices(Cpu *c)
{
    uint32_t callback = argument(c, 0), context = argument(c, 1);
    if (callback) {
        static const GUID primary = {0xdef00000, 0x9c6d, 0x47ed, {0xaa, 0xf1, 0x4d, 0xda, 0x8f, 0x2b, 0x5c, 0x03}};
        uint32_t guid = guest_copy(&primary, sizeof primary);
        uint32_t description = sound_text<Letter>("Primary Sound Driver");
        uint32_t module = sound_text<Letter>("dsound.dll");
        uint32_t speakers = sound_text<Letter>("Speakers"), none = sound_text<Letter>("");
        const uint32_t first[] = {0, description, none, context}, second[] = {guid, speakers, module, context};
        if (guest_callback(callback, first, 4)) guest_callback(callback, second, 4);
        for (uint32_t text : {guid, description, module, speakers, none}) guest_free(text);
    }
    finish(c, callback ? 0 : 0x80070057u, 2); // DS_OK or DSERR_INVALIDPARAM
}

static void bridge_DirectSoundEnumerateA(Cpu *c) { sound_devices<char>(c); }
// Nothing records here.
static void capture_devices(Cpu *c) { finish(c, argument(c, 0) ? 0 : 0x80070057u, 2); }
static void create_capture(Cpu *c)
{
    const uint32_t out = argument(c, 1);
    if (out) M32(out) = 0;
    finish(c, out ? 0x88780078u : 0x80070057u, 3); // DSERR_NODRIVER, DSERR_INVALIDPARAM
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
    {"DSOUND#3", sound_devices<uint16_t>}, {"DSOUND#7", capture_devices}, {"DSOUND#8", capture_devices}, {"DSOUND#6", create_capture},
    {"DirectSoundEnumerateW", sound_devices<uint16_t>}, {"DirectSoundCaptureEnumerateA", capture_devices}, {"DirectSoundCaptureEnumerateW", capture_devices},
    {"DirectSoundCaptureCreate", create_capture}, {"DirectSoundCaptureCreate8", create_capture}, {"DSOUND#12", create_capture},
    {nullptr, nullptr},
};
