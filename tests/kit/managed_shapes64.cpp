// How arguments reach a function of a converted DLL when managed code calls it: Mono compiles the call for the Mac, as the compiler
// does here, and Windows takes the arguments from other places.
#include "managed_shapes64.h"

#include <cstdio>
#include <cstring>
#include <type_traits>

using P = ManagedPart;
static int failures;
static void say(const char *what, bool good)
{
    std::printf("%s %s\n", good ? "ok     " : "FAILED ", what);
    failures += !good;
}

// What guest_managed_entry64 does with the Mac's registers, and in place of the converted function one that keeps what it got.
static ManagedShape shape;
static ManagedWords given;
static uint64_t whole, point;           // what the function answers with
static unsigned char large[64];         // or writes to the place it was given
extern "C" __attribute__((used)) void taken(uint64_t, ManagedRegisters *registers, const uint64_t *stack)
{
    given = managed_words64(shape, *registers, stack);
    if (given.answer) std::memcpy(reinterpret_cast<void *>(given.answer), large, shape.answer.size);
    managed_answer64(shape, given, whole, point, *registers);
}
extern "C" void enter();
__asm__(".globl _enter\n.p2align 2\n_enter:\nstp x29, x30, [sp, #-16]!\nmov x29, sp\nsub sp, sp, #144\nstp x0, x1, [sp]\nstp x2, x3, [sp, #16]\nstp x4, x5, [sp, #32]\n"
        "stp x6, x7, [sp, #48]\nstp d0, d1, [sp, #64]\nstp d2, d3, [sp, #80]\nstp d4, d5, [sp, #96]\nstp d6, d7, [sp, #112]\nstr x8, [sp, #128]\nmov x1, sp\nadd x2, x29, #16\n"
        "bl _taken\nldp x0, x1, [sp]\nldp d0, d1, [sp, #64]\nldp d2, d3, [sp, #80]\nmov sp, x29\nldp x29, x30, [sp], #16\nret\n");

struct Two { float x, y; };
struct Three { float x, y, z; };
struct Four { double a, b, c, d; };
struct Pair { int64_t a, b; };
struct Odd { int a, b, c; };
struct Mixed { float a; int b; };
struct Big { int64_t a, b, c, d; };

template <class T> P part()
{
    if constexpr (std::is_void_v<T>) return {};
    else if constexpr (std::is_floating_point_v<T>) return {P::POINT, sizeof(T)};
    else if constexpr (std::is_class_v<T>) {
        P made{P::STRUCTURE, sizeof(T), 0, alignof(T)};
        made.points = std::is_same_v<T, Two> ? 2 : std::is_same_v<T, Three> ? 3 : std::is_same_v<T, Four> ? 4 : 0;
        return made;
    } else return {P::WHOLE, sizeof(T), 0, 8, std::is_signed_v<T>};
}
template <class R, class... A> R call(A... arguments)
{
    shape = {part<R>(), {part<A>()...}};
    return reinterpret_cast<R (*)(A...)>(enter)(arguments...);
}
template <class T> bool is(size_t i, T value) { return i < given.words.size() && !std::memcmp(&given.words[i], &value, sizeof value); }
template <class T> bool at(size_t i, T value) { return i < given.words.size() && !std::memcmp(reinterpret_cast<const void *>(given.words[i]), &value, sizeof value); }

int main()
{
    int here = 0;
    call<void>(1.5f, &here, 2.5, 7u);
    say("floats and whole numbers keep their order", given.words.size() == 4 && is(0, 1.5f) && is(1, &here) && is(2, 2.5) && is(3, uint64_t(7)));
    call<void>(int8_t(-3), uint8_t(200), int16_t(-300), uint16_t(60000), -5);
    say("small numbers fill their place", is(0, int64_t(-3)) && is(1, uint64_t(200)) && is(2, int64_t(-300)) && is(3, uint64_t(60000)) && is(4, int64_t(-5)));
    call<void>(&here, &here, 1, 2, 3, 4, 5, 6, uint8_t(9), 0.25f, int16_t(-2), &here, 1.f, 2.f, 3.f, 4.f, 5.f, 6.f, 7.f, 8.f, 9.f, 10.);
    say("more than eight, packed by their sizes", given.words.size() == 22 && is(7, int64_t(6)) && is(8, uint64_t(9)) && is(9, .25f) && is(10, int64_t(-2)) && is(11, &here) && is(18, 7.f) && is(19, 8.f) && is(20, 9.f) && is(21, 10.));

    call<void>(Two{1, 2}, 3, Three{4, 5, 6}, Four{1, 2, 3, 4});
    say("structures of numbers with a point", is(0, Two{1, 2}) && is(1, 3) && at(2, Three{4, 5, 6}) && at(3, Four{1, 2, 3, 4}));
    call<void>(Mixed{1.5f, 7}, Pair{8, 9}, Odd{1, 2, 3}, Big{4, 5, 6, 7}, 8, 9);
    say("other structures", is(0, Mixed{1.5f, 7}) && at(1, Pair{8, 9}) && at(2, Odd{1, 2, 3}) && at(3, Big{4, 5, 6, 7}) && is(4, 8) && is(5, 9));
    call<void>(1, 2, 3, 4, 5, 6, 7, Pair{8, 9}, 10, Odd{11, 12, 13});
    say("a structure that has no room left in registers", is(6, 7) && at(7, Pair{8, 9}) && is(8, 10) && at(9, Odd{11, 12, 13}));
    call<void>(1.f, 2.f, 3.f, 4.f, 5.f, 6.f, Three{7, 8, 9}, 10.f);
    say("the same with a point", is(5, 6.f) && at(6, Three{7, 8, 9}) && is(7, 10.f));

    whole = 0xffffffffffffff85, point = 0;
    say("whole answers", call<int8_t>() == -123 && call<uint8_t>() == 0x85 && call<int>() == -123 && call<uint64_t>() == whole);
    const float f = .5f;
    std::memcpy(&point, &f, 4);
    say("an answer with a point", call<float>(3) == .5f && is(0, 3));
    const Two two{1, 2};
    std::memcpy(&whole, &two, 8);
    const Two got = call<Two>(5);
    say("a small structure comes in a register", got.x == 1 && got.y == 2 && given.words.size() == 1);
    const Three three{4, 5, 6};
    std::memcpy(large, &three, sizeof three);
    const Three got3 = call<Three>(5);
    say("a larger one is written for the caller", got3.x == 4 && got3.y == 5 && got3.z == 6 && given.words.size() == 2 && is(1, 5));
    const Pair pair{7, 8};
    std::memcpy(large, &pair, sizeof pair);
    const Pair got2 = call<Pair>();
    say("two whole numbers", got2.a == 7 && got2.b == 8);
    const Big big{1, 2, 3, 4};
    std::memcpy(large, &big, sizeof big);
    const Big gotb = call<Big>(6.);
    say("and one for which the Mac's caller has a place", gotb.a == 1 && gotb.d == 4 && is(1, 6.));
    const Four four{1, 2, 3, 4};
    std::memcpy(large, &four, sizeof four);
    const Four got4 = call<Four>();
    say("four doubles", got4.a == 1 && got4.b == 2 && got4.c == 3 && got4.d == 4);
    say("without Mono nothing is known", !managed_shape_at64(reinterpret_cast<uint64_t>(&here)));
    return failures != 0;
}
