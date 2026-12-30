// GetDIBits and StretchDIBits for converted programs, using the kit's GDI bitmaps and blitters.
// Formats follow Microsoft's BITMAPINFO documentation: 1/4/8/16/24/32-bit BI_RGB and 16/32-bit
// BI_BITFIELDS source DIBs; GetDIBits writes 8/16/24/32-bit output (bit depths it cannot convert
// are logged under GUEST_TRACE and fail with ERROR_INVALID_PARAMETER).
#include "bridge.h"
#include "../../kit/src/window/kit.h"

extern "C" {
#include "../../kit/src/compat/gdi_internal.h"
}

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>

namespace {

void legacy_trace(const char *format, ...)
{
    if (!getenv("GUEST_TRACE")) return;
    va_list args;
    va_start(args, format);
    fprintf(stderr, "legacy: ");
    vfprintf(stderr, format, args);
    fprintf(stderr, "\n");
    va_end(args);
}

GdiBitmap *bitmap_of(HBITMAP handle)
{
    return static_cast<GdiBitmap *>(gdi_typed(static_cast<const void *>(handle), RR_GDI_BITMAP));
}

uint32_t scale_channel(uint32_t value, uint32_t mask)
{
    if (!mask) return 0;
    int shift = __builtin_ctz(mask);
    uint32_t top = mask >> shift;
    return ((value & mask) >> shift) * 255u / top;
}

uint32_t bitmap_pixel(const GdiBitmap *bitmap, int x, int y_top)
{
    int row = bitmap->top_down ? y_top : bitmap->height - 1 - y_top;
    const uint8_t *line = bitmap->bits + (size_t)row * (size_t)bitmap->stride;
    if (bitmap->bpp == 32 || bitmap->bpp == 16) {
        uint32_t value = 0;
        int bytes = bitmap->bpp / 8;
        memcpy(&value, line + (size_t)x * (size_t)bytes, (size_t)bytes);
        uint32_t r = scale_channel(value, bitmap->masks[0]);
        uint32_t g = scale_channel(value, bitmap->masks[1]);
        uint32_t b = scale_channel(value, bitmap->masks[2]);
        return r << 16 | g << 8 | b;
    }
    if (bitmap->bpp == 24) return (uint32_t)line[x * 3 + 2] << 16 | (uint32_t)line[x * 3 + 1] << 8 | line[x * 3];
    unsigned index;
    if (bitmap->bpp == 8) index = line[x];
    else if (bitmap->bpp == 4) index = line[x / 2] >> (x & 1 ? 0 : 4) & 15;
    else index = line[x / 8] >> (7 - x % 8) & 1;
    if (index >= bitmap->color_count || index >= 256) return 0;
    uint32_t quad;
    memcpy(&quad, bitmap->colors[index], sizeof quad);
    return quad & 0xffffffu; /* stored blue, green, red, unused */
}

uint32_t pack_pixel(uint32_t rgb, const uint32_t masks[3])
{
    uint32_t r = (rgb >> 16) & 0xff, g = (rgb >> 8) & 0xff, b = rgb & 0xff;
    uint32_t value = 0;
    if (masks[0]) value |= (uint32_t)((r * (masks[0] >> __builtin_ctz(masks[0])) + 127) / 255) << __builtin_ctz(masks[0]);
    if (masks[1]) value |= (uint32_t)((g * (masks[1] >> __builtin_ctz(masks[1])) + 127) / 255) << __builtin_ctz(masks[1]);
    if (masks[2]) value |= (uint32_t)((b * (masks[2] >> __builtin_ctz(masks[2])) + 127) / 255) << __builtin_ctz(masks[2]);
    return value;
}

struct GuestDib {
    int width, height;
    bool top_down;
    uint16_t bpp;
    size_t stride;
    const uint8_t *bits;
    const uint8_t *palette;
    uint32_t color_count;
    uint32_t masks[3];
    std::shared_ptr<void> unpacked; // what bits and palette are part of, when the program's were packed as runs
};

bool open_guest_dib(const BITMAPINFO *info, const void *bits, GuestDib *dib, const char *who)
{
    if (!info || !bits) {
        legacy_trace("%s: missing BITMAPINFO or bits", who);
        SetLastError(ERROR_INVALID_PARAMETER);
        return false;
    }
    const BITMAPINFOHEADER *h = &info->bmiHeader;
    if (h->biSize < sizeof(BITMAPINFOHEADER) || h->biSize > 4096) {
        legacy_trace("%s: BITMAPCOREHEADER or unknown header size %lu is not supported", who, (unsigned long)h->biSize);
        SetLastError(ERROR_INVALID_PARAMETER);
        return false;
    }
    if (h->biWidth <= 0 || h->biWidth > 32768 || !h->biHeight || h->biHeight > 32768 || h->biHeight < -32768) {
        legacy_trace("%s: bad DIB dimensions %ldx%ld", who, (long)h->biWidth, (long)h->biHeight);
        SetLastError(ERROR_INVALID_PARAMETER);
        return false;
    }
    uint16_t bpp = h->biBitCount;
    bool masked = h->biCompression == BI_BITFIELDS && (bpp == 16 || bpp == 32);
    if (bpp != 1 && bpp != 4 && bpp != 8 && bpp != 16 && bpp != 24 && bpp != 32) {
        legacy_trace("%s: %u-bit DIB is not supported", who, bpp);
        SetLastError(ERROR_INVALID_PARAMETER);
        return false;
    }
    if (kit_dib_is_packed(info)) {
        const void *plain;
        BITMAPINFO *made = kit_dib_unpacked(info, bits, 0, &plain);
        if (!made || !open_guest_dib(made, plain, dib, who)) return free(made), false;
        dib->unpacked.reset(made, free);
        return true;
    }
    if (h->biCompression != BI_RGB && !masked) {
        legacy_trace("%s: DIB compression %lu is not supported", who, (unsigned long)h->biCompression);
        SetLastError(ERROR_INVALID_PARAMETER);
        return false;
    }
    *dib = GuestDib();
    dib->width = (int)h->biWidth;
    dib->height = h->biHeight < 0 ? -(int)h->biHeight : (int)h->biHeight;
    dib->top_down = h->biHeight < 0;
    dib->bpp = bpp;
    dib->bits = static_cast<const uint8_t *>(bits);
    dib->stride = ((size_t)dib->width * bpp + 31) / 32 * 4;
    dib->palette = reinterpret_cast<const uint8_t *>(info) + h->biSize;
    if (bpp <= 8) {
        uint32_t count = h->biClrUsed ? h->biClrUsed : 1u << bpp;
        dib->color_count = count > 256 ? 256 : count;
    }
    if (masked) {
        memcpy(dib->masks, dib->palette, sizeof dib->masks);
    } else if (bpp == 16) {
        static const uint32_t rgb555[3] = {0x7c00, 0x03e0, 0x001f};
        memcpy(dib->masks, rgb555, sizeof rgb555);
    } else if (bpp == 32) {
        static const uint32_t bgrx[3] = {0xff0000, 0x00ff00, 0x0000ff};
        memcpy(dib->masks, bgrx, sizeof bgrx);
    }
    return true;
}

uint32_t guest_dib_pixel(const GuestDib *dib, int x, int y_top)
{
    int row = dib->top_down ? y_top : dib->height - 1 - y_top;
    const uint8_t *line = dib->bits + (size_t)row * dib->stride;
    if (dib->bpp == 32 || dib->bpp == 16) {
        uint32_t value = 0;
        int bytes = dib->bpp / 8;
        memcpy(&value, line + (size_t)x * (size_t)bytes, (size_t)bytes);
        uint32_t r = scale_channel(value, dib->masks[0]);
        uint32_t g = scale_channel(value, dib->masks[1]);
        uint32_t b = scale_channel(value, dib->masks[2]);
        return r << 16 | g << 8 | b;
    }
    if (dib->bpp == 24) return (uint32_t)line[x * 3 + 2] << 16 | (uint32_t)line[x * 3 + 1] << 8 | line[x * 3];
    unsigned index;
    if (dib->bpp == 8) index = line[x];
    else if (dib->bpp == 4) index = line[x / 2] >> (x & 1 ? 0 : 4) & 15;
    else index = line[x / 8] >> (7 - x % 8) & 1;
    if (index >= dib->color_count) return 0;
    uint32_t quad;
    memcpy(&quad, dib->palette + (size_t)index * 4, sizeof quad);
    return quad & 0xffffffu;
}

} // namespace

extern "C" void bridge_GetDIBits(Cpu *c)
{
    HBITMAP handle = take<HBITMAP>(argument(c, 1));
    UINT start = argument(c, 2), lines = argument(c, 3);
    uint32_t bits_at = argument(c, 4), info_at = argument(c, 5);
    UINT usage = argument(c, 6);
    GdiBitmap *bitmap = bitmap_of(handle);
    if (!bitmap || !info_at || usage != DIB_RGB_COLORS) {
        legacy_trace("GetDIBits: bad bitmap, BITMAPINFO or usage %u", usage);
        SetLastError(ERROR_INVALID_PARAMETER);
        finish(c, 0, 7);
        return;
    }
    BITMAPINFO *info = pointer<BITMAPINFO>(info_at);
    BITMAPINFOHEADER *header = &info->bmiHeader;
    if (header->biSize < sizeof(BITMAPINFOHEADER)) {
        legacy_trace("GetDIBits: BITMAPCOREHEADER is not supported");
        SetLastError(ERROR_INVALID_PARAMETER);
        finish(c, 0, 7);
        return;
    }
    if (!bits_at) {
        WORD asked_format = header->biBitCount;
        header->biWidth = bitmap->width;
        header->biHeight = bitmap->height; /* a DDB has no DIB orientation: report bottom-up */
        header->biPlanes = 1;
        header->biBitCount = bitmap->bpp;
        header->biCompression = BI_RGB;
        size_t stride = ((size_t)bitmap->width * bitmap->bpp + 31) / 32 * 4;
        header->biSizeImage = (DWORD)(stride * (size_t)bitmap->height);
        header->biXPelsPerMeter = header->biYPelsPerMeter = 0;
        header->biClrUsed = bitmap->bpp <= 8 ? 1u << bitmap->bpp : 0;
        header->biClrImportant = 0;
        if (bitmap->bpp <= 8 && asked_format) {
            uint32_t count = 1u << bitmap->bpp;
            memcpy(reinterpret_cast<uint8_t *>(info) + header->biSize, bitmap->colors, count * 4);
        }
        finish(c, (uint32_t)bitmap->height, 7);
        return;
    }
    WORD out_bits = header->biBitCount;
    int out_height = header->biHeight;
    DWORD out_compression = header->biCompression;
    bool masked = out_compression == BI_BITFIELDS && (out_bits == 16 || out_bits == 32);
    if (out_compression != BI_RGB && !masked) {
        legacy_trace("GetDIBits: output compression %lu is not supported", (unsigned long)out_compression);
        SetLastError(ERROR_INVALID_PARAMETER);
        finish(c, 0, 7);
        return;
    }
    if (out_bits != 8 && out_bits != 16 && out_bits != 24 && out_bits != 32) {
        legacy_trace("GetDIBits: %u-bit output is not supported", out_bits);
        SetLastError(ERROR_INVALID_PARAMETER);
        finish(c, 0, 7);
        return;
    }
    uint32_t out_masks[3] = {0, 0, 0};
    if (masked) {
        const uint8_t *palette = reinterpret_cast<const uint8_t *>(info) + header->biSize;
        memcpy(out_masks, palette, sizeof out_masks);
    } else if (out_bits == 16) {
        out_masks[0] = 0x7c00, out_masks[1] = 0x03e0, out_masks[2] = 0x001f;
    } else if (out_bits == 32) {
        out_masks[0] = 0xff0000, out_masks[1] = 0x00ff00, out_masks[2] = 0x0000ff;
    }
    int width = bitmap->width, height = bitmap->height;
    if (start >= (UINT)height) {
        finish(c, 0, 7);
        return;
    }
    UINT count = lines > height - start ? (UINT)(height - start) : lines;
    if (!count) {
        finish(c, 0, 7);
        return;
    }
    bool top_down = out_height < 0;
    size_t out_stride = ((size_t)width * out_bits + 31) / 32 * 4;
    uint8_t *out = pointer<uint8_t>(bits_at);
    for (UINT n = 0; n < count; ++n) {
        UINT dib_row = start + n;
        int source_y = top_down ? (int)dib_row : height - 1 - (int)dib_row;
        uint8_t *line = out + (size_t)n * out_stride;
        for (int x = 0; x < width; ++x) {
            uint32_t rgb = bitmap_pixel(bitmap, x, source_y);
            if (out_bits == 32) {
                uint32_t value = masked ? pack_pixel(rgb, out_masks) : rgb;
                memcpy(line + (size_t)x * 4, &value, 4);
            } else if (out_bits == 24) {
                line[x * 3] = (uint8_t)(rgb & 0xff);
                line[x * 3 + 1] = (uint8_t)((rgb >> 8) & 0xff);
                line[x * 3 + 2] = (uint8_t)((rgb >> 16) & 0xff);
            } else if (out_bits == 16) {
                uint32_t value = pack_pixel(rgb, out_masks);
                line[x * 2] = (uint8_t)(value & 0xff);
                line[x * 2 + 1] = (uint8_t)((value >> 8) & 0xff);
            } else {
                uint32_t r = (rgb >> 16) & 0xff, g = (rgb >> 8) & 0xff, b = rgb & 0xff;
                line[x] = (uint8_t)((r >> 5) << 5 | (g >> 5) << 2 | (b >> 6));
            }
        }
    }
    header->biWidth = width;
    header->biHeight = out_height;
    header->biPlanes = 1;
    header->biBitCount = out_bits;
    header->biCompression = out_compression;
    header->biSizeImage = (DWORD)(out_stride * (size_t)height);
    header->biClrUsed = out_bits == 8 ? 256 : 0;
    header->biClrImportant = 0;
    if (out_bits == 8) {
        uint8_t *palette = reinterpret_cast<uint8_t *>(info) + header->biSize;
        for (uint32_t i = 0; i < 256; ++i) {
            uint8_t r = (uint8_t)(((i >> 5) & 7) * 255 / 7);
            uint8_t g = (uint8_t)(((i >> 2) & 7) * 255 / 7);
            uint8_t b = (uint8_t)((i & 3) * 255 / 3);
            palette[i * 4] = b;
            palette[i * 4 + 1] = g;
            palette[i * 4 + 2] = r;
            palette[i * 4 + 3] = 0;
        }
    }
    finish(c, count, 7);
}

extern "C" void bridge_StretchDIBits(Cpu *c)
{
    HDC dc = take<HDC>(argument(c, 0));
    int x_dest = (int32_t)argument(c, 1), y_dest = (int32_t)argument(c, 2);
    int width_dest = (int32_t)argument(c, 3), height_dest = (int32_t)argument(c, 4);
    int x_src = (int32_t)argument(c, 5), y_src = (int32_t)argument(c, 6);
    int width_src = (int32_t)argument(c, 7), height_src = (int32_t)argument(c, 8);
    uint32_t bits_at = argument(c, 9), info_at = argument(c, 10);
    UINT usage = argument(c, 11);
    DWORD rop = argument(c, 12);
    GdiDC *gdi = gdi_dc(static_cast<const void *>(dc));
    const BITMAPINFO *info = info_at ? pointer<const BITMAPINFO>(info_at) : nullptr;
    if (!gdi || !info || !bits_at || usage != DIB_RGB_COLORS) {
        legacy_trace("StretchDIBits: bad DC, BITMAPINFO, bits or usage %u", usage);
        SetLastError(ERROR_INVALID_PARAMETER);
        finish(c, 0, 13);
        return;
    }
    if (info->bmiHeader.biCompression == 4 || info->bmiHeader.biCompression == 5) { /* BI_JPEG, BI_PNG */
        legacy_trace("StretchDIBits: embedded JPEG/PNG images are not supported");
        SetLastError(ERROR_NOT_SUPPORTED);
        finish(c, (uint32_t)GDI_ERROR, 13);
        return;
    }
    GuestDib source;
    if (!open_guest_dib(info, pointer<const void>(bits_at), &source, "StretchDIBits")) {
        finish(c, 0, 13);
        return;
    }
    if (!width_dest || !height_dest) {
        finish(c, 0, 13);
        return;
    }
    HBITMAP bitmap = CreateCompatibleBitmap(dc, source.width, source.height);
    GdiBitmap *pixels = bitmap_of(bitmap);
    if (!pixels || pixels->bpp != 32) {
        if (bitmap) DeleteObject(bitmap);
        legacy_trace("StretchDIBits: could not make a source bitmap");
        finish(c, 0, 13);
        return;
    }
    for (int y = 0; y < source.height; ++y) {
        for (int x = 0; x < source.width; ++x) {
            uint32_t rgb = guest_dib_pixel(&source, x, y);
            int row = pixels->top_down ? y : pixels->height - 1 - y;
            uint32_t *at = reinterpret_cast<uint32_t *>(pixels->bits + (size_t)row * (size_t)pixels->stride) + x;
            *at = rgb;
        }
    }
    HDC memory = CreateCompatibleDC(dc);
    HGDIOBJ old = memory ? SelectObject(memory, bitmap) : nullptr;
    BOOL done = FALSE;
    if (memory) {
        if (width_src == width_dest && height_src == height_dest && width_src >= 0 && height_src >= 0 && width_dest >= 0 && height_dest >= 0)
            done = BitBlt(dc, x_dest, y_dest, width_dest, height_dest, memory, x_src, y_src, rop);
        else
            done = StretchBlt(dc, x_dest, y_dest, width_dest, height_dest, memory, x_src, y_src, width_src, height_src, rop);
        SelectObject(memory, old);
        DeleteDC(memory);
    }
    DeleteObject(bitmap);
    if (!done) {
        legacy_trace("StretchDIBits: blit failed");
        finish(c, 0, 13);
        return;
    }
    finish(c, (uint32_t)height_dest, 13);
}
