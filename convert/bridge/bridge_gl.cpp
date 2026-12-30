// OpenGL for 32-bit programs: opengl32.dll's own functions, and those that wglGetProcAddress gives.
#include "gl_call.h"

#include <unordered_map>

namespace gl32 {
namespace {

const char *const names[] = {
#define GL(name, version, extension, kind) #name,
#include "../../kit/src/opengl/gl_names.inc"
#undef GL
};
template <class F, Kind K, int Number> void any(Cpu *c)
{
    if constexpr (K == Kind::Own) guest_stop("%s has no function of its own", names[Number]); // the table below comes first
    else {
        if (!kit_gl_ready()) return call<K>(c, F(nullptr), false);
        static const F f = function<F>(names[Number]);
        call<K>(c, f, true);
    }
}

#define THE(name) [] { static const auto f = function<decltype(&gl##name)>("gl" #name); return f; }()

void bridge_glGetString(Cpu *c) { finish(c, kit_gl_ready() ? text(THE(GetString)(argument(c, 0))) : 0, 1); }
void bridge_glGetStringi(Cpu *c) { finish(c, kit_gl_ready() ? text(THE(GetStringi)(argument(c, 0), argument(c, 1))) : 0, 2); }

// A pointer that the program gave earlier, or its offset.
uint32_t given(const void *p) { return in_guest(p) ? guest_address(p) : static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }

void bridge_glGetPointerv(Cpu *c)
{
    void *value = nullptr;
    if (kit_gl_ready()) THE(GetPointerv)(argument(c, 0), &value), M32(argument(c, 1)) = given(value);
    finish(c, 0, 2);
}
template <int Which> void attribute_pointer(Cpu *c)
{
    static const auto f = function<decltype(&glGetVertexAttribPointerv)>(Which == 0 ? "glGetVertexAttribPointerv" : Which == 1 ? "glGetVertexAttribPointervARB" : "glGetVertexAttribPointervNV");
    void *value = nullptr;
    if (kit_gl_ready()) f(argument(c, 0), argument(c, 1), &value), M32(argument(c, 2)) = given(value);
    finish(c, 0, 3);
}
void bridge_glGetTexParameterPointervAPPLE(Cpu *c)
{
    void *value = nullptr;
    if (kit_gl_ready()) THE(GetTexParameterPointervAPPLE)(argument(c, 0), argument(c, 1), &value), M32(argument(c, 2)) = given(value);
    finish(c, 0, 3);
}

// A mapped buffer. Apple's memory for it lies where the program cannot reach, so it gets a copy in its own. What it writes goes
// back when it unmaps the buffer, or for the parts that it flushes itself.
struct Mapped { uint32_t address; size_t size; bool writes, flushes; };
std::unordered_map<void *, Mapped> mapped;

void *map_pointer(GLenum target)
{
    void *there = nullptr;
    THE(GetBufferPointerv)(target, GL_BUFFER_MAP_POINTER, &there);
    return there;
}
uint32_t give_copy(void *there, size_t size, bool writes, bool flushes, bool fill)
{
    if (!there) return 0;
    uint32_t address = guest_alloc(static_cast<uint32_t>(size ? size : 1));
    if (!address) guest_stop("no room for a mapped buffer of %zu bytes", size);
    if (fill) std::memcpy(&M8(address), there, size);
    mapped[there] = {address, size, writes, flushes};
    return address;
}
void bridge_glMapBuffer(Cpu *c)
{
    uint32_t address = 0;
    GLenum target = argument(c, 0), access = argument(c, 1);
    if (kit_gl_ready()) {
        void *there = THE(MapBuffer)(target, access);
        GLint size = 0;
        if (there) THE(GetBufferParameteriv)(target, GL_BUFFER_SIZE, &size);
        address = give_copy(there, static_cast<size_t>(size), access != GL_READ_ONLY, false, true); // a program may write a part only
    }
    finish(c, address, 2);
}
void bridge_glMapBufferRange(Cpu *c)
{
    uint32_t address = 0, access = argument(c, 3);
    GLsizeiptr size = static_cast<int32_t>(argument(c, 2));
    if (kit_gl_ready()) {
        void *there = THE(MapBufferRange)(argument(c, 0), static_cast<int32_t>(argument(c, 1)), size, access);
        address = give_copy(there, static_cast<size_t>(size), access & GL_MAP_WRITE_BIT, access & GL_MAP_FLUSH_EXPLICIT_BIT,
                            !(access & (GL_MAP_INVALIDATE_RANGE_BIT | GL_MAP_INVALIDATE_BUFFER_BIT)));
    }
    finish(c, address, 4);
}
void flush_range(Cpu *c, bool apple)
{
    GLintptr offset = static_cast<int32_t>(argument(c, 1));
    GLsizeiptr size = static_cast<int32_t>(argument(c, 2));
    if (kit_gl_ready()) {
        void *there = map_pointer(argument(c, 0));
        auto found = mapped.find(there);
        if (found != mapped.end() && offset >= 0 && size >= 0 && static_cast<size_t>(offset + size) <= found->second.size)
            std::memcpy(static_cast<char *>(there) + offset, &M8(found->second.address + static_cast<uint32_t>(offset)), static_cast<size_t>(size));
        if (apple) THE(FlushMappedBufferRangeAPPLE)(argument(c, 0), offset, size);
        else THE(FlushMappedBufferRange)(argument(c, 0), offset, size);
    }
    finish(c, 0, 3);
}
void bridge_glFlushMappedBufferRange(Cpu *c) { flush_range(c, false); }
void bridge_glFlushMappedBufferRangeAPPLE(Cpu *c) { flush_range(c, true); }
void bridge_glUnmapBuffer(Cpu *c)
{
    GLboolean good = GL_FALSE;
    if (kit_gl_ready()) {
        void *there = map_pointer(argument(c, 0));
        if (auto found = mapped.find(there); found != mapped.end()) {
            const Mapped &m = found->second;
            if (m.writes && !m.flushes) std::memcpy(there, &M8(m.address), m.size);
            guest_free(m.address);
            mapped.erase(found);
        }
        good = THE(UnmapBuffer)(argument(c, 0));
    }
    finish(c, good, 1);
}
void bridge_glGetBufferPointerv(Cpu *c)
{
    if (kit_gl_ready()) {
        void *there = nullptr;
        THE(GetBufferPointerv)(argument(c, 0), argument(c, 1), &there);
        auto found = mapped.find(there);
        M32(argument(c, 2)) = found == mapped.end() ? 0 : found->second.address;
    }
    finish(c, 0, 3);
}

// Arrays of pointers.
template <class T> std::vector<const T *> pointers(uint32_t at, uint32_t count, bool offsets = false)
{
    std::vector<const T *> all(at && static_cast<int32_t>(count) > 0 ? count : 0);
    for (uint32_t i = 0; i < all.size(); ++i) {
        uint32_t address = M32(at + 4 * i);
        all[i] = offsets ? reinterpret_cast<const T *>(static_cast<uintptr_t>(address)) : address ? pointer<const T>(address) : nullptr;
    }
    return all;
}
void bridge_glShaderSource(Cpu *c)
{
    auto parts = pointers<GLchar>(argument(c, 2), argument(c, 1));
    if (kit_gl_ready()) THE(ShaderSource)(argument(c, 0), static_cast<GLsizei>(argument(c, 1)), parts.data(), pointer<GLint>(argument(c, 3)));
    finish(c, 0, 4);
}
void bridge_glShaderSourceARB(Cpu *c)
{
    auto parts = pointers<GLcharARB>(argument(c, 2), argument(c, 1));
    void *shader = reinterpret_cast<void *>(static_cast<uintptr_t>(argument(c, 0)));
    if (kit_gl_ready()) THE(ShaderSourceARB)(shader, static_cast<GLsizei>(argument(c, 1)), parts.data(), pointer<GLint>(argument(c, 3)));
    finish(c, 0, 4);
}
void bridge_glCompileShaderIncludeARB(Cpu *c)
{
    auto parts = pointers<GLchar>(argument(c, 2), argument(c, 1));
    if (kit_gl_ready()) THE(CompileShaderIncludeARB)(argument(c, 0), static_cast<GLsizei>(argument(c, 1)), parts.data(), pointer<GLint>(argument(c, 3)));
    finish(c, 0, 4);
}
void bridge_glCreateShaderProgramv(Cpu *c)
{
    auto parts = pointers<GLchar>(argument(c, 2), argument(c, 1));
    finish(c, kit_gl_ready() ? THE(CreateShaderProgramv)(argument(c, 0), static_cast<GLsizei>(argument(c, 1)), parts.data()) : 0, 3);
}
template <bool Ext> void feedback_names(Cpu *c)
{
    static const auto f = function<decltype(&glTransformFeedbackVaryings)>(Ext ? "glTransformFeedbackVaryingsEXT" : "glTransformFeedbackVaryings");
    auto parts = pointers<GLchar>(argument(c, 2), argument(c, 1));
    if (kit_gl_ready()) f(argument(c, 0), static_cast<GLsizei>(argument(c, 1)), parts.data(), argument(c, 3));
    finish(c, 0, 4);
}
void bridge_glGetUniformIndices(Cpu *c)
{
    auto parts = pointers<GLchar>(argument(c, 2), argument(c, 1));
    if (kit_gl_ready()) THE(GetUniformIndices)(argument(c, 0), static_cast<GLsizei>(argument(c, 1)), parts.data(), pointer<GLuint>(argument(c, 3)));
    finish(c, 0, 4);
}
void bridge_glMultiDrawElements(Cpu *c)
{
    if (kit_gl_ready()) {
        auto parts = pointers<void>(argument(c, 3), argument(c, 4), bound(Kind::Indices) != 0);
        THE(MultiDrawElements)(argument(c, 0), pointer<GLsizei>(argument(c, 1)), argument(c, 2), parts.data(), static_cast<GLsizei>(argument(c, 4)));
    }
    finish(c, 0, 5);
}
void bridge_glMultiDrawElementsBaseVertex(Cpu *c)
{
    if (kit_gl_ready()) {
        auto parts = pointers<void>(argument(c, 3), argument(c, 4), bound(Kind::Indices) != 0);
        THE(MultiDrawElementsBaseVertex)(argument(c, 0), pointer<GLsizei>(argument(c, 1)), argument(c, 2), parts.data(), static_cast<GLsizei>(argument(c, 4)), pointer<GLint>(argument(c, 5)));
    }
    finish(c, 0, 6);
}
void bridge_glGetAttachedObjectsARB(Cpu *c)
{
    GLsizei room = static_cast<int32_t>(argument(c, 1)), count = 0;
    std::vector<void *> found(room > 0 ? static_cast<size_t>(room) : 0);
    if (kit_gl_ready()) THE(GetAttachedObjectsARB)(reinterpret_cast<void *>(static_cast<uintptr_t>(argument(c, 0))), room, &count, found.data());
    for (GLsizei i = 0; i < count && i < room; ++i) M32(argument(c, 3) + 4 * static_cast<uint32_t>(i)) = given(found[static_cast<size_t>(i)]);
    if (argument(c, 2)) M32(argument(c, 2)) = static_cast<uint32_t>(count);
    finish(c, 0, 4);
}

} // namespace

GLint bound(Kind kind)
{
    static const auto ask = function<decltype(&glGetIntegerv)>("glGetIntegerv");
    GLint name = 0;
    ask(kind == Kind::Vertices ? GL_ARRAY_BUFFER_BINDING : kind == Kind::Indices ? GL_ELEMENT_ARRAY_BUFFER_BINDING : kind == Kind::Unpack ? GL_PIXEL_UNPACK_BUFFER_BINDING
        : kind == Kind::Pack ? GL_PIXEL_PACK_BUFFER_BINDING : GL_DRAW_INDIRECT_BUFFER_BINDING, &name);
    return name;
}

uint32_t text(const void *from)
{
    static std::unordered_map<std::string, uint32_t> copies;
    if (!from) return 0;
    uint32_t &copy = copies[static_cast<const char *>(from)];
    if (!copy) copy = guest_copy(from, std::strlen(static_cast<const char *>(from)) + 1);
    return copy;
}

} // namespace gl32

using namespace gl32;

enum { FIRST = __COUNTER__ + 1 }; // the table below counts the names in their order

BRIDGE_TABLE(guest_bridge_gl) {
    OWN(glGetString), OWN(glGetStringi), OWN(glGetPointerv), {"glGetVertexAttribPointerv", attribute_pointer<0>}, {"glGetVertexAttribPointervARB", attribute_pointer<1>},
    {"glGetVertexAttribPointervNV", attribute_pointer<2>}, OWN(glGetTexParameterPointervAPPLE), OWN(glGetBufferPointerv), {"glGetBufferPointervARB", bridge_glGetBufferPointerv},
    OWN(glMapBuffer), {"glMapBufferARB", bridge_glMapBuffer}, OWN(glMapBufferRange), OWN(glUnmapBuffer), {"glUnmapBufferARB", bridge_glUnmapBuffer},
    OWN(glFlushMappedBufferRange), OWN(glFlushMappedBufferRangeAPPLE), OWN(glShaderSource), OWN(glShaderSourceARB), OWN(glCompileShaderIncludeARB), OWN(glCreateShaderProgramv),
    {"glTransformFeedbackVaryings", feedback_names<false>}, {"glTransformFeedbackVaryingsEXT", feedback_names<true>}, OWN(glGetUniformIndices),
    OWN(glMultiDrawElements), {"glMultiDrawElementsEXT", bridge_glMultiDrawElements}, OWN(glMultiDrawElementsBaseVertex), OWN(glGetAttachedObjectsARB),
#define GL(name, version, extension, kind) {#name, any<decltype(&name), Kind::kind, __COUNTER__ - FIRST>},
#include "../../kit/src/opengl/gl_names.inc"
#undef GL
    {nullptr, nullptr},
};
