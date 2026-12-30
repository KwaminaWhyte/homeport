// What the small HLSL compiler makes of a shader of models 4 and 5 before it has a form of its own: a list of instructions on any number
// of registers, with whole numbers as whole numbers. hlsl_dxbc.h makes the words from it.
#ifndef CONVERT_HLSL_CODE10_H
#define CONVERT_HLSL_CODE10_H

#include "hlsl_internal.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace hlsl10 {
namespace {

// The numbers of the instructions and kinds of registers, from Microsoft's description of the format (D3D11TokenizedProgramFormat.hpp).
enum Op {
    ADD = 0, AND = 1, BREAK = 2, BREAKC = 3, CASE = 6, CONTINUE = 7, DEFAULT = 10, DERIV_X = 11, DERIV_Y = 12, DISCARD = 13, DIV = 14, DP2 = 15, DP3 = 16, DP4 = 17, ELSE = 18, ENDIF = 21, ENDLOOP = 22,
    ENDSWITCH = 23, EQ = 24, EXP = 25, FRC = 26, FTOI = 27, FTOU = 28, GE = 29, IADD = 30, IF = 31, IEQ = 32, IGE = 33, ILT = 34, IMAX = 36, IMIN = 37, IMUL = 38, INE = 39, INEG = 40, ISHL = 41, ISHR = 42,
    ITOF = 43, LD = 45, LD_MS = 46, LOG = 47, LOOP = 48, LT = 49, MAD = 50, MIN = 51, MAX = 52, MOV = 54, MOVC = 55, MUL = 56, NE = 57, NOT = 59, OR = 60, RESINFO = 61, RET = 62, ROUND_NE = 64, ROUND_NI = 65,
    ROUND_PI = 66, ROUND_Z = 67, RSQ = 68, SAMPLE = 69, SAMPLE_C = 70, SAMPLE_C_LZ = 71, SAMPLE_L = 72, SAMPLE_D = 73, SAMPLE_B = 74, SQRT = 75, SWITCH = 76, SINCOS = 77, UDIV = 78, ULT = 79, UGE = 80,
    UMAX = 83, UMIN = 84, USHR = 85, UTOF = 86, XOR = 87, LOD = 108, GATHER4 = 109, SAMPLE_INFO = 111, BUFINFO = 121, DERIV_X_COARSE = 122, DERIV_X_FINE = 123, DERIV_Y_COARSE = 124, DERIV_Y_FINE = 125, GATHER4_C = 126,
    F32TOF16 = 130, F16TOF32 = 131, COUNTBITS = 134, FIRSTBIT_HI = 135, FIRSTBIT_LO = 136, FIRSTBIT_SHI = 137, BFREV = 141, LD_UAV_TYPED = 163, STORE_UAV_TYPED = 164, LD_RAW = 165, STORE_RAW = 166,
    LD_STRUCTURED = 167, STORE_STRUCTURED = 168, ATOMIC_AND = 169, IMM_ATOMIC_ALLOC = 178, IMM_ATOMIC_CONSUME = 179, IMM_ATOMIC_IADD = 180, SYNC = 190,
    NOTHING = -1,
};
enum File { TEMP = 0, INPUT = 1, OUTPUT = 2, ARRAY = 3, LITERAL = 4, SAMPLER = 6, RESOURCE = 7, CONSTANT = 8, DEPTH = 12, NULL_FILE = 13, COVERAGE = 15, UAV = 30, GROUP = 31, THREAD = 32, THREAD_GROUP = 33,
    THREAD_IN_GROUP = 34, COVERAGE_IN = 35, THREAD_FLAT = 36, DEPTH_GREATER = 38, DEPTH_LESS = 39 };
enum : uint32_t { SATURATE = 1u << 13, IF_TRUE = 1u << 18 };

enum class Num : uint8_t { Float, Int, Uint, Bool }; // true is all bits set, as the comparisons give it

inline uint32_t bits_of(float f) { uint32_t u; std::memcpy(&u, &f, 4); return u; }
inline float float_of(uint32_t u) { float f; std::memcpy(&f, &u, 4); return f; }

// One to four numbers of one register, or known ones.
struct Val {
    Num num = Num::Float;
    int n = 1;
    int file = LITERAL, a = 0, b = 0; // which register: b is the one of a block or an array, a the block or the array
    int rel = -1, rel_at = 0;         // a register, and the number in it that is added to b
    int block = 0, block_rel = -1;    // of a constant in an array of buffers: which of them, and a register that is added to it
    bool uneven = false;              // NonUniformResourceIndex: beside this one, the shader may run with another number
    uint8_t swiz[4] = {0, 1, 2, 3};
    bool neg = false, abs = false;
    uint32_t bits[4] = {0, 0, 0, 0};
    bool known() const { return file == LITERAL; }
};
struct Dst {
    int file = TEMP, a = 0, b = 0, rel = -1, rel_at = 0;
    uint8_t mask = 15;
    bool uneven = false;
};
struct Ins {
    int op = 0;
    uint32_t how = 0;
    std::vector<Dst> dst;
    std::vector<Val> src;
    int offset[3] = {0, 0, 0}; // in texels
    int line = 0;
    int scalars = 0;           // of its last arguments, that are one number
};

inline Val literal_bits(uint32_t bits, Num num) { Val v; v.num = num; for (uint32_t &b : v.bits) b = bits; return v; }
inline Val number(float f) { return literal_bits(bits_of(f), Num::Float); }
inline Val whole_number(int i, Num num = Num::Int) { return literal_bits((uint32_t)i, num); }
inline Val truth_of(bool yes) { return literal_bits(yes ? ~0u : 0, Num::Bool); }
inline Val component(const Val &v, int i)
{
    Val one = v;
    if (v.n == 1) i = 0;
    one.n = 1;
    std::fill(one.swiz, one.swiz + 4, v.swiz[i]), std::fill(one.bits, one.bits + 4, v.bits[i]);
    return one;
}
inline Val first(const Val &v, int n) { Val cut = v; cut.n = std::min(n, v.n); return cut; }
inline bool same_register(const Val &x, const Val &y) { return x.file == y.file && x.a == y.a && x.b == y.b && x.rel == y.rel && x.rel_at == y.rel_at && x.block == y.block && x.block_rel == y.block_rel && x.neg == y.neg && x.abs == y.abs; }

// What an instruction makes of known numbers, for each of them on its own. False: that is left to the shader.
inline bool folded(int op, const uint32_t *x, uint32_t &out)
{
    const float f = float_of(x[0]), g = float_of(x[1]);
    const auto give = [&](float r) { out = bits_of(r); return std::isfinite(r); };
    const auto yes = [&](bool r) { out = r ? ~0u : 0; return true; };
    const int i = (int)x[0], j = (int)x[1];
    switch (op) {
    case ADD: return give(f + g);
    case MUL: return give(f * g);
    case DIV: return give(f / g);
    case MAD: return give(f * g + float_of(x[2]));
    case MIN: return give(std::fmin(f, g));
    case MAX: return give(std::fmax(f, g));
    case LT: return yes(f < g);
    case GE: return yes(f >= g);
    case EQ: return yes(f == g);
    case NE: return yes(f != g);
    case FRC: return give(f - std::floor(f));
    case EXP: return give(std::exp2(f));
    case LOG: return give(std::log2(f));
    case SQRT: return give(std::sqrt(f));
    case RSQ: return give(1 / std::sqrt(f));
    case ROUND_NE: return give(std::nearbyint(f));
    case ROUND_NI: return give(std::floor(f));
    case ROUND_PI: return give(std::ceil(f));
    case ROUND_Z: return give(std::trunc(f));
    case FTOI: return std::fabs(f) < 2147483000.f && (out = (uint32_t)(int)f, true);
    case FTOU: return f >= 0 && f < 4294967000.f && (out = (uint32_t)f, true);
    case ITOF: return give((float)i);
    case UTOF: return give((float)x[0]);
    case IADD: return out = x[0] + x[1], true;
    case IMUL: return out = x[0] * x[1], true;
    case INEG: return out = 0 - x[0], true;
    case UDIV: return x[1] && (out = x[0] / x[1], true);
    case IEQ: return yes(x[0] == x[1]);
    case INE: return yes(x[0] != x[1]);
    case ILT: return yes(i < j);
    case IGE: return yes(i >= j);
    case ULT: return yes(x[0] < x[1]);
    case UGE: return yes(x[0] >= x[1]);
    case IMAX: return out = i > j ? x[0] : x[1], true;
    case IMIN: return out = i < j ? x[0] : x[1], true;
    case UMAX: return out = std::max(x[0], x[1]), true;
    case UMIN: return out = std::min(x[0], x[1]), true;
    case ISHL: return out = x[0] << (x[1] & 31), true;
    case USHR: return out = x[0] >> (x[1] & 31), true;
    case ISHR: return out = (uint32_t)(i >> (x[1] & 31)), true;
    case AND: return out = x[0] & x[1], true;
    case OR: return out = x[0] | x[1], true;
    case XOR: return out = x[0] ^ x[1], true;
    case NOT: return out = ~x[0], true;
    case MOVC: return out = x[0] ? x[1] : x[2], true;
    default: return false;
    }
}

struct Code {
    std::vector<Ins> code;
    std::vector<int> born;         // of each register, how much code there was when it was asked for
    std::vector<bool> changes;     // whether it is written more than once: a variable
    std::vector<int> array_sizes;  // of the arrays that a number picks from while the shader runs
    int line = 0;

    int new_register(bool variable = false)
    {
        if (born.size() > 2000000) throw std::runtime_error("the shader is too long");
        born.push_back((int)code.size()), changes.push_back(variable);
        return (int)born.size() - 1;
    }
    static Val at_register(int reg, int n, Num num) { Val v; v.file = TEMP, v.a = reg, v.n = n, v.num = num; return v; }
    // Each of the four places says what it reads: one number goes to all.
    static Val spread(Val v)
    {
        for (int i = v.n; i < 4; ++i) v.swiz[i] = v.swiz[v.n - 1], v.bits[i] = v.bits[v.n - 1];
        return v;
    }
    Ins &put(int op, std::vector<Dst> dst, std::vector<Val> src, uint32_t how = 0)
    {
        if (code.size() > 400000) throw std::runtime_error("the shader is too long");
        Ins ins;
        ins.op = op, ins.how = how, ins.dst = std::move(dst), ins.line = line;
        for (const Val &v : src) ins.src.push_back(spread(v));
        code.push_back(std::move(ins));
        return code.back();
    }
    static Dst to(int reg, int n) { Dst d; d.a = reg, d.mask = (uint8_t)((1u << n) - 1); return d; }
    // A result in a register of its own, or known when all that it is made of is.
    Val made(int op, int n, Num num, const std::vector<Val> &src)
    {
        bool known = true, uneven = false;
        for (const Val &v : src) known = known && v.known(), uneven = uneven || v.uneven;
        if (known) {
            Val out;
            out.num = num, out.n = n;
            for (int i = 0; i < n && known; ++i) {
                uint32_t in[3] = {0, 0, 0};
                for (size_t k = 0; k < src.size() && k < 3; ++k) in[k] = spread(src[k]).bits[i];
                known = src.size() <= 3 && folded(op, in, out.bits[i]);
            }
            if (known) return out;
        }
        const int reg = new_register();
        std::vector<Dst> dst = {to(reg, n)};
        Dst none; none.file = NULL_FILE, none.mask = 0;
        if (op == IMUL) dst.insert(dst.begin(), none); // the upper half first
        if (op == UDIV) dst.push_back(none);           // the rest second
        put(op, dst, src);
        Val out = at_register(reg, n, num);
        return out.uneven = uneven, out;
    }

    // -- When all is known --------------------------------------------------------------------------------------

    template <class F> static void registers_read(const Ins &ins, F &&use)
    {
        for (const Val &v : ins.src) {
            if (v.file == TEMP) use(v.a);
            if (v.rel >= 0) use(v.rel);
            if (v.block_rel >= 0) use(v.block_rel);
        }
        for (const Dst &d : ins.dst) if (d.rel >= 0) use(d.rel);
    }
    static bool only_gives(const Ins &ins) // it does nothing but write to registers
    {
        if (ins.dst.empty() || (ins.op >= STORE_UAV_TYPED && ins.op != LD_RAW && ins.op != LD_STRUCTURED)) return false;
        for (const Dst &d : ins.dst) if (d.file != TEMP && d.file != NULL_FILE) return false;
        return true;
    }
    void drop_unused()
    {
        for (bool again = true; again;) {
            again = false;
            std::vector<int> reads(born.size());
            for (const Ins &ins : code) registers_read(ins, [&](int r) { ++reads[(size_t)r]; });
            for (size_t i = code.size(); i--;) {
                if (code[i].op == NOTHING || !only_gives(code[i])) continue;
                bool wanted = false;
                for (const Dst &d : code[i].dst) wanted |= d.file == TEMP && reads[(size_t)d.a];
                if (wanted) continue;
                registers_read(code[i], [&](int r) { --reads[(size_t)r]; });
                code[i].op = NOTHING;
                again = true;
            }
        }
    }
    // The registers of the shader, as few as lie side by side. One that a loop goes on using is kept for the whole loop.
    int place_registers()
    {
        std::vector<int> begin(born.size(), -1), end(born.size(), -1);
        std::vector<std::pair<int, int>> loops;
        std::vector<size_t> open;
        const auto seen = [&](int r, int at) { if (begin[(size_t)r] < 0) begin[(size_t)r] = born[(size_t)r]; end[(size_t)r] = at; };
        for (int i = 0; i < (int)code.size(); ++i) {
            const Ins &ins = code[(size_t)i];
            if (ins.op == LOOP) open.push_back(loops.size()), loops.push_back({i, i});
            if (ins.op == ENDLOOP) loops[open.back()].second = i, open.pop_back();
            if (ins.op == NOTHING) continue;
            registers_read(ins, [&](int r) { seen(r, i); });
            for (const Dst &d : ins.dst) if (d.file == TEMP) seen(d.a, i);
        }
        std::vector<int> order;
        for (int r = 0; r < (int)born.size(); ++r) {
            if (begin[(size_t)r] < 0) continue;
            order.push_back(r);
            for (size_t l = loops.size(); l--;) { // the inner ones first
                const auto &[from, till] = loops[l];
                if (begin[(size_t)r] <= from && end[(size_t)r] > from && end[(size_t)r] < till) end[(size_t)r] = till;
            }
        }
        std::stable_sort(order.begin(), order.end(), [&](int x, int y) { return begin[(size_t)x] < begin[(size_t)y]; });
        std::vector<int> place(born.size(), -1);
        std::set<int> free;
        std::vector<std::pair<int, int>> ends; // a heap: when, and which
        const auto later = [](const std::pair<int, int> &x, const std::pair<int, int> &y) { return x > y; };
        int count = 0;
        for (int r : order) {
            while (!ends.empty() && ends.front().first < begin[(size_t)r]) free.insert(ends.front().second), std::pop_heap(ends.begin(), ends.end(), later), ends.pop_back();
            const int at = free.empty() ? count++ : *free.begin();
            if (!free.empty()) free.erase(free.begin());
            place[(size_t)r] = at;
            ends.push_back({end[(size_t)r], at}), std::push_heap(ends.begin(), ends.end(), later);
        }
        if (count > 4096) throw std::runtime_error("the shader needs more than 4096 registers");
        for (Ins &ins : code) {
            if (ins.op == NOTHING) continue;
            for (Val &v : ins.src) { if (v.file == TEMP) v.a = place[(size_t)v.a]; if (v.rel >= 0) v.rel = place[(size_t)v.rel]; if (v.block_rel >= 0) v.block_rel = place[(size_t)v.block_rel]; }
            for (Dst &d : ins.dst) { if (d.file == TEMP) d.a = place[(size_t)d.a]; if (d.rel >= 0) d.rel = place[(size_t)d.rel]; }
        }
        return count;
    }
};

}
}

#endif
