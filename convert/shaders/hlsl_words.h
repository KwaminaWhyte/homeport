// The words of a Direct3D 9 shader, models 2 and 3, from the instructions that the small HLSL compiler has made.
#ifndef CONVERT_HLSL_WORDS_H
#define CONVERT_HLSL_WORDS_H

#include "hlsl_emit.h"

#include <limits>

namespace hlsl {
namespace {

// An input of a pixel shader of model 2: a coordinate is in t, a colour in v, each with the number of its semantic
// (Microsoft's "ps_2_0 Registers"). Anything else has no register: NOWHERE, which nothing may read.
enum { NOWHERE = 15 };
inline void place_ps2(int usage, int number, int &type, int &index)
{
    const bool coordinate = usage == 5 && number < 8, colour = usage == 10 && number < 2;
    type = coordinate ? 3 : 1;
    index = coordinate || colour ? number : NOWHERE;
}
// What a vertex shader of model 2 writes has a register of its own for each meaning, and no declaration
// (Microsoft's "vs_2_0 Registers"): oPos, oFog and oPts, oD0 and oD1, oT0 to oT7.
inline void place_vs2(int usage, int number, int &type, int &index)
{
    const bool single = number == 0 && (usage == 0 || usage == 11 || usage == 4);
    type = usage == 5 ? 6 : usage == 10 ? 5 : 4;
    index = !single ? number : usage == 0 ? 0 : usage == 11 ? 1 : 2;
    if (!single && !(usage == 5 && number < 8) && !(usage == 10 && number < 2))
        throw std::runtime_error("shader: vs_2_0 writes only POSITION, FOG, PSIZE, COLOR0, COLOR1 and TEXCOORD0 to 7");
}

struct Words {
    Emitter &from;
    std::vector<IR> &code = from.code;
    std::vector<Dcl> &dcls = from.dcls;

    // A pixel shader has no position among its inputs. A struct shared with the vertex shader names it all the same.
    void drop_unreadable()
    {
        for (size_t i = 0; (from.ps2 || from.ps3) && i < dcls.size(); ++i) {
            const bool place = dcls[i].reg_type == 17; // vPos and vFace: there when they are used
            if (!place && (dcls[i].reg_type != 1 || (from.ps2 ? dcls[i].reg_index != NOWHERE : dcls[i].usage != 0))) continue;
            bool read = false;
            for (const IR &ins : code)
                for (const Src &s : ins.src) read |= s.fixed && s.reg_type == dcls[i].reg_type && s.reg_index == dcls[i].reg_index;
            if (read && place) continue;
            if (read) throw std::runtime_error(from.ps2 ? "shader: ps_2_0 reads only TEXCOORD0 to 7, COLOR0 and COLOR1" : "shader: a pixel shader cannot read POSITION");
            dcls.erase(dcls.begin() + (long)i--);
        }
    }

    // Gives each register the parts that it needs of one that a shader has, so that a number and a vector of three can share it.
    // For instructions that work part by part the parts of what they read move along.
    void share_registers(std::vector<int> &alloc, const std::vector<int> &live, const std::vector<int> &first, const std::vector<int> &last, size_t most)
    {
        enum : uint8_t { ALIKE, ANYWHERE, HERE }; // how a result may move
        const auto moves = [](int opcode) -> uint8_t {
            switch (opcode) {
            case OP_MOV: case OP_ADD: case OP_SUB: case OP_MAD: case OP_MUL: case OP_MIN: case OP_MAX: case OP_SLT: case OP_SGE: case OP_LRP: case OP_FRC: case OP_ABS: case OP_CND: case OP_DSX: case OP_DSY: return ALIKE;
            case OP_RCP: case OP_RSQ: case OP_DP3: case OP_DP4: case OP_EXP: case OP_LOG: case OP_POW: return ANYWHERE; // one number for every part
            default: return HERE;
            }
        };
        std::vector<int> parts(alloc.size()), by(alloc.size()); // what is written of each; how far it is moved
        std::vector<bool> stays(alloc.size());
        for (const IR &ins : code) {
            if (!ins.has_dst || ins.dst.fixed) continue;
            parts[(size_t)ins.dst.vreg] |= ins.dst.mask;
            if (moves(ins.opcode) == HERE) stays[(size_t)ins.dst.vreg] = true;
        }
        std::vector<int> until(most * 4, -1); // the last use of what is in each part
        alloc.assign(alloc.size(), -1);
        for (int v : live) {
            const int need = parts[(size_t)v];
            int best = 0;
            for (size_t r = 0; r < most; ++r) {
                int free = 0;
                for (int c = 0; c < 4; ++c) free |= (until[r * 4 + (size_t)c] < first[(size_t)v]) << c;
                for (int shift = 0; shift < 4 && need << shift < 16; ++shift) {
                    if ((shift && stays[(size_t)v]) || (free & need << shift) != need << shift) continue;
                    int left = 5; // the fuller the register is then, the better
                    for (int c = 0; c < 4; ++c) left -= (free & ~(need << shift)) >> c & 1;
                    if (left > best) best = left, alloc[(size_t)v] = (int)r, by[(size_t)v] = shift;
                }
            }
            if (!best) throw std::runtime_error("shader: needs more temporary registers than there are");
            for (int c = 0; c < 4; ++c) if (need << by[(size_t)v] >> c & 1) until[(size_t)alloc[(size_t)v] * 4 + (size_t)c] = last[(size_t)v];
        }
        for (IR &ins : code) {
            for (Src &s : ins.src) if (!s.fixed) for (uint8_t &c : s.swiz) c = (uint8_t)std::min(c + by[(size_t)s.vreg], 3);
            const int shift = ins.has_dst && !ins.dst.fixed ? by[(size_t)ins.dst.vreg] : 0;
            if (!shift) continue;
            ins.dst.mask = (uint8_t)(ins.dst.mask << shift);
            if (moves(ins.opcode) != ALIKE) continue;
            for (Src &s : ins.src) for (int c = 3; c >= 0; --c) s.swiz[c] = s.swiz[std::max(c - shift, 0)];
        }
    }
    void allocate_registers(std::vector<int> &alloc)
    {
        const size_t count = from.born.size();
        std::vector<int> first(count, std::numeric_limits<int>::max()), last(count, -1);
        const auto touch = [&](bool fixed, int vreg, int pos) {
            if (fixed || vreg < 0) return;
            first[(size_t)vreg] = std::min(first[(size_t)vreg], pos), last[(size_t)vreg] = std::max(last[(size_t)vreg], pos);
        };
        std::vector<std::pair<int, int>> loops; // the inner ones first
        std::vector<int> open;
        for (int i = 0; i < (int)code.size(); ++i) {
            const IR &ins = code[(size_t)i];
            if (ins.has_dst) touch(ins.dst.fixed, ins.dst.vreg, i);
            for (const Src &s : ins.src) touch(s.fixed, s.vreg, i);
            if (ins.opcode == OP_REP) open.push_back(i);
            if (ins.opcode == OP_ENDREP) loops.push_back({open.back(), i}), open.pop_back();
        }
        // What is older than a loop and used in it must last to its end: the next turn may read it.
        for (const auto &[begin, end] : loops) {
            for (size_t v = 0; v < count; ++v)
                if (from.born[v] <= begin && last[v] > begin && first[v] < end) first[v] = std::min(first[v], begin), last[v] = std::max(last[v], end);
        }
        std::vector<int> live;
        for (size_t v = 0; v < count; ++v) if (last[v] >= 0) live.push_back((int)v);
        std::stable_sort(live.begin(), live.end(), [&](int a, int b) { return first[(size_t)a] < first[(size_t)b]; });
        const size_t most = from.ps2 ? 16 : from.vs2 ? 12 : 32; // model 2 has 12 for a vertex shader
        std::vector<int> until(most, -1); // the last use of what is in each
        alloc.assign(count, -1);
        for (int v : live) {
            size_t r = 0;
            while (r < most && until[r] >= first[(size_t)v]) ++r;
            if (r == most) return share_registers(alloc, live, first, last, most);
            until[r] = last[(size_t)v], alloc[(size_t)v] = (int)r;
        }
    }
    static uint32_t reg_bits(bool fixed, int reg_type, int index, int allocated)
    {
        int type = fixed ? reg_type : 0;
        int idx = fixed ? index : allocated;
        return 0x80000000u | ((uint32_t)(type & 7) << 28) | ((uint32_t)((type >> 3) & 3) << 11) | (uint32_t)(idx & 0x7ff);
    }
    std::vector<uint32_t> encode(uint32_t version)
    {
        std::vector<int> alloc;
        allocate_registers(alloc);
        std::vector<uint32_t> out;
        out.push_back(version);
        for (const Dcl &d : dcls) {
            uint32_t inst = (uint32_t)OP_DCL | (2u << 24);
            uint32_t dcltok = 0x80000000u | (uint32_t)(d.usage & 0xf) | ((uint32_t)(d.usage_index & 0xf) << 16) |
                ((uint32_t)(d.texture_type & 0xf) << 27);
            uint32_t dst = reg_bits(true, d.reg_type, d.reg_index, 0) | (0xFu << 16);
            out.push_back(inst); out.push_back(dcltok); out.push_back(dst);
        }
        for (const ConstEntry &c : from.constants) {
            bool used = false;
            for (const IR &ins : code) for (const Src &s : ins.src) used |= s.fixed && s.reg_type == 2 && s.reg_index == c.reg;
            if (!used) continue;
            out.push_back((uint32_t)OP_DEF | (5u << 24));
            out.push_back(reg_bits(true, 2, c.reg, 0) | (0xFu << 16));
            for (int i = 0; i < 4; ++i) out.push_back(float_bits(c.v[i]));
        }
        for (const auto &d : from.int_defs) {
            out.push_back((uint32_t)OP_DEFI | (5u << 24));
            out.push_back(reg_bits(true, 7, d.first, 0) | (0xFu << 16));
            out.push_back((uint32_t)d.second); out.push_back(0); out.push_back(1); out.push_back(0);
        }
        for (const IR &ins : code) {
            uint32_t count = (ins.has_dst ? 1u : 0u) + (uint32_t)ins.src.size();
            for (const Src &s : ins.src) count += s.relative;
            out.push_back((uint32_t)ins.opcode | (uint32_t)((ins.ctrl & 0xff) << 16) | (count << 24));
            if (ins.has_dst)
                out.push_back(reg_bits(ins.dst.fixed, ins.dst.reg_type, ins.dst.reg_index, ins.dst.vreg >= 0 ? alloc[ins.dst.vreg] : 0) |
                    ((uint32_t)(ins.dst.mask & 0xf) << 16) | (ins.dst.saturate ? 1u << 20 : 0));
            for (const Src &s : ins.src) {
                uint32_t sw = ((uint32_t)(s.swiz[0] & 3)) | ((uint32_t)(s.swiz[1] & 3) << 2) |
                    ((uint32_t)(s.swiz[2] & 3) << 4) | ((uint32_t)(s.swiz[3] & 3) << 6);
                out.push_back(reg_bits(s.fixed, s.reg_type, s.reg_index, s.vreg >= 0 ? alloc[s.vreg] : 0) |
                    (sw << 16) | ((uint32_t)(s.mod & 0xf) << 24) | (s.relative ? 1u << 13 : 0));
                if (s.relative) out.push_back(0xb0000000u); // a0.x
            }
        }
        out.push_back(0x0000FFFFu);
        return out;
    }
};

}
}

#endif
