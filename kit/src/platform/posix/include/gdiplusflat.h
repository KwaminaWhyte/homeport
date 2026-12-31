#include <windows.h> /* before the guard: windows.h brings other headers itself */
/* The part of GDI+ that loads, changes and saves pictures, from Microsoft's documentation. It draws whole pictures, and no lines or text. */
#ifndef _GDIPLUSFLAT_H
#define _GDIPLUSFLAT_H

#include <objidl.h>

RR95_EXTERN_C_BEGIN

typedef enum GpStatus {
    Ok = 0, GenericError = 1, InvalidParameter = 2, OutOfMemory = 3, ObjectBusy = 4, InsufficientBuffer = 5, NotImplemented = 6, Win32Error = 7, WrongState = 8, FileNotFound = 10,
    UnknownImageFormat = 13, UnsupportedGdiplusVersion = 17, GdiplusNotInitialized = 18
} GpStatus;
typedef struct GpImage GpImage;
typedef GpImage GpBitmap;
typedef struct GpGraphics GpGraphics;
typedef struct GpImageAttributes GpImageAttributes;
typedef enum GpUnit { UnitWorld = 0, UnitDisplay = 1, UnitPixel = 2 } GpUnit;
typedef DWORD ARGB;
typedef BOOL(CALLBACK *DrawImageAbort)(void *);
typedef enum InterpolationMode {
    InterpolationModeInvalid = -1, InterpolationModeDefault = 0, InterpolationModeLowQuality = 1, InterpolationModeHighQuality = 2, InterpolationModeBilinear = 3,
    InterpolationModeBicubic = 4, InterpolationModeNearestNeighbor = 5, InterpolationModeHighQualityBilinear = 6, InterpolationModeHighQualityBicubic = 7
} InterpolationMode;
typedef struct ColorPalette { UINT Flags, Count; ARGB Entries[1]; } ColorPalette;
typedef INT PixelFormat;
#define PixelFormat24bppRGB 0x00021808
#define PixelFormat32bppRGB 0x00022009
#define PixelFormat32bppARGB 0x0026200A
#define PixelFormat32bppPARGB 0x000E200B
#define ImageLockModeRead 0x0001
#define ImageLockModeWrite 0x0002
#define ImageLockModeUserInputBuf 0x0004

typedef struct GdiplusStartupInput {
    UINT32 GdiplusVersion;
    void *DebugEventCallback;
    BOOL SuppressBackgroundThread;
    BOOL SuppressExternalCodecs;
} GdiplusStartupInput;
typedef struct GpRect { INT X, Y, Width, Height; } GpRect;
typedef struct BitmapData {
    UINT Width;
    UINT Height;
    INT Stride;
    PixelFormat PixelFormat;
    void *Scan0;
    UINT_PTR Reserved;
} BitmapData;
typedef struct ImageCodecInfo {
    CLSID Clsid;
    GUID FormatID;
    const WCHAR *CodecName;
    const WCHAR *DllName;
    const WCHAR *FormatDescription;
    const WCHAR *FilenameExtension;
    const WCHAR *MimeType;
    DWORD Flags;
    DWORD Version;
    DWORD SigCount;
    DWORD SigSize;
    const BYTE *SigPattern;
    const BYTE *SigMask;
} ImageCodecInfo;
typedef struct EncoderParameter {
    GUID Guid;
    ULONG NumberOfValues;
    ULONG Type;
    void *Value;
} EncoderParameter;
typedef struct EncoderParameters {
    UINT Count;
    EncoderParameter Parameter[1];
} EncoderParameters;

GpStatus WINAPI GdiplusStartup(ULONG_PTR *token, const GdiplusStartupInput *input, void *output);
void WINAPI GdiplusShutdown(ULONG_PTR token);
void *WINAPI GdipAlloc(size_t size);
void WINAPI GdipFree(void *memory);
GpStatus WINAPI GdipCreateBitmapFromStream(IStream *stream, GpBitmap **bitmap);
GpStatus WINAPI GdipLoadImageFromStream(IStream *stream, GpImage **image);
GpStatus WINAPI GdipCreateBitmapFromScan0(INT width, INT height, INT stride, PixelFormat format, BYTE *scan0, GpBitmap **bitmap);
GpStatus WINAPI GdipCloneImage(GpImage *image, GpImage **copy);
GpStatus WINAPI GdipDisposeImage(GpImage *image);
GpStatus WINAPI GdipGetImageWidth(GpImage *image, UINT *width);
GpStatus WINAPI GdipGetImageHeight(GpImage *image, UINT *height);
GpStatus WINAPI GdipGetImagePixelFormat(GpImage *image, PixelFormat *format);
GpStatus WINAPI GdipBitmapLockBits(GpBitmap *bitmap, const GpRect *part, UINT flags, PixelFormat format, BitmapData *data);
GpStatus WINAPI GdipBitmapUnlockBits(GpBitmap *bitmap, BitmapData *data);
GpStatus WINAPI GdipGetImageEncodersSize(UINT *count, UINT *bytes);
GpStatus WINAPI GdipGetImageEncoders(UINT count, UINT bytes, ImageCodecInfo *encoders);
GpStatus WINAPI GdipSaveImageToStream(GpImage *image, IStream *stream, const CLSID *encoder, const EncoderParameters *parameters);
GpStatus WINAPI GdipLoadImageFromFile(const WCHAR *name, GpImage **image);
GpStatus WINAPI GdipCreateBitmapFromFile(const WCHAR *name, GpBitmap **bitmap);
GpStatus WINAPI GdipSaveImageToFile(GpImage *image, const WCHAR *name, const CLSID *encoder, const EncoderParameters *parameters);
GpStatus WINAPI GdipCreateHBITMAPFromBitmap(GpBitmap *bitmap, HBITMAP *out, ARGB background);
GpStatus WINAPI GdipCreateBitmapFromHBITMAP(HBITMAP from, HPALETTE palette, GpBitmap **bitmap);
GpStatus WINAPI GdipCreateFromHDC(HDC dc, GpGraphics **graphics);
GpStatus WINAPI GdipGetImageGraphicsContext(GpImage *image, GpGraphics **graphics);
GpStatus WINAPI GdipSetInterpolationMode(GpGraphics *graphics, InterpolationMode mode);
GpStatus WINAPI GdipGetInterpolationMode(GpGraphics *graphics, InterpolationMode *mode);
GpStatus WINAPI GdipDeleteGraphics(GpGraphics *graphics);
GpStatus WINAPI GdipDrawImageI(GpGraphics *graphics, GpImage *image, INT x, INT y);
GpStatus WINAPI GdipDrawImageRectI(GpGraphics *graphics, GpImage *image, INT x, INT y, INT width, INT height);
GpStatus WINAPI GdipDrawImageRectRectI(GpGraphics *graphics, GpImage *image, INT x, INT y, INT width, INT height, INT from_x, INT from_y, INT from_width, INT from_height, GpUnit unit,
                                       const GpImageAttributes *attributes, DrawImageAbort abort, void *data);
GpStatus WINAPI GdipCreateBitmapFromFileICM(const WCHAR *name, GpBitmap **bitmap);
GpStatus WINAPI GdipCreateBitmapFromStreamICM(IStream *stream, GpBitmap **bitmap);
GpStatus WINAPI GdipGetImagePaletteSize(GpImage *image, INT *bytes);
GpStatus WINAPI GdipGetImagePalette(GpImage *image, ColorPalette *palette, INT bytes);

RR95_EXTERN_C_END

#endif
