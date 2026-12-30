#include <windows.h>
/* The Windows Imaging Component, from Microsoft's documentation: what kit/src/gdiplus/wic.cpp has of it. */
#ifndef __wincodec_h__
#define __wincodec_h__

#include <objidl.h>

DEFINE_GUID(CLSID_WICImagingFactory1, 0xcacaf262, 0x9370, 0x4615, 0xa1, 0x3b, 0x9f, 0x55, 0x39, 0xda, 0x4c, 0x0a);
DEFINE_GUID(CLSID_WICImagingFactory2, 0x317d06e8, 0x5f24, 0x433d, 0xbd, 0xf7, 0x79, 0xce, 0x68, 0xd8, 0xab, 0xc2);
#define CLSID_WICImagingFactory CLSID_WICImagingFactory1
DEFINE_GUID(IID_IWICImagingFactory, 0xec5ec8a9, 0xc395, 0x4314, 0x9c, 0x77, 0x54, 0xd7, 0xa9, 0x35, 0xff, 0x70);
DEFINE_GUID(IID_IWICBitmapSource, 0x00000120, 0xa8f2, 0x4877, 0xba, 0x0a, 0xfd, 0x2b, 0x66, 0x45, 0xfb, 0x94);
DEFINE_GUID(IID_IWICBitmapFrameDecode, 0x3b16811b, 0x6a43, 0x4ec9, 0xa8, 0x13, 0x3d, 0x93, 0x0c, 0x13, 0xb9, 0x40);
DEFINE_GUID(IID_IWICBitmapDecoder, 0x9edde9e7, 0x8dee, 0x47ea, 0x99, 0xdf, 0xe6, 0xfa, 0xf2, 0xed, 0x44, 0xbf);
DEFINE_GUID(IID_IWICFormatConverter, 0x00000301, 0xa8f2, 0x4877, 0xba, 0x0a, 0xfd, 0x2b, 0x66, 0x45, 0xfb, 0x94);
DEFINE_GUID(IID_IWICBitmapScaler, 0x00000302, 0xa8f2, 0x4877, 0xba, 0x0a, 0xfd, 0x2b, 0x66, 0x45, 0xfb, 0x94);
DEFINE_GUID(IID_IWICStream, 0x135ff860, 0x22b7, 0x4ddf, 0xb0, 0xf6, 0x21, 0x8f, 0x4f, 0x29, 0x9a, 0x43);
DEFINE_GUID(IID_IWICBitmapEncoder, 0x00000103, 0xa8f2, 0x4877, 0xba, 0x0a, 0xfd, 0x2b, 0x66, 0x45, 0xfb, 0x94);
DEFINE_GUID(IID_IWICBitmapFrameEncode, 0x00000105, 0xa8f2, 0x4877, 0xba, 0x0a, 0xfd, 0x2b, 0x66, 0x45, 0xfb, 0x94);
DEFINE_GUID(IID_IPropertyBag2, 0x22f55882, 0x280b, 0x11d0, 0xa8, 0xa9, 0x00, 0xa0, 0xc9, 0x0c, 0x20, 0x04);

DEFINE_GUID(GUID_ContainerFormatBmp, 0x0af1d87e, 0xfcfe, 0x4188, 0xbd, 0xeb, 0xa7, 0x90, 0x64, 0x71, 0xcb, 0xe3);
DEFINE_GUID(GUID_ContainerFormatPng, 0x1b7cfaf4, 0x713f, 0x473c, 0xbb, 0xcd, 0x61, 0x37, 0x42, 0x5f, 0xae, 0xaf);
DEFINE_GUID(GUID_ContainerFormatJpeg, 0x19e4a5aa, 0x5662, 0x4fc5, 0xa0, 0xc0, 0x17, 0x58, 0x02, 0x8e, 0x10, 0x57);
DEFINE_GUID(GUID_ContainerFormatTiff, 0x163bcc30, 0xe2e9, 0x4f0b, 0x96, 0x1d, 0xa3, 0xe9, 0xfd, 0xb7, 0x88, 0xa3);
DEFINE_GUID(GUID_ContainerFormatGif, 0x1f8a5601, 0x7d4d, 0x4cbd, 0x9c, 0x82, 0x1b, 0xc8, 0xd4, 0xee, 0xb9, 0xa5);
DEFINE_GUID(GUID_WICPixelFormat8bppGray, 0x6fddc324, 0x4e03, 0x4bfe, 0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x08);
DEFINE_GUID(GUID_WICPixelFormat24bppBGR, 0x6fddc324, 0x4e03, 0x4bfe, 0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x0c);
DEFINE_GUID(GUID_WICPixelFormat24bppRGB, 0x6fddc324, 0x4e03, 0x4bfe, 0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x0d);
DEFINE_GUID(GUID_WICPixelFormat32bppBGR, 0x6fddc324, 0x4e03, 0x4bfe, 0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x0e);
DEFINE_GUID(GUID_WICPixelFormat32bppBGRA, 0x6fddc324, 0x4e03, 0x4bfe, 0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x0f);
DEFINE_GUID(GUID_WICPixelFormat32bppPBGRA, 0x6fddc324, 0x4e03, 0x4bfe, 0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x10);
DEFINE_GUID(GUID_WICPixelFormat32bppRGBA, 0xf5c7ad2d, 0x6a8d, 0x43dd, 0xa7, 0xa8, 0xa2, 0x99, 0x35, 0x26, 0x1a, 0xe9);
DEFINE_GUID(GUID_WICPixelFormat32bppPRGBA, 0x3cc4a650, 0xa527, 0x4d37, 0xa9, 0x16, 0x31, 0x42, 0xc7, 0xeb, 0xed, 0xba);

#define WINCODEC_ERR_WRONGSTATE ((HRESULT)0x88982f04)
#define WINCODEC_ERR_UNSUPPORTEDPIXELFORMAT ((HRESULT)0x88982f80)
#define WINCODEC_ERR_COMPONENTNOTFOUND ((HRESULT)0x88982f50)
#define WINCODEC_ERR_BADIMAGE ((HRESULT)0x88982f60)
#define WINCODEC_ERR_FRAMEMISSING ((HRESULT)0x88982f62)
#define WINCODEC_ERR_PALETTEUNAVAILABLE ((HRESULT)0x88982f45)
#define WINCODEC_ERR_NOTINITIALIZED ((HRESULT)0x88982f0c)
#define WINCODEC_ERR_INSUFFICIENTBUFFER ((HRESULT)0x88982f8c)
#define WINCODEC_ERR_CODECNOTHUMBNAIL ((HRESULT)0x88982f44)

typedef GUID WICPixelFormatGUID;
typedef struct WICRect { INT X, Y, Width, Height; } WICRect;
typedef enum { WICDecodeMetadataCacheOnDemand, WICDecodeMetadataCacheOnLoad } WICDecodeOptions;
typedef enum { WICBitmapDitherTypeNone } WICBitmapDitherType;
typedef enum { WICBitmapPaletteTypeCustom } WICBitmapPaletteType;
typedef enum { WICBitmapInterpolationModeNearestNeighbor, WICBitmapInterpolationModeLinear, WICBitmapInterpolationModeCubic, WICBitmapInterpolationModeFant } WICBitmapInterpolationMode;
typedef enum { WICBitmapEncoderCacheInMemory, WICBitmapEncoderCacheTempFile, WICBitmapEncoderNoCache } WICBitmapEncoderCacheOption;

/* What the kit does not have is void * here: such a method refuses. */
#ifdef __cplusplus
struct IWICBitmapSource : IUnknown {
    STDMETHOD(GetSize)(UINT *width, UINT *height) PURE;
    STDMETHOD(GetPixelFormat)(GUID *format) PURE;
    STDMETHOD(GetResolution)(double *x, double *y) PURE;
    STDMETHOD(CopyPalette)(void *palette) PURE;
    STDMETHOD(CopyPixels)(const WICRect *part, UINT stride, UINT size, BYTE *out) PURE;
};
struct IWICBitmapFrameDecode : IWICBitmapSource {
    STDMETHOD(GetMetadataQueryReader)(void **out) PURE;
    STDMETHOD(GetColorContexts)(UINT count, void **contexts, UINT *actual) PURE;
    STDMETHOD(GetThumbnail)(IWICBitmapSource **out) PURE;
};
struct IWICFormatConverter : IWICBitmapSource {
    STDMETHOD(Initialize)(IWICBitmapSource *source, REFGUID format, WICBitmapDitherType dither, void *palette, double threshold, WICBitmapPaletteType type) PURE;
    STDMETHOD(CanConvert)(REFGUID from, REFGUID to, BOOL *can) PURE;
};
struct IWICBitmapScaler : IWICBitmapSource {
    STDMETHOD(Initialize)(IWICBitmapSource *source, UINT width, UINT height, WICBitmapInterpolationMode mode) PURE;
};
struct IWICStream : IStream {
    STDMETHOD(InitializeFromIStream)(IStream *stream) PURE;
    STDMETHOD(InitializeFromFilename)(LPCWSTR file, DWORD access) PURE;
    STDMETHOD(InitializeFromMemory)(BYTE *bytes, DWORD size) PURE;
    STDMETHOD(InitializeFromIStreamRegion)(IStream *stream, ULARGE_INTEGER offset, ULARGE_INTEGER size) PURE;
};
struct IWICBitmapDecoder : IUnknown {
    STDMETHOD(QueryCapability)(IStream *stream, DWORD *capability) PURE;
    STDMETHOD(Initialize)(IStream *stream, WICDecodeOptions options) PURE;
    STDMETHOD(GetContainerFormat)(GUID *format) PURE;
    STDMETHOD(GetDecoderInfo)(void **out) PURE;
    STDMETHOD(CopyPalette)(void *palette) PURE;
    STDMETHOD(GetMetadataQueryReader)(void **out) PURE;
    STDMETHOD(GetPreview)(IWICBitmapSource **out) PURE;
    STDMETHOD(GetColorContexts)(UINT count, void **contexts, UINT *actual) PURE;
    STDMETHOD(GetThumbnail)(IWICBitmapSource **out) PURE;
    STDMETHOD(GetFrameCount)(UINT *count) PURE;
    STDMETHOD(GetFrame)(UINT index, IWICBitmapFrameDecode **out) PURE;
};
struct IPropertyBag2 : IUnknown { /* PROPBAG2 and VARIANT records, as 64-bit Windows has them */
    STDMETHOD(Read)(ULONG count, void *names, void *log, void *values, HRESULT *errors) PURE;
    STDMETHOD(Write)(ULONG count, void *names, void *values) PURE;
    STDMETHOD(CountProperties)(ULONG *count) PURE;
    STDMETHOD(GetPropertyInfo)(ULONG first, ULONG count, void *names, ULONG *found) PURE;
    STDMETHOD(LoadObject)(LPCWSTR name, DWORD hint, IUnknown *object, void *log) PURE;
};
struct IWICBitmapFrameEncode : IUnknown {
    STDMETHOD(Initialize)(IPropertyBag2 *options) PURE;
    STDMETHOD(SetSize)(UINT width, UINT height) PURE;
    STDMETHOD(SetResolution)(double x, double y) PURE;
    STDMETHOD(SetPixelFormat)(GUID *format) PURE;
    STDMETHOD(SetColorContexts)(UINT count, void **contexts) PURE;
    STDMETHOD(SetPalette)(void *palette) PURE;
    STDMETHOD(SetThumbnail)(IWICBitmapSource *thumbnail) PURE;
    STDMETHOD(WritePixels)(UINT lines, UINT stride, UINT size, BYTE *pixels) PURE;
    STDMETHOD(WriteSource)(IWICBitmapSource *source, const WICRect *part) PURE;
    STDMETHOD(Commit)() PURE;
    STDMETHOD(GetMetadataQueryWriter)(void **out) PURE;
};
struct IWICBitmapEncoder : IUnknown {
    STDMETHOD(Initialize)(IStream *stream, WICBitmapEncoderCacheOption cache) PURE;
    STDMETHOD(GetContainerFormat)(GUID *format) PURE;
    STDMETHOD(GetEncoderInfo)(void **out) PURE;
    STDMETHOD(SetColorContexts)(UINT count, void **contexts) PURE;
    STDMETHOD(SetPalette)(void *palette) PURE;
    STDMETHOD(SetThumbnail)(IWICBitmapSource *thumbnail) PURE;
    STDMETHOD(SetPreview)(IWICBitmapSource *preview) PURE;
    STDMETHOD(CreateNewFrame)(IWICBitmapFrameEncode **out, IPropertyBag2 **options) PURE;
    STDMETHOD(Commit)() PURE;
    STDMETHOD(GetMetadataQueryWriter)(void **out) PURE;
};
struct IWICImagingFactory : IUnknown {
    STDMETHOD(CreateDecoderFromFilename)(LPCWSTR file, const GUID *vendor, DWORD access, WICDecodeOptions options, IWICBitmapDecoder **out) PURE;
    STDMETHOD(CreateDecoderFromStream)(IStream *stream, const GUID *vendor, WICDecodeOptions options, IWICBitmapDecoder **out) PURE;
    STDMETHOD(CreateDecoderFromFileHandle)(ULONG_PTR file, const GUID *vendor, WICDecodeOptions options, IWICBitmapDecoder **out) PURE;
    STDMETHOD(CreateComponentInfo)(REFGUID component, void **out) PURE;
    STDMETHOD(CreateDecoder)(REFGUID container, const GUID *vendor, IWICBitmapDecoder **out) PURE;
    STDMETHOD(CreateEncoder)(REFGUID container, const GUID *vendor, IWICBitmapEncoder **out) PURE;
    STDMETHOD(CreatePalette)(void **out) PURE;
    STDMETHOD(CreateFormatConverter)(IWICFormatConverter **out) PURE;
    STDMETHOD(CreateBitmapScaler)(IWICBitmapScaler **out) PURE;
    STDMETHOD(CreateBitmapClipper)(void **out) PURE;
    STDMETHOD(CreateBitmapFlipRotator)(void **out) PURE;
    STDMETHOD(CreateStream)(IWICStream **out) PURE;
    STDMETHOD(CreateColorContext)(void **out) PURE;
    STDMETHOD(CreateColorTransformer)(void **out) PURE;
    STDMETHOD(CreateBitmap)(UINT width, UINT height, REFGUID format, DWORD option, void **out) PURE;
    STDMETHOD(CreateBitmapFromSource)(IWICBitmapSource *source, DWORD option, void **out) PURE;
    STDMETHOD(CreateBitmapFromSourceRect)(IWICBitmapSource *source, UINT x, UINT y, UINT width, UINT height, void **out) PURE;
    STDMETHOD(CreateBitmapFromMemory)(UINT width, UINT height, REFGUID format, UINT stride, UINT size, BYTE *pixels, void **out) PURE;
    STDMETHOD(CreateBitmapFromHBITMAP)(HBITMAP bitmap, HPALETTE palette, DWORD option, void **out) PURE;
    STDMETHOD(CreateBitmapFromHICON)(HICON icon, void **out) PURE;
    STDMETHOD(CreateComponentEnumerator)(DWORD kinds, DWORD options, void **out) PURE;
    STDMETHOD(CreateFastMetadataEncoderFromDecoder)(IWICBitmapDecoder *decoder, void **out) PURE;
    STDMETHOD(CreateFastMetadataEncoderFromFrameDecode)(IWICBitmapFrameDecode *frame, void **out) PURE;
    STDMETHOD(CreateQueryWriter)(REFGUID format, const GUID *vendor, void **out) PURE;
    STDMETHOD(CreateQueryWriterFromReader)(void *reader, const GUID *vendor, void **out) PURE;
};
#endif
#endif
