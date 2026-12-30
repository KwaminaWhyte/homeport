// The small HLSL compiler for shader models 4 and 5, of Direct3D 10, 11 and 12: vertex, pixel and compute shaders. It finds what the
// entry point reads and writes, gives registers to it, and makes the file that the program is given ("DXBC").
#include "hlsl_compile.h"
#include "hlsl_body10.h"
#include "hlsl_dxbc.h"

namespace hlsl10 {
namespace {

std::string lower(std::string s) { for (char &c : s) c = (char)std::tolower((unsigned char)c); return s; }

// The names that the card itself knows ("Semantics"): the number of each, or 0 for a name between the shaders alone.
struct Meaning { int system = 0, file = 0; };
Meaning meaning_of(const std::string &semantic, Kind kind, bool out)
{
    const std::string name = lower(semantic);
    if (name.compare(0, 3, "sv_")) return {0, out ? OUTPUT : INPUT};
    const std::string what = name.substr(3);
    const auto one_of = [&](const std::map<std::string, Meaning> &all) {
        const auto found = all.find(what);
        if (found == all.end()) fail(semantic + (out ? " is not something that this shader gives" : " is not something that this shader is given"));
        return found->second;
    };
    if (kind == VERTEX && !out) { if (what == "position") return {0, INPUT}; return one_of({{"vertexid", {6, INPUT}}, {"instanceid", {8, INPUT}}}); }
    if (kind == VERTEX) return one_of({{"position", {1, OUTPUT}}, {"clipdistance", {2, OUTPUT}}, {"culldistance", {3, OUTPUT}}, {"rendertargetarrayindex", {4, OUTPUT}}, {"viewportarrayindex", {5, OUTPUT}}});
    if (kind == PIXEL && !out) return one_of({{"position", {1, INPUT}}, {"clipdistance", {2, INPUT}}, {"culldistance", {3, INPUT}}, {"rendertargetarrayindex", {4, INPUT}}, {"viewportarrayindex", {5, INPUT}},
        {"primitiveid", {7, INPUT}}, {"isfrontface", {9, INPUT}}, {"sampleindex", {10, INPUT}}, {"coverage", {66, COVERAGE_IN}}});
    if (kind == PIXEL) return one_of({{"target", {64, OUTPUT}}, {"depth", {65, DEPTH}}, {"depthgreaterequal", {67, DEPTH_GREATER}}, {"depthlessequal", {68, DEPTH_LESS}}, {"coverage", {66, COVERAGE}}});
    if (out) fail("a compute shader returns nothing");
    return one_of({{"dispatchthreadid", {0, THREAD}}, {"groupid", {0, THREAD_GROUP}}, {"groupthreadid", {0, THREAD_IN_GROUP}}, {"groupindex", {0, THREAD_FLAT}}});
}

struct Compiler : Body {
    Kind kind = VERTEX;
    int model = 0x40;
    std::vector<Element> in, out;

    // -- What goes in and out ----------------------------------------------------------------------------------

    struct Leaf { Type type; std::string semantic, how; int index; }; // a number or vector
    void collect(const Type &t, const std::string &semantic, int index, const std::string &how, std::vector<Leaf> &all) const
    {
        if (t.is_object()) fail("a texture or stream among the values of the entry point is not supported yet");
        if (t.is_struct()) {
            if (t.elements) fail("an array of structs among the values of the entry point is not supported yet");
            for (const Field &f : program->structs.at(t.name).fields) {
                if (f.semantic.empty() && !f.type.is_struct()) fail("the field " + f.name + " of " + t.name + " needs a semantic");
                collect(f.type, f.semantic, f.semantic_index, how + f.how, all);
            }
            return;
        }
        if (semantic.empty()) fail("a value of the entry point needs a semantic");
        leaves(t, 0, Layout::Registers, [&](const Type &leaf, const std::vector<int> &) { all.push_back({leaf, semantic, how, index++}); });
    }
    // Values that lie side by side in one register, where they fit and come to the pixels in the same way.
    void place(std::vector<Element> &all, bool pack)
    {
        struct Row { uint8_t used; uint32_t way; int system; };
        std::vector<Row> rows;
        for (Element &e : all) {
            if (e.file != INPUT && e.file != OUTPUT) continue;
            if (e.system == 64) { if (e.index > 7) fail("SV_Target" + std::to_string(e.index)); e.reg = e.index; continue; }
            const uint32_t way = Writer::between(e);
            const bool alone = !pack || (e.system && e.system != 2 && e.system != 3);
            size_t row = alone ? rows.size() : 0;
            for (; row < rows.size(); ++row) {
                if (rows[row].system != e.system || rows[row].way != way) continue;
                e.first = 0;
                while (e.first + e.n <= 4 && rows[row].used & e.mask()) ++e.first;
                if (e.first + e.n <= 4) break;
            }
            if (row == rows.size()) e.first = 0, rows.push_back({(uint8_t)(alone ? 15 : 0), way, alone ? -1 : e.system});
            rows[row].used |= e.mask(), e.reg = (int)row;
        }
        if (rows.size() > (model >= 0x41 || kind == PIXEL ? 32u : 16u)) fail("too many values go in or out");
    }
    size_t add(std::vector<Element> &to, const Type &t, const std::string &semantic, int index, const std::string &how, bool is_out)
    {
        std::vector<Leaf> all;
        collect(t, semantic, index, how, all);
        for (const Leaf &l : all) {
            const Meaning m = meaning_of(l.semantic, kind, is_out);
            Element e;
            e.name = l.semantic, e.how = l.how, e.index = l.index, e.system = m.system, e.file = m.file, e.num = num_of(l.type), e.n = l.type.comps;
            for (const Element &other : to) if (other.index == e.index && lower(other.name) == lower(e.name)) fail("two values are named " + e.name + std::to_string(e.index));
            to.push_back(e);
        }
        return all.size();
    }

    // -- Textures, buffers and constants -------------------------------------------------------------------------

    void find_globals(const std::set<std::string> &used)
    {
        const auto in_space = [&](const std::string &name, uint32_t space) { if (space && !five_one) fail(name + " lies in another space of registers, which is of model 5.1"); };
        std::vector<int> ends(program->blocks.size() + 1);
        blocks.resize(program->blocks.size() + 1); // the last one is $Globals
        for (size_t i = 0; i < program->blocks.size(); ++i) {
            const hlsl::ConstantBlock &from = program->blocks[i];
            if (from.texture) fail("a tbuffer is not supported yet");
            if (from.typed && !five_one) fail("ConstantBuffer<> of " + from.name + " is of model 5.1");
            in_space(from.name, from.space);
            blocks[i].name = from.name, blocks[i].reg = from.reg_index, blocks[i].space = from.space;
            blocks[i].array = from.elements != 0, blocks[i].count = std::max(from.elements, 1);
        }
        blocks.back().name = "$Globals";
        for (const Global &g : program->globals) {
            global_of[g.name] = &g;
            if (g.fixed) continue;
            if (g.of_group) {
                const Type one = g.type.element();
                object_of[&g] = (int)shared.size();
                shared.push_back({g.name, size_of(one, Layout::Tight), std::max(g.type.elements, 1)});
                continue;
            }
            in_space(g.name, g.space);
            if (g.type.is_object()) {
                if (g.type.elements == NO_BOUND && !five_one) fail(g.name + " has no size, which is of model 5.1");
                Resource r;
                r.space = g.space;
                r.global = &g, r.name = g.name, r.type = g.type, r.type.elements = 0, r.element = g.type.of ? *g.type.of : hlsl::scalar_type(4);
                r.file = g.type.kind == Type::Sampler ? SAMPLER : is_written(g.type) ? UAV : RESOURCE;
                r.count = std::max(g.type.elements, 1), r.array = g.type.elements > 0, r.compares = g.type.object == "SamplerComparisonState";
                const char wanted = r.file == SAMPLER ? 's' : r.file == UAV ? 'u' : 't';
                if (g.reg_type == wanted) r.reg = g.reg_index, r.placed = true;
                else if (g.reg_type && r.file != SAMPLER) fail(g.name + " lies in a register of another kind");
                object_of[&g] = (int)resources.size();
                resources.push_back(r);
                continue;
            }
            const size_t block = g.block >= 0 ? (size_t)g.block : program->blocks.size();
            const int size = size_of(g.type, Layout::Constants);
            int at = place_of(g.type, ends[block], Layout::Constants);
            if (g.offset >= 0) at = g.offset;
            else if (g.block < 0 && g.reg_type == 'c') at = 16 * g.reg_index;
            constant_of[&g] = {(int)block, at};
            ends[block] = std::max(ends[block], at + size), blocks[block].size = ends[block];
            if (ends[block] > 65536) fail("the constants of " + blocks[block].name + " are more than 4096 vectors");
            blocks[block].variables.push_back({&g, at});
        }
        for (const Global &g : program->globals) {
            if (!g.fixed || !used.count(g.name)) continue;
            if (g.type.is_object() && !g.init) fail("the static " + g.type.object + " " + g.name + " needs a value");
            line = g.init ? g.init->line : 0;
            const bool written = all_known.written.count(g.name) != 0, picked = all_known.picked.count(g.name) != 0;
            statics[g.name] = with_value(g.type, g.init ? value_for(g.init.get(), g.type) : converted(value_of(number(0)), g.type), written, picked);
        }
    }
    Known all_known; // of all functions that the entry point calls
    // What the shader does use, after all that leads to nothing has gone.
    std::set<const Global *> find_used()
    {
        std::set<const Global *> used;
        const auto see = [&](int file, int a, int b, int rel, const uint8_t *swiz) {
            if (file == RESOURCE || file == SAMPLER || file == UAV) resources[(size_t)a].used = true;
            if (file != CONSTANT) return;
            Block &block = blocks[(size_t)a];
            block.used = true;
            for (const auto &[g, at] : block.variables) {
                const int end = at + size_of(g->type, Layout::Constants);
                if (rel >= 0 && 16 * b < end && 16 * b + 16 > at) used.insert(g);
                for (int i = 0; rel < 0 && i < 4; ++i) if (16 * b + 4 * swiz[i] >= at && 16 * b + 4 * swiz[i] < end) used.insert(g);
            }
        };
        for (const Ins &ins : code) {
            if (ins.op == NOTHING) continue;
            for (const Val &v : ins.src) see(v.file, v.a, v.b, v.rel, v.swiz);
            for (const Dst &d : ins.dst) see(d.file, d.a, d.b, d.rel, nullptr);
        }
        return used;
    }
    // Those that the text gives a register have it; the others get the first free ones, in the order of the text.
    void place_resources()
    {
        struct Taken { int64_t from, end; };
        std::map<std::pair<int, uint32_t>, std::vector<Taken>> taken; // of each file and space
        int targets = 0;
        for (const Element &e : out) if (e.system == 64) targets = std::max(targets, e.index + 1);
        if (targets && !five_one) taken[{UAV, 0}].push_back({0, targets}); // they share their registers with what a pixel shader gives
        const auto put_down = [&](int file, uint32_t space, int &reg, int count, const std::string &name) {
            std::vector<Taken> &here = taken[{file, space}];
            int64_t at = std::max(reg, 0);
            for (bool again = reg < 0; again;) {
                again = false;
                for (const Taken &t : here) if (at < t.end && t.from < at + count) at = t.end, again = true;
            }
            const int64_t most = five_one ? NO_BOUND : file == RESOURCE ? 128 : file == SAMPLER ? 16 : file == CONSTANT ? 14 : model >= 0x50 ? 64 : 8;
            if (count == NO_BOUND ? at >= most : at + count > most) fail("no register is left for " + name);
            reg = (int)at, here.push_back({at, at + count});
        };
        for (const bool named : {true, false}) {
            for (Resource &r : resources) if (r.used && named == (r.reg >= 0)) put_down(r.file, r.space, r.reg, r.count, r.name);
            for (Block &b : blocks) if (b.used && named == (b.reg >= 0)) put_down(CONSTANT, b.space, b.reg, b.count, b.name);
        }
        std::map<int, int> ids;
        for (Resource &r : resources) if (r.used) r.id = ids[r.file]++;
        for (Block &b : blocks) if (b.used) b.id = ids[CONSTANT]++;
    }

    // -- The entry point -----------------------------------------------------------------------------------------

    const Function &entry(const std::string &name)
    {
        const auto &all = program->named(name);
        if (all.empty()) fail("there is no function " + name);
        return all.back();
    }
    Value given(const Type &type, size_t &at) // from the registers in which it comes
    {
        Value v{type, {}};
        leaves(type, 0, Layout::Registers, [&](const Type &leaf, const std::vector<int> &) {
            const Element &e = in[at++];
            Val x;
            x.file = e.file, x.a = e.file == INPUT ? e.reg : 0, x.num = e.num, x.n = leaf.comps;
            for (int i = 0; i < 4; ++i) x.swiz[i] = (uint8_t)std::min(e.first + i, e.first + e.n - 1);
            v.part.push_back(x);
        });
        return v;
    }
    void give(const Value &v, size_t &at)
    {
        for (const Val &x : v.part) {
            const Element &e = out[at++];
            Dst d;
            d.file = e.file, d.a = e.file == OUTPUT ? e.reg : 0, d.mask = e.file == OUTPUT ? e.mask() : 1;
            Val from = x;
            for (int i = 0; i < e.n; ++i) from.swiz[e.first + i] = x.swiz[i], from.bits[e.first + i] = x.bits[i];
            put(MOV, {d}, {from}).src[0] = from;
        }
    }
    void hinted(const Function &f, Writer &writer)
    {
        const auto found = f.hints.find("numthreads");
        writer.early = f.hints.count("earlydepthstencil") != 0;
        if (kind != COMPUTE) return;
        if (found == f.hints.end() || found->second.size() != 3) fail(f.name + " needs [numthreads(x, y, z)]");
        for (size_t i = 0; i < 3; ++i) {
            const Val n = as(vector(eval(found->second[i].get())), Num::Int);
            if (!n.known() || (int)n.bits[0] < 1 || n.bits[0] > 1024) fail("a number in numthreads that is not from 1 to 1024");
            writer.threads[i] = (int)n.bits[0];
        }
    }
    std::vector<uint8_t> compile(const std::string &name)
    {
        std::vector<std::map<std::string, Variable>> none(1);
        names = &none;
        is_pixel = kind == PIXEL, five = model >= 0x50, five_one = model >= 0x51;
        const Function &f = entry(name);
        std::set<const Function *> seen;
        reached(f, seen, all_known);
        std::set<std::string> used = all_known.read; // and what the first values of others need
        for (bool more = true; more;) {
            Known k;
            for (const Global &g : program->globals) if (!g.fixed || used.count(g.name)) look(g.init.get(), k);
            const size_t before = used.size();
            used.insert(k.read.begin(), k.read.end()), more = used.size() > before;
            all_known.picked.insert(k.picked.begin(), k.picked.end());
        }
        find_globals(used);

        std::vector<size_t> begins;
        for (const Param &p : f.params) {
            if (p.uniform) fail("the parameter " + p.name + " of the entry point is uniform, which is not supported yet");
            if (p.in && p.out) fail("an inout parameter of the entry point is not supported yet");
            begins.push_back(p.in ? in.size() : 0);
            if (p.in) add(in, p.type, p.semantic, p.semantic_index, p.how, false);
        }
        if (f.ret.kind != Type::Void) add(out, f.ret, f.semantic, f.semantic_index, "", true);
        for (const Param &p : f.params) if (p.out) add(out, p.type, p.semantic, p.semantic_index, p.how, true);
        place(in, kind == PIXEL), place(out, kind == VERTEX);

        Writer writer{*this, kind, model, {}, {}};
        hinted(f, writer);
        const Known &k = about(f);
        Frame main;
        main.function = &f, main.known = &k;
        for (size_t i = 0; i < f.params.size(); ++i) {
            const Param &p = f.params[i];
            const bool picked = k.picked.count(p.name) != 0;
            if (!p.in) main.names[0][p.name] = fresh(p.type, picked && has_array(*program, p.type));
            else main.names[0][p.name] = with_value(p.type, given(p.type, begins[i]), k.written.count(p.name) != 0, picked);
        }
        const Value result = run(main);
        size_t at = 0;
        if (f.ret.kind != Type::Void) give(result, at);
        for (const Param &p : f.params) if (p.out) give(load(main.names[0][p.name].place), at);
        put(RET, {}, {});

        for (const Global &g : program->globals) {
            const auto found = constant_of.find(&g);
            if (found == constant_of.end() || !g.init) continue;
            Value v;
            try { v = value_for(g.init.get(), g.type); } catch (const std::exception &) { continue; } // it only tells the program of it
            std::vector<uint32_t> words((size_t)(size_of(g.type, Layout::Constants) + 3) / 4);
            size_t part = 0;
            leaves(g.type, 0, Layout::Constants, [&](const Type &, const std::vector<int> &places) {
                for (size_t i = 0; i < places.size(); ++i) words[(size_t)places[i] / 4] = v.part[part].bits[i] == ~0u && v.part[part].num == Num::Bool ? 1 : v.part[part].bits[i];
                ++part;
            });
            bool known = true;
            for (const Val &x : v.part) known = known && x.known();
            if (known) writer.first_values[&g] = words;
        }
        drop_unused();
        const std::set<const Global *> variables = find_used();
        place_resources();
        writer.in = in, writer.out = out;
        const int temps = place_registers();
        return writer.file(temps, variables);
    }
};

}
}

bool hlsl_compile10(const std::string &source, const char *entry, const char *profile, std::vector<uint8_t> &shader, std::string &error)
{
    using namespace hlsl10;
    Compiler c;
    hlsl::Program program;
    try {
        const std::string wanted = profile ? hlsl10::lower(profile) : "", kind = wanted.substr(0, 3);
        const std::string model = wanted.size() > 3 ? wanted.substr(3) : "";
        if (kind == "gs_" || kind == "hs_" || kind == "ds_" || kind == "lib") fail("shaders of the kind " + wanted + " are not supported yet");
        if (kind != "vs_" && kind != "ps_" && kind != "cs_") fail("unknown target " + wanted);
        const bool four = model.compare(0, 3, "4_0") == 0; // with _level_9_1 and the like, which a card of level 10 takes too
        if (!four && model != "4_1" && model != "5_0" && model != "5_1") fail("unknown target " + wanted);
        if (kind == "cs_" && model != "5_0" && model != "5_1") fail("the target " + wanted + " is not supported yet");
        c.kind = kind == "vs_" ? VERTEX : kind == "ps_" ? PIXEL : COMPUTE, c.model = four ? 0x40 : model == "4_1" ? 0x41 : model == "5_0" ? 0x50 : 0x51;
        program = hlsl::parse_program10(source);
        c.program = &program;
        shader = c.compile(entry ? entry : "main");
        return true;
    } catch (const std::exception &e) {
        std::string what = e.what();
        if (what.compare(0, 8, "shader: ") == 0) what = what.substr(8);
        if (c.line) what = hlsl::line_name(program.files, c.line) + what;
        error = what;
        return false;
    }
}
bool hlsl_compile_any(const std::string &source, const char *entry, const char *profile, uint32_t flags, std::vector<uint8_t> &shader, std::string &error)
{
    if (std::strlen(profile) > 3 && (profile[3] == '2' || profile[3] == '3')) {
        std::vector<uint32_t> words;
        const bool good = hlsl_compile(source.data(), source.size(), entry, profile, words, error);
        for (const uint32_t w : words) dxbc_add(shader, w);
        return good;
    }
    const bool rows = flags & 8; // D3DCOMPILE_PACK_MATRIX_ROW_MAJOR
    return hlsl_compile10(rows ? "#pragma pack_matrix(row_major)\n#line 1\n" + source : source, entry, profile, shader, error);
}
