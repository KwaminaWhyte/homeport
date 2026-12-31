// glu32.dll for 32-bit programs: Apple's own GLU does the work. It has no NURBS here yet.
#include "gl_call.h"
#include "glu_tess.h"

namespace gl32 {
namespace {

#define GLU(name, result, ...) \
    void bridge_##name(Cpu *c) \
    { \
        using F = result (*)(__VA_ARGS__); \
        static const F f = reinterpret_cast<F>(kit_gl_function(#name)); \
        kit_gl_ready(); /* some only calculate, so they work without a context too */ \
        call<Kind::Plain>(c, f, f != nullptr); \
    }
#include "glu_calls.inc"
#undef GLU

// The only one there is tells of errors, which gluGetError or glGetError find too: it is not called.
void bridge_gluQuadricCallback(Cpu *c) { finish(c, 0, 3); }

const char *plain_text(const char *name, GLenum of)
{
    auto f = reinterpret_cast<const char *(*)(GLenum)>(kit_gl_function(name));
    return f ? f(of) : nullptr;
}
void bridge_gluErrorString(Cpu *c) { finish(c, text(plain_text("gluErrorString", argument(c, 0))), 1); }
void bridge_gluGetString(Cpu *c) { finish(c, text(plain_text("gluGetString", argument(c, 0))), 1); }
void bridge_gluErrorUnicodeStringEXT(Cpu *c)
{
    const char *plain = plain_text("gluErrorString", argument(c, 0));
    static std::vector<std::pair<const char *, uint32_t>> given;
    for (auto &one : given) if (one.first == plain) return finish(c, one.second, 1);
    if (!plain) return finish(c, 0, 1);
    std::u16string wide(plain, plain + std::strlen(plain) + 1);
    given.emplace_back(plain, guest_copy(wide.data(), wide.size() * 2));
    finish(c, given.back().second, 1);
}

struct Side32 {
    using Word = uint32_t;
    static void call(uint32_t function, const uint32_t *words, int count) { guest_callback(function, words, count); }
    static void *room(size_t size) { return pointer<char>(guest_alloc(static_cast<uint32_t>(size))); }
    static void drop(void *place) { guest_free(guest_address(place)); }
    static uint32_t address(const void *place) { return guest_address(place); }
};
using Tess = glu_tess::Tessellator<Side32>;
double number(Cpu *c, uint32_t first) // of the arguments, two places long
{
    double value;
    std::memcpy(&value, &M8(c->esp + 4 + 4 * first), sizeof value);
    return value;
}
void bridge_gluNewTess(Cpu *c) { finish(c, number_of(Tess::make()), 0); }
// The others do nothing without one: the program got NULL when it asked.
#define TESS(name, places, work) \
    void bridge_##name(Cpu *c) \
    { \
        if (auto *t = static_cast<Tess *>(object_of(argument(c, 0)))) work; \
        finish(c, 0, places); \
    }
TESS(gluDeleteTess, 1, delete t)
TESS(gluTessBeginPolygon, 2, t->begin(argument(c, 1)))
TESS(gluTessBeginContour, 1, t->pass("gluTessBeginContour"))
TESS(gluTessVertex, 3, t->vertex(pointer<const double>(argument(c, 1)), argument(c, 2)))
TESS(gluTessEndContour, 1, t->pass("gluTessEndContour"))
TESS(gluTessEndPolygon, 1, t->pass("gluTessEndPolygon"))
TESS(gluTessProperty, 4, t->pass("gluTessProperty", argument(c, 1), number(c, 2)))
TESS(gluGetTessProperty, 3, t->pass("gluGetTessProperty", argument(c, 1), pointer<double>(argument(c, 2))))
TESS(gluTessNormal, 7, t->pass("gluTessNormal", number(c, 1), number(c, 3), number(c, 5)))
TESS(gluTessCallback, 3, t->callback(argument(c, 1), argument(c, 2)))
TESS(gluBeginPolygon, 1, t->begin_old())
TESS(gluNextContour, 2, t->next_old())
TESS(gluEndPolygon, 1, t->end_old())

} // namespace
} // namespace gl32

using namespace gl32;

BRIDGE_TABLE(guest_bridge_glu) {
#define GLU(name, result, ...) {#name, bridge_##name},
#include "glu_calls.inc"
#undef GLU
    OWN(gluErrorString), OWN(gluErrorUnicodeStringEXT), OWN(gluGetString), OWN(gluQuadricCallback),
    OWN(gluNewTess), OWN(gluDeleteTess), OWN(gluTessBeginPolygon), OWN(gluTessBeginContour), OWN(gluTessVertex), OWN(gluTessEndContour), OWN(gluTessEndPolygon),
    OWN(gluTessProperty), OWN(gluGetTessProperty), OWN(gluTessNormal), OWN(gluTessCallback), OWN(gluBeginPolygon), OWN(gluNextContour), OWN(gluEndPolygon), {nullptr, nullptr},
};
