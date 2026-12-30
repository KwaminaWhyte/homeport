// The values of the small HLSL compiler: numbers in registers or known already, what is worked out from them, and how matrices,
// structs and arrays are put together from them.
#ifndef CONVERT_HLSL_VALUES_H
#define CONVERT_HLSL_VALUES_H

#include "hlsl_emit.h"
#include "hlsl_internal.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace hlsl {
namespace {

// One to four numbers of one register, or numbers that are known while compiling. The register can be written to when it is one of
// the compiler's own or an output: so this is also a place.
struct Val {
    Type type;
    bool known = false;
    float number[4] = {0, 0, 0, 0};
    bool fixed = false;
    int reg_type = 0, reg_index = 0, vreg = -1;
    int from = -1; // a register with a number that is added to reg_index while the shader runs
    uint8_t swiz[4] = {0, 1, 2, 3};
    uint8_t mod = 0; // 1: its negative
};
// Any value: a register for each number or vector, one for each column of a matrix, and arrays and structs part after part. A
// vector whose numbers lie in different registers (the row of a matrix) has a part for each number.
struct Value {
    Type type;
    std::vector<Val> part;
};

inline int swiz_index(char c)
{
    switch (c) {
    case 'x': case 'r': return 0;
    case 'y': case 'g': return 1;
    case 'z': case 'b': return 2;
    case 'w': case 'a': return 3;
    default: throw std::runtime_error(std::string("shader: bad swizzle .") + c);
    }
}
inline bool same_float(float a, float b) { return float_bits(a) == float_bits(b); }

struct Values : Emitter {
    const Program *program = nullptr;
    std::set<int> reserved_const;
    int next_const = 0;
    int address = -1; // what a0 holds now

    // -- Numbers that are known, and the constants for them ---------------------------------------------------

    static Val known(const std::vector<float> &numbers, Type::Kind kind = Type::Float)
    {
        Val v;
        v.type = scalar_type((int)numbers.size()), v.type.kind = kind;
        v.known = true;
        std::copy(numbers.begin(), numbers.end(), v.number);
        return v;
    }
    static Val literal(float number) { return known({number}); }

    // A constant that has these numbers, in any order; what is free of one is used too.
    Src constant(const float *want, int n)
    {
        Src s;
        s.fixed = true, s.reg_type = 2;
        const auto in = [&](ConstEntry &c, bool add) {
            int used = c.used;
            float v[4];
            std::copy(c.v, c.v + 4, v);
            for (int i = 0; i < n; ++i) {
                int at = 0;
                while (at < used && !same_float(v[at], want[i])) ++at;
                if (at == 4 || (at == used && !add)) return false;
                if (at == used) v[used++] = want[i];
                s.swiz[i] = (uint8_t)at;
            }
            for (int i = n; i < 4; ++i) s.swiz[i] = s.swiz[n - 1];
            std::copy(v, v + 4, c.v);
            c.used = used, s.reg_index = c.reg;
            return true;
        };
        for (ConstEntry &c : constants) if (in(c, false)) return s;
        for (ConstEntry &c : constants) if (in(c, true)) return s;
        while (next_const >= 0 && reserved_const.count(next_const)) --next_const;
        if (next_const < 0) throw std::runtime_error("shader: no room for a constant");
        ConstEntry fresh;
        fresh.reg = next_const--;
        constants.push_back(fresh);
        in(constants.back(), true);
        return s;
    }

    // -- One value in an instruction --------------------------------------------------------------------------

    static Val component(const Val &v, int i)
    {
        Val one = v;
        one.type.comps = 1;
        if (v.type.comps == 1) i = 0;
        one.number[0] = v.number[i], one.swiz[0] = v.swiz[i];
        return one;
    }
    static Val first(const Val &v, int n) { Val cut = v; cut.type.comps = std::min(n, v.type.comps); return cut; }
    static Val negative(Val v)
    {
        for (float &x : v.number) x = -x;
        if (!v.known) v.mod ^= 1;
        if (v.type.kind == Type::Bool) v.type.kind = Type::Int;
        return v;
    }
    Val vreg_val(Type type, int vreg) { Val v; v.type = type, v.vreg = vreg; return v; }
    // A constant whose number is only known while the shader runs is fetched by way of the address register, which vertex shaders have.
    Val fetched(Val v)
    {
        if (v.from < 0) return v;
        if (address != v.from) {
            Dst a0; a0.fixed = true, a0.reg_type = 3, a0.mask = 1;
            Src number; number.vreg = v.from;
            std::fill(number.swiz, number.swiz + 4, (uint8_t)0);
            emit_op(OP_MOVA, a0, {number});
            address = v.from;
        }
        Src s;
        s.fixed = true, s.reg_type = v.reg_type, s.reg_index = v.reg_index, s.relative = true;
        Dst d; d.vreg = new_vreg();
        emit_op(OP_MOV, d, {s});
        v.fixed = false, v.vreg = d.vreg, v.from = -1;
        return v;
    }
    Src make_src(Val v, int n)
    {
        if (v.type.comps < n && v.type.comps != 1) throw std::runtime_error("shader: vector size mismatch");
        const bool one = v.type.comps == 1;
        if (v.known) {
            float want[4];
            for (int i = 0; i < n; ++i) want[i] = v.number[one ? 0 : i];
            return constant(want, one ? 1 : n);
        }
        v = fetched(v);
        Src s;
        s.fixed = v.fixed, s.reg_type = v.reg_type, s.reg_index = v.reg_index, s.vreg = v.vreg, s.mod = v.mod;
        for (int i = 0; i < 4; ++i) s.swiz[i] = v.swiz[one ? 0 : std::min(i, v.type.comps - 1)];
        return s;
    }
    Src scalar_at(const Val &v, int i) { return make_src(component(v, i), 1); }
    void emit_op(int opcode, Dst dst, std::vector<Src> src, int ctrl = 0)
    {
        if (code.size() > 60000) throw std::runtime_error("shader: too long");
        IR ins; ins.opcode = opcode, ins.ctrl = ctrl, ins.has_dst = true, ins.dst = dst, ins.src = std::move(src);
        code.push_back(std::move(ins));
    }
    void emit_flow(int opcode, int ctrl = 0, std::vector<Src> src = {})
    {
        if (code.size() > 60000) throw std::runtime_error("shader: too long");
        address = -1;
        IR ins; ins.opcode = opcode, ins.ctrl = ctrl, ins.src = std::move(src);
        code.push_back(std::move(ins));
    }
    Val result(int opcode, int n, std::vector<Src> src, Type::Kind kind = Type::Float)
    {
        Dst d; d.vreg = new_vreg(), d.mask = (uint8_t)((1u << n) - 1);
        emit_op(opcode, d, std::move(src));
        Type type = scalar_type(n); type.kind = kind;
        return vreg_val(type, d.vreg);
    }
    // For the instructions that take one number at a time.
    Val each(int opcode, int n, const Val &a, const Val *b = nullptr)
    {
        const int v = new_vreg();
        for (int i = 0; i < n; ++i) {
            std::vector<Src> src = {scalar_at(a, i)};
            if (b) src.push_back(scalar_at(*b, i));
            Dst d; d.vreg = v, d.mask = (uint8_t)(1u << i);
            emit_op(opcode, d, std::move(src));
        }
        return vreg_val(scalar_type(n), v);
    }

    // -- Arithmetic -------------------------------------------------------------------------------------------

    static int common(const Val &a, const Val &b) // one number goes with any vector, and of two vectors the longer is cut
    {
        return a.type.comps == 1 || b.type.comps == 1 ? std::max(a.type.comps, b.type.comps) : std::min(a.type.comps, b.type.comps);
    }
    template <class F> static Val folded(const Val &a, const Val &b, int n, Type::Kind kind, F of)
    {
        std::vector<float> out;
        for (int i = 0; i < n; ++i) out.push_back(of(component(a, i).number[0], component(b, i).number[0]));
        return known(out, kind);
    }
    Val whole(const Val &v) // without what is behind the point
    {
        if (v.type.kind != Type::Float) { Val same = v; same.type.kind = Type::Int; return same; }
        const int n = v.type.comps;
        if (v.known) return folded(v, v, n, Type::Int, [](float x, float) { return std::trunc(x); });
        const Val size = result(OP_ABS, n, {make_src(v, n)}), low = result(OP_SUB, n, {make_src(size, n), make_src(result(OP_FRC, n, {make_src(size, n)}), n)});
        const Val below = result(OP_SLT, n, {make_src(v, n), make_src(literal(0), n)});
        return result(OP_CND, n, {make_src(below, n), make_src(negative(low), n), make_src(low, n)}, Type::Int);
    }
    Val arithmetic(const std::string &op, const Val &a, const Val &b)
    {
        const int n = common(a, b);
        const Type::Kind kind = a.type.kind != Type::Float && b.type.kind != Type::Float ? Type::Int : Type::Float;
        if (a.known && b.known) {
            bool good = true;
            const Val v = folded(a, b, n, kind, [&](float x, float y) {
                if (op == "+") return x + y;
                if (op == "-") return x - y;
                if (op == "*") return x * y;
                if (y == 0) return good = false, 0.f;
                if (op == "%") return std::fmod(x, y);
                return kind == Type::Int ? std::trunc(x / y) : x / y;
            });
            if (good) return v;
        }
        if (op == "+" || op == "-" || op == "*")
            return result(op == "+" ? OP_ADD : op == "-" ? OP_SUB : OP_MUL, n, {make_src(a, n), make_src(b, n)}, kind);
        if (op == "%") return arithmetic("-", first(a, n), arithmetic("*", first(b, n), whole(divided(a, b, n))));
        const Val quotient = divided(a, b, n);
        return kind == Type::Int ? whole(quotient) : quotient;
    }
    Val divided(const Val &a, const Val &b, int n)
    {
        const Val over = each(OP_RCP, std::min(n, b.type.comps), b);
        return a.known && a.type.comps == 1 && a.number[0] == 1 && over.type.comps == n ? over : result(OP_MUL, n, {make_src(a, n), make_src(over, n)});
    }
    Val compared(const std::string &op, const Val &a, const Val &b)
    {
        const int n = common(a, b);
        if (a.known && b.known) return folded(a, b, n, Type::Bool, [&](float x, float y) -> float {
            return op == "<" ? x < y : op == ">" ? x > y : op == "<=" ? x <= y : op == ">=" ? x >= y : op == "==" ? x == y : x != y;
        });
        if (op == "==" || op == "!=") {
            const Val apart = negative(result(OP_ABS, n, {make_src(result(OP_SUB, n, {make_src(a, n), make_src(b, n)}), n)}));
            return result(op == "==" ? OP_SGE : OP_SLT, n, {make_src(apart, n), make_src(literal(0), n)}, Type::Bool);
        }
        const bool turned = op == ">" || op == "<=";
        return result(op == "<" || op == ">" ? OP_SLT : OP_SGE, n, {make_src(turned ? b : a, n), make_src(turned ? a : b, n)}, Type::Bool);
    }
    Val truth(const Val &v) { return v.type.kind == Type::Bool ? v : compared("!=", v, literal(0)); }
    Val binary(const std::string &op, const Val &a, const Val &b)
    {
        if (op == "&&" || op == "||") {
            const Val x = truth(a), y = truth(b);
            const int n = common(x, y);
            if (x.known && y.known) return folded(x, y, n, Type::Bool, [&](float p, float q) { return op == "&&" ? std::min(p, q) : std::max(p, q); });
            return result(op == "&&" ? OP_MIN : OP_MAX, n, {make_src(x, n), make_src(y, n)}, Type::Bool);
        }
        if (op == "+" || op == "-" || op == "*" || op == "/" || op == "%") return arithmetic(op, a, b);
        return compared(op, a, b);
    }
    Val selected(const Val &yes, const Val &a, const Val &b)
    {
        const int n = common(a, b);
        const Type::Kind kind = a.type.kind == b.type.kind ? a.type.kind : Type::Float;
        if (yes.known && yes.type.comps == 1) {
            Val v = first(yes.number[0] ? a : b, n);
            if (v.type.comps == n) return v.type.kind = kind, v;
        }
        return result(OP_CND, n, {make_src(yes, n), make_src(a, n), make_src(b, n)}, kind);
    }
    Val dot_value(const Val &a, const Val &b)
    {
        const int n = common(a, b);
        if (n > 2) return result(n == 3 ? OP_DP3 : OP_DP4, 1, {make_src(a, n), make_src(b, n)});
        const Val product = arithmetic("*", first(a, n), first(b, n));
        return n == 1 ? product : arithmetic("+", component(product, 0), component(product, 1));
    }

    // -- Values of more than one register ---------------------------------------------------------------------

    static Value value_of(const Val &v) { return {v.type, {v}}; }
    // The numbers of a value in the order in which the language writes them down (a matrix by rows): register and place in it.
    void order(const Type &t, int at, std::vector<std::pair<int, int>> &out) const
    {
        if (t.elements) {
            const Type one = t.element();
            for (int i = 0, n = program->registers(one); i < t.elements; ++i) order(one, at + i * n, out);
        } else if (t.is_struct()) {
            for (const Field &f : program->structs.at(t.name).fields) order(f.type, at, out), at += program->registers(f.type);
        } else if (t.rows) {
            for (int r = 0; r < t.rows; ++r) for (int c = 0; c < t.comps; ++c) out.push_back({at + c, r});
        } else for (int i = 0; i < t.comps; ++i) out.push_back({at, i});
    }
    void types_of_parts(const Type &t, std::vector<Type> &out) const
    {
        for (int i = 0; i < std::max(t.elements, 1); ++i) {
            if (t.is_struct()) for (const Field &f : program->structs.at(t.name).fields) types_of_parts(f.type, out);
            else if (t.rows) for (int c = 0; c < t.comps; ++c) { Type column = scalar_type(t.rows); column.kind = t.kind; out.push_back(column); }
            else out.push_back(t.element());
        }
    }
    std::vector<Val> numbers_of(const Value &v) const
    {
        std::vector<Val> out;
        if (v.type.is_vector()) {
            for (const Val &p : v.part) for (int i = 0; i < p.type.comps; ++i) out.push_back(component(p, i));
            return out;
        }
        if (v.type.is_object() || v.type.kind == Type::Void) throw std::runtime_error("shader: that has no value");
        std::vector<std::pair<int, int>> places;
        order(v.type, 0, places);
        for (const auto &[part, i] : places) out.push_back(component(v.part[(size_t)part], i));
        return out;
    }
    // One register with these numbers. They stay where they are when they are in one already.
    Val gathered(const std::vector<Val> &numbers)
    {
        Val v = numbers[0];
        v.type.comps = (int)numbers.size();
        bool same = true;
        for (size_t i = 0; i < numbers.size(); ++i) {
            const Val &x = numbers[i];
            same = same && x.known == v.known && (x.known || (x.fixed == v.fixed && x.reg_type == v.reg_type && x.reg_index == v.reg_index && x.vreg == v.vreg && x.from == v.from && x.mod == v.mod));
            v.number[i] = x.number[0], v.swiz[i] = x.swiz[0];
            if (x.type.kind != v.type.kind) v.type.kind = Type::Float;
        }
        if (same) return v;
        Type type = v.type;
        const Val out = vreg_val(type, new_vreg());
        std::vector<Val> to;
        for (int i = 0; i < type.comps; ++i) to.push_back(component(out, i));
        store(to, numbers);
        return out;
    }
    Val vector(const Value &v)
    {
        if (!v.type.is_vector()) throw std::runtime_error("shader: a number or vector is needed here");
        if (v.part.size() == 1) return v.part[0];
        Val one = gathered(v.part);
        one.type = v.type;
        return one;
    }
    // Numbers to places, with one instruction for each pair of registers. What is read must not have been written before.
    void store(const std::vector<Val> &to, std::vector<Val> from)
    {
        const auto same_place = [](const Val &a, const Val &b) { return a.fixed == b.fixed && a.reg_type == b.reg_type && a.reg_index == b.reg_index && a.vreg == b.vreg; };
        const auto group = [&](size_t i, size_t j) {
            return same_place(to[i], to[j]) && from[i].known == from[j].known && (from[i].known || (same_place(from[i], from[j]) && from[i].mod == from[j].mod && from[i].from == from[j].from));
        };
        std::vector<char> done(to.size());
        bool more = false, crossed = false;
        for (size_t i = 0; i < to.size(); ++i) {
            more |= !group(0, i);
            for (size_t j = 0; j < to.size(); ++j) crossed |= !from[i].known && !from[i].fixed && same_place(from[i], to[j]);
        }
        if (more && crossed) {
            for (Val &v : from) if (!v.known) v = result(OP_MOV, 1, {make_src(v, 1)}, v.type.kind);
        }
        for (size_t i = 0; i < to.size(); ++i) {
            if (done[i]) continue;
            const Val &t = to[i];
            if (t.known || t.from >= 0 || t.mod || (t.fixed && (t.reg_type < 4 || t.reg_type > 9 || t.reg_type == 7))) throw std::runtime_error("shader: read-only value assigned");
            Dst d; d.fixed = t.fixed, d.reg_type = t.reg_type, d.reg_index = t.reg_index, d.vreg = t.vreg, d.mask = 0;
            std::vector<std::pair<int, Val>> parts;
            for (size_t j = i; j < to.size(); ++j) {
                if (done[j] || !group(i, j)) continue;
                done[j] = 1, d.mask |= (uint8_t)(1u << to[j].swiz[0]);
                parts.push_back({to[j].swiz[0], from[j]});
            }
            Val packed = parts[0].second;
            packed.type.comps = (int)parts.size();
            for (size_t k = 0; k < parts.size(); ++k) packed.number[k] = parts[k].second.number[0], packed.swiz[k] = parts[k].second.swiz[0];
            const Src have = make_src(packed, packed.type.comps);
            Src s = have;
            std::fill(s.swiz, s.swiz + 4, have.swiz[0]);
            for (size_t k = 0; k < parts.size(); ++k) s.swiz[parts[k].first] = have.swiz[k];
            emit_op(OP_MOV, d, {s});
        }
    }
    Value fresh(const Type &type)
    {
        Value v{type, {}};
        std::vector<Type> types;
        types_of_parts(type, types);
        for (const Type &t : types) v.part.push_back(vreg_val(t, new_vreg()));
        return v;
    }
    Value from_numbers(const Type &type, const std::vector<Val> &numbers)
    {
        std::vector<std::pair<int, int>> places;
        order(type, 0, places);
        if (numbers.size() != places.size()) throw std::runtime_error("shader: " + std::to_string(numbers.size()) + " numbers where " + std::to_string(places.size()) + " are needed");
        std::vector<Type> types;
        types_of_parts(type, types);
        std::vector<std::vector<Val>> of(types.size());
        for (size_t i = 0; i < types.size(); ++i) of[i].resize((size_t)types[i].comps);
        for (size_t i = 0; i < places.size(); ++i) of[(size_t)places[i].first][(size_t)places[i].second] = numbers[i];
        Value v{type, {}};
        for (size_t i = 0; i < types.size(); ++i) v.part.push_back(of_kind(gathered(of[i]), types[i].kind));
        return v;
    }
    Val of_kind(Val v, Type::Kind kind)
    {
        if (kind == v.type.kind) return v;
        if (kind == Type::Int) return whole(v);
        if (kind == Type::Bool) return truth(v);
        v.type.kind = kind;
        return v;
    }
    // As the language makes one type from another without being asked: one number for all of them, the first ones of a longer
    // vector, the upper left of a larger matrix.
    Value converted(const Value &v, const Type &type)
    {
        if (type.elements != v.type.elements || type.name != v.type.name || type.is_object() != v.type.is_object()) {
            if (!v.type.is_vector() || v.type.comps != 1) throw std::runtime_error("shader: a value of another type is needed here");
        } else if (type.is_object()) return v;
        else if (type.elements || type.is_struct()) {
            if (type.rows != v.type.rows || type.comps != v.type.comps) throw std::runtime_error("shader: an array of another type is needed here");
            return v;
        }
        std::vector<Type> types;
        types_of_parts(type, types);
        Value out{type, {}};
        if (v.type.is_vector() && v.type.comps == 1) {
            Val one = vector(v);
            for (const Type &t : types) {
                Val all = of_kind(one, t.kind);
                std::fill(all.number, all.number + 4, all.number[0]);
                std::fill(all.swiz, all.swiz + 4, all.swiz[0]);
                all.type.comps = t.comps;
                out.part.push_back(all);
            }
            return out;
        }
        if (!type.rows != !v.type.rows || type.rows > v.type.rows || type.comps > v.type.comps) throw std::runtime_error("shader: vector size mismatch");
        if (!type.rows) return value_of(of_kind(first(vector(v), type.comps), type.kind));
        for (size_t i = 0; i < types.size(); ++i) out.part.push_back(of_kind(first(v.part[i], type.rows), type.kind));
        return out;
    }
    void assign(const Value &to, const Value &value)
    {
        const Value from = converted(value, to.type);
        store(numbers_of(to), numbers_of(from));
    }
};

}
}

#endif
