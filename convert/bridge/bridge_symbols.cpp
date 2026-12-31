// Crash reports and lists of programs and modules, for a 32-bit program: shared/symbols.h and shared/process_views.h say what they do.
#include "bridge.h"
#include "bridge_pool.h"
#include "threads.h"
#include "../../kit/src/platform/posix/processes.h"

#include <strings.h>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

using Word = uint32_t;
struct Image { uint64_t base = 0; uint32_t size = 0; std::string path; };
static HANDLE object(Word number) { return number ? object_of(number) : nullptr; }
static Word number(HANDLE handle) { return number_of(handle); }
static std::vector<Image> images()
{
    char own[1024] = "";
    GetModuleFileNameA(nullptr, own, sizeof own);
    const std::string path = own, folder = path.substr(0, path.find_last_of('\\') + 1);
    const auto size = [](uint32_t base) { return M32(base + M32(base + 0x3c) + 80); };
    std::vector<Image> all = {{guest_base, size(guest_base), path}};
    for (size_t i = 0; i < guest_module_count; ++i) if (const uint32_t base = guest_modules[i].base; guest_module_started(base)) all.push_back({base, size(base), folder + guest_modules[i].name});
    return all;
}
static uint32_t call_with_long(Word function, Word first, uint64_t second, const std::vector<Word> &more)
{
    std::vector<Word> arguments = {first, static_cast<Word>(second), static_cast<Word>(second >> 32)};
    arguments.insert(arguments.end(), more.begin(), more.end());
    return guest_callback(function, arguments.data(), static_cast<int>(arguments.size()));
}
static Word text_for(const std::string &text)
{
    const Word copy = guest_alloc(static_cast<uint32_t>(text.size()) + 1);
    return std::memcpy(&M8(copy), text.c_str(), text.size() + 1), copy;
}
static void release(Word address) { guest_free(address); }

// A function that keeps its caller's frame in ebp leaves a chain: at ebp the caller's own, above it where the function goes back to.
static bool readable(uint32_t frame) { return frame >= 0x10000 && !(frame & 3) && guest_is_committed(frame) && guest_is_committed(frame + 7); }
static bool describe(Word out, uint32_t place, uint32_t frame, uint32_t stack)
{
    const bool more = readable(frame);
    M32(out) = place, M32(out + 16) = more ? M32(frame + 4) : 0, M32(out + 32) = frame, M32(out + 48) = stack;
    for (uint32_t i = 0; i < 4; ++i) M32(out + 88 + i * 8) = more && readable(frame + 8 + i * 4) ? M32(frame + 8 + i * 4) : 0, M32(out + 92 + i * 8) = 0;
    return true;
}
static bool walk_begins(Word out, Word context)
{
    if (!M32(out) && context) M32(out) = M32(context + 0xb8), M32(out + 32) = M32(context + 0xb4), M32(out + 48) = M32(context + 0xc4);
    return guest_module_at(M32(out)) && describe(out, M32(out), M32(out + 32), M32(out + 48));
}
static bool walk_on(Word out, Word)
{
    const uint32_t frame = M32(out + 32), place = M32(out + 16);
    return readable(frame) && guest_module_at(place) && M32(frame) > frame && describe(out, place, M32(frame), frame + 8);
}
#include "symbols.h"
#include "process_views.h"

void snapshot_goes(uint32_t handle) { views::closed(handle); }
static void bridge_CaptureStackBackTrace(Cpu *c) // skip, count, out, sum
{
    uint32_t skip = argument(c, 0), n = 0, sum = 0;
    const uint32_t room = argument(c, 1), out = argument(c, 2);
    for (uint32_t place = M32(c->esp), frame = c->ebp; n < room && guest_module_at(place); place = M32(frame + 4), frame = M32(frame)) {
        if (!skip) M32(out + n++ * 4) = place, sum += place;
        else --skip;
        if (!readable(frame) || M32(frame) <= frame) break;
    }
    if (argument(c, 3)) M32(argument(c, 3)) = sum;
    finish(c, n, 4);
}
static uint32_t SymFunctionTableAccess64(Word, uint64_t) { return 0; } // only functions without a frame had one, and compilers stopped to write them

// Like automatic, for functions of which some arguments are 64 bits wide: those take two words.
template <class R, class... A, size_t... I> void with_long(Cpu *c, R (*function)(A...), std::index_sequence<I...>)
{
    constexpr size_t words[] = {sizeof(A) / 4 ..., 0};
    const auto first = [&](size_t which) { size_t at = 0; for (size_t i = 0; i < which; ++i) at += words[i]; return at; };
    const uint64_t result = function(static_cast<A>(words[I] == 2 ? argument(c, first(I)) | static_cast<uint64_t>(argument(c, first(I) + 1)) << 32 : argument(c, first(I)))...);
    finish(c, result, first(sizeof...(A)));
}
template <auto F> void longer(Cpu *c) { with_long(c, F, indices(F)); }

#define SYMBOL_CALL(name) {#name, longer<&symbols::name>},
#define SYMBOL_CALL_AS(name, ...) {name, longer<&symbols::__VA_ARGS__>},
#define VIEW_CALL(name, ...) {name, longer<&views::__VA_ARGS__>},
BRIDGE_TABLE(guest_bridge_symbols) {
    SYMBOL_CALLS(SYMBOL_CALL) SYMBOL_CALLS_BY_KIND(SYMBOL_CALL_AS) VIEW_CALLS(VIEW_CALL) {"SymFunctionTableAccess64", longer<&SymFunctionTableAccess64>},
    OWN(CaptureStackBackTrace), {"RtlCaptureStackBackTrace", bridge_CaptureStackBackTrace}, {nullptr, nullptr},
};
