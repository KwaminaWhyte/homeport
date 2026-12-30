// The parts of OpenGL and wgl that the test programs call.
#pragma once
#ifdef _WIN64
#include "../windows64/report.h"
typedef u64 word; // as wide as an address
typedef long long signed_word;
struct Message { HANDLE window; u32 message; word wparam; signed_word lparam; u32 time; int x, y; };
API HANDLE CreateThread(void *, word, u32 (*)(void *), void *, u32, u32 *);
API u32 WaitForSingleObject(HANDLE, u32);
API HANDLE CreateMutexA(void *, int, const char *);
API int ReleaseMutex(HANDLE);
enum : u32 { FOREVER = 0xffffffffu };
#else
#include "report.h"
typedef u32 word;
typedef long signed_word;
#endif

typedef unsigned char u8;
typedef unsigned short u16;
typedef float f32;
typedef double f64;
struct Rect { int left, top, right, bottom; };
struct WindowClass { u32 style; void *procedure; int extra, more; HANDLE program, icon, cursor, brush; const char *menu, *name; };
struct Format // a PIXELFORMATDESCRIPTOR
{
    u16 size, version;
    u32 flags;
    u8 kind, color, red, red_at, green, green_at, blue, blue_at, alpha, alpha_at, sums, sum_red, sum_green, sum_blue, sum_alpha, depth, stencil, extra, layer, reserved;
    u32 masks[3];
};
struct Mode { char device[32]; u16 version, driver, size, more; u32 fields; char printer[16], rest[42]; u16 inches; u32 bits, width, height, flags, rate, others[8]; };
static_assert(sizeof(Format) == 40 && sizeof(Mode) == 156, "as on Windows");
API u16 __stdcall RegisterClassA(const WindowClass *);
API HANDLE __stdcall CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API int __stdcall DestroyWindow(HANDLE);
API int __stdcall MoveWindow(HANDLE, int, int, int, int, int);
API signed_word __stdcall DefWindowProcA(HANDLE, u32, word, signed_word);
API int __stdcall PeekMessageA(Message *, HANDLE, u32, u32, u32);
API signed_word __stdcall DispatchMessageA(const Message *);
API int __stdcall GetClientRect(HANDLE, Rect *);
API int __stdcall GetWindowRect(HANDLE, Rect *);
API int __stdcall ShowWindow(HANDLE, int);
API long __stdcall ChangeDisplaySettingsA(Mode *, u32);
API HANDLE __stdcall GetModuleHandleA(const char *);
API void *__stdcall GetProcAddress(HANDLE, const char *);
API u32 __stdcall GetEnvironmentVariableA(const char *, char *, u32);
API HANDLE __stdcall GetDC(HANDLE);
API u32 __stdcall GetPixel(HANDLE, int, int);
API int __stdcall ChoosePixelFormat(HANDLE, const Format *);
API int __stdcall DescribePixelFormat(HANDLE, int, u32, Format *);
API int __stdcall GetPixelFormat(HANDLE);
API int __stdcall SetPixelFormat(HANDLE, int, const Format *);
API int __stdcall SwapBuffers(HANDLE);
API int __stdcall GetDeviceGammaRamp(HANDLE, void *);
API int __stdcall SetDeviceGammaRamp(HANDLE, void *);
API HANDLE __stdcall wglCreateContext(HANDLE);
API int __stdcall wglDeleteContext(HANDLE);
API int __stdcall wglMakeCurrent(HANDLE, HANDLE);
API int __stdcall wglShareLists(HANDLE, HANDLE);
API HANDLE __stdcall wglGetCurrentContext();
API HANDLE __stdcall wglGetCurrentDC();
API void *__stdcall wglGetProcAddress(const char *);
API int __stdcall wglUseFontBitmapsA(HANDLE, u32, u32, u32);

API void __stdcall glBegin(u32);
API void __stdcall glBindTexture(u32, u32);
API void __stdcall glCallList(u32);
API void __stdcall glCallLists(int, u32, const void *);
API void __stdcall glClear(u32);
API void __stdcall glClearColor(f32, f32, f32, f32);
API void __stdcall glColor3f(f32, f32, f32);
API void __stdcall glColor3ub(u8, u8, u8);
API void __stdcall glColorMask(u8, u8, u8, u8);
API void __stdcall glColorPointer(int, u32, int, const void *);
API void __stdcall glCopyTexSubImage2D(u32, int, int, int, int, int, int, int);
API void __stdcall glDeleteTextures(int, const u32 *);
API void __stdcall glDepthFunc(u32);
API void __stdcall glDisable(u32);
API void __stdcall glDisableClientState(u32);
API void __stdcall glDrawArrays(u32, int, int);
API void __stdcall glDrawBuffer(u32);
API void __stdcall glDrawElements(u32, int, u32, const void *);
API void __stdcall glEnable(u32);
API void __stdcall glEnableClientState(u32);
API void __stdcall glEnd();
API void __stdcall glEndList();
API void __stdcall glFinish();
API void __stdcall glFlush();
API u32 __stdcall glGenLists(int);
API void __stdcall glGenTextures(int, u32 *);
API void __stdcall glGetBooleanv(u32, u8 *);
API void __stdcall glGetDoublev(u32, f64 *);
API u32 __stdcall glGetError();
API void __stdcall glGetFloatv(u32, f32 *);
API void __stdcall glGetIntegerv(u32, int *);
API void __stdcall glGetPointerv(u32, void **);
API const char *__stdcall glGetString(u32);
API void __stdcall glGetTexImage(u32, int, u32, u32, void *);
API u8 __stdcall glIsEnabled(u32);
API void __stdcall glListBase(u32);
API void __stdcall glLoadIdentity();
API void __stdcall glMatrixMode(u32);
API void __stdcall glNewList(u32, u32);
API void __stdcall glPixelStorei(u32, int);
API void __stdcall glPopAttrib();
API void __stdcall glPushAttrib(u32);
API void __stdcall glRasterPos2i(int, int);
API void __stdcall glReadBuffer(u32);
API void __stdcall glReadPixels(int, int, int, int, u32, u32, void *);
API void __stdcall glRectf(f32, f32, f32, f32);
API void __stdcall glScissor(int, int, int, int);
API void __stdcall glTexCoord2f(f32, f32);
API void __stdcall glTexEnvi(u32, u32, int);
API void __stdcall glTexImage2D(u32, int, int, int, int, int, u32, u32, const void *);
API void __stdcall glTexParameteri(u32, u32, int);
API void __stdcall glTranslated(f64, f64, f64);
API void __stdcall glVertex2f(f32, f32);
API void __stdcall glVertex3d(f64, f64, f64);
API void __stdcall glVertexPointer(int, u32, int, const void *);
API void __stdcall glViewport(int, int, int, int);
API int __stdcall gluBuild2DMipmaps(u32, int, int, int, u32, u32, const void *);
API const char *__stdcall gluErrorString(u32);
API void __stdcall gluLookAt(f64, f64, f64, f64, f64, f64, f64, f64, f64);
API void __stdcall gluOrtho2D(f64, f64, f64, f64);
API void __stdcall gluPerspective(f64, f64, f64, f64);
API int __stdcall gluProject(f64, f64, f64, const f64 *, const f64 *, const int *, f64 *, f64 *, f64 *);
API void *__stdcall gluNewQuadric();
API void __stdcall gluDeleteQuadric(void *);
API void __stdcall gluSphere(void *, f64, int, int);

enum : u32 {
    GL_POINTS = 0, GL_TRIANGLES = 4, GL_TRIANGLE_STRIP = 5, GL_QUADS = 7, GL_DEPTH = 0x100, GL_COLOR = 0x4000, GL_INVALID_ENUM = 0x500, GL_INVALID_OPERATION = 0x502,
    GL_FRONT_LEFT = 0x400, GL_BACK_LEFT = 0x402, GL_FRONT = 0x404, GL_BACK = 0x405, GL_FRONT_AND_BACK = 0x408,
    GL_DEPTH_TEST = 0xb71, GL_VIEWPORT = 0xba2, GL_SCISSOR_BOX = 0xc10, GL_SCISSOR_TEST = 0xc11, GL_DRAW_BUFFER = 0xc01, GL_READ_BUFFER = 0xc02,
    GL_DOUBLEBUFFER = 0xc32, GL_UNPACK_ALIGNMENT = 0xcf5, GL_TEXTURE_2D = 0xde1, GL_COMPILE = 0x1300, GL_BYTES = 0x1401, GL_SHORTS = 0x1403, GL_INTS = 0x1405, GL_FLOATS = 0x1406,
    GL_MODELVIEW = 0x1700, GL_PROJECTION = 0x1701, GL_DEPTH_COMPONENT = 0x1902, GL_RGBA = 0x1908, GL_VENDOR = 0x1f00, GL_VERSION = 0x1f02, GL_EXTENSIONS = 0x1f03,
    GL_NEAREST = 0x2600, GL_ENV = 0x2300, GL_ENV_MODE = 0x2200, GL_REPLACE = 0x1e01, GL_MAG = 0x2800, GL_MIN = 0x2801, GL_VERTEX_ARRAY = 0x8074, GL_COLOR_ARRAY = 0x8076,
    GL_VERTEX_POINTER = 0x808e, GL_SAMPLES = 0x80a9, GL_ARRAY_BUFFER = 0x8892, GL_ELEMENTS = 0x8893, GL_FRAMEBUFFER = 0x8d40, GL_FRAMEBUFFER_BINDING = 0x8ca6, GL_COLOR_0 = 0x8ce0,
    GL_COMPLETE = 0x8cd5, GL_STATIC_DRAW = 0x88e4, GL_FRAGMENT_SHADER = 0x8b30, GL_COMPILED = 0x8b81, GL_LINKED = 0x8b82, GL_LESS = 0x201, GL_ALWAYS = 0x207, GL_ALL = 0xfffff,
};
enum : u32 { WHITE = 0xffffff, RED = 0x0000ff, GREEN = 0x00ff00, BLUE = 0xff0000, BLACK = 0 }; // as a COLORREF, and as four bytes of GL_RGBA

static u32 pixel(int x, int y)
{
    u32 out = 0xdeadbeef;
    glReadPixels(x, y, 1, 1, GL_RGBA, GL_BYTES, &out);
    return out & 0xffffff;
}
static void fill(u32 color)
{
    glClearColor((color & 255) / 255.0f, (color >> 8 & 255) / 255.0f, (color >> 16 & 255) / 255.0f, 1);
    glClear(GL_COLOR | GL_DEPTH);
}
static int number(u32 name)
{
    int out = -1;
    glGetIntegerv(name, &out);
    return out;
}
static bool holds(const char *text, const char *part)
{
    for (; text && *text; ++text) {
        int i = 0;
        while (part[i] && text[i] == part[i]) ++i;
        if (!part[i]) return true;
    }
    return false;
}
template <class F> static F extension(const char *name) { return (F)wglGetProcAddress(name); }
