// Windows calls from the converted 32-bit program to the kit's 64-bit functions.
// CALL(Name) works the conversion out from the kit's own declaration. Structures that hold pointers or
// handles, and calls that come back into the program, are written out in the bridge_*.cpp files.
#ifndef CONVERT_BRIDGE_H
#define CONVERT_BRIDGE_H

#include "last_words.h"
#include "runtime.h"

#include <windows.h>
#include <mmsystem.h>
#include <unknwn.h>
#include "../../kit/src/platform/posix/code_page.h"
extern "C" UINT rr95_program_page(void); // in which to read a text of the kit's A calls first
extern "C" bool rr95_program_text(const char *utf8, char *out, size_t size);
extern "C" BOOL kit_lead_byte(UINT page, BYTE byte);

#include <cstring>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

// Handles are 64-bit in the kit, so the program gets a small number for each. Values below 64 KB pass through.
uint32_t number_of(const void *object);
void *object_of(uint32_t number);
void *object_or_number(uint32_t number); // where the program may have put something else

// Objects with methods, such as IDirectDraw. The program sees a small block pointing to a table of bridge functions.
uint32_t com_number(IUnknown *object, const char *type);
IUnknown *com_object(uint32_t address); // one that the kit made
IUnknown *com_any_object(uint32_t address); // or one of the program's own, for calls that only use IUnknown's methods
const char *com_type(uint32_t address); // the interface that the program knows it by, or null
const char *com_iid_type(const GUID &iid);
const GUID *com_type_iid(const char *type); // the first one that names it
bool com_has_versions(const char *type);
void com_same_object(IUnknown *one, IUnknown *other); // two interfaces of one object: if they share a count, they end together
std::vector<IUnknown *> com_versions(IUnknown *object); // it, and those that end with it
// The program's addresses for an object that ended, or for all its versions. One that is gone ended with another object, and the
// program may still let go of it, which does nothing.
void com_forget(IUnknown *object, bool gone = false);
void com_ended(IUnknown *object, bool gone = false);
uint32_t bridge_blob(const void *data, uint32_t bytes); // an ID3DXBuffer, which is also an ID3D10Blob: a copy of data, or zeros
uint32_t guest_task_alloc(uint32_t size); // a guest block that the guest's CoTaskMemFree can free
void guest_task_free(uint32_t block); // the same as that; other addresses do nothing
uint32_t guest_module_base(const char *name); // a converted DLL's image base, as a Windows module handle
const char *guest_module_name(uint32_t base);
const char *com_own_type(IUnknown *object, const char *type); // the fullest known interface of an object given as a more general one
bool com_iid_is_iunknown(const GUID &iid);
void com_release(Cpu *c);
void com_addref(Cpu *c);
void com_query(Cpu *c);
template <class T> const char *interface_name(); // set by COM_INTERFACE below

inline uint32_t argument(const Cpu *c, size_t i) { return M32(c->esp + 4 + 4 * static_cast<uint32_t>(i)); }
inline void finish(Cpu *c, uint64_t result, size_t arguments) // the called function removes its arguments
{
    c->eax = static_cast<uint32_t>(result), c->edx = static_cast<uint32_t>(result >> 32);
    c->esp += 4 + 4 * static_cast<uint32_t>(arguments);
}

template <class T = void> T *pointer(uint32_t address) // small values are numbers, such as resource IDs
{
    return reinterpret_cast<T *>(address < 0x10000 ? static_cast<uintptr_t>(address) : reinterpret_cast<uintptr_t>(GUEST_MEMORY) + address);
}
inline bool in_guest(const void *p) { return (reinterpret_cast<uintptr_t>(p) - reinterpret_cast<uintptr_t>(GUEST_MEMORY)) >> 32 == 0; }
inline uint32_t guest_address(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p) - reinterpret_cast<uintptr_t>(GUEST_MEMORY)); }

// Structures that look the same to 32-bit and 64-bit programs.
template <class T> struct same_layout : std::is_arithmetic<T> {};
#define SAME_LAYOUT(T, size) template <> struct same_layout<T> : std::true_type { static_assert(sizeof(T) == size); }
SAME_LAYOUT(RECT, 16);
SAME_LAYOUT(POINT, 8);
SAME_LAYOUT(SIZE, 8);
SAME_LAYOUT(TEXTMETRICA, 56);
SAME_LAYOUT(CPINFO, 20);
SAME_LAYOUT(FILETIME, 8);
SAME_LAYOUT(SYSTEMTIME, 16);
SAME_LAYOUT(LARGE_INTEGER, 8);
SAME_LAYOUT(LOGFONTA, 60);
SAME_LAYOUT(PALETTEENTRY, 4);
SAME_LAYOUT(RGBQUAD, 4);
SAME_LAYOUT(LOGPALETTE, 8);
SAME_LAYOUT(BITMAPINFOHEADER, 40);
SAME_LAYOUT(BITMAPINFO, 44);
SAME_LAYOUT(MMCKINFO, 20);
SAME_LAYOUT(GUID, 16);
SAME_LAYOUT(WIN32_FIND_DATAA, 320);
SAME_LAYOUT(JOYCAPSA, 404);
SAME_LAYOUT(JOYCAPSW, 728);
SAME_LAYOUT(JOYINFO, 16);
SAME_LAYOUT(JOYINFOEX, 52);
SAME_LAYOUT(TIMECAPS, 8);
SAME_LAYOUT(WINDOWPLACEMENT, 44);

template <class T> T take(uint32_t value)
{
    static_assert(!std::is_same_v<T, double>, "write this call out: a double has two places");
    if constexpr (std::is_pointer_v<T>) {
        using Pointed = std::remove_cv_t<std::remove_pointer_t<T>>;
        if constexpr (std::is_same_v<T, const void *> || same_layout<Pointed>::value) return pointer<std::remove_pointer_t<T>>(value);
        else if constexpr (std::is_same_v<T, void *>) return object_of(value); // HANDLE, HGDIOBJ; see BUFFERS for plain memory
        else if constexpr (std::is_same_v<IUnknown, Pointed>) return com_any_object(value);
        else if constexpr (std::is_base_of_v<IUnknown, Pointed>) return static_cast<T>(com_object(value));
        else {
            static_assert(std::is_empty_v<Pointed> || sizeof(Pointed) <= sizeof(int), "write this call out: its structure differs");
            return static_cast<T>(object_of(value));
        }
    } else if constexpr (std::is_same_v<T, float> || (std::is_class_v<T> && sizeof(T) == sizeof value)) { // or a COORD, which is one word
        T number;
        std::memcpy(&number, &value, sizeof number);
        return number;
    } else if constexpr (std::is_signed_v<T>) return static_cast<T>(static_cast<int32_t>(value));
    else return static_cast<T>(value);
}

// One argument of a call: get() converts it, done() copies back what the kit wrote.
template <class T, bool Buffer = false> struct Argument {
    uint32_t value;
    T get() { if constexpr (Buffer) return static_cast<T>(pointer(value)); else return take<T>(value); }
    void done() {}
};
template <class T> struct is_handle : std::bool_constant<std::is_pointer_v<T> && !same_layout<std::remove_cv_t<std::remove_pointer_t<T>>>::value> {};
// A place for a handle or an object to be written to.
template <class T> struct Argument<T **, false> {
    uint32_t value;
    T *object = nullptr;
    T **get() { return value ? &object : nullptr; }
    void done()
    {
        if (!value) return;
        if constexpr (std::is_base_of_v<IUnknown, T>) M32(value) = object ? com_number(object, interface_name<T>()) : 0;
        else M32(value) = in_guest(object) ? guest_address(object) : number_of(object);
    }
};

template <class T> struct Argument<T &, false> { // REFGUID and the like
    uint32_t value;
    T &get() { static_assert(same_layout<std::remove_cv_t<T>>::value); return *pointer<T>(value); }
    void done() {}
};

template <> struct Argument<LPSECURITY_ATTRIBUTES, false> { // who may use the object: nobody else can here
    uint32_t value;
    LPSECURITY_ATTRIBUTES get() { return nullptr; }
    void done() {}
};

template <class T> uint64_t give(T value)
{
    if constexpr (std::is_pointer_v<T>) return in_guest(value) ? guest_address(value) : number_of(value);
    else if constexpr (std::is_class_v<T>) { static_assert(sizeof(T) == 4); uint32_t word; return std::memcpy(&word, &value, sizeof word), word; }
    else return static_cast<uint64_t>(value);
}

template <class R, class... A, size_t... I, class F> void convert_call(Cpu *c, size_t first, F call, std::index_sequence<I...>, std::tuple<A...> arguments)
{
    if constexpr (std::is_void_v<R>) {
        call(std::get<I>(arguments).get()...);
        (std::get<I>(arguments).done(), ...);
        finish(c, 0, first + sizeof...(I));
    } else {
        R result = call(std::get<I>(arguments).get()...);
        (std::get<I>(arguments).done(), ...);
        if constexpr (std::is_floating_point_v<R>) c->top = (c->top - 1) & 7, c->st[c->top] = static_cast<double>(result), finish(c, 0, first + sizeof...(I));
        else finish(c, give(result), first + sizeof...(I));
    }
}
template <unsigned Buffers, class R, class... A, size_t... I, class F> void forward(Cpu *c, R (*)(A...), size_t first, F call, std::index_sequence<I...> all)
{
    convert_call<R>(c, first, call, all, std::tuple<Argument<A, (Buffers >> I & 1) && std::is_same_v<A, void *>>...>{Argument<A, (Buffers >> I & 1) && std::is_same_v<A, void *>>{argument(c, first + I)}...});
}
template <class R, class... A> constexpr auto indices(R (*)(A...)) { return std::index_sequence_for<A...>(); }
template <auto F, unsigned Buffers = 0> void automatic(Cpu *c) { forward<Buffers>(c, F, 0, F, indices(F)); }

template <class T, class R, class... A> constexpr auto plain(R (T::*)(A...)) // T is where the method was first declared
    { return static_cast<R (*)(A...)>(nullptr); }
template <class T, auto Method, unsigned Buffers = 0> void automatic_method(Cpu *c)
{
    T *object = static_cast<T *>(com_object(argument(c, 0)));
    forward<Buffers>(c, plain(Method), 1, [&](auto... a) { return (object->*Method)(a...); }, indices(plain(Method)));
}

#define CALL(name) {#name, automatic<name>}
#define BUFFERS(name, mask) {#name, automatic<name, mask>} // mask: which void * arguments are memory, not handles; 1 is the first
#define OWN(name) {#name, bridge_##name}
#define METHOD(I, name) {#I "::" #name, automatic_method<I, &I::name>}
#define OWN_METHOD(I, name) {#I "::" #name, bridge_##I##_##name}
#define COM_INTERFACE(T) template <> inline const char *interface_name<T>() { return #T; }

inline uint32_t guest_copy(const void *data, size_t size)
{
    uint32_t address = guest_alloc(static_cast<uint32_t>(size));
    if (address) std::memcpy(&M8(address), data, size);
    return address;
}

#define BRIDGE_TABLE(name) extern "C" const Bridge name[]; extern "C" const Bridge name[] =

#endif
