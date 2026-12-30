// DirectInput's descriptions with names of 16-bit letters. The kit's have small ones; both bridges make the wide ones from them.
#ifndef CONVERT_INPUT_WIDE_H
#define CONVERT_INPUT_WIDE_H

#include <dinput.h>
#include <cstdint>
#include <cstring>

namespace {

// What a program is told about a device, an object or an effect: numbers, one or two names of 260 letters, and numbers again.
// The wide versions differ only in the names.
template <class T> struct Shape;
template <> struct Shape<DIDEVICEINSTANCEA> { enum { BEFORE = 40, NAMES = 2, AFTER = 20 }; };
template <> struct Shape<DIDEVICEOBJECTINSTANCEA> { enum { BEFORE = 32, NAMES = 1, AFTER = 24 }; };
template <> struct Shape<DIEFFECTINFOA> { enum { BEFORE = 32, NAMES = 1, AFTER = 0 }; };
template <class T> constexpr uint32_t wide_size() { return Shape<T>::BEFORE + Shape<T>::NAMES * MAX_PATH * 2 + Shape<T>::AFTER; }
// The first `size` bytes of the wide version, which begins with its size.
template <class T> void make_wide(const T &from, void *to, uint32_t size)
{
    static_assert(sizeof(T) == Shape<T>::BEFORE + Shape<T>::NAMES * MAX_PATH + Shape<T>::AFTER);
    alignas(8) uint8_t whole[wide_size<T>()] = {};
    auto bytes = reinterpret_cast<const char *>(&from);
    std::memcpy(whole, bytes, Shape<T>::BEFORE);
    for (int i = 0; i < Shape<T>::NAMES; ++i)
        MultiByteToWideChar(CP_UTF8, 0, bytes + Shape<T>::BEFORE + i * MAX_PATH, -1, reinterpret_cast<WCHAR *>(whole + Shape<T>::BEFORE + i * MAX_PATH * 2), MAX_PATH);
    std::memcpy(whole + sizeof whole - Shape<T>::AFTER, bytes + sizeof from - Shape<T>::AFTER, Shape<T>::AFTER);
    std::memcpy(whole, &size, 4);
    std::memcpy(to, whole, size);
}

} // namespace

#endif
