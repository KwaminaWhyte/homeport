// Our own, for building the C++ library.
#pragma once
// What the library's sources take from the insides of the C library, by the names that they use.
#include "corecrt.h"
#include "corecrt_malloc.h"
#include "malloc.h"
#include "locale.h"
#include "string.h"
#include "Windows.h"
#define _malloc_dbg_crt malloc
inline size_t __strncnt(const char *text, size_t most) { size_t n = 0; while (n < most && text[n]) ++n; return n; }
template <class T> T *__crt_interlocked_read_pointer(T *const volatile *p) { return static_cast<T *>(_InterlockedCompareExchangePointer((void *volatile *)p, nullptr, nullptr)); }
template <class T, class V> T *__crt_interlocked_exchange_pointer(T *volatile *p, V v) { return static_cast<T *>(_InterlockedExchangePointer((void *volatile *)p, (void *)static_cast<T *>(v))); }
#define _malloc_crt malloc
#define _calloc_crt calloc
#define _realloc_crt realloc
#define _free_crt free
#define _calloc_crt_t(T, n) (static_cast<T *>(calloc((n), sizeof(T))))
#define _malloc_crt_t(T, n) (__crt_unique_heap_ptr<T>(static_cast<T *>(malloc((n) * sizeof(T)))))
template <class T> class __crt_unique_heap_ptr {
public:
    explicit __crt_unique_heap_ptr(T *p = nullptr) : at(p) {}
    __crt_unique_heap_ptr(__crt_unique_heap_ptr &&other) : at(other.detach()) {}
    ~__crt_unique_heap_ptr() { free(at); }
    T *get() const { return at; }
    T *detach() { T *p = at; at = nullptr; return p; }
    explicit operator bool() const { return at != nullptr; }
    T &operator[](size_t i) const { return at[i]; }
    T **get_address_of() { return &at; }
private:
    T *at;
};
// Short texts lay on the stack there. From the heap they do the same.
template <class T> using __crt_scoped_stack_ptr = __crt_unique_heap_ptr<T>;
#define _malloca_crt_t(T, n) _malloc_crt_t(T, n)
