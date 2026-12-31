/* Sources of films, from Microsoft's documentation. */
#ifndef KIT_MFIDL_H
#define KIT_MFIDL_H

#include <mfobjects.h>

typedef enum { MF_OBJECT_MEDIASOURCE, MF_OBJECT_BYTESTREAM, MF_OBJECT_INVALID } MF_OBJECT_TYPE;
#define MF_RESOLUTION_MEDIASOURCE 0x1
#define MF_RESOLUTION_BYTESTREAM 0x2
#define MFMEDIASOURCE_CAN_SEEK 0x2
#define MFMEDIASOURCE_CAN_PAUSE 0x4

DEFINE_GUID(IID_IMFMediaTypeHandler, 0xe93dcf6c, 0x4b07, 0x4e1e, 0x81, 0x23, 0xaa, 0x16, 0xed, 0x6e, 0xad, 0xf5);
DEFINE_GUID(IID_IMFStreamDescriptor, 0x56c03d9c, 0x9dbb, 0x45f5, 0xab, 0x4b, 0xd8, 0x0f, 0x47, 0xc0, 0x59, 0x38);
DEFINE_GUID(IID_IMFPresentationDescriptor, 0x03cb2711, 0x24d7, 0x4db6, 0xa1, 0x7f, 0xf3, 0xa7, 0xa4, 0x79, 0xa5, 0x36);
DEFINE_GUID(IID_IMFMediaSource, 0x279a808d, 0xaec7, 0x40c8, 0x9c, 0x6b, 0xa6, 0xb4, 0x92, 0xc7, 0x8a, 0x66);
DEFINE_GUID(IID_IMFSourceResolver, 0xfbe5a32d, 0xa497, 0x4b61, 0xbb, 0x85, 0x97, 0xb1, 0xa8, 0x48, 0xa6, 0xe3);
DEFINE_GUID(IID_IMFGetService, 0xfa993888, 0x4383, 0x415a, 0xa9, 0x30, 0xdd, 0x47, 0x2a, 0x8c, 0xf6, 0xf7);
DEFINE_GUID(MF_PD_DURATION, 0x6c990d33, 0xbb8e, 0x477a, 0x85, 0x98, 0x0d, 0x5d, 0x96, 0xfc, 0xd8, 0x8a);
DEFINE_GUID(MF_SD_LANGUAGE, 0x00af2180, 0xbdc2, 0x423c, 0xab, 0xca, 0xf5, 0x03, 0x59, 0x3b, 0xc1, 0x21);
DEFINE_GUID(MF_SD_STREAM_NAME, 0x4f1b099d, 0xd314, 0x41e5, 0xa7, 0x81, 0x7f, 0xef, 0xaa, 0x4c, 0x50, 0x1f);

#ifdef __cplusplus
struct IMFMediaTypeHandler : IUnknown {
    STDMETHOD(IsMediaTypeSupported)(IMFMediaType *type, IMFMediaType **nearest) PURE;
    STDMETHOD(GetMediaTypeCount)(DWORD *count) PURE;
    STDMETHOD(GetMediaTypeByIndex)(DWORD index, IMFMediaType **type) PURE;
    STDMETHOD(SetCurrentMediaType)(IMFMediaType *type) PURE;
    STDMETHOD(GetCurrentMediaType)(IMFMediaType **type) PURE;
    STDMETHOD(GetMajorType)(GUID *major) PURE;
};
struct IMFStreamDescriptor : IMFAttributes {
    STDMETHOD(GetStreamIdentifier)(DWORD *identifier) PURE;
    STDMETHOD(GetMediaTypeHandler)(IMFMediaTypeHandler **handler) PURE;
};
struct IMFPresentationDescriptor : IMFAttributes {
    STDMETHOD(GetStreamDescriptorCount)(DWORD *count) PURE;
    STDMETHOD(GetStreamDescriptorByIndex)(DWORD index, BOOL *selected, IMFStreamDescriptor **descriptor) PURE;
    STDMETHOD(SelectStream)(DWORD index) PURE;
    STDMETHOD(DeselectStream)(DWORD index) PURE;
    STDMETHOD(Clone)(IMFPresentationDescriptor **copy) PURE;
};
struct IMFMediaSource : IMFMediaEventGenerator {
    STDMETHOD(GetCharacteristics)(DWORD *characteristics) PURE;
    STDMETHOD(CreatePresentationDescriptor)(IMFPresentationDescriptor **descriptor) PURE;
    STDMETHOD(Start)(IMFPresentationDescriptor *descriptor, const GUID *format, const PROPVARIANT *position) PURE;
    STDMETHOD(Stop)() PURE;
    STDMETHOD(Pause)() PURE;
    STDMETHOD(Shutdown)() PURE;
};
struct IMFSourceResolver : IUnknown {
    STDMETHOD(CreateObjectFromURL)(LPCWSTR url, DWORD flags, IPropertyStore *properties, MF_OBJECT_TYPE *type, IUnknown **object) PURE;
    STDMETHOD(CreateObjectFromByteStream)(IMFByteStream *stream, LPCWSTR url, DWORD flags, IPropertyStore *properties, MF_OBJECT_TYPE *type, IUnknown **object) PURE;
    STDMETHOD(BeginCreateObjectFromURL)(LPCWSTR url, DWORD flags, IPropertyStore *properties, IUnknown **cancel, IMFAsyncCallback *callback, IUnknown *state) PURE;
    STDMETHOD(EndCreateObjectFromURL)(IMFAsyncResult *result, MF_OBJECT_TYPE *type, IUnknown **object) PURE;
    STDMETHOD(BeginCreateObjectFromByteStream)(IMFByteStream *stream, LPCWSTR url, DWORD flags, IPropertyStore *properties, IUnknown **cancel, IMFAsyncCallback *callback, IUnknown *state) PURE;
    STDMETHOD(EndCreateObjectFromByteStream)(IMFAsyncResult *result, MF_OBJECT_TYPE *type, IUnknown **object) PURE;
    STDMETHOD(CancelObjectCreation)(IUnknown *cancel) PURE;
};
struct IMFGetService : IUnknown {
    STDMETHOD(GetService)(REFGUID service, REFIID iid, void **object) PURE;
};
#else
typedef struct IMFMediaSource IMFMediaSource;
typedef struct IMFSourceResolver IMFSourceResolver;
#endif

#ifdef __cplusplus
extern "C" {
#endif
HRESULT WINAPI MFCreateSourceResolver(IMFSourceResolver **out);
HRESULT WINAPI MFGetService(IUnknown *object, REFGUID service, REFIID iid, void **out);
#ifdef __cplusplus
}
#endif
#endif
