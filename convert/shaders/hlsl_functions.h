// The functions that HLSL itself has, for the small compiler: on numbers and vectors, matrices, and reading textures.
#ifndef CONVERT_HLSL_FUNCTIONS_H
#define CONVERT_HLSL_FUNCTIONS_H

#include "hlsl_values.h"

#include <map>

namespace hlsl {
namespace {

struct Functions : Values {
    std::map<int, int> sampler_shape; // of each sampler that is read: 2 flat, 3 cube, 4 volume

    static int width(const std::vector<Val> &a) // one number goes with any vector, and the shortest vector counts
    {
        int n = 1;
        for (const Val &v : a) if (v.type.comps > 1) n = n == 1 ? v.type.comps : std::min(n, v.type.comps);
        return n;
    }
    static Val as_float(Val v) { return v.type.kind = Type::Float, v; }
    Val add(const Val &a, const Val &b) { return arithmetic("+", a, b); }
    Val sub(const Val &a, const Val &b) { return arithmetic("-", a, b); }
    Val times(const Val &a, const Val &b) { return arithmetic("*", a, b); }
    template <class F> Val one(const Val &v, F fold, int opcode, bool by_number)
    {
        const int n = v.type.comps;
        if (v.known) return folded(v, v, n, Type::Float, [&](float x, float) { return fold(x); });
        return by_number ? each(opcode, n, v) : result(opcode, n, {make_src(v, n)});
    }
    Val absolute(const Val &v) { Val a = one(v, [](float x) { return std::fabs(x); }, OP_ABS, false); return a.type.kind = v.type.kind == Type::Int ? Type::Int : Type::Float, a; }
    Val fraction(const Val &v) { return one(v, [](float x) { return x - std::floor(x); }, OP_FRC, false); }
    Val power_of_2(const Val &v) { return one(v, [](float x) { return std::exp2(x); }, OP_EXP, true); }
    Val log_of_2(const Val &v) { return one(v, [](float x) { return std::log2(std::fabs(x)); }, OP_LOG, true); }
    Val one_over_root(const Val &v) { return one(v, [](float x) { return 1 / std::sqrt(std::fabs(x)); }, OP_RSQ, true); }
    Val root(const Val &v)
    {
        if (v.known) return folded(v, v, v.type.comps, Type::Float, [](float x, float) { return std::sqrt(x); });
        return each(OP_RCP, v.type.comps, one_over_root(v));
    }
    Val wave(const Val &v, bool sine)
    {
        const int n = v.type.comps;
        if (v.known) return folded(v, v, n, Type::Float, [&](float x, float) { return sine ? std::sin(x) : std::cos(x); });
        std::vector<Val> out;
        for (int i = 0; i < n; ++i) { // the instruction gives the cosine in x and the sine in y
            Dst d; d.vreg = new_vreg(), d.mask = sine ? 2 : 1;
            emit_op(OP_SINCOS, d, {scalar_at(v, i)});
            out.push_back(component(vreg_val(scalar_type(2), d.vreg), sine));
        }
        return gathered(out);
    }
    Val lowest(const Val &a, const Val &b, bool most = false)
    {
        const int n = common(a, b);
        const Type::Kind kind = a.type.kind == b.type.kind ? a.type.kind : Type::Float;
        if (a.known && b.known) return folded(a, b, n, kind, [&](float x, float y) { return most ? std::max(x, y) : std::min(x, y); });
        return result(most ? OP_MAX : OP_MIN, n, {make_src(a, n), make_src(b, n)}, kind);
    }
    Val saturated(const Val &v)
    {
        if (v.known || (!ps2 && !ps3)) return lowest(lowest(v, literal(0), true), literal(1)); // a vertex shader of model 2 has no such instruction
        Dst d; d.vreg = new_vreg(), d.mask = (uint8_t)((1u << v.type.comps) - 1), d.saturate = true;
        emit_op(OP_MOV, d, {make_src(v, v.type.comps)});
        return vreg_val(scalar_type(v.type.comps), d.vreg);
    }
    Val series(const Val &x, const std::vector<float> &factors) // the last factor is for the highest power
    {
        Val sum = literal(factors.back());
        for (size_t i = factors.size() - 1; i--;) sum = add(times(sum, x), literal(factors[i]));
        return sum;
    }
    // The arc functions by the formulas 4.4.46 and 4.4.49 of Abramowitz and Stegun, Handbook of Mathematical Functions.
    Val arc_cosine(const Val &v)
    {
        const Val size = absolute(v), low = sub(literal(1), size);
        const Val angle = times(root(low), series(size, {1.5707963050f, -0.2145988016f, 0.0889789874f, -0.0501743046f, 0.0308918810f, -0.0170881256f, 0.0066700901f, -0.0012624911f}));
        return selected(compared("<", v, literal(0)), sub(literal(3.14159265f), angle), angle);
    }
    Val arc_tangent(const Val &y, const Val &x)
    {
        const Val a = absolute(y), b = absolute(x), high = lowest(a, b, true), low = lowest(a, b);
        const Val none = compared("==", high, literal(0)), t = arithmetic("/", low, selected(none, literal(1), high)), square = times(t, t);
        Val angle = times(t, series(square, {1, -0.3333314528f, 0.1999355085f, -0.1420889944f, 0.1065626393f, -0.0752896400f, 0.0429096138f, -0.0161657367f, 0.0028662257f}));
        angle = selected(compared(">", a, b), sub(literal(1.57079633f), angle), angle);
        angle = selected(compared("<", x, literal(0)), sub(literal(3.14159265f), angle), angle);
        return selected(compared("<", y, literal(0)), negative(angle), angle);
    }
    Val length_of(const Val &v) { return v.type.comps == 1 ? absolute(v) : root(dot_value(v, v)); }
    Val over_all(const Val &v, bool most) // the least or the most of a vector's numbers
    {
        Val out = component(v, 0);
        for (int i = 1; i < v.type.comps; ++i) out = lowest(out, component(v, i), most);
        return out;
    }

    static int arguments_of(const std::string &name) // 0: there is no such function here
    {
        static const std::map<std::string, int> counts = {{"abs", 1}, {"acos", 1}, {"all", 1}, {"any", 1}, {"asin", 1}, {"atan", 1}, {"atan2", 2}, {"ceil", 1}, {"clamp", 3},
            {"cos", 1}, {"cosh", 1}, {"cross", 2}, {"D3DCOLORtoUBYTE4", 1}, {"ddx", 1}, {"ddy", 1}, {"degrees", 1}, {"distance", 2}, {"dot", 2}, {"exp", 1}, {"exp2", 1},
            {"faceforward", 3}, {"floor", 1}, {"fmod", 2}, {"frac", 1}, {"fwidth", 1}, {"ldexp", 2}, {"length", 1}, {"lerp", 3}, {"lit", 3}, {"log", 1}, {"log10", 1}, {"log2", 1},
            {"max", 2}, {"min", 2}, {"normalize", 1}, {"pow", 2}, {"radians", 1}, {"rcp", 1}, {"reflect", 2}, {"refract", 3}, {"round", 1}, {"rsqrt", 1}, {"saturate", 1}, {"sign", 1},
            {"sin", 1}, {"sinh", 1}, {"smoothstep", 3}, {"sqrt", 1}, {"step", 2}, {"tan", 1}, {"tanh", 1}, {"trunc", 1}};
        const auto found = counts.find(name);
        return found == counts.end() ? 0 : found->second;
    }
    Val function(const std::string &name, std::vector<Val> a)
    {
        if ((int)a.size() != arguments_of(name)) throw std::runtime_error("shader: wrong number of arguments to " + name);
        const Val x = a[0], zero = literal(0), unit = literal(1);
        if (name == "abs") return absolute(x);
        if (name == "all") return over_all(truth(x), false);
        if (name == "any") return over_all(truth(x), true);
        if (name == "min" || name == "max") return lowest(x, a[1], name == "max");
        if (name == "clamp") return lowest(lowest(x, a[1], true), a[2]);
        if (name == "sign") return sub(of_kind(compared(">", x, zero), Type::Int), of_kind(compared("<", x, zero), Type::Int));
        for (Val &v : a) v = as_float(v);
        const Val f = a[0], y = a.size() > 1 ? a[1] : zero, z = a.size() > 2 ? a[2] : zero;
        const int n = width(a);
        if (name == "saturate") return saturated(f);
        if (name == "frac") return fraction(f);
        if (name == "floor") return sub(f, fraction(f));
        if (name == "ceil") return add(f, fraction(negative(f)));
        if (name == "round") return function("floor", {add(f, literal(0.5f))});
        if (name == "trunc") return as_float(whole(f));
        if (name == "fmod") return arithmetic("%", f, y);
        if (name == "sqrt") return root(f);
        if (name == "rcp") return arithmetic("/", unit, f);
        if (name == "rsqrt") return one_over_root(f);
        if (name == "exp2") return power_of_2(f);
        if (name == "exp") return power_of_2(times(f, literal(1.44269504f)));
        if (name == "log2") return log_of_2(f);
        if (name == "log") return times(log_of_2(f), literal(0.693147181f));
        if (name == "log10") return times(log_of_2(f), literal(0.301029996f));
        if (name == "ldexp") return times(f, power_of_2(y));
        if (name == "pow") {
            if (f.known && y.known) return folded(f, y, n, Type::Float, [](float p, float q) { return std::pow(p, q); });
            const float whole_power = y.known && y.type.comps == 1 ? y.number[0] : 0;
            if (whole_power < 1 || whole_power > 8 || whole_power != std::trunc(whole_power)) return each(OP_POW, n, f, &y);
            Val square = f, product; // a small whole power is multiplied out, and so keeps its sign
            bool have = false;
            for (int left = (int)whole_power; left; left >>= 1) {
                if (left & 1) product = have ? times(product, square) : square, have = true;
                if (left > 1) square = times(square, square);
            }
            return product;
        }
        if (name == "sin" || name == "cos") return wave(f, name == "sin");
        if (name == "tan") return arithmetic("/", wave(f, true), wave(f, false));
        if (name == "sinh" || name == "cosh" || name == "tanh") {
            const Val up = function("exp", {f}), down = function("exp", {negative(f)}), apart = sub(up, down), both = add(up, down);
            return name == "tanh" ? arithmetic("/", apart, both) : times(name == "sinh" ? apart : both, literal(0.5f));
        }
        if (name == "acos") return arc_cosine(f);
        if (name == "asin") return sub(literal(1.57079633f), arc_cosine(f));
        if (name == "atan") return arc_tangent(f, unit);
        if (name == "atan2") return arc_tangent(f, y);
        if (name == "degrees") return times(f, literal(57.2957795f));
        if (name == "radians") return times(f, literal(0.0174532925f));
        if (name == "dot") return dot_value(f, y);
        if (name == "length") return length_of(f);
        if (name == "distance") return length_of(sub(f, y));
        if (name == "normalize") return times(f, one_over_root(dot_value(f, f)));
        if (name == "cross") {
            const auto turned = [&](const Val &v, int by) { return gathered({component(v, by % 3), component(v, (by + 1) % 3), component(v, (by + 2) % 3)}); };
            if (n < 3) throw std::runtime_error("shader: cross needs vectors of three");
            return sub(times(turned(f, 1), turned(y, 2)), times(turned(f, 2), turned(y, 1)));
        }
        if (name == "lerp") return result(OP_LRP, n, {make_src(z, n), make_src(y, n), make_src(f, n)});
        if (name == "step") return as_float(compared(">=", y, f));
        if (name == "smoothstep") {
            const Val t = saturated(arithmetic("/", sub(z, f), sub(y, f)));
            return times(times(t, t), sub(literal(3), times(literal(2), t)));
        }
        if (name == "reflect") return sub(f, times(times(literal(2), dot_value(f, y)), y));
        if (name == "refract") {
            const Val across = dot_value(y, f), k = sub(unit, times(times(z, z), sub(unit, times(across, across))));
            const Val bent = sub(times(z, f), times(add(times(z, across), root(lowest(k, zero, true))), y));
            return selected(compared("<", k, zero), zero, bent);
        }
        if (name == "faceforward") return selected(compared("<", dot_value(y, z), zero), f, negative(f));
        if (name == "lit") {
            const Val on = compared(">=", f, zero), shines = binary("&&", on, compared(">=", y, zero));
            return gathered({unit, lowest(f, zero, true), selected(shines, function("pow", {y, z}), zero), unit});
        }
        if (name == "ddx" || name == "ddy") return result(name == "ddx" ? OP_DSX : OP_DSY, n, {make_src(f, n)});
        if (name == "fwidth") return add(absolute(function("ddx", {f})), absolute(function("ddy", {f})));
        if (name == "D3DCOLORtoUBYTE4" && n == 4) return times(gathered({component(f, 2), component(f, 1), component(f, 0), component(f, 3)}), literal(255.001953f));
        throw std::runtime_error("shader: " + name + " cannot be used like that");
    }

    // -- Matrices: a value has a register for each column -----------------------------------------------------

    Value multiplied(const Value &a, const Value &b)
    {
        if (!a.type.rows && !b.type.rows) {
            const Val x = vector(a), y = vector(b);
            return value_of(x.type.comps == 1 || y.type.comps == 1 ? times(x, y) : dot_value(x, y));
        }
        if (!a.type.rows || !b.type.rows) { // with one number
            const Value &m = a.type.rows ? a : b, &v = a.type.rows ? b : a;
            if (v.type.is_vector() && v.type.comps == 1) {
                Value out{m.type, {}};
                for (const Val &column : m.part) out.part.push_back(times(column, vector(v)));
                return out;
            }
        }
        // Of two sizes that do not fit the larger is cut, as Microsoft's compiler does with a warning.
        if (!a.type.rows) { // a row before a matrix
            const Val v = vector(a);
            std::vector<Val> out;
            for (const Val &column : b.part) out.push_back(dot_value(v, column));
            return value_of(gathered(out));
        }
        const auto turned = [&](const Val &v) { // a column behind a matrix
            const int columns = std::min(v.type.comps, a.type.comps), rows = a.type.rows;
            Val sum = times(a.part[0], component(v, 0));
            for (int i = 1; i < columns; ++i) sum = result(OP_MAD, rows, {make_src(a.part[(size_t)i], rows), scalar_at(v, i), make_src(sum, rows)});
            return sum;
        };
        if (!b.type.rows) return value_of(turned(vector(b)));
        Value out{a.type, {}};
        out.type.comps = b.type.comps;
        for (const Val &column : b.part) out.part.push_back(turned(column));
        return out;
    }
    Value transposed(const Value &m)
    {
        if (!m.type.rows) throw std::runtime_error("shader: transpose needs a matrix");
        std::vector<Val> numbers;
        for (const Val &column : m.part) for (int r = 0; r < m.type.rows; ++r) numbers.push_back(component(column, r));
        Type type = m.type;
        std::swap(type.rows, type.comps);
        return from_numbers(type, numbers);
    }
    Val determinant(const Value &m)
    {
        const int n = m.type.rows;
        if (n != m.type.comps || n < 2) throw std::runtime_error("shader: determinant needs a square matrix");
        const std::vector<Val> all = numbers_of(m);
        const auto small = [&](auto &self, int row, std::vector<int> columns) -> Val {
            if (columns.size() == 1) return all[(size_t)(row * n + columns[0])];
            Val sum = literal(0);
            for (size_t i = 0; i < columns.size(); ++i) {
                std::vector<int> others = columns;
                others.erase(others.begin() + (long)i);
                const Val part = times(all[(size_t)(row * n + columns[i])], self(self, row + 1, others));
                sum = i == 0 ? part : i % 2 ? sub(sum, part) : add(sum, part);
            }
            return sum;
        };
        std::vector<int> columns;
        for (int i = 0; i < n; ++i) columns.push_back(i);
        return small(small, 0, columns);
    }

    // -- Textures ---------------------------------------------------------------------------------------------

    static bool texture_call(const std::string &name, int &size, int &shape, std::string &way)
    {
        static const struct { const char *name; int size, shape; } kinds[] = {{"tex1D", 1, 2}, {"tex2D", 2, 2}, {"tex3D", 3, 4}, {"texCUBE", 3, 3}};
        for (const auto &k : kinds) {
            const size_t n = std::strlen(k.name);
            if (name.compare(0, n, k.name)) continue;
            size = k.size, shape = k.shape, way = name.substr(n);
            return way.empty() || way == "lod" || way == "grad" || way == "bias" || way == "proj";
        }
        return false;
    }
    Val texture_value(const std::string &name, const std::vector<Value> &a)
    {
        int size = 0, shape = 0;
        std::string way;
        texture_call(name, size, shape, way);
        if (way.empty() && a.size() == 4) way = "grad";
        if (a.size() != (way == "grad" ? 4 : 2)) throw std::runtime_error("shader: wrong number of arguments to " + name);
        if (a[0].type.kind != Type::Sampler || a[0].type.elements) throw std::runtime_error("shader: " + name + " needs a sampler");
        const int number = a[0].part[0].reg_index, before = sampler_shape.emplace(number, shape).first->second;
        if (before != shape) throw std::runtime_error("shader: one sampler for textures of two shapes");
        const auto place = [&](const Value &v, int n) {
            const Val x = vector(converted(v, scalar_type(n)));
            return make_src(x, n);
        };
        Src sampler; sampler.fixed = true, sampler.reg_type = 10, sampler.reg_index = number;
        const bool four = way == "lod" || way == "bias" || way == "proj";
        std::vector<Src> src = {place(a[1], four ? 4 : size), sampler};
        if (way == "grad") src.push_back(place(a[2], size)), src.push_back(place(a[3], size));
        Dst d; d.vreg = new_vreg();
        emit_op(way == "lod" ? OP_TEXLDL : way == "grad" ? OP_TEXLDD : OP_TEXLD, d, src, way == "proj" ? 1 : way == "bias" ? 2 : 0);
        return vreg_val(scalar_type(4), d.vreg);
    }
    void clip(const Val &v) // the pixel goes when one of the numbers is below 0
    {
        const Val least = over_all(v, false);
        Dst d; d.vreg = new_vreg();
        emit_op(OP_MOV, d, {make_src(least, 1)});
        emit_op(OP_TEXKILL, d, {});
    }
};

}
}

#endif
