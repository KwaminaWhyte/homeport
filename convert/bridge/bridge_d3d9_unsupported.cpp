/* D3DX families the porting kit does not provide, reported by name with E_NOTIMPL. */
#include "bridge_d3d9.h"
#include "bridge_d3d9_d3dx.h"

#include <cstdio>
#include <cstring>

/* D3DX families the kit does not provide: report the gap and fail with E_NOTIMPL (the standard "not
 * implemented" HRESULT) instead of succeeding silently. Other D3DX entry points stay out of the bridge;
 * the converter stops at the first call with a message naming the function and library. */
void tell_unsupported(const char *name, const char *what)
{
    static const char *said[64];
    for (const char *s : said) if (s && !std::strcmp(s, name)) return;
    for (const char *&s : said) if (!s) { s = name; break; }
    std::fprintf(stderr, "D3DX9: %s is not implemented by the porting kit (%s)\n", name, what);
}
template <int Args, int OutArg> void unsupported(Cpu *c, const char *name, const char *what)
{
    for (int i = OutArg; i >= 0 && i < (OutArg ? Args : 1); ++i)
        if (argument(c, i)) M32(argument(c, i)) = 0;
    tell_unsupported(name, what);
    finish(c, static_cast<uint32_t>(E_NOTIMPL), Args);
}
#define MISSING_ON_32_BITS
#define MISSING64(name, arguments, out, number, what) static void bridge_##name(Cpu *c) { unsupported<arguments, out>(c, #name, what); }
#include "bridge64_d3dx_missing.inc"
#undef MISSING64
#define MISSING64(name, arguments, out, number, what) OWN(name),
BRIDGE_TABLE(guest_bridge_d3dx_missing) {
#include "bridge64_d3dx_missing.inc"
    {nullptr, nullptr},
};
