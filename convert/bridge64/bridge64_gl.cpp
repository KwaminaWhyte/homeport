// OpenGL for 64-bit programs: opengl32, glu32, the wgl calls of gdi32, and what wglGetProcAddress gives. The program's addresses
// are the Mac's own, so nearly all of it comes from the same lists as the 32-bit bridge, and Apple's memory for a mapped buffer
// is given as it is.
#include "bridge64.h"
#include "gl_list.h"
#include "glu_tess.h"

struct __GLsync { int unused; }; // only declared in the header, and the templates want to know that it is no object
struct GLUquadric { int unused; };

namespace {

// Each call needs an address that nothing else has. Apple's own would do, but its library is opened only for programs that draw.
enum { FIRST = __COUNTER__ + 1 };
const char places[4096] = {};
#define PLACE &places[__COUNTER__ - FIRST]

const char *const names[] = {
#define GL(name, version, extension, kind) #name,
#include "../../kit/src/opengl/gl_names.inc"
#undef GL
};

template <class R, class... A> void narrow_handles(Cpu64 *c, R (*)(A...))
{
    size_t i = 0;
    auto narrow = [&] {
        uint64_t *const in[] = {&c->rcx, &c->rdx, &c->r8, &c->r9};
        if (i < 4) *in[i] = static_cast<uint32_t>(*in[i]);
        else M64(c->rsp + 8 + 8 * i) = M32(c->rsp + 8 + 8 * i);
    };
    ((std::is_same_v<A, void *> ? narrow() : void(), ++i), ...);
}

template <class F, Kind K, int Number> void any(Cpu64 *c, uint64_t)
{
    if (!kit_gl_ready()) return finish64(c, 0); // Windows does nothing either without a context
    static const F f = reinterpret_cast<F>(kit_gl_function(names[Number]));
    if (!f) guest_stop64("%s is not in this Mac's OpenGL", names[Number]);
    if constexpr (K == Kind::Handles) narrow_handles(c, f);
    call_function64(c, f);
}
template <class F, int Number> void of_glu(Cpu64 *c, uint64_t)
{
    static const char *const all[] = {
#define GLU(name, result, ...) #name,
#include "glu_calls.inc"
#undef GLU
    };
    static const F f = reinterpret_cast<F>(kit_gl_function(all[Number]));
    kit_gl_ready(); // some only calculate, so they work without a context too
    if (f) call_function64(c, f);
    else finish64(c, 0);
}

void own_glShaderSourceARB(GLuint shader, GLsizei count, const GLcharARB **parts, const GLint *lengths)
{
    static const auto f = reinterpret_cast<decltype(&glShaderSourceARB)>(kit_gl_function("glShaderSourceARB"));
    if (kit_gl_ready()) f(reinterpret_cast<void *>(static_cast<uintptr_t>(shader)), count, parts, lengths);
}
void own_glGetAttachedObjectsARB(GLuint program, GLsizei room, GLsizei *count, GLuint *out)
{
    static const auto f = reinterpret_cast<decltype(&glGetAttachedObjectsARB)>(kit_gl_function("glGetAttachedObjectsARB"));
    if (!kit_gl_ready()) return;
    std::vector<void *> found(room > 0 ? static_cast<size_t>(room) : 0);
    GLsizei there = 0;
    f(reinterpret_cast<void *>(static_cast<uintptr_t>(program)), room, &there, found.data());
    for (GLsizei i = 0; i < there && i < room; ++i) out[i] = static_cast<GLuint>(reinterpret_cast<uintptr_t>(found[static_cast<size_t>(i)]));
    if (count) *count = there;
}

const char *own_gluErrorString(GLenum error)
{
    auto f = reinterpret_cast<const char *(*)(GLenum)>(kit_gl_function("gluErrorString"));
    return f ? f(error) : nullptr;
}
const WCHAR *own_gluErrorUnicodeStringEXT(GLenum error)
{
    static std::unordered_map<const char *, std::vector<WCHAR>> all;
    const char *plain = own_gluErrorString(error);
    if (!plain) return nullptr;
    auto &wide = all[plain];
    if (wide.empty()) wide.assign(plain, plain + std::strlen(plain) + 1);
    return wide.data();
}
const char *own_gluGetString(GLenum which)
{
    auto f = reinterpret_cast<const char *(*)(GLenum)>(kit_gl_function("gluGetString"));
    return f ? f(which) : nullptr;
}
// The only one there is tells of errors, which gluGetError or glGetError find too: it is not called.
void own_gluQuadricCallback(GLUquadric *, GLenum, uint64_t) {}

// The functions that a program gets here are other entries of the bridge, by the same names.
uint64_t own_wglGetProcAddress(uint64_t wanted)
{
    const char *name = reinterpret_cast<const char *>(wanted);
    const bool known = wanted >= 0x10000 && kit_gl_ready() && (std::strncmp(name, "wgl", 3) ? kit_gl_offers(name) : kit_wgl_extension(name) != nullptr);
    const uint64_t address = known ? bridge_address64(name) : 0;
    if (!address) SetLastError(ERROR_PROC_NOT_FOUND);
    return address;
}
#define EXTENSION(result, name, ...) \
    void raw_##name(Cpu64 *c) \
    { \
        static const auto f = reinterpret_cast<result (*)(__VA_ARGS__)>(kit_wgl_extension(#name)); \
        call_function64(c, f); \
    }
EXTENSION(const char *, wglGetExtensionsStringARB, HDC)
EXTENSION(const char *, wglGetExtensionsStringEXT, )
EXTENSION(BOOL, wglSwapIntervalEXT, int)
EXTENSION(int, wglGetSwapIntervalEXT, )
EXTENSION(BOOL, wglGetPixelFormatAttribivARB, HDC, int, int, UINT, const int *, int *)
EXTENSION(BOOL, wglGetPixelFormatAttribfvARB, HDC, int, int, UINT, const int *, float *)
EXTENSION(BOOL, wglChoosePixelFormatARB, HDC, const int *, const float *, UINT, int *, UINT *)
EXTENSION(HGLRC, wglCreateContextAttribsARB, HDC, HGLRC, const int *)

struct Side64 {
    using Word = uint64_t;
    static void call(uint64_t function, const uint64_t *words, int count) { guest_callback64(function, words, count); }
    static void *room(size_t size) { return std::malloc(size); }
    static void drop(void *place) { std::free(place); }
    static uint64_t address(const void *place) { return reinterpret_cast<uint64_t>(place); }
};
using Tess = glu_tess::Tessellator<Side64>;
Tess *own_gluNewTess() { return Tess::make(); }
// The others do nothing without one: the program got NULL when it asked.
void own_gluDeleteTess(Tess *t) { delete t; }
void own_gluTessBeginPolygon(Tess *t, uint64_t data) { if (t) t->begin(data); }
void own_gluTessBeginContour(Tess *t) { if (t) t->pass("gluTessBeginContour"); }
void own_gluTessVertex(Tess *t, const double *at, uint64_t data) { if (t) t->vertex(at, data); }
void own_gluTessEndContour(Tess *t) { if (t) t->pass("gluTessEndContour"); }
void own_gluTessEndPolygon(Tess *t) { if (t) t->pass("gluTessEndPolygon"); }
void own_gluTessProperty(Tess *t, GLenum which, double value) { if (t) t->pass("gluTessProperty", which, value); }
void own_gluGetTessProperty(Tess *t, GLenum which, double *value) { if (t) t->pass("gluGetTessProperty", which, value); }
void own_gluTessNormal(Tess *t, double x, double y, double z) { if (t) t->pass("gluTessNormal", x, y, z); }
void own_gluTessCallback(Tess *t, GLenum which, uint64_t function) { if (t) t->callback(which, function); }
void own_gluBeginPolygon(Tess *t) { if (t) t->begin_old(); }
void own_gluNextContour(Tess *t, GLenum) { if (t) t->next_old(); }
void own_gluEndPolygon(Tess *t) { if (t) t->end_old(); }

} // namespace

enum { GL_FIRST = __COUNTER__ + 1 }; // each list below counts its names in their order: two for each, a number and a place

BRIDGE_TABLE64(guest_gl64) {
    OWN64(glShaderSourceARB), OWN64(glGetAttachedObjectsARB),
#define GL(name, version, extension, kind) {#name, any<decltype(&name), Kind::kind, (__COUNTER__ - GL_FIRST) / 2>, PLACE},
#include "../../kit/src/opengl/gl_names.inc"
#undef GL
    {nullptr, nullptr, nullptr},
};

enum { GLU_FIRST = __COUNTER__ + 1 };

BRIDGE_TABLE64(guest_wgl64) {
#define GLU(name, result, ...) {#name, of_glu<result (*)(__VA_ARGS__), (__COUNTER__ - GLU_FIRST) / 2>, PLACE},
#include "glu_calls.inc"
#undef GLU
    OWN64(gluErrorString), OWN64(gluErrorUnicodeStringEXT), OWN64(gluGetString), OWN64(gluQuadricCallback),
    OWN64(gluNewTess), OWN64(gluDeleteTess), OWN64(gluTessBeginPolygon), OWN64(gluTessBeginContour), OWN64(gluTessVertex), OWN64(gluTessEndContour), OWN64(gluTessEndPolygon),
    OWN64(gluTessProperty), OWN64(gluGetTessProperty), OWN64(gluTessNormal), OWN64(gluTessCallback), OWN64(gluBeginPolygon), OWN64(gluNextContour), OWN64(gluEndPolygon),
    CALL64(ChoosePixelFormat), CALL64(DescribePixelFormat), CALL64(GetPixelFormat), CALL64(SetPixelFormat), CALL64(SwapBuffers),
    CALL64(SetDeviceGammaRamp), CALL64(GetDeviceGammaRamp),
    CALL64(wglChoosePixelFormat), CALL64(wglDescribePixelFormat), CALL64(wglGetPixelFormat), CALL64(wglSetPixelFormat), CALL64(wglSwapBuffers),
    CALL64(wglCreateContext), CALL64(wglCreateLayerContext), CALL64(wglDeleteContext), CALL64(wglMakeCurrent), CALL64(wglShareLists), CALL64(wglCopyContext),
    CALL64(wglGetCurrentContext), CALL64(wglGetCurrentDC), CALL64(wglSwapLayerBuffers), CALL64(wglUseFontBitmapsA), CALL64(wglUseFontBitmapsW),
    CALL64(wglUseFontOutlinesA), CALL64(wglUseFontOutlinesW), OWN64(wglGetProcAddress),
    RAW64(wglGetExtensionsStringARB), RAW64(wglGetExtensionsStringEXT), RAW64(wglSwapIntervalEXT), RAW64(wglGetSwapIntervalEXT),
    RAW64(wglGetPixelFormatAttribivARB), RAW64(wglGetPixelFormatAttribfvARB), RAW64(wglChoosePixelFormatARB), RAW64(wglCreateContextAttribsARB),
    {nullptr, nullptr, nullptr},
};
static_assert(__COUNTER__ - FIRST <= sizeof places);
