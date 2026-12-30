/* Reads and runs a preshader. Microsoft has not described them. What stands where was learned from reading MojoShader (see
 * Credits in the README), and checked with the effects of a game; the code is the kit's own. After the version come comments, as
 * in a shader: the table of constants, the output registers (PRSI), the numbers (CLIT) and the instructions (FXLC). */
#include "preshader.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace {
enum : UINT { MOST_REGISTERS = 8192, MOST_TEMPORARIES = 4096, MOST_ONE = 0x10000 };
enum Code : UINT {
    MOVE = 0x100, NEGATE = 0x101, INVERT = 0x103, FRACTION = 0x104, POWER_OF_2 = 0x105, LOG_2 = 0x106, ONE_BY_ROOT = 0x107, SINE = 0x108, COSINE = 0x109,
    ARC_SINE = 0x10a, ARC_COSINE = 0x10b, ARC_TANGENT = 0x10c, LEAST = 0x200, MOST = 0x201, LESS = 0x202, NOT_LESS = 0x203, ADD = 0x204, MULTIPLY = 0x205,
    ARC_TANGENT_2 = 0x206, DIVIDE = 0x208, IF_POSITIVE = 0x300, IF = 0x301, DOT = 0x500, NOISE = 0x502,
    ONE_FIRST = 0xa00, ONE_FIRST_DOT = 0xd00, /* the same as 0x200 and 0x500, with one number in the first place */
};
UINT operands_of(UINT code)
{
    if (code == INVERT || code == MOVE || code == NEGATE || (code >= FRACTION && code <= ARC_TANGENT)) return 1;
    if ((code >= LEAST && code <= ARC_TANGENT_2) || code == DIVIDE || code == DOT || code == NOISE) return 2;
    return code == IF_POSITIVE || code == IF ? 3 : 0;
}
double worked_out(UINT code, double a, double b, double c)
{
    switch (code) {
    case NEGATE: return -a;
    case INVERT: return 1 / a;
    case FRACTION: return a - std::floor(a);
    case POWER_OF_2: return std::exp2(a);
    case LOG_2: return std::log2(std::fabs(a));
    case ONE_BY_ROOT: return 1 / std::sqrt(std::fabs(a));
    case SINE: return std::sin(a);
    case COSINE: return std::cos(a);
    case ARC_SINE: return std::asin(a);
    case ARC_COSINE: return std::acos(a);
    case ARC_TANGENT: return std::atan(a);
    case LEAST: return a < b ? a : b;
    case MOST: return a > b ? a : b;
    case LESS: return a < b;
    case NOT_LESS: return a >= b;
    case ADD: return a + b;
    case MULTIPLY: return a * b;
    case ARC_TANGENT_2: return std::atan2(a, b);
    case DIVIDE: return a / b;
    case IF_POSITIVE: return a >= 0 ? b : c;
    case IF: return a != 0 ? b : c;
    default: return a;
    }
}
}

bool KitPreshader::operand(const DWORD *words, size_t count, size_t &at, UINT width)
{
    Operand o = {};
    if (count - at < 1) return false;
    const DWORD steps = words[at++];
    if (steps > 4 || count - at < (steps + 1) * 2) return false;
    o.first_step = operands_.size(), o.steps = steps;
    for (DWORD i = 0; i <= steps; ++i, at += 2) { /* the numbers that move it, then the operand */
        const DWORD kind = words[at], index = words[at + 1], many = i == steps ? width : 1;
        const bool known = kind == 1 || kind == 2 || kind == 4 || kind == 7;
        const size_t room = kind == 1 ? literals_.size() : kind == 7 ? size_t(MOST_TEMPORARIES) : size_t(MOST_REGISTERS) * 4;
        if (!known || index > room || (i == steps && !steps && many > room - index)) return false;
        const Operand read = {Place(kind), index, 0, 0};
        if (i < steps) {
            if (index >= room) return false;
            operands_.push_back(read);
        } else o.place = read.place, o.index = index;
    }
    std::vector<float> *grown = o.place == Place::INPUT ? &inputs : o.place == Place::OUTPUT ? &outputs : nullptr;
    if (grown && !steps && grown->size() < o.index + width) grown->resize((size_t(o.index) + width + 3) & ~size_t(3));
    operands_.push_back(o);
    return true;
}

bool KitPreshader::read(const BYTE *data, size_t bytes)
{
    std::vector<DWORD> all(bytes / 4);
    if (all.size() < 2) return false;
    memcpy(all.data(), data, all.size() * 4);
    const DWORD *code = nullptr;
    size_t code_words = 0;
    for (size_t at = 1; at + 1 < all.size() && (all[at] & 0xffff) == 0xfffe;) {
        const size_t length = all[at] >> 16 & 0x7fff; /* with the name */
        if (!length || length > all.size() - at - 1) return false;
        const DWORD name = all[at + 1], *words = &all[at + 1] + 1;
        const size_t many = length - 1;
        at += 1 + length;
        if (name == MAKEFOURCC('C', 'T', 'A', 'B')) {
            if (!table && FAILED(kit_d3dx_constant_table(words, many * 4, &table))) return false;
        } else if (name == MAKEFOURCC('C', 'L', 'I', 'T')) {
            if (many < 1 || words[0] > (many - 1) / 2) return false;
            literals_.resize(words[0]);
            if (words[0]) memcpy(literals_.data(), words + 1, size_t(words[0]) * 8);
        } else if (name == MAKEFOURCC('P', 'R', 'S', 'I')) {
            if (many < 7 || words[6] > (many - 7) / 2) return false;
            for (DWORD i = 0; i < words[6]; ++i) {
                const Range range = {words[7 + i * 2], words[8 + i * 2]};
                if (range.first > MOST_REGISTERS || range.count > MOST_REGISTERS - range.first) return false;
                ranges.push_back(range);
                if (outputs.size() < size_t(range.first + range.count) * 4) outputs.resize(size_t(range.first + range.count) * 4);
            }
        } else if (name == MAKEFOURCC('F', 'X', 'L', 'C')) code = words, code_words = many;
    }
    if (!code || !code_words || code[0] > MOST_ONE) return false;
    size_t at = 1;
    for (DWORD i = 0; i < code[0]; ++i) {
        if (code_words - at < 2) return false;
        const DWORD token = code[at++], many = code[at++];
        Instruction one = {token >> 20, token & 0xff, false, operands_.size()};
        if ((one.code & 0xf00) == ONE_FIRST) one.code = one.code - ONE_FIRST + LEAST, one.one_first = true;
        if ((one.code & 0xf00) == ONE_FIRST_DOT) one.code = one.code - ONE_FIRST_DOT + DOT, one.one_first = true;
        if (!one.width || one.width > 4 || !many || operands_of(one.code) != many) return false;
        std::vector<Operand> main;
        for (DWORD j = 0; j <= many; ++j) {
            const bool result = j == many;
            const UINT width = (j == 0 && one.one_first) || (result && (one.code == DOT || one.code == NOISE)) ? 1 : one.width;
            if (!operand(code, code_words, at, width)) return false;
            main.push_back(operands_.back()), operands_.pop_back();
            if (result && main.back().place != Place::OUTPUT && main.back().place != Place::TEMPORARY) return false;
        }
        one.operands = operands_.size();
        operands_.insert(operands_.end(), main.begin(), main.end());
        instructions_.push_back(one);
    }
    temporaries_.resize(MOST_TEMPORARIES);
    if (outputs.empty()) outputs.resize(4);
    return true;
}

size_t KitPreshader::base(const Operand &o) const /* the place moves by whole registers */
{
    double steps = 0;
    for (UINT i = 0; i < o.steps; ++i) steps += number(operands_[o.first_step + i], 0);
    if (!(steps > -double(MOST_REGISTERS)) || !(steps < double(MOST_REGISTERS))) return size_t(-1) / 2;
    return size_t(ptrdiff_t(o.index) + ptrdiff_t(steps) * 4);
}

double KitPreshader::number(const Operand &o, UINT i) const
{
    const size_t at = (o.steps ? base(o) : o.index) + i;
    switch (o.place) {
    case Place::LITERAL: return at < literals_.size() ? literals_[at] : 0;
    case Place::INPUT: return at < inputs.size() ? double(inputs[at]) : 0;
    case Place::OUTPUT: return at < outputs.size() ? double(outputs[at]) : 0;
    default: return at < temporaries_.size() ? temporaries_[at] : 0;
    }
}

void KitPreshader::run()
{
    for (const Instruction &one : instructions_) {
        const Operand *o = &operands_[one.operands];
        const UINT many = operands_of(one.code);
        double results[4] = {};
        UINT width = one.width;
        if (one.code == DOT || one.code == NOISE) {
            for (UINT i = 0; one.code == DOT && i < one.width; ++i) results[0] += number(o[0], one.one_first ? 0 : i) * number(o[1], i);
            static bool said;
            if (one.code == NOISE && !said) said = true, std::fprintf(stderr, "D3DX9: noise() in an effect's preshader is not implemented by the porting kit\n");
            width = 1;
        } else {
            for (UINT i = 0; i < width; ++i) results[i] = worked_out(one.code, number(o[0], one.one_first ? 0 : i), many > 1 ? number(o[1], i) : 0, many > 2 ? number(o[2], i) : 0);
        }
        const Operand &to = o[many];
        const size_t at = to.steps ? base(to) : to.index;
        for (UINT i = 0; i < width; ++i) {
            if (to.place == Place::OUTPUT) { if (at + i < outputs.size()) outputs[at + i] = float(results[i]); }
            else if (at + i < temporaries_.size()) temporaries_[at + i] = results[i];
        }
    }
}
