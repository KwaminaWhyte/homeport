// Vulkan for 64-bit programs: vulkan-1.dll, which is MoltenVK with the kit's windows (kit/src/vulkan). Khronos' structures are laid out
// alike on both systems and hold the program's own addresses, so a call only changes its convention. What is more than that: functions
// of the program, waits for the GPU, during which its other threads run, and memory functions of the program's own, which stay unused.
#include "bridge64.h"
#include "threads64.h"
#include "../../kit/src/vulkan/kit_vulkan.h"
#include "../../kit/src/window/clock.h"

#include <cstdio>
#include <memory>

namespace {

using Handle = void *;
using Address = void *;
struct Allocator { uint64_t of_the_program; }; // Vulkan says when it is called, not that it is: the Mac's own memory does

template <class T> T real(T value) { return value; }
void *real(Allocator) { return nullptr; }

// Messages can come from threads of MoltenVK's own, where no code of the program can run.
thread_local int inside;
struct Inside { Inside() { ++inside; } ~Inside() { --inside; } };

const char *const names[] = {
#define VK(name, ...) #name,
#include "vulkan64.inc"
#undef VK
};
const char places[std::size(names)] = {};

template <class F> F *function(const char *name)
{
    void *f = kit_vulkan_function(name);
    if (!f) guest_stop64("%s is not in this Mac's Vulkan", name);
    return reinterpret_cast<F *>(f);
}
template <int Number, class R, class... A> void any(Cpu64 *c, uint64_t)
{
    static auto *const f = function<R(decltype(real(std::declval<A>()))...)>(names[Number]);
    Inside now;
    call_function64(c, static_cast<R (*)(A...)>([](A... arguments) -> R { return f(real(arguments)...); }));
}

// -- What the program wants to be told -------------------------------------------

struct Listener { uint64_t function, data; };
// The same one for the same function and data, and never destroyed: a message may still be on its way.
Listener *listener(uint64_t function, uint64_t data)
{
    static auto &all = *new std::vector<std::unique_ptr<Listener>>;
    for (auto &one : all) if (one->function == function && one->data == data) return one.get();
    all.emplace_back(new Listener{function, data});
    return all.back().get();
}
uint32_t message(uint32_t severity, uint32_t types, const void *data, void *to)
{
    const Listener *one = static_cast<Listener *>(to);
    if (!inside || !one->function) return 0;
    const uint64_t words[] = {severity, types, reinterpret_cast<uint64_t>(data), one->data};
    return static_cast<uint32_t>(guest_callback64(one->function, words, 4).whole);
}
uint32_t report(uint32_t flags, int32_t type, uint64_t object, size_t location, int32_t code, const char *prefix, const char *text, void *to)
{
    const Listener *one = static_cast<Listener *>(to);
    if (!inside || !one->function) return 0;
    const uint64_t words[] = {flags, static_cast<uint32_t>(type), object, location, static_cast<uint32_t>(code), reinterpret_cast<uint64_t>(prefix), reinterpret_cast<uint64_t>(text), one->data};
    return static_cast<uint32_t>(guest_callback64(one->function, words, 8).whole);
}

enum : uint32_t { REPORT_INFO = 1000011000, MESSENGER_INFO = 1000128004, LAYER_SETTINGS = 1000496000 };
struct Link { uint32_t type; const void *next; };
struct MessengerInfo { Link link; uint32_t flags, severities, types; const void *function, *data; };
struct ReportInfo { Link link; uint32_t flags; const void *function, *data; };
struct LayerSettings { Link link; uint32_t count; const void *settings; };
struct InstanceInfo { Link link; uint32_t flags; const void *application; uint32_t layer_count; const void *layers; uint32_t extension_count; const void *extensions; };
static_assert(sizeof(MessengerInfo) == 48 && sizeof(ReportInfo) == 40 && sizeof(LayerSettings) == 32 && sizeof(InstanceInfo) == 64);

template <class T> T with_listener(const T &info, const void *mine)
{
    T changed = info;
    changed.data = listener(reinterpret_cast<uint64_t>(info.function), reinterpret_cast<uint64_t>(info.data));
    changed.function = mine;
    return changed;
}
MessengerInfo ours(const MessengerInfo &info) { return with_listener(info, reinterpret_cast<const void *>(&message)); }
ReportInfo ours(const ReportInfo &info) { return with_listener(info, reinterpret_cast<const void *>(&report)); }
LayerSettings ours(const LayerSettings &info) { return info; }

// A chain is the program's and stays as it is. A copy has what MoltenVK looks at; the rest is for Khronos' layers, which are not here.
struct Chain {
    std::vector<std::shared_ptr<void>> kept;
    const void *first = nullptr;
    const void **end = &first;
    template <class T> void add(const Link *link)
    {
        auto copy = std::make_shared<T>(ours(*reinterpret_cast<const T *>(link)));
        copy->link.next = nullptr;
        *end = copy.get(), end = &copy->link.next;
        kept.push_back(copy);
    }
    explicit Chain(const void *next)
    {
        for (auto *link = static_cast<const Link *>(next); link; link = static_cast<const Link *>(link->next)) {
            if (link->type == MESSENGER_INFO) add<MessengerInfo>(link);
            else if (link->type == REPORT_INFO) add<ReportInfo>(link);
            else if (link->type == LAYER_SETTINGS) add<LayerSettings>(link);
        }
    }
};

int32_t own_vkCreateInstance(const InstanceInfo *info, uint64_t, void **instance)
{
    static auto *const f = function<int32_t(const InstanceInfo *, void *, void **)>("vkCreateInstance");
    const Chain chain(info->link.next);
    InstanceInfo changed = *info;
    changed.link.next = chain.first;
    Inside now;
    return f(&changed, nullptr, instance);
}
template <class T> int32_t listen(const char *name, void *instance, const T *info, uint64_t *out)
{
    auto *const f = function<int32_t(void *, const T *, void *, uint64_t *)>(name);
    T changed = ours(*info);
    changed.link.next = nullptr;
    return f(instance, &changed, nullptr, out);
}
int32_t own_vkCreateDebugUtilsMessengerEXT(void *instance, const MessengerInfo *info, uint64_t, uint64_t *out) { return listen("vkCreateDebugUtilsMessengerEXT", instance, info, out); }
int32_t own_vkCreateDebugReportCallbackEXT(void *instance, const ReportInfo *info, uint64_t, uint64_t *out) { return listen("vkCreateDebugReportCallbackEXT", instance, info, out); }

// The functions that a program gets here are other entries of the bridge, by the same names.
uint64_t address(void *instance, void *device, const char *name)
{
    return name && kit_vulkan_has(instance, device, name) ? bridge_address64(name) : 0;
}
uint64_t own_vkGetInstanceProcAddr(void *instance, const char *name) { return address(instance, nullptr, name); }
uint64_t own_vkGetDeviceProcAddr(void *device, const char *name) { return device ? address(nullptr, device, name) : 0; }

// -- Waiting for the GPU ----------------------------------------------------------

enum : int32_t { TIMEOUT = 2 };

// What the GPU waits for may come from another thread of the program, so they run meanwhile. A short wait inside MoltenVK comes first: most
// are over by then, and it ends when the GPU does, not a millisecond later. The GPU works in real time, which a virtual clock would run
// ahead of, so with one that first wait is long.
template <class F> int32_t wait_for_gpu(F wait, uint64_t nanoseconds, const char *what)
{
    const int32_t first = wait(std::min<uint64_t>(nanoseconds, kit_clock_is_virtual() ? 2000000000 : 1000000));
    if (first != TIMEOUT || !nanoseconds) return first;
    int32_t result = TIMEOUT;
    const uint64_t milliseconds = nanoseconds / 1000000;
    guest_waits_outside(true);
    guest_wait([&] { return (result = wait(0)) != TIMEOUT; }, milliseconds < INFINITE ? static_cast<uint32_t>(milliseconds) : INFINITE, {what});
    guest_waits_outside(false);
    return result;
}
int32_t own_vkWaitForFences(void *device, uint32_t count, const void *fences, uint32_t all, uint64_t nanoseconds)
{
    static auto *const f = function<int32_t(void *, uint32_t, const void *, uint32_t, uint64_t)>("vkWaitForFences");
    return wait_for_gpu([=](uint64_t time) { return f(device, count, fences, all, time); }, nanoseconds, "a fence of Vulkan");
}
int32_t own_vkWaitSemaphores(void *device, const void *info, uint64_t nanoseconds)
{
    static auto *const f = function<int32_t(void *, const void *, uint64_t)>("vkWaitSemaphores");
    return wait_for_gpu([=](uint64_t time) { return f(device, info, time); }, nanoseconds, "a semaphore of Vulkan");
}
int32_t own_vkWaitSemaphoresKHR(void *device, const void *info, uint64_t nanoseconds) { return own_vkWaitSemaphores(device, info, nanoseconds); }

int32_t own_vkQueuePresentKHR(void *queue, const void *info)
{
    static auto *const f = function<int32_t(void *, const void *)>("vkQueuePresentKHR");
    int32_t result;
    {
        Inside now;
        result = f(queue, info);
    }
    kit_pace_rest(result >= 0);
    return result;
}

} // namespace

enum { VK_FIRST = __COUNTER__ + 1 }; // each call counts twice: its name and its place

BRIDGE_TABLE64(guest_vulkan64) {
    OWN64(vkCreateInstance), OWN64(vkCreateDebugUtilsMessengerEXT), OWN64(vkCreateDebugReportCallbackEXT), OWN64(vkGetInstanceProcAddr), OWN64(vkGetDeviceProcAddr),
    OWN64(vkWaitForFences), OWN64(vkWaitSemaphores), OWN64(vkWaitSemaphoresKHR), OWN64(vkQueuePresentKHR),
#define VK(name, ...) {#name, any<(__COUNTER__ - VK_FIRST) / 2, __VA_ARGS__>, &places[(__COUNTER__ - VK_FIRST) / 2]},
#include "vulkan64.inc"
#undef VK
    {nullptr, nullptr, nullptr},
};
