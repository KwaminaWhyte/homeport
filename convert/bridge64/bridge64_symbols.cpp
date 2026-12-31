// Crash reports and lists of programs and modules, for a 64-bit program: shared/symbols.h and shared/process_views.h say what they do.
#include "bridge64.h"
#include "exceptions64.h"
#include "threads64.h"
#include "../../kit/src/platform/posix/processes.h"

#include <strings.h>

#include <algorithm>
#include <functional>
#include <map>

using Word = uint64_t;
struct Image { uint64_t base = 0; uint32_t size = 0; std::string path; };
static HANDLE object(Word number) { return reinterpret_cast<HANDLE>(number); }
static Word number(HANDLE handle) { return reinterpret_cast<Word>(handle); }
template <class F> static F *other(const char *name) { return reinterpret_cast<F *>(bridge_address64(name)); } // of the bridge
static std::vector<Image> images()
{
    char own[1024] = "";
    GetModuleFileNameA(nullptr, own, sizeof own);
    const std::string path = own, folder = path.substr(0, path.find_last_of('\\') + 1);
    std::vector<Image> all;
    for (size_t i = 0; i < guest_module_count64; ++i) if (guest_module_started64(i)) all.push_back({guest_base64(i), guest_modules64[i].image_size, i ? folder + guest_modules64[i].name : path});
    return all;
}
static uint32_t call_with_long(Word function, Word first, uint64_t second, const std::vector<Word> &more)
{
    std::vector<Word> arguments = {first, second};
    arguments.insert(arguments.end(), more.begin(), more.end());
    return static_cast<uint32_t>(guest_callback64(function, arguments.data(), static_cast<int>(arguments.size())).whole);
}
static Word text_for(const std::string &text) { return reinterpret_cast<Word>(strdup(text.c_str())); }
static void release(Word address) { free(reinterpret_cast<void *>(address)); }

// The context is taken from one function to its caller, as .pdata says.
static bool one_out(Context64 &context)
{
    uint64_t image = 0, data = 0, frame = 0;
    if (guest_module_at64(context.rip) < 0) return false;
    if (const uint64_t entry = other<uint64_t(uint64_t, uint64_t *, void *)>("RtlLookupFunctionEntry")(context.rip, &image, nullptr))
        other<uint64_t(DWORD, uint64_t, uint64_t, uint64_t, Context64 *, uint64_t *, uint64_t *, void *)>("RtlVirtualUnwind")(0, image, context.rip, entry, &context, &data, &frame, nullptr);
    else context.rip = M64(context.r[RSP]), context.r[RSP] += 8; // it keeps nothing on the stack
    return true;
}
static bool describe(Word out, const Context64 &context)
{
    if (guest_module_at64(context.rip) < 0) return false;
    auto before = std::make_unique<Context64>(context);
    one_out(*before);
    M64(out) = context.rip, M64(out + 16) = before->rip, M64(out + 32) = before->r[RSP] - 16, M64(out + 48) = context.r[RSP];
    for (uint32_t i = 0; i < 4; ++i) M64(out + 88 + i * 8) = M64(before->r[RSP] + i * 8); // where the caller leaves room for them
    return true;
}
static bool walk_begins(Word out, Word context) { return context && describe(out, *reinterpret_cast<Context64 *>(context)); }
static bool walk_on(Word out, Word context) { return context && one_out(*reinterpret_cast<Context64 *>(context)) && describe(out, *reinterpret_cast<Context64 *>(context)); }
#include "symbols.h"
#include "process_views.h"

void snapshot_goes64(uint64_t handle) { views::closed(handle); }
static uint64_t SymFunctionTableAccess64(Word, uint64_t address) { uint64_t image = 0; return other<uint64_t(uint64_t, uint64_t *, void *)>("RtlLookupFunctionEntry")(address, &image, nullptr); }

#define VIEW64(name, ...) {name, automatic64<&__VA_ARGS__>, reinterpret_cast<const void *>(&__VA_ARGS__)},
#define SYMBOL_CALL(name) VIEW64(#name, symbols::name)
#define SYMBOL_CALL_AS(name, ...) VIEW64(name, symbols::__VA_ARGS__)
#define VIEW_CALL(name, ...) VIEW64(name, views::__VA_ARGS__)
BRIDGE_TABLE64(guest_symbols64) {
    SYMBOL_CALLS(SYMBOL_CALL) SYMBOL_CALLS_BY_KIND(SYMBOL_CALL_AS) VIEW_CALLS(VIEW_CALL) VIEW64("SymFunctionTableAccess64", SymFunctionTableAccess64) {nullptr, nullptr, nullptr},
};
