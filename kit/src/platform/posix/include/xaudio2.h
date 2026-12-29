/* XAudio2, from Microsoft's documentation.
 *
 * Its interfaces kept their names while their tables changed, so each table has a name of its own here:
 *   ..._3  the voices of 2.0 to 2.3
 *   ..._7  the engine of 2.0 to 2.7, and the voices of 2.4 to 2.7 (the DirectX SDK's)
 *   ..._8  2.8 and 2.9 (Windows 8 and later)
 * IXAudio2 and the others are the last of them, or the SDK's when _WIN32_WINNT is older than Windows 8. */
#ifndef __XAUDIO2_INCLUDED__
#define __XAUDIO2_INCLUDED__

#include <objbase.h>
#include <mmreg.h>

#if defined(_WIN32_WINNT) && _WIN32_WINNT < 0x0602
#define KIT_XAUDIO2_SDK 1
#else
#define KIT_XAUDIO2_SDK 0
#endif

RR95_EXTERN_C_BEGIN

DEFINE_GUID(IID_IXAudio2_7, 0x8bcf1f58, 0x9fe7, 0x4583, 0x8a, 0xc6, 0xe2, 0xad, 0xc4, 0x65, 0xc8, 0xbb); /* 2.0 to 2.7 */
DEFINE_GUID(IID_IXAudio2_8, 0x60d8dac8, 0x5aa1, 0x4e8e, 0xb5, 0x97, 0x2f, 0x5e, 0x28, 0x83, 0xd4, 0x84);
DEFINE_GUID(IID_IXAudio2_9, 0x2b02e3cf, 0x2e0b, 0x4ec3, 0xbe, 0x45, 0x1b, 0x2a, 0x3f, 0xe7, 0x21, 0x0d);
DEFINE_GUID(IID_IXAudio2Extension, 0x84ac29bb, 0xd619, 0x44d2, 0xb1, 0x97, 0xe4, 0xac, 0xf7, 0xdf, 0x3e, 0xd6);
DEFINE_GUID(CLSID_XAudio2, 0x5a508685, 0xa254, 0x4fba, 0x9b, 0x82, 0x9a, 0x24, 0xb0, 0x03, 0x06, 0xaf); /* 2.7 */
DEFINE_GUID(CLSID_XAudio2_Debug, 0xdb05ea35, 0x0329, 0x4d4b, 0xa5, 0x3a, 0x6d, 0xea, 0xd0, 0x3d, 0x38, 0x52);

#define XAUDIO2_DLL_A "xaudio2_9.dll"
#define XAUDIO2D_DLL_A "xaudio2_9d.dll"
#define XAUDIO2_MAX_BUFFER_BYTES 0x80000000
#define XAUDIO2_MAX_QUEUED_BUFFERS 64
#define XAUDIO2_MAX_BUFFERS_SYSTEM 2
#define XAUDIO2_MAX_AUDIO_CHANNELS 64
#define XAUDIO2_MIN_SAMPLE_RATE 1000
#define XAUDIO2_MAX_SAMPLE_RATE 200000
#define XAUDIO2_MAX_VOLUME_LEVEL 16777216.0f
#define XAUDIO2_MIN_FREQ_RATIO (1 / 1024.0f)
#define XAUDIO2_MAX_FREQ_RATIO 1024.0f
#define XAUDIO2_DEFAULT_FREQ_RATIO 2.0f
#define XAUDIO2_MAX_FILTER_ONEOVERQ 1.5f
#define XAUDIO2_MAX_FILTER_FREQUENCY 1.0f
#define XAUDIO2_MAX_LOOP_COUNT 254
#define XAUDIO2_MAX_INSTANCES 8
#define XAUDIO2_MAX_RATIO_TIMES_RATE_XMA_MONO 600000
#define XAUDIO2_MAX_RATIO_TIMES_RATE_XMA_MULTICHANNEL 300000

#define XAUDIO2_COMMIT_NOW 0
#define XAUDIO2_COMMIT_ALL 0
#define XAUDIO2_INVALID_OPSET ((UINT32)-1)
#define XAUDIO2_NO_LOOP_REGION 0
#define XAUDIO2_LOOP_INFINITE 255
#define XAUDIO2_DEFAULT_CHANNELS 0
#define XAUDIO2_DEFAULT_SAMPLERATE 0
#define XAUDIO2_QUANTUM_NUMERATOR 1
#define XAUDIO2_QUANTUM_DENOMINATOR 100
#define XAUDIO2_QUANTUM_MS (1000.0f * XAUDIO2_QUANTUM_NUMERATOR / XAUDIO2_QUANTUM_DENOMINATOR)

#define XAUDIO2_DEBUG_ENGINE 0x0001
#define XAUDIO2_VOICE_NOPITCH 0x0002
#define XAUDIO2_VOICE_NOSRC 0x0004
#define XAUDIO2_VOICE_USEFILTER 0x0008
#define XAUDIO2_VOICE_MUSIC 0x0010
#define XAUDIO2_PLAY_TAILS 0x0020
#define XAUDIO2_END_OF_STREAM 0x0040
#define XAUDIO2_SEND_USEFILTER 0x0080
#define XAUDIO2_VOICE_NOSAMPLESPLAYED 0x0100
#define XAUDIO2_STOP_ENGINE_WHEN_IDLE 0x2000
#define XAUDIO2_1024_QUANTUM 0x8000
#define XAUDIO2_NO_VIRTUAL_AUDIO_CLIENT 0x10000

#define FACILITY_XAUDIO2 0x896
#define XAUDIO2_E_INVALID_CALL ((HRESULT)0x88960001L)
#define XAUDIO2_E_XMA_DECODER_ERROR ((HRESULT)0x88960002L)
#define XAUDIO2_E_XAPO_CREATION_FAILED ((HRESULT)0x88960003L)
#define XAUDIO2_E_DEVICE_INVALIDATED ((HRESULT)0x88960004L)

#ifndef SPEAKER_FRONT_LEFT
#define SPEAKER_FRONT_LEFT 0x1
#define SPEAKER_FRONT_RIGHT 0x2
#define SPEAKER_FRONT_CENTER 0x4
#define SPEAKER_LOW_FREQUENCY 0x8
#define SPEAKER_BACK_LEFT 0x10
#define SPEAKER_BACK_RIGHT 0x20
#define SPEAKER_FRONT_LEFT_OF_CENTER 0x40
#define SPEAKER_FRONT_RIGHT_OF_CENTER 0x80
#define SPEAKER_BACK_CENTER 0x100
#define SPEAKER_SIDE_LEFT 0x200
#define SPEAKER_SIDE_RIGHT 0x400
#endif
#ifndef SPEAKER_MONO
#define SPEAKER_MONO SPEAKER_FRONT_CENTER
#define SPEAKER_STEREO (SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT)
#define SPEAKER_2POINT1 (SPEAKER_STEREO | SPEAKER_LOW_FREQUENCY)
#define SPEAKER_SURROUND (SPEAKER_STEREO | SPEAKER_FRONT_CENTER | SPEAKER_BACK_CENTER)
#define SPEAKER_QUAD (SPEAKER_STEREO | SPEAKER_BACK_LEFT | SPEAKER_BACK_RIGHT)
#define SPEAKER_4POINT1 (SPEAKER_QUAD | SPEAKER_LOW_FREQUENCY)
#define SPEAKER_5POINT1 (SPEAKER_QUAD | SPEAKER_FRONT_CENTER | SPEAKER_LOW_FREQUENCY)
#define SPEAKER_7POINT1 (SPEAKER_5POINT1 | SPEAKER_FRONT_LEFT_OF_CENTER | SPEAKER_FRONT_RIGHT_OF_CENTER)
#define SPEAKER_5POINT1_SURROUND (SPEAKER_STEREO | SPEAKER_FRONT_CENTER | SPEAKER_LOW_FREQUENCY | SPEAKER_SIDE_LEFT | SPEAKER_SIDE_RIGHT)
#define SPEAKER_7POINT1_SURROUND (SPEAKER_5POINT1 | SPEAKER_SIDE_LEFT | SPEAKER_SIDE_RIGHT)
#endif

typedef UINT32 XAUDIO2_PROCESSOR;
#define XAUDIO2_ANY_PROCESSOR 0xffffffff
#define XAUDIO2_DEFAULT_PROCESSOR XAUDIO2_ANY_PROCESSOR
#define XAUDIO2_USE_DEFAULT_PROCESSOR 0
#define Processor1 0x00000001

typedef enum XAUDIO2_FILTER_TYPE {
    LowPassFilter, BandPassFilter, HighPassFilter, NotchFilter, LowPassOnePoleFilter, HighPassOnePoleFilter
} XAUDIO2_FILTER_TYPE;
#define XAUDIO2_DEFAULT_FILTER_TYPE LowPassFilter
#define XAUDIO2_DEFAULT_FILTER_FREQUENCY XAUDIO2_MAX_FILTER_FREQUENCY
#define XAUDIO2_DEFAULT_FILTER_ONEOVERQ 1.0f

typedef enum XAUDIO2_DEVICE_ROLE {
    NotDefaultDevice = 0x0, DefaultConsoleDevice = 0x1, DefaultMultimediaDevice = 0x2, DefaultCommunicationsDevice = 0x4,
    DefaultGameDevice = 0x8, GlobalDefaultDevice = 0xf, InvalidDeviceRole = ~GlobalDefaultDevice
} XAUDIO2_DEVICE_ROLE;

#ifndef _AUDIO_STREAM_CATEGORY_DEFINED
#define _AUDIO_STREAM_CATEGORY_DEFINED
typedef enum _AUDIO_STREAM_CATEGORY {
    AudioCategory_Other = 0, AudioCategory_ForegroundOnlyMedia = 1, AudioCategory_BackgroundCapableMedia = 2, AudioCategory_Communications = 3,
    AudioCategory_Alerts = 4, AudioCategory_SoundEffects = 5, AudioCategory_GameEffects = 6, AudioCategory_GameMedia = 7,
    AudioCategory_GameChat = 8, AudioCategory_Speech = 9, AudioCategory_Movie = 10, AudioCategory_Media = 11
} AUDIO_STREAM_CATEGORY;
#endif

#pragma pack(push, 1)
typedef struct XAUDIO2_DEVICE_DETAILS {
    WCHAR DeviceID[256], DisplayName[256];
    XAUDIO2_DEVICE_ROLE Role;
    WAVEFORMATEXTENSIBLE OutputFormat;
} XAUDIO2_DEVICE_DETAILS;
typedef struct XAUDIO2_VOICE_DETAILS_7 { UINT32 CreationFlags, InputChannels, InputSampleRate; } XAUDIO2_VOICE_DETAILS_7;
typedef struct XAUDIO2_VOICE_DETAILS_8 { UINT32 CreationFlags, ActiveFlags, InputChannels, InputSampleRate; } XAUDIO2_VOICE_DETAILS_8;
typedef struct XAUDIO2_FILTER_PARAMETERS {
    XAUDIO2_FILTER_TYPE Type;
    float Frequency, OneOverQ;
} XAUDIO2_FILTER_PARAMETERS;
typedef struct XAUDIO2_BUFFER {
    UINT32 Flags, AudioBytes;
    const BYTE *pAudioData;
    UINT32 PlayBegin, PlayLength, LoopBegin, LoopLength, LoopCount;
    void *pContext;
} XAUDIO2_BUFFER;
typedef struct XAUDIO2_BUFFER_WMA {
    const UINT32 *pDecodedPacketCumulativeBytes;
    UINT32 PacketCount;
} XAUDIO2_BUFFER_WMA;
typedef struct XAUDIO2_VOICE_STATE {
    void *pCurrentBufferContext;
    UINT32 BuffersQueued;
    UINT64 SamplesPlayed;
} XAUDIO2_VOICE_STATE;
typedef struct XAUDIO2_EFFECT_DESCRIPTOR {
    IUnknown *pEffect;
    BOOL InitialState;
    UINT32 OutputChannels;
} XAUDIO2_EFFECT_DESCRIPTOR;
typedef struct XAUDIO2_EFFECT_CHAIN {
    UINT32 EffectCount;
    XAUDIO2_EFFECT_DESCRIPTOR *pEffectDescriptors;
} XAUDIO2_EFFECT_CHAIN;
typedef struct XAUDIO2_DEBUG_CONFIGURATION {
    UINT32 TraceMask, BreakMask;
    BOOL LogThreadID, LogFileline, LogFunctionName, LogTiming;
} XAUDIO2_DEBUG_CONFIGURATION;
typedef struct XAUDIO2_PERFORMANCE_DATA { /* 2.3 and later */
    UINT64 AudioCyclesSinceLastQuery, TotalCyclesSinceLastQuery;
    UINT32 MinimumCyclesPerQuantum, MaximumCyclesPerQuantum, MemoryUsageInBytes, CurrentLatencyInSamples, GlitchesSinceEngineStarted;
    UINT32 ActiveSourceVoiceCount, TotalSourceVoiceCount, ActiveSubmixVoiceCount, ActiveResamplerCount, ActiveMatrixMixCount;
    UINT32 ActiveXmaSourceVoices, ActiveXmaStreams;
} XAUDIO2_PERFORMANCE_DATA;
typedef struct XAUDIO2_PERFORMANCE_DATA_2 { /* before that */
    UINT64 AudioCyclesSinceLastQuery, TotalCyclesSinceLastQuery;
    UINT32 MinimumCyclesPerQuantum, MaximumCyclesPerQuantum, MemoryUsageInBytes, CurrentLatencyInSamples, GlitchesSinceEngineStarted;
    UINT32 ActiveSourceVoiceCount, TotalSourceVoiceCount, ActiveSubmixVoiceCount, TotalSubmixVoiceCount;
    UINT32 ActiveXmaSourceVoices, ActiveXmaStreams;
} XAUDIO2_PERFORMANCE_DATA_2;

/* An operation number 0 is XAUDIO2_COMMIT_NOW. C++ programs may leave the last arguments out. */
#ifdef __cplusplus
#define X2DEFAULT(x) = x
#else
#define X2DEFAULT(x)
#endif
#ifndef _In_
#define _In_
#endif

#define KIT_XAUDIO2_TYPES(v) \
    typedef interface IXAudio2Voice##v IXAudio2Voice##v; \
    typedef interface IXAudio2SourceVoice##v IXAudio2SourceVoice##v; \
    typedef interface IXAudio2SubmixVoice##v IXAudio2SubmixVoice##v; \
    typedef interface IXAudio2MasteringVoice##v IXAudio2MasteringVoice##v;
KIT_XAUDIO2_TYPES(_3)
KIT_XAUDIO2_TYPES(_7)
KIT_XAUDIO2_TYPES(_8)

typedef struct XAUDIO2_VOICE_SENDS_3 {
    UINT32 OutputCount;
    IXAudio2Voice_3 **pOutputVoices;
} XAUDIO2_VOICE_SENDS_3;
#define KIT_XAUDIO2_SENDS(v) \
    typedef struct XAUDIO2_SEND_DESCRIPTOR##v { \
        UINT32 Flags; \
        IXAudio2Voice##v *pOutputVoice; \
    } XAUDIO2_SEND_DESCRIPTOR##v; \
    typedef struct XAUDIO2_VOICE_SENDS##v { \
        UINT32 SendCount; \
        XAUDIO2_SEND_DESCRIPTOR##v *pSends; \
    } XAUDIO2_VOICE_SENDS##v;
KIT_XAUDIO2_SENDS(_7)
KIT_XAUDIO2_SENDS(_8)
#pragma pack(pop)

/* The callbacks of a program. 2.0 had OnVoiceProcessingPassStart without an argument. */
#undef INTERFACE
#define INTERFACE IXAudio2EngineCallback
DECLARE_INTERFACE(IXAudio2EngineCallback)
{
    STDMETHOD_(void, OnProcessingPassStart)(THIS) PURE;
    STDMETHOD_(void, OnProcessingPassEnd)(THIS) PURE;
    STDMETHOD_(void, OnCriticalError)(THIS_ HRESULT Error) PURE;
};
#undef INTERFACE
#define INTERFACE IXAudio2VoiceCallback
DECLARE_INTERFACE(IXAudio2VoiceCallback)
{
    STDMETHOD_(void, OnVoiceProcessingPassStart)(THIS_ UINT32 BytesRequired) PURE;
    STDMETHOD_(void, OnVoiceProcessingPassEnd)(THIS) PURE;
    STDMETHOD_(void, OnStreamEnd)(THIS) PURE;
    STDMETHOD_(void, OnBufferStart)(THIS_ void *pBufferContext) PURE;
    STDMETHOD_(void, OnBufferEnd)(THIS_ void *pBufferContext) PURE;
    STDMETHOD_(void, OnLoopEnd)(THIS_ void *pBufferContext) PURE;
    STDMETHOD_(void, OnVoiceError)(THIS_ void *pBufferContext, HRESULT Error) PURE;
};
#undef INTERFACE
typedef interface IXAudio2EngineCallback IXAudio2EngineCallback;
typedef interface IXAudio2VoiceCallback IXAudio2VoiceCallback;

/* The voices. They are not IUnknown: their tables begin with GetVoiceDetails. */
#define KIT_VOICE_BEGIN(v, d) \
    STDMETHOD_(void, GetVoiceDetails)(THIS_ XAUDIO2_VOICE_DETAILS##d *pVoiceDetails) PURE; \
    STDMETHOD(SetOutputVoices)(THIS_ const XAUDIO2_VOICE_SENDS##v *pSendList) PURE; \
    STDMETHOD(SetEffectChain)(THIS_ const XAUDIO2_EFFECT_CHAIN *pEffectChain) PURE; \
    STDMETHOD(EnableEffect)(THIS_ UINT32 EffectIndex, UINT32 OperationSet X2DEFAULT(XAUDIO2_COMMIT_NOW)) PURE; \
    STDMETHOD(DisableEffect)(THIS_ UINT32 EffectIndex, UINT32 OperationSet X2DEFAULT(XAUDIO2_COMMIT_NOW)) PURE; \
    STDMETHOD_(void, GetEffectState)(THIS_ UINT32 EffectIndex, BOOL *pEnabled) PURE; \
    STDMETHOD(SetEffectParameters)(THIS_ UINT32 EffectIndex, const void *pParameters, UINT32 ParametersByteSize, UINT32 OperationSet X2DEFAULT(XAUDIO2_COMMIT_NOW)) PURE; \
    STDMETHOD(GetEffectParameters)(THIS_ UINT32 EffectIndex, void *pParameters, UINT32 ParametersByteSize) PURE; \
    STDMETHOD(SetFilterParameters)(THIS_ const XAUDIO2_FILTER_PARAMETERS *pParameters, UINT32 OperationSet X2DEFAULT(XAUDIO2_COMMIT_NOW)) PURE; \
    STDMETHOD_(void, GetFilterParameters)(THIS_ XAUDIO2_FILTER_PARAMETERS *pParameters) PURE;
#define KIT_VOICE_OUTPUT_FILTER(v) /* from 2.4 on */ \
    STDMETHOD(SetOutputFilterParameters)(THIS_ IXAudio2Voice##v *pDestinationVoice, const XAUDIO2_FILTER_PARAMETERS *pParameters, UINT32 OperationSet X2DEFAULT(XAUDIO2_COMMIT_NOW)) PURE; \
    STDMETHOD_(void, GetOutputFilterParameters)(THIS_ IXAudio2Voice##v *pDestinationVoice, XAUDIO2_FILTER_PARAMETERS *pParameters) PURE;
#define KIT_VOICE_END(v) \
    STDMETHOD(SetVolume)(THIS_ float Volume, UINT32 OperationSet X2DEFAULT(XAUDIO2_COMMIT_NOW)) PURE; \
    STDMETHOD_(void, GetVolume)(THIS_ float *pVolume) PURE; \
    STDMETHOD(SetChannelVolumes)(THIS_ UINT32 Channels, const float *pVolumes, UINT32 OperationSet X2DEFAULT(XAUDIO2_COMMIT_NOW)) PURE; \
    STDMETHOD_(void, GetChannelVolumes)(THIS_ UINT32 Channels, float *pVolumes) PURE; \
    STDMETHOD(SetOutputMatrix)(THIS_ IXAudio2Voice##v *pDestinationVoice, UINT32 SourceChannels, UINT32 DestinationChannels, const float *pLevelMatrix, UINT32 OperationSet X2DEFAULT(XAUDIO2_COMMIT_NOW)) PURE; \
    STDMETHOD_(void, GetOutputMatrix)(THIS_ IXAudio2Voice##v *pDestinationVoice, UINT32 SourceChannels, UINT32 DestinationChannels, float *pLevelMatrix) PURE; \
    STDMETHOD_(void, DestroyVoice)(THIS) PURE;
#define KIT_SOURCE_BEGIN \
    STDMETHOD(Start)(THIS_ UINT32 Flags X2DEFAULT(0), UINT32 OperationSet X2DEFAULT(XAUDIO2_COMMIT_NOW)) PURE; \
    STDMETHOD(Stop)(THIS_ UINT32 Flags X2DEFAULT(0), UINT32 OperationSet X2DEFAULT(XAUDIO2_COMMIT_NOW)) PURE; \
    STDMETHOD(SubmitSourceBuffer)(THIS_ const XAUDIO2_BUFFER *pBuffer, const XAUDIO2_BUFFER_WMA *pBufferWMA X2DEFAULT(NULL)) PURE; \
    STDMETHOD(FlushSourceBuffers)(THIS) PURE; \
    STDMETHOD(Discontinuity)(THIS) PURE; \
    STDMETHOD(ExitLoop)(THIS_ UINT32 OperationSet X2DEFAULT(XAUDIO2_COMMIT_NOW)) PURE;
#define KIT_SOURCE_END \
    STDMETHOD(SetFrequencyRatio)(THIS_ float Ratio, UINT32 OperationSet X2DEFAULT(XAUDIO2_COMMIT_NOW)) PURE; \
    STDMETHOD_(void, GetFrequencyRatio)(THIS_ float *pRatio) PURE; \
    STDMETHOD(SetSourceSampleRate)(THIS_ UINT32 NewSourceSampleRate) PURE;
#define KIT_STATE_7 STDMETHOD_(void, GetState)(THIS_ XAUDIO2_VOICE_STATE *pVoiceState) PURE;
#define KIT_STATE_8 STDMETHOD_(void, GetState)(THIS_ XAUDIO2_VOICE_STATE *pVoiceState, UINT32 Flags X2DEFAULT(0)) PURE;

#ifdef __cplusplus
#define KIT_INHERITED(all)
#else
#define KIT_INHERITED(all) all
#endif

#define KIT_VOICE_3 KIT_VOICE_BEGIN(_3, _7) KIT_VOICE_END(_3)
#define KIT_VOICE_7 KIT_VOICE_BEGIN(_7, _7) KIT_VOICE_OUTPUT_FILTER(_7) KIT_VOICE_END(_7)
#define KIT_VOICE_8 KIT_VOICE_BEGIN(_8, _8) KIT_VOICE_OUTPUT_FILTER(_8) KIT_VOICE_END(_8)

#define INTERFACE IXAudio2Voice_3
DECLARE_INTERFACE(IXAudio2Voice_3) { KIT_VOICE_3 };
#undef INTERFACE
#define INTERFACE IXAudio2SourceVoice_3
DECLARE_INTERFACE_(IXAudio2SourceVoice_3, IXAudio2Voice_3) { KIT_INHERITED(KIT_VOICE_3) KIT_SOURCE_BEGIN KIT_STATE_7 KIT_SOURCE_END };
#undef INTERFACE
#define INTERFACE IXAudio2SubmixVoice_3
DECLARE_INTERFACE_(IXAudio2SubmixVoice_3, IXAudio2Voice_3) { KIT_INHERITED(KIT_VOICE_3) };
#undef INTERFACE
#define INTERFACE IXAudio2MasteringVoice_3
DECLARE_INTERFACE_(IXAudio2MasteringVoice_3, IXAudio2Voice_3) { KIT_INHERITED(KIT_VOICE_3) };
#undef INTERFACE

#define INTERFACE IXAudio2Voice_7
DECLARE_INTERFACE(IXAudio2Voice_7) { KIT_VOICE_7 };
#undef INTERFACE
#define INTERFACE IXAudio2SourceVoice_7
DECLARE_INTERFACE_(IXAudio2SourceVoice_7, IXAudio2Voice_7) { KIT_INHERITED(KIT_VOICE_7) KIT_SOURCE_BEGIN KIT_STATE_7 KIT_SOURCE_END };
#undef INTERFACE
#define INTERFACE IXAudio2SubmixVoice_7
DECLARE_INTERFACE_(IXAudio2SubmixVoice_7, IXAudio2Voice_7) { KIT_INHERITED(KIT_VOICE_7) };
#undef INTERFACE
#define INTERFACE IXAudio2MasteringVoice_7
DECLARE_INTERFACE_(IXAudio2MasteringVoice_7, IXAudio2Voice_7) { KIT_INHERITED(KIT_VOICE_7) };
#undef INTERFACE

#define INTERFACE IXAudio2Voice_8
DECLARE_INTERFACE(IXAudio2Voice_8) { KIT_VOICE_8 };
#undef INTERFACE
#define INTERFACE IXAudio2SourceVoice_8
DECLARE_INTERFACE_(IXAudio2SourceVoice_8, IXAudio2Voice_8) { KIT_INHERITED(KIT_VOICE_8) KIT_SOURCE_BEGIN KIT_STATE_8 KIT_SOURCE_END };
#undef INTERFACE
#define INTERFACE IXAudio2SubmixVoice_8
DECLARE_INTERFACE_(IXAudio2SubmixVoice_8, IXAudio2Voice_8) { KIT_INHERITED(KIT_VOICE_8) };
#undef INTERFACE
#define INTERFACE IXAudio2MasteringVoice_8
DECLARE_INTERFACE_(IXAudio2MasteringVoice_8, IXAudio2Voice_8)
{
    KIT_INHERITED(KIT_VOICE_8)
    STDMETHOD(GetChannelMask)(THIS_ DWORD *pChannelmask) PURE;
};
#undef INTERFACE

/* The engine. That of 2.0 to 2.3 gives and takes the ..._3 voices and sends in the same places. */
#define KIT_ENGINE_UNKNOWN \
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **ppvInterface) PURE; \
    STDMETHOD_(ULONG, AddRef)(THIS) PURE; \
    STDMETHOD_(ULONG, Release)(THIS) PURE;
#define KIT_ENGINE_VOICES(v) \
    STDMETHOD(RegisterForCallbacks)(THIS_ IXAudio2EngineCallback *pCallback) PURE; \
    STDMETHOD_(void, UnregisterForCallbacks)(THIS_ IXAudio2EngineCallback *pCallback) PURE; \
    STDMETHOD(CreateSourceVoice)(THIS_ IXAudio2SourceVoice##v **ppSourceVoice, const WAVEFORMATEX *pSourceFormat, UINT32 Flags X2DEFAULT(0), \
        float MaxFrequencyRatio X2DEFAULT(XAUDIO2_DEFAULT_FREQ_RATIO), IXAudio2VoiceCallback *pCallback X2DEFAULT(NULL), \
        const XAUDIO2_VOICE_SENDS##v *pSendList X2DEFAULT(NULL), const XAUDIO2_EFFECT_CHAIN *pEffectChain X2DEFAULT(NULL)) PURE; \
    STDMETHOD(CreateSubmixVoice)(THIS_ IXAudio2SubmixVoice##v **ppSubmixVoice, UINT32 InputChannels, UINT32 InputSampleRate, UINT32 Flags X2DEFAULT(0), \
        UINT32 ProcessingStage X2DEFAULT(0), const XAUDIO2_VOICE_SENDS##v *pSendList X2DEFAULT(NULL), const XAUDIO2_EFFECT_CHAIN *pEffectChain X2DEFAULT(NULL)) PURE;
#define KIT_ENGINE_END \
    STDMETHOD(StartEngine)(THIS) PURE; \
    STDMETHOD_(void, StopEngine)(THIS) PURE; \
    STDMETHOD(CommitChanges)(THIS_ UINT32 OperationSet) PURE; \
    STDMETHOD_(void, GetPerformanceData)(THIS_ XAUDIO2_PERFORMANCE_DATA *pPerfData) PURE; \
    STDMETHOD_(void, SetDebugConfiguration)(THIS_ const XAUDIO2_DEBUG_CONFIGURATION *pDebugConfiguration, void *pReserved X2DEFAULT(NULL)) PURE;

#define INTERFACE IXAudio2_7
DECLARE_INTERFACE_(IXAudio2_7, IUnknown)
{
    KIT_ENGINE_UNKNOWN
    STDMETHOD(GetDeviceCount)(THIS_ UINT32 *pCount) PURE;
    STDMETHOD(GetDeviceDetails)(THIS_ UINT32 Index, XAUDIO2_DEVICE_DETAILS *pDeviceDetails) PURE;
    STDMETHOD(Initialize)(THIS_ UINT32 Flags X2DEFAULT(0), XAUDIO2_PROCESSOR XAudio2Processor X2DEFAULT(XAUDIO2_DEFAULT_PROCESSOR)) PURE;
    KIT_ENGINE_VOICES(_7)
    STDMETHOD(CreateMasteringVoice)(THIS_ IXAudio2MasteringVoice_7 **ppMasteringVoice, UINT32 InputChannels X2DEFAULT(XAUDIO2_DEFAULT_CHANNELS),
        UINT32 InputSampleRate X2DEFAULT(XAUDIO2_DEFAULT_SAMPLERATE), UINT32 Flags X2DEFAULT(0), UINT32 DeviceIndex X2DEFAULT(0),
        const XAUDIO2_EFFECT_CHAIN *pEffectChain X2DEFAULT(NULL)) PURE;
    KIT_ENGINE_END
};
#undef INTERFACE
#define INTERFACE IXAudio2_8
DECLARE_INTERFACE_(IXAudio2_8, IUnknown)
{
    KIT_ENGINE_UNKNOWN
    KIT_ENGINE_VOICES(_8)
    STDMETHOD(CreateMasteringVoice)(THIS_ IXAudio2MasteringVoice_8 **ppMasteringVoice, UINT32 InputChannels X2DEFAULT(XAUDIO2_DEFAULT_CHANNELS),
        UINT32 InputSampleRate X2DEFAULT(XAUDIO2_DEFAULT_SAMPLERATE), UINT32 Flags X2DEFAULT(0), LPCWSTR szDeviceId X2DEFAULT(NULL),
        const XAUDIO2_EFFECT_CHAIN *pEffectChain X2DEFAULT(NULL), AUDIO_STREAM_CATEGORY StreamCategory X2DEFAULT(AudioCategory_GameEffects)) PURE;
    KIT_ENGINE_END
};
#undef INTERFACE
#define INTERFACE IXAudio2Extension
DECLARE_INTERFACE_(IXAudio2Extension, IUnknown)
{
    KIT_ENGINE_UNKNOWN
    STDMETHOD_(void, GetProcessingQuantum)(THIS_ UINT32 *quantumNumerator, UINT32 *quantumDenominator) PURE;
    STDMETHOD_(void, GetProcessor)(THIS_ XAUDIO2_PROCESSOR *processor) PURE;
};
#undef INTERFACE
typedef interface IXAudio2_7 IXAudio2_7;
typedef interface IXAudio2_8 IXAudio2_8;
typedef interface IXAudio2Extension IXAudio2Extension;

#if KIT_XAUDIO2_SDK
#define IXAudio2 IXAudio2_7
#define IID_IXAudio2 IID_IXAudio2_7
#define IXAudio2Voice IXAudio2Voice_7
#define IXAudio2SourceVoice IXAudio2SourceVoice_7
#define IXAudio2SubmixVoice IXAudio2SubmixVoice_7
#define IXAudio2MasteringVoice IXAudio2MasteringVoice_7
#define XAUDIO2_SEND_DESCRIPTOR XAUDIO2_SEND_DESCRIPTOR_7
#define XAUDIO2_VOICE_SENDS XAUDIO2_VOICE_SENDS_7
#define XAUDIO2_VOICE_DETAILS XAUDIO2_VOICE_DETAILS_7
#else
#define IXAudio2 IXAudio2_8
#define IID_IXAudio2 IID_IXAudio2_9
#define IXAudio2Voice IXAudio2Voice_8
#define IXAudio2SourceVoice IXAudio2SourceVoice_8
#define IXAudio2SubmixVoice IXAudio2SubmixVoice_8
#define IXAudio2MasteringVoice IXAudio2MasteringVoice_8
#define XAUDIO2_SEND_DESCRIPTOR XAUDIO2_SEND_DESCRIPTOR_8
#define XAUDIO2_VOICE_SENDS XAUDIO2_VOICE_SENDS_8
#define XAUDIO2_VOICE_DETAILS XAUDIO2_VOICE_DETAILS_8
#endif

/* What xaudio2_8.dll and xaudio2_9.dll export. */
HRESULT WINAPI kit_XAudio2Create(IXAudio2_8 **ppXAudio2, UINT32 Flags, XAUDIO2_PROCESSOR XAudio2Processor);
HRESULT WINAPI XAudio2CreateWithVersionInfo(IXAudio2_8 **ppXAudio2, UINT32 Flags, XAUDIO2_PROCESSOR XAudio2Processor, DWORD ntddiVersion);
/* The SDK's header made the object with CoCreateInstance; this does the same for 2.7. */
HRESULT WINAPI kit_XAudio2Create_7(IXAudio2_7 **ppXAudio2, UINT32 Flags, XAUDIO2_PROCESSOR XAudio2Processor);
#if KIT_XAUDIO2_SDK
#define KIT_XAUDIO2_CREATE kit_XAudio2Create_7
#else
#define KIT_XAUDIO2_CREATE kit_XAudio2Create
#endif

RR95_EXTERN_C_END

#ifdef __cplusplus
inline HRESULT XAudio2Create(IXAudio2 **ppXAudio2, UINT32 Flags = 0, XAUDIO2_PROCESSOR XAudio2Processor = XAUDIO2_DEFAULT_PROCESSOR)
{
    return KIT_XAUDIO2_CREATE(ppXAudio2, Flags, XAudio2Processor);
}
#include <math.h>
inline float XAudio2DecibelsToAmplitudeRatio(float Decibels) { return powf(10.0f, Decibels / 20.0f); }
inline float XAudio2AmplitudeRatioToDecibels(float Volume) { return Volume == 0 ? -3.402823466e+38f : 20.0f * log10f(Volume); }
inline float XAudio2SemitonesToFrequencyRatio(float Semitones) { return powf(2.0f, Semitones / 12.0f); }
inline float XAudio2FrequencyRatioToSemitones(float FrequencyRatio) { return 39.86313713864835f * log10f(FrequencyRatio); }
inline float XAudio2CutoffFrequencyToRadians(float CutoffFrequency, UINT32 SampleRate)
{
    if ((UINT32)(CutoffFrequency * 6.0f) >= SampleRate) return XAUDIO2_MAX_FILTER_FREQUENCY;
    return 2.0f * sinf(3.14159265358979323846f * CutoffFrequency / SampleRate);
}
inline float XAudio2RadiansToCutoffFrequency(float Radians, float SampleRate) { return SampleRate * asinf(Radians / 2.0f) / 3.14159265358979323846f; }
inline float XAudio2CutoffFrequencyToOnePoleCoefficient(float CutoffFrequency, UINT32 SampleRate)
{
    if ((UINT32)CutoffFrequency >= SampleRate) return XAUDIO2_MAX_FILTER_FREQUENCY;
    return 1.0f - powf(1.0f - 2.0f * CutoffFrequency / SampleRate, 2.0f);
}
#else
#define XAudio2Create KIT_XAUDIO2_CREATE
#endif

#endif
