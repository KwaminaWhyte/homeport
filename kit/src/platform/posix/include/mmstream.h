/* Multimedia streaming (DirectShow), from Microsoft's documentation: a program asks for each picture of a film, on a
 * DirectDraw surface of its own. See kit/src/dshow/film_stream.cpp for what is there. */
#ifndef __mmstream_h__
#define __mmstream_h__

#include <objbase.h>

RR95_EXTERN_C_BEGIN

typedef GUID MSPID;
#ifdef __cplusplus
typedef const MSPID &REFMSPID;
#else
typedef const MSPID *REFMSPID;
#endif
typedef LONGLONG STREAM_TIME;
typedef enum { STREAMTYPE_READ = 0, STREAMTYPE_WRITE = 1, STREAMTYPE_TRANSFORM = 2 } STREAM_TYPE;
typedef enum { STREAMSTATE_STOP = 0, STREAMSTATE_RUN = 1 } STREAM_STATE;
DEFINE_GUID(MSPID_PrimaryVideo, 0xA35FF56A, 0x9FDA, 0x11D0, 0x8F, 0xDF, 0x00, 0xC0, 0x4F, 0xD9, 0x18, 0x9D);
DEFINE_GUID(MSPID_PrimaryAudio, 0xA35FF56B, 0x9FDA, 0x11D0, 0x8F, 0xDF, 0x00, 0xC0, 0x4F, 0xD9, 0x18, 0x9D);
DEFINE_GUID(IID_IMultiMediaStream, 0xB502D1BC, 0x9A57, 0x11D0, 0x8F, 0xDE, 0x00, 0xC0, 0x4F, 0xD9, 0x18, 0x9D);
DEFINE_GUID(IID_IMediaStream, 0xB502D1BD, 0x9A57, 0x11D0, 0x8F, 0xDE, 0x00, 0xC0, 0x4F, 0xD9, 0x18, 0x9D);
DEFINE_GUID(IID_IStreamSample, 0xB502D1BE, 0x9A57, 0x11D0, 0x8F, 0xDE, 0x00, 0xC0, 0x4F, 0xD9, 0x18, 0x9D);
#define MS_S_PENDING ((HRESULT)0x00040001)
#define MS_S_NOUPDATE ((HRESULT)0x00040002)
#define MS_S_ENDOFSTREAM ((HRESULT)0x00040003)
#define MS_E_SAMPLEALLOC ((HRESULT)0x80040401)
#define MS_E_PURPOSEID ((HRESULT)0x80040402)
#define MS_E_NOSTREAM ((HRESULT)0x80040403)
#define MS_E_NOSEEKING ((HRESULT)0x80040404)
#define MS_E_INCOMPATIBLE ((HRESULT)0x80040405)
#define MS_E_BUSY ((HRESULT)0x80040406)
#define MS_E_NOTINIT ((HRESULT)0x80040407)
#define MS_E_SOURCEALREADYDEFINED ((HRESULT)0x80040408)
#define MS_E_INVALIDSTREAMTYPE ((HRESULT)0x80040409)
#define MS_E_NOTRUNNING ((HRESULT)0x8004040A)
#define MMSSF_HASCLOCK 0x1
#define MMSSF_SUPPORTSEEK 0x2
#define MMSSF_ASYNCHRONOUS 0x4
#define SSUPDATE_ASYNC 0x1
#define SSUPDATE_CONTINUOUS 0x2
#define COMPSTAT_NOUPDATEOK 0x1
#define COMPSTAT_WAIT 0x2
#define COMPSTAT_ABORT 0x4
typedef struct IMultiMediaStream IMultiMediaStream;
typedef struct IMediaStream IMediaStream;
typedef struct IStreamSample IStreamSample;
#ifndef RR95_PAPCFUNC
#define RR95_PAPCFUNC
typedef void (CALLBACK *PAPCFUNC)(ULONG_PTR);
#endif

#undef INTERFACE
#define INTERFACE IMultiMediaStream
DECLARE_INTERFACE_(IMultiMediaStream, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetInformation)(THIS_ DWORD *flags, STREAM_TYPE *type) PURE;
    STDMETHOD(GetMediaStream)(THIS_ REFMSPID id, IMediaStream **stream) PURE;
    STDMETHOD(EnumMediaStreams)(THIS_ long index, IMediaStream **stream) PURE;
    STDMETHOD(GetState)(THIS_ STREAM_STATE *state) PURE;
    STDMETHOD(SetState)(THIS_ STREAM_STATE state) PURE;
    STDMETHOD(GetTime)(THIS_ STREAM_TIME *time) PURE;
    STDMETHOD(GetDuration)(THIS_ STREAM_TIME *duration) PURE;
    STDMETHOD(Seek)(THIS_ STREAM_TIME time) PURE;
    STDMETHOD(GetEndOfStreamEventHandle)(THIS_ HANDLE *event) PURE;
};

#undef INTERFACE
#define INTERFACE IMediaStream
DECLARE_INTERFACE_(IMediaStream, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetMultiMediaStream)(THIS_ IMultiMediaStream **stream) PURE;
    STDMETHOD(GetInformation)(THIS_ MSPID *id, STREAM_TYPE *type) PURE;
    STDMETHOD(SetSameFormat)(THIS_ IMediaStream *like, DWORD flags) PURE;
    STDMETHOD(AllocateSample)(THIS_ DWORD flags, IStreamSample **sample) PURE;
    STDMETHOD(CreateSharedSample)(THIS_ IStreamSample *existing, DWORD flags, IStreamSample **sample) PURE;
    STDMETHOD(SendEndOfStream)(THIS_ DWORD flags) PURE;
};

#undef INTERFACE
#define INTERFACE IStreamSample
DECLARE_INTERFACE_(IStreamSample, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetMediaStream)(THIS_ IMediaStream **stream) PURE;
    STDMETHOD(GetSampleTimes)(THIS_ STREAM_TIME *start, STREAM_TIME *end, STREAM_TIME *current) PURE;
    STDMETHOD(SetSampleTimes)(THIS_ const STREAM_TIME *start, const STREAM_TIME *end) PURE;
    STDMETHOD(Update)(THIS_ DWORD flags, HANDLE event, PAPCFUNC callback, DWORD_PTR context) PURE;
    STDMETHOD(CompletionStatus)(THIS_ DWORD flags, DWORD milliseconds) PURE;
};

RR95_EXTERN_C_END

#endif
