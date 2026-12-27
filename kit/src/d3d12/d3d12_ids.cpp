// The identifiers of Direct3D 12's interfaces, which Microsoft's dxguid.lib has. They are weak, so that a program with its
// own copy keeps it.
#include <windows.h>
#include <unknwn.h>
#undef DEFINE_GUID
#define DEFINE_GUID(name, l, w1, w2, b1, b2, b3, b4, b5, b6, b7, b8) \
    extern "C" __attribute__((weak)) const GUID name = {l, w1, w2, {b1, b2, b3, b4, b5, b6, b7, b8}}
#include "d3d12.h"
