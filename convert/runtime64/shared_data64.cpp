// The page at 0x7ffe0000 where Windows shows every program the time and what it is (KUSER_SHARED_DATA, from Microsoft's
// documentation). The runtime of Go reads its clock there. Nothing can be mapped so low on a Mac with Apple's processor, so each
// load from it is done here, when it faults.
#include "bridge64.h"

#include <cstring>
#include <sys/ucontext.h>
#include <windows.h>

enum : uint64_t { PAGE = 0x7ffe0000, PAGE_END = 0x1000 };

static void put_time(uint8_t *at, uint64_t value) // KSYSTEM_TIME: low, high, and high again
{
    const uint32_t low = static_cast<uint32_t>(value), high = static_cast<uint32_t>(value >> 32);
    std::memcpy(at, &low, 4), std::memcpy(at + 4, &high, 4), std::memcpy(at + 8, &high, 4);
}
template <class T> static void put(uint8_t *at, T value) { std::memcpy(at, &value, sizeof value); }
static uint64_t whole(const FILETIME &t) { return static_cast<uint64_t>(t.dwHighDateTime) << 32 | t.dwLowDateTime; }

static void fill(uint8_t *page)
{
    LARGE_INTEGER count;
    FILETIME now, local = {};
    QueryPerformanceCounter(&count), GetSystemTimeAsFileTime(&now), FileTimeToLocalFileTime(&now, &local);
    const uint64_t ticks = GetTickCount64() * 8 / 125; // of 15.625 ms
    put(page, static_cast<uint32_t>(ticks)), put(page + 0x004, 0x0fa00000u);
    put_time(page + 0x008, static_cast<uint64_t>(count.QuadPart)), put_time(page + 0x014, whole(now)), put_time(page + 0x020, whole(now) - whole(local));
    put_time(page + 0x320, ticks);
    if (page[0x268]) return;
    static const char root[] = "C:\\Windows";
    for (size_t i = 0; i < sizeof root; ++i) page[0x030 + 2 * i] = static_cast<uint8_t>(root[i]);
    OSVERSIONINFOA system = {};
    system.dwOSVersionInfoSize = sizeof system;
    GetVersionExA(&system);
    put(page + 0x260, system.dwBuildNumber), put(page + 0x264, 1u /* a workstation */), put(page + 0x26a, static_cast<uint16_t>(9) /* x64 */);
    put(page + 0x26c, system.dwMajorVersion), put(page + 0x270, system.dwMinorVersion);
    for (DWORD i = 0; i < 64; ++i) page[0x274 + i] = PROCESSOR_FEATURES64 >> i & 1;
    put(page + 0x2d8, 1u /* the session of the player */);
    page[0x268] = 1; // what it is does not change
}

static int64_t signed_part(uint32_t word, int first, int bits) { return static_cast<int64_t>(static_cast<uint64_t>(word) << (64 - first - bits)) >> (64 - bits); }

// Does the load at `state`'s place, and steps over it. False when it is no load from the page, or none that compilers write.
bool guest_shared_data64(mcontext_t state, uint64_t at)
{
    if (at < PAGE || at >= PAGE + PAGE_END) return false;
    alignas(16) static uint8_t page[PAGE_END + 32];
    const uint32_t word = *reinterpret_cast<const uint32_t *>(state->__ss.__pc);
    const bool vector = word >> 26 & 1;
    const uint32_t top = word >> 30, kind = word >> 22 & 3;
    uint32_t size = 0, count = 1, extend = 0; // extend: to so many bytes, with the sign
    int64_t moved = 0;                        // what the register of the address gains
    if ((word & 0x3ffffc00) == 0x08dffc00 || (word & 0x3ffffc00) == 0x38bfc000) size = 1u << top; // ldar, ldapr
    else if ((word & 0x3b000000) == 0x39000000 || (word & 0x3b000000) == 0x38000000) {            // ldr and its kin
        const uint32_t mode = word >> 10 & 3;
        const bool offset = word >> 24 & 1, by_register = !offset && word >> 21 & 1; // offset: with a number that is not negative
        if (!offset && by_register != (mode == 2)) return false;
        if (vector ? !(kind & 1) : !kind || (kind == 2 && top == 3) || (kind == 3 && top > 1)) return false;
        size = vector ? 1u << (top | (kind >> 1) << 2) : 1u << top;
        if (size > 16) return false;
        if (!vector && kind > 1) extend = kind == 2 ? 8 : 4;
        if (!offset && !by_register && mode & 1) moved = signed_part(word, 12, 9);
    } else if ((word & 0x3a400000) == 0x28400000) { // ldp
        const uint32_t mode = word >> 23 & 3;
        if (!mode || top == 3) return false;
        size = vector ? 4u << top : top == 2 ? 8 : 4, count = 2;
        if (!vector && top == 1) extend = 8;
        if (mode & 1) moved = signed_part(word, 15, 7) * size;
    } else return false;

    fill(page);
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t into = i ? word >> 10 & 31 : word & 31;
        const uint8_t *from = page + (at - PAGE) + i * size;
        if (vector) {
            __uint128_t value = 0;
            std::memcpy(&value, from, size), std::memcpy(&state->__ns.__v[into], &value, sizeof value);
            continue;
        }
        uint64_t value = 0;
        std::memcpy(&value, from, size);
        if (extend) value = static_cast<uint64_t>(static_cast<int64_t>(value << (64 - 8 * size)) >> (64 - 8 * size)) & (extend == 4 ? 0xffffffffu : ~0ull);
        if (into < 29) state->__ss.__x[into] = value;
        else if (into == 29) state->__ss.__fp = value;
        else if (into == 30) state->__ss.__lr = value;
    }
    const uint32_t base = word >> 5 & 31;
    if (moved && base < 29) state->__ss.__x[base] += static_cast<uint64_t>(moved);
    else if (moved) return false;
    state->__ss.__pc += 4;
    return true;
}
