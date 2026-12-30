// The calls of ID3D12Device1 to ID3D12Device4 that need more than their arguments handed on.
#include "bridge_d3d12.h"
#include "threads.h"

#include <algorithm>

namespace bridge12 {

std::vector<InputElement<uint64_t>> host_elements(uint32_t address, uint32_t count)
{
    std::vector<InputElement<uint64_t>> elements;
    auto *theirs = pointer<const InputElement<uint32_t>>(address);
    for (uint32_t i = 0; i < count && address; ++i)
        elements.push_back({host_pointer(theirs[i].name), theirs[i].index, theirs[i].format, theirs[i].slot, theirs[i].offset, theirs[i].kind, theirs[i].step});
    return elements;
}

void bridge_SetEventOnMultipleFenceCompletion(Cpu *c)
{
    void *device = com_object(argument(c, 0));
    const uint32_t count = argument(c, 3), flags = argument(c, 4), event = argument(c, 5);
    std::vector<void *> fences;
    std::vector<uint64_t> values;
    for (uint32_t i = 0; i < count && argument(c, 1) && argument(c, 2); ++i) {
        fences.push_back(object_at(M32(argument(c, 1) + 4 * i)));
        values.push_back(M32(argument(c, 2) + 8 * i) | static_cast<uint64_t>(M32(argument(c, 2) + 8 * i + 4)) << 32);
    }
    const bool whole = !fences.empty() && flags <= 1 && std::all_of(fences.begin(), fences.end(), [](void *fence) { return fence; });
    HRESULT hr = S_OK;
    if (event || !whole) hr = call_slot<45, HRESULT, void *const *, const uint64_t *, uint32_t, uint32_t, void *>(device, fences.empty() ? nullptr : fences.data(), values.data(), count, flags, event ? object_of(event) : nullptr);
    else { // it returns when the values are reached, and another thread of the program's may have to do that
        guest_waits_outside(true);
        guest_wait([&] {
            const auto reached = [&](size_t i) { return call_slot<8, uint64_t>(fences[i]) >= values[i]; };
            size_t there = 0;
            for (size_t i = 0; i < fences.size(); ++i) there += reached(i);
            return flags ? there > 0 : there == fences.size(); // any of them, or all
        }, INFINITE);
        guest_waits_outside(false);
    }
    finish(c, static_cast<uint32_t>(hr), 6);
}

// The parts of a pipeline state, one after another: each has a type and what it says, which here is wider where it holds pointers.
namespace {
class HostStream {
public:
    void type(uint32_t which) { align(8), add(&which, 4); }
    void words(uint32_t from, size_t count) { add(pointer(from), count * 4); }
    template <class T> void wide(const T &from) { align(8), add(&from, sizeof from); }
    const void *data() const { return bytes.data(); }
    size_t size() const { return bytes.size() * 8; }

private:
    void align(size_t to) { used = (used + to - 1) & ~(to - 1); }
    void add(const void *from, size_t size)
    {
        bytes.resize((used + size + 7) / 8);
        std::memcpy(reinterpret_cast<char *>(bytes.data()) + used, from, size);
        used += size;
    }
    std::vector<uint64_t> bytes;
    size_t used = 0;
};
// How many words the part of each type has in a 32-bit program, after the type; 0 when it is not known here.
const uint8_t PART_WORDS[] = {1, 2, 2, 2, 2, 2, 2, 5, 82, 1, 11, 13, 2, 1, 1, 9, 1, 2, 1, 2, 1, 14, 3, 0, 2, 2};
} // namespace

void bridge_CreatePipelineState(Cpu *c)
{
    const uint32_t desc = argument(c, 1), out = argument(c, 3);
    if (!desc || !M32(desc) || !M32(desc + 4)) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 4);
    HostStream to;
    std::vector<InputElement<uint64_t>> elements;
    for (uint32_t at = M32(desc + 4), end = at + M32(desc); at < end;) {
        const uint32_t type = M32(at), from = at + 4, words = type < sizeof PART_WORDS ? PART_WORDS[type] : 0;
        if (words && end - from < words * 4) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 4);
        to.type(type);
        at = from + words * 4;
        if (!words) break; // the kit says that it does not know it
        switch (type) {
        case 0: to.wide(host_object(M32(from))); break;
        case 1: case 2: case 3: case 4: case 5: case 6: case 19: case 24: case 25: to.wide(Code<uint64_t>{host_pointer(M32(from)), M32(from + 4)}); break;
        case 7: { // the kit refuses any, without looking at them
            decltype(GraphicsPipeline<uint64_t>::stream_output) output = {};
            output.entry_count = M32(from + 4);
            to.wide(output);
            break;
        }
        case 12: {
            elements = host_elements(M32(from), M32(from + 4));
            decltype(GraphicsPipeline<uint64_t>::input) input = {elements.empty() ? 0 : reinterpret_cast<uint64_t>(elements.data()), static_cast<uint32_t>(elements.size())};
            to.wide(input);
            break;
        }
        case 22: to.wide(ViewInstancing<uint64_t>{M32(from), host_pointer(M32(from + 4)), M32(from + 8)}); break;
        default: to.words(from, words);
        }
    }
    struct { uint64_t size; const void *stream; } host = {to.size(), to.data()};
    void *state = nullptr;
    HRESULT hr = call_slot<47, HRESULT, const void *, const void *, void **>(com_object(argument(c, 0)), &host, pointer(argument(c, 2)), out ? &state : nullptr);
    if (out) M32(out) = wrap(state, "ID3D12PipelineState");
    finish(c, static_cast<uint32_t>(hr), 4);
}

} // namespace bridge12
