// The program's code is never executable, so a jump to a function pointer that the bridge did not notice ends up in
// guest_direct_entry64 (see faults64.cpp), with the function's address in x16. It passes the arguments on to the program.
#include "bridge64.h"
#include "managed_shapes64.h"

#include <cerrno>
#include <cstring>
#include <unordered_map>

static std::unordered_map<uint64_t, const unsigned char *> shapes;
void guest_shape64(uint64_t function, const unsigned char *shape) { shapes[function] = shape; }
static const unsigned char *shape_of(uint64_t function)
{
    auto found = shapes.find(function);
    return found == shapes.end() ? nullptr : found->second;
}

// Nobody knows whether there are arguments: these can be the caller's own variables, which the memory checks watch.
__attribute__((no_sanitize("address"))) static void stack_words(uint64_t *to, const uint64_t *stack)
{
    for (int i = 0; i < 4; ++i) to[i] = static_cast<const volatile uint64_t *>(stack)[i];
}

extern "C" void guest_direct_entry64();
extern "C" __attribute__((used)) void guest_direct_call64(uint64_t guest, uint64_t *registers, const uint64_t *stack)
{
    uint64_t arguments[24] = {};
    int count = 12;
    const unsigned char *shape = shape_of(guest);
    if (shape && shape[0] <= 24) {
        // The Mac counts whole numbers and numbers with a point apart, and packs those on the stack by their sizes.
        auto rest = reinterpret_cast<const unsigned char *>(stack);
        int whole = 0, points = 0;
        count = shape[0];
        for (int i = 0; i < count; ++i) {
            const size_t size = shape[1 + i] & ~FLOAT64;
            if (shape[1 + i] & FLOAT64 ? points < 8 : whole < 8) {
                std::memcpy(&arguments[i], shape[1 + i] & FLOAT64 ? &registers[8 + points++] : &registers[whole++], size);
                continue;
            }
            rest = reinterpret_cast<const unsigned char *>((reinterpret_cast<uint64_t>(rest) + size - 1) & ~(size - 1));
            std::memcpy(&arguments[i], rest, size);
            rest += size;
        }
    } else {
        std::memcpy(arguments, registers, 64);
        stack_words(arguments + 8, stack);
    }
    GuestResult64 result = guest_callback64(guest, arguments, count);
    registers[0] = result.whole, registers[8] = result.number.q[0];
}
// The same for managed code: Mono knows the arguments of the wrapper that calls. It asks errno for the error of a Windows call.
extern "C" __attribute__((used)) void guest_managed_call64(uint64_t guest, uint64_t *registers, const uint64_t *stack)
{
    if (const ManagedShape *shape = managed_shape_at64(stack[-1])) { // the return address is what ENTRY64 kept last below the stack
        auto &held = *reinterpret_cast<ManagedRegisters *>(registers);
        const ManagedWords given = managed_words64(*shape, held, stack);
        const GuestResult64 result = guest_callback64(guest, given.words.data(), static_cast<int>(given.words.size()));
        managed_answer64(*shape, given, result.whole, result.number.q[0], held);
    } else guest_direct_call64(guest, registers, stack);
    errno = static_cast<int>(GetLastError());
}
#define ENTRY64(name, call) __asm__(".globl " name "\n.p2align 2\n" name ":\n" \
        "stp x29, x30, [sp, #-16]!\nmov x29, sp\nsub sp, sp, #144\nstp x0, x1, [sp]\nstp x2, x3, [sp, #16]\nstp x4, x5, [sp, #32]\nstp x6, x7, [sp, #48]\n" \
        "stp d0, d1, [sp, #64]\nstp d2, d3, [sp, #80]\nstp d4, d5, [sp, #96]\nstp d6, d7, [sp, #112]\nstr x8, [sp, #128]\nmov x0, x16\nmov x1, sp\nadd x2, x29, #16\nbl " call "\nldp x0, x1, [sp]\nldp d0, d1, [sp, #64]\nldp d2, d3, [sp, #80]\nmov sp, x29\n" \
        "ldp x29, x30, [sp], #16\nret\n")
ENTRY64("_guest_direct_entry64", "_guest_direct_call64");
ENTRY64("_guest_managed_entry64", "_guest_managed_call64");
