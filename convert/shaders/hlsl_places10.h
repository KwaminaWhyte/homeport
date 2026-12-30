// Where the values of a shader of models 4 and 5 lie, for the small HLSL compiler: variables, arrays, constant blocks, textures and buffers,
// and how they are read and written there.
#ifndef CONVERT_HLSL_PLACES10_H
#define CONVERT_HLSL_PLACES10_H

#include "hlsl_values10.h"

#include <map>

namespace hlsl10 {
namespace {

struct Resource { // a texture, buffer or sampler
    const Global *global = nullptr;
    std::string name;
    Type type, element;
    int file = RESOURCE, count = 1, reg = -1, id = 0; // id: of its registers, among all of its file
    uint32_t space = 0;
    bool placed = false; // the text says which register
    bool array = false, used = false, counted = false, compares = false;
};
struct Block { // a cbuffer
    std::string name;
    std::vector<std::pair<const Global *, int>> variables; // and where each begins
    int size = 0, reg = -1, count = 1, id = 0;
    uint32_t space = 0;
    bool array = false, used = false, moving = false; // read at a place that a number picks
};
struct Shared { std::string name; int stride = 0, count = 0; }; // groupshared
struct Variable {
    bool by_value = false; // it keeps the value that it has
    Value value;
    Place place;
    int depth = 0; // of conditions that are worked out without a branch, where it was made
};

// The kind of picture: its number in the instructions, how many numbers name a place in it, and how many of these a texel offset moves.
struct Shape { int dimension, places, moved; bool array; };
Shape shape_of(const std::string &object)
{
    static const std::map<std::string, Shape> all = {{"Buffer", {1, 1, 0, false}}, {"Texture1D", {2, 1, 1, false}}, {"Texture2D", {3, 2, 2, false}}, {"Texture2DMS", {4, 2, 2, false}}, {"Texture3D", {5, 3, 3, false}},
        {"TextureCube", {6, 3, 0, false}}, {"Texture1DArray", {7, 2, 1, true}}, {"Texture2DArray", {8, 3, 2, true}}, {"Texture2DMSArray", {9, 3, 2, true}}, {"TextureCubeArray", {10, 4, 0, true}}};
    const auto found = all.find(object.compare(0, 2, "RW") ? object : object.substr(2));
    return found == all.end() ? Shape{0, 0, 0, false} : found->second;
}
bool is_raw(const Type &t) { return t.object == "ByteAddressBuffer" || t.object == "RWByteAddressBuffer"; }
bool is_structured(const Type &t) { return t.object.find("StructuredBuffer") != std::string::npos; }
bool is_written(const Type &t) { return t.object.compare(0, 2, "RW") == 0 || t.object == "AppendStructuredBuffer" || t.object == "ConsumeStructuredBuffer"; }

struct Places : Values {
    std::vector<Resource> resources;
    std::vector<Block> blocks;
    std::vector<Shared> shared;
    std::vector<Val> flat; // the conditions under which something is written, while both ways are worked out

    // -- Variables ---------------------------------------------------------------------------------------------

    Variable fresh(const Type &type, bool picked = false)
    {
        const int count = parts_of(type);
        if (count > (picked ? 4096 : 1024)) fail("a variable of " + std::to_string(count) + " registers");
        Variable v;
        v.place.type = type, v.depth = (int)flat.size();
        if (picked) {
            v.place.file = ARRAY, v.place.a = (int)array_sizes.size();
            array_sizes.push_back(count);
        } else {
            v.place.a = new_register(true);
            for (int i = 1; i < count; ++i) new_register(true);
        }
        return v;
    }

    // -- Parts of a place --------------------------------------------------------------------------------------

    static std::vector<int> places_in(const Place &p) { return p.numbers.empty() ? number_places(p.type, p.offset, p.layout) : p.numbers; }
    static size_t choices(const Place &p) { return p.pick < 0 ? 1 : p.numbers.size() / (size_t)p.type.comps; }
    void to_field(Place &p, const std::string &name)
    {
        if (p.type.elements || p.type.is_object()) fail("no field " + name);
        if (p.type.is_struct()) {
            int at = 0;
            for (const Field &f : program->structs.at(p.type.name).fields) {
                at = place_of(f.type, at, p.layout);
                if (f.name == name) return p.offset += at, p.type = f.type, void();
                at += size_of(f.type, p.layout);
            }
            fail("no field " + name);
        }
        const std::vector<int> all = places_in(p), which = letters(p.type, name);
        const size_t each = p.type.rows ? all.size() : (size_t)p.type.comps;
        std::vector<int> out;
        for (size_t c = 0; c * each < all.size(); ++c) for (int i : which) out.push_back(all[c * each + (size_t)i]);
        p.numbers = out, p.type.rows = 0, p.type.comps = (int)which.size();
    }
    // .xyz, .rgb, ._m00_m01 or ._11_12 as numbers of a vector, or of a matrix column after column.
    static std::vector<int> letters(const Type &t, const std::string &name)
    {
        std::vector<int> out;
        const auto bad = [&] { fail("no part ." + name); };
        if (!t.rows) {
            for (char c : name) {
                const size_t i = std::string("xyzwrgba").find(c);
                if (i == std::string::npos || (int)(i % 4) >= t.comps) bad();
                out.push_back((int)i % 4);
            }
        }
        for (size_t i = 0; t.rows && i < name.size(); i += name.compare(i, 2, "_m") ? 3 : 4) {
            const size_t digits = i + (name.compare(i, 2, "_m") ? 1 : 2);
            const int one = digits == i + 1 ? '1' : '0';
            if (name[i] != '_' || digits + 2 > name.size()) bad();
            const int r = name[digits] - one, c = name[digits + 1] - one;
            if (r < 0 || r >= t.rows || c < 0 || c >= t.comps) bad();
            out.push_back(c * t.rows + r);
        }
        if (out.empty() || out.size() > 4) bad();
        return out;
    }
    void to_element(Place &p, const Val &index)
    {
        if (index.n != 1) fail("an index must be one number");
        const Val at = index.num == Num::Float ? as(index, Num::Int) : index;
        const int count = p.type.elements ? p.type.elements : p.type.rows ? p.type.rows : p.type.comps;
        if (p.type.is_object() || p.type.is_struct() ? !p.type.elements : count < 1) fail("this has no elements");
        if (at.known() && at.bits[0] >= (uint32_t)count) fail("an index of " + std::to_string((int)at.bits[0]) + " in an array of " + std::to_string(count));
        if (p.type.elements) {
            const Type one = p.type.element();
            const int by = stride_of(one, p.layout), units = p.layout == Layout::Tight ? by : by / 16;
            p.type = one;
            if (at.known()) return p.offset += by * (int)at.bits[0], void();
            Val more = binary("*", as(at, Num::Int), whole_number(units));
            if (p.rel >= 0) more = binary("+", more, at_register(p.rel, 1, Num::Int));
            return p.rel = plain(more), void();
        }
        const std::vector<int> all = places_in(p);
        if (!at.known() && p.pick >= 0) fail("a place that two numbers pick is not supported yet");
        std::vector<int> out;
        const size_t rows = (size_t)count, n = p.type.rows ? (size_t)p.type.comps : 1, chosen = p.type.rows ? 1 : choices(p);
        for (size_t c = 0; c < chosen; ++c)
            for (size_t i = 0; i < rows; ++i) {
                if (at.known() && i != at.bits[0]) continue;
                for (size_t k = 0; k < n; ++k) out.push_back(all[p.type.rows ? k * rows + i : c * rows + i]);
            }
        if (!at.known()) p.pick = plain(as(at, Num::Int));
        p.numbers = out, p.type.rows = 0, p.type.comps = (int)n;
    }
    void to_block(Place &p, const Val &index) // one of an array of constant buffers
    {
        if (index.n != 1) fail("an index must be one number");
        const Val at = as(index, index.num == Num::Uint ? Num::Uint : Num::Int);
        if (at.known() && at.bits[0] >= (uint32_t)p.type.elements) fail("an index of " + std::to_string((int)at.bits[0]) + " in an array of " + std::to_string(p.type.elements));
        p.type = p.type.element(), p.whole = false, p.uneven = at.uneven;
        if (at.known()) p.b = (int)at.bits[0];
        else p.which = plain(at);
    }
    int plain(const Val &v) // the number in the first place of a register of its own
    {
        if (v.file == TEMP && !v.neg && !v.abs && v.swiz[0] == 0 && !changes[(size_t)v.a]) return v.a;
        return copied(v).a;
    }

    // -- Reading -----------------------------------------------------------------------------------------------

    Val resource(const Val &named, int n = 4, Num num = Num::Float) { Val v = named; v.n = n, v.num = num; for (int i = 0; i < 4; ++i) v.swiz[i] = (uint8_t)std::min(i, n - 1); return v; }
    static Val buffer_of(const Place &p) { Val v; v.file = p.file, v.a = p.a, v.b = p.b, v.rel = p.which, v.uneven = p.uneven; return v; }
    static Dst to_buffer(const Val &v, uint8_t mask) { Dst d; d.file = v.file, d.a = v.a, d.b = v.b, d.rel = v.rel, d.uneven = v.uneven, d.mask = mask; return d; }
    // From memory without gaps: up to four numbers that lie side by side in one go.
    Val fetched(const Place &p, const std::vector<int> &places, Num num)
    {
        const int least = *std::min_element(places.begin(), places.end()), most = *std::max_element(places.begin(), places.end());
        if (most - least > 12) {
            std::vector<Val> all;
            for (int x : places) all.push_back(fetched(p, {x}, num));
            return gathered(all, num);
        }
        Val from = buffer_of(p);
        const int reg = new_register();
        for (size_t i = 0; i < places.size(); ++i) from.swiz[i] = (uint8_t)((places[i] - least) / 4);
        from.n = (int)places.size();
        Val offset = whole_number(least);
        if (p.rel >= 0) offset = binary("+", at_register(p.rel, 1, Num::Int), offset);
        const bool raw = p.file != GROUP && is_raw(resources[(size_t)p.a].type);
        if (raw) put(LD_RAW, {to(reg, from.n)}, {binary("+", as(p.at, Num::Int), offset), from}).scalars = 2;
        else put(LD_STRUCTURED, {to(reg, from.n)}, {p.at, offset, from}).scalars = 3;
        return at_register(reg, from.n, num);
    }
    Val from_places(const Place &p, const std::vector<int> &places, Num num)
    {
        Val out;
        if (p.layout == Layout::Tight) out = fetched(p, places, num == Num::Bool ? Num::Int : num);
        else {
            std::vector<Val> all;
            for (int x : places) {
                Val v; v.file = p.file, v.num = num == Num::Bool && p.file == CONSTANT ? Num::Int : num;
                std::fill(v.swiz, v.swiz + 4, (uint8_t)(x % 16 / 4));
                if (p.file == TEMP) v.a = p.a + x / 16;
                else v.a = p.a, v.b = x / 16, v.rel = p.rel;
                if (p.file == CONSTANT) v.block = p.b, v.block_rel = p.which, v.uneven = p.uneven;
                all.push_back(v);
            }
            if (p.file == CONSTANT && p.rel >= 0) blocks[(size_t)p.a].moving = true;
            out = gathered(all, all[0].num);
            if (p.file == ARRAY) out = copied(out);
        }
        return as(out, num); // a bool that the program gives is any number but 0
    }
    // An element of a picture or of a buffer with a format.
    Val texel(const Place &p)
    {
        const Resource &r = resources[(size_t)p.a];
        const Num num = num_of(p.element);
        Val from = buffer_of(p);
        from.n = 4, from.num = num;
        const int reg = new_register();
        if (p.file == UAV) put(LD_UAV_TYPED, {to(reg, p.element.comps)}, {p.at, from});
        else {
            const int places = shape_of(r.type.object).places;
            std::vector<Val> at; // the number of the smaller picture is in the last place
            for (int i = 0; i < 3; ++i) at.push_back(i < places ? component(p.at, i) : whole_number(0));
            at.push_back(whole_number(0));
            put(LD, {to(reg, p.element.comps)}, {gathered(at, Num::Int), from});
        }
        return at_register(reg, p.element.comps, num);
    }
    static bool with_format(const Place &p) { return (p.file == RESOURCE || p.file == UAV) && p.layout != Layout::Tight; }
    Value load(const Place &p)
    {
        if (p.type.is_object()) fail("a texture is no value");
        if (p.whole) fail("an array of constant buffers is no value: one of them is");
        if (with_format(p)) {
            const Val all = texel(p);
            if (p.numbers.empty()) return value_of(all);
            std::vector<Val> some;
            if (p.pick >= 0) return value_of(picked(p, [&](const std::vector<int> &x) { return component(all, x[0] / 4); }));
            for (int x : p.numbers) some.push_back(component(all, x / 4));
            return value_of(gathered(some, all.num));
        }
        const Num num = num_of(p.type);
        if (p.pick >= 0) return value_of(picked(p, [&](const std::vector<int> &x) { return from_places(p, x, num); }));
        if (!p.numbers.empty()) return value_of(from_places(p, p.numbers, num));
        Value out{p.type, {}};
        leaves(p.type, p.offset, p.layout, [&](const Type &t, const std::vector<int> &x) { out.part.push_back(from_places(p, x, num_of(t))); });
        return out;
    }
    template <class F> Val picked(const Place &p, F &&read)
    {
        const size_t n = (size_t)p.type.comps;
        const auto one = [&](size_t i) { return read(std::vector<int>(p.numbers.begin() + (std::ptrdiff_t)(i * n), p.numbers.begin() + (std::ptrdiff_t)((i + 1) * n))); };
        Val out = one(0);
        for (size_t i = 1; i < choices(p); ++i) out = selected(binary("==", at_register(p.pick, 1, Num::Int), whole_number((int)i)), one(i), out);
        return out;
    }

    // -- Writing -----------------------------------------------------------------------------------------------

    Val under(const Val *yes, int depth) // both of these, when it is not sure that this is done at all
    {
        if ((int)flat.size() <= depth) return yes ? *yes : truth_of(true);
        return yes ? made(AND, 1, Num::Bool, {flat.back(), *yes}) : flat.back();
    }
    void store(const Place &p, const Value &value, int depth = 0)
    {
        if (p.type.is_object() || p.type.kind == Type::Void) fail("this cannot be written to");
        if (p.file == CONSTANT || p.file == RESOURCE || p.file == INPUT) fail("this can only be read");
        Value from = converted(value, p.type);
        if (from.part.size() > 1) for (Val &v : from.part) v = kept(v);
        if (p.pick >= 0) {
            const size_t n = (size_t)p.type.comps;
            const Val now = kept(from.part[0]);
            for (size_t i = 0; i < choices(p); ++i) {
                const Val here = binary("==", at_register(p.pick, 1, Num::Int), whole_number((int)i)), yes = under(&here, depth);
                to_places(p, std::vector<int>(p.numbers.begin() + (std::ptrdiff_t)(i * n), p.numbers.begin() + (std::ptrdiff_t)((i + 1) * n)), now, &yes);
            }
            return;
        }
        const Val sure = under(nullptr, depth), *yes = sure.known() ? nullptr : &sure;
        if (with_format(p) || !p.numbers.empty()) return to_places(p, places_in(p), from.part[0], yes);
        size_t part = 0;
        leaves(p.type, p.offset, p.layout, [&](const Type &, const std::vector<int> &x) { to_places(p, x, from.part[part++], yes); });
    }
    void to_places(const Place &p, const std::vector<int> &places, const Val &v, const Val *yes)
    {
        if (with_format(p)) return to_texel(p, places, v, yes);
        if (p.layout == Layout::Tight) return to_memory(p, places, v, yes);
        std::vector<Dst> dst;
        std::vector<Val> from;
        for (size_t i = 0; i < places.size(); ++i) {
            Dst d;
            d.file = p.file, d.mask = (uint8_t)(1u << places[i] % 16 / 4);
            if (p.file == TEMP) d.a = p.a + places[i] / 16;
            else d.a = p.a, d.b = places[i] / 16, d.rel = p.rel;
            dst.push_back(d), from.push_back(component(v, (int)i));
        }
        move(dst, from, yes);
    }
    void to_memory(const Place &p, const std::vector<int> &places, const Val &v, const Val *yes)
    {
        if (p.file == RESOURCE) fail("this buffer can only be read");
        const Val now = v.num == Num::Bool ? as(v, Num::Uint) : v;
        const bool raw = p.file != GROUP && is_raw(resources[(size_t)p.a].type);
        if (yes) put(IF, {}, {*yes}, IF_TRUE).scalars = 1;
        for (size_t i = 0; i < places.size();) {
            size_t n = 1;
            while (i + n < places.size() && places[i + n] == places[i] + 4 * (int)n) ++n;
            const Dst d = to_buffer(buffer_of(p), (uint8_t)((1u << n) - 1));
            Val offset = whole_number(places[i]), some = now;
            if (p.rel >= 0) offset = binary("+", at_register(p.rel, 1, Num::Int), offset);
            for (size_t k = 0; k < n; ++k) { const Val c = component(now, (int)(i + k)); some.swiz[k] = c.swiz[0], some.bits[k] = c.bits[0]; }
            some.n = (int)n;
            if (raw) put(STORE_RAW, {d}, {binary("+", as(p.at, Num::Int), offset), some});
            else put(STORE_STRUCTURED, {d}, {p.at, offset, some});
            i += n;
        }
        if (yes) put(ENDIF, {}, {});
    }
    void to_texel(const Place &p, const std::vector<int> &places, const Val &v, const Val *yes)
    {
        const int n = p.element.comps;
        std::vector<Val> all;
        if ((int)places.size() < n) { // the other numbers stay
            const Val old = texel(p);
            for (int i = 0; i < n; ++i) all.push_back(component(old, i));
        } else all.resize((size_t)n);
        for (size_t i = 0; i < places.size(); ++i) all[(size_t)(places[i] / 4)] = component(v, (int)i);
        const Val whole = gathered(all, num_of(p.element));
        const Dst d = to_buffer(buffer_of(p), 15);
        if (yes) put(IF, {}, {*yes}, IF_TRUE).scalars = 1;
        put(STORE_UAV_TYPED, {d}, {p.at, whole});
        if (yes) put(ENDIF, {}, {});
    }
};

}
}

#endif
