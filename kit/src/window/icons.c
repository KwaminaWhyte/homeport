/* Icons and cursors: from resources, from files and from the program's own bits. */
#include "picture.h"

#include <stdlib.h>
#include <string.h>

enum { LARGEST = 1024, ICONS = 4096 };

typedef struct Icon {
    KitPicture picture;
    bool cursor, two_colors, stays; /* stays: one of Windows' own, which nobody can destroy */
    POINT hot;
    int system;         /* the number of Windows' own cursor */
    SDL_Cursor *shown;
} Icon;
static Icon *icons[ICONS];

static Icon *icon_of(HICON handle)
{
    for (int i = 0; handle && i < ICONS; ++i) {
        if (icons[i] == (const void *)handle) return icons[i];
    }
    return NULL;
}

const KitPicture *kit_icon_picture(HICON icon) { return icon_of(icon) ? &icon_of(icon)->picture : NULL; }

static Icon *new_icon(int width, int height)
{
    int place = 0;
    while (place < ICONS && icons[place]) ++place;
    Icon *icon = place < ICONS && width <= LARGEST && height <= LARGEST ? calloc(1, sizeof *icon) : NULL;
    if (!icon) return NULL;
    if (!kit_picture_new(&icon->picture, width, height)) return free(icon), NULL;
    return icons[place] = icon;
}

static BOOL destroy(HICON handle)
{
    Icon *icon = icon_of(handle);
    if (!icon) return SetLastError(ERROR_INVALID_HANDLE), FALSE;
    if (icon->stays) return TRUE;
    if (GetCursor() == (HCURSOR)handle) SetCursor(LoadCursorA(NULL, IDC_ARROW));
    if (icon->shown) SDL_DestroyCursor(icon->shown);
    kit_picture_free(&icon->picture);
    for (int i = 0; i < ICONS; ++i) {
        if (icons[i] == icon) icons[i] = NULL;
    }
    free(icon);
    return TRUE;
}
BOOL WINAPI DestroyIcon(HICON icon) { return destroy(icon); }
BOOL WINAPI DestroyCursor(HCURSOR cursor) { return destroy((HICON)cursor); }

HICON kit_icon_from(const KitPicture *picture, RECT part, const POINT *hot)
{
    Icon *icon = new_icon(part.right - part.left, part.bottom - part.top);
    if (!icon) return NULL;
    icon->picture.alpha = picture->alpha, icon->cursor = hot != NULL;
    if (hot) icon->hot = *hot;
    for (int y = part.top; y < part.bottom; ++y) {
        for (int x = part.left; x < part.right; ++x) {
            size_t to = (size_t)(y - part.top) * (size_t)icon->picture.width + (size_t)(x - part.left), from = (size_t)y * (size_t)picture->width + (size_t)x;
            icon->picture.color[to] = picture->color[from], icon->picture.clear[to] = picture->clear[from];
        }
    }
    return (HICON)(void *)icon;
}

static HICON resized(HICON handle, int width, int height)
{
    Icon *icon = icon_of(handle), *made;
    if (!icon || (width == icon->picture.width && height == icon->picture.height)) return handle;
    if (!(made = new_icon(width, height))) return handle;
    const KitPicture *from = &icon->picture;
    made->picture.alpha = from->alpha, made->cursor = icon->cursor, made->two_colors = icon->two_colors;
    made->hot = (POINT){MulDiv(icon->hot.x, width, from->width), MulDiv(icon->hot.y, height, from->height)};
    for (int i = 0; i < width * height; ++i) {
        size_t at = (size_t)(i / width * from->height / height) * (size_t)from->width + (size_t)(i % width * from->width / width);
        made->picture.color[i] = from->color[at], made->picture.clear[i] = from->clear[at];
    }
    destroy(handle);
    return (HICON)(void *)made;
}

/* The bits */

static bool find_alpha(KitPicture *picture)
{
    for (int i = 0; i < picture->width * picture->height; ++i) {
        if (picture->color[i] >> 24) return true;
    }
    return false;
}

/* A bitmap header with twice the icon's height, its colors, the color rows and then the rows of the mask, all from the bottom up. */
static HICON decode(const uint8_t *data, size_t size, bool cursor)
{
    BITMAPINFOHEADER header;
    POINT hot = {0, 0};
    if (cursor) { /* the hot spot stands in front */
        WORD at[2];
        if (size < sizeof at) return NULL;
        memcpy(at, data, sizeof at), data += sizeof at, size -= sizeof at;
        hot = (POINT){at[0], at[1]};
    }
    static const uint8_t png[4] = {0x89, 'P', 'N', 'G'};
    if (size > sizeof png && !memcmp(data, png, sizeof png)) {
        SDL_Surface *read = SDL_LoadPNG_IO(SDL_IOFromConstMem(data, size), true), *image = read ? SDL_ConvertSurface(read, SDL_PIXELFORMAT_ARGB8888) : NULL;
        Icon *icon = image ? new_icon(image->w, image->h) : NULL;
        for (int y = 0; icon && y < image->h; ++y) memcpy(icon->picture.color + y * image->w, (uint8_t *)image->pixels + y * image->pitch, (size_t)image->w * 4);
        if (icon) memset(icon->picture.clear, 0, (size_t)image->w * (size_t)image->h), icon->picture.alpha = true, icon->cursor = cursor, icon->hot = hot;
        SDL_DestroySurface(image), SDL_DestroySurface(read);
        return (HICON)(void *)icon;
    }
    if (size < sizeof header) return NULL;
    memcpy(&header, data, sizeof header);
    int width = header.biWidth, height = header.biHeight / 2, depth = header.biBitCount;
    if (header.biSize < sizeof header || header.biSize > size || width <= 0 || height <= 0 || width > LARGEST || height > LARGEST || header.biCompression != BI_RGB) return NULL;
    if (depth != 1 && depth != 4 && depth != 8 && depth != 16 && depth != 24 && depth != 32) return NULL;
    size_t colors = depth > 8 ? 0 : header.biClrUsed ? header.biClrUsed : (size_t)1 << depth;
    size_t row = ((size_t)width * (size_t)depth + 31) / 32 * 4, mask_row = ((size_t)width + 31) / 32 * 4;
    if (colors > 256 || size < header.biSize + colors * 4 + row * (size_t)height) return NULL;
    const uint8_t *table = data + header.biSize, *bits = table + colors * 4, *mask = bits + row * (size_t)height;
    bool masked = size >= (size_t)(mask - data) + mask_row * (size_t)height;
    Icon *icon = new_icon(width, height);
    if (!icon) return NULL;
    KitPicture *picture = &icon->picture;
    for (int y = 0; y < height; ++y) {
        const uint8_t *in = bits + row * (size_t)(height - 1 - y), *holes = mask + mask_row * (size_t)(height - 1 - y);
        for (int x = 0; x < width; ++x) {
            uint32_t color = 0;
            size_t at = (size_t)y * (size_t)width + (size_t)x;
            if (depth <= 8) {
                unsigned index = in[x * depth / 8] >> (8 - depth - x * depth % 8) & ((1u << depth) - 1);
                if (index < colors) memcpy(&color, table + index * 4, 3);
            } else if (depth == 16) {
                WORD value;
                memcpy(&value, in + x * 2, 2);
                color = (uint32_t)(value >> 10 & 31) * 255 / 31 << 16 | (uint32_t)(value >> 5 & 31) * 255 / 31 << 8 | (uint32_t)(value & 31) * 255 / 31;
            } else memcpy(&color, in + x * depth / 8, (size_t)depth / 8);
            picture->color[at] = color;
            picture->clear[at] = masked && holes[x / 8] >> (7 - x % 8) & 1;
        }
    }
    picture->alpha = depth == 32 && find_alpha(picture);
    icon->cursor = cursor, icon->hot = hot, icon->two_colors = depth == 1;
    return (HICON)(void *)icon;
}

/* Which picture of a group to take: the nearest size, then the most colors. */
typedef struct Choice { int width, height, depth; long away; } Choice;
static bool better(Choice *best, int width, int height, int depth, int wanted_width, int wanted_height)
{
    long away = labs((long)width - wanted_width) + labs((long)height - wanted_height);
    if (width < wanted_width) away += away / 2; /* one that is too large loses less */
    if (best->width && (away > best->away || (away == best->away && depth <= best->depth))) return false;
    *best = (Choice){width, height, depth, away};
    return true;
}

typedef struct Entry { int width, height, depth; } Entry;
static Entry read_entry(const uint8_t *at, bool cursor)
{
    WORD words[4];
    memcpy(words, at, sizeof words);
    if (cursor) return (Entry){words[0], words[1] / 2, words[2] * words[3]};
    return (Entry){at[0] ? at[0] : 256, at[1] ? at[1] : 256, max(words[3], at[2] == 2 ? 1 : at[2] == 16 ? 4 : at[2] ? 8 : 8)};
}

int WINAPI LookupIconIdFromDirectoryEx(PBYTE group, BOOL is_icon, int width, int height, UINT flags)
{
    WORD head[3], id;
    Choice best = {0};
    int found = 0;
    (void)flags;
    if (!group) return 0;
    memcpy(head, group, sizeof head);
    if (head[0] || head[1] != (is_icon ? 1 : 2)) return 0;
    for (int i = 0; i < head[2]; ++i) {
        const uint8_t *at = group + sizeof head + i * 14;
        Entry entry = read_entry(at, !is_icon);
        if (!width) width = entry.width;
        if (!height) height = entry.height;
        memcpy(&id, at + 12, sizeof id);
        if (better(&best, entry.width, entry.height, entry.depth, width, height)) found = id;
    }
    return found;
}
int WINAPI LookupIconIdFromDirectory(PBYTE group, BOOL is_icon) { return LookupIconIdFromDirectoryEx(group, is_icon, 32, 32, 0); }

HICON WINAPI CreateIconFromResourceEx(PBYTE data, DWORD size, BOOL is_icon, DWORD version, int width, int height, UINT flags)
{
    (void)version;
    HICON icon = data ? decode(data, size, !is_icon) : NULL;
    if (!icon) return SetLastError(ERROR_RESOURCE_DATA_NOT_FOUND), NULL;
    if (flags & LR_DEFAULTSIZE) width = width ? width : 32, height = height ? height : 32;
    const KitPicture *picture = kit_icon_picture(icon);
    return resized(icon, width ? width : picture->width, height ? height : picture->height);
}
HICON WINAPI CreateIconFromResource(PBYTE data, DWORD size, BOOL is_icon, DWORD version)
{
    return CreateIconFromResourceEx(data, size, is_icon, version, 0, 0, LR_DEFAULTSIZE);
}

HICON kit_load_icon(HINSTANCE instance, LPCSTR name, bool cursor, int width, int height)
{
    HRSRC found = FindResourceA(instance, name, cursor ? (LPCSTR)RT_GROUP_CURSOR : (LPCSTR)RT_GROUP_ICON);
    BYTE *group = found && SizeofResource(instance, found) >= 6 ? LockResource(LoadResource(instance, found)) : NULL;
    int id = group ? LookupIconIdFromDirectoryEx(group, !cursor, width, height, 0) : 0;
    HRSRC one = id ? FindResourceA(instance, (LPCSTR)MAKEINTRESOURCE(id), cursor ? (LPCSTR)RT_CURSOR : (LPCSTR)RT_ICON) : NULL;
    if (!one) return SetLastError(ERROR_RESOURCE_NAME_NOT_FOUND), NULL;
    return CreateIconFromResourceEx(LockResource(LoadResource(instance, one)), SizeofResource(instance, one), !cursor, 0x30000, width, height, 0);
}

/* An .ico or .cur file, or the first picture of an .ani file. */
static HICON from_bytes(const uint8_t *data, size_t size, int width, int height)
{
    WORD head[3];
    Choice best = {0};
    if (size > 12 && !memcmp(data, "RIFF", 4) && !memcmp(data + 8, "ACON", 4)) {
        for (size_t at = 12; at + 8 <= size;) {
            uint32_t length;
            memcpy(&length, data + at + 4, sizeof length);
            if (!memcmp(data + at, "LIST", 4)) { at += 12; continue; }
            if (length > size - at - 8) break;
            if (!memcmp(data + at, "icon", 4)) return from_bytes(data + at + 8, length, width, height);
            at += 8 + (size_t)length + (length & 1);
        }
        return NULL;
    }
    if (size < sizeof head) return NULL;
    memcpy(head, data, sizeof head);
    if (head[0] || (head[1] != 1 && head[1] != 2) || size < sizeof head + (size_t)head[2] * 16) return NULL;
    const uint8_t *chosen = NULL;
    for (int i = 0; i < head[2]; ++i) {
        const uint8_t *at = data + sizeof head + i * 16;
        int wide = at[0] ? at[0] : 256, high = at[1] ? at[1] : 256;
        WORD depth;
        memcpy(&depth, at + 6, sizeof depth);
        if (better(&best, wide, high, head[1] == 1 ? depth : 0, width ? width : wide, height ? height : high)) chosen = at;
    }
    uint32_t place[2]; /* its size and where it is */
    if (!chosen) return NULL;
    memcpy(place, chosen + 8, sizeof place);
    if (place[1] > size || place[0] > size - place[1]) return NULL;
    HICON icon = decode(data + place[1], place[0], false);
    if (icon && head[1] == 2) {
        WORD hot[2];
        memcpy(hot, chosen + 4, sizeof hot);
        icon_of(icon)->cursor = true, icon_of(icon)->hot = (POINT){hot[0], hot[1]};
    }
    return icon ? resized(icon, width ? width : icon_of(icon)->picture.width, height ? height : icon_of(icon)->picture.height) : NULL;
}

HICON kit_icon_file(LPCSTR name, int width, int height)
{
    HANDLE file = CreateFileA(name, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) return NULL;
    DWORD size = GetFileSize(file, NULL), got = 0;
    uint8_t *data = size && size != INVALID_FILE_SIZE ? malloc(size) : NULL;
    HICON icon = data && ReadFile(file, data, size, &got, NULL) && got == size ? from_bytes(data, size, width, height) : NULL;
    free(data);
    CloseHandle(file);
    if (!icon) SetLastError(ERROR_RESOURCE_DATA_NOT_FOUND);
    return icon;
}
HCURSOR WINAPI LoadCursorFromFileA(LPCSTR name) { return (HCURSOR)kit_icon_file(name, 0, 0); }

/* Windows' own */

static const char *const arrow[] = {
    "#", "##", "#.#", "#..#", "#...#", "#....#", "#.....#", "#......#", "#.......#", "#........#", "#.....#####", "#..#..#", "#.# #..#", "##  #..#",
    "#    #..#", "     #..#", "      #..#", "      #..#", "       ##"};

static HICON draw_own(int id, bool cursor)
{
    Icon *icon = new_icon(32, 32);
    if (!icon) return NULL;
    icon->stays = true, icon->cursor = cursor, icon->system = cursor ? id : 0;
    if (cursor) { /* the Mac shows its own; this one is for a program that looks at it */
        for (int y = 0; y < (int)SDL_arraysize(arrow); ++y) {
            for (int x = 0; arrow[y][x]; ++x) {
                if (arrow[y][x] != ' ') icon->picture.clear[y * 32 + x] = 0, icon->picture.color[y * 32 + x] = arrow[y][x] == '.' ? 0xffffff : 0;
            }
        }
        return (HICON)(void *)icon;
    }
    const uint32_t ground = id == 32513 ? 0xff0000 : id == 32515 ? 0xffff00 : id == 32514 || id == 32516 ? 0xffffff : 0xc0c0c0;
    const uint32_t ink = id == 32513 ? 0xffffff : id == 32514 || id == 32516 ? 0x0000ff : 0;
    for (int i = 0; i < 32 * 32; ++i) {
        int x = i % 32, y = i / 32, dx = 2 * x - 31, dy = 2 * y - 31;
        bool inside = id == 32515 ? y > 1 && y < 30 && abs(dx) <= y : id == 32512 || id == 32517 ? x > 1 && x < 30 && y > 3 && y < 28 : dx * dx + dy * dy <= 29 * 29;
        bool mark = id == 32513 ? (abs(dx - dy) < 5 || abs(dx + dy) < 5) && abs(dx) < 15
                  : id == 32512 || id == 32517 ? y < 9 : abs(dx) < 4 && (id == 32516 ? (y > 5 && y < 9) || (y > 11 && y < 25) : (y > 7 && y < 20) || (y > 22 && y < 26));
        if (!inside) continue;
        icon->picture.clear[i] = 0, icon->picture.color[i] = mark ? ink : ground;
    }
    return (HICON)(void *)icon;
}

HICON WINAPI LoadIconA(HINSTANCE instance, LPCSTR name)
{
    static HICON own[6];
    unsigned id = IS_INTRESOURCE(name) ? (unsigned)(UINT_PTR)name - 32512 : 6;
    if (instance || id >= 6) return kit_load_icon(instance, name, false, 32, 32);
    return own[id] ? own[id] : (own[id] = draw_own((int)id + 32512, false));
}

HCURSOR WINAPI LoadCursorA(HINSTANCE instance, LPCSTR name)
{
    static struct { int id; HICON icon; } own[32];
    int id = IS_INTRESOURCE(name) ? (int)(UINT_PTR)name : 0;
    if (instance || id < 32512 || id > 32671) return (HCURSOR)kit_load_icon(instance, name, true, 32, 32);
    for (size_t i = 0; i < SDL_arraysize(own); ++i) {
        if (own[i].id && own[i].id != id) continue;
        if (!own[i].id) own[i].id = id, own[i].icon = draw_own(id, true);
        return (HCURSOR)own[i].icon;
    }
    return NULL;
}

static const struct { int id; SDL_SystemCursor cursor; } system_cursors[] = {
    {32512, SDL_SYSTEM_CURSOR_DEFAULT}, {32513, SDL_SYSTEM_CURSOR_TEXT}, {32514, SDL_SYSTEM_CURSOR_WAIT}, {32515, SDL_SYSTEM_CURSOR_CROSSHAIR},
    {32642, SDL_SYSTEM_CURSOR_NWSE_RESIZE}, {32643, SDL_SYSTEM_CURSOR_NESW_RESIZE}, {32644, SDL_SYSTEM_CURSOR_EW_RESIZE}, {32645, SDL_SYSTEM_CURSOR_NS_RESIZE},
    {32646, SDL_SYSTEM_CURSOR_MOVE}, {32648, SDL_SYSTEM_CURSOR_NOT_ALLOWED}, {32649, SDL_SYSTEM_CURSOR_POINTER}, {32650, SDL_SYSTEM_CURSOR_PROGRESS}};

/* What turns the ground round on Windows is black here, as the Mac's pointer cannot do that. */
uint32_t kit_cursor_point(const KitPicture *picture, size_t at)
{
    uint32_t color = picture->color[at];
    if (picture->alpha) return color; /* the mask has no say then. Unity's masks call every point clear */
    return picture->clear[at] ? (color & 0xffffff ? 0xff000000 : 0) : color | 0xff000000;
}

void kit_show_cursor_shape(HCURSOR cursor)
{
    Icon *icon = icon_of((HICON)cursor);
    if (icon && !icon->shown && icon->system) {
        for (size_t i = 0; i < SDL_arraysize(system_cursors); ++i) {
            if (system_cursors[i].id == icon->system) icon->shown = SDL_CreateSystemCursor(system_cursors[i].cursor);
        }
    } else if (icon && !icon->shown) {
        const KitPicture *picture = &icon->picture;
        SDL_Surface *image = SDL_CreateSurface(picture->width, picture->height, SDL_PIXELFORMAT_ARGB8888);
        for (int i = 0; image && i < picture->width * picture->height; ++i) {
            uint32_t *out = (uint32_t *)(void *)((uint8_t *)image->pixels + i / picture->width * image->pitch) + i % picture->width;
            *out = kit_cursor_point(picture, (size_t)i);
        }
        if (image) icon->shown = SDL_CreateColorCursor(image, icon->hot.x, icon->hot.y);
        SDL_DestroySurface(image);
    }
    SDL_SetCursor(icon && icon->shown ? icon->shown : SDL_GetDefaultCursor());
}

BOOL WINAPI GetCursorInfo(PCURSORINFO info)
{
    if (!info || info->cbSize != sizeof *info) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    info->hCursor = GetCursor(), info->ptScreenPos = kit_cursor_place();
    info->flags = kit_cursor_shows() ? CURSOR_SHOWING : 0;
    return TRUE;
}

/* The program's own */

/* Of an icon with two colors there is one bitmap, twice as high: the mask with the picture below it. */
static HBITMAP both_parts(const Icon *icon)
{
    int width = icon->picture.width, height = icon->picture.height;
    KitPicture both;
    if (!kit_picture_new(&both, width, height * 2)) return NULL;
    size_t points = (size_t)width * (size_t)height;
    memcpy(both.clear, icon->picture.clear, points);
    for (size_t i = 0; i < points; ++i) both.clear[points + i] = (icon->picture.color[i] & 0xffffff) != 0;
    HBITMAP bitmap = kit_picture_mask(&both);
    kit_picture_free(&both);
    return bitmap;
}

BOOL WINAPI GetIconInfo(HICON handle, PICONINFO out)
{
    const Icon *icon = icon_of(handle);
    if (!icon || !out) return SetLastError(icon ? ERROR_INVALID_PARAMETER : ERROR_INVALID_CURSOR_HANDLE), FALSE;
    POINT middle = {icon->picture.width / 2, icon->picture.height / 2}, hot = icon->cursor ? icon->hot : middle;
    *out = (ICONINFO){!icon->cursor, (DWORD)hot.x, (DWORD)hot.y, icon->two_colors ? both_parts(icon) : kit_picture_mask(&icon->picture),
                      icon->two_colors ? NULL : kit_picture_color(&icon->picture)};
    return TRUE;
}

/* Without a color bitmap the mask is twice as high, with the colors below. */
HICON WINAPI CreateIconIndirect(PICONINFO from)
{
    BITMAP about;
    if (!from || !GetObjectA(from->hbmMask, sizeof about, &about)) return SetLastError(ERROR_INVALID_PARAMETER), NULL;
    int width = about.bmWidth, height = from->hbmColor ? about.bmHeight : about.bmHeight / 2;
    if (from->hbmColor && GetObjectA(from->hbmColor, sizeof about, &about)) width = about.bmWidth, height = about.bmHeight;
    Icon *icon = new_icon(width, height);
    if (!icon) return SetLastError(ERROR_NOT_ENOUGH_MEMORY), NULL;
    KitPicture whole;
    if (from->hbmColor) {
        kit_picture_take(&icon->picture, 0, 0, from->hbmColor, from->hbmMask, NULL);
        icon->picture.alpha = about.bmBitsPixel == 32 && find_alpha(&icon->picture), icon->two_colors = about.bmBitsPixel == 1;
    } else if (kit_picture_new(&whole, width, height * 2)) {
        size_t points = (size_t)width * (size_t)height;
        kit_picture_take(&whole, 0, 0, from->hbmMask, NULL, NULL);
        for (size_t i = 0; i < points; ++i) icon->picture.clear[i] = whole.color[i] & 0xffffff ? 1 : 0, icon->picture.color[i] = whole.color[i + points] & 0xffffff;
        kit_picture_free(&whole), icon->two_colors = true;
    }
    icon->cursor = !from->fIcon, icon->hot = (POINT){(LONG)from->xHotspot, (LONG)from->yHotspot};
    return (HICON)(void *)icon;
}

HICON WINAPI CreateIcon(HINSTANCE instance, int width, int height, BYTE planes, BYTE depth, const BYTE *clear, const BYTE *color)
{
    (void)instance;
    HBITMAP mask = CreateBitmap(width, height, 1, 1, clear), picture = CreateBitmap(width, height, planes, depth, color);
    ICONINFO info = {TRUE, (DWORD)width / 2, (DWORD)height / 2, mask, picture};
    HICON icon = mask && picture ? CreateIconIndirect(&info) : NULL;
    if (mask) DeleteObject(mask);
    if (picture) DeleteObject(picture);
    return icon;
}

HCURSOR WINAPI CreateCursor(HINSTANCE instance, int hot_x, int hot_y, int width, int height, const void *clear, const void *color)
{
    HICON icon = CreateIcon(instance, width, height, 1, 1, clear, color);
    if (icon) icon_of(icon)->cursor = true, icon_of(icon)->hot = (POINT){hot_x, hot_y};
    return (HCURSOR)icon;
}

HICON WINAPI CopyIcon(HICON handle)
{
    const Icon *icon = icon_of(handle);
    if (!icon) return SetLastError(ERROR_INVALID_CURSOR_HANDLE), NULL;
    HICON made = kit_icon_from(&icon->picture, (RECT){0, 0, icon->picture.width, icon->picture.height}, icon->cursor ? &icon->hot : NULL);
    if (made) icon_of(made)->system = icon->system, icon_of(made)->two_colors = icon->two_colors;
    return made;
}

HANDLE WINAPI CopyImage(HANDLE image, UINT type, int width, int height, UINT flags)
{
    BITMAP about;
    HANDLE made;
    if (type != IMAGE_BITMAP) {
        const KitPicture *picture = kit_icon_picture(image);
        if (picture && !width) width = flags & LR_DEFAULTSIZE ? 32 : picture->width;
        if (picture && !height) height = flags & LR_DEFAULTSIZE ? 32 : picture->height;
        if (picture && flags & LR_COPYRETURNORG && width == picture->width && height == picture->height) return image;
        made = picture ? (HANDLE)resized(CopyIcon(image), width, height) : NULL;
        if (made && flags & LR_COPYDELETEORG) DestroyIcon(image);
        return made;
    }
    if (!GetObjectA(image, sizeof about, &about)) return SetLastError(ERROR_INVALID_HANDLE), NULL;
    if (!width) width = about.bmWidth;
    if (!height) height = about.bmHeight;
    if (flags & LR_COPYRETURNORG && width == about.bmWidth && height == about.bmHeight) return image;
    BITMAPINFO info = {.bmiHeader = {.biSize = sizeof info.bmiHeader, .biWidth = width, .biHeight = height, .biPlanes = 1, .biBitCount = 32}};
    void *bits;
    made = flags & LR_CREATEDIBSECTION ? CreateDIBSection(NULL, &info, DIB_RGB_COLORS, &bits, NULL, 0)
                                       : CreateBitmap(width, height, 1, about.bmBitsPixel == 1 ? 1 : 32, NULL);
    HDC from = CreateCompatibleDC(NULL), to = CreateCompatibleDC(NULL);
    HGDIOBJ old_from = SelectObject(from, image), old_to = SelectObject(to, made);
    StretchBlt(to, 0, 0, width, height, from, 0, 0, about.bmWidth, about.bmHeight, SRCCOPY);
    SelectObject(from, old_from), SelectObject(to, old_to);
    DeleteDC(from), DeleteDC(to);
    if (made && flags & LR_COPYDELETEORG) DeleteObject(image);
    return made;
}

BOOL WINAPI DrawIconEx(HDC dc, int x, int y, HICON handle, int width, int height, UINT step, HBRUSH brush, UINT flags)
{
    const KitPicture *picture = kit_icon_picture(handle);
    (void)step; /* the frame of an animated cursor: each has one here */
    if (!picture) return SetLastError(ERROR_INVALID_CURSOR_HANDLE), FALSE;
    if (!width) width = flags & DI_DEFAULTSIZE ? 32 : picture->width;
    if (!height) height = flags & DI_DEFAULTSIZE ? 32 : picture->height;
    RECT to = {x, y, x + width, y + height};
    if (brush) FillRect(dc, &to, brush);
    kit_picture_draw(dc, to, picture, (RECT){0, 0, picture->width, picture->height}, (KitPictureUse){.mask = (flags & DI_MASK) != 0, .image = (flags & DI_IMAGE) != 0});
    return TRUE;
}
BOOL WINAPI DrawIcon(HDC dc, int x, int y, HICON icon) { return DrawIconEx(dc, x, y, icon, 32, 32, 0, NULL, DI_NORMAL); }
