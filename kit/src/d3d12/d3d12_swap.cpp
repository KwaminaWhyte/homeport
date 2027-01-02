// Swap chains made from a command queue. DXGI is DXVK's: it asks the queue for a factory with the interfaces below, which
// DXVK declares for this purpose (src/dxgi/dxgi_interfaces.h), and keeps the program's side of the swap chain itself.
#include "d3d12_replay.h"
#include "kit_d3d11_host.h"
#include "kit_d3d9_host.h"
#include "../window/numbers.h"

#include <algorithm>
#include <chrono>

extern "C" void kit_trace(const char *kind, const char *format, ...) __attribute__((format(printf, 2, 3)));

namespace kit12 {

static const GUID IID_ChainFactory = {0xe7d6c3ca, 0x23a0, 0x4e08, {0x9f, 0x2f, 0xea, 0x52, 0x31, 0xdf, 0x66, 0x33}};
static const GUID IID_Chain = {0xe4a9059e, 0xb569, 0x46ab, {0x8d, 0xe7, 0x50, 0x1b, 0xd2, 0xbc, 0x7f, 0x7a}};
static const GUID IID_Chain1 = {0x785326d4, 0xb77b, 0x4826, {0xae, 0x70, 0x8d, 0x08, 0x30, 0x8e, 0xe6, 0xd1}};
static const GUID IID_Chain2 = {0xaed91093, 0xe02e, 0x458c, {0xbd, 0xef, 0xa9, 0x7d, 0xa1, 0xa7, 0xe6, 0xd2}};
static const GUID IID_Chain3 = {0xfa25651a, 0xae62, 0x4ddd, {0x90, 0x86, 0x29, 0xea, 0x31, 0x44, 0x82, 0x0a}};

struct SurfaceFactory : IUnknown { // DXVK's; the kit makes the surface itself
    virtual VkResult STDMETHODCALLTYPE CreateSurface(VkInstance instance, VkPhysicalDevice adapter, VkSurfaceKHR *surface) = 0;
    virtual HWND GetWindow() = 0;
};

struct Chain : IUnknown { // IDXGIVkSwapChain to IDXGIVkSwapChain3
    virtual HRESULT STDMETHODCALLTYPE GetDesc(DXGI_SWAP_CHAIN_DESC1 *to) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetAdapter(REFIID iid, void **out) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDevice(REFIID iid, void **out) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetImage(UINT number, REFIID iid, void **out) = 0;
    virtual UINT STDMETHODCALLTYPE GetImageIndex() = 0;
    virtual UINT STDMETHODCALLTYPE GetFrameLatency() = 0;
    virtual HANDLE STDMETHODCALLTYPE GetFrameLatencyEvent() = 0;
    virtual HRESULT STDMETHODCALLTYPE ChangeProperties(const DXGI_SWAP_CHAIN_DESC1 *to, const UINT *nodes, IUnknown *const *queues) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetPresentRegion(const RECT *region) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetGammaControl(UINT count, const DXGI_RGB *points) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetFrameLatency(UINT most) = 0;
    virtual HRESULT STDMETHODCALLTYPE Present(UINT interval, UINT flags, const DXGI_PRESENT_PARAMETERS *parameters) = 0;
    virtual UINT STDMETHODCALLTYPE CheckColorSpaceSupport(DXGI_COLOR_SPACE_TYPE space) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetColorSpace(DXGI_COLOR_SPACE_TYPE space) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetHDRMetaData(const void *data) = 0;
    virtual void STDMETHODCALLTYPE GetLastPresentCount(UINT64 *count) = 0;
    virtual void STDMETHODCALLTYPE GetFrameStatistics(UINT64 *count_and_time) = 0;
    virtual void STDMETHODCALLTYPE SetTargetFrameRate(double rate) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetBackgroundColor(const DXGI_RGBA *colour) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetRotation(DXGI_MODE_ROTATION rotation) = 0;
};

struct ChainFactory : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE CreateSwapChain(SurfaceFactory *surfaces, const DXGI_SWAP_CHAIN_DESC1 *desc, Chain **out) = 0;
};

namespace {
class SwapChain final : public Chain {
public:
    SwapChain(Queue *on, HWND from) : queue(on), device(on->device), window(from), host(kit_d3d11_window_host()) { queue->AddRef(); }
    ~SwapChain();
    HRESULT open(const DXGI_SWAP_CHAIN_DESC1 &from);

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        bool known = iid == IID_IUnknown || iid == IID_Chain || iid == IID_Chain1 || iid == IID_Chain2 || iid == IID_Chain3;
        *out = known ? this : nullptr;
        if (known) AddRef();
        return known ? S_OK : E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++references; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        ULONG left = --references;
        if (!left) delete this;
        return left;
    }
    HRESULT STDMETHODCALLTYPE GetDesc(DXGI_SWAP_CHAIN_DESC1 *to) override { return *to = desc, S_OK; }
    HRESULT STDMETHODCALLTYPE GetAdapter(REFIID iid, void **out) override { return device->adapter_interface(iid, out); }
    HRESULT STDMETHODCALLTYPE GetDevice(REFIID iid, void **out) override
    {
        HRESULT hr = device->QueryInterface(iid, out);
        return SUCCEEDED(hr) ? hr : queue->QueryInterface(iid, out);
    }
    HRESULT STDMETHODCALLTYPE GetImage(UINT number, REFIID iid, void **out) override
    {
        if (out) *out = nullptr;
        return number < images.size() ? images[number]->QueryInterface(iid, out) : DXGI_ERROR_INVALID_CALL;
    }
    UINT STDMETHODCALLTYPE GetImageIndex() override { return current; }
    UINT STDMETHODCALLTYPE GetFrameLatency() override { return latency; }
    HANDLE STDMETHODCALLTYPE GetFrameLatencyEvent() override;
    HRESULT STDMETHODCALLTYPE ChangeProperties(const DXGI_SWAP_CHAIN_DESC1 *to, const UINT *nodes, IUnknown *const *queues) override;
    HRESULT STDMETHODCALLTYPE SetPresentRegion(const RECT *region) override { return region ? unsupported("a swap chain with a source size of its own") : S_OK; }
    HRESULT STDMETHODCALLTYPE SetGammaControl(UINT count, const DXGI_RGB *) override { return count ? unsupported("gamma control of a Direct3D 12 swap chain") : S_OK; }
    HRESULT STDMETHODCALLTYPE SetFrameLatency(UINT most) override;
    HRESULT STDMETHODCALLTYPE Present(UINT interval, UINT flags, const DXGI_PRESENT_PARAMETERS *parameters) override;
    UINT STDMETHODCALLTYPE CheckColorSpaceSupport(DXGI_COLOR_SPACE_TYPE space) override { return space == DXGI_COLOR_SPACE_RGB_FULL_G22_NONE_P709 ? 1 : 0; }
    HRESULT STDMETHODCALLTYPE SetColorSpace(DXGI_COLOR_SPACE_TYPE space) override { return CheckColorSpaceSupport(space) ? S_OK : E_INVALIDARG; }
    HRESULT STDMETHODCALLTYPE SetHDRMetaData(const void *) override { return S_OK; } // it says nothing about a picture that is not in HDR
    void STDMETHODCALLTYPE GetLastPresentCount(UINT64 *count) override { *count = presents; }
    void STDMETHODCALLTYPE GetFrameStatistics(UINT64 *count_and_time) override { count_and_time[0] = presents; } // DXGI has filled in the time
    void STDMETHODCALLTYPE SetTargetFrameRate(double) override {} // for DXVK's own option to hold back a program
    HRESULT STDMETHODCALLTYPE SetBackgroundColor(const DXGI_RGBA *colour) override { return background = *colour, S_OK; }
    HRESULT STDMETHODCALLTYPE SetRotation(DXGI_MODE_ROTATION rotation) override { return rotation == DXGI_MODE_ROTATION_IDENTITY ? S_OK : unsupported("a rotated swap chain"); }

private:
    struct Area { uint32_t width, height; int32_t part[4]; };
    struct Shown { // the pictures of one VkSwapchainKHR
        VkSwapchainKHR chain = VK_NULL_HANDLE;
        VkExtent2D size = {};
        bool waits = true;
        std::vector<VkImage> images;
        std::vector<VkSemaphore> drawn; // one for each image
    };
    HRESULT make_images(const DXGI_SWAP_CHAIN_DESC1 &from);
    void drop_images();
    void prepare_surface(const Area &area, bool waits);
    void drop_shown();
    void take_picture(Resource *from);
    void show(UINT64 number, Backing *from, const Area &area, const VkClearColorValue &around);
    VkSemaphore take_acquired();
    void frame_done();

    std::atomic<ULONG> references{1};
    Queue *const queue;
    Device *const device;
    const HWND window;
    const kit_d3d9_host *const host;
    DXGI_SWAP_CHAIN_DESC1 desc = {};
    std::vector<Resource *> images;
    UINT current = 0;
    std::atomic<UINT64> presents{0};
    void tell_counts(); // to KIT_TRACE
    DXGI_RGBA background = {0, 0, 0, 1};
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    void *layer = nullptr;
    Shown shown;                     // the program's thread changes it only while the queue is idle
    std::atomic<bool> stale{false};  // it no longer fits the window
    std::vector<std::pair<VkSemaphore, UINT64>> acquired; // and the submission that waits for it; for the queue's thread
    // How many frames may wait for the screen.
    UINT latency = 3;
    HANDLE waitable = nullptr;
    std::mutex mutex;
    std::condition_variable frame_finished;
    UINT64 frames_given = 0, frames_done = 0;
};
} // namespace

static HRESULT check(const DXGI_SWAP_CHAIN_DESC1 &desc)
{
    if (desc.SwapEffect != DXGI_SWAP_EFFECT_FLIP_DISCARD && desc.SwapEffect != DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL) {
        report("a Direct3D 12 swap chain needs a swap effect that flips, not %d", (int)desc.SwapEffect);
        return DXGI_ERROR_INVALID_CALL;
    }
    if (desc.BufferCount < 2 || desc.BufferCount > 16 || desc.SampleDesc.Count != 1 || !desc.Width || !desc.Height) {
        report("a swap chain of %u buffers of %ux%u with %u samples", desc.BufferCount, desc.Width, desc.Height, desc.SampleDesc.Count);
        return DXGI_ERROR_INVALID_CALL;
    }
    if (desc.Format == DXGI_FORMAT_R16G16B16A16_FLOAT) return unsupported("a swap chain with format R16G16B16A16_FLOAT"), DXGI_ERROR_UNSUPPORTED;
    if (desc.Format != DXGI_FORMAT_R8G8B8A8_UNORM && desc.Format != DXGI_FORMAT_B8G8R8A8_UNORM && desc.Format != DXGI_FORMAT_R10G10B10A2_UNORM) {
        report("a swap chain with format %d", (int)desc.Format);
        return DXGI_ERROR_INVALID_CALL;
    }
    if (desc.Stereo) return unsupported("a stereo swap chain"), DXGI_ERROR_UNSUPPORTED;
    return S_OK;
}

HRESULT SwapChain::open(const DXGI_SWAP_CHAIN_DESC1 &from)
{
    HRESULT hr = check(from);
    if (FAILED(hr)) return hr;
    if (from.Flags & DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT) {
        latency = 1;
        waitable = CreateSemaphoreA(nullptr, 1, DXGI_MAX_SWAP_CHAIN_BUFFERS + 1, nullptr);
    }
    return make_images(from);
}

HRESULT SwapChain::make_images(const DXGI_SWAP_CHAIN_DESC1 &from)
{
    D3D12_HEAP_PROPERTIES heap = {D3D12_HEAP_TYPE_DEFAULT, D3D12_CPU_PAGE_PROPERTY_UNKNOWN, D3D12_MEMORY_POOL_UNKNOWN, 1, 1};
    D3D12_RESOURCE_FLAGS flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    if (from.BufferUsage & DXGI_USAGE_UNORDERED_ACCESS) flags |= D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
    D3D12_RESOURCE_DESC image = {D3D12_RESOURCE_DIMENSION_TEXTURE2D, 0, from.Width, from.Height, 1, 1, from.Format, {1, 0}, D3D12_TEXTURE_LAYOUT_UNKNOWN, flags};
    std::vector<Resource *> made;
    for (UINT i = 0; i < from.BufferCount; ++i) {
        Resource *one = nullptr;
        HRESULT hr = Resource::create(device, heap, D3D12_HEAP_FLAG_NONE, image, &one);
        if (FAILED(hr)) {
            for (Resource *other : made) other->Release();
            return hr;
        }
        made.push_back(one);
    }
    drop_images();
    images = std::move(made), desc = from, current = 0;
    return S_OK;
}

void SwapChain::drop_images()
{
    for (Resource *image : images) image->Release();
    images.clear();
}

SwapChain::~SwapChain()
{
    queue->wait_idle();
    tell_counts();
    drop_shown();
    for (auto &one : acquired) vkDestroySemaphore(device->vulkan, one.first, nullptr);
    if (surface) vkDestroySurfaceKHR(device->instance, surface, nullptr);
    drop_images();
    if (waitable) CloseHandle(waitable);
    queue->Release();
}

HRESULT SwapChain::ChangeProperties(const DXGI_SWAP_CHAIN_DESC1 *to, const UINT *, IUnknown *const *queues)
{
    HRESULT hr = check(*to);
    if (FAILED(hr)) return hr;
    for (UINT i = 0; queues && i < to->BufferCount; ++i) {
        ID3D12CommandQueue *other = nullptr;
        if (!queues[i] || FAILED(queues[i]->QueryInterface(IID_PPV_ARGS(&other)))) return DXGI_ERROR_INVALID_CALL;
        other->Release();
        if (other != queue) return unsupported("a swap chain that presents on several queues");
    }
    for (Resource *image : images) {
        if (image->reference_count() == 1) continue;
        report("ResizeBuffers was called while the program still holds a back buffer");
        return DXGI_ERROR_INVALID_CALL;
    }
    queue->wait_idle();
    return make_images(*to);
}

// -- Frame latency ------------------------------------------------------------

HANDLE SwapChain::GetFrameLatencyEvent()
{
    HANDLE theirs = nullptr; // the program closes the one it gets
    return waitable && DuplicateHandle(GetCurrentProcess(), waitable, GetCurrentProcess(), &theirs, 0, FALSE, DUPLICATE_SAME_ACCESS) ? theirs : nullptr;
}

HRESULT SwapChain::SetFrameLatency(UINT most)
{
    if (!most || most > DXGI_MAX_SWAP_CHAIN_BUFFERS) return DXGI_ERROR_INVALID_CALL;
    std::lock_guard<std::mutex> lock(mutex);
    for (; latency < most; ++latency)
        if (waitable) ReleaseSemaphore(waitable, 1, nullptr);
    for (; latency > most; --latency)
        if (waitable) WaitForSingleObject(waitable, 0);
    return S_OK;
}

void SwapChain::frame_done()
{
    {
        std::lock_guard<std::mutex> lock(mutex);
        ++frames_done;
    }
    frame_finished.notify_all();
    if (waitable) ReleaseSemaphore(waitable, 1, nullptr);
}

// -- Showing a picture --------------------------------------------------------

void SwapChain::drop_shown()
{
    for (VkSemaphore semaphore : shown.drawn) vkDestroySemaphore(device->vulkan, semaphore, nullptr);
    if (shown.chain) vkDestroySwapchainKHR(device->vulkan, shown.chain, nullptr);
    shown = {};
}

void SwapChain::prepare_surface(const Area &area, bool waits)
{
    void *now = host->metal_layer(window); // null when there is no screen
    if (now == layer && (!now || (shown.chain && shown.size.width == area.width && shown.size.height == area.height && shown.waits == waits && !stale))) return;
    queue->wait_idle();
    stale = false;
    if (now != layer) {
        drop_shown();
        if (surface) vkDestroySurfaceKHR(device->instance, surface, nullptr);
        surface = VK_NULL_HANDLE, layer = now;
        if (!now) return;
        VkMetalSurfaceCreateInfoEXT info = {VK_STRUCTURE_TYPE_METAL_SURFACE_CREATE_INFO_EXT};
        info.pLayer = static_cast<const CAMetalLayer *>(now);
        VkResult result = vkCreateMetalSurfaceEXT(device->instance, &info, nullptr, &surface);
        if (result) return (void)failed(result, "vkCreateMetalSurfaceEXT");
    }
    if (!surface) return;
    uint32_t count = 0;
    vkGetPhysicalDeviceSurfacePresentModesKHR(device->physical, surface, &count, nullptr);
    std::vector<VkPresentModeKHR> modes(count);
    vkGetPhysicalDeviceSurfacePresentModesKHR(device->physical, surface, &count, modes.data());
    bool at_once = !waits && std::find(modes.begin(), modes.end(), VK_PRESENT_MODE_IMMEDIATE_KHR) != modes.end();
    VkSurfaceCapabilitiesKHR can = {};
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(device->physical, surface, &can);
    VkSwapchainCreateInfoKHR info = {VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    info.surface = surface, info.minImageCount = std::max(can.minImageCount, std::min(3u, can.maxImageCount ? can.maxImageCount : 3u));
    info.imageFormat = VK_FORMAT_B8G8R8A8_UNORM, info.imageColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
    info.imageExtent = {area.width, area.height}, info.imageArrayLayers = 1, info.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    info.preTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR, info.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    info.presentMode = at_once ? VK_PRESENT_MODE_IMMEDIATE_KHR : VK_PRESENT_MODE_FIFO_KHR, info.clipped = VK_TRUE, info.oldSwapchain = shown.chain;
    Shown made;
    VkResult result = vkCreateSwapchainKHR(device->vulkan, &info, nullptr, &made.chain);
    drop_shown();
    if (result) return (void)failed(result, "vkCreateSwapchainKHR");
    made.size = info.imageExtent, made.waits = waits;
    vkGetSwapchainImagesKHR(device->vulkan, made.chain, &count, nullptr);
    made.images.resize(count);
    vkGetSwapchainImagesKHR(device->vulkan, made.chain, &count, made.images.data());
    for (uint32_t i = 0; i < count; ++i) {
        VkSemaphoreCreateInfo semaphore = {VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        made.drawn.push_back(VK_NULL_HANDLE);
        vkCreateSemaphore(device->vulkan, &semaphore, nullptr, &made.drawn.back());
    }
    shown = std::move(made);
}

VkSemaphore SwapChain::take_acquired()
{
    for (auto &one : acquired)
        if (one.second <= queue->done()) return one.second = UINT64_MAX, one.first;
    VkSemaphoreCreateInfo info = {VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    VkSemaphore made = VK_NULL_HANDLE;
    vkCreateSemaphore(device->vulkan, &info, nullptr, &made);
    acquired.push_back({made, UINT64_MAX});
    return made;
}

static void change_layout(VkCommandBuffer commands, VkImage image, VkImageLayout from, VkImageLayout to)
{
    VkImageMemoryBarrier2 barrier = {VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
    barrier.srcStageMask = barrier.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    barrier.srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT, barrier.dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT;
    barrier.oldLayout = from, barrier.newLayout = to, barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image, barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    VkDependencyInfo info = {VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
    info.imageMemoryBarrierCount = 1, info.pImageMemoryBarriers = &barrier;
    vkCmdPipelineBarrier2(commands, &info);
}

// On the queue's thread, after all that the program has handed in before.
void SwapChain::show(UINT64 number, Backing *from, const Area &area, const VkClearColorValue &around)
{
    uint32_t index = 0;
    VkSemaphore ready = shown.chain ? take_acquired() : VK_NULL_HANDLE;
    VkResult result = ready ? vkAcquireNextImageKHR(device->vulkan, shown.chain, UINT64_MAX, ready, VK_NULL_HANDLE, &index) : VK_ERROR_OUT_OF_DATE_KHR;
    bool got = !result || result == VK_SUBOPTIMAL_KHR;
    if (ready) {
        for (auto &one : acquired)
            if (one.first == ready) one.second = got ? number : 0;
        if (!got) stale = true; // merely suboptimal is the usual answer where a window's points are not pixels
    }
    if (!got) return queue->submit_now(number, VK_NULL_HANDLE, VK_NULL_HANDLE, VK_NULL_HANDLE, [this] { frame_done(); });
    Submission *submission = device->take_submission();
    VkCommandBuffer commands = submission->commands;
    VkCommandBufferBeginInfo begin = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(commands, &begin);
    full_barrier(commands);
    VkImage to = shown.images[index];
    change_layout(commands, to, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    int32_t width = (int32_t)shown.size.width, height = (int32_t)shown.size.height;
    int32_t left = std::clamp(area.part[0], 0, width), top = std::clamp(area.part[1], 0, height), right = std::clamp(area.part[2], left, width), bottom = std::clamp(area.part[3], top, height);
    if (left || top || right != width || bottom != height) {
        VkImageSubresourceRange all = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        vkCmdClearColorImage(commands, to, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &around, 1, &all);
        change_layout(commands, to, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    }
    VkImageBlit region = {};
    region.srcSubresource = region.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    region.srcOffsets[1] = {(int32_t)from->desc.Width, (int32_t)from->desc.Height, 1};
    region.dstOffsets[0] = {left, top, 0}, region.dstOffsets[1] = {right, bottom, 1};
    bool same_size = right - left == region.srcOffsets[1].x && bottom - top == region.srcOffsets[1].y;
    if (right > left && bottom > top)
        vkCmdBlitImage(commands, from->image, VK_IMAGE_LAYOUT_GENERAL, to, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region, same_size ? VK_FILTER_NEAREST : VK_FILTER_LINEAR);
    change_layout(commands, to, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
    vkEndCommandBuffer(commands);
    queue->submit_now(number, commands, ready, shown.drawn[index], [this, submission] {
        device->give_submission(submission);
        frame_done();
    });
    VkPresentInfoKHR info = {VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    info.waitSemaphoreCount = 1, info.pWaitSemaphores = &shown.drawn[index];
    info.swapchainCount = 1, info.pSwapchains = &shown.chain, info.pImageIndices = &index;
    std::lock_guard<std::mutex> lock(device->vulkan_queue_mutex);
    result = vkQueuePresentKHR(device->vulkan_queue, &info);
    if (result < 0) stale = true;
    if (result < 0 && result != VK_ERROR_OUT_OF_DATE_KHR) failed(result, "vkQueuePresentKHR");
}

void SwapChain::tell_counts()
{
    const auto &counts = device->counts;
    const double all = (double)std::max<UINT64>(presents, 1);
    kit_trace("d3d12", "%llu pictures: for each %.1f command buffers, %.1f passes (%.1f only clear, %.1f go on with the targets of the one before), %.1f barriers, %.1f dispatches",
        (unsigned long long)presents.load(), (double)counts.submits / all, (double)counts.passes / all, (double)counts.clears / all, (double)counts.again / all,
        (double)counts.barriers / all, (double)counts.dispatches / all);
}

HRESULT SwapChain::Present(UINT interval, UINT flags, const DXGI_PRESENT_PARAMETERS *)
{
    if (FAILED(device->removed.load())) return DXGI_ERROR_DEVICE_REMOVED;
    if (flags & DXGI_PRESENT_TEST) return S_OK;
    if (interval > 1) unsupported("a sync interval above 1 (each picture is shown for one refresh)");
    Resource *image = images[current];
    if (host->picture_wanted(window)) take_picture(image);
    Area area = {};
    if (host->present_area(window, &area.width, &area.height, area.part) && area.width && area.height) prepare_surface(area, interval != 0);
    {
        // A program without the waitable object waits here instead.
        std::unique_lock<std::mutex> lock(mutex);
        if (!waitable) frame_finished.wait(lock, [&] { return frames_given - frames_done < latency; });
        ++frames_given;
    }
    device->do_first_work();
    VkClearColorValue around = {{background.r, background.g, background.b, 1}};
    queue->call([=, this_backing = image->backing](UINT64 number) { show(number, this_backing, area, around); });
    current = (current + 1) % (UINT)images.size();
    if (kit_counts_wanted()) {
        const auto &counts = device->counts; // pipelines are made when they are drawn with, so none is ever waited for
        const KitCounts so_far = {counts.draws, counts.dispatches, counts.passes, counts.pipelines, 0};
        kit_counts_give(&so_far);
    }
    if (++presents % 600 == 0) tell_counts();
    return S_OK;
}

// For the kit's --shot: the back buffer as the window layer wants it, as 32-bit XRGB.
void SwapChain::take_picture(Resource *from)
{
    const D3D12_RESOURCE_DESC &size = from->backing->desc;
    UINT width = (UINT)size.Width, height = size.Height;
    D3D12_HEAP_PROPERTIES heap = {D3D12_HEAP_TYPE_READBACK, D3D12_CPU_PAGE_PROPERTY_UNKNOWN, D3D12_MEMORY_POOL_UNKNOWN, 1, 1};
    D3D12_RESOURCE_DESC desc = {D3D12_RESOURCE_DIMENSION_BUFFER, 0, (UINT64)width * height * 4, 1, 1, 1, DXGI_FORMAT_UNKNOWN, {1, 0}, D3D12_TEXTURE_LAYOUT_ROW_MAJOR, D3D12_RESOURCE_FLAG_NONE};
    Resource *copy = nullptr;
    if (FAILED(Resource::create(device, heap, D3D12_HEAP_FLAG_NONE, desc, &copy))) return host->picture(window, nullptr, 0, width, height);
    queue->submit([&](Submission *submission) {
        VkCommandBuffer commands = submission->commands;
        VkBufferImageCopy region = {};
        region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, region.imageExtent = {width, height, 1};
        vkCmdCopyImageToBuffer(commands, from->backing->image, VK_IMAGE_LAYOUT_GENERAL, copy->backing->buffer, 1, &region);
    });
    queue->wait_idle();
    uint32_t *pixels = static_cast<uint32_t *>(copy->backing->mapped);
    for (size_t i = 0; i < (size_t)width * height; ++i) {
        uint32_t p = pixels[i];
        if (size.Format == DXGI_FORMAT_R8G8B8A8_UNORM) pixels[i] = (p & 0xff) << 16 | (p & 0xff00) | (p >> 16 & 0xff);
        else if (size.Format == DXGI_FORMAT_R10G10B10A2_UNORM) pixels[i] = (p >> 2 & 0xff) << 16 | (p >> 12 & 0xff) << 8 | (p >> 22 & 0xff);
    }
    host->picture(window, pixels, (int32_t)width * 4, width, height);
    copy->Release();
}

// -- What DXGI gets from a queue ----------------------------------------------

namespace {
class Factory final : public ChainFactory { // a part of the queue, which counts its references
public:
    explicit Factory(Queue *of) : queue(of) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override { return queue->QueryInterface(iid, out); }
    ULONG STDMETHODCALLTYPE AddRef() override { return queue->AddRef(); }
    ULONG STDMETHODCALLTYPE Release() override { return queue->Release(); }
    HRESULT STDMETHODCALLTYPE CreateSwapChain(SurfaceFactory *surfaces, const DXGI_SWAP_CHAIN_DESC1 *desc, Chain **out) override
    {
        *out = nullptr;
        if (queue->desc.Type != D3D12_COMMAND_LIST_TYPE_DIRECT) return report("a swap chain needs a direct command queue"), DXGI_ERROR_INVALID_CALL;
        SwapChain *made = new SwapChain(queue, surfaces->GetWindow());
        HRESULT hr = made->open(*desc);
        if (FAILED(hr)) return made->Release(), hr;
        *out = made;
        return S_OK;
    }

private:
    Queue *const queue;
};
} // namespace

IUnknown *make_swap_chain_factory(Queue *queue) { return new Factory(queue); }
void delete_swap_chain_factory(IUnknown *factory) { delete static_cast<Factory *>(factory); }
bool is_swap_chain_factory(REFIID iid) { return iid == IID_ChainFactory; }

} // namespace kit12
