// Queries: how many samples were drawn, and when the GPU came to a place. A heap keeps its results in a buffer, and
// ResolveQueryData copies from there.
//
// Vulkan ends a query with the pass that it began in, and Direct3D lets one go on over many. So the draws between two events
// are a part of their own, counted by a query of the submission, and a compute shader adds up the parts of each query.
#include "d3d12_replay.h"
#include "d3d12_helper_shaders.h"

#include <algorithm>

namespace kit12 {

// -- Memory and compute shaders of the layer's own ----------------------------

constexpr VkDeviceSize SCRATCH_BLOCK = 0x40000;

bool take_scratch(Device *device, Submission *submission, VkDeviceSize size, Scratch *out)
{
    size = (size + 255) & ~(VkDeviceSize)255; // a storage buffer may start there on every GPU
    for (Submission::Block &block : submission->scratch) {
        if (block.size - block.used < size) continue;
        *out = {block.buffer, block.used, block.mapped + block.used};
        block.used += size;
        return true;
    }
    Submission::Block block = {};
    VkBufferCreateInfo info = {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    info.size = block.size = std::max(size, SCRATCH_BLOCK);
    info.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT;
    VkResult result = vkCreateBuffer(device->vulkan, &info, nullptr, &block.buffer);
    void *mapped = nullptr;
    if (!result) result = device->give_memory(block.buffer, VK_NULL_HANDLE, true, &block.memory, &mapped, false);
    if (result) {
        vkDestroyBuffer(device->vulkan, block.buffer, nullptr), vkFreeMemory(device->vulkan, block.memory, nullptr);
        return failed(result, "memory for queries"), false;
    }
    block.mapped = static_cast<uint8_t *>(mapped), block.used = size;
    submission->scratch.push_back(block);
    *out = {block.buffer, 0, block.mapped};
    return true;
}

Helpers::~Helpers()
{
    if (!vulkan) return;
    for (VkPipeline pipeline : pipelines) vkDestroyPipeline(vulkan, pipeline, nullptr);
    vkDestroyPipelineLayout(vulkan, layout, nullptr);
    vkDestroyDescriptorSetLayout(vulkan, set, nullptr);
}

VkPipeline Helpers::pipeline(Device *device, Which which)
{
    std::lock_guard<std::mutex> lock(mutex);
    if (pipelines[which]) return pipelines[which];
    vulkan = device->vulkan;
    if (!layout) {
        VkDescriptorSetLayoutBinding bindings[3];
        for (uint32_t i = 0; i < 3; ++i) bindings[i] = {i, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr};
        VkDescriptorSetLayoutCreateInfo set_info = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        set_info.bindingCount = 3, set_info.pBindings = bindings;
        vkCreateDescriptorSetLayout(vulkan, &set_info, nullptr, &set);
        const VkPushConstantRange numbers = {VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(uint32_t) * NUMBERS};
        VkPipelineLayoutCreateInfo info = {VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        info.setLayoutCount = 1, info.pSetLayouts = &set, info.pushConstantRangeCount = 1, info.pPushConstantRanges = &numbers;
        vkCreatePipelineLayout(vulkan, &info, nullptr, &layout);
    }
    VkShaderModuleCreateInfo code = {VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    code.codeSize = which == SUM ? sizeof helper_sum : sizeof helper_counted, code.pCode = which == SUM ? helper_sum : helper_counted;
    VkComputePipelineCreateInfo info = {VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
    info.layout = layout, info.stage = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};
    info.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT, info.stage.pName = "main";
    VkResult result = vkCreateShaderModule(vulkan, &code, nullptr, &info.stage.module);
    if (!result) result = vkCreateComputePipelines(vulkan, device->pipeline_cache, 1, &info, nullptr, &pipelines[which]);
    vkDestroyShaderModule(vulkan, info.stage.module, nullptr);
    if (result) failed(result, "a compute shader of the layer's own");
    return pipelines[which];
}

bool Replay::help(Helpers::Which which, const VkDescriptorBufferInfo (&buffers)[3], const uint32_t (&numbers)[Helpers::NUMBERS])
{
    VkPipeline helper = device->helpers.pipeline(device, which);
    VkDescriptorSet set = helper ? take_set(device, submission, device->helpers.set) : VK_NULL_HANDLE;
    if (!set) return false;
    VkWriteDescriptorSet write = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    write.dstSet = set, write.descriptorCount = 3, write.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    VkWriteDescriptorSet writes[3] = {write, write, write};
    for (uint32_t i = 0; i < 3; ++i) writes[i].dstBinding = i, writes[i].descriptorCount = 1, writes[i].pBufferInfo = &buffers[i];
    vkUpdateDescriptorSets(device->vulkan, 3, writes, 0, nullptr);
    full_barrier(commands);
    vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_COMPUTE, helper);
    vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_COMPUTE, device->helpers.layout, 0, 1, &set, 0, nullptr);
    vkCmdPushConstants(commands, device->helpers.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof numbers, numbers);
    vkCmdDispatch(commands, (numbers[0] + 63) / 64, 1, 1); // the first number is how many there are to do
    full_barrier(commands);
    // What the program has bound for its own dispatches has to be bound again.
    bound[1] = VK_NULL_HANDLE;
    for (bool &dirty : arguments[1].dirty) dirty = true;
    arguments[0].constants_dirty = arguments[1].constants_dirty = true;
    return true;
}

// -- Heaps --------------------------------------------------------------------

HRESULT QueryHeap::open()
{
    if (of_times()) return times.resize(desc.Count), S_OK;
    VkBufferCreateInfo info = {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    info.size = (VkDeviceSize)desc.Count * 8;
    info.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    VkResult result = vkCreateBuffer(device->vulkan, &info, nullptr, &buffer);
    if (!result) result = device->give_memory(buffer, VK_NULL_HANDLE, false, &memory, nullptr);
    if (result) return failed(result, "a heap of queries");
    device->before_next(buffer, [made = buffer](VkCommandBuffer commands) { vkCmdFillBuffer(commands, made, 0, VK_WHOLE_SIZE, 0); });
    return S_OK;
}

QueryHeap::~QueryHeap()
{
    if (!buffer) return;
    device->forget(buffer);
    device->retire([vulkan = device->vulkan, old = buffer, old_memory = memory] {
        vkDestroyBuffer(vulkan, old, nullptr);
        vkFreeMemory(vulkan, old_memory, nullptr);
    });
}

HRESULT Device::CreateQueryHeap(const D3D12_QUERY_HEAP_DESC *desc, REFIID iid, void **out)
{
    if (out) *out = nullptr;
    if (!desc || !desc->Count || desc->Count > 1u << 24) return invalid("CreateQueryHeap got no description, or one of no queries");
    switch (desc->Type) {
    case D3D12_QUERY_HEAP_TYPE_OCCLUSION: case D3D12_QUERY_HEAP_TYPE_TIMESTAMP: case D3D12_QUERY_HEAP_TYPE_COPY_QUEUE_TIMESTAMP: break;
    case D3D12_QUERY_HEAP_TYPE_PIPELINE_STATISTICS: return unsupported("a heap of queries for pipeline statistics"); // Metal does not count them
    case D3D12_QUERY_HEAP_TYPE_SO_STATISTICS: return unsupported("a heap of queries for stream output");
    default: return invalid("a heap of queries of type %d", (int)desc->Type);
    }
    QueryHeap *heap = new QueryHeap(this, *desc);
    HRESULT hr = heap->open();
    if (FAILED(hr)) return heap->Release(), hr;
    return hand_over(heap, iid, out);
}

// -- Recording ----------------------------------------------------------------

QueryHeap *CommandList::queries(ID3D12QueryHeap *from, D3D12_QUERY_TYPE type, UINT first, UINT count, const char *call)
{
    if (!from) return refuse(invalid("%s without a heap of queries", call)), nullptr;
    QueryHeap *heap = static_cast<QueryHeap *>(from);
    if (heap->of_times() ? type != D3D12_QUERY_TYPE_TIMESTAMP : type != D3D12_QUERY_TYPE_OCCLUSION && type != D3D12_QUERY_TYPE_BINARY_OCCLUSION)
        return refuse(invalid("%s with queries of type %d in a heap of type %d", call, (int)type, (int)heap->desc.Type)), nullptr;
    if (first > heap->desc.Count || count > heap->desc.Count - first) return refuse(invalid("%s of query %u in a heap of %u", call, first + count - 1, heap->desc.Count)), nullptr;
    keep(heap);
    return heap;
}

void CommandList::BeginQuery(ID3D12QueryHeap *from, D3D12_QUERY_TYPE type, UINT index)
{
    if (!can(DRAWS, "BeginQuery")) return;
    if (type == D3D12_QUERY_TYPE_TIMESTAMP) return refuse(invalid("BeginQuery for a time, which has an end only"));
    if (QueryHeap *heap = queries(from, type, index, 1, "BeginQuery"))
        record([=, any = type == D3D12_QUERY_TYPE_BINARY_OCCLUSION](Replay &replay) { replay.begin_query(heap, index, any); });
}

void CommandList::EndQuery(ID3D12QueryHeap *from, D3D12_QUERY_TYPE type, UINT index)
{
    if (!can(type == D3D12_QUERY_TYPE_TIMESTAMP ? DRAWS | COMPUTES | COPIES : DRAWS, "EndQuery")) return;
    if (QueryHeap *heap = queries(from, type, index, 1, "EndQuery")) {
        if (type == D3D12_QUERY_TYPE_TIMESTAMP) record([=](Replay &replay) { replay.take_time(heap, index); });
        else record([=](Replay &replay) { replay.end_query(heap, index); });
    }
}

void CommandList::ResolveQueryData(ID3D12QueryHeap *from, D3D12_QUERY_TYPE type, UINT first, UINT count, ID3D12Resource *to, UINT64 offset)
{
    if (!can(DRAWS | COMPUTES | COPIES, "ResolveQueryData")) return;
    QueryHeap *heap = queries(from, type, first, count, "ResolveQueryData");
    if (!heap || !count) return;
    const Ref target = ref_of(to);
    if (!target.backing || !target.backing->is_buffer() || offset % 8 || offset > target.backing->desc.Width || (UINT64)count * 8 > target.backing->desc.Width - offset)
        return refuse(invalid("ResolveQueryData needs a buffer with room for %u results at a multiple of 8 bytes", count));
    record([=](Replay &replay) { replay.resolve_queries(heap, first, count, target, offset); });
}

// -- Replaying ----------------------------------------------------------------

// The number of a fresh query of the submission. Its pool is made ready before the commands run.
static uint32_t fresh_query(Device *device, Submission *submission, bool times)
{
    Submission::Queries &queries = submission->queries[times];
    if (queries.used == queries.pools.size() * QUERIES_IN_POOL) {
        VkQueryPoolCreateInfo info = {VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
        info.queryType = times ? VK_QUERY_TYPE_TIMESTAMP : VK_QUERY_TYPE_OCCLUSION, info.queryCount = QUERIES_IN_POOL;
        VkQueryPool pool = VK_NULL_HANDLE;
        VkResult result = vkCreateQueryPool(device->vulkan, &info, nullptr, &pool);
        if (result) return failed(result, "vkCreateQueryPool"), UINT32_MAX;
        vkResetQueryPool(device->vulkan, pool, 0, QUERIES_IN_POOL);
        queries.pools.push_back(pool);
    }
    return queries.used++;
}

void Replay::begin_query(QueryHeap *heap, UINT index, bool any)
{
    end_part();
    active.push_back({heap, index, submission->queries[0].used, 0, any});
}

void Replay::end_query(QueryHeap *heap, UINT index)
{
    end_part();
    auto found = std::find_if(active.begin(), active.end(), [&](const Query &one) { return one.heap == heap && one.index == index; });
    if (found == active.end()) return report("a query was ended that had not begun in the same command list");
    Query ended = *found;
    active.erase(found);
    ended.parts = submission->queries[0].used - ended.first;
    over[{heap, index}] = ended;
}

// The draws from here on are counted for the queries that are active, if there are any.
void Replay::begin_part()
{
    if (active.empty() || part != UINT32_MAX) return;
    part = fresh_query(device, submission, false);
    const bool exact = std::any_of(active.begin(), active.end(), [](const Query &one) { return !one.any; });
    if (part != UINT32_MAX) vkCmdBeginQuery(commands, submission->queries[0].pools[part / QUERIES_IN_POOL], part % QUERIES_IN_POOL, exact ? VK_QUERY_CONTROL_PRECISE_BIT : 0);
}

void Replay::end_part()
{
    if (part != UINT32_MAX) vkCmdEndQuery(commands, submission->queries[0].pools[part / QUERIES_IN_POOL], part % QUERIES_IN_POOL);
    part = UINT32_MAX;
}

void Replay::take_time(QueryHeap *heap, UINT index)
{
    before_copy(); // Apple's GPUs only know when a pass began and ended
    const uint32_t query = fresh_query(device, submission, true);
    if (query == UINT32_MAX) return;
    vkCmdWriteTimestamp2(commands, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, submission->queries[1].pools[query / QUERIES_IN_POOL], query % QUERIES_IN_POOL);
    submission->times.push_back({heap, index, 0, query, nullptr});
    // MoltenVK writes the time when Metal's encoder ends, and that only when work of another kind follows. A dispatch and a
    // fill that do nothing are of two kinds, so that one of them ends it here.
    Scratch nothing;
    if (!take_scratch(device, submission, 16, &nothing)) return;
    memset(nothing.mapped, 0, 16); // query 0 of no parts
    const VkDescriptorBufferInfo none = {nothing.buffer, nothing.offset, 16};
    help(Helpers::SUM, {none, none, none}, {1, 0, 0});
    vkCmdFillBuffer(commands, nothing.buffer, nothing.offset, 16, 0);
    after_copy();
}

// Writes what has been counted into the buffers of the heaps.
void Replay::flush_queries()
{
    if (over.empty()) return;
    before_copy();
    const Submission::Queries &from = submission->queries[0];
    uint32_t first = from.used, end = 0;
    for (auto &one : over)
        if (one.second.parts) first = std::min(first, one.second.first), end = std::max(end, one.second.first + one.second.parts);
    Scratch list, parts;
    if (!take_scratch(device, submission, over.size() * 16, &list) || !take_scratch(device, submission, end > first ? (end - first) * 8ull : 8, &parts)) return over.clear();
    full_barrier(commands);
    for (uint32_t at = first; at < end;) {
        const uint32_t count = std::min(end - at, QUERIES_IN_POOL - at % QUERIES_IN_POOL);
        vkCmdCopyQueryPoolResults(commands, from.pools[at / QUERIES_IN_POOL], at % QUERIES_IN_POOL, count, parts.buffer, parts.offset + (at - first) * 8ull, 8,
            VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT);
        at += count;
    }
    uint32_t *words = reinterpret_cast<uint32_t *>(list.mapped), number = 0;
    for (auto one = over.begin(); one != over.end();) { // they are in the order of their heaps
        const uint32_t begin = number;
        QueryHeap *heap = one->first.first;
        for (; one != over.end() && one->first.first == heap; ++one, ++number) {
            const Query &query = one->second;
            const uint32_t values[4] = {query.index, query.parts ? query.first - first : 0, query.parts, query.any};
            memcpy(words + number * 4, values, sizeof values);
        }
        help(Helpers::SUM, {{list.buffer, list.offset, over.size() * 16}, {parts.buffer, parts.offset, VK_WHOLE_SIZE}, {heap->buffer, 0, VK_WHOLE_SIZE}}, {number - begin, begin, 0});
    }
    over.clear();
}

// Metal gives no order between the taking of a time and a copy of it on the GPU, so the CPU copies times, once the GPU has taken them.
void Submission::settle_times(VkDevice vulkan)
{
    for (const TimeWork &work : times) {
        if (work.count) memcpy(work.to, work.heap->times.data() + work.first, work.count * 8ull);
        else vkGetQueryPoolResults(vulkan, queries[1].pools[work.query / QUERIES_IN_POOL], work.query % QUERIES_IN_POOL, 1, 8, &work.heap->times[work.first], 8, VK_QUERY_RESULT_64_BIT);
    }
    times.clear();
}

void Replay::resolve_times(QueryHeap *heap, UINT first, UINT count, Backing *target, UINT64 offset)
{
    if (target->mapped) return submission->times.push_back({heap, first, count, 0, static_cast<uint8_t *>(target->mapped) + offset});
    // Only the GPU reaches this buffer, and the list may go on to read it.
    Scratch from;
    if (!take_scratch(device, submission, count * 8ull, &from)) return;
    submission->times.push_back({heap, first, count, 0, from.mapped});
    full_barrier(commands);
    submission->split(device->vulkan, [work = std::move(submission->times), with = submission, vulkan = device->vulkan]() mutable {
        std::swap(work, with->times); // those that come later in the list stay for the end
        with->settle_times(vulkan);
        std::swap(work, with->times);
    });
    submission->times.clear();
    commands = submission->commands;
    bound[0] = bound[1] = VK_NULL_HANDLE;
    for (RootArguments &all : arguments) {
        for (bool &dirty : all.dirty) dirty = true;
        all.constants_dirty = true;
    }
    state_dirty = indices_dirty = vertices_dirty = true;
    const VkBufferCopy region = {from.offset, offset, count * 8ull};
    vkCmdCopyBuffer(commands, from.buffer, target->buffer, 1, &region);
    after_copy();
}

void Replay::resolve_queries(QueryHeap *heap, UINT first, UINT count, Ref to, UINT64 offset)
{
    Backing *target = to.live();
    if (!target) return report("ResolveQueryData into a buffer that is gone");
    before_copy();
    if (heap->of_times()) return resolve_times(heap, first, count, target, offset);
    flush_queries();
    full_barrier(commands);
    const VkBufferCopy region = {first * 8ull, offset, count * 8ull};
    vkCmdCopyBuffer(commands, heap->buffer, target->buffer, 1, &region);
    after_copy();
}

// The commands behind the number in the buffer are replaced by ones that draw nothing.
bool Replay::cut_commands(Ref from, UINT64 offset, UINT words, UINT most, UINT stride, Ref count, UINT64 count_offset, Scratch *out)
{
    const Backing *source = from.live(), *number = count.live();
    if (!source || !number) return report("ExecuteIndirect from a buffer that is gone"), false;
    before_copy();
    if (!take_scratch(device, submission, (VkDeviceSize)most * words * 4, out)) return false;
    return help(Helpers::COUNTED, {{source->buffer, 0, VK_WHOLE_SIZE}, {number->buffer, 0, VK_WHOLE_SIZE}, {out->buffer, out->offset, (VkDeviceSize)most * words * 4}},
        {most, words, (uint32_t)(offset / 4), stride / 4, (uint32_t)(count_offset / 4), 0});
}

// -- Clocks -------------------------------------------------------------------

HRESULT Queue::GetTimestampFrequency(UINT64 *frequency)
{
    if (!frequency) return E_INVALIDARG;
    *frequency = (UINT64)(1e9 / device->limits.timestampPeriod + 0.5);
    return S_OK;
}

HRESULT Queue::GetClockCalibration(UINT64 *gpu, UINT64 *cpu)
{
    if (!gpu || !cpu) return E_INVALIDARG;
    VkCalibratedTimestampInfoEXT info = {VK_STRUCTURE_TYPE_CALIBRATED_TIMESTAMP_INFO_EXT};
    info.timeDomain = VK_TIME_DOMAIN_DEVICE_EXT;
    uint64_t time = 0, error = 0;
    LARGE_INTEGER now;
    if (!device->calibrated_timestamps || device->calibrated_timestamps(device->vulkan, 1, &info, &time, &error)) return unsupported("ID3D12CommandQueue::GetClockCalibration on this Mac");
    QueryPerformanceCounter(&now);
    *gpu = time, *cpu = (UINT64)now.QuadPart;
    return S_OK;
}

} // namespace kit12
