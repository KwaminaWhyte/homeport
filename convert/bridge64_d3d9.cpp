// Direct3D 9 and D3DX for 64-bit programs: the kit's own calls and objects, as they are declared. calls64.py found the calls.
#include "bridge64_d3d9.h"

#include "interfaces64_d3d9.inc"
void bridge_objects_d3d9_64() { know_interfaces64_d3d9(); }

BRIDGE_TABLE64(guest_d3d9_calls64) {
#include "calls64_d3d9.inc"
    {nullptr, nullptr, nullptr},
};

static int own_D3DPERF_BeginEvent(D3DCOLOR, const WCHAR *) { return 0; }
static int own_D3DPERF_EndEvent() { return 0; }
static void own_D3DPERF_SetMarker(D3DCOLOR, const WCHAR *) {}
static void own_D3DPERF_SetOptions(DWORD) {}
static DWORD own_D3DPERF_GetStatus() { return 0; }
BRIDGE_TABLE64(guest_d3d9_64) {
    OWN64(D3DPERF_BeginEvent), OWN64(D3DPERF_EndEvent), OWN64(D3DPERF_SetMarker), OWN64(D3DPERF_SetOptions), OWN64(D3DPERF_GetStatus), {nullptr, nullptr, nullptr},
};
