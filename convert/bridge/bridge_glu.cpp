// glu32.dll for 32-bit programs: Apple's own GLU does the work. Its tessellator and NURBS are not here yet.
#include "gl_call.h"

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

} // namespace
} // namespace gl32

using namespace gl32;

BRIDGE_TABLE(guest_bridge_glu) {
#define GLU(name, result, ...) {#name, bridge_##name},
#include "glu_calls.inc"
#undef GLU
    OWN(gluErrorString), OWN(gluErrorUnicodeStringEXT), OWN(gluGetString), OWN(gluQuadricCallback), {nullptr, nullptr},
};
