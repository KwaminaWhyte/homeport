// The arguments of a method that the program wrote and Windows' part calls, from the declaration of its interface.
#ifndef CONVERT_SHAPES64_H
#define CONVERT_SHAPES64_H

#include "runtime64.h"

#include <type_traits>

// A shape: how many arguments there are, the object included, then the size of each, with FLOAT64 for a number with a point.
enum : unsigned char { FLOAT64 = 0x80 };
void guest_shape64(uint64_t function, const unsigned char *shape);

// A method that the kit cannot call by whole numbers in registers alone.
inline bool needs_shape64(const unsigned char *shape)
{
    if (!shape) return false;
    bool needs = shape[0] > 8;
    for (int i = 1; i <= shape[0]; ++i) needs |= (shape[i] & FLOAT64) != 0;
    return needs;
}
template <class... A> struct Shape64 {
    static constexpr unsigned char value[] = {1 + sizeof...(A), 8,
        static_cast<unsigned char>(std::is_reference_v<A> ? 8 : sizeof(A) | (std::is_floating_point_v<A> ? FLOAT64 : 0))...};
};
template <class R, class... A> constexpr const unsigned char *shape64(R (*)(A...))
{
    // Structures by value go by other rules, and nothing that programs write has them.
    if constexpr (std::is_class_v<R> || (std::is_class_v<A> || ...)) return nullptr;
    else return Shape64<A...>::value;
}

#endif
