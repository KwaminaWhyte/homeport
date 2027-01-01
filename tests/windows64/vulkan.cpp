// A Vulkan program as games are: a window, a swap chain, a triangle in each picture, with functions out of vulkan-1.dll by import and by name.
#include "report.h"

typedef signed char int8_t;
typedef unsigned char uint8_t;
typedef short int16_t;
typedef unsigned short uint16_t;
typedef u32 uint32_t;
typedef int int32_t;
typedef u64 uint64_t;
typedef long long int64_t;
#define VK_NO_STDINT_H
#define VK_NO_STDDEF_H
#include <vulkan/vulkan_core.h>
typedef HANDLE HINSTANCE, HWND, HMONITOR;
struct SECURITY_ATTRIBUTES;
typedef const wchar_t *LPCWSTR;
typedef unsigned long DWORD;
#include <vulkan/vulkan_win32.h>
#include "vulkan_shaders.h"

struct WindowClass { u32 style; void *procedure; int extra, more; HANDLE instance, icon, cursor, brush; const char *menu, *name; };
struct Rect { int left, top, right, bottom; };
struct Message { HANDLE window; u32 message; u64 wide, extra; u32 time; int x, y; };
API unsigned short RegisterClassA(const WindowClass *);
API HANDLE CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API u64 DefWindowProcA(HANDLE, u32, u64, u64);
API int GetClientRect(HANDLE, Rect *);
API int SetWindowPos(HANDLE, HANDLE, int, int, int, int, u32);
API int PeekMessageA(Message *, HANDLE, u32, u32, u32);
API u64 DispatchMessageA(const Message *);
API HANDLE CreateThread(void *, u64, u32 (*)(void *), void *, u32, u32 *);
API u32 WaitForSingleObject(HANDLE, u32);

static bool same(const char *a, const char *b) { while (*a && *a == *b) ++a, ++b; return *a == *b; }
#define GOOD(what, call) say(what, (call) == VK_SUCCESS)

static int marker, heard, asked;
static VkBool32 VKAPI_CALL told(VkDebugUtilsMessageSeverityFlagBitsEXT severity, VkDebugUtilsMessageTypeFlagsEXT, const VkDebugUtilsMessengerCallbackDataEXT *data, void *mine)
{
    heard += severity == VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT && mine == &marker && same(data->pMessage, "from the program");
    return VK_FALSE;
}
// Vulkan does not have to ask for memory here, and the kit's does not.
static void *VKAPI_CALL take(void *, size_t, size_t, VkSystemAllocationScope) { return ++asked, nullptr; }
static void *VKAPI_CALL take_more(void *, void *, size_t, size_t, VkSystemAllocationScope) { return ++asked, nullptr; }
static void VKAPI_CALL give(void *, void *) { ++asked; }
static const VkAllocationCallbacks own_memory = {nullptr, take, take_more, give, nullptr, nullptr};

static VkInstance instance;
static VkPhysicalDevice physical;
static VkDevice device;
static VkQueue queue;
static VkSurfaceKHR surface;
static VkSurfaceFormatKHR format;
static VkRenderPass pass;
static VkPipelineLayout layout;
static VkPipeline pipeline;
static VkCommandPool pool;
static VkCommandBuffer commands;
static VkSemaphore ready, drawn;
static VkFence done;
static HANDLE window;

struct Chain { VkSwapchainKHR chain; VkExtent2D size; u32 count; VkImage images[8]; VkImageView views[8]; VkFramebuffer frames[8]; } chain;

static void names()
{
    static VkExtensionProperties all[64];
    u32 count = 0, fewer = 1;
    GOOD("extensions are counted", vkEnumerateInstanceExtensionProperties(nullptr, &count, nullptr));
    say("a list that is too short is said to be", vkEnumerateInstanceExtensionProperties(nullptr, &fewer, all) == VK_INCOMPLETE && fewer == 1);
    count = 64;
    GOOD("extensions", vkEnumerateInstanceExtensionProperties(nullptr, &count, all));
    bool ours = false, the_macs = false;
    for (u32 i = 0; i < count; ++i) ours |= same(all[i].extensionName, "VK_KHR_win32_surface"), the_macs |= same(all[i].extensionName, "VK_EXT_metal_surface");
    say("Windows' surface is there and the Mac's is not", ours && !the_macs);
    HANDLE library = LoadLibraryA("vulkan-1.dll");
    auto address = (PFN_vkGetInstanceProcAddr)(library ? GetProcAddress(library, "vkGetInstanceProcAddr") : nullptr);
    say("the library is found by its name", address != nullptr);
    if (!address) ExitProcess(failures);
    auto version = (PFN_vkEnumerateInstanceVersion)address(nullptr, "vkEnumerateInstanceVersion");
    u32 number = 0;
    say("Vulkan 1.2 or later", version && version(&number) == VK_SUCCESS && number >= VK_API_VERSION_1_2);
    say("without an instance there are no functions of devices", !address(nullptr, "vkCreateDevice") && !address(nullptr, "vkNothing"));
}

static bool open_device()
{
    const char *const wrong[] = {"VK_LAYER_KHRONOS_validation"}, *const extensions[] = {"VK_KHR_surface", "VK_KHR_win32_surface", "VK_EXT_debug_utils"};
    VkDebugUtilsMessengerCreateInfoEXT listener = {VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};
    listener.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
    listener.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT, listener.pfnUserCallback = told, listener.pUserData = &marker;
    VkValidationFeaturesEXT more = {VK_STRUCTURE_TYPE_VALIDATION_FEATURES_EXT, &listener};
    VkApplicationInfo application = {VK_STRUCTURE_TYPE_APPLICATION_INFO, nullptr, "test", 1, nullptr, 0, VK_API_VERSION_1_2};
    VkInstanceCreateInfo info = {VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, &more, 0, &application, 1, wrong, 3, extensions};
    say("a layer that is not there", vkCreateInstance(&info, nullptr, &instance) == VK_ERROR_LAYER_NOT_PRESENT);
    info.enabledLayerCount = 0;
    GOOD("an instance", vkCreateInstance(&info, &own_memory, &instance));
    if (!instance) return false;
    auto listen = (PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(instance, "vkCreateDebugUtilsMessengerEXT");
    auto tell = (PFN_vkSubmitDebugUtilsMessageEXT)vkGetInstanceProcAddr(instance, "vkSubmitDebugUtilsMessageEXT");
    auto stop = (PFN_vkDestroyDebugUtilsMessengerEXT)vkGetInstanceProcAddr(instance, "vkDestroyDebugUtilsMessengerEXT");
    VkDebugUtilsMessengerEXT messenger = VK_NULL_HANDLE;
    say("a listener", listen && tell && stop && listen(instance, &listener, nullptr, &messenger) == VK_SUCCESS);
    if (messenger) {
        VkDebugUtilsMessengerCallbackDataEXT text = {VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CALLBACK_DATA_EXT};
        text.pMessage = "from the program", heard = 0;
        tell(instance, VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT, VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT, &text);
        say("it hears a message", heard > 0);
        stop(instance, messenger, nullptr);
    }
    const VkWin32SurfaceCreateInfoKHR nothing = {VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR, nullptr, 0, nullptr, (HANDLE)0x1234};
    say("no surface for what is no window", vkCreateWin32SurfaceKHR(instance, &nothing, nullptr, &surface) < 0);
    const VkWin32SurfaceCreateInfoKHR of_window = {VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR, nullptr, 0, nullptr, window};
    GOOD("a surface", vkCreateWin32SurfaceKHR(instance, &of_window, nullptr, &surface));
    u32 count = 1, families = 1, formats = 1;
    vkEnumeratePhysicalDevices(instance, &count, &physical);
    if (!physical) return say("a graphics card", false), false;
    VkQueueFamilyProperties family = {};
    vkGetPhysicalDeviceQueueFamilyProperties(physical, &families, &family);
    VkBool32 shows = VK_FALSE;
    GOOD("its queue", vkGetPhysicalDeviceSurfaceSupportKHR(physical, 0, surface, &shows));
    say("draws and shows", family.queueFlags & VK_QUEUE_GRAPHICS_BIT && shows && vkGetPhysicalDeviceWin32PresentationSupportKHR(physical, 0));
    vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &formats, &format);
    say("in 32 bits a pixel", format.format == VK_FORMAT_B8G8R8A8_UNORM);
    const float first = 1;
    const char *const needed[] = {"VK_KHR_swapchain", "VK_EXT_robustness2"};
    const VkDeviceQueueCreateInfo of_queue = {VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, nullptr, 0, 0, 1, &first};
    // As programs do that know it from every driver for Windows, without asking first.
    VkPhysicalDeviceRobustness2FeaturesEXT strict = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ROBUSTNESS_2_FEATURES_EXT, nullptr, VK_TRUE, VK_TRUE, VK_FALSE};
    VkPhysicalDeviceTimelineSemaphoreFeatures timeline = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TIMELINE_SEMAPHORE_FEATURES, &strict, VK_TRUE};
    const VkDeviceCreateInfo of_device = {VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, &timeline, 0, 1, &of_queue, 0, nullptr, 2, needed, nullptr};
    GOOD("a device", vkCreateDevice(physical, &of_device, &own_memory, &device));
    say("what it was asked for is as the program wrote it", strict.robustBufferAccess2);
    if (!device) return false;
    vkGetDeviceQueue(device, 0, 0, &queue);
    say("functions of the device by name", vkGetDeviceProcAddr(device, "vkCmdDraw") && !vkGetDeviceProcAddr(device, "vkCmdDrawMeshTasksEXT"));
    return queue != nullptr;
}

static void make_chain(u32 less = 0) // than the window has
{
    VkSurfaceCapabilitiesKHR can = {};
    Rect client = {};
    GetClientRect(window, &client);
    GOOD("what the surface can do", vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical, surface, &can));
    say("it is as large as the window", can.currentExtent.width == (u32)client.right && can.currentExtent.height == (u32)client.bottom && client.right);
    can.currentExtent.width -= less;
    VkSwapchainCreateInfoKHR info = {VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    info.surface = surface, info.minImageCount = can.minImageCount, info.imageFormat = format.format, info.imageColorSpace = format.colorSpace, info.imageExtent = can.currentExtent;
    info.imageArrayLayers = 1, info.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, info.preTransform = can.currentTransform;
    info.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR, info.presentMode = VK_PRESENT_MODE_FIFO_KHR, info.clipped = VK_TRUE, info.oldSwapchain = chain.chain;
    const Chain old = chain;
    chain = {};
    GOOD("a swap chain", vkCreateSwapchainKHR(device, &info, nullptr, &chain.chain));
    for (u32 i = 0; i < old.count; ++i) vkDestroyFramebuffer(device, old.frames[i], nullptr), vkDestroyImageView(device, old.views[i], nullptr);
    if (old.chain) vkDestroySwapchainKHR(device, old.chain, nullptr);
    chain.size = can.currentExtent, chain.count = 8;
    vkGetSwapchainImagesKHR(device, chain.chain, &chain.count, chain.images);
    for (u32 i = 0; i < chain.count; ++i) {
        VkImageViewCreateInfo view = {VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        view.image = chain.images[i], view.viewType = VK_IMAGE_VIEW_TYPE_2D, view.format = format.format, view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        vkCreateImageView(device, &view, nullptr, &chain.views[i]);
        VkFramebufferCreateInfo frame = {VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        frame.renderPass = pass, frame.attachmentCount = 1, frame.pAttachments = &chain.views[i], frame.width = chain.size.width, frame.height = chain.size.height, frame.layers = 1;
        vkCreateFramebuffer(device, &frame, nullptr, &chain.frames[i]);
    }
}

static VkPipelineShaderStageCreateInfo stage(VkShaderStageFlagBits which, const unsigned *words, size_t size)
{
    VkShaderModuleCreateInfo info = {VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, nullptr, 0, size, words};
    VkPipelineShaderStageCreateInfo made = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, which, VK_NULL_HANDLE, "main"};
    vkCreateShaderModule(device, &info, nullptr, &made.module);
    return made;
}

static void make_pipeline()
{
    VkAttachmentDescription target = {};
    target.format = format.format, target.samples = VK_SAMPLE_COUNT_1_BIT, target.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, target.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    target.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE, target.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE, target.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    const VkAttachmentReference colour = {0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription part = {};
    part.colorAttachmentCount = 1, part.pColorAttachments = &colour;
    VkRenderPassCreateInfo of_pass = {VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO, nullptr, 0, 1, &target, 1, &part, 0, nullptr};
    GOOD("a render pass", vkCreateRenderPass(device, &of_pass, nullptr, &pass));
    const VkPushConstantRange pushed = {VK_SHADER_STAGE_VERTEX_BIT, 0, 16};
    const VkPipelineLayoutCreateInfo of_layout = {VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, nullptr, 0, 0, nullptr, 1, &pushed};
    vkCreatePipelineLayout(device, &of_layout, nullptr, &layout);
    const VkPipelineShaderStageCreateInfo stages[] = {stage(VK_SHADER_STAGE_VERTEX_BIT, triangle_vert, sizeof triangle_vert), stage(VK_SHADER_STAGE_FRAGMENT_BIT, triangle_frag, sizeof triangle_frag)};
    const VkPipelineVertexInputStateCreateInfo no_vertices = {VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    const VkPipelineInputAssemblyStateCreateInfo triangles = {VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, nullptr, 0, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_FALSE};
    const VkViewport view = {0, 0, 200, 100, 0, 1};
    const VkRect2D all = {{0, 0}, {200, 100}};
    const VkPipelineViewportStateCreateInfo views = {VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, nullptr, 0, 1, &view, 1, &all};
    VkPipelineRasterizationStateCreateInfo raster = {VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    raster.lineWidth = 1;
    VkPipelineMultisampleStateCreateInfo samples = {VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    samples.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineColorBlendAttachmentState writes = {};
    writes.colorWriteMask = 15;
    VkPipelineColorBlendStateCreateInfo blend = {VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    blend.attachmentCount = 1, blend.pAttachments = &writes;
    const VkDynamicState line = VK_DYNAMIC_STATE_LINE_WIDTH;
    const VkPipelineDynamicStateCreateInfo dynamic = {VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, nullptr, 0, 1, &line};
    VkGraphicsPipelineCreateInfo info = {VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    info.stageCount = 2, info.pStages = stages, info.pVertexInputState = &no_vertices, info.pInputAssemblyState = &triangles, info.pViewportState = &views;
    info.pRasterizationState = &raster, info.pMultisampleState = &samples, info.pColorBlendState = &blend, info.pDynamicState = &dynamic, info.layout = layout, info.renderPass = pass;
    GOOD("a pipeline", vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &info, nullptr, &pipeline));
    for (const auto &one : stages) vkDestroyShaderModule(device, one.module, nullptr);
}

struct Reading { VkBuffer buffer; VkDeviceMemory memory; const u32 *pixels; };
static Reading reading(u32 size)
{
    Reading made = {};
    const VkBufferCreateInfo info = {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, nullptr, 0, size, VK_BUFFER_USAGE_TRANSFER_DST_BIT};
    vkCreateBuffer(device, &info, nullptr, &made.buffer);
    VkMemoryRequirements needs = {};
    vkGetBufferMemoryRequirements(device, made.buffer, &needs);
    static VkPhysicalDeviceMemoryProperties kinds;
    vkGetPhysicalDeviceMemoryProperties(physical, &kinds);
    u32 kind = 0;
    const u32 wanted = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    while (kind < kinds.memoryTypeCount && !(needs.memoryTypeBits >> kind & 1 && (kinds.memoryTypes[kind].propertyFlags & wanted) == wanted)) ++kind;
    const VkMemoryAllocateInfo of_memory = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, nullptr, needs.size, kind};
    vkAllocateMemory(device, &of_memory, nullptr, &made.memory);
    vkBindBufferMemory(device, made.buffer, made.memory, 0);
    vkMapMemory(device, made.memory, 0, VK_WHOLE_SIZE, 0, (void **)&made.pixels);
    return made;
}

// One picture. Tells what the acquiring or the showing answered.
static VkResult picture(const float (&colour)[4], const Reading *to)
{
    u32 index = 0;
    vkWaitForFences(device, 1, &done, VK_TRUE, ~0ull);
    if (const VkResult result = vkAcquireNextImageKHR(device, chain.chain, ~0ull, ready, VK_NULL_HANDLE, &index)) return result;
    vkResetFences(device, 1, &done);
    const VkCommandBufferBeginInfo begin = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    vkBeginCommandBuffer(commands, &begin);
    VkClearValue blue = {};
    blue.color.float32[2] = 1, blue.color.float32[3] = 1;
    const VkRenderPassBeginInfo of_pass = {VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO, nullptr, pass, chain.frames[index], {{0, 0}, chain.size}, 1, &blue};
    vkCmdBeginRenderPass(commands, &of_pass, VK_SUBPASS_CONTENTS_INLINE);
    vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    vkCmdSetLineWidth(commands, 1.0f);
    vkCmdPushConstants(commands, layout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof colour, colour);
    vkCmdDraw(commands, 3, 1, 0, 0);
    vkCmdEndRenderPass(commands);
    if (to) {
        const VkBufferImageCopy region = {0, 0, 0, {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, {0, 0, 0}, {chain.size.width, chain.size.height, 1}};
        vkCmdCopyImageToBuffer(commands, chain.images[index], VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, to->buffer, 1, &region);
    }
    vkEndCommandBuffer(commands);
    const VkPipelineStageFlags at = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    const VkSubmitInfo submit = {VK_STRUCTURE_TYPE_SUBMIT_INFO, nullptr, 1, &ready, &at, 1, &commands, 1, &drawn};
    if (const VkResult result = vkQueueSubmit(queue, 1, &submit, done)) return result;
    const VkPresentInfoKHR show = {VK_STRUCTURE_TYPE_PRESENT_INFO_KHR, nullptr, 1, &drawn, 1, &chain.chain, &index, nullptr};
    return vkQueuePresentKHR(queue, &show);
}

static u32 later(void *semaphore)
{
    Sleep(20);
    auto signal = (PFN_vkSignalSemaphore)vkGetDeviceProcAddr(device, "vkSignalSemaphore");
    const VkSemaphoreSignalInfo info = {VK_STRUCTURE_TYPE_SEMAPHORE_SIGNAL_INFO, nullptr, (VkSemaphore)semaphore, 7};
    return !signal || signal(device, &info) != VK_SUCCESS;
}
static void waiting()
{
    const VkSemaphoreTypeCreateInfo counts = {VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO, nullptr, VK_SEMAPHORE_TYPE_TIMELINE, 0};
    const VkSemaphoreCreateInfo info = {VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO, &counts};
    VkSemaphore semaphore = VK_NULL_HANDLE;
    GOOD("a semaphore that counts", vkCreateSemaphore(device, &info, nullptr, &semaphore));
    const u64 value = 7;
    const VkSemaphoreWaitInfo wait = {VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO, nullptr, 0, 1, &semaphore, &value};
    say("a wait for nothing ends with its time", vkWaitSemaphores(device, &wait, 0) == VK_TIMEOUT && vkWaitSemaphores(device, &wait, 5000000) == VK_TIMEOUT);
    HANDLE thread = CreateThread(nullptr, 0, later, semaphore, 0, nullptr);
    GOOD("another thread runs during a wait and ends it", vkWaitSemaphores(device, &wait, ~0ull));
    WaitForSingleObject(thread, 0xffffffffu);
    vkDestroySemaphore(device, semaphore, nullptr);
}

extern "C" void start()
{
    const WindowClass type = {0, (void *)DefWindowProcA, 0, 0, nullptr, nullptr, nullptr, nullptr, nullptr, "vulkan"};
    RegisterClassA(&type);
    window = CreateWindowExA(0, "vulkan", "vulkan", 0x10cf0000, 0, 0, 340, 260, nullptr, nullptr, nullptr, nullptr);
    names();
    if (!open_device()) ExitProcess(failures + 1);
    make_pipeline();
    make_chain();
    const VkSemaphoreCreateInfo plain = {VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    const VkFenceCreateInfo signalled = {VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, nullptr, VK_FENCE_CREATE_SIGNALED_BIT};
    const VkCommandPoolCreateInfo of_pool = {VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, nullptr, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, 0};
    vkCreateSemaphore(device, &plain, nullptr, &ready), vkCreateSemaphore(device, &plain, nullptr, &drawn);
    vkCreateFence(device, &signalled, nullptr, &done);
    vkCreateCommandPool(device, &of_pool, nullptr, &pool);
    const VkCommandBufferAllocateInfo of_commands = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, nullptr, pool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1};
    vkAllocateCommandBuffers(device, &of_commands, &commands);
    waiting();

    const float orange[4] = {1, 0.4f, 0, 1};
    Reading read = reading(chain.size.width * chain.size.height * 4);
    GOOD("a picture", picture(orange, &read));
    GOOD("it is finished", vkWaitForFences(device, 1, &done, VK_TRUE, ~0ull));
    const u32 across = chain.size.width;
    say("the triangle and what is behind it", read.pixels && read.pixels[2 * across + 2] == 0xffff6600 && read.pixels[95 * across + 190] == 0xff0000ff && read.pixels[150 * across + 10] == 0xff0000ff);
    bool all = true;
    for (int i = 0; i < 20; ++i) all &= picture(orange, nullptr) == VK_SUCCESS;
    say("twenty more", all);

    SetWindowPos(window, nullptr, 0, 0, 500, 300, 2 | 4);
    Message message;
    while (PeekMessageA(&message, nullptr, 0, 0, 1)) DispatchMessageA(&message);
    say("a chain of the old size is out of date", picture(orange, nullptr) == VK_ERROR_OUT_OF_DATE_KHR);
    make_chain();
    all = chain.size.width != across;
    for (int i = 0; i < 40; ++i) all &= picture(orange, nullptr) == VK_SUCCESS;
    say("pictures of the new size", all);
    vkDeviceWaitIdle(device);
    make_chain(100);
    all = true;
    for (int i = 0; i < 10; ++i) all &= picture(orange, nullptr) == VK_SUCCESS;
    say("a chain that was made smaller than its window is not out of date", all);
    vkDeviceWaitIdle(device);
    make_chain();
    vkDeviceWaitIdle(device);

    for (u32 i = 0; i < chain.count; ++i) vkDestroyFramebuffer(device, chain.frames[i], nullptr), vkDestroyImageView(device, chain.views[i], nullptr);
    vkDestroySwapchainKHR(device, chain.chain, nullptr);
    vkDestroyBuffer(device, read.buffer, nullptr), vkFreeMemory(device, read.memory, nullptr);
    vkDestroyPipeline(device, pipeline, nullptr), vkDestroyPipelineLayout(device, layout, nullptr), vkDestroyRenderPass(device, pass, nullptr);
    vkDestroyFence(device, done, nullptr), vkDestroySemaphore(device, ready, nullptr), vkDestroySemaphore(device, drawn, nullptr), vkDestroyCommandPool(device, pool, nullptr);
    vkDestroyDevice(device, &own_memory);
    vkDestroySurfaceKHR(instance, surface, nullptr);
    vkDestroyInstance(instance, &own_memory);
    say("the program's own memory functions are left alone", !asked);
    ExitProcess(failures);
}
