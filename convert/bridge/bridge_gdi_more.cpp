// Drawing calls: those with structures that differ for 32-bit programs, those that call the program, and the plain ones.
#include "bridge_windows.h"
#include "../../kit/src/compat/gdi_native.h"

SAME_LAYOUT(LOGPEN, 16);
SAME_LAYOUT(LOGFONTW, 92);
SAME_LAYOUT(TEXTMETRICW, 60);
SAME_LAYOUT(ABC, 12);
SAME_LAYOUT(GLYPHMETRICS, 20);
SAME_LAYOUT(MAT2, 16);
SAME_LAYOUT(XFORM, 24);

namespace {

uint32_t u(int value) { return static_cast<uint32_t>(value); }

LOGBRUSH brush_at(uint32_t at)
{
    LOGBRUSH brush = {M32(at), M32(at + 4), M32(at + 8)};
    if (brush.lbStyle == BS_PATTERN) brush.lbHatch = reinterpret_cast<ULONG_PTR>(object_of(M32(at + 8)));
    else if (brush.lbStyle == BS_DIBPATTERNPT) brush.lbHatch = reinterpret_cast<ULONG_PTR>(pointer(M32(at + 8)));
    else if (brush.lbStyle == BS_DIBPATTERN) brush.lbStyle = BS_DIBPATTERNPT, brush.lbHatch = reinterpret_cast<ULONG_PTR>(pointer(M32(at + 8))); // a block of GlobalAlloc, whose handle is its address
    return brush;
}
void bridge_CreateBrushIndirect(Cpu *c)
{
    LOGBRUSH brush = brush_at(argument(c, 0));
    finish(c, number_of(CreateBrushIndirect(&brush)), 1);
}
void bridge_ExtCreatePen(Cpu *c)
{
    LOGBRUSH brush = brush_at(argument(c, 2));
    finish(c, number_of(ExtCreatePen(argument(c, 0), argument(c, 1), &brush, argument(c, 3), argument(c, 4) ? pointer<DWORD>(argument(c, 4)) : nullptr)), 5);
}
void bridge_CreateBitmapIndirect(Cpu *c)
{
    uint32_t at = argument(c, 0), bits = M32(at + 20);
    BITMAP from = {static_cast<LONG>(M32(at)), static_cast<LONG>(M32(at + 4)), static_cast<LONG>(M32(at + 8)), static_cast<LONG>(M32(at + 12)), M16(at + 16), M16(at + 18), bits ? pointer(bits) : nullptr};
    finish(c, number_of(CreateBitmapIndirect(&from)), 1);
}

enum : uint32_t { BITMAP_SIZE = 24, SECTION_SIZE = 84 };
template <bool Wide> void get_object(Cpu *c)
{
    uint32_t handle = argument(c, 0), size = argument(c, 1), out = argument(c, 2), values[SECTION_SIZE / 4] = {}, whole = 0;
    HGDIOBJ object = object_or_number(handle);
    switch (handle ? GetObjectType(object) : 0) {
    case OBJ_BITMAP: {
        DIBSECTION d = {};
        RRGdiBitmapInfo made; // only a DIB section has pixels that the program may know of
        GetObjectA(object, sizeof d, &d);
        const BITMAP &b = d.dsBm;
        const bool section = rr_gdi_bitmap_info(static_cast<RRGdiObject *>(object), &made) && in_guest(made.bits);
        const uint32_t about[] = {0, u(b.bmWidth), u(b.bmHeight), u(b.bmWidthBytes), 1u | static_cast<uint32_t>(b.bmBitsPixel) << 16, section ? guest_address(made.bits) : 0};
        static_assert(sizeof about == BITMAP_SIZE && sizeof d.dsBmih + sizeof d.dsBitfields == SECTION_SIZE - BITMAP_SIZE - 8);
        std::memcpy(values, about, sizeof about);
        std::memcpy(values + 6, &d.dsBmih, sizeof d.dsBmih), std::memcpy(values + 16, d.dsBitfields, sizeof d.dsBitfields); // no file section, no offset
        whole = section && size >= SECTION_SIZE ? SECTION_SIZE : BITMAP_SIZE;
        break;
    }
    case OBJ_BRUSH: {
        LOGBRUSH brush = {};
        whole = 12;
        GetObjectA(object, sizeof brush, &brush);
        values[0] = brush.lbStyle, values[1] = brush.lbColor, values[2] = static_cast<uint32_t>(brush.lbHatch);
        break;
    }
    case OBJ_PAL: whole = 2, GetObjectA(object, 2, values); break;
    case OBJ_PEN: whole = 16, GetObjectA(object, sizeof(LOGPEN), values); break;
    case OBJ_FONT: whole = static_cast<uint32_t>(Wide ? GetObjectW(object, sizeof(LOGFONTW), values) : GetObjectA(object, sizeof(LOGFONTA), values)); break;
    default: SetLastError(ERROR_INVALID_HANDLE); return finish(c, 0, 3);
    }
    if (!out) return finish(c, whole, 3);
    if (size < whole && whole <= BITMAP_SIZE) return finish(c, 0, 3); // a font may be cut short
    size = std::min(size, whole);
    std::memcpy(&M8(out), values, size);
    finish(c, size, 3);
}

// Fonts. The program's function gets the same block each time.
struct Fonts { uint32_t procedure, number, block; };
template <size_t LogSize, size_t MetricSize> int font_found(const void *log, const void *metrics, DWORD kind, LPARAM context)
{
    auto fonts = reinterpret_cast<const Fonts *>(context);
    std::memcpy(&M8(fonts->block), log, LogSize), std::memcpy(&M8(fonts->block + LogSize), metrics, MetricSize);
    const uint32_t arguments[] = {fonts->block, fonts->block + static_cast<uint32_t>(LogSize), kind, fonts->number};
    return static_cast<int>(guest_callback(fonts->procedure, arguments, 4));
}
int CALLBACK font_ansi(const LOGFONTA *log, const TEXTMETRICA *metrics, DWORD kind, LPARAM context) { return font_found<sizeof(ENUMLOGFONTEXA), sizeof(NEWTEXTMETRICEXA)>(log, metrics, kind, context); }
int CALLBACK font_wide(const LOGFONTW *log, const TEXTMETRICW *metrics, DWORD kind, LPARAM context) { return font_found<sizeof(ENUMLOGFONTEXW), sizeof(NEWTEXTMETRICEXW)>(log, metrics, kind, context); }
template <class F> void enumerate(Cpu *c, uint32_t procedure, uint32_t number, size_t arguments, F call)
{
    Fonts fonts = {procedure, number, guest_alloc(1024)};
    static_assert(sizeof(ENUMLOGFONTEXW) + sizeof(NEWTEXTMETRICEXW) <= 1024);
    int result = call(reinterpret_cast<LPARAM>(&fonts));
    guest_free(fonts.block);
    finish(c, u(result), arguments);
}
template <bool Wide> void enum_fonts(Cpu *c) // EnumFontFamilies and the older EnumFonts
{
    HDC dc = take<HDC>(argument(c, 0));
    uint32_t family = argument(c, 1);
    enumerate(c, argument(c, 2), argument(c, 3), 4, [&](LPARAM context) {
        return Wide ? EnumFontFamiliesW(dc, family ? pointer<WCHAR>(family) : nullptr, font_wide, context) : EnumFontFamiliesA(dc, family ? pointer<char>(family) : nullptr, font_ansi, context);
    });
}
void bridge_EnumFontFamiliesExA(Cpu *c)
{
    enumerate(c, argument(c, 2), argument(c, 3), 5, [&](LPARAM context) { return EnumFontFamiliesExA(take<HDC>(argument(c, 0)), pointer<LOGFONTA>(argument(c, 1)), font_ansi, context, 0); });
}
void bridge_EnumFontFamiliesExW(Cpu *c)
{
    enumerate(c, argument(c, 2), argument(c, 3), 5, [&](LPARAM context) { return EnumFontFamiliesExW(take<HDC>(argument(c, 0)), pointer<LOGFONTW>(argument(c, 1)), font_wide, context, 0); });
}

// OUTLINETEXTMETRIC ends with how far away four names are: 4 bytes each here, and 8 in the kit.
template <class Metrics, auto F> void outline_metrics(Cpu *c)
{
    uint32_t size = argument(c, 1), out = argument(c, 2);
    HDC dc = take<HDC>(argument(c, 0));
    UINT wide = F(dc, 0, nullptr);
    static_assert(offsetof(Metrics, otmpFamilyName) - offsetof(Metrics, otmsUnderscorePosition) <= 8);
    constexpr uint32_t head = static_cast<uint32_t>(offsetof(Metrics, otmsUnderscorePosition)) + 4 + 16, less = static_cast<uint32_t>(sizeof(Metrics)) - head;
    if (!wide || !out) return finish(c, wide ? wide - less : 0, 3);
    std::vector<uint64_t> room(wide / 8 + 1);
    auto from = reinterpret_cast<Metrics *>(room.data());
    if (size < wide - less || !F(dc, wide, from)) return finish(c, 0, 3);
    std::memcpy(&M8(out), from, head - 16);
    M32(out) = wide - less;
    const PSTR names[] = {from->otmpFamilyName, from->otmpFaceName, from->otmpStyleName, from->otmpFullName};
    for (uint32_t i = 0; i < 4; ++i) M32(out + head - 16 + i * 4) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(names[i])) - less;
    std::memcpy(&M8(out + head), reinterpret_cast<const char *>(from) + sizeof(Metrics), wide - sizeof(Metrics));
    finish(c, wide - less, 3);
}

template <bool Wide> void create_dc(Cpu *c) // CreateDC and CreateIC; there is the screen and no printer, so what the last argument sets does not matter
{
    TextOrNumber driver(argument(c, 0), Wide), device(argument(c, 1), Wide);
    finish(c, number_of(CreateDCA(driver, device, nullptr, nullptr)), 4);
}
void bridge_GetRegionData(Cpu *c)
{
    uint32_t out = argument(c, 2);
    finish(c, GetRegionData(take<HRGN>(argument(c, 0)), argument(c, 1), out ? pointer<RGNDATA>(out) : nullptr), 3);
}
void bridge_ExtCreateRegion(Cpu *c)
{
    uint32_t form = argument(c, 0);
    finish(c, number_of(ExtCreateRegion(form ? pointer<XFORM>(form) : nullptr, argument(c, 1), pointer<RGNDATA>(argument(c, 2)))), 3);
}
void bridge_PtInRegion(Cpu *c) { finish(c, u(PtInRegion(take<HRGN>(argument(c, 0)), static_cast<int>(argument(c, 1)), static_cast<int>(argument(c, 2)))), 3); }

} // namespace

// AlphaBlend is handed its four bytes in one word.
static void bridge_GdiAlphaBlend(Cpu *c)
{
    const uint32_t way = argument(c, 10);
    BLENDFUNCTION blend;
    static_assert(sizeof blend == sizeof way, "as on Windows");
    std::memcpy(&blend, &way, sizeof blend);
    const BOOL drawn = GdiAlphaBlend(take<HDC>(argument(c, 0)), static_cast<int>(argument(c, 1)), static_cast<int>(argument(c, 2)), static_cast<int>(argument(c, 3)), static_cast<int>(argument(c, 4)),
        take<HDC>(argument(c, 5)), static_cast<int>(argument(c, 6)), static_cast<int>(argument(c, 7)), static_cast<int>(argument(c, 8)), static_cast<int>(argument(c, 9)), blend);
    finish(c, static_cast<uint32_t>(drawn), 11);
}
static void bridge_GdiGradientFill(Cpu *c)
{
    static_assert(sizeof(TRIVERTEX) == 16 && sizeof(ULONG) == 4, "as on Windows");
    const BOOL drawn = GdiGradientFill(take<HDC>(argument(c, 0)), pointer<TRIVERTEX>(argument(c, 1)), argument(c, 2), pointer<void>(argument(c, 3)), argument(c, 4), argument(c, 5));
    finish(c, static_cast<uint32_t>(drawn), 6);
}

// What works on any object, also one that has gone.
static void bridge_DeleteObject(Cpu *c) { finish(c, static_cast<uint32_t>(DeleteObject(object_or_number(argument(c, 0)))), 1); }
static void bridge_UnrealizeObject(Cpu *c) { finish(c, static_cast<uint32_t>(UnrealizeObject(object_or_number(argument(c, 0)))), 1); }
static void bridge_GetObjectType(Cpu *c) { finish(c, GetObjectType(object_or_number(argument(c, 0))), 1); }

BRIDGE_TABLE(guest_bridge_gdi_more) {
    BUFFERS(GetDIBits, 1 << 4), CALL(SetDIBits), CALL(StretchDIBits), CALL(CreateDIBitmap),
    CALL(CreatePalette), CALL(CreateHalftonePalette), CALL(SelectPalette), CALL(RealizePalette), CALL(ResizePalette), CALL(AnimatePalette), CALL(UpdateColors), CALL(GetPaletteEntries), CALL(SetPaletteEntries),
    CALL(GetSystemPaletteEntries), CALL(GetNearestPaletteIndex), CALL(GetSystemPaletteUse), CALL(SetSystemPaletteUse), CALL(GetStockObject), OWN(DeleteObject), OWN(UnrealizeObject), OWN(GetObjectType),
    OWN(GdiAlphaBlend), {"AlphaBlend", bridge_GdiAlphaBlend}, OWN(GdiGradientFill), {"GradientFill", bridge_GdiGradientFill}, CALL(TransparentBlt), {"GdiTransparentBlt", automatic<TransparentBlt>},
    OWN(CreateBrushIndirect), CALL(CreatePenIndirect), OWN(ExtCreatePen), OWN(CreateBitmapIndirect), CALL(CreateFontIndirectW), CALL(CreateFontW), {"GetObjectA", get_object<false>}, {"GetObjectW", get_object<true>},
    CALL(CreateHatchBrush), CALL(CreatePatternBrush), CALL(CreateDIBPatternBrushPt), CALL(GetNearestColor), CALL(SetPixelV),
    CALL(Polygon), CALL(Polyline), CALL(PolylineTo), CALL(PolyPolygon), CALL(PolyPolyline), CALL(PolyBezier), CALL(PolyBezierTo), CALL(Ellipse), CALL(RoundRect), CALL(Arc), CALL(Chord), CALL(Pie),
    CALL(SetROP2), CALL(GetROP2), CALL(SetPolyFillMode), CALL(GetPolyFillMode), CALL(SetArcDirection), CALL(GetArcDirection), CALL(SetStretchBltMode), CALL(GetStretchBltMode), CALL(SetBrushOrgEx),
    CALL(GetBrushOrgEx), CALL(GetCurrentPositionEx), CALL(SetViewportOrgEx), CALL(GetViewportOrgEx), CALL(OffsetViewportOrgEx), CALL(SetWindowOrgEx), CALL(GetWindowOrgEx), CALL(OffsetWindowOrgEx),
    CALL(GetViewportExtEx), CALL(GetWindowExtEx), CALL(DPtoLP), CALL(ExtFloodFill), CALL(FloodFill), CALL(InvertRect), CALL(MaskBlt), CALL(GetDIBColorTable), CALL(SetBitmapBits), BUFFERS(GetBitmapBits, 1 << 2),
    CALL(CreateRoundRectRgn), CALL(CreateEllipticRgn), CALL(CreateEllipticRgnIndirect), CALL(CreatePolygonRgn), CALL(CreatePolyPolygonRgn), OWN(ExtCreateRegion), OWN(GetRegionData), OWN(PtInRegion), CALL(RectInRegion),
    CALL(OffsetRgn), CALL(EqualRgn), CALL(ExtSelectClipRgn), CALL(GetClipRgn), CALL(GetClipBox), CALL(ExcludeClipRect), CALL(OffsetClipRgn), CALL(RectVisible), CALL(PtVisible), CALL(PaintRgn), CALL(FillRgn),
    CALL(InvertRgn), CALL(FrameRgn), CALL(GdiFlush), CALL(GetDCOrgEx),
    {"CreateDCA", create_dc<false>}, {"CreateDCW", create_dc<true>}, {"CreateICA", create_dc<false>}, {"CreateICW", create_dc<true>},
    CALL(TextOutW), CALL(ExtTextOutW), CALL(GetTextMetricsW), CALL(GetTextExtentPoint32W), CALL(GetTextExtentPointA), CALL(GetTextExtentPointW), CALL(GetTextExtentExPointA), CALL(GetTextExtentExPointW),
    CALL(GetCharWidthA), CALL(GetCharWidth32A), CALL(GetCharABCWidthsA), CALL(GetCharABCWidthsW), BUFFERS(GetGlyphOutlineA, 1 << 5), BUFFERS(GetGlyphOutlineW, 1 << 5),
    {"GetOutlineTextMetricsA", outline_metrics<OUTLINETEXTMETRICA, GetOutlineTextMetricsA>}, {"GetOutlineTextMetricsW", outline_metrics<OUTLINETEXTMETRICW, GetOutlineTextMetricsW>},
    {"EnumFontFamiliesA", enum_fonts<false>}, {"EnumFontFamiliesW", enum_fonts<true>}, {"EnumFontsA", enum_fonts<false>}, {"EnumFontsW", enum_fonts<true>}, OWN(EnumFontFamiliesExA), OWN(EnumFontFamiliesExW),
    CALL(AddFontResourceA), CALL(RemoveFontResourceA),
    {nullptr, nullptr},
};
