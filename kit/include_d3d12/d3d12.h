/* Microsoft's d3d12.h (MIT licence, fetched by kit/third_party/d3d12/fetch.sh) on the kit's windows.h. */
#ifndef KIT_D3D12_H
#define KIT_D3D12_H
#include "rpcndr.h"
/* A source port may define _WIN32 for itself. The header would then expect some calls in the form of another compiler. */
#pragma push_macro("_WIN32")
#undef _WIN32
#include <directx/d3d12.h>
#pragma pop_macro("_WIN32")

#ifdef __cplusplus
/* IID_PPV_ARGS and __uuidof, as Microsoft's compiler gives them. */
#include "kit_d3d12_ids.h"
#endif
#endif
