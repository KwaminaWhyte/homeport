// The kit's Direct3D 12: fences, command queues, command allocators and command lists.
#ifndef KIT_D3D12_QUEUE_H
#define KIT_D3D12_QUEUE_H

#include "d3d12_objects.h"

namespace kit12 {

// The value of a fence. It lives on while a queue still has to signal it.
class FenceValue {
public:
    explicit FenceValue(UINT64 start) : value(start) {}
    UINT64 now();
    void signal(UINT64 to);
    void wait(UINT64 for_value, const std::atomic<bool> *give_up); // from the queue's thread or the program's
    void set_event(UINT64 at, HANDLE event) { then(at, [event] { SetEvent(event); }); }
    void then(UINT64 at, std::function<void()> work); // at once when it has been reached
    void wake();

private:
    std::mutex mutex;
    std::condition_variable changed;
    UINT64 value;
    std::vector<std::pair<UINT64, std::function<void()>>> events;
};

class Fence final : public Child<ID3D12Fence> {
public:
    Fence(Device *owner, UINT64 start) : Child(owner), value(std::make_shared<FenceValue>(start)) {}
    UINT64 STDMETHODCALLTYPE GetCompletedValue() override;
    HRESULT STDMETHODCALLTYPE SetEventOnCompletion(UINT64 at, HANDLE event) override;
    HRESULT STDMETHODCALLTYPE Signal(UINT64 to) override;
    const std::shared_ptr<FenceValue> value;

protected:
    bool answers(REFIID iid) const override { return iid == IID_ID3D12Pageable || Child::answers(iid); }
};

// Memory for recorded commands: it only grows until all of it is given back.
class Arena {
public:
    void *take(size_t size);
    template <class T> T *copy(const T *from, size_t count)
    {
        static_assert(std::is_trivially_copyable_v<T>);
        T *to = static_cast<T *>(take(sizeof(T) * count));
        if (count) memcpy(static_cast<void *>(to), from, sizeof(T) * count);
        return to;
    }
    void clear() { block = used = 0; }

private:
    static constexpr size_t BLOCK = 0x10000;
    std::vector<std::pair<std::unique_ptr<uint8_t[]>, size_t>> blocks;
    size_t block = 0, used = 0;
};

class CommandAllocator final : public Child<ID3D12CommandAllocator> {
public:
    CommandAllocator(Device *owner, D3D12_COMMAND_LIST_TYPE of) : Child(owner), type(of) {}
    HRESULT STDMETHODCALLTYPE Reset() override;
    const D3D12_COMMAND_LIST_TYPE type;
    bool recording = false; // by one of its lists

protected:
    bool answers(REFIID iid) const override { return iid == IID_ID3D12Pageable || Child::answers(iid); }
};

class Replay; // d3d12_replay.h

// A recorded command. Command lists keep what the program asked for, and ExecuteCommandLists turns it into Vulkan's
// commands: only then is it known what the descriptors hold, and a list can be handed in again.
struct Command {
    void (*run)(Replay &, const void *);
    Command *next;
};

class CommandList;
ID3D12GraphicsCommandList *new_closed_list(Device *device, D3D12_COMMAND_LIST_TYPE type); // which Reset opens

class Queue final : public Child<ID3D12CommandQueue> {
public:
    Queue(Device *owner, const D3D12_COMMAND_QUEUE_DESC &from);
    ~Queue() override;
    HRESULT open();
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override;
    void STDMETHODCALLTYPE UpdateTileMappings(ID3D12Resource *, UINT, const D3D12_TILED_RESOURCE_COORDINATE *, const D3D12_TILE_REGION_SIZE *,
        ID3D12Heap *, UINT, const D3D12_TILE_RANGE_FLAGS *, const UINT *, const UINT *, D3D12_TILE_MAPPING_FLAGS) override;
    void STDMETHODCALLTYPE CopyTileMappings(ID3D12Resource *, const D3D12_TILED_RESOURCE_COORDINATE *, ID3D12Resource *,
        const D3D12_TILED_RESOURCE_COORDINATE *, const D3D12_TILE_REGION_SIZE *, D3D12_TILE_MAPPING_FLAGS) override;
    void STDMETHODCALLTYPE ExecuteCommandLists(UINT count, ID3D12CommandList *const *lists) override;
    void STDMETHODCALLTYPE SetMarker(UINT, const void *, UINT) override {} // only debuggers show these three
    void STDMETHODCALLTYPE BeginEvent(UINT, const void *, UINT) override {}
    void STDMETHODCALLTYPE EndEvent() override {}
    HRESULT STDMETHODCALLTYPE Signal(ID3D12Fence *fence, UINT64 value) override;
    HRESULT STDMETHODCALLTYPE Wait(ID3D12Fence *fence, UINT64 value) override;
    HRESULT STDMETHODCALLTYPE GetTimestampFrequency(UINT64 *frequency) override;
    HRESULT STDMETHODCALLTYPE GetClockCalibration(UINT64 *gpu, UINT64 *cpu) override;
    D3D12_COMMAND_QUEUE_DESC STDMETHODCALLTYPE GetDesc() override { return desc; }

    UINT64 handed_in() const { return given; }  // the number of the last submission the program made
    UINT64 done() const { return finished; }    // and of the last one the GPU has finished
    // Hands in the commands that record puts into a submission. after runs once the GPU has done them.
    void submit(const std::function<void(Submission *)> &record, std::function<void()> after = {});
    // Runs work in the queue's order, on its thread. The work must call submit_now once with the number it gets.
    void call(std::function<void(UINT64)> work);
    void submit_now(UINT64 number, VkCommandBuffer commands, VkSemaphore wait, VkSemaphore signal, std::function<void()> after);
    void wait_idle();

    const D3D12_COMMAND_QUEUE_DESC desc;

protected:
    bool answers(REFIID iid) const override { return iid == IID_ID3D12Pageable || Child::answers(iid); }

private:
    struct Finish { UINT64 number; VkFence fence; std::function<void()> work; }; // work for when submission <number> is done
    void push(std::function<void()> work);
    void push_numbered(std::function<void(UINT64)> work); // with the number of a new submission
    void hand_in();  // the thread that gives work to Vulkan in order
    void clean_up(); // the thread that waits for the GPU
    void finish_after(UINT64 number, std::function<void()> work, VkFence fence = VK_NULL_HANDLE);

    // One for each submission under way. A timeline semaphore would do in Vulkan, but MoltenVK's is signalled inside Metal's
    // command buffer, which still uses its resources for a moment after that.
    std::vector<VkFence> free_fences;
    std::atomic<UINT64> given{0}, finished{0};
    std::atomic<bool> closing{false};
    std::mutex mutex;
    std::condition_variable work_waits, finish_waits;
    std::deque<std::function<void()>> work;
    std::deque<Finish> finishes;
    std::shared_ptr<FenceValue> waiting_for;
    bool work_over = false;
    std::thread first, second;
    IUnknown *swap_chains = nullptr; // makes swap chains for DXGI
};

} // namespace kit12
#endif
