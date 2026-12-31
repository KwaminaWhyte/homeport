// DirectMusic: the methods of the loader, the segments and the performance in kit/src/dmusic, in the order Windows has them.
#include "bridge.h"

#include <cstring>
#include <dmusici.h>

COM_INTERFACE(IDirectMusicSegment8)
COM_INTERFACE(IDirectMusicSegmentState)
COM_INTERFACE(IDirectMusicAudioPath)
COM_INTERFACE(IDirectMusicLoader8)
COM_INTERFACE(IDirectMusicPerformance8)

namespace {

template <class T> T *self(Cpu *c) { return static_cast<T *>(com_object(argument(c, 0))); }
uint32_t number(HRESULT result) { return static_cast<uint32_t>(result); }
LONGLONG wide(Cpu *c, int at) { return static_cast<LONGLONG>(argument(c, at) | static_cast<uint64_t>(argument(c, at + 1)) << 32); }
IUnknown *object(uint32_t at) { return at ? com_any_object(at) : nullptr; }

// What the kit's objects do not do. The place for an answer, if there is one, gets 0.
template <int Arguments, int Out = 0> void refuse(Cpu *c)
{
    if (Out && argument(c, Out)) M32(argument(c, Out)) = 0;
    finish(c, number(E_NOTIMPL), 1 + Arguments);
}
void give(Cpu *c, HRESULT result, uint32_t at, void *made, const IID &iid, int arguments)
{
    const char *type = com_iid_type(iid);
    if (at) M32(at) = made ? com_number(static_cast<IUnknown *>(made), type ? type : "IDirectMusicSegment8") : 0; // nothing else is ever loaded
    finish(c, number(result), 1 + arguments);
}

// The same up to the address of the memory, which is 4 bytes here, as the one of a stream after it.
enum : uint32_t { DESCRIPTION = 0x350, MEMORY = 0x348 };
static_assert(offsetof(DMUS_OBJECTDESC, pbMemData) == MEMORY && offsetof(DMUS_OBJECTDESC, guidClass) == 0x18 && offsetof(DMUS_OBJECTDESC, wszFileName) == 0x138);
void get_object(Cpu *c)
{
    const uint32_t from = argument(c, 1);
    const IID &iid = *pointer<IID>(argument(c, 2));
    DMUS_OBJECTDESC about = {};
    void *made = nullptr;
    if (!from || M32(from) != DESCRIPTION) return give(c, E_INVALIDARG, argument(c, 3), nullptr, iid, 3);
    std::memcpy(static_cast<void *>(&about), &M8(from), MEMORY);
    about.dwSize = sizeof about, about.pbMemData = M32(from + MEMORY) ? pointer<BYTE>(M32(from + MEMORY)) : nullptr;
    const HRESULT result = self<IDirectMusicLoader8>(c)->GetObject(&about, iid, &made);
    give(c, result, argument(c, 3), made, iid, 3);
}
void load_from_file(Cpu *c)
{
    void *made = nullptr;
    const IID &iid = *pointer<IID>(argument(c, 2));
    const HRESULT result = self<IDirectMusicLoader8>(c)->LoadObjectFromFile(*pointer<GUID>(argument(c, 1)), iid, argument(c, 3) ? pointer<WCHAR>(argument(c, 3)) : nullptr, &made);
    give(c, result, argument(c, 4), made, iid, 4);
}

void give_state(Cpu *c, uint32_t at, IDirectMusicSegmentState *state) { if (at) M32(at) = state ? com_number(state, "IDirectMusicSegmentState") : 0; }
void play_segment(Cpu *c)
{
    IDirectMusicSegmentState *state = nullptr;
    const uint32_t out = argument(c, 5);
    const HRESULT result = self<IDirectMusicPerformance8>(c)->PlaySegmentEx(object(argument(c, 1)), nullptr, nullptr, argument(c, 2), wide(c, 3), out ? &state : nullptr, nullptr, nullptr);
    give_state(c, out, state), finish(c, number(result), 6);
}
void play_segment_ex(Cpu *c)
{
    IDirectMusicSegmentState *state = nullptr;
    const uint32_t out = argument(c, 7);
    const HRESULT result = self<IDirectMusicPerformance8>(c)->PlaySegmentEx(object(argument(c, 1)), nullptr, object(argument(c, 3)), argument(c, 4), wide(c, 5), out ? &state : nullptr, object(argument(c, 8)), object(argument(c, 9)));
    give_state(c, out, state), finish(c, number(result), 10);
}
void stop_ex(Cpu *c) { finish(c, number(self<IDirectMusicPerformance8>(c)->StopEx(object(argument(c, 1)), wide(c, 2), argument(c, 4))), 5); }
void to_music_time(Cpu *c) { finish(c, number(self<IDirectMusicPerformance8>(c)->ReferenceToMusicTime(wide(c, 1), pointer<MUSIC_TIME>(argument(c, 3)))), 4); }
void resolved_time(Cpu *c) { finish(c, number(self<IDirectMusicPerformance8>(c)->GetResolvedTime(wide(c, 1), pointer<REFERENCE_TIME>(argument(c, 3)), argument(c, 4))), 5); }

// The places for IDirectMusic and IDirectSound hold an object of the program's, or 0 where it wants one.
HRESULT start(Cpu *c, bool audio)
{
    auto performance = self<IDirectMusicPerformance8>(c);
    const uint32_t music_at = argument(c, 1), sound_at = argument(c, 2);
    IDirectMusic *none = nullptr;
    IDirectMusic **music = music_at && !M32(music_at) ? &none : nullptr;
    HWND window = static_cast<HWND>(object_of(argument(c, 3)));
    if (!audio) return performance->Init(music, nullptr, window);
    IDirectSound *made = nullptr;
    const bool wanted = sound_at && !M32(sound_at);
    const HRESULT result = performance->InitAudio(music, wanted ? &made : nullptr, window, argument(c, 4), argument(c, 5), argument(c, 6), nullptr);
    if (made) M32(sound_at) = com_number(reinterpret_cast<IUnknown *>(made), "IDirectSound8");
    return result;
}
void init(Cpu *c)
{
    const HRESULT result = start(c, false);
    finish(c, number(result), 4);
}
void init_audio(Cpu *c)
{
    const HRESULT result = start(c, true);
    finish(c, number(result), 8);
}
void object_in_path(Cpu *c)
{
    if (argument(c, 7)) M32(argument(c, 7)) = 0;
    finish(c, number(DMUS_E_NOT_FOUND), 8);
}

} // namespace

#define UNKNOWN(I) {#I "::QueryInterface", com_query}, {#I "::AddRef", com_addref}, {#I "::Release", com_release}
#define SEGMENT(name) METHOD(IDirectMusicSegment8, name)
#define LOADER(name) METHOD(IDirectMusicLoader8, name)
#define PERFORMANCE(name) METHOD(IDirectMusicPerformance8, name)

BRIDGE_TABLE(guest_bridge_dmusic) {
    UNKNOWN(IDirectMusicSegmentState), METHOD(IDirectMusicSegmentState, GetRepeats), METHOD(IDirectMusicSegmentState, GetSegment), METHOD(IDirectMusicSegmentState, GetStartTime),
    METHOD(IDirectMusicSegmentState, GetSeek), METHOD(IDirectMusicSegmentState, GetStartPoint),

    UNKNOWN(IDirectMusicSegment8), SEGMENT(GetLength), SEGMENT(SetLength), SEGMENT(GetRepeats), SEGMENT(SetRepeats), SEGMENT(GetDefaultResolution), SEGMENT(SetDefaultResolution),
    {"IDirectMusicSegment8::GetTrack", refuse<4, 4>}, {"IDirectMusicSegment8::GetTrackGroup", refuse<2>}, {"IDirectMusicSegment8::InsertTrack", refuse<2>},
    {"IDirectMusicSegment8::RemoveTrack", refuse<1>}, {"IDirectMusicSegment8::InitPlay", refuse<3, 1>}, {"IDirectMusicSegment8::GetGraph", refuse<1, 1>},
    {"IDirectMusicSegment8::SetGraph", refuse<1>}, SEGMENT(AddNotificationType), SEGMENT(RemoveNotificationType), {"IDirectMusicSegment8::GetParam", refuse<6>},
    {"IDirectMusicSegment8::SetParam", automatic_method<IDirectMusicSegment8, &IDirectMusicSegment8::SetParam, 1 << 4>}, SEGMENT(Clone), SEGMENT(SetStartPoint), SEGMENT(GetStartPoint),
    SEGMENT(SetLoopPoints), SEGMENT(GetLoopPoints), SEGMENT(SetPChannelsUsed), SEGMENT(SetTrackConfig), {"IDirectMusicSegment8::GetAudioPathConfig", refuse<1, 1>},
    {"IDirectMusicSegment8::Compose", refuse<4, 4>}, SEGMENT(Download), SEGMENT(Unload),

    UNKNOWN(IDirectMusicAudioPath), {"IDirectMusicAudioPath::GetObjectInPath", object_in_path}, METHOD(IDirectMusicAudioPath, Activate), METHOD(IDirectMusicAudioPath, SetVolume),
    METHOD(IDirectMusicAudioPath, ConvertPChannel),

    UNKNOWN(IDirectMusicLoader8), {"IDirectMusicLoader8::GetObject", get_object}, {"IDirectMusicLoader8::SetObject", refuse<1>}, LOADER(SetSearchDirectory), LOADER(ScanDirectory), LOADER(CacheObject),
    LOADER(ReleaseObject), LOADER(ClearCache), LOADER(EnableCache), {"IDirectMusicLoader8::EnumObject", [](Cpu *c) { finish(c, S_FALSE, 4); }}, LOADER(CollectGarbage), LOADER(ReleaseObjectByUnknown),
    {"IDirectMusicLoader8::LoadObjectFromFile", load_from_file},

    UNKNOWN(IDirectMusicPerformance8), {"IDirectMusicPerformance8::Init", init}, {"IDirectMusicPerformance8::PlaySegment", play_segment}, PERFORMANCE(Stop), PERFORMANCE(GetSegmentState),
    PERFORMANCE(SetPrepareTime), PERFORMANCE(GetPrepareTime), PERFORMANCE(SetBumperLength), PERFORMANCE(GetBumperLength), {"IDirectMusicPerformance8::SendPMsg", refuse<1>},
    PERFORMANCE(MusicToReferenceTime), {"IDirectMusicPerformance8::ReferenceToMusicTime", to_music_time}, PERFORMANCE(IsPlaying), PERFORMANCE(GetTime),
    {"IDirectMusicPerformance8::AllocPMsg", refuse<2, 2>}, {"IDirectMusicPerformance8::FreePMsg", refuse<1>}, {"IDirectMusicPerformance8::GetGraph", refuse<1, 1>},
    {"IDirectMusicPerformance8::SetGraph", refuse<1>}, {"IDirectMusicPerformance8::SetNotificationHandle", refuse<3>},
    {"IDirectMusicPerformance8::GetNotificationPMsg", [](Cpu *c) { M32(argument(c, 1)) = 0, finish(c, S_FALSE, 2); }}, PERFORMANCE(AddNotificationType), PERFORMANCE(RemoveNotificationType),
    // The kit has no ports: only the usual one, 0, is known.
    {"IDirectMusicPerformance8::AddPort", [](Cpu *c) { finish(c, argument(c, 1) ? number(E_NOTIMPL) : 0, 2); }}, {"IDirectMusicPerformance8::RemovePort", [](Cpu *c) { finish(c, 0, 2); }},
    {"IDirectMusicPerformance8::AssignPChannelBlock", [](Cpu *c) { finish(c, argument(c, 2) ? number(E_NOTIMPL) : 0, 4); }}, {"IDirectMusicPerformance8::AssignPChannel", refuse<4>},
    {"IDirectMusicPerformance8::PChannelInfo", refuse<4>}, {"IDirectMusicPerformance8::DownloadInstrument", refuse<8>}, PERFORMANCE(Invalidate),
    {"IDirectMusicPerformance8::GetParam", refuse<6>}, {"IDirectMusicPerformance8::SetParam", refuse<5>},
    {"IDirectMusicPerformance8::GetGlobalParam", automatic_method<IDirectMusicPerformance8, &IDirectMusicPerformance8::GetGlobalParam, 1 << 1>},
    {"IDirectMusicPerformance8::SetGlobalParam", automatic_method<IDirectMusicPerformance8, &IDirectMusicPerformance8::SetGlobalParam, 1 << 1>},
    PERFORMANCE(GetLatencyTime), PERFORMANCE(GetQueueTime), {"IDirectMusicPerformance8::AdjustTime", refuse<2>}, PERFORMANCE(CloseDown),
    {"IDirectMusicPerformance8::GetResolvedTime", resolved_time}, {"IDirectMusicPerformance8::MIDIToMusic", refuse<5>}, {"IDirectMusicPerformance8::MusicToMIDI", refuse<5>},
    {"IDirectMusicPerformance8::TimeToRhythm", refuse<6>}, {"IDirectMusicPerformance8::RhythmToTime", refuse<6>}, {"IDirectMusicPerformance8::InitAudio", init_audio},
    {"IDirectMusicPerformance8::PlaySegmentEx", play_segment_ex}, {"IDirectMusicPerformance8::StopEx", stop_ex}, {"IDirectMusicPerformance8::ClonePMsg", refuse<2, 2>},
    {"IDirectMusicPerformance8::CreateAudioPath", refuse<3, 3>}, PERFORMANCE(CreateStandardAudioPath), PERFORMANCE(SetDefaultAudioPath), PERFORMANCE(GetDefaultAudioPath),
    {"IDirectMusicPerformance8::GetParamEx", refuse<7>},
    {nullptr, nullptr}};
