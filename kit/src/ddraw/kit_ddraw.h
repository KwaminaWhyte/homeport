/* How Direct3D 3 to 7 takes its place in front of the kit's DirectDraw. Plain C may include this. */
#ifndef KIT_DDRAW_H
#define KIT_DDRAW_H

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

/* NULL without Direct3D. When set, every object from DirectDrawCreate (version 1, an IDirectDraw), DirectDrawCreateEx (7, an
 * IDirectDraw7) and DirectDrawCreateClipper (0, an IDirectDrawClipper) goes through it, and the program gets what is in
 * `object` afterwards. It takes over the reference; when it fails, the object is still the caller's. */
extern HRESULT (*kit_ddraw_wrap)(void **object, int version);

#ifdef __cplusplus
}
#endif

#endif
