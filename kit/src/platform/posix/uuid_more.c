/* More interface numbers a program would link from dxguid.lib, dinput8.lib, strmiids.lib, amstrmid.lib and d3dxof.lib. Weak,
 * for programs that define their own with INITGUID. */
#include "internal.h"

#undef DEFINE_GUID
#define DEFINE_GUID(name, l, w1, w2, b1, b2, b3, b4, b5, b6, b7, b8) \
    RR95_WEAK const GUID name = {l, w1, w2, {b1, b2, b3, b4, b5, b6, b7, b8}}

#include <dsound.h>
#include <dinput.h>
#include <ddraw.h>
#include <amstream.h>
#include <ddstream.h>
#include <dshow.h>
#include <wincodec.h>
#include <dmusici.h>
#include <dxfile.h>
