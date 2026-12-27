/* The interface numbers a program would link from dxguid.lib and uuid.lib. Weak, for programs that define their own. */
#include "internal.h"

#include <ddraw.h>
#include <dsound.h>

#define DIRECTX_IID(name, first, second) RR95_WEAK const GUID name = {first, second, 0x11CE, {0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60}}

RR95_WEAK const IID IID_IUnknown = {0, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
DIRECTX_IID(IID_IDirectDraw, 0x6C14DB80, 0xA733);
DIRECTX_IID(IID_IDirectDrawSurface, 0x6C14DB81, 0xA733);
DIRECTX_IID(IID_IDirectDrawPalette, 0x6C14DB84, 0xA733);
DIRECTX_IID(IID_IDirectDrawClipper, 0x6C14DB85, 0xA733);
