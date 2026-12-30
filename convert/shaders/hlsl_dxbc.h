// The words of a shader of models 4 and 5 and the file around them ("DXBC"): the instructions, what goes in and out, and what D3DReflect
// tells of its constants and textures. The format is in Microsoft's D3D11TokenizedProgramFormat.hpp.
#ifndef CONVERT_HLSL_DXBC_H
#define CONVERT_HLSL_DXBC_H

#include "dxbc.h"
#include "hlsl_places10.h"

namespace hlsl10 {
namespace {

struct Element { // of what goes in or out
    std::string name, how;
    int index = 0, system = 0, file = INPUT, reg = 0, first = 0, n = 4;
    Num num = Num::Float;
    uint8_t mask() const { return (uint8_t)(((1 << n) - 1) << first); }
};
enum Kind { PIXEL = 0, VERTEX = 1, COMPUTE = 5 };

struct Writer {
    Places &shader;
    Kind kind;
    int model; // 0x40, 0x41, 0x50 or 0x51
    std::vector<Element> in, out;
    int threads[3] = {1, 1, 1};
    bool early = false; // [earlydepthstencil]
    std::map<const Global *, std::vector<uint32_t>> first_values = {};
    std::vector<uint32_t> words = {};
    std::map<int, uint8_t> read = {}; // of each input register

    // -- Instructions ------------------------------------------------------------------------------------------

    struct Index { int number, rel = -1, rel_at = 0; }; // rel: a register that is added to it
    // Model 5.1 names a range of registers by its id, and then the register in its space.
    std::vector<Index> indices(const Val &v) const
    {
        const bool ranges = model >= 0x51;
        switch (v.file) {
        case TEMP: case INPUT: case OUTPUT: case GROUP: return {{v.a}};
        case ARRAY: return {{v.a}, {v.b, v.rel, v.rel_at}};
        case CONSTANT: {
            const Block &block = shader.blocks[(size_t)v.a];
            if (!ranges) return {{block.reg}, {v.b, v.rel, v.rel_at}};
            return {{block.id}, {block.reg + v.block, v.block_rel}, {v.b, v.rel, v.rel_at}};
        }
        case SAMPLER: case RESOURCE: case UAV: {
            const Resource &r = shader.resources[(size_t)v.a];
            if (!ranges) return {{r.reg + v.b}};
            return {{r.id}, {r.reg + v.b, v.rel, v.rel_at}};
        }
        default: return {};
        }
    }
    void place(std::vector<uint32_t> &to, uint32_t token, const Val &v, uint32_t sign = 0) const
    {
        const std::vector<Index> all = indices(v);
        const bool picks = v.file == CONSTANT ? v.block_rel >= 0 : (v.file == SAMPLER || v.file == RESOURCE || v.file == UAV) && v.rel >= 0;
        const uint32_t more = sign | (picks && v.uneven ? 1u << 17 | 1 : 0); // the word behind the first one, if there is something to say
        token |= (uint32_t)v.file << 12 | (uint32_t)all.size() << 20 | (more ? 1u << 31 : 0);
        for (size_t i = 0; i < all.size(); ++i) if (all[i].rel >= 0) token |= (all[i].number ? 3u : 2u) << (22 + 3 * i);
        to.push_back(token);
        if (more) to.push_back(more);
        for (const Index &i : all) {
            if (i.rel < 0 || i.number) to.push_back((uint32_t)i.number);
            if (i.rel >= 0) to.push_back(0x0010000au | (uint32_t)i.rel_at << 4), to.push_back((uint32_t)i.rel);
        }
    }
    void source(std::vector<uint32_t> &to, const Val &v, bool one, bool picks) const
    {
        if (v.known()) {
            to.push_back(one ? 0x00004001 : 0x00004002);
            to.insert(to.end(), v.bits, v.bits + (one ? 1 : 4));
            return;
        }
        uint32_t token = 2 | 1 << 2; // four numbers, with a swizzle
        if (v.file == SAMPLER && !picks) token = 0;
        else if (one || v.file == SAMPLER) token = 2 | 2 << 2 | (uint32_t)v.swiz[0] << 4;
        else for (int i = 0; i < 4; ++i) token |= (uint32_t)v.swiz[i] << (4 + 2 * i);
        place(to, token, v, v.neg && v.abs ? 0xc1 : v.abs ? 0x81 : v.neg ? 0x41 : 0);
    }
    void instruction(const Ins &ins)
    {
        std::vector<uint32_t> out_words = {0};
        const bool moves = ins.offset[0] || ins.offset[1] || ins.offset[2];
        if (moves) out_words.push_back(1u | (uint32_t)(ins.offset[0] & 15) << 9 | (uint32_t)(ins.offset[1] & 15) << 13 | (uint32_t)(ins.offset[2] & 15) << 17);
        const auto write = [&](const Dst &d) {
            const bool whole = d.file == NULL_FILE || (ins.op >= ATOMIC_AND && (d.file == UAV || d.file == GROUP));
            Val at;
            at.file = d.file, at.a = d.a, at.b = d.b, at.rel = d.rel, at.rel_at = d.rel_at, at.uneven = d.uneven;
            place(out_words, whole ? 0 : d.file == DEPTH || d.file == COVERAGE || d.file == DEPTH_GREATER || d.file == DEPTH_LESS ? 1u : 2u | (uint32_t)d.mask << 4, at);
        };
        for (const Dst &d : ins.dst) write(d);
        for (size_t i = 0; i < ins.src.size(); ++i) {
            const bool resource = ins.src[i].file == RESOURCE || ins.src[i].file == UAV || ins.src[i].file == GROUP;
            source(out_words, ins.src[i], !resource && i + (size_t)ins.scalars >= ins.src.size(), ins.op == GATHER4 || ins.op == GATHER4_C);
        }
        out_words[0] = (uint32_t)ins.op | ins.how | (uint32_t)out_words.size() << 24 | (moves ? 1u << 31 : 0);
        words.insert(words.end(), out_words.begin(), out_words.end());
    }
    void line(uint32_t op, std::vector<uint32_t> rest)
    {
        words.push_back(op | (uint32_t)(rest.size() + 1) << 24);
        words.insert(words.end(), rest.begin(), rest.end());
    }

    // -- What is there -----------------------------------------------------------------------------------------

    static uint32_t returned_as(const Type &t) { const Num num = num_of(t); return num == Num::Float ? 5 : num == Num::Int ? 3 : 4; }
    // Of model 5.1: a range of registers with its id, the first and the last one, and behind the rest the space.
    void declare_range(uint32_t op, int file, int id, int reg, int count, uint32_t space, std::vector<uint32_t> rest = {})
    {
        rest.insert(rest.begin(), {0x00300e46u | (uint32_t)file << 12, (uint32_t)id, (uint32_t)reg, count == NO_BOUND ? ~0u : (uint32_t)(reg + count - 1)});
        rest.push_back(space), line(op, rest);
    }
    void declare_resource(const Resource &r)
    {
        if (model >= 0x51) {
            const bool uav = r.file == UAV;
            const auto range = [&](uint32_t op, std::vector<uint32_t> rest) { declare_range(op, r.file, r.id, r.reg, r.count, r.space, std::move(rest)); };
            if (r.file == SAMPLER) range(90 | (uint32_t)r.compares << 11, {});
            else if (is_raw(r.type)) range(uav ? 157 : 161, {});
            else if (is_structured(r.type)) range((uav ? 158 : 162) | (r.counted ? 1u << 23 : 0), {(uint32_t)shader.size_of(r.element, Layout::Tight)});
            else range((uav ? 156 : 88) | (uint32_t)shape_of(r.type.object).dimension << 11, {returned_as(r.element) * 0x1111});
            return;
        }
        for (int i = 0; i < r.count; ++i) {
            const uint32_t reg = (uint32_t)(r.reg + i);
            if (r.file == SAMPLER) { line(90 | (uint32_t)r.compares << 11, {0x00106000, reg}); continue; }
            const bool uav = r.file == UAV;
            const uint32_t place_word = uav ? 0x0011e000 : 0x00107000;
            if (is_raw(r.type)) line(uav ? 157 : 161, {place_word, reg});
            else if (is_structured(r.type)) line((uav ? 158 : 162) | (r.counted ? 1u << 23 : 0), {place_word, reg, (uint32_t)shader.size_of(r.element, Layout::Tight)});
            else line((uav ? 156 : 88) | (uint32_t)shape_of(r.type.object).dimension << 11, {place_word, reg, returned_as(r.element) * 0x1111});
        }
    }
    // How the numbers of a pixel come from the corners of its triangle.
    static uint32_t between(const Element &e)
    {
        const auto has = [&](const char *word) { return e.how.find(word) != std::string::npos; };
        if (e.num != Num::Float || has("nointerpolation")) return 1;
        if (e.system == 1) return has("sample") ? 7 : has("centroid") ? 5 : 4;
        if (has("noperspective")) return has("sample") ? 7 : has("centroid") ? 5 : 4;
        return has("sample") ? 6 : has("centroid") ? 3 : 2;
    }
    static bool made_by_the_card(int system) { return system >= 6 && system <= 10; } // the number of a vertex, which side is in front, ...
    void declare(int temps)
    {
        if (model >= 0x50) line(106 | 1 << 11 | (uint32_t)early << 13, {}); // it may put sums in another order
        for (const Block &b : shader.blocks) {
            const uint32_t op = 89 | (uint32_t)b.moving << 11, size = (uint32_t)(b.size + 15) / 16;
            if (b.used && model >= 0x51) declare_range(op, CONSTANT, b.id, b.reg, b.count, b.space, {size});
            else if (b.used) line(op, {0x00208e46, (uint32_t)b.reg, size});
        }
        for (const int file : {(int)SAMPLER, (int)RESOURCE, (int)UAV}) for (const Resource &r : shader.resources) if (r.used && r.file == file) declare_resource(r);
        for (const Element &e : in) {
            const uint8_t used = (uint8_t)(read[e.file == INPUT ? e.reg : -e.file] & e.mask());
            if (!used) continue;
            const uint32_t token = 2u | (uint32_t)used << 4 | (uint32_t)e.file << 12;
            if (e.file != INPUT) { line(95, {token}); continue; }
            const uint32_t reg = (uint32_t)e.reg, name = (uint32_t)e.system;
            if (kind == VERTEX) {
                if (made_by_the_card(e.system)) line(96, {token | 1 << 20, reg, name});
                else line(95, {token | 1 << 20, reg});
            } else if (made_by_the_card(e.system)) line(99 | 1 << 11, {token | 1 << 20, reg, name});
            else if (e.system) line(100 | between(e) << 11, {token | 1 << 20, reg, name});
            else line(98 | between(e) << 11, {token | 1 << 20, reg});
        }
        for (const Element &e : out) {
            if (e.file != OUTPUT) { line(101, {1u | (uint32_t)e.file << 12}); continue; }
            const uint32_t token = 2u | (uint32_t)e.mask() << 4 | OUTPUT << 12 | 1 << 20;
            if (e.system && kind != PIXEL) line(103, {token, (uint32_t)e.reg, (uint32_t)e.system});
            else line(101, {token, (uint32_t)e.reg});
        }
        if (temps) line(104, {(uint32_t)temps});
        for (size_t i = 0; i < shader.array_sizes.size(); ++i) line(105, {(uint32_t)i, (uint32_t)shader.array_sizes[i], 4});
        for (size_t i = 0; i < shader.shared.size(); ++i) line(160, {0x0011f000, (uint32_t)i, (uint32_t)shader.shared[i].stride, (uint32_t)shader.shared[i].count});
        if (kind == COMPUTE) line(155, {(uint32_t)threads[0], (uint32_t)threads[1], (uint32_t)threads[2]});
    }

    // -- What reflection tells ---------------------------------------------------------------------------------

    struct Bytes {
        std::vector<uint8_t> data;
        std::map<std::string, uint32_t> texts = {};
        uint32_t size() const { return (uint32_t)data.size(); }
        void word(uint32_t v) { dxbc_add(data, v); }
        void half(uint32_t v) { data.push_back((uint8_t)v), data.push_back((uint8_t)(v >> 8)); }
        void set(uint32_t at, uint32_t v) { for (int i = 0; i < 4; ++i) data[at + (uint32_t)i] = (uint8_t)(v >> 8 * i); }
        uint32_t text(const std::string &t)
        {
            const auto found = texts.find(t);
            if (found != texts.end()) return found->second;
            const uint32_t at = size();
            data.insert(data.end(), t.begin(), t.end()), data.push_back(0);
            while (data.size() % 4) data.push_back(0xab);
            return texts[t] = at;
        }
    };
    static std::vector<uint8_t> chunk(const char *name, const std::vector<uint8_t> &data)
    {
        std::vector<uint8_t> all(name, name + 4);
        dxbc_add(all, (uint32_t)data.size());
        all.insert(all.end(), data.begin(), data.end());
        while (all.size() % 4) all.push_back(0);
        return all;
    }
    static std::vector<uint8_t> signature(const std::vector<Element> &all, const std::map<int, uint8_t> *used)
    {
        Bytes b;
        b.word((uint32_t)all.size()), b.word(8);
        for (const Element &e : all) {
            const bool lies = e.file == INPUT || e.file == OUTPUT;
            b.word(0), b.word((uint32_t)e.index), b.word((uint32_t)(e.system >= 64 ? 0 : e.system)), b.word(e.num == Num::Float ? 3 : e.num == Num::Int ? 2 : 1), b.word(lies ? (uint32_t)e.reg : ~0u);
            uint8_t both = used ? 0 : (uint8_t)(15 & ~e.mask()); // what is read of an input, and what is never written of an output
            if (used && used->count(e.reg)) both = (uint8_t)(used->at(e.reg) & e.mask());
            b.data.push_back(e.mask()), b.data.push_back(both), b.data.push_back(0), b.data.push_back(0);
        }
        for (size_t i = 0; i < all.size(); ++i) { const uint32_t at = b.text(all[i].name); b.set((uint32_t)(8 + 24 * i), at); }
        return b.data;
    }
    uint32_t describe(Bytes &b, const Type &t) const
    {
        const Num num = num_of(t);
        const uint32_t kind_number = t.is_struct() ? 0 : num == Num::Bool ? 1 : num == Num::Int ? 2 : num == Num::Uint ? 19 : 3;
        const uint32_t group = t.is_struct() ? 5 : t.rows ? (t.by_rows ? 2 : 3) : t.comps > 1 ? 1 : 0;
        std::vector<std::array<uint32_t, 3>> members;
        uint32_t columns = (uint32_t)t.comps;
        if (t.is_struct()) {
            int at = 0;
            columns = 0;
            for (const Field &f : shader.program->structs.at(t.name).fields) {
                at = shader.place_of(f.type, at, Layout::Constants);
                const uint32_t name = b.text(f.name), type = describe(b, f.type);
                members.push_back({name, type, (uint32_t)at});
                at += shader.size_of(f.type, Layout::Constants);
                columns += (uint32_t)((f.type.rows ? f.type.rows : 1) * f.type.comps * std::max(f.type.elements, 1));
            }
        }
        const uint32_t list = b.size();
        for (const auto &m : members) for (uint32_t x : m) b.word(x);
        std::string name = t.is_struct() ? t.name : num == Num::Bool ? "bool" : num == Num::Int ? "int" : num == Num::Uint ? "uint" : "float";
        if (!t.is_struct() && t.rows) name += std::to_string(t.rows) + "x" + std::to_string(t.comps);
        else if (!t.is_struct() && t.comps > 1) name += std::to_string(t.comps);
        const uint32_t name_at = model >= 0x50 ? b.text(name) : 0, at = b.size();
        b.half(group), b.half(kind_number), b.half(t.rows ? (uint32_t)t.rows : 1), b.half(columns), b.half((uint32_t)t.elements), b.half((uint32_t)members.size()), b.word(members.empty() ? 0 : list);
        if (model >= 0x50) for (int i = 0; i < 4; ++i) b.word(0);
        if (model >= 0x50) b.word(name_at);
        return at;
    }
    struct Bound { std::string name; uint32_t type, returns, dimension, samples, reg, count, flags, space, id; };
    static uint32_t bound_count(int count) { return count == NO_BOUND ? 0 : (uint32_t)count; }
    std::vector<Bound> bound() const
    {
        std::vector<Bound> all;
        for (const int file : {(int)SAMPLER, (int)RESOURCE, (int)UAV}) for (const Resource &r : shader.resources) {
            if (!r.used || r.file != file) continue;
            Bound b = {r.name, 2, 0, 0, 0, (uint32_t)r.reg, bound_count(r.count), 0, r.space, (uint32_t)r.id};
            const std::string &o = r.type.object;
            if (file == SAMPLER) b.type = 3, b.flags = r.compares ? 2 : 0;
            else if (is_raw(r.type)) b.type = file == UAV ? 8 : 7, b.returns = 6, b.dimension = file == UAV ? 1 : 11;
            else if (is_structured(r.type)) {
                b.type = o[0] == 'A' ? 9 : o[0] == 'C' ? 10 : file == UAV ? (r.counted ? 11 : 6) : 5;
                b.returns = 6, b.dimension = 1, b.samples = (uint32_t)shader.size_of(r.element, Layout::Tight);
            } else {
                static const uint32_t shapes[] = {0, 1, 2, 4, 6, 8, 9, 3, 5, 7, 10}; // D3D_SRV_DIMENSION
                const int shape = shape_of(o).dimension;
                b.type = file == UAV ? 4 : 2, b.returns = returned_as(r.element), b.dimension = shapes[shape];
                b.samples = shape == 4 || shape == 9 ? 0 : ~0u, b.flags = (uint32_t)(r.element.comps - 1) << 2;
            }
            if (r.placed) b.flags |= 1; // D3D_SIF_USERPACKED
            all.push_back(b);
        }
        for (const Block &b : shader.blocks) if (b.used) all.push_back({b.name, 0, 0, 0, 0, (uint32_t)b.reg, bound_count(b.count), b.name[0] != '$', b.space, (uint32_t)b.id});
        return all;
    }
    std::vector<uint8_t> reflection(const std::set<const Global *> &used) const
    {
        Bytes b;
        const bool five = model >= 0x50;
        const std::vector<Bound> all = bound();
        std::vector<const Block *> blocks;
        for (const Block &x : shader.blocks) if (x.used) blocks.push_back(&x);
        const uint32_t head = five ? 60 : 28, bound_at = head, each_bound = model >= 0x51 ? 40 : 32, blocks_at = bound_at + each_bound * (uint32_t)all.size();
        b.word((uint32_t)blocks.size()), b.word(blocks.empty() ? 0 : blocks_at), b.word((uint32_t)all.size()), b.word(all.empty() ? 0 : bound_at);
        b.word((uint32_t)(kind == PIXEL ? 0xffff : kind == VERTEX ? 0xfffe : 0x4353) << 16 | (uint32_t)(model >> 4) << 8 | (uint32_t)(model & 15)), b.word(0x100), b.word(0);
        if (five) { b.data.insert(b.data.end(), {'R', 'D', '1', '1'}); for (uint32_t x : {60u, 24u, each_bound, 40u, 36u, 12u, 0u}) b.word(x); }
        b.data.resize(blocks_at + 24 * blocks.size());
        b.set(24, b.text("the kit's HLSL compiler"));
        for (size_t i = 0; i < all.size(); ++i) {
            const Bound &x = all[i];
            const uint32_t values[] = {b.text(x.name), x.type, x.returns, x.dimension, x.samples, x.reg, x.count, x.flags, x.space, x.id};
            for (uint32_t k = 0; k < each_bound / 4; ++k) b.set(bound_at + each_bound * (uint32_t)i + 4 * k, values[k]);
        }
        for (size_t i = 0; i < blocks.size(); ++i) {
            const Block &x = *blocks[i];
            const uint32_t name = b.text(x.name), list = b.size(), each = five ? 40 : 24, at = blocks_at + 24 * (uint32_t)i;
            b.data.resize(b.data.size() + each * x.variables.size());
            for (size_t k = 0; k < x.variables.size(); ++k) {
                const Global &g = *x.variables[k].first;
                uint32_t value = 0;
                const auto first = first_values.find(&g);
                const uint32_t name_at = b.text(g.name), type = describe(b, g.type);
                if (first != first_values.end()) { value = b.size(); for (uint32_t w : first->second) b.word(w); }
                const uint32_t values[] = {name_at, (uint32_t)x.variables[k].second, (uint32_t)shader.size_of(g.type, Layout::Constants), used.count(&g) ? 2u : 0u, type, value, ~0u, 0, ~0u, 0};
                for (uint32_t w = 0; w < each / 4; ++w) b.set(list + each * (uint32_t)k + 4 * w, values[w]);
            }
            const uint32_t values[] = {name, (uint32_t)x.variables.size(), list, (uint32_t)(x.size + 15) / 16 * 16, 0, 0};
            for (uint32_t k = 0; k < 6; ++k) b.set(at + 4 * k, values[k]);
        }
        return b.data;
    }
    std::vector<uint8_t> counted(int temps, uint32_t declarations) const
    {
        std::vector<uint32_t> n(model >= 0x50 ? 37 : 29);
        n[1] = (uint32_t)temps, n[3] = declarations;
        for (const Ins &ins : shader.code) {
            if (ins.op == NOTHING) continue;
            ++n[0];
            const int op = ins.op;
            const bool real = op == ADD || op == DIV || op == MAD || op == MUL || op == MIN || op == MAX || (op >= DP2 && op <= DP4) || op == EXP || op == LOG || op == RSQ || op == SQRT || op == SINCOS || op == FRC
                || op == LT || op == GE || op == EQ || op == NE || (op >= ROUND_NE && op <= ROUND_Z);
            const bool unsigned_one = op == UDIV || op == ULT || op == UGE || op == UMAX || op == UMIN || op == USHR, whole = (op >= IADD && op <= ISHR && op != IF);
            n[4] += real, n[5] += whole, n[6] += unsigned_one;
            n[8] += op == IF || op == LOOP || op == BREAKC || op == SWITCH;
            n[14] += op == SAMPLE || op == SAMPLE_L, n[15] += op == LD || op == LD_MS, n[16] += op == SAMPLE_C || op == SAMPLE_C_LZ, n[17] += op == SAMPLE_B, n[18] += op == SAMPLE_D;
            n[19] += op == MOV, n[20] += op == MOVC, n[21] += op == FTOI || op == FTOU || op == ITOF || op == UTOF;
        }
        std::vector<uint8_t> data;
        for (uint32_t w : n) dxbc_add(data, w);
        return data;
    }

    // -- The whole file ----------------------------------------------------------------------------------------

    std::vector<uint8_t> file(int temps, const std::set<const Global *> &used)
    {
        for (const Ins &ins : shader.code) {
            if (ins.op == NOTHING) continue;
            for (const Val &v : ins.src) if (v.file == INPUT || v.file >= THREAD) for (const uint8_t s : v.swiz) read[v.file == INPUT ? v.a : -v.file] |= (uint8_t)(1u << s);
        }
        words = {(uint32_t)kind << 16 | (uint32_t)model, 0};
        declare(temps);
        uint32_t declarations = 0;
        for (size_t at = 2; at < words.size(); at += words[at] >> 24 & 127) ++declarations;
        for (const Ins &ins : shader.code) if (ins.op != NOTHING) instruction(ins);
        words[1] = (uint32_t)words.size();
        std::vector<uint8_t> code;
        for (uint32_t w : words) dxbc_add(code, w);
        std::vector<Element> in_registers;
        for (const Element &e : in) if (e.file == INPUT) in_registers.push_back(e);
        return dxbc_container({chunk("RDEF", reflection(used)), chunk("ISGN", signature(in_registers, &read)), chunk("OSGN", signature(out, nullptr)), chunk(model >= 0x50 ? "SHEX" : "SHDR", code), chunk("STAT", counted(temps, declarations))});
    }
};

}
}

#endif
