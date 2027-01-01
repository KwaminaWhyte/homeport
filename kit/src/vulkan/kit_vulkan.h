/* Vulkan for programs written for Windows: MoltenVK, with the kit's windows in place of Windows' own. Only plain types here, so that a
 * caller does not need Khronos' headers. */
#ifndef KIT_VULKAN_H
#define KIT_VULKAN_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* A Vulkan function by its name, to be called with its real type, or NULL when there is none. It works for every instance and device. */
void *kit_vulkan_function(const char *name);

/* What vkGetInstanceProcAddr and vkGetDeviceProcAddr answer: whether this instance (or none) or device has the function. */
bool kit_vulkan_has(void *instance, void *device, const char *name);

#ifdef __cplusplus
}
#endif
#endif
