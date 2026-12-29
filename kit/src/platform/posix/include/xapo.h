/* Audio processing objects, the effects of XAudio2, from Microsoft's documentation. */
#ifndef __XAPO_INCLUDED__
#define __XAPO_INCLUDED__

#include <objbase.h>
#include <mmreg.h>

RR95_EXTERN_C_BEGIN

/* The DirectX SDK's numbers, and those of Windows 8 and later. The tables are the same. */
DEFINE_GUID(IID_IXAPO_7, 0xa90bc001, 0xe897, 0xe897, 0x55, 0xe4, 0x9e, 0x47, 0x00, 0x00, 0x00, 0x00);
DEFINE_GUID(IID_IXAPOParameters_7, 0xa90bc001, 0xe897, 0xe897, 0x55, 0xe4, 0x9e, 0x47, 0x00, 0x00, 0x00, 0x01);
DEFINE_GUID(IID_IXAPO_8, 0xa410b984, 0x9839, 0x4819, 0xa0, 0xbe, 0x28, 0x56, 0xae, 0x6b, 0x3a, 0xdb);
DEFINE_GUID(IID_IXAPOParameters_8, 0x26d95c66, 0x80f2, 0x499a, 0xad, 0x54, 0x5a, 0xe7, 0xf0, 0x1c, 0x6d, 0x98);
#if defined(_WIN32_WINNT) && _WIN32_WINNT < 0x0602
#define IID_IXAPO IID_IXAPO_7
#define IID_IXAPOParameters IID_IXAPOParameters_7
#else
#define IID_IXAPO IID_IXAPO_8
#define IID_IXAPOParameters IID_IXAPOParameters_8
#endif

#define FACILITY_XAPO 0x897
#define XAPO_E_FORMAT_UNSUPPORTED ((HRESULT)0x88970001L)
#define XAPO_MIN_FRAMERATE 1000
#define XAPO_MAX_FRAMERATE 200000
#define XAPO_MIN_CHANNELS 1
#define XAPO_MAX_CHANNELS 64
#define XAPO_REGISTRATION_STRING_LENGTH 256
#define XAPO_FLAG_CHANNELS_MUST_MATCH 0x00000001
#define XAPO_FLAG_FRAMERATE_MUST_MATCH 0x00000002
#define XAPO_FLAG_BITSPERSAMPLE_MUST_MATCH 0x00000004
#define XAPO_FLAG_BUFFERCOUNT_MUST_MATCH 0x00000008
#define XAPO_FLAG_INPLACE_SUPPORTED 0x00000010
#define XAPO_FLAG_INPLACE_REQUIRED 0x00000020

typedef enum XAPO_BUFFER_FLAGS { XAPO_BUFFER_SILENT, XAPO_BUFFER_VALID } XAPO_BUFFER_FLAGS;

#pragma pack(push, 1)
typedef struct XAPO_REGISTRATION_PROPERTIES {
    CLSID clsid;
    WCHAR FriendlyName[XAPO_REGISTRATION_STRING_LENGTH], CopyrightInfo[XAPO_REGISTRATION_STRING_LENGTH];
    UINT32 MajorVersion, MinorVersion, Flags;
    UINT32 MinInputBufferCount, MaxInputBufferCount, MinOutputBufferCount, MaxOutputBufferCount;
} XAPO_REGISTRATION_PROPERTIES;
typedef struct XAPO_LOCKFORPROCESS_BUFFER_PARAMETERS {
    const WAVEFORMATEX *pFormat;
    UINT32 MaxFrameCount;
} XAPO_LOCKFORPROCESS_BUFFER_PARAMETERS, XAPO_LOCKFORPROCESS_PARAMETERS;
typedef struct XAPO_PROCESS_BUFFER_PARAMETERS {
    void *pBuffer;
    XAPO_BUFFER_FLAGS BufferFlags;
    UINT32 ValidFrameCount;
} XAPO_PROCESS_BUFFER_PARAMETERS;
#pragma pack(pop)

#undef INTERFACE
#define INTERFACE IXAPO
DECLARE_INTERFACE_(IXAPO, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **ppInterface) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetRegistrationProperties)(THIS_ XAPO_REGISTRATION_PROPERTIES **ppRegistrationProperties) PURE;
    STDMETHOD(IsInputFormatSupported)(THIS_ const WAVEFORMATEX *pOutputFormat, const WAVEFORMATEX *pRequestedInputFormat, WAVEFORMATEX **ppSupportedInputFormat) PURE;
    STDMETHOD(IsOutputFormatSupported)(THIS_ const WAVEFORMATEX *pInputFormat, const WAVEFORMATEX *pRequestedOutputFormat, WAVEFORMATEX **ppSupportedOutputFormat) PURE;
    STDMETHOD(Initialize)(THIS_ const void *pData, UINT32 DataByteSize) PURE;
    STDMETHOD_(void, Reset)(THIS) PURE;
    STDMETHOD(LockForProcess)(THIS_ UINT32 InputLockedParameterCount, const XAPO_LOCKFORPROCESS_BUFFER_PARAMETERS *pInputLockedParameters,
        UINT32 OutputLockedParameterCount, const XAPO_LOCKFORPROCESS_BUFFER_PARAMETERS *pOutputLockedParameters) PURE;
    STDMETHOD_(void, UnlockForProcess)(THIS) PURE;
    STDMETHOD_(void, Process)(THIS_ UINT32 InputProcessParameterCount, const XAPO_PROCESS_BUFFER_PARAMETERS *pInputProcessParameters,
        UINT32 OutputProcessParameterCount, XAPO_PROCESS_BUFFER_PARAMETERS *pOutputProcessParameters, BOOL IsEnabled) PURE;
    STDMETHOD_(UINT32, CalcInputFrames)(THIS_ UINT32 OutputFrameCount) PURE;
    STDMETHOD_(UINT32, CalcOutputFrames)(THIS_ UINT32 InputFrameCount) PURE;
};
#undef INTERFACE
#define INTERFACE IXAPOParameters
DECLARE_INTERFACE_(IXAPOParameters, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **ppInterface) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD_(void, SetParameters)(THIS_ const void *pParameters, UINT32 ParameterByteSize) PURE;
    STDMETHOD_(void, GetParameters)(THIS_ void *pParameters, UINT32 ParameterByteSize) PURE;
};
#undef INTERFACE
typedef interface IXAPO IXAPO;
typedef interface IXAPOParameters IXAPOParameters;

#define XAPOAlloc CoTaskMemAlloc
#define XAPOFree CoTaskMemFree

RR95_EXTERN_C_END

#endif
