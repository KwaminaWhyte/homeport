/* GDI+'s pictures by the name of a file, to and from GDI's bitmaps, and drawn into a DC. */
#include "image.h"

#include <algorithm>
#include <cmath>
#include <memory>

struct GpGraphics { HDC dc; GpImage *picture; InterpolationMode mode; }; /* draws into one of the two */

static void close_file(HANDLE file) { if (file != INVALID_HANDLE_VALUE) CloseHandle(file); }
using File = std::unique_ptr<void, decltype(&close_file)>;

GpStatus WINAPI GdipLoadImageFromFile(const WCHAR *name, GpImage **out)
{
    if (out) *out = nullptr;
    if (!kit_gdiplus_started()) return GdiplusNotInitialized;
    if (!name || !out) return InvalidParameter;
    const File file(CreateFileW(name, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr), close_file);
    if (file.get() == INVALID_HANDLE_VALUE) return FileNotFound;
    std::vector<BYTE> all(GetFileSize(file.get(), nullptr));
    DWORD got = 0;
    if (all.empty() || !ReadFile(file.get(), all.data(), (DWORD)all.size(), &got, nullptr) || got != all.size()) return InvalidParameter;
    const GpStatus status = kit_gdiplus_from_file(all.data(), all.size(), out);
    return status == InvalidParameter ? OutOfMemory : status; /* what Windows says to a file that is no picture */
}
GpStatus WINAPI GdipCreateBitmapFromFile(const WCHAR *name, GpBitmap **bitmap) { const GpStatus status = GdipLoadImageFromFile(name, bitmap); return status == OutOfMemory ? InvalidParameter : status; }

GpStatus WINAPI GdipSaveImageToFile(GpImage *image, const WCHAR *name, const CLSID *encoder, const EncoderParameters *parameters)
{
    std::vector<uint8_t> all;
    if (!name) return InvalidParameter;
    if (const GpStatus status = kit_gdiplus_to_file(image, encoder, parameters, all); status != Ok) return status;
    const File file(CreateFileW(name, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr), close_file);
    DWORD done = 0;
    return file.get() != INVALID_HANDLE_VALUE && WriteFile(file.get(), all.data(), (DWORD)all.size(), &done, nullptr) && done == all.size() ? Ok : Win32Error;
}

/* Colors multiplied by alpha, over the background where the picture is clear. */
GpStatus WINAPI GdipCreateHBITMAPFromBitmap(GpBitmap *bitmap, HBITMAP *out, ARGB background)
{
    if (!bitmap || !out) return InvalidParameter;
    if (bitmap->locked) return WrongState;
    BITMAPINFO info = {};
    info.bmiHeader.biSize = sizeof info.bmiHeader, info.bmiHeader.biWidth = bitmap->width, info.bmiHeader.biHeight = -bitmap->height;
    info.bmiHeader.biPlanes = 1, info.bmiHeader.biBitCount = 32;
    void *bits = nullptr;
    *out = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!*out) return OutOfMemory;
    BYTE under[4];
    kit_gdiplus_row((const BYTE *)&background, PixelFormat32bppARGB, under, PixelFormat32bppPARGB, 1);
    for (INT y = 0; y < bitmap->height; ++y) {
        BYTE *to = (BYTE *)bits + (size_t)y * (size_t)bitmap->width * 4;
        kit_gdiplus_row(bitmap->at(0, y), bitmap->format, to, PixelFormat32bppPARGB, bitmap->width);
        for (INT x = 0; background && x < bitmap->width; ++x, to += 4) {
            const unsigned clear = 255u - to[3];
            for (int c = 0; c < 4; ++c) to[c] = (BYTE)std::min(255u, to[c] + (under[c] * clear + 127) / 255);
        }
    }
    return Ok;
}
GpStatus WINAPI GdipCreateBitmapFromHBITMAP(HBITMAP from, HPALETTE, GpBitmap **out)
{
    BITMAP about = {};
    if (out) *out = nullptr;
    if (!out || !GetObjectA(from, sizeof about, &about)) return InvalidParameter;
    if (const GpStatus status = GdipCreateBitmapFromScan0(about.bmWidth, std::abs(about.bmHeight), 0, PixelFormat32bppRGB, nullptr, out); status != Ok) return status;
    BITMAPINFO info = {};
    info.bmiHeader.biSize = sizeof info.bmiHeader, info.bmiHeader.biWidth = (*out)->width, info.bmiHeader.biHeight = -(*out)->height;
    info.bmiHeader.biPlanes = 1, info.bmiHeader.biBitCount = 32;
    HDC dc = CreateCompatibleDC(nullptr);
    const int lines = GetDIBits(dc, from, 0, (UINT)(*out)->height, (*out)->first, &info, DIB_RGB_COLORS);
    DeleteDC(dc);
    if (lines == (*out)->height) return Ok;
    GdipDisposeImage(*out), *out = nullptr;
    return Win32Error;
}

GpStatus WINAPI GdipCreateFromHDC(HDC dc, GpGraphics **out)
{
    if (!kit_gdiplus_started()) return GdiplusNotInitialized;
    if (!dc || !out) return InvalidParameter;
    return *out = new GpGraphics{dc, nullptr, InterpolationModeBilinear}, Ok;
}
GpStatus WINAPI GdipGetImageGraphicsContext(GpImage *image, GpGraphics **out)
{
    if (!image || !out) return InvalidParameter;
    return *out = new GpGraphics{nullptr, image, InterpolationModeBilinear}, Ok;
}
/* The kinds between the nearest pixel and the mix of four are all that mix. */
GpStatus WINAPI GdipSetInterpolationMode(GpGraphics *graphics, InterpolationMode mode)
{
    if (!graphics || mode < InterpolationModeDefault || mode > InterpolationModeHighQualityBicubic) return InvalidParameter;
    return graphics->mode = mode, Ok;
}
GpStatus WINAPI GdipGetInterpolationMode(GpGraphics *graphics, InterpolationMode *mode) { return graphics && mode ? *mode = graphics->mode, Ok : InvalidParameter; }
GpStatus WINAPI GdipDeleteGraphics(GpGraphics *graphics) { return graphics ? delete graphics, Ok : InvalidParameter; }

/* Into another picture there is no GDI: every pixel is mixed here, from the four beside its place unless the program wants the nearest one. */
static void sample(const BYTE *all, INT width, const GpRect &part, double x, double y, bool nearest, BYTE *out)
{
    if (!nearest) x -= 0.5, y -= 0.5;
    const int left = (int)std::floor(x), top = (int)std::floor(y);
    const double right_share = nearest ? 0 : x - left, low_share = nearest ? 0 : y - top;
    double sum[4] = {0.5, 0.5, 0.5, 0.5};
    for (int i = 0; i < 4; ++i) {
        const double share = (i & 1 ? right_share : 1 - right_share) * (i & 2 ? low_share : 1 - low_share);
        if (share <= 0) continue;
        const INT column = std::clamp(left + (i & 1), part.X, part.X + part.Width - 1), row = std::clamp(top + (i >> 1), part.Y, part.Y + part.Height - 1);
        for (int c = 0; c < 4; ++c) sum[c] += share * all[((size_t)row * (size_t)width + (size_t)column) * 4 + (size_t)c];
    }
    for (int c = 0; c < 4; ++c) out[c] = (BYTE)sum[c];
}
static GpStatus draw_into(const GpGraphics *graphics, const GpImage *image, const GpRect &to, const GpRect &part)
{
    GpImage *under = graphics->picture;
    if (under->locked) return WrongState;
    std::vector<BYTE> all((size_t)image->width * (size_t)image->height * 4), line((size_t)under->width * 4);
    for (INT y = 0; y < image->height; ++y) kit_gdiplus_row(image->at(0, y), image->format, all.data() + (size_t)y * (size_t)image->width * 4, PixelFormat32bppPARGB, image->width);
    const bool nearest = graphics->mode == InterpolationModeNearestNeighbor || (to.Width == part.Width && to.Height == part.Height);
    const INT left = std::max(to.X, 0), right = std::min(to.X + to.Width, under->width);
    for (INT y = std::max(to.Y, 0); left < right && y < std::min(to.Y + to.Height, under->height); ++y) {
        kit_gdiplus_row(under->at(left, y), under->format, line.data(), PixelFormat32bppPARGB, right - left);
        for (INT x = left; x < right; ++x) {
            BYTE over[4], *mixed = &line[(size_t)(x - left) * 4];
            sample(all.data(), image->width, part, part.X + (x - to.X + 0.5) * part.Width / to.Width, part.Y + (y - to.Y + 0.5) * part.Height / to.Height, nearest, over);
            for (int c = 0; c < 4; ++c) mixed[c] = (BYTE)std::min(255, over[c] + (mixed[c] * (255 - over[3]) + 127) / 255);
        }
        kit_gdiplus_row(line.data(), PixelFormat32bppPARGB, under->at(left, y), under->format, right - left);
    }
    return Ok;
}

GpStatus WINAPI GdipDrawImageRectRectI(GpGraphics *graphics, GpImage *image, INT x, INT y, INT width, INT height, INT from_x, INT from_y, INT from_width, INT from_height, GpUnit unit,
                                       const GpImageAttributes *attributes, DrawImageAbort, void *)
{
    if (!graphics || !image || unit != UnitPixel) return InvalidParameter;
    if (attributes) return NotImplemented;
    if (from_x < 0 || from_y < 0 || from_width <= 0 || from_height <= 0 || from_width > image->width - from_x || from_height > image->height - from_y || image->locked) return image->locked ? WrongState : InvalidParameter;
    if (width <= 0 || height <= 0) return width && height ? NotImplemented : Ok; /* a mirrored picture */
    if (graphics->picture) return draw_into(graphics, image, {x, y, width, height}, {from_x, from_y, from_width, from_height});
    HBITMAP bitmap = nullptr;
    if (const GpStatus status = GdipCreateHBITMAPFromBitmap(image, &bitmap, 0); status != Ok) return status;
    HDC from = CreateCompatibleDC(graphics->dc);
    const HGDIOBJ before = SelectObject(from, bitmap);
    const BLENDFUNCTION blend = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    const BOOL done = AlphaBlend(graphics->dc, x, y, width, height, from, from_x, from_y, from_width, from_height, blend);
    SelectObject(from, before), DeleteDC(from), DeleteObject(bitmap);
    return done ? Ok : Win32Error;
}
GpStatus WINAPI GdipDrawImageRectI(GpGraphics *graphics, GpImage *image, INT x, INT y, INT width, INT height)
{
    return image ? GdipDrawImageRectRectI(graphics, image, x, y, width, height, 0, 0, image->width, image->height, UnitPixel, nullptr, nullptr, nullptr) : InvalidParameter;
}
GpStatus WINAPI GdipDrawImageI(GpGraphics *graphics, GpImage *image, INT x, INT y) { return image ? GdipDrawImageRectI(graphics, image, x, y, image->width, image->height) : InvalidParameter; }

/* The Mac corrects colors when it shows the window, so a file's own profile is left out. Pictures here have no palette: files with one are read as 32 bits. */
GpStatus WINAPI GdipCreateBitmapFromFileICM(const WCHAR *name, GpBitmap **bitmap) { return GdipCreateBitmapFromFile(name, bitmap); }
GpStatus WINAPI GdipCreateBitmapFromStreamICM(IStream *stream, GpBitmap **bitmap) { return GdipCreateBitmapFromStream(stream, bitmap); }
GpStatus WINAPI GdipGetImagePaletteSize(GpImage *image, INT *bytes) { return image && bytes ? *bytes = sizeof(ColorPalette), Ok : InvalidParameter; }
GpStatus WINAPI GdipGetImagePalette(GpImage *image, ColorPalette *palette, INT bytes)
{
    if (!image || !palette || bytes < (INT)sizeof *palette) return InvalidParameter;
    return *palette = {}, Ok;
}
