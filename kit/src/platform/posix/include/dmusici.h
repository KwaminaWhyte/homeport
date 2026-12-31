/* DirectMusic: the part that loads music and plays it (dmusic/). The order of the methods and the identifiers of version 8 were checked
 * against a program that uses them; what no program here has asked for yet says E_NOTIMPL. */
#ifndef _DMUSICI_
#define _DMUSICI_

#include <dsound.h>
#include <objbase.h>

RR95_EXTERN_C_BEGIN

typedef LONG MUSIC_TIME; /* DMUS_PPQ to a quarter note */
typedef LONGLONG REFERENCE_TIME; /* 100 nanoseconds */
#define DMUS_PPQ 768
#define DMUS_MAX_NAME 64
#define DMUS_MAX_CATEGORY 64
#define DMUS_MAX_FILENAME MAX_PATH

#define DMUS_E_NOT_FOUND ((HRESULT)0x88781161)

#define DMUS_OBJ_OBJECT 0x001
#define DMUS_OBJ_CLASS 0x002
#define DMUS_OBJ_NAME 0x004
#define DMUS_OBJ_CATEGORY 0x008
#define DMUS_OBJ_FILENAME 0x010
#define DMUS_OBJ_FULLPATH 0x020
#define DMUS_OBJ_URL 0x040
#define DMUS_OBJ_VERSION 0x080
#define DMUS_OBJ_DATE 0x100
#define DMUS_OBJ_LOADED 0x200
#define DMUS_OBJ_MEMORY 0x400
#define DMUS_OBJ_STREAM 0x800

#define DMUS_SEG_REPEAT_INFINITE 0xFFFFFFFF
#define DMUS_SEG_ALLTRACKS 0x80000000
#define DMUS_SEG_ANYTRACK 0x80000000
#define DMUS_PCHANNEL_ALL 0xFFFFFFFB
#define DMUS_PATH_BUFFER 0x6000

typedef enum enumDMUS_SEGF_FLAGS {
    DMUS_SEGF_REFTIME = 1 << 6,
    DMUS_SEGF_SECONDARY = 1 << 7,
    DMUS_SEGF_QUEUE = 1 << 8,
    DMUS_SEGF_CONTROL = 1 << 9,
    DMUS_SEGF_AFTERPREPARETIME = 1 << 10,
    DMUS_SEGF_GRID = 1 << 11,
    DMUS_SEGF_BEAT = 1 << 12,
    DMUS_SEGF_MEASURE = 1 << 13,
    DMUS_SEGF_DEFAULT = 1 << 14,
    DMUS_SEGF_NOINVALIDATE = 1 << 15
} DMUS_SEGF_FLAGS;

#define DMUS_APATH_SHARED_STEREOPLUSREVERB 1
#define DMUS_APATH_DYNAMIC_3D 6
#define DMUS_APATH_DYNAMIC_MONO 7
#define DMUS_APATH_DYNAMIC_STEREO 8
#define DMUS_AUDIOF_3D 0x1
#define DMUS_AUDIOF_ENVIRON 0x2
#define DMUS_AUDIOF_EAX 0x4
#define DMUS_AUDIOF_DMOS 0x8
#define DMUS_AUDIOF_STREAMING 0x10
#define DMUS_AUDIOF_BUFFERS 0x20
#define DMUS_AUDIOF_ALL 0x3F

typedef struct _DMUS_VERSION { DWORD dwVersionMS, dwVersionLS; } DMUS_VERSION, *LPDMUS_VERSION;
typedef struct _DMUS_OBJECTDESC {
    DWORD dwSize, dwValidData;
    GUID guidObject, guidClass;
    FILETIME ftDate;
    DMUS_VERSION vVersion;
    WCHAR wszName[DMUS_MAX_NAME], wszCategory[DMUS_MAX_CATEGORY], wszFileName[DMUS_MAX_FILENAME];
    LONGLONG llMemLength;
    LPBYTE pbMemData;
    struct IStream *pStream;
} DMUS_OBJECTDESC, *LPDMUS_OBJECTDESC;
typedef struct _DMUS_AUDIOPARAMS DMUS_AUDIOPARAMS;

DEFINE_GUID(CLSID_DirectMusicPerformance, 0xD2AC2881, 0xB39B, 0x11D1, 0x87, 0x04, 0x00, 0x60, 0x08, 0x93, 0xB1, 0xBD);
DEFINE_GUID(CLSID_DirectMusicSegment, 0xD2AC2882, 0xB39B, 0x11D1, 0x87, 0x04, 0x00, 0x60, 0x08, 0x93, 0xB1, 0xBD);
DEFINE_GUID(CLSID_DirectMusicLoader, 0xD2AC2892, 0xB39B, 0x11D1, 0x87, 0x04, 0x00, 0x60, 0x08, 0x93, 0xB1, 0xBD);
DEFINE_GUID(GUID_DirectMusicAllTypes, 0xD2AC2893, 0xB39B, 0x11D1, 0x87, 0x04, 0x00, 0x60, 0x08, 0x93, 0xB1, 0xBD);
DEFINE_GUID(GUID_PerfMasterTempo, 0xD2AC28B0, 0xB39B, 0x11D1, 0x87, 0x04, 0x00, 0x60, 0x08, 0x93, 0xB1, 0xBD);
DEFINE_GUID(GUID_PerfMasterVolume, 0xD2AC28B1, 0xB39B, 0x11D1, 0x87, 0x04, 0x00, 0x60, 0x08, 0x93, 0xB1, 0xBD);
DEFINE_GUID(GUID_StandardMIDIFile, 0x06621075, 0xE92E, 0x11D1, 0xA8, 0xC5, 0x00, 0xC0, 0x4F, 0xA3, 0x72, 0x6E);
DEFINE_GUID(IID_IDirectMusicPerformance8, 0x679C4137, 0xC62E, 0x4147, 0xB2, 0xB4, 0x9D, 0x56, 0x9A, 0xCB, 0x25, 0x4C);
DEFINE_GUID(IID_IDirectMusicSegment8, 0xC6784488, 0x41A3, 0x418F, 0xAA, 0x15, 0xB3, 0x50, 0x93, 0xBA, 0x42, 0xD4);
DEFINE_GUID(IID_IDirectMusicLoader8, 0x19E7C08C, 0x0A44, 0x4E6A, 0xA1, 0x16, 0x59, 0x5A, 0x7C, 0xD5, 0xDE, 0x8C);

typedef struct IDirectMusic IDirectMusic;
typedef struct IDirectMusicPort IDirectMusicPort;
typedef struct IDirectMusicGraph IDirectMusicGraph;
typedef struct IDirectMusicTrack IDirectMusicTrack;
typedef struct DMUS_PMSG DMUS_PMSG;
typedef struct IDirectMusicSegment8 IDirectMusicSegment8, IDirectMusicSegment, *LPDIRECTMUSICSEGMENT8;
typedef struct IDirectMusicSegmentState IDirectMusicSegmentState, *LPDIRECTMUSICSEGMENTSTATE;
typedef struct IDirectMusicAudioPath IDirectMusicAudioPath, *LPDIRECTMUSICAUDIOPATH;
typedef struct IDirectMusicLoader8 IDirectMusicLoader8, *LPDIRECTMUSICLOADER8;
typedef struct IDirectMusicPerformance8 IDirectMusicPerformance8, *LPDIRECTMUSICPERFORMANCE8;

#undef INTERFACE
#define INTERFACE IDirectMusicSegmentState
DECLARE_INTERFACE_(IDirectMusicSegmentState, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetRepeats)(THIS_ DWORD *repeats) PURE;
    STDMETHOD(GetSegment)(THIS_ IDirectMusicSegment8 **segment) PURE;
    STDMETHOD(GetStartTime)(THIS_ MUSIC_TIME *time) PURE;
    STDMETHOD(GetSeek)(THIS_ MUSIC_TIME *time) PURE;
    STDMETHOD(GetStartPoint)(THIS_ MUSIC_TIME *time) PURE;
};

#undef INTERFACE
#define INTERFACE IDirectMusicSegment8
DECLARE_INTERFACE_(IDirectMusicSegment8, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetLength)(THIS_ MUSIC_TIME *length) PURE;
    STDMETHOD(SetLength)(THIS_ MUSIC_TIME length) PURE;
    STDMETHOD(GetRepeats)(THIS_ DWORD *repeats) PURE;
    STDMETHOD(SetRepeats)(THIS_ DWORD repeats) PURE;
    STDMETHOD(GetDefaultResolution)(THIS_ DWORD *flags) PURE;
    STDMETHOD(SetDefaultResolution)(THIS_ DWORD flags) PURE;
    STDMETHOD(GetTrack)(THIS_ REFGUID type, DWORD group, DWORD index, IDirectMusicTrack **track) PURE;
    STDMETHOD(GetTrackGroup)(THIS_ IDirectMusicTrack *track, DWORD *group) PURE;
    STDMETHOD(InsertTrack)(THIS_ IDirectMusicTrack *track, DWORD group) PURE;
    STDMETHOD(RemoveTrack)(THIS_ IDirectMusicTrack *track) PURE;
    STDMETHOD(InitPlay)(THIS_ IDirectMusicSegmentState **state, IDirectMusicPerformance8 *performance, DWORD flags) PURE;
    STDMETHOD(GetGraph)(THIS_ IDirectMusicGraph **graph) PURE;
    STDMETHOD(SetGraph)(THIS_ IDirectMusicGraph *graph) PURE;
    STDMETHOD(AddNotificationType)(THIS_ REFGUID type) PURE;
    STDMETHOD(RemoveNotificationType)(THIS_ REFGUID type) PURE;
    STDMETHOD(GetParam)(THIS_ REFGUID type, DWORD group, DWORD index, MUSIC_TIME time, MUSIC_TIME *next, void *param) PURE;
    STDMETHOD(SetParam)(THIS_ REFGUID type, DWORD group, DWORD index, MUSIC_TIME time, void *param) PURE;
    STDMETHOD(Clone)(THIS_ MUSIC_TIME start, MUSIC_TIME end, IDirectMusicSegment8 **segment) PURE;
    STDMETHOD(SetStartPoint)(THIS_ MUSIC_TIME start) PURE;
    STDMETHOD(GetStartPoint)(THIS_ MUSIC_TIME *start) PURE;
    STDMETHOD(SetLoopPoints)(THIS_ MUSIC_TIME start, MUSIC_TIME end) PURE;
    STDMETHOD(GetLoopPoints)(THIS_ MUSIC_TIME *start, MUSIC_TIME *end) PURE;
    STDMETHOD(SetPChannelsUsed)(THIS_ DWORD count, DWORD *channels) PURE;
    STDMETHOD(SetTrackConfig)(THIS_ REFGUID type, DWORD group, DWORD index, DWORD on, DWORD off) PURE;
    STDMETHOD(GetAudioPathConfig)(THIS_ IUnknown **config) PURE;
    STDMETHOD(Compose)(THIS_ MUSIC_TIME time, IDirectMusicSegment8 *from, IDirectMusicSegment8 *to, IDirectMusicSegment8 **composed) PURE;
    STDMETHOD(Download)(THIS_ IUnknown *path) PURE;
    STDMETHOD(Unload)(THIS_ IUnknown *path) PURE;
};

#undef INTERFACE
#define INTERFACE IDirectMusicAudioPath
DECLARE_INTERFACE_(IDirectMusicAudioPath, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetObjectInPath)(THIS_ DWORD channel, DWORD stage, DWORD buffer, REFGUID type, DWORD index, REFGUID iid, void **object) PURE;
    STDMETHOD(Activate)(THIS_ BOOL activate) PURE;
    STDMETHOD(SetVolume)(THIS_ LONG volume, DWORD milliseconds) PURE;
    STDMETHOD(ConvertPChannel)(THIS_ DWORD channel, DWORD *out) PURE;
};

#undef INTERFACE
#define INTERFACE IDirectMusicLoader8
DECLARE_INTERFACE_(IDirectMusicLoader8, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetObject)(THIS_ LPDMUS_OBJECTDESC description, REFIID iid, LPVOID *object) PURE;
    STDMETHOD(SetObject)(THIS_ LPDMUS_OBJECTDESC description) PURE;
    STDMETHOD(SetSearchDirectory)(THIS_ REFGUID type, LPWSTR path, BOOL clear) PURE;
    STDMETHOD(ScanDirectory)(THIS_ REFGUID type, LPWSTR extension, LPWSTR cache) PURE;
    STDMETHOD(CacheObject)(THIS_ IUnknown *object) PURE;
    STDMETHOD(ReleaseObject)(THIS_ IUnknown *object) PURE;
    STDMETHOD(ClearCache)(THIS_ REFGUID type) PURE;
    STDMETHOD(EnableCache)(THIS_ REFGUID type, BOOL enable) PURE;
    STDMETHOD(EnumObject)(THIS_ REFGUID type, DWORD index, LPDMUS_OBJECTDESC description) PURE;
    STDMETHOD_(void, CollectGarbage)(THIS) PURE;
    STDMETHOD(ReleaseObjectByUnknown)(THIS_ IUnknown *object) PURE;
    STDMETHOD(LoadObjectFromFile)(THIS_ REFGUID type, REFIID iid, WCHAR *path, void **object) PURE;
};

#undef INTERFACE
#define INTERFACE IDirectMusicPerformance8
DECLARE_INTERFACE_(IDirectMusicPerformance8, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(Init)(THIS_ IDirectMusic **music, LPDIRECTSOUND sound, HWND hwnd) PURE;
    STDMETHOD(PlaySegment)(THIS_ IDirectMusicSegment8 *segment, DWORD flags, LONGLONG start, IDirectMusicSegmentState **state) PURE;
    STDMETHOD(Stop)(THIS_ IDirectMusicSegment8 *segment, IDirectMusicSegmentState *state, MUSIC_TIME time, DWORD flags) PURE;
    STDMETHOD(GetSegmentState)(THIS_ IDirectMusicSegmentState **state, MUSIC_TIME time) PURE;
    STDMETHOD(SetPrepareTime)(THIS_ DWORD milliseconds) PURE;
    STDMETHOD(GetPrepareTime)(THIS_ DWORD *milliseconds) PURE;
    STDMETHOD(SetBumperLength)(THIS_ DWORD milliseconds) PURE;
    STDMETHOD(GetBumperLength)(THIS_ DWORD *milliseconds) PURE;
    STDMETHOD(SendPMsg)(THIS_ DMUS_PMSG *message) PURE;
    STDMETHOD(MusicToReferenceTime)(THIS_ MUSIC_TIME time, REFERENCE_TIME *out) PURE;
    STDMETHOD(ReferenceToMusicTime)(THIS_ REFERENCE_TIME time, MUSIC_TIME *out) PURE;
    STDMETHOD(IsPlaying)(THIS_ IDirectMusicSegment8 *segment, IDirectMusicSegmentState *state) PURE;
    STDMETHOD(GetTime)(THIS_ REFERENCE_TIME *now, MUSIC_TIME *music) PURE;
    STDMETHOD(AllocPMsg)(THIS_ ULONG size, DMUS_PMSG **message) PURE;
    STDMETHOD(FreePMsg)(THIS_ DMUS_PMSG *message) PURE;
    STDMETHOD(GetGraph)(THIS_ IDirectMusicGraph **graph) PURE;
    STDMETHOD(SetGraph)(THIS_ IDirectMusicGraph *graph) PURE;
    STDMETHOD(SetNotificationHandle)(THIS_ HANDLE event, REFERENCE_TIME least) PURE;
    STDMETHOD(GetNotificationPMsg)(THIS_ DMUS_PMSG **message) PURE;
    STDMETHOD(AddNotificationType)(THIS_ REFGUID type) PURE;
    STDMETHOD(RemoveNotificationType)(THIS_ REFGUID type) PURE;
    STDMETHOD(AddPort)(THIS_ IDirectMusicPort *port) PURE;
    STDMETHOD(RemovePort)(THIS_ IDirectMusicPort *port) PURE;
    STDMETHOD(AssignPChannelBlock)(THIS_ DWORD block, IDirectMusicPort *port, DWORD group) PURE;
    STDMETHOD(AssignPChannel)(THIS_ DWORD channel, IDirectMusicPort *port, DWORD group, DWORD midi) PURE;
    STDMETHOD(PChannelInfo)(THIS_ DWORD channel, IDirectMusicPort **port, DWORD *group, DWORD *midi) PURE;
    STDMETHOD(DownloadInstrument)(THIS_ IUnknown *instrument, DWORD channel, IUnknown **downloaded, void *ranges, DWORD count, IDirectMusicPort **port, DWORD *group, DWORD *midi) PURE;
    STDMETHOD(Invalidate)(THIS_ MUSIC_TIME time, DWORD flags) PURE;
    STDMETHOD(GetParam)(THIS_ REFGUID type, DWORD group, DWORD index, MUSIC_TIME time, MUSIC_TIME *next, void *param) PURE;
    STDMETHOD(SetParam)(THIS_ REFGUID type, DWORD group, DWORD index, MUSIC_TIME time, void *param) PURE;
    STDMETHOD(GetGlobalParam)(THIS_ REFGUID type, void *param, DWORD size) PURE;
    STDMETHOD(SetGlobalParam)(THIS_ REFGUID type, void *param, DWORD size) PURE;
    STDMETHOD(GetLatencyTime)(THIS_ REFERENCE_TIME *time) PURE;
    STDMETHOD(GetQueueTime)(THIS_ REFERENCE_TIME *time) PURE;
    STDMETHOD(AdjustTime)(THIS_ REFERENCE_TIME amount) PURE;
    STDMETHOD(CloseDown)(THIS) PURE;
    STDMETHOD(GetResolvedTime)(THIS_ REFERENCE_TIME time, REFERENCE_TIME *resolved, DWORD flags) PURE;
    STDMETHOD(MIDIToMusic)(THIS_ BYTE value, void *chord, BYTE mode, BYTE level, WORD *out) PURE;
    STDMETHOD(MusicToMIDI)(THIS_ WORD value, void *chord, BYTE mode, BYTE level, BYTE *out) PURE;
    STDMETHOD(TimeToRhythm)(THIS_ MUSIC_TIME time, void *signature, WORD *measure, BYTE *beat, BYTE *grid, short *offset) PURE;
    STDMETHOD(RhythmToTime)(THIS_ WORD measure, BYTE beat, BYTE grid, short offset, void *signature, MUSIC_TIME *time) PURE;
    STDMETHOD(InitAudio)(THIS_ IDirectMusic **music, IDirectSound **sound, HWND hwnd, DWORD path, DWORD channels, DWORD flags, DMUS_AUDIOPARAMS *params) PURE;
    STDMETHOD(PlaySegmentEx)(THIS_ IUnknown *source, WCHAR *name, IUnknown *transition, DWORD flags, LONGLONG start, IDirectMusicSegmentState **state, IUnknown *from, IUnknown *path) PURE;
    STDMETHOD(StopEx)(THIS_ IUnknown *object, LONGLONG time, DWORD flags) PURE;
    STDMETHOD(ClonePMsg)(THIS_ DMUS_PMSG *from, DMUS_PMSG **copy) PURE;
    STDMETHOD(CreateAudioPath)(THIS_ IUnknown *config, BOOL activate, IDirectMusicAudioPath **path) PURE;
    STDMETHOD(CreateStandardAudioPath)(THIS_ DWORD type, DWORD channels, BOOL activate, IDirectMusicAudioPath **path) PURE;
    STDMETHOD(SetDefaultAudioPath)(THIS_ IDirectMusicAudioPath *path) PURE;
    STDMETHOD(GetDefaultAudioPath)(THIS_ IDirectMusicAudioPath **path) PURE;
    STDMETHOD(GetParamEx)(THIS_ REFGUID type, DWORD track, DWORD group, DWORD index, MUSIC_TIME time, MUSIC_TIME *next, void *param) PURE;
};

RR95_EXTERN_C_END

#endif
