/* The four simple effects of XAPOFX1_x.dll and of xaudio2_8.dll and later, from Microsoft's documentation. */
#ifndef __XAPOFX_INCLUDED__
#define __XAPOFX_INCLUDED__

#include <xapo.h>

RR95_EXTERN_C_BEGIN

DEFINE_GUID(CLSID_FXEQ_7, 0xa90bc001, 0xe897, 0xe897, 0x74, 0x39, 0x43, 0x55, 0x00, 0x00, 0x00, 0x00);
DEFINE_GUID(CLSID_FXMasteringLimiter_7, 0xa90bc001, 0xe897, 0xe897, 0x74, 0x39, 0x43, 0x55, 0x00, 0x00, 0x00, 0x01);
DEFINE_GUID(CLSID_FXReverb_7, 0xa90bc001, 0xe897, 0xe897, 0x74, 0x39, 0x43, 0x55, 0x00, 0x00, 0x00, 0x02);
DEFINE_GUID(CLSID_FXEcho_7, 0xa90bc001, 0xe897, 0xe897, 0x74, 0x39, 0x43, 0x55, 0x00, 0x00, 0x00, 0x03);
DEFINE_GUID(CLSID_FXEQ_8, 0xf5e01117, 0xd6c4, 0x485a, 0xa3, 0xf5, 0x69, 0x51, 0x96, 0xf3, 0xdb, 0xfa);
DEFINE_GUID(CLSID_FXMasteringLimiter_8, 0xc4137916, 0x2be1, 0x46fd, 0x85, 0x99, 0x44, 0x15, 0x36, 0xf4, 0x98, 0x56);
DEFINE_GUID(CLSID_FXReverb_8, 0x7d9aca56, 0xcb68, 0x4807, 0xb6, 0x32, 0xb1, 0x37, 0x35, 0x2e, 0x85, 0x96);
DEFINE_GUID(CLSID_FXEcho_8, 0x5039d740, 0xf736, 0x449a, 0x84, 0xd3, 0xa5, 0x62, 0x02, 0x55, 0x7b, 0x87);
#if defined(_WIN32_WINNT) && _WIN32_WINNT < 0x0602
#define KIT_XAPOFX(name) name##_7
#else
#define KIT_XAPOFX(name) name##_8
#endif
#define CLSID_FXEQ KIT_XAPOFX(CLSID_FXEQ)
#define CLSID_FXMasteringLimiter KIT_XAPOFX(CLSID_FXMasteringLimiter)
#define CLSID_FXReverb KIT_XAPOFX(CLSID_FXReverb)
#define CLSID_FXEcho KIT_XAPOFX(CLSID_FXEcho)

#pragma pack(push, 1)
typedef struct FXEQ_PARAMETERS {
    float FrequencyCenter0, Gain0, Bandwidth0, FrequencyCenter1, Gain1, Bandwidth1;
    float FrequencyCenter2, Gain2, Bandwidth2, FrequencyCenter3, Gain3, Bandwidth3;
} FXEQ_PARAMETERS;
typedef struct FXMASTERINGLIMITER_PARAMETERS { UINT32 Release, Loudness; } FXMASTERINGLIMITER_PARAMETERS;
typedef struct FXREVERB_PARAMETERS { float Diffusion, RoomSize; } FXREVERB_PARAMETERS;
typedef struct FXECHO_INITDATA { float MaxDelay; } FXECHO_INITDATA;
typedef struct FXECHO_PARAMETERS { float WetDryMix, Feedback, Delay; } FXECHO_PARAMETERS;
#pragma pack(pop)

#define FXEQ_MIN_FRAMERATE 22000
#define FXEQ_MAX_FRAMERATE 48000
#define FXEQ_MIN_FREQUENCY_CENTER 20.0f
#define FXEQ_MAX_FREQUENCY_CENTER 20000.0f
#define FXEQ_DEFAULT_FREQUENCY_CENTER_0 100.0f
#define FXEQ_DEFAULT_FREQUENCY_CENTER_1 800.0f
#define FXEQ_DEFAULT_FREQUENCY_CENTER_2 2000.0f
#define FXEQ_DEFAULT_FREQUENCY_CENTER_3 10000.0f
#define FXEQ_MIN_GAIN 0.126f
#define FXEQ_MAX_GAIN 7.94f
#define FXEQ_DEFAULT_GAIN 1.0f
#define FXEQ_MIN_BANDWIDTH 0.1f
#define FXEQ_MAX_BANDWIDTH 2.0f
#define FXEQ_DEFAULT_BANDWIDTH 1.0f
#define FXMASTERINGLIMITER_MIN_RELEASE 1
#define FXMASTERINGLIMITER_MAX_RELEASE 20
#define FXMASTERINGLIMITER_DEFAULT_RELEASE 6
#define FXMASTERINGLIMITER_MIN_LOUDNESS 1
#define FXMASTERINGLIMITER_MAX_LOUDNESS 1800
#define FXMASTERINGLIMITER_DEFAULT_LOUDNESS 1000
#define FXREVERB_MIN_DIFFUSION 0.0f
#define FXREVERB_MAX_DIFFUSION 1.0f
#define FXREVERB_DEFAULT_DIFFUSION 0.9f
#define FXREVERB_MIN_ROOMSIZE 0.0001f
#define FXREVERB_MAX_ROOMSIZE 1.0f
#define FXREVERB_DEFAULT_ROOMSIZE 0.6f
#define FXECHO_MIN_WETDRYMIX 0.0f
#define FXECHO_MAX_WETDRYMIX 1.0f
#define FXECHO_DEFAULT_WETDRYMIX 0.5f
#define FXECHO_MIN_FEEDBACK 0.0f
#define FXECHO_MAX_FEEDBACK 1.0f
#define FXECHO_DEFAULT_FEEDBACK 0.5f
#define FXECHO_MIN_DELAY 1.0f
#define FXECHO_MAX_DELAY 2000.0f
#define FXECHO_DEFAULT_DELAY 500.0f

/* The DLLs of the SDK had only the first two arguments. */
#ifdef __cplusplus
HRESULT __cdecl CreateFX(REFCLSID clsid, IUnknown **pEffect, const void *pInitData = NULL, UINT32 InitDataByteSize = 0);
#else
HRESULT __cdecl CreateFX(REFCLSID clsid, IUnknown **pEffect, const void *pInitData, UINT32 InitDataByteSize);
#endif

RR95_EXTERN_C_END

#endif
