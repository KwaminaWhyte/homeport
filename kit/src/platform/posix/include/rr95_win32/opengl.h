/* Pixel formats, SwapBuffers and the wgl calls of opengl32.dll: see kit/src/opengl. */
#ifndef RR95_WIN32_OPENGL_H
#define RR95_WIN32_OPENGL_H

#include "gdi.h"

RR95_EXTERN_C_BEGIN

typedef struct tagPIXELFORMATDESCRIPTOR {
    WORD nSize, nVersion;
    DWORD dwFlags;
    BYTE iPixelType, cColorBits, cRedBits, cRedShift, cGreenBits, cGreenShift, cBlueBits, cBlueShift, cAlphaBits, cAlphaShift;
    BYTE cAccumBits, cAccumRedBits, cAccumGreenBits, cAccumBlueBits, cAccumAlphaBits, cDepthBits, cStencilBits, cAuxBuffers;
    BYTE iLayerType, bReserved;
    DWORD dwLayerMask, dwVisibleMask, dwDamageMask;
} PIXELFORMATDESCRIPTOR, *PPIXELFORMATDESCRIPTOR, *LPPIXELFORMATDESCRIPTOR;
#define PFD_TYPE_RGBA 0
#define PFD_TYPE_COLORINDEX 1
#define PFD_MAIN_PLANE 0
#define PFD_DOUBLEBUFFER 0x00000001
#define PFD_STEREO 0x00000002
#define PFD_DRAW_TO_WINDOW 0x00000004
#define PFD_DRAW_TO_BITMAP 0x00000008
#define PFD_SUPPORT_GDI 0x00000010
#define PFD_SUPPORT_OPENGL 0x00000020
#define PFD_GENERIC_FORMAT 0x00000040
#define PFD_SWAP_EXCHANGE 0x00000200
#define PFD_SWAP_COPY 0x00000400
#define PFD_GENERIC_ACCELERATED 0x00001000
#define PFD_SUPPORT_COMPOSITION 0x00008000
#define PFD_DEPTH_DONTCARE 0x20000000
#define PFD_DOUBLEBUFFER_DONTCARE 0x40000000
#define PFD_STEREO_DONTCARE 0x80000000
#define ERROR_INVALID_PIXEL_FORMAT 2000L

DECLARE_HANDLE(HGLRC);
int WINAPI ChoosePixelFormat(HDC dc, const PIXELFORMATDESCRIPTOR *wanted);
int WINAPI DescribePixelFormat(HDC dc, int format, UINT size, LPPIXELFORMATDESCRIPTOR out);
int WINAPI GetPixelFormat(HDC dc);
BOOL WINAPI SetPixelFormat(HDC dc, int format, const PIXELFORMATDESCRIPTOR *wanted);
BOOL WINAPI SwapBuffers(HDC dc);
BOOL WINAPI GetDeviceGammaRamp(HDC dc, LPVOID ramp);
BOOL WINAPI SetDeviceGammaRamp(HDC dc, LPVOID ramp);
HGLRC WINAPI wglCreateContext(HDC dc);
HGLRC WINAPI wglCreateLayerContext(HDC dc, int layer);
BOOL WINAPI wglDeleteContext(HGLRC context);
BOOL WINAPI wglMakeCurrent(HDC dc, HGLRC context);
BOOL WINAPI wglShareLists(HGLRC one, HGLRC other);
BOOL WINAPI wglCopyContext(HGLRC from, HGLRC to, UINT mask);
HGLRC WINAPI wglGetCurrentContext(void);
HDC WINAPI wglGetCurrentDC(void);
PROC WINAPI wglGetProcAddress(LPCSTR name);
BOOL WINAPI wglUseFontBitmapsA(HDC dc, DWORD first, DWORD count, DWORD list);
BOOL WINAPI wglUseFontBitmapsW(HDC dc, DWORD first, DWORD count, DWORD list);
#ifndef KIT_GLYPHMETRICSFLOAT
#define KIT_GLYPHMETRICSFLOAT
typedef struct _POINTFLOAT { FLOAT x, y; } POINTFLOAT, *PPOINTFLOAT;
typedef struct _GLYPHMETRICSFLOAT {
    FLOAT gmfBlackBoxX, gmfBlackBoxY;
    POINTFLOAT gmfptGlyphOrigin;
    FLOAT gmfCellIncX, gmfCellIncY;
} GLYPHMETRICSFLOAT, *PGLYPHMETRICSFLOAT, *LPGLYPHMETRICSFLOAT;
#endif
#define WGL_FONT_LINES 0
#define WGL_FONT_POLYGONS 1
BOOL WINAPI wglUseFontOutlinesA(HDC dc, DWORD first, DWORD count, DWORD list, FLOAT deviation, FLOAT extrusion, int format, LPGLYPHMETRICSFLOAT metrics);
BOOL WINAPI wglUseFontOutlinesW(HDC dc, DWORD first, DWORD count, DWORD list, FLOAT deviation, FLOAT extrusion, int format, LPGLYPHMETRICSFLOAT metrics);
#define wglUseFontOutlines wglUseFontOutlinesA
BOOL WINAPI wglSwapLayerBuffers(HDC dc, UINT planes);
/* opengl32.dll has these of GDI's under its own names as well. */
int WINAPI wglChoosePixelFormat(HDC dc, const PIXELFORMATDESCRIPTOR *wanted);
int WINAPI wglDescribePixelFormat(HDC dc, int format, UINT size, LPPIXELFORMATDESCRIPTOR out);
int WINAPI wglGetPixelFormat(HDC dc);
BOOL WINAPI wglSetPixelFormat(HDC dc, int format, const PIXELFORMATDESCRIPTOR *wanted);
BOOL WINAPI wglSwapBuffers(HDC dc);
#define wglUseFontBitmaps wglUseFontBitmapsA

RR95_EXTERN_C_END
#endif
