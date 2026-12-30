/* Image lists: many small pictures of one size, some with holes, as toolbars and trees use. One above the other in one picture. */
#include "picture.h"
#include "image_list.h"

#include <commctrl.h>
#include <stdlib.h>
#include <string.h>

enum { OVERLAYS = 4, COLUMNS = 4, GROW = 4 };
#define FILE_MAGIC 0x4c49
#define FILE_VERSION 0x0101

typedef struct _IMAGELIST {
    struct _IMAGELIST *next;
    int cx, cy, count, grow;
    UINT flags;
    KitPicture all;
    COLORREF ground;
    int overlays[OVERLAYS];
    HBITMAP color, mask; /* made for ImageList_GetImageInfo */
} List;

static List *lists;

static List *list_of(HIMAGELIST handle)
{
    List *list = lists; /* the handle may be of one that is gone */
    while (list && list != handle) list = list->next;
    return list;
}
static bool has(const List *list, int index) { return list && index >= 0 && index < list->count; }
static RECT place_of(const List *list, int index) { return (RECT){0, index * list->cy, list->cx, (index + 1) * list->cy}; }

HIMAGELIST WINAPI ImageList_Create(int cx, int cy, UINT flags, int first, int grow)
{
    (void)first;
    List *list = cx > 0 && cy > 0 && cx <= 4096 && cy <= 4096 ? calloc(1, sizeof *list) : NULL;
    if (list) *list = (List){.next = lists, .cx = cx, .cy = cy, .flags = flags, .grow = max(grow, GROW), .ground = CLR_NONE, .overlays = {-1, -1, -1, -1}}, lists = list;
    return list;
}

static void changed(List *list)
{
    if (list->color) DeleteObject(list->color);
    if (list->mask) DeleteObject(list->mask);
    list->color = list->mask = NULL;
}

BOOL WINAPI ImageList_Destroy(HIMAGELIST handle)
{
    List *list = list_of(handle);
    if (!list) return FALSE;
    changed(list);
    kit_picture_free(&list->all);
    List **at = &lists;
    while (*at != list) at = &(*at)->next;
    *at = list->next;
    free(list);
    return TRUE;
}

int WINAPI ImageList_GetImageCount(HIMAGELIST handle) { return list_of(handle) ? list_of(handle)->count : 0; }

static bool resize(List *list, int count)
{
    KitPicture wider;
    if (count * list->cy > list->all.height) {
        if (!kit_picture_new(&wider, list->cx, (count + list->grow) * list->cy)) return false;
        size_t points = (size_t)list->count * (size_t)list->cx * (size_t)list->cy;
        if (points) memcpy(wider.color, list->all.color, points * 4), memcpy(wider.clear, list->all.clear, points);
        wider.alpha = list->all.alpha;
        kit_picture_free(&list->all);
        list->all = wider;
    }
    list->count = count;
    changed(list);
    return true;
}
BOOL WINAPI ImageList_SetImageCount(HIMAGELIST handle, UINT count) { return list_of(handle) && count < 0x10000 && resize(list_of(handle), (int)count); }

static void put_point(List *list, int index, int x, int y, const KitPicture *from, int fx, int fy)
{
    size_t to = (size_t)(index * list->cy + y) * (size_t)list->cx + (size_t)x, at = (size_t)fy * (size_t)from->width + (size_t)fx;
    bool inside = fx < from->width && fy < from->height;
    list->all.color[to] = inside ? from->color[at] : 0;
    list->all.clear[to] = !inside || (list->flags & ILC_MASK && from->clear[at]);
}

static void put(List *list, int index, const KitPicture *from, int left, int top)
{
    for (int i = 0; i < list->cx * list->cy; ++i) put_point(list, index, i % list->cx, i / list->cx, from, left + i % list->cx, top + i / list->cx);
    bool see_through = (list->flags & 0xfe) == ILC_COLOR32;
    for (int i = 0; see_through && !list->all.alpha && i < from->width * from->height; ++i) list->all.alpha = from->color[i] >> 24 != 0;
}

/* A bitmap holds as many as are side by side in it. */
static int add(List *list, HBITMAP color, HBITMAP mask, const COLORREF *key)
{
    BITMAP about;
    KitPicture strip;
    if (!list || !GetObjectA(color, sizeof about, &about) || !kit_picture_new(&strip, about.bmWidth, abs(about.bmHeight))) return -1;
    int first = list->count, more = about.bmWidth / list->cx;
    bool good = kit_picture_take(&strip, 0, 0, color, mask, key) && more && resize(list, first + more);
    for (int i = 0; good && i < more; ++i) put(list, first + i, &strip, i * list->cx, 0);
    kit_picture_free(&strip);
    return good ? first : -1;
}

int WINAPI ImageList_Add(HIMAGELIST handle, HBITMAP color, HBITMAP mask) { return add(list_of(handle), color, mask, NULL); }

int WINAPI ImageList_AddMasked(HIMAGELIST handle, HBITMAP color, COLORREF key)
{
    if (key == CLR_DEFAULT) { /* the point in the corner */
        HDC dc = CreateCompatibleDC(NULL);
        HGDIOBJ old = SelectObject(dc, color);
        key = GetPixel(dc, 0, 0);
        SelectObject(dc, old), DeleteDC(dc);
    }
    return add(list_of(handle), color, NULL, &key);
}

int WINAPI ImageList_ReplaceIcon(HIMAGELIST handle, int index, HICON icon)
{
    List *list = list_of(handle);
    const KitPicture *picture = kit_icon_picture(icon);
    KitPicture sized;
    if (!list || !picture || (index >= 0 && !has(list, index)) || !kit_picture_new(&sized, list->cx, list->cy)) return -1;
    for (int i = 0; i < list->cx * list->cy; ++i) { /* as large as the list wants it */
        size_t at = (size_t)(i / list->cx * picture->height / list->cy) * (size_t)picture->width + (size_t)(i % list->cx * picture->width / list->cx);
        sized.color[i] = picture->color[at], sized.clear[i] = picture->clear[at];
    }
    if (index < 0) index = resize(list, list->count + 1) ? list->count - 1 : -1;
    if (index >= 0) put(list, index, &sized, 0, 0), changed(list);
    kit_picture_free(&sized);
    return index;
}

BOOL WINAPI ImageList_Replace(HIMAGELIST handle, int index, HBITMAP color, HBITMAP mask)
{
    List *list = list_of(handle);
    KitPicture one;
    if (!has(list, index) || !kit_picture_new(&one, list->cx, list->cy)) return FALSE;
    bool good = kit_picture_take(&one, 0, 0, color, mask, NULL);
    if (good) put(list, index, &one, 0, 0), changed(list);
    kit_picture_free(&one);
    return good;
}

BOOL WINAPI ImageList_Remove(HIMAGELIST handle, int index)
{
    List *list = list_of(handle);
    if (index == -1 && list) return resize(list, 0);
    if (!has(list, index)) return FALSE;
    size_t points = (size_t)list->cx * (size_t)list->cy, at = (size_t)index * points, after = (size_t)(list->count - 1 - index) * points;
    memmove(list->all.color + at, list->all.color + at + points, after * 4), memmove(list->all.clear + at, list->all.clear + at + points, after);
    return resize(list, list->count - 1);
}

BOOL WINAPI ImageList_Copy(HIMAGELIST to_list, int to, HIMAGELIST from_list, int from, UINT flags)
{
    List *list = list_of(to_list);
    if (!list || to_list != from_list || !has(list, to) || !has(list, from)) return FALSE;
    size_t a = (size_t)to * (size_t)(list->cx * list->cy), b = (size_t)from * (size_t)(list->cx * list->cy);
    for (int i = 0; i < list->cx * list->cy; ++i, ++a, ++b) {
        uint32_t color = list->all.color[a];
        uint8_t clear = list->all.clear[a];
        list->all.color[a] = list->all.color[b], list->all.clear[a] = list->all.clear[b];
        if (flags & ILCF_SWAP) list->all.color[b] = color, list->all.clear[b] = clear;
    }
    changed(list);
    return TRUE;
}

HIMAGELIST WINAPI ImageList_Duplicate(HIMAGELIST handle)
{
    const List *list = list_of(handle);
    List *made = list ? ImageList_Create(list->cx, list->cy, list->flags, list->count, list->grow) : NULL;
    if (!made || !resize(made, list->count)) return ImageList_Destroy(made), NULL;
    size_t points = (size_t)list->count * (size_t)list->cx * (size_t)list->cy;
    if (points) memcpy(made->all.color, list->all.color, points * 4), memcpy(made->all.clear, list->all.clear, points);
    made->all.alpha = list->all.alpha, made->ground = list->ground;
    memcpy(made->overlays, list->overlays, sizeof made->overlays);
    return made;
}

BOOL WINAPI ImageList_GetIconSize(HIMAGELIST handle, int *cx, int *cy)
{
    const List *list = list_of(handle);
    if (!list || !cx || !cy) return FALSE;
    *cx = list->cx, *cy = list->cy;
    return TRUE;
}

BOOL WINAPI ImageList_SetIconSize(HIMAGELIST handle, int cx, int cy) /* which empties it */
{
    List *list = list_of(handle);
    if (!list || cx <= 0 || cy <= 0 || cx > 4096 || cy > 4096) return FALSE;
    kit_picture_free(&list->all);
    list->all = (KitPicture){0}, list->count = 0, list->cx = cx, list->cy = cy;
    changed(list);
    return TRUE;
}

COLORREF WINAPI ImageList_SetBkColor(HIMAGELIST handle, COLORREF color)
{
    List *list = list_of(handle);
    if (!list) return CLR_NONE;
    COLORREF before = list->ground;
    list->ground = color;
    return before;
}
COLORREF WINAPI ImageList_GetBkColor(HIMAGELIST handle) { return list_of(handle) ? list_of(handle)->ground : CLR_NONE; }

BOOL WINAPI ImageList_SetOverlayImage(HIMAGELIST handle, int index, int overlay)
{
    if (!has(list_of(handle), index) || overlay < 1 || overlay > OVERLAYS) return FALSE;
    handle->overlays[overlay - 1] = index;
    return TRUE;
}

BOOL WINAPI ImageList_DrawEx(HIMAGELIST handle, int index, HDC dc, int x, int y, int width, int height, COLORREF back, COLORREF fore, UINT style)
{
    const List *list = list_of(handle);
    if (!has(list, index)) return FALSE;
    RECT part = place_of(list, index), to = {x, y, x + (width ? width : list->cx), y + (height ? height : list->cy)};
    part.right = min(part.right, to.right - x), part.bottom = min(part.bottom, part.top + to.bottom - y);
    to.right = x + part.right - part.left, to.bottom = y + part.bottom - part.top;
    KitPictureUse use = {.mask = true, .image = !(style & ILD_MASK)};
    if (style & ILD_IMAGE && !(style & ILD_MASK)) use.mask = false;
    if (style & (ILD_BLEND25 | ILD_BLEND50) && fore != CLR_NONE) use.part = style & ILD_BLEND50 ? 128 : 64, use.blend = fore == CLR_DEFAULT ? GetSysColor(COLOR_HIGHLIGHT) : fore;
    if (back == CLR_DEFAULT) back = list->ground;
    if (back != CLR_NONE && !(style & (ILD_TRANSPARENT | ILD_MASK | ILD_IMAGE))) {
        HBRUSH brush = CreateSolidBrush(back);
        FillRect(dc, &to, brush);
        DeleteObject(brush);
    }
    kit_picture_draw(dc, to, &list->all, part, use);
    int overlay = (int)(style >> 8 & 15);
    if (overlay && overlay <= OVERLAYS && has(list, list->overlays[overlay - 1])) {
        RECT over = place_of(list, list->overlays[overlay - 1]);
        over.right = over.left + part.right - part.left, over.bottom = over.top + part.bottom - part.top;
        kit_picture_draw(dc, to, &list->all, over, (KitPictureUse){.mask = true, .image = true});
    }
    return TRUE;
}

BOOL WINAPI ImageList_Draw(HIMAGELIST handle, int index, HDC dc, int x, int y, UINT style)
{
    return ImageList_DrawEx(handle, index, dc, x, y, 0, 0, CLR_DEFAULT, CLR_DEFAULT, style);
}

BOOL WINAPI ImageList_DrawIndirect(const IMAGELISTDRAWPARAMS *how)
{
    const List *list = how ? list_of(how->himl) : NULL;
    if (!has(list, how ? how->i : -1)) return FALSE;
    if (how->xBitmap || how->yBitmap || how->fStyle & 0x40) kit_trace("image list", "a part of an image, or its own raster operation, is drawn whole and plain");
    return ImageList_DrawEx(how->himl, how->i, how->hdcDst, how->x, how->y, how->cx, how->cy, how->rgbBk, how->rgbFg, how->fStyle);
}

HICON WINAPI ImageList_GetIcon(HIMAGELIST handle, int index, UINT flags)
{
    (void)flags;
    return has(list_of(handle), index) ? kit_icon_from(&handle->all, place_of(handle, index), NULL) : NULL;
}

BOOL WINAPI ImageList_GetImageInfo(HIMAGELIST handle, int index, IMAGEINFO *out)
{
    List *list = list_of(handle);
    if (!has(list, index) || !out) return FALSE;
    if (!list->color) list->color = kit_picture_color(&list->all);
    if (!list->mask && list->flags & ILC_MASK) list->mask = kit_picture_mask(&list->all);
    *out = (IMAGEINFO){.hbmImage = list->color, .hbmMask = list->mask, .rcImage = place_of(list, index)};
    return TRUE;
}

HIMAGELIST WINAPI ImageList_LoadImageA(HINSTANCE instance, LPCSTR name, int cx, int grow, COLORREF key, UINT type, UINT flags)
{
    BITMAP about;
    if (type != IMAGE_BITMAP) return SetLastError(ERROR_NOT_SUPPORTED), NULL;
    HBITMAP bitmap = LoadImageA(instance, name, IMAGE_BITMAP, 0, 0, flags);
    if (!bitmap || !GetObjectA(bitmap, sizeof about, &about)) return NULL;
    HIMAGELIST list = ImageList_Create(cx ? cx : about.bmHeight, about.bmHeight, ILC_COLOR24 | (key == CLR_NONE ? 0u : ILC_MASK), about.bmWidth / max(cx, 1), grow);
    if (list && key == CLR_NONE) ImageList_Add(list, bitmap, NULL);
    else if (list) ImageList_AddMasked(list, bitmap, key);
    DeleteObject(bitmap);
    return list;
}

/* The image that follows the mouse */

static struct { List *list; POINT hot, at; HWND window; bool shows; uint32_t *points; } dragged;

static void show_drag(void)
{
    RECT from = {0};
    if (!dragged.list || !dragged.shows) return kit_show_drag(NULL, 0, 0, (POINT){0, 0});
    if (dragged.window) GetWindowRect(dragged.window, &from);
    kit_show_drag(dragged.points, dragged.list->cx, dragged.list->cy, (POINT){from.left + dragged.at.x - dragged.hot.x, from.top + dragged.at.y - dragged.hot.y});
}

BOOL WINAPI ImageList_BeginDrag(HIMAGELIST handle, int index, int hot_x, int hot_y)
{
    const List *list = list_of(handle);
    if (!has(list, index)) return FALSE;
    ImageList_EndDrag();
    List *one = ImageList_Create(list->cx, list->cy, list->flags, 1, 1);
    dragged.points = calloc((size_t)(list->cx * list->cy), 4);
    if (!one || !dragged.points || !resize(one, 1)) return ImageList_EndDrag(), FALSE;
    dragged.list = one;
    put(one, 0, &list->all, 0, index * list->cy);
    for (int i = 0; i < list->cx * list->cy; ++i) dragged.points[i] = one->all.clear[i] ? 0 : one->all.color[i] | 0xff000000;
    dragged.hot = (POINT){hot_x, hot_y};
    return TRUE;
}

void WINAPI ImageList_EndDrag(void)
{
    kit_show_drag(NULL, 0, 0, (POINT){0, 0});
    ImageList_Destroy(dragged.list);
    free(dragged.points);
    dragged.list = NULL, dragged.points = NULL, dragged.window = NULL, dragged.shows = false;
}

BOOL WINAPI ImageList_DragEnter(HWND window, int x, int y) { dragged.window = window, dragged.at = (POINT){x, y}, dragged.shows = true; return show_drag(), dragged.list != NULL; }
BOOL WINAPI ImageList_DragLeave(HWND window) { (void)window; dragged.shows = false; return show_drag(), TRUE; }
BOOL WINAPI ImageList_DragMove(int x, int y) { dragged.at = (POINT){x, y}; return show_drag(), dragged.list != NULL; }
BOOL WINAPI ImageList_DragShowNolock(BOOL show) { dragged.shows = show != 0; return show_drag(), TRUE; }

/* Another image on top of the dragged one, such as the cursor. */
BOOL WINAPI ImageList_SetDragCursorImage(HIMAGELIST handle, int index, int hot_x, int hot_y)
{
    const List *list = list_of(handle);
    if (!has(list, index) || !dragged.list) return FALSE;
    for (int i = 0; i < list->cx * list->cy; ++i) {
        int x = dragged.hot.x - hot_x + i % list->cx, y = dragged.hot.y - hot_y + i / list->cx;
        size_t at = (size_t)(index * list->cx * list->cy + i);
        if (x >= 0 && y >= 0 && x < dragged.list->cx && y < dragged.list->cy && !list->all.clear[at]) dragged.points[y * dragged.list->cx + x] = list->all.color[at] | 0xff000000;
    }
    return show_drag(), TRUE;
}

HIMAGELIST WINAPI ImageList_GetDragImage(POINT *at, POINT *hot)
{
    if (at) *at = dragged.at;
    if (hot) *hot = dragged.hot;
    return dragged.list;
}

/* As a program keeps a list in a stream: a header, a bitmap file with the pictures side by side and in rows, and one with the holes. */

#pragma pack(push, 1)
typedef struct Head { WORD magic, version, count, most, grow, cx, cy; COLORREF ground; WORD flags; SHORT overlays[OVERLAYS]; } Head;
typedef struct FileHead { WORD type; DWORD size, reserved, bits; BITMAPINFOHEADER info; } FileHead;
#pragma pack(pop)
_Static_assert(sizeof(Head) == 28 && sizeof(FileHead) == 54, "as they stand in the stream");

static HBITMAP read_bitmap(KitStreamRead read, void *context)
{
    FileHead head;
    enum { LARGEST = 1 << 26 };
    if (!read(context, &head, sizeof head) || head.type != 0x4d42 || head.info.biSize != sizeof head.info || head.info.biCompression != BI_RGB) return NULL;
    int width = head.info.biWidth, height = abs(head.info.biHeight), depth = head.info.biBitCount;
    if (width <= 0 || width > 0x8000 || height <= 0 || height > 0x40000 || depth > 32) return NULL;
    size_t colors = depth > 8 ? 0 : head.info.biClrUsed ? min(head.info.biClrUsed, 256u) : (size_t)1 << depth;
    size_t bits = ((size_t)width * (size_t)depth + 31) / 32 * 4 * (size_t)height, size = sizeof head.info + colors * 4 + bits;
    uint8_t *whole = size < LARGEST ? malloc(size) : NULL;
    HBITMAP made = NULL;
    if (whole && read(context, whole + sizeof head.info, (uint32_t)(size - sizeof head.info))) {
        memcpy(whole, &head.info, sizeof head.info);
        made = kit_create_bitmap32(width, height);
        HDC dc = CreateCompatibleDC(NULL);
        HGDIOBJ old = SelectObject(dc, made);
        SetDIBitsToDevice(dc, 0, 0, (DWORD)width, (DWORD)height, 0, 0, 0, (UINT)height, whole + size - bits, (const BITMAPINFO *)(const void *)whole, DIB_RGB_COLORS);
        SelectObject(dc, old), DeleteDC(dc);
    }
    free(whole);
    return made;
}

HIMAGELIST kit_image_list_read(KitStreamRead read, void *context)
{
    Head head;
    if (!read(context, &head, sizeof head) || head.magic != FILE_MAGIC || head.version != FILE_VERSION) return NULL;
    HBITMAP color = read_bitmap(read, context), mask = color && head.flags & ILC_MASK ? read_bitmap(read, context) : NULL;
    List *list = color && (mask || !(head.flags & ILC_MASK)) ? ImageList_Create(head.cx, head.cy, head.flags, head.count, head.grow) : NULL;
    BITMAP about;
    KitPicture all;
    if (list && GetObjectA(color, sizeof about, &about) && about.bmWidth >= list->cx && resize(list, head.count) && kit_picture_new(&all, about.bmWidth, about.bmHeight)) {
        kit_picture_take(&all, 0, 0, color, mask, NULL);
        int across = about.bmWidth / list->cx;
        for (int i = 0; i < list->count; ++i) put(list, i, &all, i % across * list->cx, i / across * list->cy);
        list->ground = head.ground;
        for (int i = 0; i < OVERLAYS; ++i) list->overlays[i] = head.overlays[i];
        kit_picture_free(&all);
    } else ImageList_Destroy(list), list = NULL;
    if (color) DeleteObject(color);
    if (mask) DeleteObject(mask);
    return list;
}

static bool write_bitmap(const List *list, bool mask, KitStreamWrite write, void *context)
{
    int across = COLUMNS * list->cx, down = (list->count + COLUMNS - 1) / COLUMNS * list->cy, depth = mask ? 1 : 24;
    size_t row = ((size_t)across * (size_t)depth + 31) / 32 * 4, bits = row * (size_t)down, table = mask ? 8 : 0;
    FileHead head = {.type = 0x4d42, .size = (DWORD)(sizeof head + table + bits), .bits = (DWORD)(sizeof head + table),
                     .info = {.biSize = sizeof head.info, .biWidth = across, .biHeight = down, .biPlanes = 1, .biBitCount = (WORD)depth, .biSizeImage = (DWORD)bits}};
    static const uint8_t black_white[8] = {0, 0, 0, 0, 255, 255, 255, 0};
    uint8_t *out = calloc(1, bits ? bits : 1);
    for (int i = 0; out && i < list->count * list->cx * list->cy; ++i) {
        int index = i / (list->cx * list->cy), rest = i % (list->cx * list->cy);
        int x = index % COLUMNS * list->cx + rest % list->cx, y = index / COLUMNS * list->cy + rest / list->cx;
        uint8_t *line = out + row * (size_t)(down - 1 - y);
        if (mask) line[x / 8] |= (uint8_t)((list->all.clear[i] != 0) << (7 - x % 8));
        else memcpy(line + x * 3, &list->all.color[i], 3);
    }
    bool good = out && write(context, &head, sizeof head) && (!mask || write(context, black_white, sizeof black_white)) && write(context, out, (uint32_t)bits);
    free(out);
    return good;
}

bool kit_image_list_write(HIMAGELIST handle, KitStreamWrite write, void *context)
{
    const List *list = list_of(handle);
    if (!list) return false;
    Head head = {FILE_MAGIC, FILE_VERSION, (WORD)list->count, (WORD)(list->count + list->grow), (WORD)list->grow, (WORD)list->cx, (WORD)list->cy, list->ground,
                 (WORD)((list->flags & ILC_MASK) | ILC_COLOR24), {0}};
    for (int i = 0; i < OVERLAYS; ++i) head.overlays[i] = (SHORT)list->overlays[i];
    return write(context, &head, sizeof head) && write_bitmap(list, false, write, context) && (!(list->flags & ILC_MASK) || write_bitmap(list, true, write, context));
}
