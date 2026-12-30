// What the C++ library msvcp140.dll asks of Windows, and no other 32-bit bridge has: texts by the name of a language, and starts that
// happen once. It is converted with the program. The 64-bit twin is bridge64_msvcp.cpp. From Microsoft's documentation.
#include "bridge_windows.h"
#include "threads.h"

#include <algorithm>

namespace {

enum : uint32_t { ENGLISH = 0x409 };

int letter(uint32_t text, int count, int i, bool fold) // 0 at the end
{
    if (count >= 0 && i >= count) return 0;
    const int one = M16(text + 2 * static_cast<uint32_t>(i));
    return fold && one >= 'A' && one <= 'Z' ? one + 32 : one;
}
void bridge_CompareStringEx(Cpu *c) // language, flags, two texts with their lengths, and three that mean nothing yet. 1, 2 or 3: less, same, more.
{
    const bool fold = argument(c, 1) & 0x11; // NORM_IGNORECASE, LINGUISTIC_IGNORECASE
    const int first = static_cast<int>(argument(c, 3)), second = static_cast<int>(argument(c, 5));
    for (int i = 0;; ++i) {
        const int a = letter(argument(c, 2), first, i, fold), b = letter(argument(c, 4), second, i, fold);
        const bool a_ends = first < 0 ? !a : i >= first, b_ends = second < 0 ? !b : i >= second;
        if (a != b || a_ends != b_ends) return finish(c, a < b || (a_ends && !b_ends) ? 1 : 3, 9);
        if (a_ends) return finish(c, 2, 9);
    }
}
void bridge_LCMapStringEx(Cpu *c)
{
    finish(c, static_cast<uint32_t>(LCMapStringW(ENGLISH, argument(c, 1), pointer<WCHAR>(argument(c, 2)), static_cast<int>(argument(c, 3)), pointer<WCHAR>(argument(c, 4)), static_cast<int>(argument(c, 5)))), 9);
}
void bridge_GetLocaleInfoEx(Cpu *c)
{
    finish(c, static_cast<uint32_t>(GetLocaleInfoW(ENGLISH, argument(c, 1), pointer<WCHAR>(argument(c, 2)), static_cast<int>(argument(c, 3)))), 4);
}
void bridge_GetSystemTimePreciseAsFileTime(Cpu *c)
{
    GetSystemTimeAsFileTime(pointer<FILETIME>(argument(c, 0)));
    finish(c, 0, 1);
}
void bridge_GetLogicalProcessorInformationEx(Cpu *c) // RelationProcessorCore and RelationAll: one entry for each core; the package: one for all
{
    enum : uint32_t { CORE = 0, PACKAGE = 3, ALL = 0xffff, ENTRY = 44 }; // relation, size, flags and more in 22 bytes, groups, and one group: mask, number
    SYSTEM_INFO system;
    GetSystemInfo(&system);
    const uint32_t relation = argument(c, 0), out = argument(c, 1), size = argument(c, 2), cores = std::min<uint32_t>(system.dwNumberOfProcessors, 32);
    if (relation != CORE && relation != PACKAGE && relation != ALL) return SetLastError(ERROR_NOT_SUPPORTED), finish(c, 0, 3);
    const uint32_t single = relation == PACKAGE ? 0 : cores, count = single + (relation != CORE), need = count * ENTRY, have = M32(size);
    M32(size) = need;
    if (!out || have < need) return SetLastError(ERROR_INSUFFICIENT_BUFFER), finish(c, 0, 3);
    std::memset(&M8(out), 0, need);
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t at = out + i * ENTRY;
        M32(at) = i < single ? CORE : PACKAGE, M32(at + 4) = ENTRY, M16(at + 30) = 1;
        M32(at + 32) = i < single ? 1u << i : cores == 32 ? ~0u : (1u << cores) - 1;
    }
    finish(c, 1, 3);
}

// One-time starts: 0 before, 1 while it runs, 2 with the context in the other bits after.
bool once_begins(uint32_t once, uint32_t flags, uint32_t context, bool *pending)
{
    if (!(flags & 1)) guest_wait([=] { return (M32(once) & 3) != 1; }, INFINITE, {"the start at 0x%x, which another thread is at", once});
    const bool done = (M32(once) & 3) == 2;
    if (flags & 1 && !done) return SetLastError(ERROR_GEN_FAILURE), false; // INIT_ONCE_CHECK_ONLY
    if (!done) M32(once) = 1;
    if (done && context) M32(context) = M32(once) & ~3u;
    return *pending = !done, true;
}
void once_ends(uint32_t once, bool failed, uint32_t context) { M32(once) = failed ? 0 : (context & ~3u) | 2; }
void bridge_InitOnceBeginInitialize(Cpu *c)
{
    bool pending = false;
    const bool good = once_begins(argument(c, 0), argument(c, 1), argument(c, 3), &pending);
    if (good) M32(argument(c, 2)) = pending;
    finish(c, good, 4);
}
void bridge_InitOnceComplete(Cpu *c) { once_ends(argument(c, 0), argument(c, 1) & 4, argument(c, 2)), finish(c, 1, 3); } // INIT_ONCE_INIT_FAILED
void bridge_InitOnceExecuteOnce(Cpu *c)
{
    const uint32_t once = argument(c, 0), function = argument(c, 1), parameter = argument(c, 2), context = argument(c, 3);
    bool pending = false;
    once_begins(once, 0, context, &pending);
    if (!pending) return finish(c, 1, 4);
    const uint32_t own = guest_alloc(4), arguments[] = {once, parameter, own};
    M32(own) = 0;
    const bool done = guest_callback(function, arguments, 3) != 0;
    const uint32_t value = M32(own);
    guest_free(own);
    once_ends(once, !done, value);
    if (done && context) M32(context) = value;
    finish(c, done, 4);
}
void bridge_InitOnceInitialize(Cpu *c) { M32(argument(c, 0)) = 0, finish(c, 0, 1); }

} // namespace

const Bridge guest_bridge_msvcp[] = {
    OWN(CompareStringEx), OWN(LCMapStringEx), OWN(GetLocaleInfoEx), OWN(GetSystemTimePreciseAsFileTime), OWN(GetLogicalProcessorInformationEx),
    OWN(InitOnceInitialize), OWN(InitOnceBeginInitialize), OWN(InitOnceComplete), OWN(InitOnceExecuteOnce), {nullptr, nullptr},
};
