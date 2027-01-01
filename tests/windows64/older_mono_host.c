/* A Unity game has names of internal calls, and the kit then looks for Mono. Here it finds older_mono_library.c. */
#include <stdlib.h>
const char *kit_mono_icall_name(int i)
{
    (void)i;
    setenv("KIT_MONO_LIB", OLDER_MONO, 1);
    return "a test";
}
