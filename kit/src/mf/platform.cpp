/* The start of Media Foundation, the thread for its work, and small calls. */
#include "mf.h"

#include "../window/clock.h"

#include <condition_variable>
#include <cstdlib>
#include <deque>
#include <mutex>
#include <thread>

namespace {

std::mutex &queue_lock = *new std::mutex; /* never destroyed: the thread goes on while the program ends */
std::condition_variable &arrived = *new std::condition_variable;
std::deque<std::function<void()>> &queue = *new std::deque<std::function<void()>>;

uint64_t call_here(void *object, int slot, const uint64_t *given, int count)
{
    uint64_t a[6] = {};
    for (int i = 0; i < count; ++i) a[i] = given[i];
    using Method = uint64_t (*)(void *, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
    return reinterpret_cast<Method>((*static_cast<void ***>(object))[slot])(object, a[0], a[1], a[2], a[3], a[4], a[5]);
}
void nothing(void *, const void *) {}
void start_here(void (*loop)()) { std::thread(loop).detach(); }
void wait_here(bool (*ready)())
{
    while (!ready()) {
        std::unique_lock<std::mutex> lock(queue_lock);
        arrived.wait(lock, [] { return !queue.empty(); });
    }
}
void wake_here() { arrived.notify_one(); }
const KitMfHost here = {call_here, nothing, start_here, wait_here, wake_here, std::malloc, std::free};
const KitMfHost *host = &here;

bool any_work()
{
    const std::lock_guard<std::mutex> lock(queue_lock);
    return !queue.empty();
}
void loop()
{
    for (;;) {
        host->wait(any_work);
        std::function<void()> item;
        {
            const std::lock_guard<std::mutex> lock(queue_lock);
            if (queue.empty()) continue;
            item = std::move(queue.front());
            queue.pop_front();
        }
        item();
    }
}

}

const KitMfHost *kit_mf_host(void) { return host; }
void kit_mf_use_host(const KitMfHost *other) { host = other; }

void mf::work(std::function<void()> item)
{
    static std::once_flag started;
    {
        const std::lock_guard<std::mutex> lock(queue_lock);
        queue.push_back(std::move(item));
    }
    std::call_once(started, [] { host->start(loop); });
    host->wake();
}

HRESULT WINAPI MFStartup(ULONG, DWORD) { return S_OK; }
HRESULT WINAPI MFShutdown(void) { return S_OK; }
LONGLONG WINAPI MFGetSystemTime(void) { return static_cast<LONGLONG>(kit_ticks()) * 10000; }
HRESULT WINAPI MFGetService(IUnknown *object, REFGUID service, REFIID iid, void **out)
{
    IUnknown *giver = nullptr;
    if (!object || !out) return E_POINTER;
    *out = nullptr;
    if (mf::call(object, 0, &IID_IMFGetService, &giver) || !giver) return MF_E_UNSUPPORTED_SERVICE;
    const auto result = static_cast<HRESULT>(mf::call(giver, 3, &service, &iid, out));
    return mf::call(giver, 2), result;
}
HRESULT WINAPI MFGetStrideForBitmapInfoHeader(DWORD format, DWORD width, LONG *stride)
{
    if (!stride) return E_POINTER;
    const auto wide = static_cast<LONG>(width);
    if (format == MFVideoFormat_NV12.Data1 || format == MFVideoFormat_YV12.Data1 || format == MFVideoFormat_IYUV.Data1 || format == MFVideoFormat_I420.Data1) return *stride = wide, S_OK;
    if (format == MFVideoFormat_YUY2.Data1) return *stride = (wide * 2 + 3) & ~3, S_OK;
    if (format == MFVideoFormat_RGB32.Data1 || format == MFVideoFormat_ARGB32.Data1) return *stride = -wide * 4, S_OK; /* from the bottom up, as a bitmap */
    return MF_E_INVALIDMEDIATYPE;
}
HRESULT WINAPI MFAverageTimePerFrameToFrameRate(UINT64 time, UINT32 *numerator, UINT32 *denominator)
{
    static const struct { UINT32 time, numerator, denominator; } usual[] = {{417083, 24000, 1001}, {416667, 24, 1}, {400000, 25, 1}, {333667, 30000, 1001}, {333333, 30, 1},
        {200000, 50, 1}, {166833, 60000, 1001}, {166667, 60, 1}};
    if (!numerator || !denominator) return E_POINTER;
    for (const auto &rate : usual) if (time + 1 >= rate.time && time <= rate.time + 1) return *numerator = rate.numerator, *denominator = rate.denominator, S_OK;
    UINT64 a = 10000000, b = time;
    while (b) std::swap(a %= b, b);
    return *numerator = time ? static_cast<UINT32>(10000000 / a) : 0, *denominator = time ? static_cast<UINT32>(time / a) : 1, S_OK;
}
HRESULT WINAPI MFFrameRateToAverageTimePerFrame(UINT32 numerator, UINT32 denominator, UINT64 *time)
{
    if (!time || !denominator) return E_INVALIDARG;
    return *time = numerator ? (10000000ull * denominator + numerator / 2) / numerator : 0, S_OK;
}
/* Pictures come in plain memory, so that there is no use for a device; programs do without when they get none. */
HRESULT WINAPI MFCreateDXGIDeviceManager(UINT *, IUnknown **out) { return out ? *out = nullptr, E_NOTIMPL : E_POINTER; }
HRESULT WINAPI MFCreateVideoSampleAllocatorEx(REFIID, void **out) { return out ? *out = nullptr, E_NOTIMPL : E_POINTER; }
HRESULT WINAPI MFTEnumEx(GUID, UINT32, const void *, const void *, IUnknown ***found, UINT32 *count) { return found && count ? *found = nullptr, *count = 0, S_OK : E_POINTER; }
