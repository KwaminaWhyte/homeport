/* std::ifstream and std::ofstream take Windows paths, as fopen does. The game's calls to the C++ library's
 * std::filebuf::open come here, and go on to the library with the Mac's path. */
#include "internal.h"

#ifdef __APPLE__
#include <dlfcn.h>

#define FILEBUF_OPEN "_ZNSt3__113basic_filebufIcNS_11char_traitsIcEEE4openEPKcj"
enum { FOR_OUTPUT = 0x10 }; /* std::ios_base::out in libc++ */

void *kit_filebuf_open(void *filebuf, const char *path, unsigned mode) __asm("_" FILEBUF_OPEN);

void *kit_filebuf_open(void *filebuf, const char *path, unsigned mode)
{
    static void *(*library_open)(void *, const char *, unsigned);
    char native[4096];
    if (!library_open) library_open = (void *(*)(void *, const char *, unsigned))dlsym(RTLD_NEXT, FILEBUF_OPEN);
    bool found = path && (mode & FOR_OUTPUT ? rr95_native_path_for_create : rr95_native_path)(path, native, sizeof native);
    return library_open ? library_open(filebuf, found ? native : path, mode) : NULL;
}
#endif
