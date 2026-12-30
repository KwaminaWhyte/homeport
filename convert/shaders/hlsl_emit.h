// What the small HLSL compiler makes of a shader before it has a form of its own: a list of instructions on any number of registers.
// This is the boundary between the language and what comes out: hlsl_words.h makes the words of models 2 and 3 from an Emitter.
#ifndef CONVERT_HLSL_EMIT_H
#define CONVERT_HLSL_EMIT_H

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <utility>
#include <vector>

namespace hlsl {
namespace {

constexpr int OP_EXP = 14, OP_LOG = 15, OP_CRS = 33, OP_SINCOS = 37, OP_MOVA = 46, OP_TEXKILL = 65, OP_DSX = 91, OP_DSY = 92;
constexpr int OP_MOV = 1, OP_ADD = 2, OP_SUB = 3, OP_MAD = 4, OP_MUL = 5, OP_RCP = 6, OP_RSQ = 7, OP_DP3 = 8, OP_DP4 = 9, OP_MIN = 10, OP_MAX = 11,
    OP_SLT = 12, OP_SGE = 13, OP_LRP = 18, OP_FRC = 19, OP_DCL = 31, OP_POW = 32, OP_ABS = 35, OP_REP = 38, OP_ENDREP = 39,
    OP_IFC = 41, OP_ELSE = 42, OP_ENDIF = 43, OP_BREAK = 44, OP_DEFI = 48, OP_TEXLD = 66, OP_CND = 80,
    OP_DEF = 81, OP_TEXLDD = 93, OP_TEXLDL = 95;

inline uint32_t float_bits(float f) { uint32_t u; std::memcpy(&u, &f, 4); return u; }
struct ConstEntry { int reg = 0, used = 0; float v[4] = {0, 0, 0, 0}; };
struct Dcl { int reg_type = 0, reg_index = 0, usage = 0, usage_index = 0, texture_type = 0; };
struct Src {
    bool fixed = false;
    int reg_type = 0, reg_index = 0, vreg = -1;
    uint8_t swiz[4] = {0, 1, 2, 3};
    uint8_t mod = 0;
    bool relative = false; // the address register is added to reg_index
};
struct Dst {
    bool fixed = false;
    int reg_type = 0, reg_index = 0, vreg = -1;
    uint8_t mask = 0xF;
    bool saturate = false; // cut to 0 to 1
};
struct IR {
    int opcode = 0, ctrl = 0;
    bool has_dst = false;
    Dst dst;
    std::vector<Src> src;
};
struct Emitter {
    std::vector<IR> code;
    std::vector<Dcl> dcls;
    std::vector<ConstEntry> constants;
    std::vector<std::pair<int, int>> int_defs;
    std::vector<int> born; // of each register, how much code there was when it was asked for
    bool ps2 = false, ps3 = false, vs2 = false, vs3 = false; // the model

    int new_vreg() { return born.push_back((int)code.size()), (int)born.size() - 1; }
    // What nothing reads is not worked out. Backwards, because what is left out reads something too.
    void drop_unused()
    {
        std::vector<int> reads(born.size());
        const auto count = [&](const IR &ins, int by) {
            for (const Src &s : ins.src) if (!s.fixed) reads[(size_t)s.vreg] += by;
            if (ins.opcode == OP_TEXKILL) reads[(size_t)ins.dst.vreg] += by; // written as a destination, and it is read
        };
        for (const IR &ins : code) count(ins, 1);
        for (size_t i = code.size(); i--;) {
            if (!code[i].has_dst || code[i].dst.fixed || reads[(size_t)code[i].dst.vreg]) continue;
            count(code[i], -1);
            code[i].opcode = 0;
        }
        std::vector<int> before; // where each instruction is now
        size_t kept = 0;
        for (IR &ins : code) {
            before.push_back((int)kept);
            if (ins.opcode) { if (&code[kept] != &ins) code[kept] = std::move(ins); ++kept; }
        }
        before.push_back((int)kept);
        code.resize(kept);
        for (int &b : born) b = before[(size_t)b];
    }
};

}
}

#endif
