/* A reader of films (IMFSourceReader), from Microsoft's documentation. */
#ifndef KIT_MFREADWRITE_H
#define KIT_MFREADWRITE_H

#include <mfidl.h>

#define MF_SOURCE_READER_INVALID_STREAM_INDEX 0xffffffffu
#define MF_SOURCE_READER_ALL_STREAMS 0xfffffffeu
#define MF_SOURCE_READER_ANY_STREAM 0xfffffffeu
#define MF_SOURCE_READER_FIRST_AUDIO_STREAM 0xfffffffdu
#define MF_SOURCE_READER_FIRST_VIDEO_STREAM 0xfffffffcu
#define MF_SOURCE_READER_MEDIASOURCE 0xffffffffu
#define MF_SOURCE_READER_CURRENT_TYPE_INDEX 0xffffffffu
#define MF_SOURCE_READER_CONTROLF_DRAIN 0x1
#define MF_SOURCE_READERF_ERROR 0x1
#define MF_SOURCE_READERF_ENDOFSTREAM 0x2
#define MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED 0x20

DEFINE_GUID(IID_IMFSourceReader, 0x70ae66f2, 0xc809, 0x4e4f, 0x89, 0x15, 0xbd, 0xcb, 0x40, 0x6b, 0x79, 0x93);
DEFINE_GUID(IID_IMFSourceReaderCallback, 0xdeec8d99, 0xfa1d, 0x4d82, 0x84, 0xc2, 0x2c, 0x89, 0x69, 0x94, 0x48, 0x67);
DEFINE_GUID(MF_SOURCE_READER_ASYNC_CALLBACK, 0x1e3dbeac, 0xbb43, 0x4c35, 0xb5, 0x07, 0xcd, 0x64, 0x44, 0x64, 0xc9, 0x65);
DEFINE_GUID(MF_SOURCE_READER_D3D_MANAGER, 0xec822da2, 0xe1e9, 0x4b29, 0xa0, 0xd8, 0x56, 0x3c, 0x71, 0x9f, 0x52, 0x69);
DEFINE_GUID(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, 0xfb394f3d, 0xccf1, 0x42ee, 0xbb, 0xb3, 0xf9, 0xb8, 0x45, 0xd5, 0x68, 0x1d);
DEFINE_GUID(MF_SOURCE_READER_MEDIASOURCE_CHARACTERISTICS, 0x6d23f5c8, 0xc5d7, 0x4a9b, 0x99, 0x71, 0x5d, 0x11, 0xf8, 0xbc, 0xa8, 0x80);

#ifdef __cplusplus
struct IMFSourceReader : IUnknown {
    STDMETHOD(GetStreamSelection)(DWORD stream, BOOL *selected) PURE;
    STDMETHOD(SetStreamSelection)(DWORD stream, BOOL selected) PURE;
    STDMETHOD(GetNativeMediaType)(DWORD stream, DWORD index, IMFMediaType **type) PURE;
    STDMETHOD(GetCurrentMediaType)(DWORD stream, IMFMediaType **type) PURE;
    STDMETHOD(SetCurrentMediaType)(DWORD stream, DWORD *reserved, IMFMediaType *type) PURE;
    STDMETHOD(SetCurrentPosition)(REFGUID format, REFPROPVARIANT position) PURE;
    STDMETHOD(ReadSample)(DWORD stream, DWORD control, DWORD *actual, DWORD *flags, LONGLONG *time, IMFSample **sample) PURE;
    STDMETHOD(Flush)(DWORD stream) PURE;
    STDMETHOD(GetServiceForStream)(DWORD stream, REFGUID service, REFIID iid, void **object) PURE;
    STDMETHOD(GetPresentationAttribute)(DWORD stream, REFGUID key, PROPVARIANT *value) PURE;
};
struct IMFSourceReaderCallback : IUnknown {
    STDMETHOD(OnReadSample)(HRESULT status, DWORD stream, DWORD flags, LONGLONG time, IMFSample *sample) PURE;
    STDMETHOD(OnFlush)(DWORD stream) PURE;
    STDMETHOD(OnEvent)(DWORD stream, IMFMediaEvent *event) PURE;
};
#else
typedef struct IMFSourceReader IMFSourceReader;
#endif

#ifdef __cplusplus
extern "C" {
#endif
HRESULT WINAPI MFCreateSourceReaderFromURL(LPCWSTR url, IMFAttributes *attributes, IMFSourceReader **reader);
HRESULT WINAPI MFCreateSourceReaderFromByteStream(IMFByteStream *stream, IMFAttributes *attributes, IMFSourceReader **reader);
HRESULT WINAPI MFCreateSourceReaderFromMediaSource(IMFMediaSource *source, IMFAttributes *attributes, IMFSourceReader **reader);
HRESULT WINAPI MFCreateSinkWriterFromURL(LPCWSTR url, IMFByteStream *stream, IMFAttributes *attributes, IUnknown **writer);
#ifdef __cplusplus
}
#endif
#endif
