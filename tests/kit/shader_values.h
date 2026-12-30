// Runs the words of a small Direct3D 9 shader, so that a test can compare numbers. A texture gives made-up numbers that depend on the place and on the sampler.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

struct ShaderValues {
    using Four = std::array<float, 4>;
    std::map<uint32_t, Four> registers; // by kind << 16 | number: 0 r, 1 v, 2 c, 3 t, 4 oPos and oFog, 5 oD, 6 oT or o, 7 i, 8 oC
    std::string trouble;
    static uint32_t place(uint32_t kind, uint32_t number) { return kind << 16 | number; }
    static uint32_t place_of(uint32_t word) { return place((word >> 28 & 7) | (word >> 8 & 0x18), word & 0x7ff); }

    bool killed = false; // by texkill

    Four read(uint32_t word)
    {
        const uint32_t moved = word >> 13 & 1 ? uint32_t(std::lround(registers[place(3, 0)][0])) : 0; // c[a0.x + n]
        const Four from = registers[place_of(word) + moved];
        Four out;
        const uint32_t sign = word >> 24 & 15; // 0 as it is, 1 negative, 11 without its sign, 12 both
        if (sign != 0 && sign != 1 && sign != 11 && sign != 12) trouble = "a modifier that is not of model 2 or 3";
        for (int i = 0; i < 4; ++i) {
            float v = from[word >> (16 + 2 * i) & 3];
            if (sign >= 11) v = std::fabs(v);
            out[size_t(i)] = sign & 1 && sign != 11 ? -v : sign == 12 ? -v : v;
        }
        return out;
    }
    void write(uint32_t word, const Four &value)
    {
        Four &to = registers[place_of(word)];
        for (size_t i = 0; i < 4; ++i)
            if (word >> (16 + i) & 1) to[i] = word >> 20 & 1 ? std::fmin(1.f, std::fmax(0.f, value[i])) : value[i];
    }
    static size_t next(const std::vector<uint32_t> &code, size_t at) { return at + 1 + (code[at] >> 24 & 15); }
    // From inside a block to the word that ends it: `one` or `other` of the same depth.
    static size_t skip(const std::vector<uint32_t> &code, size_t at, uint32_t one, uint32_t other)
    {
        for (int depth = 0; at + 1 < code.size(); at = next(code, at)) {
            const uint32_t op = code[at] & 0xffff;
            if (!depth && (op == one || op == other)) break;
            depth += op == 41 || op == 38;
            depth -= op == 43 || op == 39;
        }
        return at;
    }
    bool run(const std::vector<uint32_t> &code)
    {
        std::vector<std::pair<size_t, int>> loops;
        int steps = 0;
        for (size_t at = 1; at + 1 < code.size() && trouble.empty();) {
            if (++steps > 100000) { trouble = "does not end"; break; }
            const uint32_t op = code[at] & 0xffff, how = code[at] >> 16 & 0xff, words = code[at] >> 24 & 15;
            uint32_t own[16] = {}; // without the words that name a0
            for (size_t i = 0, k = 0; i < words && at + 1 + i < code.size(); ++i) {
                own[k++] = code[at + 1 + i];
                if (op != 31 && op != 81 && op != 48 && code[at + 1 + i] >> 13 & 1) ++i;
            }
            const uint32_t *w = own;
            const size_t after = next(code, at);
            at = after;
            if (op == 31) continue;
            if (op == 81 || op == 48) {
                Four v;
                for (size_t i = 0; i < 4; ++i) { if (op == 81) memcpy(&v[i], w + 1 + i, 4); else v[i] = float(int(w[1 + i])); }
                registers[place_of(w[0])] = v;
                continue;
            }
            if (op == 38) { loops.push_back({after, int(read(w[0])[0])}); if (loops.back().second < 1) trouble = "a loop of no turns"; continue; }
            if (op == 39) { if (--loops.back().second > 0) at = loops.back().first; else loops.pop_back(); continue; }
            if (op == 41 || op == 44 || op == 45) { // if, break, and break on a condition
                const float a = op == 44 ? 0 : read(w[0])[0], b = op == 44 ? 0 : read(w[1])[0];
                const bool yes = op == 44 || (how == 1 ? a > b : how == 2 ? a == b : how == 3 ? a >= b : how == 4 ? a < b : how == 5 ? a != b : a <= b);
                if (op == 41 && !yes) at = next(code, skip(code, after, 42, 43));
                if (op != 41 && yes) { // out of the loop, from any number of conditions
                    for (int depth = 0; depth || (code[at] & 0xffff) != 39; at = next(code, at)) depth += (code[at] & 0xffff) == 38, depth -= (code[at] & 0xffff) == 39;
                    at = next(code, at), loops.pop_back();
                }
                continue;
            }
            if (op == 42) { at = next(code, skip(code, after, 43, 43)); continue; }
            if (op == 43) continue;
            if (op == 65) {
                for (size_t i = 0; i < 4; ++i) killed |= (w[0] >> (16 + i) & 1) && registers[place_of(w[0])][i] < 0;
                continue;
            }
            if (op == 66 || op == 93 || op == 95) {
                const Four p = read(w[1]);
                const float over = op == 66 && how == 1 ? 1 / p[3] : 1, more = op == 95 || how == 2 ? p[3] : 0, number = float(w[2] & 15);
                write(w[0], {std::sin(p[0] * over + number), std::cos(p[1] * over + number), std::sin((p[0] + p[1]) * over) * 0.5f, 0.5f + 0.1f * more});
                continue;
            }
            Four a = {}, b = {}, c = {}, out = {};
            if (words > 1) a = read(w[1]);
            if (words > 2) b = read(w[2]);
            if (words > 3) c = read(w[3]);
            for (size_t i = 0; i < 4; ++i) {
                switch (op) {
                case 1: case 46: out[i] = a[i]; break;
                case 2: out[i] = a[i] + b[i]; break;
                case 3: out[i] = a[i] - b[i]; break;
                case 4: out[i] = a[i] * b[i] + c[i]; break;
                case 5: out[i] = a[i] * b[i]; break;
                case 6: out[i] = 1 / a[i]; break;
                case 7: out[i] = 1 / std::sqrt(std::fabs(a[i])); break;
                case 8: out[i] = a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; break;
                case 9: out[i] = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3]; break;
                case 10: out[i] = std::fmin(a[i], b[i]); break;
                case 11: out[i] = std::fmax(a[i], b[i]); break;
                case 12: out[i] = a[i] < b[i]; break;
                case 13: out[i] = a[i] >= b[i]; break;
                case 14: out[i] = std::exp2(a[i]); break;
                case 15: out[i] = std::log2(std::fabs(a[i])); break;
                case 18: out[i] = a[i] * (b[i] - c[i]) + c[i]; break;
                case 19: out[i] = a[i] - std::floor(a[i]); break;
                case 32: out[i] = std::pow(std::fabs(a[i]), b[i]); break;
                case 33: out[i] = i < 3 ? a[(i + 1) % 3] * b[(i + 2) % 3] - a[(i + 2) % 3] * b[(i + 1) % 3] : 0; break;
                case 35: out[i] = std::fabs(a[i]); break;
                case 37: out[i] = i == 0 ? std::cos(a[i]) : i == 1 ? std::sin(a[i]) : 0; break;
                case 80: out[i] = a[i] > 0.5f ? b[i] : c[i]; break;
                case 91: case 92: out[i] = a[i] * 0.01f; break; // slopes: made up as well
                case 88: out[i] = a[i] >= 0 ? b[i] : c[i]; break;
                default: trouble = "instruction " + std::to_string(op);
                }
            }
            if ((op == 14 || op == 15 || op == 32) && ((w[1] >> 16 & 0xff) % 0x55 || (words > 2 && (w[2] >> 16 & 0xff) % 0x55))) trouble = "a number instruction with more than one number";
            write(w[0], out);
        }
        return trouble.empty();
    }
};
