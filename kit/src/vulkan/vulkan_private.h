#ifndef KIT_VULKAN_PRIVATE_H
#define KIT_VULKAN_PRIVATE_H

#define VK_USE_PLATFORM_METAL_EXT
#include <vulkan/vulkan.h>
#include <windows.h>
#include <vulkan/vulkan_win32.h>

#include "kit_vulkan.h"
#include "../d3d11/kit_d3d11_host.h"
#include "../d3d9/kit_d3d9_host.h"

#include <mutex>
#include <unordered_map>
#include <vector>

namespace kit_vulkan {

struct Surface { void *window = nullptr; bool hidden = false; }; // hidden: no screen
struct Chain { VkDevice device = VK_NULL_HANDLE; Surface surface; VkFormat format = VK_FORMAT_UNDEFINED; VkExtent2D size = {}, window = {}; std::vector<VkImage> images; };
struct Queue { VkDevice device = VK_NULL_HANDLE; uint32_t family = 0; VkPhysicalDevice physical = VK_NULL_HANDLE; };

extern std::mutex &lock; // for these
extern std::unordered_map<VkSurfaceKHR, Surface> &surfaces;
extern std::unordered_map<VkSwapchainKHR, Chain> &chains;
extern std::unordered_map<VkQueue, Queue> &queues;

const kit_d3d9_host *host();
// vulkan_picture.cpp: gives the kit what is about to be shown. True when it has waited for the semaphores.
bool take_picture(VkQueue queue, const Chain &chain, uint32_t index, uint32_t wait_count, const VkSemaphore *waits);

} // namespace kit_vulkan

#endif
