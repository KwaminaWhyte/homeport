/* Sound straight to a device (WASAPI), from Microsoft's documentation. */
#ifndef KIT_AUDIOCLIENT_H
#define KIT_AUDIOCLIENT_H

#include <mmsystem.h>
#include <objbase.h>

typedef LONGLONG REFERENCE_TIME; /* 100 nanoseconds */
typedef enum { AUDCLNT_SHAREMODE_SHARED, AUDCLNT_SHAREMODE_EXCLUSIVE } AUDCLNT_SHAREMODE;

#define AUDCLNT_STREAMFLAGS_LOOPBACK 0x00020000
#define AUDCLNT_STREAMFLAGS_EVENTCALLBACK 0x00040000
#define AUDCLNT_STREAMFLAGS_NOPERSIST 0x00080000
#define AUDCLNT_STREAMFLAGS_RATEADJUST 0x00100000
#define AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY 0x08000000
#define AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM 0x80000000
#define AUDCLNT_BUFFERFLAGS_SILENT 0x2

#define AUDCLNT_ERR(n) ((HRESULT)(0x88890000 | (n)))
#define AUDCLNT_E_NOT_INITIALIZED AUDCLNT_ERR(0x001)
#define AUDCLNT_E_ALREADY_INITIALIZED AUDCLNT_ERR(0x002)
#define AUDCLNT_E_WRONG_ENDPOINT_TYPE AUDCLNT_ERR(0x003)
#define AUDCLNT_E_NOT_STOPPED AUDCLNT_ERR(0x005)
#define AUDCLNT_E_BUFFER_TOO_LARGE AUDCLNT_ERR(0x006)
#define AUDCLNT_E_OUT_OF_ORDER AUDCLNT_ERR(0x007)
#define AUDCLNT_E_UNSUPPORTED_FORMAT AUDCLNT_ERR(0x008)
#define AUDCLNT_E_INVALID_SIZE AUDCLNT_ERR(0x009)
#define AUDCLNT_E_EXCLUSIVE_MODE_NOT_ALLOWED AUDCLNT_ERR(0x00e)
#define AUDCLNT_E_ENDPOINT_CREATE_FAILED AUDCLNT_ERR(0x00f)
#define AUDCLNT_E_EVENTHANDLE_NOT_EXPECTED AUDCLNT_ERR(0x011)
#define AUDCLNT_E_EVENTHANDLE_NOT_SET AUDCLNT_ERR(0x014)
#define AUDCLNT_E_INVALID_DEVICE_PERIOD AUDCLNT_ERR(0x020)

DEFINE_GUID(IID_IAudioClient, 0x1cb9ad4c, 0xdbfa, 0x4c32, 0xb1, 0x78, 0xc2, 0xf5, 0x68, 0xa7, 0x03, 0xb2);
DEFINE_GUID(IID_IAudioClient2, 0x726778cd, 0xf60a, 0x4eda, 0x82, 0xde, 0xe4, 0x76, 0x10, 0xcd, 0x78, 0xaa);
DEFINE_GUID(IID_IAudioClient3, 0x7ed4ee07, 0x8e67, 0x4cd4, 0x8c, 0x1a, 0x2b, 0x7a, 0x59, 0x87, 0xad, 0x42);
DEFINE_GUID(IID_IAudioRenderClient, 0xf294acfc, 0x3146, 0x4483, 0xa7, 0xbf, 0xad, 0xdc, 0xa7, 0xc2, 0x60, 0xe2);
DEFINE_GUID(IID_IAudioClock, 0xcd63314f, 0x3fba, 0x4a1b, 0x81, 0x2c, 0xef, 0x96, 0x35, 0x87, 0x28, 0xe7);
DEFINE_GUID(IID_ISimpleAudioVolume, 0x87ce5498, 0x68d6, 0x44e5, 0x92, 0x15, 0x6d, 0xa4, 0x7e, 0xf8, 0x83, 0xd8);

#ifdef __cplusplus
struct IAudioClient : IUnknown {
    STDMETHOD(Initialize)(AUDCLNT_SHAREMODE mode, DWORD flags, REFERENCE_TIME duration, REFERENCE_TIME period, const WAVEFORMATEX *format, const GUID *session) PURE;
    STDMETHOD(GetBufferSize)(UINT32 *frames) PURE;
    STDMETHOD(GetStreamLatency)(REFERENCE_TIME *latency) PURE;
    STDMETHOD(GetCurrentPadding)(UINT32 *frames) PURE;
    STDMETHOD(IsFormatSupported)(AUDCLNT_SHAREMODE mode, const WAVEFORMATEX *format, WAVEFORMATEX **closest) PURE;
    STDMETHOD(GetMixFormat)(WAVEFORMATEX **format) PURE;
    STDMETHOD(GetDevicePeriod)(REFERENCE_TIME *usual, REFERENCE_TIME *least) PURE;
    STDMETHOD(Start)() PURE;
    STDMETHOD(Stop)() PURE;
    STDMETHOD(Reset)() PURE;
    STDMETHOD(SetEventHandle)(HANDLE event) PURE;
    STDMETHOD(GetService)(REFIID iid, void **out) PURE;
};
struct IAudioClient2 : IAudioClient {
    STDMETHOD(IsOffloadCapable)(int category, BOOL *capable) PURE;
    STDMETHOD(SetClientProperties)(const void *properties) PURE; /* an AudioClientProperties */
    STDMETHOD(GetBufferSizeLimits)(const WAVEFORMATEX *format, BOOL event, REFERENCE_TIME *least, REFERENCE_TIME *most) PURE;
};
struct IAudioClient3 : IAudioClient2 {
    STDMETHOD(GetSharedModeEnginePeriod)(const WAVEFORMATEX *format, UINT32 *usual, UINT32 *step, UINT32 *least, UINT32 *most) PURE;
    STDMETHOD(GetCurrentSharedModeEnginePeriod)(WAVEFORMATEX **format, UINT32 *frames) PURE;
    STDMETHOD(InitializeSharedAudioStream)(DWORD flags, UINT32 period, const WAVEFORMATEX *format, const GUID *session) PURE;
};
struct IAudioRenderClient : IUnknown {
    STDMETHOD(GetBuffer)(UINT32 frames, BYTE **data) PURE;
    STDMETHOD(ReleaseBuffer)(UINT32 frames, DWORD flags) PURE;
};
struct IAudioClock : IUnknown {
    STDMETHOD(GetFrequency)(UINT64 *frequency) PURE;
    STDMETHOD(GetPosition)(UINT64 *position, UINT64 *when) PURE;
    STDMETHOD(GetCharacteristics)(DWORD *characteristics) PURE;
};
struct ISimpleAudioVolume : IUnknown {
    STDMETHOD(SetMasterVolume)(float level, const GUID *event) PURE;
    STDMETHOD(GetMasterVolume)(float *level) PURE;
    STDMETHOD(SetMute)(BOOL mute, const GUID *event) PURE;
    STDMETHOD(GetMute)(BOOL *mute) PURE;
};
#endif
#endif
