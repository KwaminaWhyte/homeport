// What the parts of the C library for 32-bit programs share. The functions themselves are mostly in crt_text.h, crt_files.h and
// crt_numbers.h, which the 64-bit bridge has too; here is how a program calls them.
#ifndef CONVERT_BRIDGE_CRT_H
#define CONVERT_BRIDGE_CRT_H

#include "bridge.h"
#include "crt_plain.h"
#include "format64.h"

#include <algorithm>
#include <cstdio>
#include <map>

// -- What the shared headers leave to the bridge ---------------------------------------------------------

using Rest = const guest_u32 *; // arguments behind a format, or a va_list: places of four bytes, two for a double

template <class T = void> T *crt_place(uint32_t address) { return address ? reinterpret_cast<T *>(GUEST_MEMORY + address) : nullptr; }
int *crt_errno();
inline void *crt_alloc(size_t size) { return crt_place(guest_alloc(static_cast<uint32_t>(size ? size : 1))); } // for the program to free
inline void crt_free(void *block) { if (block) guest_free(guest_address(block)); }
// A value that each thread has for itself, in the program's memory. All threads of the program run on one of the Mac's.
template <class T, class Which> T &crt_own()
{
    static std::map<DWORD, uint32_t> places;
    uint32_t &place = places[GetCurrentThreadId()];
    if (!place) std::memset(&M8(place = guest_alloc(sizeof(T))), 0, sizeof(T));
    return *crt_place<T>(place);
}
std::string crt_format(const char *format, Rest rest, uint64_t options);
std::u16string crt_format(const WCHAR *format, Rest rest, uint64_t options);
int crt_scan(const char *text, size_t room, const char *format, Rest rest, bool sizes, bool wide = false, size_t *read = nullptr);
uint32_t crt_constant(const void *data, size_t size); // the program's address for something that never changes

// The program's FILE is 32 bytes of its own memory: old programs look into it. The Mac's FILE belongs to it.
FILE *crt_file(uint32_t address);
void crt_file_state(uint32_t address); // tells the program about the end and errors
uint32_t crt_file_made(FILE *file);

// -- Calls -----------------------------------------------------------------------------------------------------

struct OsHandle;
struct GuestCall { uint32_t address; }; // one of the program's functions, or null

// How the C library's functions get an argument: the types are those of a 32-bit program, so size_t and long are 32 bits wide.
template <class T> struct Cdecl {
    enum { SLOTS = sizeof(T) == 8 ? 2 : 1 };
    T value;
    explicit Cdecl(uint32_t at) { std::memcpy(&value, &M8(at), std::min<size_t>(sizeof value, 4 * SLOTS)); }
    T get() { return value; }
    void done() {}
    bool good() { return true; }
};
template <> struct Cdecl<size_t> { // the largest one stands for no limit, as _TRUNCATE does
    enum { SLOTS = 1 };
    uint32_t value;
    explicit Cdecl(uint32_t at) : value(M32(at)) {}
    size_t get() { return value == ~0u ? ~0ul : value; }
    void done() {}
    bool good() { return true; }
};
template <class T> struct Cdecl<T *> {
    enum { SLOTS = 1 };
    uint32_t value;
    explicit Cdecl(uint32_t at) : value(M32(at)) {}
    T *get() { return crt_place<T>(value); }
    void done() {}
    bool good() { return true; }
};
template <class T> struct Cdecl<T **> { // a place for an address, which the function may read and change
    enum { SLOTS = 1 };
    uint32_t value;
    T *own;
    explicit Cdecl(uint32_t at) : value(M32(at)), own(value ? crt_place<T>(M32(value)) : nullptr) {}
    T **get() { return value ? &own : nullptr; }
    void done() { if (value) M32(value) = own ? guest_address(own) : 0; }
    bool good() { return true; }
};
template <> struct Cdecl<size_t *> {
    enum { SLOTS = 1 };
    uint32_t value;
    size_t own;
    explicit Cdecl(uint32_t at) : value(M32(at)), own(value ? M32(value) : 0) {}
    size_t *get() { return value ? &own : nullptr; }
    void done() { if (value) M32(value) = static_cast<uint32_t>(own); }
    bool good() { return true; }
};
template <> struct Cdecl<FILE *> {
    enum { SLOTS = 1 };
    uint32_t value;
    FILE *own;
    explicit Cdecl(uint32_t at) : value(M32(at)), own(crt_file(value)) {}
    FILE *get() { return own; }
    void done() { crt_file_state(value); }
    bool good() { return own != nullptr; }
};
template <> struct Cdecl<FILE **> {
    enum { SLOTS = 1 };
    uint32_t value;
    FILE *own = nullptr;
    explicit Cdecl(uint32_t at) : value(M32(at)) {}
    FILE **get() { return &own; }
    void done() { if (value) M32(value) = crt_file_made(own); }
    bool good() { return true; }
};
template <> struct Cdecl<OsHandle *> {
    enum { SLOTS = 1 };
    uint32_t value;
    explicit Cdecl(uint32_t at) : value(M32(at)) {}
    OsHandle *get() { return static_cast<OsHandle *>(object_of(value)); }
    void done() {}
    bool good() { return true; }
};

inline void crt_push(Cpu *c, double value) { c->top = (c->top - 1) & 7, c->st[c->top] = value; }
inline double crt_pop(Cpu *c)
{
    const double value = c->st[c->top & 7];
    return c->top = (c->top + 1) & 7, value;
}
template <class T> size_t crt_units(const T *text)
{
    if constexpr (std::is_same_v<T, char> || std::is_same_v<T, WCHAR>) return (text_length64(text) + 1) * sizeof(T);
    else return sizeof(T);
}
template <class R> void crt_answer(Cpu *c, R value)
{
    if constexpr (std::is_floating_point_v<R>) crt_push(c, static_cast<double>(value));
    else if constexpr (std::is_same_v<R, FILE *>) c->eax = crt_file_made(value);
    else if constexpr (std::is_same_v<R, OsHandle *>) c->eax = number_of(value);
    else if constexpr (std::is_pointer_v<R>) {
        if constexpr (std::is_void_v<std::remove_pointer_t<R>>) c->eax = value ? guest_address(value) : 0;
        else c->eax = !value ? 0 : in_guest(value) ? guest_address(value) : crt_constant(value, crt_units<std::remove_cv_t<std::remove_pointer_t<R>>>(value));
    } else if constexpr (std::is_same_v<R, GuestCall>) c->eax = value.address;
    else {
        static_assert(sizeof(R) <= 8 && (std::is_integral_v<R> || std::is_trivially_copyable_v<R>), "a larger structure comes back through memory");
        if constexpr (std::is_integral_v<R>) {
            c->eax = static_cast<uint32_t>(value);
            if (sizeof(R) == 8) c->edx = static_cast<uint32_t>(static_cast<uint64_t>(value) >> 32);
        } else {
            uint32_t words[2] = {};
            std::memcpy(words, &value, sizeof value);
            c->eax = words[0], c->edx = words[1];
        }
    }
}
// The size a result has in the program is that of size_t there, not here.
template <> inline void crt_answer<size_t>(Cpu *c, size_t value) { c->eax = static_cast<uint32_t>(value); }

template <class R, class... A, size_t... I> void crt_forward(Cpu *c, R (*call)(A...), std::index_sequence<I...>)
{
    constexpr uint32_t slots[] = {Cdecl<A>::SLOTS..., 0};
    uint32_t at[sizeof...(A) + 1] = {c->esp + 4};
    for (size_t i = 0; i < sizeof...(A); ++i) at[i + 1] = at[i] + 4 * slots[i];
    std::tuple<Cdecl<A>...> arguments{Cdecl<A>(at[I])...};
    if (!(std::get<I>(arguments).good() && ...)) { // no such file: what a failed call gives
        *crt_errno() = EBADF;
        c->eax = std::is_same_v<R, size_t> || std::is_pointer_v<R> || std::is_void_v<R> ? 0 : ~0u, c->edx = c->eax;
    } else if constexpr (std::is_void_v<R>) {
        call(std::get<I>(arguments).get()...);
        (std::get<I>(arguments).done(), ...);
    } else {
        R result = call(std::get<I>(arguments).get()...);
        (std::get<I>(arguments).done(), ...);
        crt_answer<R>(c, result);
    }
    c->esp += 4; // the program takes its arguments off the stack itself
}
template <class R, class... A> constexpr auto crt_indices(R (*)(A...)) { return std::index_sequence_for<A...>(); }
template <auto F> void cdecl_call(Cpu *c) { crt_forward(c, F, crt_indices(F)); }

inline Rest crt_rest(const Cpu *c, size_t first) { return reinterpret_cast<Rest>(&M8(c->esp + 4 + 4 * static_cast<uint32_t>(first))); }
inline void crt_finish(Cpu *c, uint32_t value) { c->eax = value, c->esp += 4; }

// Lists of functions. survey.py reads them for what the bridge has, so every name stands in quotation marks or in one of these.
#define CRT(name) {#name, cdecl_call<&own_##name>}
#define CRT_AS(name, ...) {name, cdecl_call<&__VA_ARGS__>}
#define CRT_BOTH(narrow, wide, function) CRT_AS(narrow, function<char>), CRT_AS(wide, function<WCHAR>)

#endif
