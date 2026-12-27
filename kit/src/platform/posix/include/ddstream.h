#ifndef __ddstream_h__
#define __ddstream_h__

#include <mmstream.h>
#include <ddraw.h>

RR95_EXTERN_C_BEGIN

DEFINE_GUID(IID_IDirectDrawMediaStream, 0xF4104FCE, 0x9A70, 0x11D0, 0x8F, 0xDE, 0x00, 0xC0, 0x4F, 0xD9, 0x18, 0x9D);
DEFINE_GUID(IID_IDirectDrawStreamSample, 0xF4104FCF, 0x9A70, 0x11D0, 0x8F, 0xDE, 0x00, 0xC0, 0x4F, 0xD9, 0x18, 0x9D);
typedef struct IDirectDrawMediaStream IDirectDrawMediaStream;
typedef struct IDirectDrawStreamSample IDirectDrawStreamSample;

#undef INTERFACE
#define INTERFACE IDirectDrawMediaStream
DECLARE_INTERFACE_(IDirectDrawMediaStream, IMediaStream)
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
    STDMETHOD(GetFormat)(THIS_ DDSURFACEDESC *current, IDirectDrawPalette **palette, DDSURFACEDESC *desired,
        DWORD *flags) PURE;
    STDMETHOD(SetFormat)(THIS_ const DDSURFACEDESC *desc, IDirectDrawPalette *palette) PURE;
    STDMETHOD(GetDirectDraw)(THIS_ IDirectDraw **dd) PURE;
    STDMETHOD(SetDirectDraw)(THIS_ IDirectDraw *dd) PURE;
    STDMETHOD(CreateSample)(THIS_ IDirectDrawSurface *surface, const RECT *rect, DWORD flags,
        IDirectDrawStreamSample **sample) PURE;
    STDMETHOD(GetTimePerFrame)(THIS_ STREAM_TIME *time) PURE;
};

#undef INTERFACE
#define INTERFACE IDirectDrawStreamSample
DECLARE_INTERFACE_(IDirectDrawStreamSample, IStreamSample)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetMediaStream)(THIS_ IMediaStream **stream) PURE;
    STDMETHOD(GetSampleTimes)(THIS_ STREAM_TIME *start, STREAM_TIME *end, STREAM_TIME *current) PURE;
    STDMETHOD(SetSampleTimes)(THIS_ const STREAM_TIME *start, const STREAM_TIME *end) PURE;
    STDMETHOD(Update)(THIS_ DWORD flags, HANDLE event, PAPCFUNC callback, DWORD_PTR context) PURE;
    STDMETHOD(CompletionStatus)(THIS_ DWORD flags, DWORD milliseconds) PURE;
    STDMETHOD(GetSurface)(THIS_ IDirectDrawSurface **surface, RECT *rect) PURE;
    STDMETHOD(SetRect)(THIS_ const RECT *rect) PURE;
};

RR95_EXTERN_C_END

#endif
