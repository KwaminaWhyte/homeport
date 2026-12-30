/* DirectShow's filters and pins, as far as a program's own filter needs them that takes the pictures of a film.
 * dshow.h includes this, as on Windows. */
#ifndef __strmif_h__
#define __strmif_h__

#include <objbase.h>

RR95_EXTERN_C_BEGIN

typedef LONGLONG REFERENCE_TIME; /* 100 nanoseconds */
typedef enum { PINDIR_INPUT, PINDIR_OUTPUT } PIN_DIRECTION;
typedef struct {
    GUID majortype, subtype;
    BOOL bFixedSizeSamples, bTemporalCompression;
    ULONG lSampleSize;
    GUID formattype;
    IUnknown *pUnk;
    ULONG cbFormat;
    BYTE *pbFormat;
} AM_MEDIA_TYPE;
typedef struct {
    RECT rcSource, rcTarget;
    DWORD dwBitRate, dwBitErrorRate;
    REFERENCE_TIME AvgTimePerFrame;
    BITMAPINFOHEADER bmiHeader;
} VIDEOINFOHEADER;
typedef struct { LONG cBuffers, cbBuffer, cbAlign, cbPrefix; } ALLOCATOR_PROPERTIES;

#define VFW_S_NO_MORE_ITEMS ((HRESULT)0x00040103)
#define VFW_E_TYPE_NOT_ACCEPTED ((HRESULT)0x8004022A)
#define VFW_E_NOT_COMMITTED ((HRESULT)0x80040211)
#define VFW_E_TIMEOUT ((HRESULT)0x8004022E)
#define VFW_E_SAMPLE_TIME_NOT_SET ((HRESULT)0x80040249)
#define VFW_E_MEDIA_TIME_NOT_SET ((HRESULT)0x80040251)
#define VFW_E_BUFFER_OVERFLOW ((HRESULT)0x8004020D)

DEFINE_GUID(IID_IPin, 0x56A86891, 0x0AD4, 0x11CE, 0xB0, 0x3A, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70);
DEFINE_GUID(IID_IBaseFilter, 0x56A86895, 0x0AD4, 0x11CE, 0xB0, 0x3A, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70);
DEFINE_GUID(IID_IMediaSample, 0x56A8689A, 0x0AD4, 0x11CE, 0xB0, 0x3A, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70);
DEFINE_GUID(IID_IMemAllocator, 0x56A8689C, 0x0AD4, 0x11CE, 0xB0, 0x3A, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70);
DEFINE_GUID(IID_IMemInputPin, 0x56A8689D, 0x0AD4, 0x11CE, 0xB0, 0x3A, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70);
DEFINE_GUID(IID_IMediaEventSink, 0x56A868A2, 0x0AD4, 0x11CE, 0xB0, 0x3A, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70);
DEFINE_GUID(MEDIATYPE_Video, 0x73646976, 0x0000, 0x0010, 0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71);
DEFINE_GUID(FORMAT_VideoInfo, 0x05589F80, 0xC356, 0x11CE, 0xBF, 0x01, 0x00, 0xAA, 0x00, 0x55, 0x59, 0x5A);
DEFINE_GUID(MEDIASUBTYPE_RGB555, 0xE436EB7C, 0x524F, 0x11CE, 0x9F, 0x53, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70);
DEFINE_GUID(MEDIASUBTYPE_RGB24, 0xE436EB7D, 0x524F, 0x11CE, 0x9F, 0x53, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70);
DEFINE_GUID(MEDIASUBTYPE_RGB32, 0xE436EB7E, 0x524F, 0x11CE, 0x9F, 0x53, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70);

typedef struct IPin IPin;
typedef struct IMediaSample IMediaSample;

#undef INTERFACE
#define INTERFACE IEnumPins
DECLARE_INTERFACE_(IEnumPins, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(Next)(THIS_ ULONG count, IPin **pins, ULONG *fetched) PURE;
    STDMETHOD(Skip)(THIS_ ULONG count) PURE;
    STDMETHOD(Reset)(THIS) PURE;
    STDMETHOD(Clone)(THIS_ struct IEnumPins **copy) PURE;
};

#undef INTERFACE
#define INTERFACE IBaseFilter
DECLARE_INTERFACE_(IBaseFilter, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetClassID)(THIS_ GUID *clsid) PURE;
    STDMETHOD(Stop)(THIS) PURE;
    STDMETHOD(Pause)(THIS) PURE;
    STDMETHOD(Run)(THIS_ REFERENCE_TIME start) PURE;
    STDMETHOD(GetState)(THIS_ DWORD wait, int *state) PURE;
    STDMETHOD(SetSyncSource)(THIS_ struct IReferenceClock *clock) PURE;
    STDMETHOD(GetSyncSource)(THIS_ struct IReferenceClock **clock) PURE;
    STDMETHOD(EnumPins)(THIS_ IEnumPins **pins) PURE;
    STDMETHOD(FindPin)(THIS_ LPCWSTR id, IPin **pin) PURE;
    STDMETHOD(QueryFilterInfo)(THIS_ void *info) PURE;
    STDMETHOD(JoinFilterGraph)(THIS_ struct IGraphBuilder *graph, LPCWSTR name) PURE; /* an IFilterGraph, which is the start of that */
    STDMETHOD(QueryVendorInfo)(THIS_ LPWSTR *vendor) PURE;
};

#undef INTERFACE
#define INTERFACE IPin
DECLARE_INTERFACE_(IPin, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(Connect)(THIS_ IPin *receiver, const AM_MEDIA_TYPE *type) PURE;
    STDMETHOD(ReceiveConnection)(THIS_ IPin *connector, const AM_MEDIA_TYPE *type) PURE;
    STDMETHOD(Disconnect)(THIS) PURE;
    STDMETHOD(ConnectedTo)(THIS_ IPin **pin) PURE;
    STDMETHOD(ConnectionMediaType)(THIS_ AM_MEDIA_TYPE *type) PURE;
    STDMETHOD(QueryPinInfo)(THIS_ void *info) PURE;
    STDMETHOD(QueryDirection)(THIS_ PIN_DIRECTION *direction) PURE;
    STDMETHOD(QueryId)(THIS_ LPWSTR *id) PURE;
    STDMETHOD(QueryAccept)(THIS_ const AM_MEDIA_TYPE *type) PURE;
    STDMETHOD(EnumMediaTypes)(THIS_ struct IEnumMediaTypes **types) PURE;
    STDMETHOD(QueryInternalConnections)(THIS_ IPin **pins, ULONG *count) PURE;
    STDMETHOD(EndOfStream)(THIS) PURE;
    STDMETHOD(BeginFlush)(THIS) PURE;
    STDMETHOD(EndFlush)(THIS) PURE;
    STDMETHOD(NewSegment)(THIS_ REFERENCE_TIME start, REFERENCE_TIME stop, double rate) PURE;
};

#undef INTERFACE
#define INTERFACE IMediaSample
DECLARE_INTERFACE_(IMediaSample, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetPointer)(THIS_ BYTE **bytes) PURE;
    STDMETHOD_(LONG, GetSize)(THIS) PURE;
    STDMETHOD(GetTime)(THIS_ REFERENCE_TIME *start, REFERENCE_TIME *end) PURE;
    STDMETHOD(SetTime)(THIS_ REFERENCE_TIME *start, REFERENCE_TIME *end) PURE;
    STDMETHOD(IsSyncPoint)(THIS) PURE;
    STDMETHOD(SetSyncPoint)(THIS_ BOOL is) PURE;
    STDMETHOD(IsPreroll)(THIS) PURE;
    STDMETHOD(SetPreroll)(THIS_ BOOL is) PURE;
    STDMETHOD_(LONG, GetActualDataLength)(THIS) PURE;
    STDMETHOD(SetActualDataLength)(THIS_ LONG length) PURE;
    STDMETHOD(GetMediaType)(THIS_ AM_MEDIA_TYPE **type) PURE;
    STDMETHOD(SetMediaType)(THIS_ AM_MEDIA_TYPE *type) PURE;
    STDMETHOD(IsDiscontinuity)(THIS) PURE;
    STDMETHOD(SetDiscontinuity)(THIS_ BOOL is) PURE;
    STDMETHOD(GetMediaTime)(THIS_ LONGLONG *start, LONGLONG *end) PURE;
    STDMETHOD(SetMediaTime)(THIS_ LONGLONG *start, LONGLONG *end) PURE;
};

#undef INTERFACE
#define INTERFACE IMemAllocator
DECLARE_INTERFACE_(IMemAllocator, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(SetProperties)(THIS_ ALLOCATOR_PROPERTIES *wanted, ALLOCATOR_PROPERTIES *actual) PURE;
    STDMETHOD(GetProperties)(THIS_ ALLOCATOR_PROPERTIES *properties) PURE;
    STDMETHOD(Commit)(THIS) PURE;
    STDMETHOD(Decommit)(THIS) PURE;
    STDMETHOD(GetBuffer)(THIS_ IMediaSample **sample, REFERENCE_TIME *start, REFERENCE_TIME *end, DWORD flags) PURE;
    STDMETHOD(ReleaseBuffer)(THIS_ IMediaSample *sample) PURE;
};

#undef INTERFACE
#define INTERFACE IMemInputPin
DECLARE_INTERFACE_(IMemInputPin, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetAllocator)(THIS_ IMemAllocator **allocator) PURE;
    STDMETHOD(NotifyAllocator)(THIS_ IMemAllocator *allocator, BOOL read_only) PURE;
    STDMETHOD(GetAllocatorRequirements)(THIS_ ALLOCATOR_PROPERTIES *properties) PURE;
    STDMETHOD(Receive)(THIS_ IMediaSample *sample) PURE;
    STDMETHOD(ReceiveMultiple)(THIS_ IMediaSample **samples, LONG count, LONG *processed) PURE;
    STDMETHOD(ReceiveCanBlock)(THIS) PURE;
};

#undef INTERFACE
#define INTERFACE IMediaEventSink
DECLARE_INTERFACE_(IMediaEventSink, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(Notify)(THIS_ LONG code, LONG_PTR one, LONG_PTR two) PURE;
};

RR95_EXTERN_C_END

#endif
