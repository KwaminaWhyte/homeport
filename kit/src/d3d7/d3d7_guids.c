/* The identifiers of Direct3D 3 to 7, which a program would link from dxguid.lib. Weak, for programs that define their own
 * with INITGUID. */
#include <windows.h>
#include <ddraw.h>

#undef DEFINE_GUID
#define DEFINE_GUID(name, l, w1, w2, b1, b2, b3, b4, b5, b6, b7, b8) \
    __attribute__((weak)) const GUID name = {l, w1, w2, {b1, b2, b3, b4, b5, b6, b7, b8}}

#include <d3d.h>
