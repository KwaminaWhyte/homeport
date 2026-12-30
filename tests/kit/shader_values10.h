// Runs the words of a small shader of models 4 and 5, so that a test can compare numbers. Written from Microsoft's description of the
// words (D3D11TokenizedProgramFormat.hpp) without a look at the compiler. A texture gives made-up numbers that depend on the place.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <vector>

struct ShaderValues10 {
    using Four = std::array<uint32_t, 4>;
    struct Buffer { uint32_t stride = 4; std::vector<uint32_t> words; uint32_t counter = 0; };
    std::map<uint32_t, Four> temps, inputs, outputs, special; // special by the kind of register: oDepth, vThreadID, ...
    std::map<uint32_t, std::vector<Four>> arrays, constants;
    std::map<uint32_t, Buffer> read_only, uav, group;
    std::map<uint32_t, uint32_t> sampler_mode, dimension, uav_kind;
    // Model 5.1 names ranges of registers by an id. Here register r of space s is slot r + 100 * s.
    struct Range { uint32_t head = 0, first = 0, last = 0, space = 0, size = 0; };
    std::map<std::pair<uint32_t, uint32_t>, Range> ranges; // by the kind of register and the id
    uint32_t uneven = 0; // how many operands say that threads side by side may differ
    uint32_t declared_temps = 0;
    bool killed = false;
    std::string trouble;

    static float real(uint32_t u) { float f; std::memcpy(&f, &u, 4); return f; }
    static uint32_t bits(float f) { uint32_t u; std::memcpy(&u, &f, 4); return u; }

    struct Operand {
        uint32_t kind = 0, comps = 0, mode = 0, choose = 0, sign = 0, at[3] = {0, 0, 0}, many = 0;
        Four value = {0, 0, 0, 0};
        uint32_t mask() const { return comps == 2 ? choose & 15 : 1; }
        uint32_t from(uint32_t i) const { return comps != 2 ? 0 : mode == 1 ? choose >> (2 * i) & 3 : mode == 2 ? choose & 3 : i; }
    };
    const std::vector<uint32_t> *code = nullptr;
    void fault(const std::string &what) { if (trouble.empty()) trouble = what; }

    Operand operand(size_t &at)
    {
        const auto next = [&] { return at < code->size() ? (*code)[at++] : (fault("words are missing"), 0u); };
        const uint32_t word = next();
        Operand o;
        o.comps = word & 3, o.mode = word >> 2 & 3, o.choose = word >> 4 & 255, o.kind = word >> 12 & 255, o.many = word >> 20 & 3;
        for (bool more = word >> 31; more;) {
            const uint32_t extended = next();
            if ((extended & 63) == 1) o.sign = extended >> 6 & 3, uneven += extended >> 17 & 1; // 1 negative, 2 without its sign, 3 both
            more = extended >> 31;
        }
        if (o.kind == 4) {
            for (uint32_t i = 0; i < (o.comps == 2 ? 4u : 1u); ++i) o.value[i] = next();
            if (o.comps != 2) o.value = {o.value[0], o.value[0], o.value[0], o.value[0]};
            return o;
        }
        for (uint32_t i = 0; i < o.many; ++i) {
            const uint32_t form = word >> (22 + 3 * i) & 7;
            if (form == 1 || form > 3) fault("a form of index that this test does not know");
            if (form != 2) o.at[i] = next();
            if (form >= 2) { const Operand by = operand(at); o.at[i] += read(by)[0]; }
        }
        if ((*code)[0] % 256 == 0x51 && (o.kind == 6 || o.kind == 7 || o.kind == 8 || o.kind == 30)) in_range(o);
        return o;
    }
    void in_range(Operand &o)
    {
        const auto found = ranges.find({o.kind, o.at[0]});
        if (found == ranges.end()) return fault("no range " + std::to_string(o.at[0]) + " of register kind " + std::to_string(o.kind));
        const Range &r = found->second;
        if (o.many != (o.kind == 8 ? 3u : 2u)) return fault("a register of model 5.1 with another number of indices");
        if (o.at[1] < r.first || o.at[1] > r.last) return fault("register " + std::to_string(o.at[1]) + " is outside of its range");
        if (o.kind == 8 && o.at[2] >= r.size) return fault("a constant behind the end of its buffer");
        const uint32_t slot = o.at[1] + 100 * r.space;
        o.at[0] = slot, o.at[1] = o.at[2];
        if (o.kind == 7) dimension[slot] = r.head >> 11 & 31;
        if (o.kind == 6) sampler_mode[slot] = r.head >> 11 & 15;
        if (o.kind == 30) uav_kind[slot] = r.head & 0x7ff;
    }
    void declare_range(uint32_t head, size_t k, size_t after)
    {
        const uint32_t token = (*code)[k], kind = token >> 12 & 255;
        const size_t rest = (head & 0x7ff) == 88 || (head & 0x7ff) == 89 || (head & 0x7ff) == 156 || (head & 0x7ff) == 158 || (head & 0x7ff) == 162 ? 1 : 0;
        if ((token >> 20 & 3) != 3 || after - k != 5 + rest) return fault("a declaration of model 5.1 that has another form");
        const Range r = {head, (*code)[k + 2], (*code)[k + 3], (*code)[after - 1], rest ? (*code)[k + 4] : 0};
        for (const auto &[key, other] : ranges) if (key.first == kind && other.space == r.space && r.first <= other.last && other.first <= r.last) fault("two ranges share a register");
        if (!ranges.insert({{kind, (*code)[k + 1]}, r}).second) fault("two ranges with one id");
    }
    Four source(const Operand &o)
    {
        static const Four none = {0, 0, 0, 0};
        const auto of = [&](const std::map<uint32_t, Four> &all, uint32_t which, const char *name) {
            const auto found = all.find(which);
            if (found == all.end()) { fault(std::string(name) + std::to_string(which) + " is read before anything is in it"); return none; }
            return found->second;
        };
        const auto among = [&](const std::map<uint32_t, std::vector<Four>> &all, const char *name) {
            const auto found = all.find(o.at[0]);
            if (found == all.end() || o.at[1] >= found->second.size()) { fault(std::string(name) + std::to_string(o.at[0]) + "[" + std::to_string(o.at[1]) + "] is not there"); return none; }
            return found->second[o.at[1]];
        };
        switch (o.kind) {
        case 0: if (o.at[0] >= declared_temps) fault("r" + std::to_string(o.at[0]) + " is not declared"); return temps[o.at[0]];
        case 1: return of(inputs, o.at[0], "v");
        case 3: return among(arrays, "x");
        case 4: return o.value;
        case 8: return among(constants, "cb");
        case 6: case 7: case 30: case 31: return none;
        default: return of(special, o.kind, "register kind ");
        }
    }
    Four read(const Operand &o, bool whole = false)
    {
        const Four all = source(o);
        if (o.kind == 4) return all;
        Four out;
        for (uint32_t i = 0; i < 4; ++i) {
            uint32_t v = all[o.from(i)];
            if (o.sign) v = whole ? 0 - v : o.sign == 1 ? v ^ 0x80000000u : o.sign == 2 ? v & 0x7fffffffu : v | 0x80000000u;
            if (o.sign > 1 && whole) fault("|x| of a whole number");
            out[i] = v;
        }
        return out;
    }
    void write(const Operand &o, const Four &value, bool saturate)
    {
        if (o.kind == 13) return;
        Four *to = nullptr;
        if (o.kind == 0) { if (o.at[0] >= declared_temps) return fault("r" + std::to_string(o.at[0]) + " is not declared"); to = &temps[o.at[0]]; }
        else if (o.kind == 2) to = &outputs[o.at[0]];
        else if (o.kind == 3) {
            if (!arrays.count(o.at[0]) || o.at[1] >= arrays[o.at[0]].size()) return fault("x is written to outside of it");
            to = &arrays[o.at[0]][o.at[1]];
        } else if (o.kind >= 12) to = &special[o.kind];
        else return fault("register kind " + std::to_string(o.kind) + " is written to");
        for (uint32_t i = 0; i < 4; ++i)
            if (o.mask() >> i & 1) (*to)[i] = saturate ? bits(std::fmin(1.f, std::fmax(0.f, real(value[i])))) : value[i];
    }
    Buffer &buffer(const Operand &o)
    {
        auto &all = o.kind == 7 ? read_only : o.kind == 30 ? uav : group;
        if (!all.count(o.at[0])) fault("no buffer " + std::to_string(o.at[0]));
        return all[o.at[0]];
    }
    uint32_t *memory(Buffer &b, uint32_t byte)
    {
        if (byte % 4 || byte / 4 >= b.words.size()) return fault("byte " + std::to_string(byte) + " of a buffer of " + std::to_string(4 * b.words.size())), nullptr;
        return &b.words[byte / 4];
    }
    uint32_t in_structure(const Buffer &b, uint32_t which, uint32_t offset) { if (offset >= b.stride) fault("byte " + std::to_string(offset) + " of an element of " + std::to_string(b.stride)); return which * b.stride + offset; }
    static float round_even(float x) { const float r = std::floor(x), d = x - r; return d < 0.5f ? r : d > 0.5f ? r + 1 : std::fmod(r, 2.f) == 0 ? r : r + 1; }

    size_t length(size_t at) const { return ((*code)[at] & 0x7ff) == 53 ? (*code)[at + 1] : (*code)[at] >> 24 & 127; }
    uint32_t op_at(size_t at) const { return (*code)[at] & 0x7ff; }
    static bool opens(uint32_t op) { return op == 31 || op == 48 || op == 76; }
    static bool closes(uint32_t op) { return op == 21 || op == 22 || op == 23; }
    // From inside a block to the word that ends it, or to one of `also` of the same depth.
    size_t out_of(size_t at, uint32_t end, std::initializer_list<uint32_t> also = {})
    {
        for (int depth = 0; at < code->size(); at += std::max<size_t>(length(at), 1)) {
            const uint32_t op = op_at(at);
            if (!depth && (op == end || std::count(also.begin(), also.end(), op))) return at;
            depth += opens(op), depth -= closes(op);
        }
        return fault("a block does not end"), code->size();
    }

    bool run(const std::vector<uint32_t> &words)
    {
        code = &words;
        if (words.size() < 2 || words[1] != words.size()) return fault("the length is wrong"), false;
        struct Around { uint32_t kind; size_t begin; }; // 31 if, 48 loop, 76 switch
        std::vector<Around> around;
        const auto leave = [&](size_t &at) {
            while (!around.empty() && around.back().kind == 31) at = out_of(at, 21) + 1, around.pop_back();
            if (around.empty()) return fault("break outside of a loop or switch");
            at = out_of(at, around.back().kind == 48 ? 22 : 23) + 1, around.pop_back();
        };
        size_t steps = 0;
        for (size_t at = 2; at < words.size() && trouble.empty();) {
            if (++steps > 200000) return fault("it does not end"), false;
            const uint32_t head = words[at], op = head & 0x7ff;
            const size_t many = length(at), after = at + many;
            if (!many || after > words.size()) return fault("an instruction of no length"), false;
            size_t k = at + 1;
            int moved[3] = {0, 0, 0};
            for (bool more = head >> 31; more && k < after; ++k) {
                for (int i = 0; i < 3 && (words[k] & 63) == 1; ++i) moved[i] = int(words[k] << (19 - 4 * i)) >> 28;
                more = words[k] >> 31;
            }
            at = after;
            // What is there
            if (words[0] % 256 == 0x51 && ((op >= 88 && op <= 90) || (op >= 156 && op <= 158) || op == 161 || op == 162)) { declare_range(head, k, after); continue; }
            if (op >= 88 && op <= 106) {
                if (op == 104) declared_temps = words[k];
                if (op == 105) arrays[words[k]] = std::vector<Four>(words[k + 1], Four{0xdeadbeef, 0xdeadbeef, 0xdeadbeef, 0xdeadbeef});
                if (op == 88) dimension[words[k + 1]] = head >> 11 & 31;
                if (op == 90) sampler_mode[words[k + 1]] = head >> 11 & 15;
                if (op == 89 && constants.count(words[k + 1]) && constants[words[k + 1]].size() < words[k + 2]) fault("a constant buffer is larger than the test's");
                continue;
            }
            if (op == 160) { group[words[k + 1]] = {words[k + 2], std::vector<uint32_t>(words[k + 2] / 4 * words[k + 3], 0), 0}; continue; }
            if (op >= 155 && op <= 162) { if (op >= 156 && op <= 158) uav_kind[words[k + 1]] = op; continue; }
            // Ways
            if (op == 62) return trouble.empty();
            if (op == 48) { around.push_back({48, after}); continue; }
            if (op == 21) { if (!around.empty()) around.pop_back(); continue; }
            if (op == 23) { if (!around.empty()) around.pop_back(); continue; }
            if (op == 18) { at = out_of(after, 21) + 1; if (!around.empty()) around.pop_back(); continue; } // the else of a part that ran
            if (op == 22) { if (around.empty()) return fault("endloop alone"), false; at = around.back().begin; continue; }
            if (op == 2) { leave(at); continue; }
            if (op == 7 || op == 8) {
                if (op == 8) { const uint32_t v = read(operand(k))[0]; if ((v != 0) != ((head >> 18 & 1) != 0)) continue; }
                while (!around.empty() && around.back().kind != 48) around.pop_back();
                if (around.empty()) return fault("continue outside of a loop"), false;
                at = around.back().begin;
                continue;
            }
            if (op == 6 || op == 10) continue; // from the case before it
            if (op == 190) continue;
            if (op == 31 || op == 3 || op == 13) {
                const bool yes = (read(operand(k))[0] != 0) == ((head >> 18 & 1) != 0);
                if (op == 3) { if (yes) leave(at); continue; }
                if (op == 13) { killed |= yes; continue; }
                if (!yes) { at = out_of(after, 21, {18}); if (op_at(at) == 21) { ++at; continue; } ++at; }
                around.push_back({31, 0});
                continue;
            }
            if (op == 76) {
                const uint32_t value = read(operand(k))[0];
                size_t found = 0, other = 0;
                for (size_t c = out_of(after, 23, {6, 10}); op_at(c) != 23 && trouble.empty(); c = out_of(c + length(c), 23, {6, 10})) {
                    size_t from = c + 1;
                    if (op_at(c) == 10) other = c;
                    else if (read(operand(from))[0] == value && !found) found = c;
                }
                if (!found) found = other;
                if (!found) { at = out_of(after, 23) + 1; continue; }
                around.push_back({76, 0}), at = found;
                continue;
            }
            // What it does
            std::vector<Operand> o;
            while (k < after) o.push_back(operand(k));
            if (k != after) return fault("the words of instruction " + std::to_string(op) + " do not end where it does"), false;
            const bool saturate = head >> 13 & 1;
            one(op, head, o, moved, saturate);
        }
        if (trouble.empty()) fault("it ends without ret");
        return false;
    }
    // A made-up picture: numbers that tell the place, the register and the level.
    static Four texture(uint32_t slot, float u, float v, float w, float level) { return {bits(u + slot), bits(v), bits(w), bits(level)}; }
    void one(uint32_t op, uint32_t head, const std::vector<Operand> &o, const int *moved, bool saturate)
    {
        const auto need = [&](size_t n) { if (o.size() != n) fault("instruction " + std::to_string(op) + " with " + std::to_string(o.size()) + " operands"); return o.size() == n; };
        const auto swizzled = [&](const Operand &by, const Four &all) { Four out; for (uint32_t i = 0; i < 4; ++i) out[i] = all[by.from(i)]; return out; };
        const auto each = [&](size_t n, bool whole, const std::function<uint32_t(const uint32_t *)> &what) {
            if (!need(n + 1)) return;
            Four in[3], out;
            for (size_t i = 0; i < n; ++i) in[i] = read(o[i + 1], whole);
            for (size_t i = 0; i < 4; ++i) { const uint32_t x[3] = {in[0][i], in[1][i], in[2][i]}; out[i] = what(x); }
            write(o[0], out, saturate);
        };
        const auto f1 = [&](float (*what)(float)) { each(1, false, [&](const uint32_t *x) { return bits(what(real(x[0]))); }); };
        const auto f2 = [&](const std::function<float(float, float)> &what) { each(2, false, [&](const uint32_t *x) { return bits(what(real(x[0]), real(x[1]))); }); };
        const auto test = [&](const std::function<bool(float, float)> &what) { each(2, false, [&](const uint32_t *x) { return what(real(x[0]), real(x[1])) ? ~0u : 0u; }); };
        const auto w2 = [&](const std::function<uint32_t(uint32_t, uint32_t)> &what) { each(2, true, [&](const uint32_t *x) { return what(x[0], x[1]); }); };
        const auto w1 = [&](const std::function<uint32_t(uint32_t)> &what) { each(1, true, [&](const uint32_t *x) { return what(x[0]); }); };
        switch (op) {
        case 0: return f2([](float a, float b) { return a + b; });
        case 1: return w2([](uint32_t a, uint32_t b) { return a & b; });
        case 11: case 12: case 122: case 123: case 124: case 125: return f1([](float a) { return a * 0.01f; }); // slopes: made up as well
        case 14: return f2([](float a, float b) { return a / b; });
        case 15: case 16: case 17: {
            if (!need(3)) return;
            const Four a = read(o[1]), b = read(o[2]);
            float sum = 0;
            for (size_t i = 0; i < op - 13; ++i) sum += real(a[i]) * real(b[i]);
            return write(o[0], {bits(sum), bits(sum), bits(sum), bits(sum)}, saturate);
        }
        case 24: return test([](float a, float b) { return a == b; });
        case 25: return f1([](float a) { return std::exp2(a); });
        case 26: return f1([](float a) { return a - std::floor(a); });
        case 27: return each(1, false, [](const uint32_t *x) { return (uint32_t)(int)real(x[0]); });
        case 28: return each(1, false, [](const uint32_t *x) { return real(x[0]) < 0 ? 0 : (uint32_t)real(x[0]); });
        case 29: return test([](float a, float b) { return a >= b; });
        case 30: return w2([](uint32_t a, uint32_t b) { return a + b; });
        case 32: return w2([](uint32_t a, uint32_t b) { return a == b ? ~0u : 0; });
        case 33: return w2([](uint32_t a, uint32_t b) { return (int)a >= (int)b ? ~0u : 0; });
        case 34: return w2([](uint32_t a, uint32_t b) { return (int)a < (int)b ? ~0u : 0; });
        case 36: return w2([](uint32_t a, uint32_t b) { return (uint32_t)std::max((int)a, (int)b); });
        case 37: return w2([](uint32_t a, uint32_t b) { return (uint32_t)std::min((int)a, (int)b); });
        case 38: case 78: { // two results: the upper half and the lower one, or the quotient and the rest
            if (!need(4)) return;
            const Four a = read(o[2], true), b = read(o[3], true);
            Four x, y;
            for (size_t i = 0; i < 4; ++i) {
                const int64_t product = (int64_t)(int)a[i] * (int)b[i];
                x[i] = op == 38 ? (uint32_t)(product >> 32) : b[i] ? a[i] / b[i] : ~0u, y[i] = op == 38 ? (uint32_t)product : b[i] ? a[i] % b[i] : ~0u;
            }
            return write(o[0], x, false), write(o[1], y, false);
        }
        case 39: return w2([](uint32_t a, uint32_t b) { return a != b ? ~0u : 0; });
        case 40: return w1([](uint32_t a) { return 0 - a; });
        case 41: return w2([](uint32_t a, uint32_t b) { return a << (b & 31); });
        case 42: return w2([](uint32_t a, uint32_t b) { return (uint32_t)((int)a >> (b & 31)); });
        case 43: return w1([](uint32_t a) { return bits((float)(int)a); });
        case 45: case 46: { // ld, ld2dms
            if (!need(op == 45 ? 3 : 4)) return;
            const Four at = read(o[1], true);
            Four all = texture(o[2].at[0], (float)(int)at[0] + moved[0], (float)(int)at[1] + moved[1], (float)(int)at[2] + moved[2], (float)(op == 45 ? at[3] : read(o[3], true)[0]));
            if (op == 45 && dimension[o[2].at[0]] == 1) { // a buffer with a format has its words from the test
                Buffer &b = buffer(o[2]);
                for (uint32_t i = 0; i < 4; ++i) if (const uint32_t *m = memory(b, 16 * at[0] + 4 * i)) all[i] = *m;
            }
            return write(o[0], swizzled(o[2], all), false);
        }
        case 47: return f1([](float a) { return std::log2(a); });
        case 49: return test([](float a, float b) { return a < b; });
        case 50: return each(3, false, [](const uint32_t *x) { return bits(real(x[0]) * real(x[1]) + real(x[2])); });
        case 51: return f2([](float a, float b) { return std::fmin(a, b); });
        case 52: return f2([](float a, float b) { return std::fmax(a, b); });
        case 54: return each(1, false, [](const uint32_t *x) { return x[0]; });
        case 55: return each(3, false, [](const uint32_t *x) { return x[0] ? x[1] : x[2]; });
        case 56: return f2([](float a, float b) { return a * b; });
        case 57: return test([](float a, float b) { return a != b; });
        case 59: return w1([](uint32_t a) { return ~a; });
        case 60: return w2([](uint32_t a, uint32_t b) { return a | b; });
        case 61: { // the size of a made-up picture, as numbers with a point, their reciprocals or whole ones
            if (!need(3)) return;
            const uint32_t level = read(o[1], true)[0], form = head >> 11 & 3;
            Four all = {64u >> level, 32u >> level, 8, 6};
            if (form != 2) for (size_t i = 0; i < 4; ++i) all[i] = bits(form && i < 2 ? 1.f / (float)all[i] : (float)all[i]);
            return write(o[0], swizzled(o[2], all), false);
        }
        case 64: return f1([](float a) { return round_even(a); });
        case 65: return f1([](float a) { return std::floor(a); });
        case 66: return f1([](float a) { return std::ceil(a); });
        case 67: return f1([](float a) { return std::trunc(a); });
        case 68: return f1([](float a) { return 1 / std::sqrt(a); });
        case 69: case 70: case 71: case 72: case 73: case 74: case 109: case 126: { // samples: the level is what the instruction says, or 0.5
            const size_t want[] = {4, 5, 5, 5, 6, 5}, n = op == 109 ? 4 : op == 126 ? 5 : want[op - 69];
            if (!need(n)) return;
            const Four at = read(o[1]);
            const bool compares = op == 70 || op == 71 || op == 126;
            if (!sampler_mode.count(o[3].at[0])) return fault("a sampler that is not declared");
            if ((sampler_mode[o[3].at[0]] == 1) != compares) return fault("a sampler of the other kind");
            if (!dimension.count(o[2].at[0])) return fault("a texture that is not declared");
            const float more = op == 71 ? 0 : op == 72 ? real(read(o[4])[0]) : op == 74 ? 0.5f + real(read(o[4])[0]) : op == 73 ? real(read(o[4])[0]) + real(read(o[5])[1]) : 0.5f;
            Four all = texture(o[2].at[0], real(at[0]) + (float)moved[0] * 0.25f, real(at[1]) + (float)moved[1] * 0.25f, real(at[2]) + (float)moved[2] * 0.25f, more);
            if (compares) { const float how = real(read(o[4])[0]); all = {bits(real(at[0]) + how), bits(more), 0, 0}; }
            if (op == 109) { const float part = real(all[o[3].from(0)]); all = {bits(part), bits(part + 1), bits(part + 2), bits(part + 3)}; }
            return write(o[0], swizzled(o[2], all), saturate);
        }
        case 75: return f1([](float a) { return std::sqrt(a); });
        case 77: {
            if (!need(3)) return;
            const Four a = read(o[2]);
            Four s, c;
            for (size_t i = 0; i < 4; ++i) s[i] = bits(std::sin(real(a[i]))), c[i] = bits(std::cos(real(a[i])));
            return write(o[0], s, saturate), write(o[1], c, saturate);
        }
        case 79: return w2([](uint32_t a, uint32_t b) { return a < b ? ~0u : 0; });
        case 80: return w2([](uint32_t a, uint32_t b) { return a >= b ? ~0u : 0; });
        case 83: return w2([](uint32_t a, uint32_t b) { return std::max(a, b); });
        case 84: return w2([](uint32_t a, uint32_t b) { return std::min(a, b); });
        case 85: return w2([](uint32_t a, uint32_t b) { return a >> (b & 31); });
        case 86: return w1([](uint32_t a) { return bits((float)a); });
        case 87: return w2([](uint32_t a, uint32_t b) { return a ^ b; });
        case 108: return need(4) ? write(o[0], swizzled(o[2], {bits(1.5f), bits(2.5f), 0, 0}), false) : void();
        case 111: return need(2) ? write(o[0], swizzled(o[1], {head >> 11 & 1 ? 4u : bits(4), 0, 0, 0}), false) : void();
        case 121: { if (!need(2)) return; const Buffer &b = buffer(o[1]); const uint32_t n = (uint32_t)b.words.size() * 4 / std::max(b.stride, 1u); return write(o[0], {n, n, n, n}, false); }
        case 130: return each(1, false, [](const uint32_t *x) { __fp16 h = (__fp16)real(x[0]); uint16_t u; std::memcpy(&u, &h, 2); return (uint32_t)u; });
        case 131: return each(1, false, [](const uint32_t *x) { const uint16_t u = (uint16_t)x[0]; __fp16 h; std::memcpy(&h, &u, 2); return bits((float)h); });
        case 134: return w1([](uint32_t a) { return (uint32_t)__builtin_popcount(a); });
        case 135: return w1([](uint32_t a) { return a ? (uint32_t)__builtin_clz(a) : ~0u; });
        case 136: return w1([](uint32_t a) { return a ? (uint32_t)__builtin_ctz(a) : ~0u; });
        case 137: return w1([](uint32_t a) { const uint32_t x = (int)a < 0 ? ~a : a; return x ? (uint32_t)__builtin_clz(x) : ~0u; });
        case 141: return w1([](uint32_t a) { uint32_t r = 0; for (int i = 0; i < 32; ++i) r |= (a >> i & 1) << (31 - i); return r; });
        case 163: case 165: case 167: { // from a typed, raw or structured buffer
            const size_t n = op == 167 ? 4 : 3;
            if (!need(n)) return;
            Buffer &b = buffer(o[n - 1]);
            const uint32_t which = read(o[1], true)[0], start = op == 163 ? 16 * which : op == 165 ? which : in_structure(b, which, read(o[2], true)[0]);
            Four all = {0, 0, 0, 0};
            for (uint32_t i = 0; i < 4; ++i) {
                bool wanted = false;
                for (uint32_t c = 0; c < 4; ++c) wanted |= (o[0].mask() >> c & 1) && o[n - 1].from(c) == i;
                if (!wanted) continue;
                if (op == 167) (void)in_structure(b, which, read(o[2], true)[0] + 4 * i);
                if (const uint32_t *m = memory(b, start + 4 * i)) all[i] = *m;
            }
            return write(o[0], swizzled(o[n - 1], all), false);
        }
        case 164: case 166: case 168: {
            const size_t n = op == 168 ? 4 : 3;
            if (!need(n)) return;
            Buffer &b = buffer(o[0]);
            const uint32_t which = read(o[1], true)[0], start = op == 164 ? 16 * which : op == 166 ? which : in_structure(b, which, read(o[2], true)[0]);
            const Four v = read(o[n - 1]);
            for (uint32_t i = 0; i < 4; ++i) if (o[0].mask() >> i & 1) if (uint32_t *m = memory(b, start + 4 * i)) *m = v[i];
            return;
        }
        case 178: case 179: { if (!need(2)) return; Buffer &b = buffer(o[1]); const uint32_t n = op == 178 ? b.counter++ : --b.counter; return write(o[0], {n, n, n, n}, false); }
        default: break;
        }
        const bool old = op >= 180 && op <= 189;
        if ((op < 169 || op > 177) && !old) return fault("instruction " + std::to_string(op));
        // In one step: and, or, xor, compare and store, add, max, min of both kinds
        static const uint32_t same[] = {173, 169, 170, 171, 200, 201, 174, 175, 176, 177};
        const uint32_t what = old ? same[op - 180] : op;
        const size_t first = old ? 1 : 0, values = what == 172 || what == 201 ? 2 : 1;
        if (!need(first + 2 + values)) return;
        Buffer &b = buffer(o[first]);
        const Four place = read(o[first + 1], true);
        uint32_t *m = memory(b, o[first].kind == 30 && uav_kind[o[first].at[0]] != 158 ? place[0] : in_structure(b, place[0], place[1]));
        if (!m) return;
        const uint32_t x = read(o[first + 2], true)[0], y = values == 2 ? read(o[first + 3], true)[0] : 0, before = *m;
        switch (what) {
        case 169: *m &= x; break;
        case 170: *m |= x; break;
        case 171: *m ^= x; break;
        case 172: case 201: if (*m == x) *m = y; break;
        case 173: *m += x; break;
        case 174: *m = (uint32_t)std::max((int)*m, (int)x); break;
        case 175: *m = (uint32_t)std::min((int)*m, (int)x); break;
        case 176: *m = std::max(*m, x); break;
        case 177: *m = std::min(*m, x); break;
        default: *m = x;
        }
        if (old) write(o[0], {before, before, before, before}, false);
    }
};
