/* Multimedia streaming (DirectShow), from Microsoft's documentation. The kit has no DirectShow filters:
 * CoCreateInstance reports the class as not registered, as on a Windows without them. */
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
#define MS_S_PENDING MAKE_HRESULT(0, FACILITY_ITF, 0x401)
#define MS_S_ENDOFSTREAM MAKE_HRESULT(0, FACILITY_ITF, 0x403)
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
