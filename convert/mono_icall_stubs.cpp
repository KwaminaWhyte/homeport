// Weak defaults for a 64-bit program without Unity's generated internal calls. They are in their own file so the compiler
// does not bind bridge64_mono.cpp's calls to them; a Unity game's generated strong definitions win in the link.
#include <stdint.h>
#if defined(__APPLE__)
#define KIT_WEAK_DEFAULT __attribute__((weak))
#else
#define KIT_WEAK_DEFAULT
#endif
extern "C" {
KIT_WEAK_DEFAULT int kit_mono_icall_lookup(const char *) { return -1; }
KIT_WEAK_DEFAULT const char *kit_mono_icall_name(int) { return nullptr; }
KIT_WEAK_DEFAULT void *kit_mono_icall_stub(int) { return nullptr; }
KIT_WEAK_DEFAULT uint64_t kit_mono_icall_guests[1] = {0};
}
