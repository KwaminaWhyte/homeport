// VerifyVersionInfo for both bridges. The PC has Windows 10, as the kit's GetVersionEx says.
#ifndef CONVERT_VERSIONS_H
#define CONVERT_VERSIONS_H

#include <windows.h>

#include <cstdint>

struct Version { DWORD size, major, minor, build, platform; }; // and a text of 128 letters, two numbers of the service pack, the suites and the kind

// `pack` is the service pack's first number. A larger first part of the version settles it: 10.0 is later than 6.1.
inline BOOL version_is(const Version *want, WORD pack, DWORD types, uint64_t mask)
{
    // minor, major, build, platform, two of the service pack
    const DWORD have[] = {0, 10, 19045, 2, 0, 0}, wanted[] = {want->minor, want->major, want->build, want->platform, 0, pack};
    int order = 0;
    unsigned how = 0;
    for (unsigned i : {1u, 0u, 2u, 5u}) {
        if (!(types >> i & 1)) continue;
        if (!how) how = mask >> 3 * i & 7;
        if (!order) order = have[i] < wanted[i] ? -1 : have[i] > wanted[i];
    }
    const bool good = !how || (how == 1 ? !order : how == 2 ? order > 0 : how == 3 ? order >= 0 : how == 4 ? order < 0 : order <= 0);
    if (good && (!(types & 8) || wanted[3] == have[3])) return TRUE;
    return SetLastError(ERROR_OLD_WIN_VERSION), FALSE;
}
#endif
