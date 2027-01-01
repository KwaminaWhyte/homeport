// The picture that a Vulkan program is about to show, for --shot and its like.
#include "vulkan_private.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace kit_vulkan {

static uint32_t byte_of(float value) { return static_cast<uint32_t>(std::lround(std::clamp(value, 0.f, 1.f) * 255)); }
static float half(uint16_t bits)
{
    const int exponent = bits >> 10 & 31;
    const float value = exponent ? std::ldexp(static_cast<float>((bits & 1023) | 1024), exponent - 25) : std::ldexp(static_cast<float>(bits & 1023), -24);
    return bits & 0x8000 ? -value : value;
}
static bool readable(VkFormat format)
{
    switch (format) {
    case VK_FORMAT_B8G8R8A8_UNORM: case VK_FORMAT_B8G8R8A8_SRGB: case VK_FORMAT_R8G8B8A8_UNORM: case VK_FORMAT_R8G8B8A8_SRGB:
    case VK_FORMAT_A2B10G10R10_UNORM_PACK32: case VK_FORMAT_A2R10G10B10_UNORM_PACK32: case VK_FORMAT_R16G16B16A16_SFLOAT: return true;
    default: return false;
    }
}
static uint32_t pixel(VkFormat format, const uint8_t *from)
{
    uint32_t p;
    std::memcpy(&p, from, sizeof p);
    switch (format) {
    case VK_FORMAT_R8G8B8A8_UNORM: case VK_FORMAT_R8G8B8A8_SRGB: return (p & 0xff) << 16 | (p & 0xff00) | (p >> 16 & 0xff);
    case VK_FORMAT_A2B10G10R10_UNORM_PACK32: return (p >> 2 & 0xff) << 16 | (p >> 12 & 0xff) << 8 | (p >> 22 & 0xff);
    case VK_FORMAT_A2R10G10B10_UNORM_PACK32: return (p >> 22 & 0xff) << 16 | (p >> 12 & 0xff) << 8 | (p >> 2 & 0xff);
    case VK_FORMAT_R16G16B16A16_SFLOAT: {
        uint16_t c[3];
        std::memcpy(c, from, sizeof c);
        return byte_of(half(c[0])) << 16 | byte_of(half(c[1])) << 8 | byte_of(half(c[2]));
    }
    default: return p & 0xffffff;
    }
}

bool take_picture(VkQueue queue, const Chain &chain, uint32_t index, uint32_t wait_count, const VkSemaphore *waits)
{
    auto none = [&] { return host()->picture(chain.surface.window, nullptr, 0, chain.size.width, chain.size.height), false; };
    Queue its;
    {
        std::lock_guard<std::mutex> hold(lock);
        its = queues[queue];
    }
    if (!chain.surface.hidden || !its.physical || index >= chain.images.size() || !readable(chain.format)) return none();
    const VkDevice device = its.device;
    const uint32_t bytes = chain.format == VK_FORMAT_R16G16B16A16_SFLOAT ? 8 : 4, count = chain.size.width * chain.size.height;
    VkBuffer buffer = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    VkCommandPool pool = VK_NULL_HANDLE;
    void *mapped = nullptr;
    VkBufferCreateInfo buffer_info = {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    buffer_info.size = static_cast<VkDeviceSize>(count) * bytes, buffer_info.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    VkCommandPoolCreateInfo pool_info = {VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    pool_info.queueFamilyIndex = its.family;
    bool good = !vkCreateBuffer(device, &buffer_info, nullptr, &buffer) && !vkCreateCommandPool(device, &pool_info, nullptr, &pool);
    if (good) {
        VkMemoryRequirements needs;
        vkGetBufferMemoryRequirements(device, buffer, &needs);
        VkMemoryAllocateInfo info = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        info.allocationSize = needs.size;
        VkPhysicalDeviceMemoryProperties kinds;
        vkGetPhysicalDeviceMemoryProperties(its.physical, &kinds);
        const VkMemoryPropertyFlags wanted = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        uint32_t &kind = info.memoryTypeIndex;
        while (kind < kinds.memoryTypeCount && !(needs.memoryTypeBits >> kind & 1 && (kinds.memoryTypes[kind].propertyFlags & wanted) == wanted)) ++kind;
        good = kind < kinds.memoryTypeCount && !vkAllocateMemory(device, &info, nullptr, &memory) && !vkMapMemory(device, memory, 0, VK_WHOLE_SIZE, 0, &mapped)
            && !vkBindBufferMemory(device, buffer, memory, 0);
    }
    bool waited = false;
    if (good) {
        VkCommandBuffer commands = VK_NULL_HANDLE;
        VkCommandBufferAllocateInfo info = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        info.commandPool = pool, info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, info.commandBufferCount = 1;
        vkAllocateCommandBuffers(device, &info, &commands);
        VkCommandBufferBeginInfo begin = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        vkBeginCommandBuffer(commands, &begin);
        VkImageMemoryBarrier barrier = {VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
        barrier.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT, barrier.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        barrier.oldLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.image = chain.images[index], barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);
        VkBufferImageCopy region = {};
        region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, region.imageExtent = {chain.size.width, chain.size.height, 1};
        vkCmdCopyImageToBuffer(commands, barrier.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, buffer, 1, &region);
        std::swap(barrier.oldLayout, barrier.newLayout);
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);
        vkEndCommandBuffer(commands);
        const std::vector<VkPipelineStageFlags> stages(wait_count, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT);
        VkSubmitInfo submit = {VK_STRUCTURE_TYPE_SUBMIT_INFO};
        submit.waitSemaphoreCount = wait_count, submit.pWaitSemaphores = waits, submit.pWaitDstStageMask = stages.data();
        submit.commandBufferCount = 1, submit.pCommandBuffers = &commands;
        waited = !vkQueueSubmit(queue, 1, &submit, VK_NULL_HANDLE);
        good = waited && !vkQueueWaitIdle(queue);
    }
    if (good) {
        std::vector<uint32_t> pixels(count);
        for (uint32_t i = 0; i < count; ++i) pixels[i] = pixel(chain.format, static_cast<const uint8_t *>(mapped) + static_cast<size_t>(i) * bytes);
        host()->picture(chain.surface.window, pixels.data(), static_cast<int32_t>(chain.size.width * 4), chain.size.width, chain.size.height);
    } else none();
    vkDestroyCommandPool(device, pool, nullptr);
    vkDestroyBuffer(device, buffer, nullptr);
    vkFreeMemory(device, memory, nullptr);
    return waited;
}

} // namespace kit_vulkan
