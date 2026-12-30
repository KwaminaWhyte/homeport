// OpenGL calls of a 32-bit program, worked out from the types in Khronos' header. A number takes one place on the stack and a
// double or a 64-bit one two; a pointer is an address in the program's memory. Which of the pointers are something else is
// told by the function's kind, in kit/src/opengl/gl_names.py.
#ifndef CONVERT_GL_CALL_H
#define CONVERT_GL_CALL_H

#include "bridge.h"
#include "gl_list.h"

static_assert(!std::is_same_v<GLintptr, GLint64>);

#include <array>

namespace gl32 {

// The kit's function or Apple's. The name is one of gl_names.inc or of GLU, so it is there.
template <class F> F function(const char *name)
{
    void *found = kit_gl_function(name);
    if (!found) guest_stop("%s is not in this Mac's OpenGL", name);
    return reinterpret_cast<F>(found);
}

GLint bound(Kind kind); // the buffer that turns a pointer into an offset, or 0
uint32_t text(const void *from); // for the program to keep: a copy in its memory for each different one

template <class T> constexpr uint32_t places = std::is_same_v<T, GLdouble> || std::is_same_v<T, GLint64> || std::is_same_v<T, GLuint64> ? 2 : 1;

template <class T, Kind K> T read(uint32_t at, bool offsets)
{
    if constexpr (places<T> == 2) {
        T value;
        std::memcpy(&value, &M8(at), sizeof value);
        return value;
    } else if constexpr (K == Kind::Handles && std::is_same_v<T, void *>) return reinterpret_cast<void *>(static_cast<uintptr_t>(M32(at)));
    else if constexpr (std::is_same_v<T, GLsync> || std::is_same_v<T, struct GLUquadric *>) return static_cast<T>(object_of(M32(at)));
    else if constexpr (std::is_pointer_v<T>) {
        using Pointed = std::remove_pointer_t<T>;
        static_assert(!std::is_pointer_v<Pointed>, "write this call out: it has an array of pointers");
        static_assert(!std::is_same_v<std::remove_cv_t<Pointed>, GLsizeiptr>, "write this call out: its numbers have another size");
        uint32_t address = M32(at);
        return reinterpret_cast<T>(!address || offsets ? static_cast<uintptr_t>(address) : reinterpret_cast<uintptr_t>(GUEST_MEMORY) + address);
    } else return take<T>(M32(at)); // GLintptr and GLsizeiptr have a sign too
}

template <class... A, size_t... I> constexpr std::array<uint32_t, sizeof...(A) + 1> starts(std::index_sequence<I...>)
{
    std::array<uint32_t, sizeof...(A) + 1> at{};
    ((at[I + 1] = at[I] + places<A>), ...);
    return at;
}

template <Kind K, class R, class... A, size_t... I> void call(Cpu *c, R (*f)(A...), bool ready, std::index_sequence<I...> all)
{
    constexpr auto at = starts<A...>(all);
    uint32_t stack = c->esp + 4;
    (void)stack;
    if (!ready) return finish(c, 0, at[sizeof...(A)]);
    bool offsets = false;
    if constexpr (K >= Kind::Vertices && K <= Kind::Indirect) offsets = bound(K) != 0;
    (void)offsets;
    if constexpr (std::is_void_v<R>) f(read<A, K>(stack + 4 * at[I], offsets)...), finish(c, 0, at[sizeof...(A)]);
    else {
        R result = f(read<A, K>(stack + 4 * at[I], offsets)...);
        if constexpr (K == Kind::Handles && std::is_pointer_v<R>) finish(c, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(result)), at[sizeof...(A)]);
        else if constexpr (std::is_pointer_v<R>) finish(c, number_of(result), at[sizeof...(A)]);
        else finish(c, static_cast<uint32_t>(result), at[sizeof...(A)]);
    }
}
template <Kind K, class R, class... A> void call(Cpu *c, R (*f)(A...), bool ready) { call<K>(c, f, ready, std::index_sequence_for<A...>()); }

} // namespace gl32
#endif
