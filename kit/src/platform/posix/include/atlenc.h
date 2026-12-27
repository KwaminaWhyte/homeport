/* ATL's text encodings: the hexadecimal pair. */
#ifndef __ATLENC_H__
#define __ATLENC_H__

#include <windows.h>

inline int AtlHexEncodeGetRequiredLength(int bytes) { return 2 * bytes; }
inline BOOL AtlHexEncode(const BYTE *data, int bytes, LPSTR text, int *length)
{
    static const char digits[] = "0123456789ABCDEF";
    if (!data || !text || !length || *length < 2 * bytes) return FALSE;
    for (int i = 0; i < bytes; ++i) *text++ = digits[data[i] >> 4], *text++ = digits[data[i] & 15];
    *length = 2 * bytes;
    return TRUE;
}

#endif
