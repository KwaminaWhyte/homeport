/* GDI+'s pictures: from a file or from memory, their pixels, and back into a file. Files with a palette come as 32-bit pictures. */
#include "image.h"
#include "files.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <memory>
#include <vector>

static const INT LARGEST = 32768;

static std::atomic<int> started;
bool kit_gdiplus_started() { return started; }

static bool known(PixelFormat format)
{
    return format == PixelFormat24bppRGB || format == PixelFormat32bppRGB || format == PixelFormat32bppARGB || format == PixelFormat32bppPARGB;
}
static INT row_bytes(INT width, PixelFormat format) { return (width * (format >> 8 & 0xff) / 8 + 3) & ~3; }

void kit_gdiplus_row(const BYTE *from, PixelFormat is, BYTE *to, PixelFormat wanted, INT count)
{
    const INT in = is == PixelFormat24bppRGB ? 3 : 4, out = wanted == PixelFormat24bppRGB ? 3 : 4;
    if (is == wanted) return (void)memmove(to, from, (size_t)count * (size_t)in);
    for (INT x = 0; x < count; ++x, from += in, to += out) {
        const unsigned alpha = is == PixelFormat32bppARGB || is == PixelFormat32bppPARGB ? from[3] : 255;
        for (int c = 0; c < 3; ++c) {
            unsigned value = from[c];
            if (is == PixelFormat32bppPARGB) value = alpha ? std::min(255u, (value * 255 + alpha / 2) / alpha) : 0;
            if (wanted == PixelFormat32bppPARGB) value = (value * alpha + 127) / 255;
            to[c] = (BYTE)value;
        }
        if (out == 4) to[3] = wanted == PixelFormat32bppRGB ? 255 : (BYTE)alpha;
    }
}

static GpImage *new_image(INT width, INT height, PixelFormat format)
{
    auto *image = new GpImage;
    image->width = width, image->height = height, image->format = format, image->stride = row_bytes(width, format);
    image->own.resize((size_t)image->stride * (size_t)height);
    image->first = image->own.data();
    return image;
}

GpStatus WINAPI GdiplusStartup(ULONG_PTR *token, const GdiplusStartupInput *input, void *)
{
    if (!token || !input) return InvalidParameter;
    if (input->GdiplusVersion < 1 || input->GdiplusVersion > 3) return UnsupportedGdiplusVersion;
    if (input->SuppressBackgroundThread) return NotImplemented; /* the program would call functions that this gives it */
    *token = (ULONG_PTR)++started;
    return Ok;
}
void WINAPI GdiplusShutdown(ULONG_PTR token)
{
    if (token && started) --started;
}
void *WINAPI GdipAlloc(size_t size) { return started ? malloc(size) : nullptr; }
void WINAPI GdipFree(void *memory) { free(memory); }

GpStatus kit_gdiplus_from_file(const void *file, size_t bytes, GpImage **out)
{
    FilePicture picture;
    if (!bytes || !kit_picture_read(file, bytes, picture)) return InvalidParameter;
    GpImage *image = new_image((INT)picture.width, (INT)picture.height, picture.clear ? PixelFormat32bppARGB : PixelFormat24bppRGB);
    for (INT y = 0; y < image->height; ++y) kit_gdiplus_row(&picture.pixels[(size_t)y * picture.width * 4], PixelFormat32bppARGB, image->at(0, y), image->format, image->width);
    *out = image;
    return Ok;
}
GpStatus WINAPI GdipLoadImageFromStream(IStream *stream, GpImage **out)
{
    if (out) *out = nullptr;
    if (!started) return GdiplusNotInitialized;
    if (!stream || !out) return InvalidParameter;
    std::vector<BYTE> file;
    for (;;) {
        const size_t had = file.size();
        ULONG got = 0;
        file.resize(had + 65536);
        const HRESULT result = stream->Read(file.data() + had, 65536, &got);
        file.resize(had + std::min<ULONG>(got, 65536));
        if (FAILED(result) || !got) break;
    }
    return kit_gdiplus_from_file(file.data(), file.size(), out);
}
GpStatus WINAPI GdipCreateBitmapFromStream(IStream *stream, GpBitmap **bitmap) { return GdipLoadImageFromStream(stream, bitmap); }

/* The program's memory is used as it is, and has to stay as long as the picture. */
GpStatus WINAPI GdipCreateBitmapFromScan0(INT width, INT height, INT stride, PixelFormat format, BYTE *scan0, GpBitmap **out)
{
    if (out) *out = nullptr;
    if (!started) return GdiplusNotInitialized;
    if (!out || width <= 0 || height <= 0 || width > LARGEST || height > LARGEST || !known(format)) return InvalidParameter;
    if (scan0 && (stride % 4 || std::abs(stride) < width * (format >> 8 & 0xff) / 8)) return InvalidParameter;
    if (!scan0) return *out = new_image(width, height, format), Ok;
    auto *image = new GpImage;
    image->width = width, image->height = height, image->stride = stride, image->format = format, image->first = scan0;
    *out = image;
    return Ok;
}

GpStatus WINAPI GdipCloneImage(GpImage *image, GpImage **copy)
{
    if (!image || !copy) return InvalidParameter;
    if (image->locked) return WrongState;
    *copy = new_image(image->width, image->height, image->format);
    for (INT y = 0; y < image->height; ++y) kit_gdiplus_row(image->at(0, y), image->format, (*copy)->at(0, y), image->format, image->width);
    return Ok;
}
GpStatus WINAPI GdipDisposeImage(GpImage *image)
{
    if (!image) return InvalidParameter;
    delete image;
    return Ok;
}
GpStatus WINAPI GdipGetImageWidth(GpImage *image, UINT *width) { return image && width ? *width = (UINT)image->width, Ok : InvalidParameter; }
GpStatus WINAPI GdipGetImageHeight(GpImage *image, UINT *height) { return image && height ? *height = (UINT)image->height, Ok : InvalidParameter; }
GpStatus WINAPI GdipGetImagePixelFormat(GpImage *image, PixelFormat *format) { return image && format ? *format = image->format, Ok : InvalidParameter; }

GpStatus WINAPI GdipBitmapLockBits(GpBitmap *bitmap, const GpRect *part, UINT flags, PixelFormat format, BitmapData *data)
{
    if (!bitmap || !data || !known(format) || !(flags & (ImageLockModeRead | ImageLockModeWrite))) return InvalidParameter;
    if (bitmap->locked) return WrongState;
    const GpRect all = {0, 0, bitmap->width, bitmap->height}, &r = part ? *part : all;
    if (r.X < 0 || r.Y < 0 || r.Width <= 0 || r.Height <= 0 || r.Width > bitmap->width - r.X || r.Height > bitmap->height - r.Y) return InvalidParameter;
    const bool given = flags & ImageLockModeUserInputBuf;
    if (given && !data->Scan0) return InvalidParameter;
    if (!given && format == bitmap->format) { /* the picture's own memory */
        data->Stride = bitmap->stride, data->Scan0 = bitmap->at(r.X, r.Y);
    } else {
        if (!given) {
            data->Stride = row_bytes(r.Width, format);
            bitmap->lent.assign((size_t)data->Stride * (size_t)r.Height, 0);
            data->Scan0 = bitmap->lent.data();
        }
        for (INT y = 0; flags & ImageLockModeRead && y < r.Height; ++y)
            kit_gdiplus_row(bitmap->at(r.X, r.Y + y), bitmap->format, (BYTE *)data->Scan0 + (ptrdiff_t)y * data->Stride, format, r.Width);
    }
    data->Width = (UINT)r.Width, data->Height = (UINT)r.Height, data->PixelFormat = format;
    bitmap->locked = true, bitmap->flags = flags, bitmap->part = r;
    return Ok;
}
GpStatus WINAPI GdipBitmapUnlockBits(GpBitmap *bitmap, BitmapData *data)
{
    if (!bitmap || !data) return InvalidParameter;
    if (!bitmap->locked) return WrongState;
    const GpRect &r = bitmap->part;
    if (bitmap->flags & ImageLockModeWrite && data->Scan0 != bitmap->at(r.X, r.Y) && known(data->PixelFormat)) {
        for (INT y = 0; y < r.Height; ++y)
            kit_gdiplus_row((const BYTE *)data->Scan0 + (ptrdiff_t)y * data->Stride, data->PixelFormat, bitmap->at(r.X, r.Y + y), bitmap->format, r.Width);
    }
    bitmap->locked = false;
    std::vector<BYTE>().swap(bitmap->lent);
    return Ok;
}

/* The kinds of files, in Windows' order. Their identifiers differ in one number. */
struct Encoder { FileKind kind; ULONG id, format; const WCHAR *codec, *description, *extensions, *type; };
static const Encoder encoders[] = {
    {FileKind::bmp, 0x557cf400, 0xb96b3cab, L"Built-in BMP Codec", L"BMP", L"*.BMP;*.DIB;*.RLE", L"image/bmp"},
    {FileKind::jpeg, 0x557cf401, 0xb96b3cae, L"Built-in JPEG Codec", L"JPEG", L"*.JPG;*.JPEG;*.JPE;*.JFIF", L"image/jpeg"},
    {FileKind::gif, 0x557cf402, 0xb96b3cb0, L"Built-in GIF Codec", L"GIF", L"*.GIF", L"image/gif"},
    {FileKind::tiff, 0x557cf405, 0xb96b3cb1, L"Built-in TIFF Codec", L"TIFF", L"*.TIF;*.TIFF", L"image/tiff"},
    {FileKind::png, 0x557cf406, 0xb96b3caf, L"Built-in PNG Codec", L"PNG", L"*.PNG", L"image/png"},
};
static const UINT ENCODERS = sizeof encoders / sizeof *encoders;
static CLSID encoder_id(const Encoder &encoder) { return {encoder.id, 0x1a04, 0x11d3, {0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e}}; }

GpStatus WINAPI GdipGetImageEncodersSize(UINT *count, UINT *bytes)
{
    if (!count || !bytes) return InvalidParameter;
    *count = ENCODERS, *bytes = (UINT)sizeof(ImageCodecInfo) * ENCODERS;
    return Ok;
}
GpStatus WINAPI GdipGetImageEncoders(UINT count, UINT bytes, ImageCodecInfo *out)
{
    if (!out || count != ENCODERS || bytes != sizeof(ImageCodecInfo) * ENCODERS) return InvalidParameter;
    for (const Encoder &encoder : encoders) {
        ImageCodecInfo info = {};
        info.Clsid = encoder_id(encoder), info.FormatID = {encoder.format, 0x0728, 0x11d3, {0x9d, 0x7b, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e}};
        info.CodecName = encoder.codec, info.FormatDescription = encoder.description, info.FilenameExtension = encoder.extensions, info.MimeType = encoder.type;
        info.Flags = 0x00010005; /* built in, an encoder, for bitmaps */
        info.Version = 1;
        *out++ = info;
    }
    return Ok;
}

GpStatus kit_gdiplus_to_file(GpImage *image, const CLSID *wanted, const EncoderParameters *parameters, std::vector<uint8_t> &file)
{
    static const GUID QUALITY = {0x1d5be4b5, 0xfa4a, 0x452d, {0x9c, 0xdd, 0x5d, 0xb3, 0x51, 0x05, 0xe7, 0xeb}};
    if (!image || !wanted) return InvalidParameter;
    if (image->locked) return WrongState;
    for (const Encoder &encoder : encoders) {
        const CLSID id = encoder_id(encoder);
        if (memcmp(&id, wanted, sizeof id)) continue;
        double quality = -1;
        for (UINT i = 0; parameters && i < parameters->Count; ++i) {
            const EncoderParameter &p = parameters->Parameter[i];
            if (!memcmp(&p.Guid, &QUALITY, sizeof QUALITY) && p.NumberOfValues && p.Type == 4 /* numbers of 32 bits */ && p.Value) quality = std::min(100u, *(const UINT *)p.Value) / 100.0;
        }
        FilePicture picture;
        picture.width = (uint32_t)image->width, picture.height = (uint32_t)image->height;
        picture.clear = image->format == PixelFormat32bppARGB || image->format == PixelFormat32bppPARGB;
        picture.pixels.resize((size_t)picture.width * picture.height * 4);
        for (INT y = 0; y < image->height; ++y) kit_gdiplus_row(image->at(0, y), image->format, &picture.pixels[(size_t)y * picture.width * 4], PixelFormat32bppARGB, image->width);
        return kit_picture_write(picture, encoder.kind, quality, file) ? Ok : GenericError;
    }
    return UnknownImageFormat;
}
GpStatus WINAPI GdipSaveImageToStream(GpImage *image, IStream *stream, const CLSID *wanted, const EncoderParameters *parameters)
{
    std::vector<uint8_t> file;
    if (!stream) return InvalidParameter;
    if (const GpStatus status = kit_gdiplus_to_file(image, wanted, parameters, file); status != Ok) return status;
    ULONG written = 0;
    return SUCCEEDED(stream->Write(file.data(), (ULONG)file.size(), &written)) && written == file.size() ? Ok : Win32Error;
}
