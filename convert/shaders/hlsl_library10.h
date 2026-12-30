// The functions that HLSL itself has, for the small compiler of models 4 and 5: on numbers and vectors, on textures and buffers, and those
// that change a number in a buffer in one step. Many are written in the language itself, after Microsoft's descriptions of them.
#ifndef CONVERT_HLSL_LIBRARY10_H
#define CONVERT_HLSL_LIBRARY10_H

#include "hlsl_places10.h"

#include <memory>

namespace hlsl10 {
namespace {

struct Written { const char *name, *arguments, *text; };
// A name with a = before it is a value for what follows; the last one is the result. Arguments become numbers with a point.
const Written WRITTEN[] = {
    // The formulas 4.4.46 and 4.4.49 of Abramowitz and Stegun, Handbook of Mathematical Functions.
    {"acos", "x", "a = abs(x); p = sqrt(1 - a) * (1.5707963050 + a * (-0.2145988016 + a * (0.0889789874 + a * (-0.0501743046 + a * (0.0308918810 + a * (-0.0170881256 + a * (0.0066700901 - a * 0.0012624911)))))));"
        "x < 0 ? 3.14159265 - p : p"},
    {"asin", "x", "1.57079633 - acos(x)"},
    {"atan", "x", "a = abs(x); b = a > 1 ? 1 / a : a; s = b * b; p = b * (1 + s * (-0.3333314528 + s * (0.1999355085 + s * (-0.1420889944 + s * (0.1065626393 + s * (-0.0752896400 + s * (0.0429096138 + s * (-0.0161657367"
        " + s * 0.0028662257)))))))); q = a > 1 ? 1.57079633 - p : p; x < 0 ? -q : q"},
    {"atan2", "y x", "p = atan(y / x); q = x < 0 ? (y < 0 ? p - 3.14159265 : p + 3.14159265) : p; x == 0 ? (y == 0 ? 0 : y < 0 ? -1.57079633 : 1.57079633) : q"},
    {"cosh", "x", "e = exp(x); (e + 1 / e) * 0.5"},
    {"sinh", "x", "e = exp(x); (e - 1 / e) * 0.5"},
    {"tanh", "x", "e = exp(2 * x); (e - 1) / (e + 1)"},
    {"tan", "x", "sin(x) / cos(x)"},
    {"cross", "a b", "a.yzx * b.zxy - a.zxy * b.yzx"},
    {"degrees", "x", "x * 57.2957795"},
    {"radians", "x", "x * 0.0174532925"},
    {"distance", "a b", "d = a - b; sqrt(dot(d, d))"},
    {"length", "a", "sqrt(dot(a, a))"},
    {"normalize", "a", "rsqrt(dot(a, a)) * a"},
    {"exp", "x", "exp2(x * 1.44269504)"},
    {"log", "x", "log2(x) * 0.693147181"},
    {"log10", "x", "log2(x) * 0.301029996"},
    {"pow", "x y", "exp2(y * log2(x))"},
    {"faceforward", "n i g", "dot(i, g) < 0 ? n : -n"},
    {"fmod", "x y", "x % y"},
    {"fwidth", "x", "abs(ddx(x)) + abs(ddy(x))"},
    {"isfinite", "x", "(asuint(x) & 0x7f800000) != 0x7f800000"},
    {"isinf", "x", "(asuint(x) & 0x7fffffff) == 0x7f800000"},
    {"isnan", "x", "x != x"},
    {"ldexp", "x e", "x * exp2(e)"},
    {"lerp", "a b s", "a + s * (b - a)"},
    {"lit", "l h m", "float4(1, max(l, 0), l < 0 || h < 0 ? 0 : pow(h, m), 1)"},
    {"dst", "a b", "float4(1, a.y * b.y, a.z, b.w)"},
    {"rcp", "x", "1 / x"},
    {"reflect", "i n", "i - 2 * dot(i, n) * n"},
    {"refract", "i n e", "d = dot(n, i); k = 1 - e * e * (1 - d * d); k < 0 ? 0 * i : e * i - (e * d + sqrt(k)) * n"},
    {"smoothstep", "a b x", "t = saturate((x - a) / (b - a)); t * t * (3 - 2 * t)"},
    {"step", "a x", "x >= a ? 1.0 : 0.0"},
    {"D3DCOLORtoUBYTE4", "c", "int4(c.zyxw * 255.001953)"},
};

struct Library : Places {
    virtual ~Library() = default;
    virtual Value eval(const Expr *e) = 0;
    virtual bool locate(const Expr *e, Place &p, int &depth) = 0;
    std::vector<std::map<std::string, Variable>> *names = nullptr; // of the function that is being compiled
    bool is_pixel = false, five = false, five_one = false;
    std::map<std::string, std::vector<std::pair<std::string, std::shared_ptr<Expr>>>> read_texts;

    void write_to(const Expr *e, const Value &v)
    {
        Place p;
        int depth = 0;
        if (!locate(e, p, depth)) fail("this argument is written to, so it must be a variable");
        store(p, v, depth);
    }
    static bool side_effects(const std::string &name) { return name.compare(0, 11, "Interlocked") == 0 || name == "sincos" || name == "modf" || name == "frexp" || name.find("MemoryBarrier") != std::string::npos; }

    // -- Written in the language itself ------------------------------------------------------------------------

    Value from_text(const Written &w, const std::vector<Value> &args)
    {
        auto &parsed = read_texts[w.name];
        if (parsed.empty()) parsed = hlsl::parse_steps(w.text);
        const int at_line = line;
        std::vector<std::map<std::string, Variable>> mine(1), *const outer = names;
        size_t at = 0;
        const auto add = [&](const std::string &name, const Value &v) { Variable x; x.by_value = true, x.value = v; mine[0][name] = x; };
        std::string name;
        for (const char *c = w.arguments;; ++c) {
            if (*c && *c != ' ') { name += *c; continue; }
            if (at >= args.size()) fail(std::string("too few arguments for ") + w.name);
            add(name, each(args[at++], [&](const Val &v) { return as(v, Num::Float); })), name.clear();
            if (!*c) break;
        }
        if (at != args.size()) fail(std::string("too many arguments for ") + w.name);
        names = &mine;
        Value out;
        for (const auto &[as_name, expr] : parsed) {
            out = eval(expr.get());
            if (!as_name.empty()) add(as_name, out);
        }
        names = outer, line = at_line;
        return out;
    }

    // -- On numbers --------------------------------------------------------------------------------------------

    Val saturated(const Val &v)
    {
        const Val x = as(v, Num::Float);
        if (x.known()) return made(MIN, x.n, Num::Float, {made(MAX, x.n, Num::Float, {x, number(0)}), number(1)});
        const int reg = new_register();
        put(MOV, {to(reg, x.n)}, {x}, SATURATE);
        return at_register(reg, x.n, Num::Float);
    }
    Val wave(const Val &v, bool sine)
    {
        const Val x = as(v, Num::Float);
        if (x.known()) {
            Val out = x;
            for (uint32_t &b : out.bits) b = bits_of(sine ? std::sin(float_of(b)) : std::cos(float_of(b)));
            return out;
        }
        const int reg = new_register();
        Dst none; none.file = NULL_FILE, none.mask = 0;
        put(SINCOS, sine ? std::vector<Dst>{to(reg, x.n), none} : std::vector<Dst>{none, to(reg, x.n)}, {x});
        return at_register(reg, x.n, Num::Float);
    }
    Val any_of(const Val &v, int op)
    {
        const Val yes = truth(v);
        Val all = component(yes, 0);
        for (int i = 1; i < v.n; ++i) all = made(op, 1, Num::Bool, {all, component(yes, i)});
        return all;
    }
    Val limit(const Val &a, const Val &b, bool most)
    {
        const Num num = common_num(a.num, b.num);
        const int op = num == Num::Float ? (most ? MAX : MIN) : num == Num::Int ? (most ? IMAX : IMIN) : (most ? UMAX : UMIN);
        return made(op, common(a, b), num, {as(a, num), as(b, num)});
    }
    Val first_bit(const Val &v, bool high)
    {
        const Val x = v.num == Num::Float || v.num == Num::Bool ? as(v, Num::Int) : v;
        const Val at = made(high ? (x.num == Num::Uint ? FIRSTBIT_HI : FIRSTBIT_SHI) : FIRSTBIT_LO, x.n, Num::Uint, {x});
        if (!high) return at;
        return selected(made(IEQ, x.n, Num::Bool, {at, literal_bits(~0u, Num::Uint)}), at, made(IADD, x.n, Num::Uint, {whole_number(31, Num::Uint), negative(at)})); // it counts from the top
    }
    void discard(const Val &yes)
    {
        if (!is_pixel) fail("only a pixel shader can discard");
        put(DISCARD, {}, {under(&yes, 0)}, IF_TRUE).scalars = 1;
    }
    Value determinant(const Value &m)
    {
        const int n = m.type.rows;
        if (n != m.type.comps || !n || m.type.elements) fail("determinant needs a square matrix");
        const auto at = [&](int r, int c) { return component(m.part[(size_t)c], r); };
        std::vector<int> all;
        for (int i = 0; i < n; ++i) all.push_back(i);
        const auto of = [&](int row, const std::vector<int> &columns, auto &&self) -> Val {
            if (columns.size() == 1) return at(row, columns[0]);
            Val sum = number(0);
            for (size_t i = 0; i < columns.size(); ++i) {
                std::vector<int> others = columns;
                others.erase(others.begin() + (std::ptrdiff_t)i);
                sum = binary(i % 2 ? "-" : "+", sum, binary("*", at(row, columns[i]), self(row + 1, others, self)));
            }
            return sum;
        };
        return value_of(of(0, all, of));
    }
    // False: there is no such function.
    bool function(const std::string &name, const Expr *e, std::vector<Value> &args, Value &out)
    {
        const auto need = [&](size_t n) { if (args.size() != n) fail(std::to_string(args.size()) + " arguments for " + name); };
        for (const Written &w : WRITTEN) if (name == w.name) return out = from_text(w, args), true;
        const auto simple = [&](int op) { need(1), out = each(args[0], [&](const Val &v) { return made(op, v.n, Num::Float, {as(v, Num::Float)}); }); return true; };
        static const std::map<std::string, int> plain_ones = {{"ceil", ROUND_PI}, {"exp2", EXP}, {"floor", ROUND_NI}, {"frac", FRC}, {"log2", LOG}, {"round", ROUND_NE}, {"rsqrt", RSQ}, {"sqrt", SQRT}, {"trunc", ROUND_Z},
            {"ddx", DERIV_X}, {"ddy", DERIV_Y}, {"ddx_coarse", DERIV_X_COARSE}, {"ddx_fine", DERIV_X_FINE}, {"ddy_coarse", DERIV_Y_COARSE}, {"ddy_fine", DERIV_Y_FINE}};
        const auto found = plain_ones.find(name);
        if (found != plain_ones.end()) {
            if (name.compare(0, 2, "dd") == 0 && !is_pixel) fail(name + " is a pixel shader's");
            if (name.size() > 3 && name.compare(0, 2, "dd") == 0 && !five) fail(name + " is of model 5");
            return simple(found->second);
        }
        if (name == "abs") return need(1), out = each(args[0], [&](const Val &v) { return absolute(v); }), true;
        if (name == "saturate") return need(1), out = each(args[0], [&](const Val &v) { return saturated(v); }), true;
        if (name == "sin" || name == "cos") return need(1), out = each(args[0], [&](const Val &v) { return wave(v, name == "sin"); }), true;
        if (name == "min" || name == "max") return need(2), out = each(args[0], args[1], [&](const Val &a, const Val &b) { return limit(a, b, name == "max"); }), true;
        if (name == "clamp") {
            need(3);
            const Value low = each(args[0], args[1], [&](const Val &a, const Val &b) { return limit(a, b, true); });
            return out = each(low, args[2], [&](const Val &a, const Val &b) { return limit(a, b, false); }), true;
        }
        if (name == "mad") {
            need(3);
            if (args[0].type.kind == Type::Float && args[1].type.kind == Type::Float && args[2].type.kind == Type::Float && args[0].type.is_vector() && args[1].type.is_vector() && args[2].type.is_vector()) {
                const int n = std::max({args[0].type.comps, args[1].type.comps, args[2].type.comps});
                return out = value_of(made(MAD, n, Num::Float, {args[0].part[0], args[1].part[0], args[2].part[0]})), true;
            }
            return out = operated("+", operated("*", args[0], args[1]), args[2]), true;
        }
        if (name == "sign") return need(1), out = each(args[0], [&](const Val &v) { return binary("-", as(binary(">", v, whole_number(0)), Num::Int), as(binary("<", v, whole_number(0)), Num::Int)); }), true;
        if (name == "dot") return need(2), out = value_of(dot(vector(args[0]), vector(args[1]))), true;
        if (name == "mul") return need(2), out = multiplied(args[0], args[1]), true;
        if (name == "transpose") return need(1), out = transposed(args[0]), true;
        if (name == "determinant") return need(1), out = determinant(args[0]), true;
        if (name == "all" || name == "any") {
            need(1);
            Val sum;
            for (size_t i = 0; i < args[0].part.size(); ++i) {
                const Val here = any_of(args[0].part[i], name == "all" ? AND : OR);
                sum = i ? made(name == "all" ? AND : OR, 1, Num::Bool, {sum, here}) : here;
            }
            return out = value_of(sum), true;
        }
        if (name == "asfloat" || name == "asint" || name == "asuint") {
            need(1);
            const Num to = name == "asfloat" ? Num::Float : name == "asint" ? Num::Int : Num::Uint;
            return out = each(args[0], [&](const Val &v) {
                Val same = v.neg || v.abs ? copied(v) : v; // a sign that is changed on the way belongs to a number with a point
                return same.num = to, same;
            }), true;
        }
        if (name == "NonUniformResourceIndex") {
            if (!five_one) fail(name + " is of model 5.1");
            need(1), out = args[0];
            for (Val &v : out.part) v.uneven = true;
            return true;
        }
        if (name == "clip") return need(1), discard(any_of(binary("<", vector(args[0]), number(0)), OR)), out = nothing(), true;
        if (name == "countbits" || name == "reversebits") return need(1), out = each(args[0], [&](const Val &v) { return made(name == "countbits" ? COUNTBITS : BFREV, v.n, Num::Uint, {as(v, Num::Uint)}); }), only_five(name);
        if (name == "firstbithigh" || name == "firstbitlow") return need(1), out = each(args[0], [&](const Val &v) { return first_bit(v, name == "firstbithigh"); }), only_five(name);
        if (name == "f16tof32") return need(1), out = each(args[0], [&](const Val &v) { return made(F16TOF32, v.n, Num::Float, {as(v, Num::Uint)}); }), only_five(name);
        if (name == "f32tof16") return need(1), out = each(args[0], [&](const Val &v) { return made(F32TOF16, v.n, Num::Uint, {as(v, Num::Float)}); }), only_five(name);
        if (name == "sincos") {
            need(3);
            const Value sine = each(args[0], [&](const Val &v) { return wave(v, true); }), cosine = each(args[0], [&](const Val &v) { return wave(v, false); });
            return write_to(e->args[1].get(), sine), write_to(e->args[2].get(), cosine), out = nothing(), true;
        }
        if (name == "modf") {
            need(2);
            const Value x = kept(args[0]), n = each(x, [&](const Val &v) { return made(ROUND_Z, v.n, Num::Float, {as(v, Num::Float)}); });
            return write_to(e->args[1].get(), n), out = operated("-", x, n), true;
        }
        if (name.find("MemoryBarrier") != std::string::npos) { // of the group 1 and 2, of buffers 4 or 8
            const bool waits = name.find("WithGroupSync") != std::string::npos, all = name.compare(0, 3, "All") == 0, device = name.compare(0, 6, "Device") == 0;
            return need(0), put(SYNC, {}, {}, (uint32_t)(waits | (all || !device) << 1 | (all || device) << 3) << 11), out = nothing(), true;
        }
        if (name.compare(0, 11, "Interlocked") == 0) return interlocked(name.substr(11), e, args), out = nothing(), true;
        return false;
    }
    bool only_five(const std::string &name) const { return five ? true : (fail(name + " is of model 5"), false); }

    // -- In one step -------------------------------------------------------------------------------------------

    // What is added, compared or put at a place of a buffer, texture or groupshared variable. first: the argument behind the place.
    void in_one_step(const std::string &way, const Dst &to_there, const Val &address, Num num, const std::vector<Value> &args, size_t first_one, const Expr *old_place)
    {
        static const std::map<std::string, int> ways = {{"And", 0}, {"Or", 1}, {"Xor", 2}, {"CompareStore", 3}, {"Add", 4}, {"Max", 5}, {"Min", 6}, {"Exchange", 15}, {"CompareExchange", 16}};
        if (!flat.empty() && !flat.back().known()) fail("an Interlocked function in one if with Sample is not supported yet");
        const auto found = ways.find(way);
        if (found == ways.end()) fail("Interlocked" + way + " is unknown");
        int op = ATOMIC_AND + found->second;
        if (num == Num::Uint && (way == "Max" || way == "Min")) op += 2;
        const bool compares = way == "CompareStore" || way == "CompareExchange";
        const size_t values = compares ? 2 : 1;
        if (args.size() < first_one + values) fail("too few arguments for Interlocked" + way);
        std::vector<Val> src = {address};
        for (size_t i = 0; i < values; ++i) src.push_back(as(component(vector(args[first_one + i]), 0), num));
        if (!old_place) {
            if (op >= ATOMIC_AND + 10) fail("Interlocked" + way + " needs a place for the number of before");
            put(op, {to_there}, src).scalars = (int)values;
            return;
        }
        static const std::map<int, int> with_old = {{0, 181}, {1, 182}, {2, 183}, {4, 180}, {5, 186}, {6, 187}, {7, 188}, {8, 189}, {15, 184}, {16, 185}};
        const int reg = new_register();
        put(with_old.at(op - ATOMIC_AND), {to(reg, 1), to_there}, src).scalars = (int)values;
        write_to(old_place, value_of(at_register(reg, 1, num)));
    }
    void interlocked(const std::string &way, const Expr *e, const std::vector<Value> &args)
    {
        Place p;
        int depth = 0;
        if (e->args.empty() || !locate(e->args[0].get(), p, depth) || (p.file != UAV && p.file != GROUP)) fail("Interlocked" + way + " needs a place that others see too");
        const Num num = num_of(p.type);
        if (num == Num::Float || !p.type.is_vector() || p.type.comps != 1) fail("Interlocked" + way + " needs a whole number");
        const Dst there = to_buffer(buffer_of(p), 15);
        Val address = p.at;
        if (p.layout == Layout::Tight) {
            Val offset = whole_number(places_in(p)[0]);
            if (p.rel >= 0) offset = binary("+", at_register(p.rel, 1, Num::Int), offset);
            address = gathered({component(p.at, 0), offset}, Num::Int);
        }
        const size_t values = way == "CompareStore" || way == "CompareExchange" ? 3 : 2;
        in_one_step(way, there, address, num, args, 1, e->args.size() > values ? e->args[values].get() : nullptr);
    }

    // -- On textures and buffers -------------------------------------------------------------------------------

    Resource &named(const Value &v) { return resources[(size_t)v.part[0].a]; }
    Val sampler(const Value &v, bool compares)
    {
        if (v.type.kind != Type::Sampler || v.type.elements) fail("a sampler is needed here");
        named(v).compares |= compares || v.type.object == "SamplerComparisonState";
        return v.part[0];
    }
    void moved(Ins &ins, const Value &by, int n)
    {
        const Val v = as(vector(by), Num::Int);
        for (int i = 0; i < n; ++i) {
            const int x = (int)component(v, i).bits[0];
            if (!v.known() || x < -8 || x > 7) fail("an offset must be a number from -8 to 7 that is known");
            ins.offset[i] = x;
        }
    }
    Value method(const std::string &name, const Expr *e, const std::vector<Value> &args)
    {
        const Value &object = args[0];
        if (!object.type.is_object() || object.type.elements || object.type.kind == Type::Sampler) fail("no function " + name.substr(1));
        const std::string what = name.substr(1), &kind = object.type.object;
        const Type of = object.type.of ? *object.type.of : hlsl::scalar_type(4);
        const Num num = num_of(of);
        const Shape shape = shape_of(kind);
        const auto need = [&](size_t least, size_t most) { if (args.size() < least + 1 || args.size() > most + 1) fail(std::to_string(args.size() - 1) + " arguments for " + what); };
        const auto real = [&](size_t i, int n) { const Val v = as(vector(args[i]), Num::Float); if (v.n < n) fail("too few numbers for " + what); return first(v, n); };
        if (what == "GetDimensions") return dimensions(object, e, args), nothing();
        if (is_raw(object.type) || is_structured(object.type)) return in_buffer(what, object, e, args);
        const auto result = [&](int op, std::vector<Val> src, int scalars, size_t offset_at, int n = 0) {
            const int reg = new_register(), count = n ? n : of.comps;
            Ins &ins = put(op, {to(reg, count)}, src);
            ins.scalars = scalars;
            if (offset_at < args.size()) moved(ins, args[offset_at], shape.moved);
            return value_of(at_register(reg, count, n == 1 ? Num::Float : num));
        };
        const Val here = resource(object.part[0]);
        if (what == "Load") {
            need(1, 3);
            const bool samples = kind.find("MS") != std::string::npos;
            const Val at = as(vector(args[1]), Num::Int);
            if (is_written(object.type)) return value_of(texel(element_of(object, at)));
            if (at.n < shape.places + (kind != "Buffer" && !samples)) fail("too few numbers for Load");
            std::vector<Val> four;
            for (int i = 0; i < 3; ++i) four.push_back(i < shape.places ? component(at, i) : whole_number(0));
            four.push_back(kind == "Buffer" || samples ? whole_number(0) : component(at, shape.places)); // which of the smaller pictures
            if (samples) return need(2, 3), result(LD_MS, {gathered(four, Num::Int), here, as(vector(args[2]), Num::Int)}, 1, 3);
            return result(LD, {gathered(four, Num::Int), here}, 0, 2);
        }
        if (is_written(object.type) || kind == "Buffer" || kind.find("MS") != std::string::npos) fail(kind + " has no function " + what);
        if (what == "CalculateLevelOfDetail" || what == "CalculateLevelOfDetailUnclamped") {
            need(2, 2);
            Val both = here;
            std::fill(both.swiz, both.swiz + 4, (uint8_t)(what.size() > 22)); // the first number is held to what the texture has
            return result(LOD, {real(2, shape.places - shape.array), both, sampler(args[1], false)}, 0, 9, 1);
        }
        if (what.compare(0, 6, "Gather") == 0) {
            if (!five && what != "Gather") fail(what + " is of model 5");
            const bool compares = what.compare(0, 9, "GatherCmp") == 0;
            const std::string letter = what.substr(compares ? 9 : 6);
            const int which = letter.empty() || letter == "Red" ? 0 : letter == "Green" ? 1 : letter == "Blue" ? 2 : letter == "Alpha" ? 3 : -1;
            if (which < 0) fail(kind + " has no function " + what);
            need(compares ? 3 : 2, compares ? 4 : 3);
            Val s = sampler(args[1], compares);
            std::fill(s.swiz, s.swiz + 4, (uint8_t)which);
            std::vector<Val> src = {real(2, shape.places), here, s};
            if (compares) src.push_back(real(3, 1));
            return result(compares ? GATHER4_C : GATHER4, src, compares, compares ? 4 : 3, 4);
        }
        const bool gradients = what == "Sample" || what == "SampleBias" || what == "SampleCmp";
        if (gradients && !is_pixel) fail(what + " is a pixel shader's: SampleLevel is for the others");
        static const std::map<std::string, std::pair<int, int>> ways = {{"Sample", {SAMPLE, 0}}, {"SampleBias", {SAMPLE_B, 1}}, {"SampleLevel", {SAMPLE_L, 1}}, {"SampleCmp", {SAMPLE_C, 1}}, {"SampleCmpLevelZero", {SAMPLE_C_LZ, 1}}, {"SampleGrad", {SAMPLE_D, 2}}};
        const auto way = ways.find(what);
        if (way == ways.end()) fail(kind + " has no function " + what);
        const auto [op, more] = way->second;
        need((size_t)(2 + more), (size_t)(3 + more));
        const bool compares = op == SAMPLE_C || op == SAMPLE_C_LZ;
        std::vector<Val> src = {real(2, shape.places), here, sampler(args[1], compares)};
        if (compares) std::fill(src[1].swiz, src[1].swiz + 4, (uint8_t)0);
        for (int i = 0; i < more; ++i) src.push_back(real((size_t)(3 + i), op == SAMPLE_D ? shape.places - shape.array : 1));
        return result(op, src, op == SAMPLE_D ? 0 : more, (size_t)(3 + more), compares ? 1 : 0);
    }
    Place element_of(const Value &object, const Val &at) // buffer[at]
    {
        const Val &named_by = object.part[0];
        Place p;
        p.file = named_by.file, p.a = named_by.a, p.b = named_by.b, p.which = named_by.rel, p.uneven = named_by.uneven;
        p.type = p.element = object.type.of ? *object.type.of : hlsl::scalar_type(4);
        const bool raw = is_raw(object.type);
        p.layout = raw || is_structured(object.type) ? Layout::Tight : Layout::Registers;
        const int places = p.layout == Layout::Tight ? 1 : shape_of(object.type.object).places;
        if (at.n < places) fail("too few numbers for a place in " + object.type.object);
        if (object.type.object.find("MS") != std::string::npos || object.type.object == "AppendStructuredBuffer" || object.type.object == "ConsumeStructuredBuffer") fail(object.type.object + " cannot be read with an index");
        p.at = kept(as(first(at, places), num_of_index(at)));
        return p;
    }
    static Num num_of_index(const Val &at) { return at.num == Num::Uint ? Num::Uint : Num::Int; }
    Value in_buffer(const std::string &what, const Value &object, const Expr *e, const std::vector<Value> &args)
    {
        const auto need = [&](size_t n) { if (args.size() != n + 1) fail(std::to_string(args.size() - 1) + " arguments for " + what); };
        const std::string &kind = object.type.object;
        const Val &by = object.part[0];
        if (is_raw(object.type)) {
            Type t = type_of(Num::Uint, 1);
            const bool loads = what.compare(0, 4, "Load") == 0, stores = what.compare(0, 5, "Store") == 0 && kind != "ByteAddressBuffer";
            if (loads || stores) {
                const std::string size = what.substr(loads ? 4 : 5);
                if (size.size() > 1 || (!size.empty() && (size[0] < '2' || size[0] > '4'))) fail(kind + " has no function " + what);
                t.comps = size.empty() ? 1 : size[0] - '0';
                need(loads ? 1 : 2);
                Place p = element_of(object, vector(args[1]));
                p.type = t;
                if (loads) return load(p);
                return store(p, args[2]), nothing();
            }
            if (what.compare(0, 11, "Interlocked") == 0 && kind != "ByteAddressBuffer") {
                const Dst there = to_buffer(by, 15);
                const std::string way = what.substr(11);
                const size_t values = way == "CompareStore" || way == "CompareExchange" ? 4 : 3;
                return in_one_step(way, there, as(component(vector(args[1]), 0), Num::Uint), Num::Uint, args, 2, e->args.size() > values ? e->args[values].get() : nullptr), nothing();
            }
            fail(kind + " has no function " + what);
        }
        if (what == "Load") return need(1), load(element_of(object, vector(args[1])));
        const bool up_one = what == "IncrementCounter" || what == "Append", down = what == "DecrementCounter" || what == "Consume";
        const bool appends = kind == "AppendStructuredBuffer" ? what == "Append" : kind == "ConsumeStructuredBuffer" ? what == "Consume" : kind == "RWStructuredBuffer" && (what == "IncrementCounter" || what == "DecrementCounter");
        if (!appends || (!up_one && !down)) fail(kind + " has no function " + what);
        need(what == "Append" ? 1 : 0);
        named(object).counted = true;
        const int reg = new_register();
        const Dst there = to_buffer(by, 0);
        put(up_one ? IMM_ATOMIC_ALLOC : IMM_ATOMIC_CONSUME, {to(reg, 1), there}, {});
        const Val at = at_register(reg, 1, Num::Uint);
        if (what == "IncrementCounter" || what == "DecrementCounter") return value_of(at);
        Value open = object;
        open.type.object = "RWStructuredBuffer";
        const Place p = element_of(open, at);
        if (what == "Consume") return load(p);
        return store(p, args[1]), nothing();
    }
    void dimensions(const Value &object, const Expr *e, const std::vector<Value> &args)
    {
        const std::string &kind = object.type.object;
        const Shape shape = shape_of(kind);
        const auto give = [&](size_t i, const Val &v) { write_to(e->args[i].get(), value_of(v)); };
        Val from = resource(object.part[0], 4, Num::Uint);
        const int reg = new_register();
        const Val all = at_register(reg, 4, Num::Uint);
        if (kind == "Buffer" || kind == "RWBuffer" || is_raw(object.type) || is_structured(object.type)) {
            const bool stride = is_structured(object.type);
            if (args.size() != (stride ? 3u : 2u)) fail("another number of arguments for GetDimensions");
            put(BUFINFO, {to(reg, 1)}, {resource(object.part[0], 1, Num::Uint)});
            give(1, component(all, 0));
            if (stride) give(2, whole_number(size_of(*object.type.of, Layout::Tight), Num::Uint));
            return;
        }
        const bool samples = kind.find("MS") != std::string::npos;
        const size_t sizes = (size_t)(kind.compare(0, 11, "TextureCube") ? shape.places : 2 + shape.array);
        const bool levels = !samples && args.size() == sizes + 3; // (which, width, height, how many)
        if (args.size() != sizes + 1 + samples && !levels) fail("another number of arguments for GetDimensions");
        put(RESINFO, {to(reg, 4)}, {levels ? as(vector(args[1]), Num::Int) : whole_number(0), from}, 2u << 11).scalars = 0; // as whole numbers
        code.back().src[0].n = 1;
        for (size_t i = 0; i < sizes; ++i) give(i + (levels ? 2 : 1), component(all, (int)i));
        if (levels) give(args.size() - 1, component(all, 3));
        if (samples) {
            const int count = new_register();
            put(SAMPLE_INFO, {to(count, 1)}, {resource(object.part[0], 1, Num::Uint)}, 1u << 11);
            give(args.size() - 1, at_register(count, 1, Num::Uint));
        }
    }
};

}
}

#endif
