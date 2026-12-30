/* Shapes, regions, raster operations and settings of a DC, beside gdi.h. */
#ifndef RR95_WIN32_GDI_MORE_H
#define RR95_WIN32_GDI_MORE_H

#include "gdi.h"

RR95_EXTERN_C_BEGIN

#define ALTERNATE 1
#define WINDING 2
#define AD_COUNTERCLOCKWISE 1
#define AD_CLOCKWISE 2
#define FLOODFILLBORDER 0
#define FLOODFILLSURFACE 1
#define HS_HORIZONTAL 0
#define HS_VERTICAL 1
#define HS_FDIAGONAL 2
#define HS_BDIAGONAL 3
#define HS_CROSS 4
#define HS_DIAGCROSS 5
#define BS_HATCHED 2
#define BS_PATTERN 3
#define BS_DIBPATTERN 5
#define BS_DIBPATTERNPT 6
#define PS_GEOMETRIC 0x00010000
#define PS_COSMETIC 0
#define OBJ_EXTPEN 11
#define OBJ_ENHMETAFILE 13
#define R2_NOTMERGEPEN 2
#define R2_MASKNOTPEN 3
#define R2_NOTCOPYPEN 4
#define R2_MASKPENNOT 5
#define R2_NOT 6
#define R2_XORPEN 7
#define R2_NOTMASKPEN 8
#define R2_MASKPEN 9
#define R2_NOTXORPEN 10
#define R2_NOP 11
#define R2_MERGENOTPEN 12
#define R2_MERGEPENNOT 14
#define R2_MERGEPEN 15
#define MAKEROP4(fore, back) ((DWORD)((((back) << 8) & 0xFF000000) | (fore)))

typedef struct tagXFORM { FLOAT eM11, eM12, eM21, eM22, eDx, eDy; } XFORM, *LPXFORM;

BOOL WINAPI PolyPolygon(HDC dc, const POINT *points, const INT *counts, int polygons);
BOOL WINAPI PolyPolyline(HDC dc, const POINT *points, const DWORD *counts, DWORD lines);
BOOL WINAPI PolylineTo(HDC dc, const POINT *points, DWORD count);
BOOL WINAPI PolyBezier(HDC dc, const POINT *points, DWORD count);
BOOL WINAPI PolyBezierTo(HDC dc, const POINT *points, DWORD count);
BOOL WINAPI RoundRect(HDC dc, int left, int top, int right, int bottom, int width, int height);
BOOL WINAPI Arc(HDC dc, int left, int top, int right, int bottom, int x1, int y1, int x2, int y2);
BOOL WINAPI Chord(HDC dc, int left, int top, int right, int bottom, int x1, int y1, int x2, int y2);
BOOL WINAPI Pie(HDC dc, int left, int top, int right, int bottom, int x1, int y1, int x2, int y2);
int WINAPI GetROP2(HDC dc);
int WINAPI SetPolyFillMode(HDC dc, int mode);
int WINAPI GetPolyFillMode(HDC dc);
int WINAPI SetArcDirection(HDC dc, int direction);
int WINAPI GetArcDirection(HDC dc);
int WINAPI GetStretchBltMode(HDC dc);
BOOL WINAPI SetBrushOrgEx(HDC dc, int x, int y, LPPOINT before);
BOOL WINAPI GetBrushOrgEx(HDC dc, LPPOINT point);
BOOL WINAPI GetCurrentPositionEx(HDC dc, LPPOINT point);
BOOL WINAPI OffsetViewportOrgEx(HDC dc, int dx, int dy, LPPOINT before);
BOOL WINAPI OffsetWindowOrgEx(HDC dc, int dx, int dy, LPPOINT before);
BOOL WINAPI UnrealizeObject(HGDIOBJ object);
HPEN WINAPI CreatePenIndirect(const LOGPEN *pen);
HPEN WINAPI ExtCreatePen(DWORD style, DWORD width, const LOGBRUSH *brush, DWORD dashes, const DWORD *lengths);
HBRUSH WINAPI CreateHatchBrush(int hatch, COLORREF color);
HBRUSH WINAPI CreatePatternBrush(HBITMAP bitmap);
HBRUSH WINAPI CreateDIBPatternBrushPt(const void *packed, UINT usage);
COLORREF WINAPI GetNearestColor(HDC dc, COLORREF color);
BOOL WINAPI SetPixelV(HDC dc, int x, int y, COLORREF color);
BOOL WINAPI ExtFloodFill(HDC dc, int x, int y, COLORREF color, UINT kind);
BOOL WINAPI FloodFill(HDC dc, int x, int y, COLORREF color);
BOOL WINAPI InvertRect(HDC dc, const RECT *rect);
BOOL WINAPI MaskBlt(HDC dest, int x, int y, int width, int height, HDC source, int sx, int sy, HBITMAP mask, int mx, int my, DWORD rop);
LONG WINAPI SetBitmapBits(HBITMAP bitmap, DWORD size, const void *bits);
LONG WINAPI GetBitmapBits(HBITMAP bitmap, LONG size, LPVOID bits);
HBITMAP WINAPI CreateBitmapIndirect(const BITMAP *bitmap);
HRGN WINAPI CreateRoundRectRgn(int left, int top, int right, int bottom, int width, int height);
HRGN WINAPI CreateEllipticRgn(int left, int top, int right, int bottom);
HRGN WINAPI CreateEllipticRgnIndirect(const RECT *rect);
HRGN WINAPI CreatePolygonRgn(const POINT *points, int count, int mode);
HRGN WINAPI CreatePolyPolygonRgn(const POINT *points, const INT *counts, int polygons, int mode);
HRGN WINAPI ExtCreateRegion(const XFORM *form, DWORD size, const RGNDATA *data);
int WINAPI ExtSelectClipRgn(HDC dc, HRGN region, int mode);
int WINAPI GetClipRgn(HDC dc, HRGN region);
int WINAPI OffsetClipRgn(HDC dc, int x, int y);
BOOL WINAPI RectVisible(HDC dc, const RECT *rect);
BOOL WINAPI PtVisible(HDC dc, int x, int y);
BOOL WINAPI PaintRgn(HDC dc, HRGN region);
BOOL WINAPI InvertRgn(HDC dc, HRGN region);
BOOL WINAPI FrameRgn(HDC dc, HRGN region, HBRUSH brush, int width, int height);

RR95_EXTERN_C_END

#endif
