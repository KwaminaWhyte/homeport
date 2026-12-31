#include "files.h"

#if defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>

#include <algorithm>

static const uint32_t LARGEST = 32768;

template <class T> struct Held { /* released at the end of its life */
    T it;
    explicit Held(T object) : it(object) {}
    ~Held() { if (it) CFRelease(it); }
    Held(const Held &) = delete;
    Held &operator=(const Held &) = delete;
    explicit operator bool() const { return it != nullptr; }
};

/* Most files with colours of eight bits: just the bytes, so that what is nearly clear keeps its colour. */
static bool read_plain(CGImageRef image, FilePicture &out)
{
    const CGImageAlphaInfo alpha = CGImageGetAlphaInfo(image);
    const size_t bits = CGImageGetBitsPerPixel(image), row = CGImageGetBytesPerRow(image), step = bits / 8;
    const CGBitmapInfo order = CGImageGetBitmapInfo(image) & (kCGBitmapByteOrderMask | kCGBitmapFloatComponents);
    const bool known = (alpha == kCGImageAlphaLast || alpha == kCGImageAlphaNoneSkipLast) ? bits == 32 : alpha == kCGImageAlphaNone && bits == 24;
    CGColorSpaceRef space = CGImageGetColorSpace(image);
    if (!known || CGImageGetBitsPerComponent(image) != 8 || !space || CGColorSpaceGetModel(space) != kCGColorSpaceModelRGB) return false;
    if ((order != kCGBitmapByteOrderDefault && order != kCGBitmapByteOrder32Big) || CGImageGetDecode(image)) return false;
    Held<CFDataRef> data(CGDataProviderCopyData(CGImageGetDataProvider(image)));
    if (!data || size_t(CFDataGetLength(data.it)) < row * (out.height - 1) + step * out.width) return false;
    const uint8_t *from = CFDataGetBytePtr(data.it);
    for (size_t y = 0; y < out.height; ++y) {
        const uint8_t *in = from + y * row;
        uint8_t *to = &out.pixels[y * out.width * 4];
        for (size_t x = 0; x < out.width; ++x, in += step, to += 4) to[0] = in[2], to[1] = in[1], to[2] = in[0], to[3] = out.clear ? in[3] : 255;
    }
    return true;
}

/* All others are drawn. The colours are taken as they stand in the file: GDI+ changes none unless it is asked to. */
static bool read_drawn(CGImageRef image, FilePicture &out)
{
    CGColorSpaceRef own = CGImageGetColorSpace(image);
    const CGColorSpaceModel model = own ? CGColorSpaceGetModel(own) : kCGColorSpaceModelUnknown;
    Held<CGColorSpaceRef> rgb(CGColorSpaceCreateDeviceRGB()), grey(CGColorSpaceCreateDeviceGray());
    Held<CGImageRef> raw(model == kCGColorSpaceModelRGB ? CGImageCreateCopyWithColorSpace(image, rgb.it) : model == kCGColorSpaceModelMonochrome ? CGImageCreateCopyWithColorSpace(image, grey.it) : nullptr);
    Held<CGContextRef> context(CGBitmapContextCreate(out.pixels.data(), out.width, out.height, 8, size_t(out.width) * 4, rgb.it, uint32_t(kCGImageAlphaPremultipliedFirst) | kCGBitmapByteOrder32Little));
    if (!context) return false;
    CGContextSetBlendMode(context.it, kCGBlendModeCopy);
    CGContextSetInterpolationQuality(context.it, kCGInterpolationNone);
    CGContextDrawImage(context.it, CGRectMake(0, 0, out.width, out.height), raw ? raw.it : image);
    for (size_t i = 0; i < out.pixels.size(); i += 4) {
        const unsigned alpha = out.pixels[i + 3];
        if (alpha && alpha < 255) for (size_t c = i; c < i + 3; ++c) out.pixels[c] = uint8_t(std::min(255u, (out.pixels[c] * 255u + alpha / 2) / alpha));
    }
    return true;
}

bool kit_picture_read(const void *file, size_t bytes, FilePicture &out)
{
    Held<CFDataRef> data(CFDataCreateWithBytesNoCopy(kCFAllocatorDefault, static_cast<const UInt8 *>(file), CFIndex(bytes), kCFAllocatorNull));
    if (!data) return false;
    Held<CGImageSourceRef> source(CGImageSourceCreateWithData(data.it, nullptr));
    if (!source) return false;
    Held<CGImageRef> image(CGImageSourceCreateImageAtIndex(source.it, 0, nullptr));
    if (!image) return false;
    const size_t width = CGImageGetWidth(image.it), height = CGImageGetHeight(image.it);
    if (!width || !height || width > LARGEST || height > LARGEST) return false;
    const CGImageAlphaInfo alpha = CGImageGetAlphaInfo(image.it);
    out.width = uint32_t(width), out.height = uint32_t(height);
    out.clear = alpha != kCGImageAlphaNone && alpha != kCGImageAlphaNoneSkipFirst && alpha != kCGImageAlphaNoneSkipLast;
    out.pixels.assign(width * height * 4, 0);
    return read_plain(image.it, out) || read_drawn(image.it, out);
}

bool kit_picture_write(const FilePicture &picture, FileKind kind, double quality, std::vector<uint8_t> &file)
{
    const CFStringRef name = kind == FileKind::png ? CFSTR("public.png") : kind == FileKind::jpeg ? CFSTR("public.jpeg") : kind == FileKind::bmp ? CFSTR("com.microsoft.bmp")
        : kind == FileKind::gif ? CFSTR("com.compuserve.gif") : CFSTR("public.tiff");
    Held<CFMutableDataRef> data(CFDataCreateMutable(kCFAllocatorDefault, 0));
    Held<CGColorSpaceRef> space(CGColorSpaceCreateWithName(kCGColorSpaceSRGB));
    Held<CGDataProviderRef> provider(CGDataProviderCreateWithData(nullptr, picture.pixels.data(), picture.pixels.size(), nullptr));
    const uint32_t layout = uint32_t(picture.clear ? kCGImageAlphaFirst : kCGImageAlphaNoneSkipFirst) | uint32_t(kCGBitmapByteOrder32Little);
    Held<CGImageRef> image(CGImageCreate(picture.width, picture.height, 8, 32, size_t(picture.width) * 4, space.it, layout, provider.it, nullptr, false, kCGRenderingIntentDefault));
    if (!data || !image) return false;
    Held<CGImageDestinationRef> to(CGImageDestinationCreateWithData(data.it, name, 1, nullptr));
    if (!to) return false;
    Held<CFNumberRef> number(CFNumberCreate(nullptr, kCFNumberDoubleType, &quality));
    const void *keys[] = {kCGImageDestinationLossyCompressionQuality}, *values[] = {number.it};
    Held<CFDictionaryRef> how(quality < 0 ? nullptr : CFDictionaryCreate(nullptr, keys, values, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks));
    CGImageDestinationAddImage(to.it, image.it, how.it);
    if (!CGImageDestinationFinalize(to.it)) return false;
    file.assign(CFDataGetBytePtr(data.it), CFDataGetBytePtr(data.it) + CFDataGetLength(data.it));
    return true;
}
#else
bool kit_picture_read(const void *, size_t, FilePicture &) { return false; }
bool kit_picture_write(const FilePicture &, FileKind, double, std::vector<uint8_t> &) { return false; }
#endif

/* 0xAARRGGBB from the top, for the clipboard. */
extern "C" uint32_t *kit_picture_pixels(const void *file, size_t bytes, int *width, int *height)
{
    FilePicture picture;
    if (!kit_picture_read(file, bytes, picture)) return nullptr;
    auto *pixels = static_cast<uint32_t *>(malloc(picture.pixels.size()));
    if (pixels) memcpy(pixels, picture.pixels.data(), picture.pixels.size());
    *width = int(picture.width), *height = int(picture.height);
    return pixels;
}
