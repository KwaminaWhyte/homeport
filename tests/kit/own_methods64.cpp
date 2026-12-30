// How arguments reach a method that a 64-bit program wrote, when the kit calls it as one of its own.
#include "shapes64.h"

#include <cstdio>
#include <cstring>

static int failures, count;
static uint64_t got[24];
static GuestResult64 answer;
extern "C" GuestResult64 guest_callback64(uint64_t, const uint64_t *arguments, int how_many)
{
    count = how_many;
    std::memcpy(got, arguments, size_t(how_many) * 8);
    return answer;
}

// What the fault handler does: the function's address goes into x16, and the common entry takes over.
extern "C" void enter();
__asm__(".globl _enter\n.p2align 2\n_enter:\nmov x16, #0x1234\nb _guest_direct_entry64\n");
template <class R, class... A> static R call(A... arguments)
{
    using Method = R (*)(void *, A...);
    guest_shape64(0x1234, shape64(static_cast<R (*)(A...)>(nullptr)));
    return reinterpret_cast<Method>(enter)(&failures, arguments...);
}
template <class T> static bool is(int i, T value) { return !std::memcmp(&got[i], &value, sizeof value); }
static void say(const char *what, bool good)
{
    std::printf("%s %s\n", good ? "ok     " : "FAILED ", what);
    failures += !good;
}

int main()
{
    call<int>(1.5f);
    say("one float", count == 2 && is(0, static_cast<void *>(&failures)) && is(1, 1.5f));
    call<int>(7, 2.5f, 8u, -3.25, &count);
    say("floats between whole numbers", count == 6 && is(1, 7) && is(2, 2.5f) && is(3, 8u) && is(4, -3.25) && is(5, &count));
    call<int>(1, 2, 3, 4, 5, 6, 7, 8, 9, uint64_t(10) << 32, uint8_t(11), uint16_t(12), &got);
    say("more than eight, of different sizes", count == 14 && is(7, 7) && is(8, 8) && is(9, 9) && is(10, uint64_t(10) << 32) && is(11, uint8_t(11)) && is(12, uint16_t(12)) && is(13, &got));
    call<int>(1.f, 2.f, 3.f, 4.f, 5.f, 6.f, 7.f, 8.f, 9.f, 10.0, 11);
    say("more than eight floats", count == 12 && is(1, 1.f) && is(8, 8.f) && is(9, 9.f) && is(10, 10.0) && is(11, 11));
    answer.whole = 42;
    say("a whole result", call<int>(1.f) == 42);
    const float half = .5f;
    std::memcpy(&answer.number, &half, 4);
    say("a float result", call<float>(3) == .5f && is(1, 3));
    guest_shape64(0x1234, nullptr);
    reinterpret_cast<int (*)(int, void *, uint64_t)>(enter)(5, &got, 6);
    say("nothing known: whole numbers", count == 12 && is(0, 5) && is(1, static_cast<void *>(&got)) && is(2, uint64_t(6)));
    say("who needs a shape", needs_shape64(shape64(static_cast<int (*)(float)>(nullptr))) && !needs_shape64(shape64(static_cast<int (*)(int, void *)>(nullptr))) &&
        needs_shape64(shape64(static_cast<int (*)(int, int, int, int, int, int, int, int)>(nullptr))) && !needs_shape64(nullptr));
    return failures != 0;
}
