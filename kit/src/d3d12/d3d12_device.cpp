// The device: its Vulkan objects, memory, the addresses and handles it gives out, and what waits for the GPU.
#include "d3d12_kept.h"
#include "d3d12_objects.h"
#include "d3d12_queue.h"

#include <algorithm>
#include <cstdlib>
#include <unistd.h>

namespace kit12 {

// Never destroyed: the kit's threads may still come here while the program exits.
static std::mutex &only_mutex = *new std::mutex;
static Device *only; // Windows gives the same device to everyone who asks for one on the same adapter

HRESULT Device::create(IUnknown *adapter, Device **out)
{
    std::lock_guard<std::mutex> lock(only_mutex);
    *out = nullptr;
    if (only) {
        only->AddRef();
        *out = only;
        return S_OK;
    }
    Device *device = new Device;
    HRESULT hr = device->open(adapter);
    if (FAILED(hr)) {
        delete device;
        return hr;
    }
    *out = only = device;
    return S_OK;
}

ULONG Device::Release()
{
    ULONG left;
    {
        std::lock_guard<std::mutex> lock(only_mutex);
        left = --references;
        if (!left && only == this) only = nullptr;
    }
    if (!left) delete this;
    return left;
}

static bool has_extension(VkPhysicalDevice physical, const char *name)
{
    uint32_t count = 0;
    vkEnumerateDeviceExtensionProperties(physical, nullptr, &count, nullptr);
    std::vector<VkExtensionProperties> all(count);
    vkEnumerateDeviceExtensionProperties(physical, nullptr, &count, all.data());
    return std::any_of(all.begin(), all.end(), [&](const VkExtensionProperties &e) { return !strcmp(e.extensionName, name); });
}

HRESULT Device::open(IUnknown *from)
{
    setenv("MVK_CONFIG_LOG_LEVEL", "1", 0);
    VkApplicationInfo application = {VK_STRUCTURE_TYPE_APPLICATION_INFO};
    application.apiVersion = VK_API_VERSION_1_3;
    const char *instance_extensions[] = {VK_KHR_SURFACE_EXTENSION_NAME, VK_EXT_METAL_SURFACE_EXTENSION_NAME};
    VkInstanceCreateInfo instance_info = {VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    instance_info.pApplicationInfo = &application;
    instance_info.enabledExtensionCount = 2, instance_info.ppEnabledExtensionNames = instance_extensions;
    VkResult result = vkCreateInstance(&instance_info, nullptr, &instance);
    if (result) return failed(result, "vkCreateInstance");
    uint32_t count = 1;
    result = vkEnumeratePhysicalDevices(instance, &count, &physical);
    if (result < 0 || !count) return failed(result, "vkEnumeratePhysicalDevices");

    VkPhysicalDeviceVertexAttributeDivisorFeaturesEXT divisor = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VERTEX_ATTRIBUTE_DIVISOR_FEATURES_EXT};
    VkPhysicalDeviceVulkan13Features v13 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, &divisor};
    VkPhysicalDeviceVulkan12Features v12 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, &v13};
    VkPhysicalDeviceVulkan11Features v11 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES, &v12};
    VkPhysicalDeviceFeatures2 features = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &v11};
    vkGetPhysicalDeviceFeatures2(physical, &features);
    if (!v13.dynamicRendering || !v13.synchronization2 || !v13.maintenance4 || !v12.timelineSemaphore) {
        report("this Mac's MoltenVK lacks a feature that Direct3D 12 needs");
        return DXGI_ERROR_UNSUPPORTED;
    }
    // What is there is turned on, but for what costs time and has no use here.
    v12.bufferDeviceAddressCaptureReplay = v12.bufferDeviceAddressMultiDevice = VK_FALSE;

    std::vector<const char *> extensions = {VK_KHR_SWAPCHAIN_EXTENSION_NAME, VK_EXT_VERTEX_ATTRIBUTE_DIVISOR_EXTENSION_NAME};
    bool host_memory = has_extension(physical, VK_EXT_EXTERNAL_MEMORY_HOST_EXTENSION_NAME);
    if (host_memory) extensions.push_back(VK_EXT_EXTERNAL_MEMORY_HOST_EXTENSION_NAME);
    const bool calibrated = has_extension(physical, VK_EXT_CALIBRATED_TIMESTAMPS_EXTENSION_NAME);
    if (calibrated) extensions.push_back(VK_EXT_CALIBRATED_TIMESTAMPS_EXTENSION_NAME);
    if (has_extension(physical, "VK_KHR_portability_subset")) extensions.push_back("VK_KHR_portability_subset");
    float priority = 1;
    VkDeviceQueueCreateInfo queue_info = {VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    queue_info.queueFamilyIndex = family, queue_info.queueCount = 1, queue_info.pQueuePriorities = &priority;
    VkDeviceCreateInfo device_info = {VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, &features};
    device_info.queueCreateInfoCount = 1, device_info.pQueueCreateInfos = &queue_info;
    device_info.enabledExtensionCount = (uint32_t)extensions.size(), device_info.ppEnabledExtensionNames = extensions.data();
    result = vkCreateDevice(physical, &device_info, nullptr, &vulkan);
    if (result) return failed(result, "vkCreateDevice");
    vkGetDeviceQueue(vulkan, family, 0, &vulkan_queue);
    VkPhysicalDeviceProperties properties;
    vkGetPhysicalDeviceProperties(physical, &properties);
    limits = properties.limits;
    vkGetPhysicalDeviceMemoryProperties(physical, &memory);
    if (host_memory)
        host_pointer_properties = reinterpret_cast<PFN_vkGetMemoryHostPointerPropertiesEXT>(vkGetDeviceProcAddr(vulkan, "vkGetMemoryHostPointerPropertiesEXT"));
    if (calibrated) calibrated_timestamps = reinterpret_cast<PFN_vkGetCalibratedTimestampsEXT>(vkGetDeviceProcAddr(vulkan, "vkGetCalibratedTimestampsEXT"));
    VkPipelineCacheCreateInfo cache_info = {VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO};
    kept.reset(new Kept);
    std::vector<uint8_t> before = kept->read(properties);
    cache_info.initialDataSize = before.size(), cache_info.pInitialData = before.data();
    if (!before.empty() && vkCreatePipelineCache(vulkan, &cache_info, nullptr, &pipeline_cache)) kept->drop("MoltenVK does not take them"), pipeline_cache = VK_NULL_HANDLE;
    cache_info.initialDataSize = 0, cache_info.pInitialData = nullptr;
    if (!pipeline_cache) vkCreatePipelineCache(vulkan, &cache_info, nullptr, &pipeline_cache);
    kept->watch(vulkan, pipeline_cache);

    // The adapter that DXGI knows this GPU by.
    if (from) {
        from->AddRef();
        adapter = from;
    } else {
        IDXGIFactory *factory = nullptr;
        IDXGIAdapter *first = nullptr;
        if (SUCCEEDED(CreateDXGIFactory(IID_PPV_ARGS(&factory)))) {
            factory->EnumAdapters(0, &first);
            factory->Release();
        }
        adapter = first;
    }
    IDXGIAdapter *described = nullptr;
    DXGI_ADAPTER_DESC desc = {};
    if (!adapter || FAILED(adapter->QueryInterface(IID_PPV_ARGS(&described)))) return invalid("the adapter is not one of DXGI's");
    if (SUCCEEDED(described->GetDesc(&desc))) luid = desc.AdapterLuid;
    described->Release();

    chunks.reset(new std::atomic<DescriptorHeap *>[(size_t)(0x100000000ull / DESCRIPTOR_STEP / DESCRIPTORS_PER_CHUNK)]());
    return make_nothing();
}

Device::~Device()
{
    if (vulkan) {
        vkDeviceWaitIdle(vulkan);
        collect(true);
        for (auto &sent : first_sent) {
            vkDestroyFence(vulkan, sent.fence, nullptr);
            submissions.push_back(sent.submission);
        }
        for (Submission *submission : submissions) {
            submission->destroy(vulkan);
            delete submission;
        }
        for (auto &made : samplers.made) vkDestroySampler(vulkan, made.second, nullptr);
        for (auto &picture : nothing.pictures) {
            vkDestroyImageView(vulkan, picture.second.view, nullptr);
            vkDestroyImage(vulkan, picture.second.image, nullptr);
            vkFreeMemory(vulkan, picture.second.memory, nullptr);
        }
        vkDestroyBufferView(vulkan, nothing.texels, nullptr);
        vkDestroyBuffer(vulkan, nothing.buffer, nullptr);
        vkFreeMemory(vulkan, nothing.buffer_memory, nullptr);
        helpers_made.reset();
        kept.reset();
        vkDestroyPipelineCache(vulkan, pipeline_cache, nullptr);
        vkDestroyDevice(vulkan, nullptr);
    }
    if (instance) vkDestroyInstance(instance, nullptr);
    if (adapter) adapter->Release();
}

HRESULT Device::adapter_interface(REFIID iid, void **out) { return adapter->QueryInterface(iid, out); }

// -- Memory -------------------------------------------------------------------

static std::mutex &mapped_mutex = *new std::mutex; // never destroyed, and neither is what is lent
static void *(*take_mapped)(size_t);
static void (*give_mapped)(void *, size_t);
static auto &lent = *new std::map<std::pair<Device *, VkDeviceMemory>, std::pair<void *, size_t>>;

VkResult Device::give_memory(VkBuffer buffer, VkImage image, bool shared, VkDeviceMemory *out, void **mapped, bool for_program)
{
    VkMemoryRequirements needs;
    if (buffer) vkGetBufferMemoryRequirements(vulkan, buffer, &needs);
    else vkGetImageMemoryRequirements(vulkan, image, &needs);
    VkMemoryPropertyFlags wanted = shared ? VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT : VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    auto type_with = [&](uint32_t allowed) {
        for (uint32_t i = 0; i < memory.memoryTypeCount; ++i)
            if ((allowed >> i & 1) && (memory.memoryTypes[i].propertyFlags & wanted) == wanted) return i;
        return UINT32_MAX;
    };
    VkMemoryDedicatedAllocateInfo dedicated = {VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO};
    dedicated.buffer = buffer, dedicated.image = image;
    VkMemoryAllocateInfo info = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, &dedicated};
    info.allocationSize = needs.size, info.memoryTypeIndex = type_with(needs.memoryTypeBits);
    if (info.memoryTypeIndex == UINT32_MAX) return VK_ERROR_OUT_OF_DEVICE_MEMORY;

    void *theirs = nullptr;
    size_t size = 0;
    VkImportMemoryHostPointerInfoEXT import = {VK_STRUCTURE_TYPE_IMPORT_MEMORY_HOST_POINTER_INFO_EXT};
    std::unique_lock<std::mutex> lock(mapped_mutex);
    if (shared && take_mapped && for_program) {
        size = (size_t)(needs.size + 0x3fff) & ~(size_t)0x3fff;
        theirs = host_pointer_properties ? take_mapped(size) : nullptr;
        if (!theirs) return VK_ERROR_OUT_OF_HOST_MEMORY;
        VkMemoryHostPointerPropertiesEXT host = {VK_STRUCTURE_TYPE_MEMORY_HOST_POINTER_PROPERTIES_EXT};
        VkResult result = host_pointer_properties(vulkan, VK_EXTERNAL_MEMORY_HANDLE_TYPE_HOST_ALLOCATION_BIT_EXT, theirs, &host);
        import.handleType = VK_EXTERNAL_MEMORY_HANDLE_TYPE_HOST_ALLOCATION_BIT_EXT, import.pHostPointer = theirs;
        info.pNext = &import; // no dedicated memory then: the pages are the program's
        info.allocationSize = size, info.memoryTypeIndex = type_with(needs.memoryTypeBits & host.memoryTypeBits);
        if (result || info.memoryTypeIndex == UINT32_MAX) return give_mapped(theirs, size), VK_ERROR_OUT_OF_HOST_MEMORY;
    }
    VkResult result = vkAllocateMemory(vulkan, &info, nullptr, out);
    if (result) {
        if (theirs) give_mapped(theirs, size);
        return result;
    }
    if (theirs) lent[{this, *out}] = {theirs, size};
    lock.unlock();
    result = buffer ? vkBindBufferMemory(vulkan, buffer, *out, 0) : vkBindImageMemory(vulkan, image, *out, 0);
    if (!result && mapped) {
        *mapped = theirs;
        if (shared && !theirs) result = vkMapMemory(vulkan, *out, 0, VK_WHOLE_SIZE, 0, mapped);
    }
    return result;
}

void free_memory(Device *device, VkDeviceMemory memory)
{
    vkFreeMemory(device->vulkan, memory, nullptr);
    std::lock_guard<std::mutex> lock(mapped_mutex);
    auto found = lent.find({device, memory});
    if (found == lent.end()) return;
    give_mapped(found->second.first, found->second.second);
    lent.erase(found);
}

UINT64 Device::take_address(Backing *backing, UINT64 size)
{
    std::lock_guard<std::mutex> lock(address_mutex);
    UINT64 address = next_address;
    next_address += (size + 0x1ffff) & ~0xffffull; // every buffer starts at 64 KB, with a hole behind it
    addresses[address] = {size, backing};
    return address;
}

void Device::give_address(UINT64 address)
{
    std::lock_guard<std::mutex> lock(address_mutex);
    addresses.erase(address);
}

Backing *Device::at_address(UINT64 address, UINT64 *offset)
{
    std::lock_guard<std::mutex> lock(address_mutex);
    auto after = addresses.upper_bound(address);
    if (after == addresses.begin()) return nullptr;
    --after;
    *offset = address - after->first;
    return *offset < after->second.first ? after->second.second : nullptr;
}

UINT64 Device::take_slots(DescriptorHeap *heap, UINT count)
{
    const size_t total = (size_t)(0x100000000ull / DESCRIPTOR_STEP / DESCRIPTORS_PER_CHUNK);
    size_t needed = ((size_t)count + DESCRIPTORS_PER_CHUNK - 1) / DESCRIPTORS_PER_CHUNK, run = 0;
    std::lock_guard<std::mutex> lock(slot_mutex);
    for (size_t chunk = 1; chunk < total; ++chunk) { // chunk 0 has the null handle
        run = chunks[chunk].load() ? 0 : run + 1;
        if (run < needed) continue;
        size_t first = chunk + 1 - needed;
        for (size_t i = first; i <= chunk; ++i) chunks[i] = heap;
        return (UINT64)first * DESCRIPTORS_PER_CHUNK * DESCRIPTOR_STEP;
    }
    return 0;
}

void Device::give_slots(UINT64 first, UINT count)
{
    size_t chunk = (size_t)(first / DESCRIPTOR_STEP / DESCRIPTORS_PER_CHUNK);
    std::lock_guard<std::mutex> lock(slot_mutex);
    for (size_t i = 0; i * DESCRIPTORS_PER_CHUNK < count; ++i) chunks[chunk + i] = nullptr;
}

Descriptor *Device::descriptor(UINT64 handle)
{
    if (handle >> 32) return nullptr;
    DescriptorHeap *heap = chunks[(size_t)(handle / DESCRIPTOR_STEP / DESCRIPTORS_PER_CHUNK)].load(std::memory_order_acquire);
    if (!heap || handle < heap->first) return nullptr;
    size_t index = (size_t)((handle - heap->first) / DESCRIPTOR_STEP);
    return index < heap->slots.size() ? &heap->slots[index] : nullptr;
}

VkSampler Device::sampler(const VkSamplerCreateInfo &info)
{
    std::vector<uint32_t> key(sizeof info / 4);
    memcpy(key.data(), &info, sizeof info);
    std::lock_guard<std::mutex> lock(samplers.mutex);
    VkSampler &made = samplers.made[key];
    if (!made) {
        VkResult result = vkCreateSampler(vulkan, &info, nullptr, &made);
        if (result) failed(result, "vkCreateSampler");
    }
    return made;
}

// -- What waits for the GPU ---------------------------------------------------

void Device::retire(std::function<void()> destroy)
{
    Retired item;
    item.after_first = first_given, item.destroy = std::move(destroy);
    {
        std::lock_guard<std::mutex> lock(queues_mutex);
        for (Queue *queue : queues) item.after.push_back({queue, queue->handed_in()});
    }
    {
        std::lock_guard<std::mutex> lock(retired_mutex);
        retired.push_back(std::move(item));
    }
    collect();
}

void Device::collect(bool all)
{
    std::vector<std::function<void()>> ready;
    UINT64 first_reached;
    {
        std::lock_guard<std::mutex> lock(first_mutex);
        first_reached = first_done();
    }
    {
        std::scoped_lock lock(queues_mutex, retired_mutex);
        auto waits = [&](const Retired &item) {
            if (all) return false;
            if (item.after_first > first_reached) return true;
            for (auto &after : item.after) // a queue that is gone has done its work
                if (std::find(queues.begin(), queues.end(), after.first) != queues.end() && after.first->done() < after.second) return true;
            return false;
        };
        auto split = std::stable_partition(retired.begin(), retired.end(), waits);
        for (auto item = split; item != retired.end(); ++item) ready.push_back(std::move(item->destroy));
        retired.erase(split, retired.end());
    }
    for (auto &destroy : ready) destroy();
}

void Device::before_next(void *about, std::function<void(VkCommandBuffer)> work)
{
    std::lock_guard<std::mutex> lock(first_mutex);
    first_work.push_back({about, std::move(work)});
}

void Device::forget(void *about)
{
    std::lock_guard<std::mutex> lock(first_mutex);
    auto for_it = [&](const auto &item) { return item.first == about; };
    first_work.erase(std::remove_if(first_work.begin(), first_work.end(), for_it), first_work.end());
}

// The number of the last first work the GPU has finished; first_mutex must be held.
UINT64 Device::first_done()
{
    while (!first_sent.empty() && (!first_sent.front().fence || vkGetFenceStatus(vulkan, first_sent.front().fence) != VK_NOT_READY)) {
        vkDestroyFence(vulkan, first_sent.front().fence, nullptr);
        give_submission(first_sent.front().submission);
        first_sent.pop_front();
    }
    return first_given - first_sent.size();
}

void Device::do_first_work()
{
    std::lock_guard<std::mutex> lock(first_mutex);
    if (first_work.empty()) return;
    first_done();
    Submission *submission = take_submission();
    VkCommandBufferBeginInfo begin = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(submission->commands, &begin);
    for (auto &item : first_work) item.second(submission->commands);
    first_work.clear();
    full_barrier(submission->commands);
    vkEndCommandBuffer(submission->commands);
    VkCommandBufferSubmitInfo buffer = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO};
    buffer.commandBuffer = submission->commands;
    VkSubmitInfo2 info = {VK_STRUCTURE_TYPE_SUBMIT_INFO_2};
    info.commandBufferInfoCount = 1, info.pCommandBufferInfos = &buffer;
    VkFenceCreateInfo fence_info = {VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkFence fence = VK_NULL_HANDLE;
    VkResult result = vkCreateFence(vulkan, &fence_info, nullptr, &fence);
    if (!result) {
        std::lock_guard<std::mutex> queue_lock(vulkan_queue_mutex);
        result = vkQueueSubmit2(vulkan_queue, 1, &info, fence);
    }
    if (result) {
        if (SUCCEEDED(removed.load())) removed = failed(result, "vkQueueSubmit2");
        if (fence) vkDestroyFence(vulkan, fence, nullptr);
        fence = VK_NULL_HANDLE;
    }
    ++first_given;
    first_sent.push_back({submission, fence});
}

void Submission::start_over(VkDevice vulkan)
{
    vkResetCommandPool(vulkan, pool, 0);
    for (size_t i = 0; i < pools_used; ++i) vkResetDescriptorPool(vulkan, descriptor_pools[i], 0);
    pools_used = 0;
    for (Step &step : steps) vkFreeCommandBuffers(vulkan, pool, 1, &step.commands);
    steps.clear();
    for (Queries &kind : queries) {
        for (uint32_t at = 0; at < kind.used; at += QUERIES_IN_POOL) vkResetQueryPool(vulkan, kind.pools[at / QUERIES_IN_POOL], 0, QUERIES_IN_POOL);
        kind.used = 0;
    }
    for (Block &block : scratch) block.used = 0;
}

void Submission::destroy(VkDevice vulkan)
{
    start_over(vulkan);
    for (VkDescriptorPool each : descriptor_pools) vkDestroyDescriptorPool(vulkan, each, nullptr);
    for (Queries &kind : queries)
        for (VkQueryPool each : kind.pools) vkDestroyQueryPool(vulkan, each, nullptr);
    for (Block &block : scratch) vkDestroyBuffer(vulkan, block.buffer, nullptr), vkFreeMemory(vulkan, block.memory, nullptr);
    vkDestroyCommandPool(vulkan, pool, nullptr);
}

void Submission::split(VkDevice vulkan, std::function<void()> then)
{
    vkEndCommandBuffer(commands);
    steps.push_back({commands, std::move(then)});
    VkCommandBufferAllocateInfo info = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    info.commandPool = pool, info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, info.commandBufferCount = 1;
    vkAllocateCommandBuffers(vulkan, &info, &commands);
    VkCommandBufferBeginInfo begin = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(commands, &begin);
    full_barrier(commands);
}

Submission *Device::take_submission()
{
    {
        std::lock_guard<std::mutex> lock(submission_mutex);
        if (!submissions.empty()) {
            Submission *submission = submissions.back();
            submissions.pop_back();
            submission->start_over(vulkan);
            return submission;
        }
    }
    Submission *submission = new Submission;
    VkCommandPoolCreateInfo pool_info = {VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    pool_info.queueFamilyIndex = family;
    vkCreateCommandPool(vulkan, &pool_info, nullptr, &submission->pool);
    VkCommandBufferAllocateInfo info = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    info.commandPool = submission->pool, info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, info.commandBufferCount = 1;
    vkAllocateCommandBuffers(vulkan, &info, &submission->commands);
    return submission;
}

void Device::give_submission(Submission *submission)
{
    std::lock_guard<std::mutex> lock(submission_mutex);
    submissions.push_back(submission);
}

VkDescriptorSet take_set(Device *device, Submission *submission, VkDescriptorSetLayout layout)
{
    for (;;) {
        if (submission->pools_used == 0 || submission->pools_used > submission->descriptor_pools.size()) {
            if (submission->pools_used == 0) submission->pools_used = 1;
            if (submission->pools_used > submission->descriptor_pools.size()) {
                static const VkDescriptorPoolSize sizes[] = {
                    {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 2048}, {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 2048}, {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 4096},
                    {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 512}, {VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER, 512},
                    {VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER, 512}, {VK_DESCRIPTOR_TYPE_SAMPLER, 2048}};
                VkDescriptorPoolCreateInfo info = {VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
                info.maxSets = 1024, info.poolSizeCount = sizeof sizes / sizeof *sizes, info.pPoolSizes = sizes;
                VkDescriptorPool pool = VK_NULL_HANDLE;
                VkResult result = vkCreateDescriptorPool(device->vulkan, &info, nullptr, &pool);
                if (result) return failed(result, "vkCreateDescriptorPool"), VK_NULL_HANDLE;
                submission->descriptor_pools.push_back(pool);
            }
        }
        VkDescriptorSetAllocateInfo info = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        info.descriptorPool = submission->descriptor_pools[submission->pools_used - 1];
        info.descriptorSetCount = 1, info.pSetLayouts = &layout;
        VkDescriptorSet set = VK_NULL_HANDLE;
        VkResult result = vkAllocateDescriptorSets(device->vulkan, &info, &set);
        if (!result) return set;
        if (result != VK_ERROR_OUT_OF_POOL_MEMORY && result != VK_ERROR_FRAGMENTED_POOL) return failed(result, "vkAllocateDescriptorSets"), VK_NULL_HANDLE;
        ++submission->pools_used;
        if (submission->pools_used > 4096) return report("a descriptor table is too large"), VK_NULL_HANDLE;
    }
}

void full_barrier(VkCommandBuffer commands)
{
    VkMemoryBarrier2 barrier = {VK_STRUCTURE_TYPE_MEMORY_BARRIER_2};
    barrier.srcStageMask = barrier.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT | VK_PIPELINE_STAGE_2_HOST_BIT;
    barrier.srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT;
    VkDependencyInfo info = {VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
    info.memoryBarrierCount = 1, info.pMemoryBarriers = &barrier;
    vkCmdPipelineBarrier2(commands, &info);
}

// -- Stand-ins for empty descriptors ------------------------------------------

HRESULT Device::make_nothing()
{
    VkBufferCreateInfo buffer_info = {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    buffer_info.size = EMPTY_BUFFER;
    buffer_info.usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_UNIFORM_TEXEL_BUFFER_BIT |
        VK_BUFFER_USAGE_STORAGE_TEXEL_BUFFER_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT |
        VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    VkResult result = vkCreateBuffer(vulkan, &buffer_info, nullptr, &nothing.buffer);
    if (!result) result = give_memory(nothing.buffer, VK_NULL_HANDLE, false, &nothing.buffer_memory, nullptr);
    if (result) return failed(result, "the empty buffer");
    VkBufferViewCreateInfo texel_info = {VK_STRUCTURE_TYPE_BUFFER_VIEW_CREATE_INFO};
    texel_info.buffer = nothing.buffer, texel_info.format = VK_FORMAT_R32_UINT, texel_info.range = 16;
    result = vkCreateBufferView(vulkan, &texel_info, nullptr, &nothing.texels);
    if (result) return failed(result, "the empty buffer view");
    before_next(nothing.buffer, [this](VkCommandBuffer commands) { vkCmdFillBuffer(commands, nothing.buffer, 0, VK_WHOLE_SIZE, 0), full_barrier(commands); });
    D3D12_SAMPLER_DESC sampler_desc = {};
    sampler_desc.AddressU = sampler_desc.AddressV = sampler_desc.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    nothing.sampler = sampler(sampler_info(sampler_desc));

    struct { VkImageViewType view; VkImageType image; bool multisampled; uint32_t layers; } kinds[] = {
        {VK_IMAGE_VIEW_TYPE_1D, VK_IMAGE_TYPE_1D, false, 1}, {VK_IMAGE_VIEW_TYPE_1D_ARRAY, VK_IMAGE_TYPE_1D, false, 1},
        {VK_IMAGE_VIEW_TYPE_2D, VK_IMAGE_TYPE_2D, false, 1}, {VK_IMAGE_VIEW_TYPE_2D_ARRAY, VK_IMAGE_TYPE_2D, false, 1},
        {VK_IMAGE_VIEW_TYPE_2D, VK_IMAGE_TYPE_2D, true, 1}, {VK_IMAGE_VIEW_TYPE_2D_ARRAY, VK_IMAGE_TYPE_2D, true, 1},
        {VK_IMAGE_VIEW_TYPE_3D, VK_IMAGE_TYPE_3D, false, 1}, {VK_IMAGE_VIEW_TYPE_CUBE, VK_IMAGE_TYPE_2D, false, 6},
        {VK_IMAGE_VIEW_TYPE_CUBE_ARRAY, VK_IMAGE_TYPE_2D, false, 6}};
    for (auto &kind : kinds) {
        Nothing::Picture &picture = nothing.pictures[{kind.view, kind.multisampled}];
        VkImageCreateInfo info = {VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        info.flags = kind.layers == 6 ? VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT : 0;
        info.imageType = kind.image, info.format = VK_FORMAT_R8G8B8A8_UNORM, info.extent = {1, 1, 1}, info.mipLevels = 1, info.arrayLayers = kind.layers;
        info.samples = kind.multisampled ? VK_SAMPLE_COUNT_4_BIT : VK_SAMPLE_COUNT_1_BIT;
        info.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        if (kind.multisampled) info.usage |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        else info.usage |= VK_IMAGE_USAGE_STORAGE_BIT;
        result = vkCreateImage(vulkan, &info, nullptr, &picture.image);
        if (!result) result = give_memory(VK_NULL_HANDLE, picture.image, false, &picture.memory, nullptr);
        VkImageViewCreateInfo view_info = {VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        view_info.image = picture.image, view_info.viewType = kind.view, view_info.format = info.format;
        view_info.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, kind.layers};
        if (!result) result = vkCreateImageView(vulkan, &view_info, nullptr, &picture.view);
        if (result) return failed(result, "an empty picture");
        prepare_image(this, picture.image, VK_IMAGE_ASPECT_COLOR_BIT);
        zero_image(this, picture.image, info.format, VK_IMAGE_ASPECT_COLOR_BIT, format_of(DXGI_FORMAT_R8G8B8A8_UNORM), info.extent, 1, kind.layers);
    }
    return S_OK;
}

void prepare_image(Device *device, VkImage image, VkImageAspectFlags aspect)
{
    device->before_next(image, [=](VkCommandBuffer commands) {
        VkImageMemoryBarrier2 barrier = {VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
        barrier.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, barrier.dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT;
        barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED, barrier.newLayout = VK_IMAGE_LAYOUT_GENERAL;
        barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.image = image, barrier.subresourceRange = {aspect, 0, VK_REMAINING_MIP_LEVELS, 0, VK_REMAINING_ARRAY_LAYERS};
        VkDependencyInfo info = {VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
        info.imageMemoryBarrierCount = 1, info.pImageMemoryBarriers = &barrier;
        vkCmdPipelineBarrier2(commands, &info);
    });
}

void zero_image(Device *device, VkImage image, VkFormat name, VkImageAspectFlags aspect, const Format *format, VkExtent3D size, uint32_t mips, uint32_t layers)
{
    VkFormatProperties can;
    vkGetPhysicalDeviceFormatProperties(device->physical, name, &can);
    bool clears = can.optimalTilingFeatures & (VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT | VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT);
    UINT block = format->block, bytes = format->bytes;
    VkBuffer zeros = device->nothing.buffer;
    device->before_next(image, [=](VkCommandBuffer commands) {
        VkImageSubresourceRange all = {aspect, 0, VK_REMAINING_MIP_LEVELS, 0, VK_REMAINING_ARRAY_LAYERS};
        if (clears && (aspect & VK_IMAGE_ASPECT_COLOR_BIT)) {
            VkClearColorValue black = {};
            return vkCmdClearColorImage(commands, image, VK_IMAGE_LAYOUT_GENERAL, &black, 1, &all);
        }
        if (clears) {
            VkClearDepthStencilValue nearest = {};
            return vkCmdClearDepthStencilImage(commands, image, VK_IMAGE_LAYOUT_GENERAL, &nearest, 1, &all);
        }
        // Block formats cannot be cleared: they are copied from a small buffer of zeros in strips.
        std::vector<VkBufferImageCopy> strips;
        for (uint32_t mip = 0; mip < mips; ++mip) {
            UINT width = mip_size(size.width, mip), height = mip_size(size.height, mip), depth = mip_size(size.depth, mip);
            UINT across = std::min((width + block - 1) / block, EMPTY_BUFFER / bytes) * block, down = std::max(EMPTY_BUFFER / (across / block * bytes), 1u) * block;
            for (uint32_t layer = 0; layer < layers; ++layer)
                for (UINT z = 0; z < depth; ++z)
                    for (UINT y = 0; y < height; y += down)
                        for (UINT x = 0; x < width; x += across)
                            strips.push_back({0, 0, 0, {aspect, mip, layer, 1}, {(int32_t)x, (int32_t)y, (int32_t)z}, {std::min(across, width - x), std::min(down, height - y), 1}});
        }
        vkCmdCopyBufferToImage(commands, zeros, image, VK_IMAGE_LAYOUT_GENERAL, (uint32_t)strips.size(), strips.data());
    });
}

} // namespace kit12

extern "C" void kit_d3d12_set_mapped_memory(void *(*take)(size_t), void (*give)(void *, size_t))
{
    std::lock_guard<std::mutex> lock(kit12::mapped_mutex);
    kit12::take_mapped = take, kit12::give_mapped = give;
}
