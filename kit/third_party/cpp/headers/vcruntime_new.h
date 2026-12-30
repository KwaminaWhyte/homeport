// Our own, for building the C++ library.
#pragma once
#include "vcruntime.h"
#include "eh.h"
namespace std {
struct nothrow_t { explicit nothrow_t() = default; };
extern nothrow_t const nothrow;
enum class align_val_t : size_t {};
}
[[nodiscard]] __declspec(allocator) void *__cdecl operator new(size_t);
[[nodiscard]] __declspec(allocator) void *__cdecl operator new(size_t, const std::nothrow_t &) noexcept;
[[nodiscard]] __declspec(allocator) void *__cdecl operator new[](size_t);
[[nodiscard]] __declspec(allocator) void *__cdecl operator new[](size_t, const std::nothrow_t &) noexcept;
void __cdecl operator delete(void *) noexcept;
void __cdecl operator delete(void *, const std::nothrow_t &) noexcept;
void __cdecl operator delete[](void *) noexcept;
void __cdecl operator delete[](void *, const std::nothrow_t &) noexcept;
void __cdecl operator delete(void *, size_t) noexcept;
void __cdecl operator delete[](void *, size_t) noexcept;
#ifdef __cpp_aligned_new
[[nodiscard]] __declspec(allocator) void *__cdecl operator new(size_t, std::align_val_t);
[[nodiscard]] __declspec(allocator) void *__cdecl operator new[](size_t, std::align_val_t);
void __cdecl operator delete(void *, std::align_val_t) noexcept;
void __cdecl operator delete[](void *, std::align_val_t) noexcept;
void __cdecl operator delete(void *, size_t, std::align_val_t) noexcept;
void __cdecl operator delete[](void *, size_t, std::align_val_t) noexcept;
#endif
#ifndef __PLACEMENT_NEW_INLINE
#define __PLACEMENT_NEW_INLINE
[[nodiscard]] inline void *__cdecl operator new(size_t, void *p) noexcept { return p; }
inline void __cdecl operator delete(void *, void *) noexcept {}
#endif
#ifndef __PLACEMENT_VEC_NEW_INLINE
#define __PLACEMENT_VEC_NEW_INLINE
[[nodiscard]] inline void *__cdecl operator new[](size_t, void *p) noexcept { return p; }
inline void __cdecl operator delete[](void *, void *) noexcept {}
#endif
