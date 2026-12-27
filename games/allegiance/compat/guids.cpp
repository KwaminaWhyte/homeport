/* The numbers upstream keeps in src/guids/guids.cpp, which itself needs OLE DB headers for the server's database. */
#include <windows.h>
#undef DEFINE_GUID
#define DEFINE_GUID(name, l, w1, w2, b1, b2, b3, b4, b5, b6, b7, b8) \
    extern "C" const GUID name = {l, w1, w2, {b1, b2, b3, b4, b5, b6, b7, b8}}

#include <dplay8.h>
#include <dpaddr.h>
#include "../upstream/src/guids/guids.h"
