// Calls to a method of a host object by its place in the table, for the bridges to interfaces with many plain methods.
#ifndef BRIDGE_METHODS_H
#define BRIDGE_METHODS_H

#include "bridge.h"

#include <cstring>
#include <tuple>
#include <type_traits>

// Each file has its own copy, because the Direct3D 11 bridge has other templates with these names.
namespace {

inline void finish_method(Cpu *c, uint64_t result, size_t explicit_arguments)
{
    finish(c, result, 1 + explicit_arguments);
}

struct Object {};
struct Place {};
struct WindowHandle {};
struct GuidRef {};
struct SharedOut {};
template <class Name> struct Out {};

template <class T> struct Pass {
    using Host = T;
    uint32_t raw;
    T get()
    {
        static_assert(sizeof(T) == 4, "a value argument is one 32-bit slot");
        T value = {};
        std::memcpy(&value, &raw, 4);
        return value;
    }
    void done() {}
};
template <> struct Pass<Object> {
    using Host = void *;
    uint32_t raw;
    void *get() { return raw ? static_cast<void *>(com_object(raw)) : nullptr; }
    void done() {}
};
template <> struct Pass<Place> {
    using Host = void *;
    uint32_t raw;
    void *get() { return raw ? pointer<void>(raw) : nullptr; }
    void done() {}
};
template <> struct Pass<WindowHandle> {
    using Host = HWND;
    uint32_t raw;
    HWND get() { return raw ? static_cast<HWND>(object_of(raw)) : nullptr; }
    void done() {}
};
template <> struct Pass<GuidRef> {
    using Host = const GUID &;
    uint32_t raw;
    GUID value = {};
    const GUID &get()
    {
        if (raw) value = *pointer<GUID>(raw);
        return value;
    }
    void done() {}
};
template <> struct Pass<SharedOut> {
    using Host = HANDLE *;
    uint32_t raw;
    HANDLE shared = nullptr;
    HANDLE *get() { return raw ? &shared : nullptr; }
    void done()
    {
        if (raw) M32(raw) = shared ? number_of(shared) : 0;
    }
};
template <class Name> struct Pass<Out<Name>> {
    using Host = void **;
    uint32_t raw;
    void *object = nullptr;
    void **get() { return raw ? &object : nullptr; }
    void done()
    {
        if (raw) M32(raw) = object ? com_number(static_cast<IUnknown *>(object), Name::text) : 0;
    }
};

template <class Fn> Fn method_slot(void *object, int slot)
{
    return reinterpret_cast<Fn>((*reinterpret_cast<void ***>(object))[slot]);
}

template <int Slot, class R, class... A, size_t... I> void call_method(Cpu *c, std::index_sequence<I...>)
{
    void *object = com_object(argument(c, 0));
    std::tuple<Pass<A>...> all{Pass<A>{argument(c, 1 + I)}...};
    auto call = method_slot<R(STDMETHODCALLTYPE *)(void *, typename Pass<A>::Host...)>(object, Slot);
    if constexpr (std::is_void_v<R>) {
        call(object, std::get<I>(all).get()...);
        (std::get<I>(all).done(), ...);
        finish_method(c, 0, sizeof...(A));
    } else {
        R result = call(object, std::get<I>(all).get()...);
        (std::get<I>(all).done(), ...);
        finish_method(c, static_cast<uint32_t>(result), sizeof...(A));
    }
}
template <int Slot, class R, class... A> void method(Cpu *c) { call_method<Slot, R, A...>(c, std::index_sequence_for<A...>()); }

} // namespace

#endif
