/* Vulkan when a program does not link the kit's part for it. The real functions in kit/src/vulkan win when kit_use_vulkan is used. */
#include "../vulkan/kit_vulkan.h"

#include <stddef.h>

#define WEAK __attribute__((weak))

WEAK void *kit_vulkan_function(const char *name) { return (void)name, NULL; }
WEAK bool kit_vulkan_has(void *instance, void *device, const char *name) { return (void)instance, (void)device, (void)name, false; }
