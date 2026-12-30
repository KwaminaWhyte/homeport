// Pixel formats, contexts and display modes for 32-bit programs.
#include "gl_call.h"

SAME_LAYOUT(PIXELFORMATDESCRIPTOR, 40);
SAME_LAYOUT(DEVMODEA, 156);

namespace {

// The functions that a program gets from wglGetProcAddress are other entries of the bridge, by the same names.
void bridge_wglGetProcAddress(Cpu *c)
{
    const char *name = pointer<char>(argument(c, 0));
    bool known = argument(c, 0) >= 0x10000 && kit_gl_ready() && (std::strncmp(name, "wgl", 3) ? kit_gl_offers(name) : kit_wgl_extension(name) != nullptr);
    uint32_t address = known ? bridge_address(name) : 0;
    if (!address) SetLastError(127); // ERROR_PROC_NOT_FOUND
    finish(c, address, 1);
}

template <class F> F extension(const char *name) { return reinterpret_cast<F>(kit_wgl_extension(name)); }

void bridge_wglGetExtensionsStringARB(Cpu *c)
{
    static const auto f = extension<const char *(*)(HDC)>("wglGetExtensionsStringARB");
    finish(c, gl32::text(f(take<HDC>(argument(c, 0)))), 1);
}
void bridge_wglGetExtensionsStringEXT(Cpu *c)
{
    static const auto f = extension<const char *(*)()>("wglGetExtensionsStringEXT");
    finish(c, gl32::text(f()), 0);
}
void bridge_wglSwapIntervalEXT(Cpu *c) { static const auto f = extension<BOOL (*)(int)>("wglSwapIntervalEXT"); forward<0>(c, f, 0, f, indices(f)); }
void bridge_wglGetSwapIntervalEXT(Cpu *c) { static const auto f = extension<int (*)()>("wglGetSwapIntervalEXT"); forward<0>(c, f, 0, f, indices(f)); }
void bridge_wglGetPixelFormatAttribivARB(Cpu *c)
{
    static const auto f = extension<BOOL (*)(HDC, int, int, UINT, const int *, int *)>("wglGetPixelFormatAttribivARB");
    forward<0>(c, f, 0, f, indices(f));
}
void bridge_wglGetPixelFormatAttribfvARB(Cpu *c)
{
    static const auto f = extension<BOOL (*)(HDC, int, int, UINT, const int *, float *)>("wglGetPixelFormatAttribfvARB");
    forward<0>(c, f, 0, f, indices(f));
}
void bridge_wglChoosePixelFormatARB(Cpu *c)
{
    static const auto f = extension<BOOL (*)(HDC, const int *, const float *, UINT, int *, UINT *)>("wglChoosePixelFormatARB");
    forward<0>(c, f, 0, f, indices(f));
}
void bridge_wglCreateContextAttribsARB(Cpu *c)
{
    static const auto f = extension<HGLRC (*)(HDC, HGLRC, const int *)>("wglCreateContextAttribsARB");
    forward<0>(c, f, 0, f, indices(f));
}
// The outlines of letters as solid shapes: not there yet, and the call may fail on Windows too.
void bridge_wglUseFontOutlines(Cpu *c) { SetLastError(ERROR_NOT_SUPPORTED), finish(c, 0, 8); }

} // namespace

BRIDGE_TABLE(guest_bridge_wgl) {
    CALL(ChoosePixelFormat), CALL(DescribePixelFormat), CALL(GetPixelFormat), CALL(SetPixelFormat), CALL(SwapBuffers),
    BUFFERS(SetDeviceGammaRamp, 1 << 1), BUFFERS(GetDeviceGammaRamp, 1 << 1),
    CALL(wglChoosePixelFormat), CALL(wglDescribePixelFormat), CALL(wglGetPixelFormat), CALL(wglSetPixelFormat), CALL(wglSwapBuffers),
    CALL(wglCreateContext), CALL(wglCreateLayerContext), CALL(wglDeleteContext), CALL(wglMakeCurrent), CALL(wglShareLists), CALL(wglCopyContext),
    CALL(wglGetCurrentContext), CALL(wglGetCurrentDC), CALL(wglSwapLayerBuffers), CALL(wglUseFontBitmapsA), CALL(wglUseFontBitmapsW),
    {"wglUseFontOutlinesA", bridge_wglUseFontOutlines}, {"wglUseFontOutlinesW", bridge_wglUseFontOutlines}, OWN(wglGetProcAddress),
    OWN(wglGetExtensionsStringARB), OWN(wglGetExtensionsStringEXT), OWN(wglSwapIntervalEXT), OWN(wglGetSwapIntervalEXT),
    OWN(wglGetPixelFormatAttribivARB), OWN(wglGetPixelFormatAttribfvARB), OWN(wglChoosePixelFormatARB), OWN(wglCreateContextAttribsARB), {nullptr, nullptr},
};
