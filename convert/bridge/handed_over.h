// What a call hands over for the program to free with CoTaskMemFree: a copy in the program's memory, and the kit's own is freed.
#ifndef CONVERT_HANDED_OVER_H
#define CONVERT_HANDED_OVER_H

#include "bridge.h"

inline uint32_t handed_over(void *data, size_t size)
{
    const uint32_t at = data ? guest_task_alloc(static_cast<uint32_t>(size)) : 0;
    if (at) std::memcpy(pointer(at), data, size);
    CoTaskMemFree(data);
    return at;
}
inline uint32_t handed_over(WCHAR *text)
{
    size_t letters = 0;
    while (text && text[letters++]) {}
    return handed_over(text, letters * sizeof *text);
}

#endif
