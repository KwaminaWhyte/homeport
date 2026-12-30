// The pipelines of a program, kept on disk from one start to the next: Application Support/<program>/pipelines-12.bin.
#ifndef KIT_D3D12_KEPT_H
#define KIT_D3D12_KEPT_H

#include "d3d12_private.h"

namespace kit12 {

class Kept {
public:
    Kept();
    ~Kept(); // saves what is not saved yet: before the cache goes
    std::vector<uint8_t> read(const VkPhysicalDeviceProperties &gpu); // empty when there is nothing good
    void drop(const char *why);
    void watch(VkDevice device, VkPipelineCache cache); // from now on what is added is saved, by a thread of its own
    void added();

private:
    static constexpr uint64_t MOST = 256ull << 20;
    void save_when_quiet();
    void save();

    std::string path; // empty: nowhere to keep it
    std::vector<uint8_t> head; // what the file must begin with
    VkDevice vulkan = VK_NULL_HANDLE;
    VkPipelineCache from = VK_NULL_HANDLE;
    std::mutex mutex;
    std::condition_variable changed;
    uint64_t count = 0, saved = 0;
    size_t on_disk = 0; // so many bytes: when there are no more, nothing is new
    bool over = false, told = false;
    std::thread saver;
};

} // namespace kit12
#endif
