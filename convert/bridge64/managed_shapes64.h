#pragma once
// What a call from managed code hands over, and where: the Mac and Windows put arguments into different places.
#include <cstddef>
#include <cstdint>
#include <vector>

struct ManagedPart {
    enum Kind : uint8_t { NOTHING, WHOLE, POINT, STRUCTURE } kind = NOTHING;
    uint32_t size = 0;      // in bytes
    uint8_t points = 0;     // a structure of up to four numbers with a point, all alike, travels in the registers for those
    uint8_t align = 8;      // of a structure
    bool negative = false;  // a whole number with a sign
};
struct ManagedShape {
    ManagedPart answer;
    std::vector<ManagedPart> parts;
};
// The Mac's registers as guest_managed_entry64 keeps them: x0 to x7, d0 to d7, x8.
struct ManagedRegisters { uint64_t whole[8], points[8], result; };

struct ManagedWords { // for guest_callback64
    std::vector<uint64_t> words;
    std::vector<std::vector<uint64_t>> copies; // of structures that Windows takes by their address
    uint64_t answer = 0;                       // where the function is to write a large answer
};
ManagedWords managed_words64(const ManagedShape &shape, const ManagedRegisters &from, const uint64_t *stack);
void managed_answer64(const ManagedShape &shape, const ManagedWords &given, uint64_t whole, uint64_t point, ManagedRegisters &to);

// The shape of the call that returns to this place in Mono's compiled code, or null when Mono knows of none.
const ManagedShape *managed_shape_at64(uint64_t back);
