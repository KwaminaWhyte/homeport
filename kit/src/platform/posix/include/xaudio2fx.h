/* The volume meter and the reverb that come with XAudio2, from Microsoft's documentation. */
#ifndef __XAUDIO2FX_INCLUDED__
#define __XAUDIO2FX_INCLUDED__

#include <xaudio2.h>

RR95_EXTERN_C_BEGIN

DEFINE_GUID(CLSID_AudioVolumeMeter_8, 0x4fc3b166, 0x972a, 0x40cf, 0xbc, 0x37, 0x7d, 0xb0, 0x3d, 0xb2, 0xfb, 0xa3);
DEFINE_GUID(CLSID_AudioReverb_8, 0xc2633b16, 0x471b, 0x4498, 0xb8, 0xc5, 0x4f, 0x09, 0x59, 0xe2, 0xec, 0x09);
DEFINE_GUID(CLSID_AudioVolumeMeter_7, 0xcac1105f, 0x619b, 0x4d04, 0x83, 0x1a, 0x44, 0xe1, 0xcb, 0xf1, 0x2d, 0x57);
DEFINE_GUID(CLSID_AudioReverb_7, 0x6a93130e, 0x1d53, 0x41d1, 0xa9, 0xcf, 0xe7, 0x58, 0x80, 0x0b, 0xb1, 0x79);
#if KIT_XAUDIO2_SDK
#define CLSID_AudioVolumeMeter CLSID_AudioVolumeMeter_7
#define CLSID_AudioReverb CLSID_AudioReverb_7
#else
#define CLSID_AudioVolumeMeter CLSID_AudioVolumeMeter_8
#define CLSID_AudioReverb CLSID_AudioReverb_8
#endif

/* What the DLLs of 2.8 and 2.9 export. For the SDK, XAudio2CreateVolumeMeter makes the object of 2.7. */
HRESULT WINAPI CreateAudioVolumeMeter(IUnknown **ppApo);
HRESULT WINAPI CreateAudioReverb(IUnknown **ppApo);
#define XAudio2CreateVolumeMeter(ppApo, ...) CreateAudioVolumeMeter(ppApo)
#define XAudio2CreateReverb(ppApo, ...) CreateAudioReverb(ppApo)

#pragma pack(push, 1)
typedef struct XAUDIO2FX_VOLUMEMETER_LEVELS {
    float *pPeakLevels, *pRMSLevels;
    UINT32 ChannelCount;
} XAUDIO2FX_VOLUMEMETER_LEVELS;

/* SideDelay came with 2.9 and DisableLateField with 2.8, so the size tells which one it is: 52, 56 or 57 bytes. */
#define KIT_REVERB_FIELDS(side, late) \
    float WetDryMix; \
    UINT32 ReflectionsDelay; \
    BYTE ReverbDelay, RearDelay; \
    side \
    BYTE PositionLeft, PositionRight, PositionMatrixLeft, PositionMatrixRight, EarlyDiffusion, LateDiffusion; \
    BYTE LowEQGain, LowEQCutoff, HighEQGain, HighEQCutoff; \
    float RoomFilterFreq, RoomFilterMain, RoomFilterHF, ReflectionsGain, ReverbGain, DecayTime, Density, RoomSize; \
    late
typedef struct XAUDIO2FX_REVERB_PARAMETERS_7 { KIT_REVERB_FIELDS(, ) } XAUDIO2FX_REVERB_PARAMETERS_7;
typedef struct XAUDIO2FX_REVERB_PARAMETERS_8 { KIT_REVERB_FIELDS(, BOOL DisableLateField;) } XAUDIO2FX_REVERB_PARAMETERS_8;
typedef struct XAUDIO2FX_REVERB_PARAMETERS_9 { KIT_REVERB_FIELDS(BYTE SideDelay;, BOOL DisableLateField;) } XAUDIO2FX_REVERB_PARAMETERS_9;
#pragma pack(pop)
#if KIT_XAUDIO2_SDK
#define XAUDIO2FX_REVERB_PARAMETERS XAUDIO2FX_REVERB_PARAMETERS_7
#elif defined(_WIN32_WINNT) && _WIN32_WINNT < 0x0A00
#define XAUDIO2FX_REVERB_PARAMETERS XAUDIO2FX_REVERB_PARAMETERS_8
#else
#define XAUDIO2FX_REVERB_PARAMETERS XAUDIO2FX_REVERB_PARAMETERS_9
#endif

#define XAUDIO2FX_REVERB_MIN_FRAMERATE 20000
#define XAUDIO2FX_REVERB_MAX_FRAMERATE 48000
#define XAUDIO2FX_REVERB_DEFAULT_WET_DRY_MIX 100.0f
#define XAUDIO2FX_REVERB_DEFAULT_REFLECTIONS_DELAY 5
#define XAUDIO2FX_REVERB_DEFAULT_REVERB_DELAY 5
#define XAUDIO2FX_REVERB_DEFAULT_REAR_DELAY 5
#define XAUDIO2FX_REVERB_DEFAULT_7POINT1_SIDE_DELAY 5
#define XAUDIO2FX_REVERB_DEFAULT_POSITION 6
#define XAUDIO2FX_REVERB_DEFAULT_POSITION_MATRIX 27
#define XAUDIO2FX_REVERB_DEFAULT_EARLY_DIFFUSION 8
#define XAUDIO2FX_REVERB_DEFAULT_LATE_DIFFUSION 8
#define XAUDIO2FX_REVERB_DEFAULT_LOW_EQ_GAIN 8
#define XAUDIO2FX_REVERB_DEFAULT_LOW_EQ_CUTOFF 4
#define XAUDIO2FX_REVERB_DEFAULT_HIGH_EQ_GAIN 8
#define XAUDIO2FX_REVERB_DEFAULT_HIGH_EQ_CUTOFF 4
#define XAUDIO2FX_REVERB_DEFAULT_ROOM_FILTER_FREQ 5000.0f
#define XAUDIO2FX_REVERB_DEFAULT_ROOM_FILTER_MAIN 0.0f
#define XAUDIO2FX_REVERB_DEFAULT_ROOM_FILTER_HF 0.0f
#define XAUDIO2FX_REVERB_DEFAULT_REFLECTIONS_GAIN 0.0f
#define XAUDIO2FX_REVERB_DEFAULT_REVERB_GAIN 0.0f
#define XAUDIO2FX_REVERB_DEFAULT_DECAY_TIME 1.0f
#define XAUDIO2FX_REVERB_DEFAULT_DENSITY 100.0f
#define XAUDIO2FX_REVERB_DEFAULT_ROOM_SIZE 100.0f
#define XAUDIO2FX_REVERB_DEFAULT_DISABLE_LATE_FIELD FALSE

RR95_EXTERN_C_END

#endif
