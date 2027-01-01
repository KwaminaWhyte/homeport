// Vulkan for programs written for Windows. The drawing is MoltenVK's; this file puts the kit's windows where such a program expects
// VK_KHR_win32_surface, and gives swap chains the size of the window as Windows' drivers do.
#include "vulkan_private.h"

#include <dlfcn.h>

#include <algorithm>
#include <cstring>
#include <string_view>

namespace kit_vulkan {

// Never destroyed: a program's threads may go on drawing while it ends.
std::mutex &lock = *new std::mutex;
std::unordered_map<VkSurfaceKHR, Surface> &surfaces = *new std::unordered_map<VkSurfaceKHR, Surface>;
std::unordered_map<VkSwapchainKHR, Chain> &chains = *new std::unordered_map<VkSwapchainKHR, Chain>;
std::unordered_map<VkQueue, Queue> &queues = *new std::unordered_map<VkQueue, Queue>;
static std::unordered_map<VkDevice, VkPhysicalDevice> &devices = *new std::unordered_map<VkDevice, VkPhysicalDevice>;

const kit_d3d9_host *host()
{
    static const kit_d3d9_host *const prepared = kit_d3d11_prepare();
    return prepared;
}

template <class Key, class T> static T found(std::unordered_map<Key, T> &all, Key key)
{
    std::lock_guard<std::mutex> hold(lock);
    auto at = all.find(key);
    return at == all.end() ? T() : at->second;
}

static VkExtent2D window_size(void *window, VkExtent2D otherwise)
{
    uint32_t width = 0, height = 0;
    return host()->window_size(window, &width, &height) ? VkExtent2D{width, height} : otherwise;
}

// The names of extensions as this Mac has them and as a program for Windows knows them.
static VKAPI_ATTR VkResult VKAPI_CALL enumerate_extensions(const char *layer, uint32_t *count, VkExtensionProperties *out)
{
    if (layer) return vkEnumerateInstanceExtensionProperties(layer, count, out);
    uint32_t there = 0;
    vkEnumerateInstanceExtensionProperties(nullptr, &there, nullptr);
    std::vector<VkExtensionProperties> all(there);
    if (VkResult result = vkEnumerateInstanceExtensionProperties(nullptr, &there, all.data()); result < 0) return result;
    all.erase(std::remove_if(all.begin(), all.end(), [](VkExtensionProperties &one) {
        const std::string_view name = one.extensionName;
        if (name == VK_EXT_METAL_SURFACE_EXTENSION_NAME) one = {VK_KHR_WIN32_SURFACE_EXTENSION_NAME, VK_KHR_WIN32_SURFACE_SPEC_VERSION};
        return name.substr(0, 7) == "VK_MVK_";
    }), all.end());
    if (!out) return *count = static_cast<uint32_t>(all.size()), VK_SUCCESS;
    const uint32_t fits = std::min(*count, static_cast<uint32_t>(all.size()));
    std::copy_n(all.begin(), fits, out);
    *count = fits;
    return fits < all.size() ? VK_INCOMPLETE : VK_SUCCESS;
}

static VKAPI_ATTR VkResult VKAPI_CALL create_instance(const VkInstanceCreateInfo *info, const VkAllocationCallbacks *, VkInstance *out)
{
    VkInstanceCreateInfo changed = *info;
    std::vector<const char *> names;
    for (uint32_t i = 0; i < info->enabledExtensionCount; ++i) {
        if (std::strcmp(info->ppEnabledExtensionNames[i], VK_KHR_WIN32_SURFACE_EXTENSION_NAME)) names.push_back(info->ppEnabledExtensionNames[i]);
        else names.push_back(VK_EXT_METAL_SURFACE_EXTENSION_NAME), names.push_back(VK_EXT_HEADLESS_SURFACE_EXTENSION_NAME); // the second for a run without a screen
    }
    changed.enabledExtensionCount = static_cast<uint32_t>(names.size()), changed.ppEnabledExtensionNames = names.data();
    return vkCreateInstance(&changed, nullptr, out);
}

static VKAPI_ATTR VkResult VKAPI_CALL create_surface(VkInstance instance, const VkWin32SurfaceCreateInfoKHR *info, const VkAllocationCallbacks *, VkSurfaceKHR *out)
{
    void *window = reinterpret_cast<void *>(info->hwnd);
    if (!host()->is_window(window)) return VK_ERROR_INITIALIZATION_FAILED;
    void *layer = host()->metal_layer(window); // null when there is no screen
    VkResult result;
    if (layer) {
        VkMetalSurfaceCreateInfoEXT metal = {VK_STRUCTURE_TYPE_METAL_SURFACE_CREATE_INFO_EXT};
        metal.pLayer = static_cast<const CAMetalLayer *>(layer);
        result = vkCreateMetalSurfaceEXT(instance, &metal, nullptr, out);
    } else {
        VkHeadlessSurfaceCreateInfoEXT none = {VK_STRUCTURE_TYPE_HEADLESS_SURFACE_CREATE_INFO_EXT};
        result = vkCreateHeadlessSurfaceEXT(instance, &none, nullptr, out);
    }
    if (result) return result;
    std::lock_guard<std::mutex> hold(lock);
    surfaces[*out] = {window, !layer};
    return VK_SUCCESS;
}
static VKAPI_ATTR void VKAPI_CALL destroy_surface(VkInstance instance, VkSurfaceKHR surface, const VkAllocationCallbacks *)
{
    {
        std::lock_guard<std::mutex> hold(lock);
        surfaces.erase(surface);
    }
    vkDestroySurfaceKHR(instance, surface, nullptr);
}
static VKAPI_ATTR VkBool32 VKAPI_CALL presentation_support(VkPhysicalDevice, uint32_t) { return VK_TRUE; } // every Metal queue can present

// On Windows a swap chain has the size of its window, no other.
static void as_the_window(VkSurfaceKHR surface, VkSurfaceCapabilitiesKHR &can)
{
    const Surface known = found(surfaces, surface);
    if (!known.window) return;
    can.currentExtent = window_size(known.window, can.currentExtent);
    can.minImageExtent = can.maxImageExtent = can.currentExtent;
}
static VKAPI_ATTR VkResult VKAPI_CALL surface_capabilities(VkPhysicalDevice physical, VkSurfaceKHR surface, VkSurfaceCapabilitiesKHR *out)
{
    const VkResult result = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical, surface, out);
    if (!result) as_the_window(surface, *out);
    return result;
}
static VKAPI_ATTR VkResult VKAPI_CALL surface_capabilities2(VkPhysicalDevice physical, const VkPhysicalDeviceSurfaceInfo2KHR *info, VkSurfaceCapabilities2KHR *out)
{
    const VkResult result = vkGetPhysicalDeviceSurfaceCapabilities2KHR(physical, info, out);
    if (!result) as_the_window(info->surface, out->surfaceCapabilities);
    return result;
}

static bool has(const void *next, VkStructureType type)
{
    for (auto *one = static_cast<const VkBaseInStructure *>(next); one; one = one->pNext) if (one->sType == type) return true;
    return false;
}
static VKAPI_ATTR VkResult VKAPI_CALL create_swapchain(VkDevice device, const VkSwapchainCreateInfoKHR *info, const VkAllocationCallbacks *, VkSwapchainKHR *out)
{
    const Surface surface = found(surfaces, info->surface);
    VkSwapchainCreateInfoKHR changed = *info;
    if (surface.hidden) changed.imageUsage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT; // for pictures of a run that nobody sees
    // The window can have more pixels than the program knows of, and other proportions when it fills the screen.
    VkSwapchainPresentScalingCreateInfoEXT scaling = {VK_STRUCTURE_TYPE_SWAPCHAIN_PRESENT_SCALING_CREATE_INFO_EXT};
    scaling.pNext = info->pNext, scaling.scalingBehavior = VK_PRESENT_SCALING_ASPECT_RATIO_STRETCH_BIT_EXT;
    scaling.presentGravityX = scaling.presentGravityY = VK_PRESENT_GRAVITY_CENTERED_BIT_EXT;
    if (!surface.hidden && !has(info->pNext, scaling.sType)) changed.pNext = &scaling;
    const VkResult result = vkCreateSwapchainKHR(device, &changed, nullptr, out);
    if (result) return result;
    Chain made = {device, surface, info->imageFormat, info->imageExtent, window_size(surface.window, info->imageExtent), {}};
    uint32_t count = 0;
    vkGetSwapchainImagesKHR(device, *out, &count, nullptr);
    made.images.resize(count);
    vkGetSwapchainImagesKHR(device, *out, &count, made.images.data());
    std::lock_guard<std::mutex> hold(lock);
    chains[*out] = std::move(made);
    return VK_SUCCESS;
}
static VKAPI_ATTR void VKAPI_CALL destroy_swapchain(VkDevice device, VkSwapchainKHR chain, const VkAllocationCallbacks *)
{
    {
        std::lock_guard<std::mutex> hold(lock);
        chains.erase(chain);
    }
    vkDestroySwapchainKHR(device, chain, nullptr);
}

// MoltenVK calls a chain suboptimal when it is smaller than the window's pixels, which is usual here, and never when it is the program
// that does not know the window's new size yet. A chain that was made with another size than the window had is the program's wish:
// it is stretched, as with Direct3D, and is not called old before the window changes.
static VkResult as_on_windows(VkSwapchainKHR chain, VkResult result)
{
    if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR) return result;
    const Chain known = found(chains, chain);
    if (!known.surface.window) return result;
    const VkExtent2D now = window_size(known.surface.window, known.window);
    return now.width == known.window.width && now.height == known.window.height ? VK_SUCCESS : VK_ERROR_OUT_OF_DATE_KHR;
}
static VKAPI_ATTR VkResult VKAPI_CALL acquire(VkDevice device, VkSwapchainKHR chain, uint64_t timeout, VkSemaphore semaphore, VkFence fence, uint32_t *index)
{
    // Asked first: a picture that was taken has to be shown.
    if (const VkResult late = as_on_windows(chain, VK_SUCCESS)) return late;
    const VkResult result = vkAcquireNextImageKHR(device, chain, timeout, semaphore, fence, index);
    return result == VK_SUBOPTIMAL_KHR ? VK_SUCCESS : result;
}
static VKAPI_ATTR VkResult VKAPI_CALL acquire2(VkDevice device, const VkAcquireNextImageInfoKHR *info, uint32_t *index)
{
    return acquire(device, info->swapchain, info->timeout, info->semaphore, info->fence, index);
}

static VKAPI_ATTR VkResult VKAPI_CALL present(VkQueue queue, const VkPresentInfoKHR *info)
{
    VkPresentInfoKHR changed = *info;
    for (uint32_t i = 0; i < info->swapchainCount; ++i) {
        const Chain chain = found(chains, info->pSwapchains[i]);
        // The kit holds the program back in there, so it is asked for each picture.
        if (!chain.surface.window || !host()->picture_wanted(chain.surface.window)) continue;
        if (take_picture(queue, chain, info->pImageIndices[i], changed.waitSemaphoreCount, changed.pWaitSemaphores)) changed.waitSemaphoreCount = 0;
    }
    VkResult whole = vkQueuePresentKHR(queue, &changed);
    if (whole == VK_SUBOPTIMAL_KHR) whole = VK_SUCCESS;
    for (uint32_t i = 0; i < info->swapchainCount; ++i) {
        const VkResult one = as_on_windows(info->pSwapchains[i], info->pResults ? info->pResults[i] : whole);
        if (info->pResults) info->pResults[i] = one;
        if (one < 0 && whole >= 0) whole = one;
    }
    return whole;
}

static bool strict_buffers(VkPhysicalDevice physical)
{
    VkPhysicalDeviceRobustness2FeaturesEXT strict = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ROBUSTNESS_2_FEATURES_EXT};
    VkPhysicalDeviceFeatures2 features = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &strict};
    vkGetPhysicalDeviceFeatures2(physical, &features);
    return strict.robustBufferAccess2;
}
static VKAPI_ATTR VkResult VKAPI_CALL create_device(VkPhysicalDevice physical, const VkDeviceCreateInfo *info, const VkAllocationCallbacks *, VkDevice *out)
{
    // Drivers for Windows that have VK_EXT_robustness2 have all of it, and there are programs that turn it on without having asked
    // (wgpu 0.16). MoltenVK lacks the part about buffers: reads behind their end stay harmless, but need not give zero.
    VkPhysicalDeviceRobustness2FeaturesEXT *strict = nullptr;
    for (auto *one = static_cast<const VkBaseInStructure *>(info->pNext); one; one = one->pNext)
        if (one->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ROBUSTNESS_2_FEATURES_EXT) strict = reinterpret_cast<VkPhysicalDeviceRobustness2FeaturesEXT *>(const_cast<VkBaseInStructure *>(one));
    const bool softened = strict && strict->robustBufferAccess2 && !strict_buffers(physical);
    if (softened) strict->robustBufferAccess2 = VK_FALSE;
    const VkResult result = vkCreateDevice(physical, info, nullptr, out);
    if (softened) strict->robustBufferAccess2 = VK_TRUE;
    std::lock_guard<std::mutex> hold(lock);
    if (!result) devices[*out] = physical;
    return result;
}
static void remember(VkQueue queue, VkDevice device, uint32_t family)
{
    std::lock_guard<std::mutex> hold(lock);
    queues[queue] = {device, family, devices[device]};
}
static VKAPI_ATTR void VKAPI_CALL get_queue(VkDevice device, uint32_t family, uint32_t index, VkQueue *out)
{
    vkGetDeviceQueue(device, family, index, out);
    if (*out) remember(*out, device, family);
}
static VKAPI_ATTR void VKAPI_CALL get_queue2(VkDevice device, const VkDeviceQueueInfo2 *info, VkQueue *out)
{
    vkGetDeviceQueue2(device, info, out);
    if (*out) remember(*out, device, info->queueFamilyIndex);
}

static const struct { const char *name; void *function; } own[] = {
#define OWN(name, function) {#name, reinterpret_cast<void *>(static_cast<PFN_##name>(function))}
    OWN(vkEnumerateInstanceExtensionProperties, enumerate_extensions), OWN(vkCreateInstance, create_instance), OWN(vkCreateDevice, create_device),
    OWN(vkCreateWin32SurfaceKHR, create_surface), OWN(vkGetPhysicalDeviceWin32PresentationSupportKHR, presentation_support),
    OWN(vkDestroySurfaceKHR, destroy_surface), OWN(vkGetPhysicalDeviceSurfaceCapabilitiesKHR, surface_capabilities),
    OWN(vkGetPhysicalDeviceSurfaceCapabilities2KHR, surface_capabilities2), OWN(vkCreateSwapchainKHR, create_swapchain),
    OWN(vkDestroySwapchainKHR, destroy_swapchain), OWN(vkAcquireNextImageKHR, acquire), OWN(vkAcquireNextImage2KHR, acquire2),
    OWN(vkQueuePresentKHR, present), OWN(vkGetDeviceQueue, get_queue), OWN(vkGetDeviceQueue2, get_queue2),
#undef OWN
};

} // namespace kit_vulkan

using namespace kit_vulkan;

void *kit_vulkan_function(const char *name)
{
    host(); // first: MoltenVK reads its settings once
    for (const auto &one : own) if (!std::strcmp(name, one.name)) return one.function;
    if (std::strncmp(name, "vk", 2)) return nullptr;
    // MoltenVK's own functions find their device by the object they get, so one address does for all.
    static void *const library = [] {
        Dl_info info = {};
        return dladdr(reinterpret_cast<void *>(&vkCreateInstance), &info) ? dlopen(info.dli_fname, RTLD_LAZY | RTLD_NOLOAD) : nullptr;
    }();
    return library ? dlsym(library, name) : nullptr;
}

bool kit_vulkan_has(void *instance, void *device, const char *name)
{
    const char *there = name;
    if (!std::strcmp(name, "vkCreateWin32SurfaceKHR") || !std::strcmp(name, "vkGetPhysicalDeviceWin32PresentationSupportKHR")) there = "vkCreateMetalSurfaceEXT";
    if (device) return vkGetDeviceProcAddr(static_cast<VkDevice>(device), there);
    return vkGetInstanceProcAddr(static_cast<VkInstance>(instance), there);
}
