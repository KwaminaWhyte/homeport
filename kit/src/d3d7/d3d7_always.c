/* Only in programs that use Direct3D 3 to 7 from the start: see kit_d3d7.h. */
#include "kit_d3d7.h"

__attribute__((constructor)) static void enable(void) { kit_d3d7_enable(); }
