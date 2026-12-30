// Image lists, and the common controls' start.
#include "bridge_absent.h"
#include "bridge_windows.h"
#include "../../kit/src/window/image_list.h"

#include <commctrl.h>

template <> HIMAGELIST take<HIMAGELIST>(uint32_t value) { return static_cast<HIMAGELIST>(object_or_number(value)); }

namespace {

void bridge_ImageList_GetImageInfo(Cpu *c)
{
    IMAGEINFO info = {};
    uint32_t out = argument(c, 2);
    BOOL good = ImageList_GetImageInfo(take<HIMAGELIST>(argument(c, 0)), static_cast<int>(argument(c, 1)), &info);
    if (good) M32(out) = number_of(info.hbmImage), M32(out + 4) = number_of(info.hbmMask), M32(out + 8) = M32(out + 12) = 0, *pointer<RECT>(out + 16) = info.rcImage;
    finish(c, static_cast<uint32_t>(good), 3);
}
void bridge_ImageList_DrawIndirect(Cpu *c) // the 32-bit structure has 14 values of 4 bytes, two of them handles
{
    uint32_t in = argument(c, 0);
    auto number = [&](uint32_t i) { return static_cast<int>(M32(in + i * 4)); };
    IMAGELISTDRAWPARAMS how = {};
    how.cbSize = sizeof how, how.himl = take<HIMAGELIST>(M32(in + 4)), how.i = number(2), how.hdcDst = take<HDC>(M32(in + 12)), how.x = number(4), how.y = number(5), how.cx = number(6), how.cy = number(7);
    how.xBitmap = number(8), how.yBitmap = number(9), how.rgbBk = M32(in + 40), how.rgbFg = M32(in + 44), how.fStyle = M32(in + 48), how.dwRop = M32(in + 52);
    finish(c, static_cast<uint32_t>(ImageList_DrawIndirect(&how)), 1);
}

// The program's own stream: ISequentialStream has Read and Write after IUnknown's three methods.
struct Stream {
    uint32_t object;
    bool move(uint32_t slot, uint32_t block, uint32_t size)
    {
        uint32_t done = guest_alloc(4), arguments[4] = {object, block, size, done};
        M32(done) = 0;
        auto result = static_cast<int32_t>(guest_callback(M32(M32(object) + slot * 4), arguments, 4));
        bool good = result >= 0 && M32(done) == size;
        guest_free(done);
        return good;
    }
};
void bridge_ImageList_Read(Cpu *c)
{
    Stream stream = {argument(c, 0)};
    auto read = [](void *context, void *out, uint32_t size) {
        uint32_t block = guest_alloc(size);
        bool good = block && static_cast<Stream *>(context)->move(3, block, size);
        if (good) std::memcpy(out, &M8(block), size);
        guest_free(block);
        return good;
    };
    finish(c, stream.object ? number_of(kit_image_list_read(read, &stream)) : 0, 1);
}
void bridge_ImageList_Write(Cpu *c)
{
    Stream stream = {argument(c, 1)};
    auto write = [](void *context, const void *data, uint32_t size) {
        uint32_t block = guest_copy(data, size);
        bool good = block && static_cast<Stream *>(context)->move(4, block, size);
        guest_free(block);
        return good;
    };
    finish(c, stream.object && kit_image_list_write(take<HIMAGELIST>(argument(c, 0)), write, &stream), 2);
}
void bridge_ImageList_LoadImageW(Cpu *c)
{
    TextOrNumber name(argument(c, 1), true);
    finish(c, number_of(ImageList_LoadImageA(take<HINSTANCE>(argument(c, 0)), name, static_cast<int>(argument(c, 2)), static_cast<int>(argument(c, 3)), argument(c, 4), argument(c, 5), argument(c, 6))), 7);
}
void bridge_InitCommonControlsEx(Cpu *c)
{
    INITCOMMONCONTROLSEX controls = {sizeof controls, argument(c, 0) ? M32(argument(c, 0) + 4) : 0};
    finish(c, static_cast<uint32_t>(argument(c, 0) && InitCommonControlsEx(&controls)), 1);
}

} // namespace

BRIDGE_TABLE(guest_bridge_image_lists) {
    CALL(ImageList_Create), CALL(ImageList_Destroy), CALL(ImageList_GetImageCount), CALL(ImageList_SetImageCount), CALL(ImageList_Add), CALL(ImageList_AddMasked), CALL(ImageList_ReplaceIcon), CALL(ImageList_Replace),
    CALL(ImageList_Remove), CALL(ImageList_Copy), CALL(ImageList_Duplicate), CALL(ImageList_GetIconSize), CALL(ImageList_SetIconSize), CALL(ImageList_SetBkColor), CALL(ImageList_GetBkColor),
    CALL(ImageList_SetOverlayImage), CALL(ImageList_Draw), CALL(ImageList_DrawEx), OWN(ImageList_DrawIndirect), CALL(ImageList_GetIcon), OWN(ImageList_GetImageInfo), CALL(ImageList_LoadImageA), OWN(ImageList_LoadImageW),
    CALL(ImageList_BeginDrag), CALL(ImageList_EndDrag), CALL(ImageList_DragEnter), CALL(ImageList_DragLeave), CALL(ImageList_DragMove), CALL(ImageList_DragShowNolock), CALL(ImageList_SetDragCursorImage),
    CALL(ImageList_GetDragImage), OWN(ImageList_Read), OWN(ImageList_Write), CALL(InitCommonControls), {"COMCTL32#17", automatic<InitCommonControls>}, OWN(InitCommonControlsEx),
    {nullptr, nullptr},
};
