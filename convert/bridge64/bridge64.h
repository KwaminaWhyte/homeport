// Windows calls from a converted 64-bit program to the kit. The program's addresses, structures and handles are the kit's own, so
// a call only changes from Microsoft's calling convention to the Mac's, which the kit's declaration of it says how to do.
//
//   CALL64(Name)   the kit's own function
//   OWN64(Name)    own_Name in the same file, written with the types of the real one
//   RAW64(Name)    raw_Name(c), which finds its arguments itself
//
// What crosses the border and is not plain data: functions of the program (EntryPool), the program's own module, and objects
// with methods (com_seen), whose functions become known when the program gets the object.
#ifndef CONVERT_BRIDGE64_H
#define CONVERT_BRIDGE64_H

#include "last_words.h"
#include "runtime64.h"
#include "shapes64.h"

#include <windows.h>
#include <mmsystem.h>
#include <unknwn.h>
#include "../../kit/src/platform/posix/code_page.h"
#include "../../kit/src/window/pace.h"
extern "C" UINT rr95_program_page(void); // in which to read a text of the kit's A calls first
extern "C" bool rr95_program_text(const char *utf8, char *out, size_t size);
extern "C" BOOL kit_lead_byte(UINT page, BYTE byte);

#include <algorithm>
#include <array>
#include <cstring>
#include <string>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

struct Bridge64 { const char *name; GuestCall64 call; const void *address; }; // no call: data
// Each ends with an empty entry. When two have a name, the first counts.
#define BRIDGE_TABLE64(table) extern const Bridge64 table[]; const Bridge64 table[] =

void guest_know64(uint64_t address, GuestCall64 call, const char *name);
// bridge64_pool.cpp: a call on a file or socket has ended, and its port or thread pool hears of it, unless the low bit of its event is set.
void port_tell64(uint64_t handle, uint32_t error, uint32_t bytes, OVERLAPPED *overlapped);
void port_close64(HANDLE handle);
void snapshot_goes64(uint64_t handle); // bridge64_symbols.cpp
uint64_t guest_library64(const std::string &path); // a module handle for a converted DLL or one of Windows' own; 0 when there is none
std::string narrow64(const WCHAR *text);

// Functions of the program that the kit calls, and the Mac functions that stand for them.
void entry_made64(const void *entry, uint64_t guest);
uint64_t entry_guest64(const void *entry); // the program's own address again, or the same when it is none of ours

// The program knows a module by its address, and the kit by a record of its own.
HINSTANCE module_in64(uint64_t value);
uint64_t module_out64(HINSTANCE value);

// A value that each thread of the program has for itself. `thread_local` will not do: they all run on one thread of the Mac.
template <class T, class Which> T &thread_own64()
{
    static auto &values = *new std::unordered_map<DWORD, T>; // never destroyed: what runs as the program ends may still ask
    return values[GetCurrentThreadId()];
}
// Messages on their way to a procedure of the program, which gets wide text when it was given to a wide function: bridge64_wide.cpp.
LRESULT message_to_program64(uint64_t guest, HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
void procedure_wide64(uint64_t guest, bool wide, bool sure);
WNDPROC procedure_of_windows64(uint64_t guest); // what the kit calls for DefWindowProcW and its like, which take wide text from the program

// An interface's methods, by their places in its table.
struct Method64 { int slot; GuestCall64 call; const char *name; const unsigned char *shape = nullptr; };
enum : uint64_t { PROCESSOR_FEATURES64 = 0x1f11082754cull }; // what IsProcessorFeaturePresent says, a bit for each
struct Interface64 { const char *name; const GUID *iid; const Method64 *methods; int count; };
void com_register64(const Interface64 &type, void *object);
void com_given64(const Interface64 &type, const void *object); // the kit gets it: when it is the program's own, its methods get their shapes
bool com_seen_iid64(const GUID &iid, void *object); // false: the bridge has no such interface, so the program must not get it
void com_interfaces64(const Interface64 *const *all, int count); // makes them known by their identifiers
void bridge_objects64(), bridge_objects_d3d9_64(), bridge_objects_d3d11_64(), bridge_objects_d3d10_64(), bridge_objects_d3d12_64(), bridge_objects_xaudio2_64();
void standard_start64(); // the standard handles of a program for the command line

namespace { // each file's own: which interfaces are known differs between them

template <class I> const Interface64 *interface64() { return nullptr; } // set by the lists of interfaces
extern const Interface64 unknown_interface64;
template <class T, class = void> constexpr bool is_object64 = false; // a structure that is only declared is none
template <class T> constexpr bool is_object64<T, std::void_t<decltype(sizeof(T))>> = std::is_base_of_v<IUnknown, T>;
template <class I> void com_seen(I *object)
{
    if constexpr (is_object64<I>) {
        if (!object) return;
        if (const Interface64 *type = interface64<I>()) com_register64(*type, object);
        else com_register64(unknown_interface64, object);
    }
}

template <class I> void com_given(I *object)
{
    if constexpr (is_object64<I>) {
        static const Interface64 *const type = [] {
            const Interface64 *found = interface64<I>();
            for (int i = 0; found && i < found->count; ++i) if (needs_shape64(found->methods[i].shape)) return found;
            return static_cast<const Interface64 *>(nullptr);
        }();
        if (type && object) com_given64(*type, object);
    }
}

inline uint64_t argument64(const Cpu64 *c, uint64_t rsp, size_t i)
{
    switch (i) {
    case 0: return c->rcx;
    case 1: return c->rdx;
    case 2: return c->r8;
    case 3: return c->r9;
    default: return M64(rsp + 8 + 8 * i);
    }
}
inline uint64_t argument64(const Cpu64 *c, size_t i) { return argument64(c, c->rsp, i); }
inline void finish64(Cpu64 *c, uint64_t rsp, uint64_t rip) { c->rsp = rsp + 8, c->rip = rip; }
inline void finish64(Cpu64 *c, uint64_t result) // for RAW64 functions
{
    c->rax = result;
    finish64(c, c->rsp, M64(c->rsp));
}
// The arguments from `first` on, for the kit's functions that take a va_list. Both systems keep such arguments in places of
// eight bytes, one after the other. A caller puts numbers with a point into the whole registers too.
inline va_list rest64(Cpu64 *c, size_t first)
{
    M64(c->rsp + 8) = c->rcx, M64(c->rsp + 16) = c->rdx, M64(c->rsp + 24) = c->r8, M64(c->rsp + 32) = c->r9;
    return reinterpret_cast<va_list>(c->rsp + 8 + 8 * first);
}

template <class T> struct is_function_pointer : std::false_type {};
template <class R, class... A> struct is_function_pointer<R (*)(A...)> : std::true_type {};
template <class T> constexpr bool in_register = sizeof(T) == 1 || sizeof(T) == 2 || sizeof(T) == 4 || sizeof(T) == 8;

// A value in a whole register, as Microsoft's compiler puts it there: what is above it does not count.
template <class T> uint64_t bits_of(T value)
{
    if constexpr (std::is_pointer_v<T>) return reinterpret_cast<uint64_t>(value);
    else if constexpr (std::is_enum_v<T>) return bits_of(static_cast<std::underlying_type_t<T>>(value));
    else if constexpr (std::is_integral_v<T>) return static_cast<uint64_t>(static_cast<std::make_unsigned_t<std::conditional_t<std::is_same_v<T, bool>, char, T>>>(value));
    else {
        uint64_t word = 0;
        std::memcpy(&word, &value, (std::min)(sizeof value, sizeof word)); // windows.h may have a macro of that name
        return word;
    }
}

template <class R, class... A> struct EntryPool {
    using Function = R (*)(A...);
    static constexpr int SIZE = std::is_same_v<Function, WNDPROC> ? 512 : 48;
    static inline uint64_t guests[SIZE];
    static inline int used;

    template <class T> static uint64_t word(T &value)
    {
        using Plain = std::remove_cv_t<std::remove_reference_t<T>>;
        if constexpr (std::is_same_v<Plain, HINSTANCE>) return module_out64(value);
        else if constexpr (std::is_pointer_v<Plain>) {
            com_seen(static_cast<Plain>(value));
            return reinterpret_cast<uint64_t>(value);
        } else if constexpr (std::is_class_v<Plain> && !in_register<Plain>) return reinterpret_cast<uint64_t>(&value);
        else return bits_of<Plain>(value);
    }
    __attribute__((noinline)) static R run(uint64_t guest, A... arguments)
    {
        if constexpr (std::is_same_v<std::tuple<A...>, std::tuple<HWND, UINT, WPARAM, LPARAM>>) return static_cast<R>(message_to_program64(guest, arguments...));
        else return called(guest, arguments...);
    }
    static R called(uint64_t guest, A... arguments)
    {
        const uint64_t words[sizeof...(A) + 1] = {(std::is_reference_v<A> ? reinterpret_cast<uint64_t>(&arguments) : word(arguments))...};
        GuestResult64 result = guest_callback64(guest, words, sizeof...(A));
        if constexpr (std::is_void_v<R>) return;
        else if constexpr (std::is_floating_point_v<R>) {
            R number;
            std::memcpy(&number, &result.number, sizeof number);
            return number;
        } else if constexpr (std::is_pointer_v<R>) return reinterpret_cast<R>(result.whole);
        else return static_cast<R>(result.whole);
    }
    template <int N> static R entry(A... arguments) { return run(guests[N], arguments...); }
    template <int... N> static constexpr std::array<Function, SIZE> make(std::integer_sequence<int, N...>) { return {entry<N>...}; }

    // The same function of the program always has the same entry.
    static Function of(uint64_t guest)
    {
        static constexpr std::array<Function, SIZE> entries = make(std::make_integer_sequence<int, SIZE>());
        if (guest_module_at64(guest) < 0) { // none, a number, or one of the kit's own
            if constexpr (std::is_same_v<Function, WNDPROC>) return procedure_of_windows64(guest);
            else return reinterpret_cast<Function>(guest);
        }
        int n = 0;
        while (n < used && guests[n] != guest) ++n;
        if (n == SIZE) guest_stop64("it gave Windows more than %d functions of one kind (after %s)", SIZE, guest_last_call64());
        if (n == used) {
            guests[used++] = guest;
            entry_made64(reinterpret_cast<const void *>(entries[static_cast<size_t>(n)]), guest);
        }
        return entries[static_cast<size_t>(n)];
    }
};
template <class R, class... A> R (*entry_for(R (*)(A...), uint64_t guest))(A...) { return EntryPool<R, A...>::of(guest); }
template <class F> F entry64(uint64_t guest) { return entry_for(static_cast<F>(nullptr), guest); }
template <class F> F entry64(F guest) { return entry_for(static_cast<F>(nullptr), reinterpret_cast<uint64_t>(guest)); } // from a structure
template <class F> F guest64(F entry) { return reinterpret_cast<F>(entry_guest64(reinterpret_cast<const void *>(entry))); }

// One argument of a call: get() is what the kit gets, done() looks at what it wrote.
template <class T> struct Argument64 {
    uint64_t value;
    T get()
    {
        if constexpr (std::is_same_v<T, HINSTANCE>) return module_in64(value);
        else if constexpr (is_function_pointer<T>::value) return entry64<T>(value);
        else if constexpr (std::is_pointer_v<T>) {
            if constexpr (std::is_class_v<std::remove_pointer_t<T>>) com_given(reinterpret_cast<T>(value));
            return reinterpret_cast<T>(value);
        } else if constexpr (std::is_integral_v<T> || std::is_enum_v<T>) return static_cast<T>(value);
        else if constexpr (in_register<T>) {
            std::remove_cv_t<T> out;
            std::memcpy(&out, &value, sizeof out);
            return out;
        } else return *reinterpret_cast<T *>(value);
    }
    void done()
    {
        if constexpr (std::is_same_v<T, HINSTANCE *>) {
            if (value) *reinterpret_cast<uint64_t *>(value) = module_out64(*reinterpret_cast<HINSTANCE *>(value));
        } else if constexpr (std::is_pointer_v<T>) {
            using Pointed = std::remove_pointer_t<T>;
            if constexpr (std::is_pointer_v<Pointed> && !std::is_const_v<Pointed>) {
                if constexpr (std::is_class_v<std::remove_pointer_t<Pointed>>) {
                    if (value) com_seen(*reinterpret_cast<Pointed *>(value));
                }
            }
        }
    }
};
template <class T> struct Argument64<T &> {
    uint64_t value;
    T &get() { return *reinterpret_cast<T *>(value); }
    void done() {}
};
template <class T> uint64_t taken(const Cpu64 *c, uint64_t rsp, size_t i)
{
    if constexpr (std::is_floating_point_v<T>) return i < 4 ? c->x[i].q[0] : M64(rsp + 8 + 8 * i);
    else return argument64(c, rsp, i);
}
// Calls that name an interface by its identifier write the object to a void **.
template <class... A, size_t... I> bool seen_by_iid(std::tuple<Argument64<A>...> &all, std::index_sequence<I...>)
{
    const GUID *iid = nullptr;
    void **out = nullptr;
    ((std::is_same_v<A, const GUID &> ? void(iid = reinterpret_cast<const GUID *>(std::get<I>(all).value)) : void()), ...);
    ((std::is_same_v<A, void **> ? void(out = reinterpret_cast<void **>(std::get<I>(all).value)) : void()), ...);
    if (!iid || !out || !*out || com_seen_iid64(*iid, *out)) return true;
    static_cast<IUnknown *>(*out)->Release();
    *out = nullptr;
    return false;
}

// first: how many places before the arguments are taken, by the object of a method. Its large results have a place of their own.
template <class R, class... A, size_t... I, class F> void call64(Cpu64 *c, size_t first, bool method, F call, std::index_sequence<I...> places)
{
    const uint64_t rsp = c->rsp, rip = M64(rsp);
    uint64_t result_place = 0;
    if constexpr (std::is_class_v<R>) {
        if (method || !in_register<R>) result_place = argument64(c, rsp, first++);
    }
    std::tuple<Argument64<A>...> all{Argument64<A>{taken<A>(c, rsp, first + I)}...};
    bool known = true;
    auto after = [&] {
        (std::get<I>(all).done(), ...);
        if constexpr ((std::is_same_v<A, void **> || ...)) known = seen_by_iid<A...>(all, places);
        finish64(c, rsp, rip);
    };
    auto failed = [&] { finish64(c, rsp, rip); }; // what the program gave for an object can still hold anything
    if constexpr (std::is_void_v<R>) {
        call(std::get<I>(all).get()...);
        after();
        c->rax = 0;
    } else {
        std::remove_cv_t<R> result = call(std::get<I>(all).get()...);
        if constexpr (std::is_same_v<R, HRESULT>) {
            result < 0 ? failed() : after();
            if (!known) result = static_cast<HRESULT>(0x80004002); // E_NOINTERFACE
        }
        else after();
        if constexpr (std::is_floating_point_v<R>) c->x[0] = Xmm{}, std::memcpy(&c->x[0], &result, sizeof result);
        else if constexpr (std::is_class_v<R>) {
            if (result_place) std::memcpy(reinterpret_cast<void *>(result_place), static_cast<const void *>(&result), sizeof result), c->rax = result_place;
            else c->rax = bits_of(result);
        } else if constexpr (std::is_same_v<R, HINSTANCE>) c->rax = module_out64(result);
        else if constexpr (is_function_pointer<R>::value) c->rax = entry_guest64(reinterpret_cast<const void *>(result));
        else if constexpr (std::is_pointer_v<R>) com_seen(result), c->rax = reinterpret_cast<uint64_t>(result);
        else c->rax = bits_of<std::remove_cv_t<R>>(result);
    }
}

template <class R, class... A> void call_function64(Cpu64 *c, R (*function)(A...)) { call64<R, A...>(c, 0, false, function, std::index_sequence_for<A...>()); }
template <auto Function> void automatic64(Cpu64 *c, uint64_t) { call_function64(c, Function); }
template <void (*Function)(Cpu64 *)> void raw64(Cpu64 *c, uint64_t) { Function(c); }

template <class R, class... A> void call_method64(Cpu64 *c, uint64_t target, R (*)(A...))
{
    void *object = reinterpret_cast<void *>(c->rcx);
    auto method = reinterpret_cast<R (*)(void *, A...)>(target);
    call64<R, A...>(c, 1, true, [&](A... a) { return method(object, static_cast<A>(a)...); }, std::index_sequence_for<A...>());
}
template <class T, class R, class... A> constexpr auto plain64(R (T::*)(A...)) { return static_cast<R (*)(A...)>(nullptr); }
template <class T, class R, class... A> constexpr auto plain64(R (T::*)(A...) const) { return static_cast<R (*)(A...)>(nullptr); }
template <auto Method> constexpr bool shows_picture64 = false; // the methods that do, where a program waits for the next one: SHOWS64
#define SHOWS64(I, name) template <> constexpr bool shows_picture64<&I::name> = true;
template <auto Method> void method64(Cpu64 *c, uint64_t target)
{
    call_method64(c, target, plain64(Method));
    if constexpr (shows_picture64<Method>) kit_pace_rest(SUCCEEDED(static_cast<HRESULT>(c->rax)));
}
template <class M> int slot64(M method) // a pointer to a virtual method holds its place in the table
{
    uint64_t place[2] = {};
    static_assert(sizeof method == sizeof place);
    std::memcpy(place, &method, sizeof place);
    return static_cast<int>(place[0] / 8);
}

const Method64 unknown_methods64[] = {{0, method64<&IUnknown::QueryInterface>, "IUnknown::QueryInterface"}, {1, method64<&IUnknown::AddRef>, "IUnknown::AddRef"},
                                      {2, method64<&IUnknown::Release>, "IUnknown::Release"}};
const Interface64 unknown_interface64 = {"IUnknown", nullptr, unknown_methods64, 3};

} // namespace

#define CALL64(name) {#name, automatic64<&name>, reinterpret_cast<const void *>(&name)}
#define OWN64(name) {#name, automatic64<&own_##name>, reinterpret_cast<const void *>(&own_##name)}
#define RAW64(name) {#name, raw64<&raw_##name>, reinterpret_cast<const void *>(&raw_##name)}
#define DATA64(name, place) {#name, nullptr, place}
// INTERFACE64(IUnknown, &IID_IUnknown, METHOD64(IUnknown, AddRef), ...)
#define METHOD64(I, name) Method64{slot64(&I::name), method64<&I::name>, #I "::" #name, shape64(plain64(&I::name))}
#define INTERFACE64(I, iid, ...) \
    template <> [[maybe_unused]] const Interface64 *interface64<I>() { \
        static const Method64 methods[] = {__VA_ARGS__}; \
        static const Interface64 type = {#I, iid, methods, static_cast<int>(sizeof methods / sizeof *methods)}; \
        return &type; \
    }

#endif
