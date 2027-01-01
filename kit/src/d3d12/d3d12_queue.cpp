// Fences and command queues. Each queue has two threads: one gives work to Vulkan in the program's order, and holds it
// back while the queue waits for a fence; the other waits for the GPU and then signals fences.
#include "d3d12_queue.h"
#include "d3d12_replay.h"

#include <algorithm>
#include <chrono>

namespace kit12 {

// -- Fences -------------------------------------------------------------------

UINT64 FenceValue::now()
{
    std::lock_guard<std::mutex> lock(mutex);
    return value;
}

void FenceValue::signal(UINT64 to)
{
    std::vector<std::function<void()>> ready;
    {
        std::lock_guard<std::mutex> lock(mutex);
        value = to;
        auto waits = [&](const auto &event) { return event.first > to; };
        auto split = std::stable_partition(events.begin(), events.end(), waits);
        for (auto event = split; event != events.end(); ++event) ready.push_back(std::move(event->second));
        events.erase(split, events.end());
    }
    changed.notify_all();
    for (const auto &work : ready) work();
}

void FenceValue::wait(UINT64 for_value, const std::atomic<bool> *give_up)
{
    std::unique_lock<std::mutex> lock(mutex);
    changed.wait(lock, [&] { return value >= for_value || (give_up && *give_up); });
}

void FenceValue::then(UINT64 at, std::function<void()> work)
{
    {
        std::lock_guard<std::mutex> lock(mutex);
        if (value < at) {
            events.push_back({at, std::move(work)});
            return;
        }
    }
    work();
}

void FenceValue::wake()
{
    std::lock_guard<std::mutex> lock(mutex);
    changed.notify_all();
}

UINT64 Fence::GetCompletedValue() { return FAILED(device->removed.load()) ? UINT64_MAX : value->now(); }

HRESULT Fence::SetEventOnCompletion(UINT64 at, HANDLE event)
{
    if (event) value->set_event(at, event);
    else value->wait(at, nullptr);
    return S_OK;
}

HRESULT Fence::Signal(UINT64 to)
{
    value->signal(to);
    return S_OK;
}

HRESULT Device::CreateFence(UINT64 value, D3D12_FENCE_FLAGS flags, REFIID iid, void **out)
{
    if (flags & (D3D12_FENCE_FLAG_SHARED | D3D12_FENCE_FLAG_SHARED_CROSS_ADAPTER)) return unsupported("a shared fence");
    return hand_over(new Fence(this, value), iid, out);
}

// -- The queue's threads ------------------------------------------------------

Queue::Queue(Device *owner, const D3D12_COMMAND_QUEUE_DESC &from) : Child(owner), desc(from) {}

HRESULT Queue::open()
{
    {
        std::lock_guard<std::mutex> lock(device->queues_mutex);
        device->queues.push_back(this);
    }
    swap_chains = make_swap_chain_factory(this);
    first = std::thread([this] { hand_in(); });
    second = std::thread([this] { clean_up(); });
    return S_OK;
}

Queue::~Queue()
{
    {
        std::lock_guard<std::mutex> lock(mutex);
        closing = true;
        if (waiting_for) waiting_for->wake();
    }
    work_waits.notify_all();
    if (first.joinable()) first.join();
    {
        std::lock_guard<std::mutex> lock(mutex);
        work_over = true;
    }
    finish_waits.notify_all();
    if (second.joinable()) second.join();
    {
        std::lock_guard<std::mutex> lock(device->queues_mutex);
        auto &all = device->queues;
        all.erase(std::remove(all.begin(), all.end(), this), all.end());
    }
    device->collect();
    for (VkFence fence : free_fences) vkDestroyFence(device->vulkan, fence, nullptr);
    delete_swap_chain_factory(swap_chains);
}

HRESULT Queue::QueryInterface(REFIID iid, void **out)
{
    if (out && is_swap_chain_factory(iid)) {
        AddRef();
        *out = swap_chains; // it counts its references in this queue
        return S_OK;
    }
    return Child::QueryInterface(iid, out);
}

void Queue::push(std::function<void()> item)
{
    {
        std::lock_guard<std::mutex> lock(mutex);
        work.push_back(std::move(item));
    }
    work_waits.notify_all();
}

void Queue::push_numbered(std::function<void(UINT64)> item)
{
    {
        std::lock_guard<std::mutex> lock(mutex); // so that numbers and work are in the same order
        work.push_back([number = ++given, item = std::move(item)] { item(number); });
    }
    work_waits.notify_all();
}

void Queue::hand_in()
{
    std::unique_lock<std::mutex> lock(mutex);
    for (;;) {
        work_waits.wait(lock, [&] { return !work.empty() || closing; });
        if (work.empty()) return;
        std::function<void()> item = std::move(work.front());
        work.pop_front();
        lock.unlock();
        item();
        item = nullptr;
        lock.lock();
    }
}

void Queue::clean_up()
{
    std::unique_lock<std::mutex> lock(mutex);
    for (;;) {
        finish_waits.wait(lock, [&] { return !finishes.empty() || work_over; });
        if (finishes.empty()) return;
        Finish item = std::move(finishes.front());
        finishes.pop_front();
        lock.unlock();
        if (item.fence) {
            VkResult result = vkWaitForFences(device->vulkan, 1, &item.fence, VK_TRUE, UINT64_MAX);
            if (result && SUCCEEDED(device->removed.load())) device->removed = failed(result, "waiting for the GPU");
            vkResetFences(device->vulkan, 1, &item.fence);
        }
        if (item.number > finished) finished = item.number;
        if (item.work) item.work();
        item.work = nullptr;
        device->collect();
        lock.lock();
        if (item.fence) free_fences.push_back(item.fence);
    }
}

void Queue::finish_after(UINT64 number, std::function<void()> item, VkFence fence)
{
    {
        std::lock_guard<std::mutex> lock(mutex);
        finishes.push_back({number, fence, std::move(item)});
    }
    finish_waits.notify_all();
}

void Queue::submit_now(UINT64 number, VkCommandBuffer commands, VkSemaphore wait, VkSemaphore signal, std::function<void()> after)
{
    VkCommandBufferSubmitInfo buffer = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO};
    buffer.commandBuffer = commands;
    VkSemaphoreSubmitInfo before = {VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO};
    before.semaphore = wait, before.stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    VkSemaphoreSubmitInfo then = {VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO};
    then.semaphore = signal, then.stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    VkSubmitInfo2 info = {VK_STRUCTURE_TYPE_SUBMIT_INFO_2};
    info.waitSemaphoreInfoCount = wait ? 1 : 0, info.pWaitSemaphoreInfos = &before;
    info.commandBufferInfoCount = commands ? 1 : 0, info.pCommandBufferInfos = &buffer;
    info.signalSemaphoreInfoCount = signal ? 1 : 0, info.pSignalSemaphoreInfos = &then;
    VkFence fence = VK_NULL_HANDLE;
    {
        std::lock_guard<std::mutex> lock(mutex);
        if (!free_fences.empty()) fence = free_fences.back(), free_fences.pop_back();
    }
    VkFenceCreateInfo fresh = {VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkResult result = fence ? VK_SUCCESS : vkCreateFence(device->vulkan, &fresh, nullptr, &fence);
    if (!result) {
        std::lock_guard<std::mutex> lock(device->vulkan_queue_mutex);
        device->counts.submits += commands != VK_NULL_HANDLE;
        result = vkQueueSubmit2(device->vulkan_queue, 1, &info, fence);
    }
    if (result) {
        if (SUCCEEDED(device->removed.load())) device->removed = failed(result, "vkQueueSubmit2");
        if (fence) vkDestroyFence(device->vulkan, fence, nullptr);
        fence = VK_NULL_HANDLE; // so that nobody waits for it for ever
    }
    finish_after(number, std::move(after), fence);
}

void Queue::submit(const std::function<void(Submission *)> &record, std::function<void()> after)
{
    device->do_first_work();
    Submission *submission = device->take_submission();
    VkCommandBufferBeginInfo begin = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(submission->commands, &begin);
    full_barrier(submission->commands);
    record(submission);
    full_barrier(submission->commands);
    VkResult result = vkEndCommandBuffer(submission->commands);
    if (result) failed(result, "vkEndCommandBuffer");
    push_numbered([this, submission, after = std::move(after)](UINT64 number) {
        for (const Submission::Step &step : submission->steps) {
            // The rest of the list needs what the CPU makes of this part, so the queue waits for it.
            VkCommandBufferSubmitInfo buffer = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO};
            buffer.commandBuffer = step.commands;
            VkSubmitInfo2 info = {VK_STRUCTURE_TYPE_SUBMIT_INFO_2};
            info.commandBufferInfoCount = 1, info.pCommandBufferInfos = &buffer;
            VkFenceCreateInfo fresh = {VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
            VkFence fence = VK_NULL_HANDLE;
            VkResult result = vkCreateFence(device->vulkan, &fresh, nullptr, &fence);
            if (!result) {
                std::lock_guard<std::mutex> lock(device->vulkan_queue_mutex);
                ++device->counts.submits;
                result = vkQueueSubmit2(device->vulkan_queue, 1, &info, fence);
            }
            if (!result) result = vkWaitForFences(device->vulkan, 1, &fence, VK_TRUE, UINT64_MAX);
            vkDestroyFence(device->vulkan, fence, nullptr);
            if (result && SUCCEEDED(device->removed.load())) device->removed = failed(result, "a part of a command list");
            step.then();
        }
        submit_now(number, submission->commands, VK_NULL_HANDLE, VK_NULL_HANDLE, [this, submission, after] {
            submission->settle_times(device->vulkan);
            if (after) after();
            device->give_submission(submission);
        });
    });
}

void Queue::call(std::function<void(UINT64)> item)
{
    push_numbered(std::move(item));
}

void Queue::wait_idle()
{
    std::mutex done_mutex;
    std::condition_variable done_waits;
    bool is_done = false;
    push([&] {
        finish_after(given, [&] {
            std::lock_guard<std::mutex> lock(done_mutex);
            is_done = true;
            done_waits.notify_all();
        });
    });
    std::unique_lock<std::mutex> lock(done_mutex);
    done_waits.wait(lock, [&] { return is_done; });
}

// -- What the program calls ---------------------------------------------------

HRESULT Device::CreateCommandQueue(const D3D12_COMMAND_QUEUE_DESC *desc, REFIID iid, void **out)
{
    if (!desc || !out) return E_INVALIDARG;
    if (desc->Type != D3D12_COMMAND_LIST_TYPE_DIRECT && desc->Type != D3D12_COMMAND_LIST_TYPE_COMPUTE && desc->Type != D3D12_COMMAND_LIST_TYPE_COPY)
        return invalid("a command queue of type %d", (int)desc->Type);
    D3D12_COMMAND_QUEUE_DESC full = *desc;
    if (!full.NodeMask) full.NodeMask = 1;
    Queue *queue = new Queue(this, full);
    HRESULT hr = queue->open();
    if (FAILED(hr)) return queue->Release(), hr;
    return hand_over(queue, iid, out);
}

void Queue::ExecuteCommandLists(UINT count, ID3D12CommandList *const *lists)
{
    std::vector<CommandList *> ready;
    for (UINT i = 0; i < count; ++i) {
        CommandList *list = lists[i] ? command_list(lists[i]) : nullptr;
        // Windows removes the device for this. It is a mistake in the program, which would otherwise show up as a missing picture.
        if (!list || !list->can_run() || list->type != desc.Type) {
            report("ExecuteCommandLists got a list that %s", !list || !list->can_run() ? "is not closed, or that failed to close" : "is of another type than the queue");
            device->removed = DXGI_ERROR_INVALID_CALL;
            return;
        }
        ready.push_back(list);
    }
    if (ready.empty()) return;
    submit([&](Submission *submission) {
        for (CommandList *list : ready) {
            Replay replay(device, submission);
            list->run(replay);
            replay.finish();
            full_barrier(submission->commands);
        }
    });
}

HRESULT Queue::Signal(ID3D12Fence *fence, UINT64 to)
{
    if (!fence) return E_INVALIDARG;
    push([this, value = static_cast<Fence *>(fence)->value, to, after = given.load()] {
        finish_after(after, [value, to] { value->signal(to); });
    });
    return S_OK;
}

HRESULT Queue::Wait(ID3D12Fence *fence, UINT64 for_value)
{
    if (!fence) return E_INVALIDARG;
    push([this, value = static_cast<Fence *>(fence)->value, for_value] {
        {
            std::lock_guard<std::mutex> lock(mutex);
            waiting_for = value;
        }
        value->wait(for_value, &closing);
        std::lock_guard<std::mutex> lock(mutex);
        waiting_for = nullptr;
    });
    return S_OK;
}

void Queue::UpdateTileMappings(ID3D12Resource *, UINT, const D3D12_TILED_RESOURCE_COORDINATE *, const D3D12_TILE_REGION_SIZE *, ID3D12Heap *, UINT,
    const D3D12_TILE_RANGE_FLAGS *, const UINT *, const UINT *, D3D12_TILE_MAPPING_FLAGS)
{
    unsupported("ID3D12CommandQueue::UpdateTileMappings"); // no program gets a reserved resource to call it for
}
void Queue::CopyTileMappings(ID3D12Resource *, const D3D12_TILED_RESOURCE_COORDINATE *, ID3D12Resource *, const D3D12_TILED_RESOURCE_COORDINATE *,
    const D3D12_TILE_REGION_SIZE *, D3D12_TILE_MAPPING_FLAGS)
{
    unsupported("ID3D12CommandQueue::CopyTileMappings");
}

} // namespace kit12
