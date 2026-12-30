// Shared pieces of the bridge from converted Direct3D 12 calls to the kit's own layer (kit/src/d3d12). Few games need it:
// the converter takes only 32-bit x86 programs, and nearly all that use Direct3D 12 are 64-bit.
#ifndef BRIDGE_D3D12_H
#define BRIDGE_D3D12_H

#include "bridge.h"
#include "d3d12_layouts.h"

#include <vector>

namespace bridge12 {
using namespace d3d12_layouts;

inline void *object_at(uint32_t address) { return address ? com_object(address) : nullptr; }
inline uint32_t wrap(void *object, const char *type) { return object ? com_number(static_cast<IUnknown *>(object), type) : 0; }
inline uint64_t host_pointer(uint32_t address) { return address ? reinterpret_cast<uint64_t>(pointer(address)) : 0; }
inline uint64_t host_object(uint32_t address) { return reinterpret_cast<uint64_t>(object_at(address)); }

// The kinds of argument. A method is written as method<slot, result, kind...>; each kind reads its words from the stack.
struct Object {};                 // an object of the program's, or null
struct Place {};                  // its memory, for structures that are the same on both sides, or null
struct Size {};                   // a SIZE_T or a CPU descriptor handle, 32 bits there and 64 here
struct Handle {};                 // of an event or a window
struct Objects {};                // an array of objects, with its length in the argument before
struct HandleOut {};              // a place for a handle
template <class Name> struct Out {}; // a place for a new object; the interface asked for before it is the kit's to check
#define D3D12_NAME(T) struct T##_ { static constexpr const char *text = #T; }
D3D12_NAME(ID3D12Device4);
D3D12_NAME(ID3D12Resource);
D3D12_NAME(ID3D12Heap);
D3D12_NAME(ID3D12Fence);
D3D12_NAME(ID3D12CommandQueue);
D3D12_NAME(ID3D12CommandAllocator);
D3D12_NAME(ID3D12GraphicsCommandList);
D3D12_NAME(ID3D12DescriptorHeap);
D3D12_NAME(ID3D12RootSignature);
D3D12_NAME(ID3D12PipelineState);
D3D12_NAME(ID3D12QueryHeap);
D3D12_NAME(ID3D12CommandSignature);
D3D12_NAME(ID3D12Debug);
D3D12_NAME(IDXGIAdapter4);
D3D12_NAME(IDXGIOutput);

template <class T> struct Pass { // numbers and what fits in one
    static constexpr int words = sizeof(T) == 8 ? 2 : 1;
    T value;
    Pass(const Cpu *c, int at)
    {
        uint32_t raw[2] = {argument(c, at), words == 2 ? argument(c, at + 1) : 0};
        std::memcpy(&value, raw, sizeof value);
    }
    T get() { return value; }
    void done() {}
};
struct OneWord {
    static constexpr int words = 1;
    uint32_t raw;
    OneWord(const Cpu *c, int at) : raw(argument(c, at)) {}
    void done() {}
};
template <> struct Pass<Object> : OneWord { using OneWord::OneWord; void *get() { return object_at(raw); } };
template <> struct Pass<Place> : OneWord { using OneWord::OneWord; void *get() { return raw ? pointer(raw) : nullptr; } };
template <> struct Pass<Size> : OneWord { using OneWord::OneWord; uint64_t get() { return raw; } };
template <> struct Pass<Handle> : OneWord { using OneWord::OneWord; void *get() { return object_of(raw); } };
template <> struct Pass<Objects> : OneWord {
    std::vector<void *> all;
    Pass(const Cpu *c, int at) : OneWord(c, at)
    {
        uint32_t count = raw ? argument(c, at - 1) : 0;
        for (uint32_t i = 0; i < count; ++i) all.push_back(object_at(M32(raw + i * 4)));
    }
    void **get() { return raw ? all.data() : nullptr; }
};
template <> struct Pass<HandleOut> : OneWord {
    using OneWord::OneWord;
    void *handle = nullptr;
    void **get() { return raw ? &handle : nullptr; }
    void done() { if (raw) M32(raw) = number_of(handle); }
};
template <class Name> struct Pass<Out<Name>> : OneWord {
    using OneWord::OneWord;
    void *object = nullptr;
    void **get() { return raw ? &object : nullptr; }
    void done() { if (raw) M32(raw) = wrap(object, Name::text); }
};
template <> struct Pass<Range<uint64_t>> : OneWord { // a pointer to one
    using OneWord::OneWord;
    Range<uint64_t> range = {};
    const void *get() { return raw ? (range = {M32(raw), M32(raw + 4)}, &range) : nullptr; }
};

// A structure as the result of a method: Microsoft's compiler passes the place for it before the other arguments.
template <class T> struct Result { static constexpr bool placed = false; };
template <int Words> struct Words32 { uint32_t word[Words]; };
template <int Words> struct Words64 { uint64_t word[Words]; };
struct HandleResult { uint64_t word; };                       // a CPU descriptor handle
template <int Words> struct Result<Words32<Words>> { static constexpr bool placed = true; };
template <int Words> struct Result<Words64<Words>> { static constexpr bool placed = true; };
template <> struct Result<HandleResult> { static constexpr bool placed = true; };

template <int Slot, class R, class... A> R call_slot(void *object, A... arguments)
{
    return reinterpret_cast<R (STDMETHODCALLTYPE *)(void *, A...)>((*static_cast<void ***>(object))[Slot])(object, arguments...);
}

template <int Slot, class R, class... A, size_t... I> void call_method(Cpu *c, std::index_sequence<I...>)
{
    constexpr int first = Result<R>::placed ? 2 : 1;
    int at = first, starts[sizeof...(A) + 1] = {};
    ((starts[I] = at, at += Pass<A>::words), ...);
    void *object = com_object(argument(c, 0));
    std::tuple<Pass<A>...> all{Pass<A>(c, starts[I])...};
    size_t words = static_cast<size_t>(at);
    if constexpr (std::is_void_v<R>) {
        call_slot<Slot, R>(object, std::get<I>(all).get()...);
        (std::get<I>(all).done(), ...);
        finish(c, 0, words);
    } else if constexpr (Result<R>::placed) {
        uint32_t place = argument(c, 1);
        R result = call_slot<Slot, R>(object, std::get<I>(all).get()...);
        if constexpr (std::is_same_v<R, HandleResult>) M32(place) = static_cast<uint32_t>(result.word);
        else std::memcpy(pointer(place), &result, sizeof result);
        finish(c, place, words);
    } else {
        R result = call_slot<Slot, R>(object, std::get<I>(all).get()...);
        (std::get<I>(all).done(), ...);
        if constexpr (sizeof(R) == 8) finish(c, result, words);
        else finish(c, static_cast<uint32_t>(result), words);
    }
}
template <int Slot, class R, class... A> void method(Cpu *c) { call_method<Slot, R, A...>(c, std::index_sequence_for<A...>()); }

// Memory of the program's with the text in it, as an ID3DBlob.
uint32_t make_blob(const void *data, uint32_t size);
// The kit has made one: its contents move to the program's memory.
uint32_t take_blob(void *blob);
std::vector<InputElement<uint64_t>> host_elements(uint32_t address, uint32_t count);
// In bridge_d3d12_newer.cpp.
void bridge_SetEventOnMultipleFenceCompletion(Cpu *c);
void bridge_CreatePipelineState(Cpu *c);
void refused(const char *what); // says so on standard error

} // namespace bridge12
#endif
