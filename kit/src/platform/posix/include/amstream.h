#ifndef __amstream_h__
#define __amstream_h__

#include <mmstream.h>
#include <ddraw.h>
#include <DShow.h>

RR95_EXTERN_C_BEGIN

#define AMMSF_NOGRAPHTHREAD 0x00000001 /* Initialize */
#define AMMSF_ADDDEFAULTRENDERER 0x00000001 /* AddMediaStream */
#define AMMSF_CREATEPEER 0x00000002
#define AMMSF_STOPIFNOSAMPLES 0x00000004
#define AMMSF_NOSTALL 0x00000008
#define AMMSF_RENDERTYPEMASK 0x00000003 /* OpenFile and Render */
#define AMMSF_RENDERTOEXISTING 0x00000000
#define AMMSF_RENDERALLSTREAMS 0x00000001
#define AMMSF_NORENDER 0x00000002
#define AMMSF_NOCLOCK 0x00000004
#define AMMSF_RUN 0x00000008
DEFINE_GUID(CLSID_AMMultiMediaStream, 0x49C47CE5, 0x9BA4, 0x11D0, 0x82, 0x12, 0x00, 0xC0, 0x4F, 0xC3, 0x2C, 0x45);
DEFINE_GUID(IID_IAMMultiMediaStream, 0xBEBE595C, 0x9A6F, 0x11D0, 0x8F, 0xDE, 0x00, 0xC0, 0x4F, 0xD9, 0x18, 0x9D);
typedef struct IAMMultiMediaStream IAMMultiMediaStream;

#undef INTERFACE
#define INTERFACE IAMMultiMediaStream
DECLARE_INTERFACE_(IAMMultiMediaStream, IMultiMediaStream)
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
    STDMETHOD(Initialize)(THIS_ STREAM_TYPE type, DWORD flags, IGraphBuilder *graph) PURE;
    STDMETHOD(GetFilterGraph)(THIS_ IGraphBuilder **graph) PURE;
    STDMETHOD(GetFilter)(THIS_ struct IMediaStreamFilter **filter) PURE;
    STDMETHOD(AddMediaStream)(THIS_ IUnknown *object, const MSPID *id, DWORD flags, IMediaStream **stream) PURE;
    STDMETHOD(OpenFile)(THIS_ LPCWSTR file, DWORD flags) PURE;
    STDMETHOD(OpenMoniker)(THIS_ struct IBindCtx *context, struct IMoniker *moniker, DWORD flags) PURE;
    STDMETHOD(Render)(THIS_ DWORD flags) PURE;
};

RR95_EXTERN_C_END

#endif
