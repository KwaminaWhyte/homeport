// GDI+ for 32-bit programs: the kit's pictures (kit/src/gdiplus). Their pixels are not in the program's memory, so LockBits lends a copy.
#include "program_stream.h"

#include <gdiplusflat.h>

#include <algorithm>
#include <map>

bool kit_gdiplus_started(); // kit/src/gdiplus/image.h

namespace {

struct Data { uint32_t width, height; int32_t stride, format; uint32_t first, reserved; }; // BitmapData
struct Codec { GUID id, format; uint32_t texts[5], flags, version, signatures, length, pattern, mask; };
struct Parameter { GUID what; uint32_t values, type, value; };
static_assert(sizeof(Data) == 24 && sizeof(Codec) == 76 && sizeof(Parameter) == 28);

template <class A, class B> B second(GpStatus(WINAPI *)(A, B));
template <class T> T *object(Cpu *c, size_t i) { return argument(c, i) ? static_cast<T *>(object_of(argument(c, i))) : nullptr; }
void done(Cpu *c, GpStatus status, size_t arguments) { finish(c, static_cast<uint32_t>(status), arguments); }
void made(Cpu *c, GpStatus status, const void *what, size_t arguments) // the last argument is the place for it
{
    if (const uint32_t place = argument(c, arguments - 1)) M32(place) = what ? number_of(const_cast<void *>(what)) : 0;
    done(c, status, arguments);
}
template <class T> T **place_for(Cpu *c, size_t i, T *&out) { return argument(c, i) ? &out : nullptr; }

void bridge_GdiplusStartup(Cpu *c)
{
    const uint32_t *from = argument(c, 1) ? &M32(argument(c, 1)) : nullptr;
    const GdiplusStartupInput input = {from ? from[0] : 0, nullptr, from ? static_cast<BOOL>(from[2]) : 0, from ? static_cast<BOOL>(from[3]) : 0};
    ULONG_PTR token = 0;
    const GpStatus status = GdiplusStartup(argument(c, 0) ? &token : nullptr, from ? &input : nullptr, nullptr);
    if (status == Ok) M32(argument(c, 0)) = static_cast<uint32_t>(token);
    done(c, status, 3);
}
void bridge_GdipAlloc(Cpu *c) { finish(c, kit_gdiplus_started() ? guest_alloc(argument(c, 0)) : 0, 1); }
void bridge_GdipFree(Cpu *c) { guest_free(argument(c, 0)); finish(c, 0, 1); }

void from_stream(Cpu *c)
{
    GpImage *image = nullptr;
    const GpStatus status = GdipLoadImageFromStream(StreamOf(argument(c, 0)).get(), place_for(c, 1, image));
    made(c, status, image, 2);
}
template <auto F> void from_file(Cpu *c)
{
    GpImage *image = nullptr;
    const GpStatus status = F(take<const WCHAR *>(argument(c, 0)), place_for(c, 1, image));
    made(c, status, image, 2);
}
void bridge_GdipCreateBitmapFromScan0(Cpu *c)
{
    GpImage *image = nullptr;
    const GpStatus status = GdipCreateBitmapFromScan0(take<INT>(argument(c, 0)), take<INT>(argument(c, 1)), take<INT>(argument(c, 2)), take<INT>(argument(c, 3)), pointer<BYTE>(argument(c, 4)), place_for(c, 5, image));
    made(c, status, image, 6);
}
void bridge_GdipCreateBitmapFromHBITMAP(Cpu *c)
{
    GpImage *image = nullptr;
    const GpStatus status = GdipCreateBitmapFromHBITMAP(object<HBITMAP__>(c, 0), nullptr, place_for(c, 2, image));
    made(c, status, image, 3);
}
void bridge_GdipCreateHBITMAPFromBitmap(Cpu *c)
{
    HBITMAP bitmap = nullptr;
    const GpStatus status = GdipCreateHBITMAPFromBitmap(object<GpImage>(c, 0), place_for(c, 1, bitmap), argument(c, 2));
    if (argument(c, 1)) M32(argument(c, 1)) = bitmap ? number_of(bitmap) : 0;
    done(c, status, 3);
}
void bridge_GdipCloneImage(Cpu *c)
{
    GpImage *image = nullptr;
    const GpStatus status = GdipCloneImage(object<GpImage>(c, 0), place_for(c, 1, image));
    made(c, status, image, 2);
}

std::map<GpImage *, uint32_t> lent; // the copies of pixels that programs have now
void bridge_GdipDisposeImage(Cpu *c)
{
    GpImage *image = object<GpImage>(c, 0);
    if (const auto found = lent.find(image); found != lent.end()) guest_free(found->second), lent.erase(found);
    done(c, GdipDisposeImage(image), 1);
}
void bridge_GdipBitmapLockBits(Cpu *c)
{
    GpImage *image = object<GpImage>(c, 0);
    const GpRect *part = argument(c, 1) ? pointer<GpRect>(argument(c, 1)) : nullptr;
    const uint32_t flags = argument(c, 2);
    const PixelFormat format = take<INT>(argument(c, 3));
    Data *out = argument(c, 4) ? pointer<Data>(argument(c, 4)) : nullptr;
    if (!image || !out) return done(c, InvalidParameter, 5);
    BitmapData data = {out->width, out->height, out->stride, out->format, out->first ? pointer(out->first) : nullptr, 0};
    uint32_t block = 0;
    if (!(flags & ImageLockModeUserInputBuf)) {
        UINT width = 0, height = 0;
        GdipGetImageWidth(image, &width), GdipGetImageHeight(image, &height);
        if (part) width = static_cast<UINT>(std::clamp<INT>(part->Width, 0, static_cast<INT>(width))), height = static_cast<UINT>(std::clamp<INT>(part->Height, 0, static_cast<INT>(height)));
        data.Stride = static_cast<INT>((width * (static_cast<UINT>(format) >> 8 & 0xff) / 8 + 3) & ~3u);
        block = guest_alloc(std::max(static_cast<uint32_t>(data.Stride) * height, 4u));
        if (!block) return done(c, OutOfMemory, 5);
        data.Scan0 = pointer(block);
    }
    // What a program does not ask to read is there all the same: some write only a part of it.
    const GpStatus status = GdipBitmapLockBits(image, part, flags | ImageLockModeUserInputBuf | (block ? ImageLockModeRead : 0), format, &data);
    if (status != Ok && block) guest_free(block);
    if (status == Ok) {
        *out = {data.Width, data.Height, data.Stride, data.PixelFormat, guest_address(data.Scan0), 0};
        if (block) lent[image] = block;
    }
    done(c, status, 5);
}
void bridge_GdipBitmapUnlockBits(Cpu *c)
{
    GpImage *image = object<GpImage>(c, 0);
    const Data *from = argument(c, 1) ? pointer<Data>(argument(c, 1)) : nullptr;
    BitmapData data = {};
    if (from) data = {from->width, from->height, from->stride, from->format, from->first ? pointer(from->first) : nullptr, 0};
    const GpStatus status = GdipBitmapUnlockBits(image, from ? &data : nullptr);
    if (const auto found = lent.find(image); status == Ok && found != lent.end()) guest_free(found->second), lent.erase(found);
    done(c, status, 2);
}

std::vector<ImageCodecInfo> encoders()
{
    UINT count = 0, bytes = 0;
    GdipGetImageEncodersSize(&count, &bytes);
    std::vector<ImageCodecInfo> all(count);
    GdipGetImageEncoders(count, bytes, all.data());
    return all;
}
template <class F> void each_text(const ImageCodecInfo &codec, F tell)
{
    int i = 0;
    for (const WCHAR *text : {codec.CodecName, codec.DllName, codec.FormatDescription, codec.FilenameExtension, codec.MimeType}) {
        uint32_t size = 0;
        while (text && text[size]) ++size;
        tell(i++, text, text ? (size + 1) * 2 : 0);
    }
}
uint32_t encoders_size() // the texts lie behind the list, as programs copy it whole
{
    uint32_t size = 0;
    for (const ImageCodecInfo &codec : encoders()) size += sizeof(Codec), each_text(codec, [&](int, const WCHAR *, uint32_t bytes) { size += bytes; });
    return size;
}
void bridge_GdipGetImageEncodersSize(Cpu *c)
{
    if (!argument(c, 0) || !argument(c, 1)) return done(c, InvalidParameter, 2);
    M32(argument(c, 0)) = static_cast<uint32_t>(encoders().size()), M32(argument(c, 1)) = encoders_size();
    done(c, Ok, 2);
}
void bridge_GdipGetImageEncoders(Cpu *c)
{
    const std::vector<ImageCodecInfo> all = encoders();
    const uint32_t out = argument(c, 2);
    if (!out || argument(c, 0) != all.size() || argument(c, 1) != encoders_size()) return done(c, InvalidParameter, 3);
    uint32_t next = out, text_at = out + static_cast<uint32_t>(all.size() * sizeof(Codec));
    for (const ImageCodecInfo &codec : all) {
        Codec one = {codec.Clsid, codec.FormatID, {}, codec.Flags, codec.Version, 0, 0, 0, 0};
        each_text(codec, [&](int i, const WCHAR *text, uint32_t bytes) {
            if (bytes) std::memcpy(&M8(text_at), text, bytes), one.texts[i] = text_at, text_at += bytes;
        });
        std::memcpy(&M8(next), &one, sizeof one), next += sizeof one;
    }
    done(c, Ok, 3);
}

struct Parameters { // EncoderParameters, with the kit's pointers
    explicit Parameters(uint32_t at)
    {
        const uint32_t count = at ? std::min(M32(at), 16u) : 0;
        memory.resize(sizeof(EncoderParameters) + count * sizeof(EncoderParameter));
        get()->Count = count;
        for (uint32_t i = 0; i < count; ++i) {
            Parameter from;
            std::memcpy(&from, &M8(at + 4 + i * static_cast<uint32_t>(sizeof from)), sizeof from);
            get()->Parameter[i] = {from.what, from.values, from.type, from.value ? pointer(from.value) : nullptr};
        }
    }
    EncoderParameters *get() { return reinterpret_cast<EncoderParameters *>(memory.data()); }
    std::vector<uint64_t> memory; // more than enough, and at the right places
};
void bridge_GdipSaveImageToStream(Cpu *c)
{
    Parameters parameters(argument(c, 3));
    done(c, GdipSaveImageToStream(object<GpImage>(c, 0), StreamOf(argument(c, 1)).get(), pointer<const CLSID>(argument(c, 2)), parameters.get()), 4);
}
void bridge_GdipSaveImageToFile(Cpu *c)
{
    Parameters parameters(argument(c, 3));
    done(c, GdipSaveImageToFile(object<GpImage>(c, 0), take<const WCHAR *>(argument(c, 1)), pointer<const CLSID>(argument(c, 2)), parameters.get()), 4);
}

void bridge_GdipCreateFromHDC(Cpu *c)
{
    GpGraphics *graphics = nullptr;
    const GpStatus status = GdipCreateFromHDC(take<HDC>(argument(c, 0)), place_for(c, 1, graphics));
    made(c, status, graphics, 2);
}
void bridge_GdipGetImageGraphicsContext(Cpu *c)
{
    GpGraphics *graphics = nullptr;
    const GpStatus status = GdipGetImageGraphicsContext(object<GpImage>(c, 0), place_for(c, 1, graphics));
    made(c, status, graphics, 2);
}
void bridge_GdipSetInterpolationMode(Cpu *c) { done(c, GdipSetInterpolationMode(object<GpGraphics>(c, 0), static_cast<InterpolationMode>(take<INT>(argument(c, 1)))), 2); }
void bridge_GdipGetImagePalette(Cpu *c) { done(c, GdipGetImagePalette(object<GpImage>(c, 0), argument(c, 1) ? pointer<ColorPalette>(argument(c, 1)) : nullptr, take<INT>(argument(c, 2))), 3); }
void bridge_GdipDeleteGraphics(Cpu *c)
{
    done(c, GdipDeleteGraphics(object<GpGraphics>(c, 0)), 1);
}
template <auto F> void about_image(Cpu *c) // its width, height or form
{
    done(c, F(object<GpImage>(c, 0), argument(c, 1) ? reinterpret_cast<decltype(second(F))>(&M32(argument(c, 1))) : nullptr), 2);
}
void bridge_GdipDrawImageI(Cpu *c) { done(c, GdipDrawImageI(object<GpGraphics>(c, 0), object<GpImage>(c, 1), take<INT>(argument(c, 2)), take<INT>(argument(c, 3))), 4); }
void bridge_GdipDrawImageRectI(Cpu *c)
{
    done(c, GdipDrawImageRectI(object<GpGraphics>(c, 0), object<GpImage>(c, 1), take<INT>(argument(c, 2)), take<INT>(argument(c, 3)), take<INT>(argument(c, 4)), take<INT>(argument(c, 5))), 6);
}
void bridge_GdipDrawImageRectRectI(Cpu *c)
{
    const auto n = [&](size_t i) { return take<INT>(argument(c, i)); };
    done(c, argument(c, 11) ? NotImplemented : GdipDrawImageRectRectI(object<GpGraphics>(c, 0), object<GpImage>(c, 1), n(2), n(3), n(4), n(5), n(6), n(7), n(8), n(9), static_cast<GpUnit>(n(10)), nullptr, nullptr, nullptr), 14);
}
} // namespace

BRIDGE_TABLE(guest_bridge_gdiplus) {
    OWN(GdiplusStartup), CALL(GdiplusShutdown), OWN(GdipAlloc), OWN(GdipFree), {"GdipLoadImageFromStream", from_stream}, {"GdipCreateBitmapFromStream", from_stream},
    {"GdipLoadImageFromFile", from_file<GdipLoadImageFromFile>}, {"GdipCreateBitmapFromFile", from_file<GdipCreateBitmapFromFile>}, OWN(GdipCreateBitmapFromScan0),
    OWN(GdipCreateBitmapFromHBITMAP), OWN(GdipCreateHBITMAPFromBitmap), OWN(GdipCloneImage), OWN(GdipDisposeImage), {"GdipGetImageWidth", about_image<GdipGetImageWidth>}, {"GdipGetImageHeight", about_image<GdipGetImageHeight>},
    {"GdipGetImagePixelFormat", about_image<GdipGetImagePixelFormat>}, OWN(GdipBitmapLockBits), OWN(GdipBitmapUnlockBits), OWN(GdipGetImageEncodersSize), OWN(GdipGetImageEncoders), OWN(GdipSaveImageToStream),
    {"GdipCreateBitmapFromStreamICM", from_stream}, {"GdipCreateBitmapFromFileICM", from_file<GdipCreateBitmapFromFileICM>},
    {"GdipGetImagePaletteSize", about_image<GdipGetImagePaletteSize>}, OWN(GdipGetImagePalette), OWN(GdipGetImageGraphicsContext), OWN(GdipSetInterpolationMode),
    OWN(GdipSaveImageToFile), OWN(GdipCreateFromHDC), OWN(GdipDeleteGraphics), OWN(GdipDrawImageI), OWN(GdipDrawImageRectI), OWN(GdipDrawImageRectRectI),
    {nullptr, nullptr},
};
