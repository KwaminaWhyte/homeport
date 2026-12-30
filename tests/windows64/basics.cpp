// What compilers make of plain code: calls with every kind of argument, switches, pointers to functions, numbers.
#include "report.h"

template <class T> static NOINLINE T hide(T value) { volatile T v = value; return v; }

static NOINLINE u64 fibonacci(u32 n) { return n < 2 ? n : fibonacci(n - 1) + fibonacci(n - 2); }
static NOINLINE long long many(int a, long long b, short c, signed char d, u32 e, int *f, long long g, int h, int i, u64 j)
{
    return a + b * 2 + c * 3 + d * 4 + e * 5 + *f * 6 + g * 7 + h * 8 + i * 9 + (long long)(j * 10);
}
static NOINLINE double mixed(int a, double b, float c, long long d, double e, float f, int g, double h, float i, double j)
{
    return a + b * 2 + c * 4 + (double)d * 8 + e * 16 + f * 32 + g * 64 + h * 128 + i * 256 + j * 512;
}
static NOINLINE float halves(float a, float b) { return a / b; }

struct Small { int a, b; };
struct Tiny { u8 a, b, c; };
struct Large { long long a; double b; int c[4]; };
static NOINLINE Small swap(Small s) { return {s.b, s.a}; }
static NOINLINE int sum(Tiny t) { return t.a + t.b * 2 + t.c * 4; }
static NOINLINE Large grow(Large l, int by)
{
    l.a += by, l.b *= by;
    for (int &c : l.c) c += by;
    return l;
}

static NOINLINE int near_switch(int n)
{
    switch (n) {
    case 0: return 11;
    case 1: return hide(12) * 2;
    case 2: return 13 + hide(n);
    case 3: OutputDebugStringA(""); return 14;
    case 4: return 15 - hide(n);
    case 5: return hide(1) << 6;
    case 7: return 17;
    case 8: return hide(18) ^ 5;
    default: return -1;
    }
}
static NOINLINE int sparse_switch(int n)
{
    int out = 1;
    switch (n) { // many numbers, few places: compilers go through a table of bytes
    case 100: case 103: case 109: case 121: case 122: case 130: out = hide(5); break;
    case 101: case 104: case 108: case 120: case 125: case 131: out = hide(6) + 1; break;
    case 102: case 105: case 107: case 119: case 126: case 132: out = hide(7) * 2; break;
    case 106: case 110: case 118: case 123: case 127: case 133: out = hide(8) - 3; break;
    case 111: case 112: case 117: case 124: case 128: case 134: out = hide(9) | 32; break;
    }
    return out + n;
}
// The way Microsoft's compiler writes a switch: distances from the start of the image, through a table of bytes.
extern "C" int microsoft_switch(int);
__asm__(".att_syntax\n.text\n.globl microsoft_switch\nmicrosoft_switch:\n"
        "cmpl $9, %ecx\nja ms_5\nmovslq %ecx, %rax\nleaq __ImageBase(%rip), %rdx\nmovzbl ms_7@IMGREL(%rdx,%rax), %eax\n"
        "movl ms_6@IMGREL(%rdx,%rax,4), %ecx\naddq %rdx, %rcx\njmpq *%rcx\n"
        "ms_1: movl $21, %eax\nretq\nms_2: movl $22, %eax\nretq\nms_3: movl $23, %eax\nretq\nms_5: movl $99, %eax\nretq\n"
        ".p2align 2\nms_6: .long ms_1@IMGREL\n.long ms_2@IMGREL\n.long ms_3@IMGREL\n.long ms_5@IMGREL\nms_7: .byte 0, 1, 3, 3, 2, 1, 0, 3, 2, 2\n.p2align 4\n.intel_syntax noprefix\n");
// The same without a comparison, for numbers the compiler knows. The one that never comes has 0 in the table.
extern "C" int microsoft_switch_without_limit(int);
__asm__(".att_syntax\n.text\n.globl microsoft_switch_without_limit\nmicrosoft_switch_without_limit:\n"
        "movl %ecx, 8(%rsp)\nxorl %eax, %eax\ncmpl $1, %eax\nja mt_1\nmovl 8(%rsp), %eax\nleaq __ImageBase(%rip), %rdx\nmovl mt_5@IMGREL(%rdx,%rax,4), %ecx\naddq %rdx, %rcx\njmpq *%rcx\n"
        "mt_1: movl $31, %eax\nretq\nmt_2: movl $32, %eax\nretq\nmt_3: movl $33, %eax\nretq\n"
        ".p2align 2\nmt_5: .long mt_1@IMGREL\n.long mt_2@IMGREL\n.long 0\n.long mt_3@IMGREL\n.long mt_1@IMGREL\n.p2align 4\n.intel_syntax noprefix\n");

// The start of MinGW's programs reads the thread's block with a distance of 32 bits.
extern "C" u64 thread_block_short();
extern "C" u64 thread_block_long();
__asm__(".att_syntax\n.text\n.globl thread_block_short\nthread_block_short:\nmovl $0x30, %eax\nmovq %gs:(%eax), %rax\nretq\n"
        ".globl thread_block_long\nthread_block_long:\nmovq %gs:0x30, %rax\nretq\n.p2align 4\n.intel_syntax noprefix\n");

// A program asks which processor it has by turning bits of the flags over (18 for a 486, 21 for cpuid) and looking whether they stay so.
extern "C" u64 flags_turned(u64 bits);
__asm__(".att_syntax\n.text\n.globl flags_turned\nflags_turned:\npushfq\npopq %rax\nmovq %rax, %rdx\nxorq %rcx, %rax\npushq %rax\npopfq\n"
        "pushfq\npopq %rax\nxorq %rdx, %rax\nretq\n.p2align 4\n.intel_syntax noprefix\n");

// A comparison just before a jump table that does not tell its size: the number 4 comes there by another way.
extern "C" int chosen_two_ways(int number);
__asm__(".att_syntax\n.text\n.globl chosen_two_ways\nchosen_two_ways:\nmovl %ecx, %eax\ncmpl $4, %eax\nje 1f\ncmpl $4, %eax\njb 1f\nxorl %eax, %eax\nretq\n"
        "1:\nleaq 9f(%rip), %rdx\nmovslq (%rdx,%rax,4), %rcx\naddq %rdx, %rcx\njmpq *%rcx\n2:\nmovl $10, %eax\nretq\n3:\nmovl $11, %eax\nretq\n4:\nmovl $12, %eax\nretq\n"
        "5:\nmovl $13, %eax\nretq\n6:\nmovl $14, %eax\nretq\n.p2align 2\n9:\n.long 2b-9b\n.long 3b-9b\n.long 4b-9b\n.long 5b-9b\n.long 6b-9b\n.long 0x7fffffff\n"
        ".p2align 4\n.intel_syntax noprefix\n");

static int add(int a, int b) { return a + b; }
static int take(int a, int b) { return a - b; }
static int times(int a, int b) { return a * b; }
static int (*const operations[])(int, int) = {add, take, times};
struct Shape {
    virtual double area() = 0;
    virtual int corners() { return 0; }
};
struct Square : Shape { double side; double area() override { return side * side; } int corners() override { return 4; } };
struct Circle : Shape { double radius; double area() override { return radius * radius * 3; } };
static NOINLINE double measure(Shape *s) { return s->area() * 10 + s->corners(); }

static NOINLINE void sort(int *first, int count, int (*compare)(const void *, const void *))
{
    for (int i = 1; i < count; ++i) {
        for (int k = i; k && compare(first + k - 1, first + k) > 0; --k) {
            int keep = first[k];
            first[k] = first[k - 1], first[k - 1] = keep;
        }
    }
}
static int by_size(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
static int by_size_down(const void *a, const void *b) { return by_size(b, a); }

__declspec(thread) int counted = 5;
static NOINLINE int deep(int n)
{
    volatile char room[20000];
    room[0] = (char)n, room[19999] = (char)(n + 1);
    return n ? deep(n - 1) + room[0] + room[19999] : 0;
}

extern "C" void start()
{
    say("recursion", fibonacci(hide(20)) == 6765);
    int six = 6;
    say("ten whole arguments", many(-1, 1ll << 40, -3, -4, 0xfffffff0u, &six, -7, 8, 9, 10) == -1 + (2ll << 40) - 9 - 16 + (0xfffffff0u * 5) + 36 - 49 + 64 + 81 + 100);
    say("ten mixed arguments", mixed(1, 1.5, 2.5f, -3, .25, 4.f, 5, 6.5, 7.25f, 8.125) == 1 + 3 + 10 - 24 + 4 + 128 + 320 + 832 + 1856 + 4160);
    say("short floats", halves(hide(1.f), hide(3.f)) == 1.f / 3.f);
    Small s = swap({hide(3), hide(4)});
    say("a structure in a register", s.a == 4 && s.b == 3);
    say("a structure of three bytes", sum({(u8)hide(200), 100, 50}) == 600);
    Large l = grow({hide(5ll), 2.5, {1, 2, 3, 4}}, hide(10));
    say("a large structure, given and returned", l.a == 15 && l.b == 25 && l.c[0] == 11 && l.c[3] == 14);
    int all = 0;
    for (int i = -1; i < 10; ++i) all = all * 3 + near_switch(i);
    say("a switch", all == ((((((((((-1 * 3 + 11) * 3 + 24) * 3 + 15) * 3 + 14) * 3 + 11) * 3 + 64) * 3 - 1) * 3 + 17) * 3 + 23) * 3 - 1));
    all = 0;
    for (int i = 99; i < 136; ++i) all += sparse_switch(i) * (i - 98);
    say("a switch with few places", all == 0x17535);
    all = 0;
    for (int i = 0; i < 11; ++i) all += microsoft_switch(i) << (i & 3);
    say("a switch through a table of bytes", all == 21 + (22 << 1) + (99 << 2) + (99 << 3) + 23 + (22 << 1) + (21 << 2) + (99 << 3) + 23 + (23 << 1) + (99 << 2));
    say("a switch without a limit", microsoft_switch_without_limit(hide(3)) == 33 && microsoft_switch_without_limit(hide(1)) == 32 && microsoft_switch_without_limit(hide(4)) == 31);
    all = 0;
    for (int i = 0; i < 3; ++i) all += operations[hide(i)](20, 3);
    say("a switch whose number comes two ways", chosen_two_ways(hide(0)) == 10 && chosen_two_ways(hide(3)) == 13 && chosen_two_ways(hide(4)) == 14 && !chosen_two_ways(hide(5)));
    say("functions through a table", all == 23 + 17 + 60);
    Square square;
    Circle circle;
    square.side = hide(1.5), circle.radius = hide(2.0);
    say("virtual functions", measure(&square) == 26.5 && measure(&circle) == 120);
    int numbers[] = {5, -2, 9, 0, 7};
    sort(numbers, 5, by_size);
    bool up = numbers[0] == -2 && numbers[1] == 0 && numbers[4] == 9;
    sort(numbers, 5, by_size_down);
    say("a function as an argument", up && numbers[0] == 9 && numbers[4] == -2);
    say("wide multiplication and division", hide(0x123456789abcdefull) / hide(1000003ull) == 81985283260ull && hide(0x123456789abcdefull) * 0x10001 >> 7 == (0x123456789abcdefull * 0x10001) >> 7
        && hide(-7ll) / hide(2ll) == -3 && hide(-7ll) % hide(2ll) == -1);
    say("conversions", (int)hide(-2.75) == -2 && (long long)hide(1e15) == 1000000000000000ll && (double)hide(1ull << 63) == 9223372036854775808.0 && (u32)hide(4000000000.0) == 4000000000u);
    say("a variable of the thread", counted++ == 5 && counted == 6);
    say("the thread's block by a distance of 32 bits", thread_block_short() == thread_block_long() && thread_block_long() == *(u64 *)(thread_block_long() + 0x30));
    say("the flag that tells of cpuid", flags_turned(0x200000) == 0x200000 && flags_turned(0x200000) == 0x200000);
    say("and the flag of a 486", flags_turned(0x40000) == 0x40000 && flags_turned(0x40000) == 0x40000 && flags_turned(0) == 0);
    say("a deep stack", deep(20) == 20 * 22);
    ExitProcess(failures);
}
