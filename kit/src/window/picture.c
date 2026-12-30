#include "picture.h"
#include "blit.h"

#include <stdlib.h>
#include <string.h>

bool kit_picture_new(KitPicture *picture, int width, int height)
{
    enum { LARGEST = 1 << 24 };
    *picture = (KitPicture){.width = width, .height = height};
    if (width <= 0 || height <= 0 || width > LARGEST / height) return false;
    size_t points = (size_t)width * (size_t)height;
    picture->color = calloc(points, sizeof *picture->color), picture->clear = malloc(points);
    if (!picture->color || !picture->clear) return kit_picture_free(picture), false;
    memset(picture->clear, 1, points);
    return true;
}

void kit_picture_free(KitPicture *picture)
{
    free(picture->color), free(picture->clear);
    picture->color = NULL, picture->clear = NULL;
}

static uint32_t swapped(COLORREF color) { return (uint32_t)GetRValue(color) << 16 | (uint32_t)GetGValue(color) << 8 | GetBValue(color); }

bool kit_picture_take(KitPicture *picture, int x, int y, HBITMAP color, HBITMAP mask, const COLORREF *key)
{
    const GdiBitmap *from = gdi_typed(color, RR_GDI_BITMAP), *holes = mask ? gdi_typed(mask, RR_GDI_BITMAP) : NULL;
    if (!from || (mask && !holes)) return false;
    int width = min(from->width, picture->width - x), height = min(from->height, picture->height - y);
    for (int j = 0; j < height; ++j) {
        for (int i = 0; i < width; ++i) {
            size_t at = (size_t)(y + j) * (size_t)picture->width + (size_t)(x + i);
            uint32_t raw = gdi_get_pixel(from, i, j), rgb = gdi_device_rgb(from, raw) & 0xffffff;
            bool hole = holes ? i < holes->width && j < holes->height && gdi_device_rgb(holes, gdi_get_pixel(holes, i, j)) & 0xffffff
                              : key && rgb == swapped(*key);
            if (from->bpp == 32) rgb |= raw & 0xff000000;
            if (key && hole) rgb = 0;
            picture->color[at] = rgb, picture->clear[at] = hole;
        }
    }
    return true;
}

static uint32_t mixed(uint32_t over, uint32_t under, unsigned part) /* of 256 */
{
    uint32_t out = 0;
    for (int shift = 0; shift < 24; shift += 8) {
        unsigned a = over >> shift & 0xff, b = under >> shift & 0xff;
        out |= (a * part + b * (256 - part)) / 256 << shift;
    }
    return out;
}

void kit_picture_draw(HDC handle, RECT to, const KitPicture *picture, RECT from, KitPictureUse use)
{
    GdiDC *dc = gdi_dc(handle);
    GdiBitmap *bitmap = dc ? dc->state.bitmap : NULL;
    int width = from.right - from.left, height = from.bottom - from.top;
    if (!bitmap || width <= 0 || height <= 0 || !picture->color) return;
    RRGdiPoint a = gdi_to_device(&dc->state, to.left, to.top), b = gdi_to_device(&dc->state, to.right, to.bottom);
    if (a.x >= b.x || a.y >= b.y) return;
    for (int y = max(a.y, 0); y < min(b.y, bitmap->height); ++y) {
        for (int x = max(a.x, 0); x < min(b.x, bitmap->width); ++x) {
            if (!kit_point_shows(dc, x, y)) continue;
            int sx = from.left + (int)((int64_t)(x - a.x) * width / (b.x - a.x)), sy = from.top + (int)((int64_t)(y - a.y) * height / (b.y - a.y));
            size_t at = (size_t)sy * (size_t)picture->width + (size_t)sx;
            uint32_t color = picture->color[at], ground = gdi_device_rgb(bitmap, gdi_get_pixel(bitmap, x, y)) & 0xffffff, out;
            bool clear = picture->clear[at] != 0;
            if (use.part && !clear) color = (color & 0xff000000) | mixed(swapped(use.blend), color, (unsigned)use.part);
            if (picture->alpha && use.image) {
                if (clear) continue;
                unsigned cover = color >> 24;
                out = use.mask ? mixed(color, ground, cover + (cover >> 7)) : color;
            } else {
                out = !use.mask ? ground : use.image ? (clear ? ground : 0) : clear ? 0xffffff : 0;
                if (use.image) out = use.mask ? out ^ (color & 0xffffff) : color;
            }
            gdi_put_pixel(bitmap, x, y, gdi_device_color(bitmap, RGB(out >> 16 & 0xff, out >> 8 & 0xff, out & 0xff)));
        }
    }
    bitmap->drawn = true;
    kit_dc_changed(handle);
}

HBITMAP kit_picture_color(const KitPicture *picture)
{
    HBITMAP bitmap = CreateBitmap(picture->width, picture->height, 1, 32, NULL);
    const GdiBitmap *out = gdi_typed(bitmap, RR_GDI_BITMAP);
    for (int i = 0; out && i < picture->width * picture->height; ++i) gdi_put_pixel(out, i % picture->width, i / picture->width, picture->color[i]);
    return bitmap;
}

HBITMAP kit_picture_mask(const KitPicture *picture)
{
    HBITMAP bitmap = CreateBitmap(picture->width, picture->height, 1, 1, NULL);
    const GdiBitmap *out = gdi_typed(bitmap, RR_GDI_BITMAP);
    for (int i = 0; out && i < picture->width * picture->height; ++i)
        gdi_put_pixel(out, i % picture->width, i / picture->width, gdi_device_color(out, picture->clear[i] ? RGB(255, 255, 255) : 0));
    return bitmap;
}
