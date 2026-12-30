// The values of the small HLSL compiler for models 4 and 5: what is worked out from numbers and vectors, matrices and structs put together
// from them, and where they lie in registers, constant blocks and buffers.
#ifndef CONVERT_HLSL_VALUES10_H
#define CONVERT_HLSL_VALUES10_H

#include "hlsl_code10.h"

namespace hlsl10 {
namespace {

using hlsl::Expr;
using hlsl::Field;
using hlsl::Function;
using hlsl::Global;
using hlsl::NO_BOUND;
using hlsl::Param;
using hlsl::Program;
using hlsl::Stmt;
using hlsl::Type;

// Any value: a part for each number or vector, one for each column of a matrix, and arrays and structs part after part. A texture or
// a sampler has one part, which names it, and an array of them names the first.
struct Value {
    Type type;
    std::vector<Val> part;
};
enum class Layout { Registers, Constants, Tight }; // each vector in a register of its own, as in a cbuffer, or without gaps
// Where a value lies.
struct Place {
    Type type;
    int file = TEMP, a = 0, b = 0; // b: which one of an array of buffers
    Layout layout = Layout::Registers;
    int offset = 0;           // in bytes
    int rel = -1;             // a register with registers (or bytes, where there are no gaps) to add
    std::vector<int> numbers; // of a few numbers out of a vector or matrix: the place of each
    int pick = -1;            // a register with the one of them that is meant
    int which = -1;           // a register that is added to b
    bool uneven = false;      // as in Val
    bool whole = false;       // an array of constant buffers, before one of them is picked
    Val at;                   // of an element of a buffer or texture
    Type element;             // and what the whole element is
};

[[noreturn]] void fail(const std::string &what) { throw std::runtime_error(what); }
Num num_of(const Type &t) { return t.kind == Type::Bool ? Num::Bool : t.kind == Type::Int ? (t.is_unsigned ? Num::Uint : Num::Int) : Num::Float; }
Type type_of(Num num, int n)
{
    Type t = hlsl::scalar_type(n);
    t.kind = num == Num::Float ? Type::Float : num == Num::Bool ? Type::Bool : Type::Int, t.is_unsigned = num == Num::Uint;
    return t;
}
Type column_of(const Type &matrix) { Type t = type_of(num_of(matrix), matrix.rows); return t; }
bool same_type(const Type &a, const Type &b) { return a.name == b.name && a.rows == b.rows && a.comps == b.comps && a.elements == b.elements && a.object == b.object && a.is_object() == b.is_object() && (a.kind == Type::Void) == (b.kind == Type::Void); }

struct Values : Code {
    const Program *program = nullptr;

    // -- One vector --------------------------------------------------------------------------------------------

    Val as(const Val &v, Num to)
    {
        if (v.num == to || (v.num != Num::Bool && v.num != Num::Float && to != Num::Bool && to != Num::Float)) { Val same = v; same.num = to; return same; }
        if (to == Num::Bool) return v.num == Num::Float ? made(NE, v.n, to, {v, number(0)}) : made(INE, v.n, to, {v, whole_number(0)});
        if (v.num == Num::Bool) return made(AND, v.n, to, {v, literal_bits(to == Num::Float ? bits_of(1) : 1, to)});
        if (to == Num::Float) return made(v.num == Num::Uint ? UTOF : ITOF, v.n, to, {v});
        return made(to == Num::Uint ? FTOU : FTOI, v.n, to, {v});
    }
    static Num common_num(Num a, Num b)
    {
        if (a == Num::Float || b == Num::Float) return Num::Float;
        return a == Num::Uint || b == Num::Uint ? Num::Uint : Num::Int;
    }
    static int common(const Val &a, const Val &b) { return a.n == 1 || b.n == 1 ? std::max(a.n, b.n) : std::min(a.n, b.n); } // one number goes with any vector, and of two vectors the longer is cut
    Val negative(Val v)
    {
        if (v.num == Num::Float) {
            for (uint32_t &b : v.bits) b ^= 0x80000000u;
            return v.neg = !v.known() && !v.neg, v;
        }
        return made(INEG, v.n, v.num == Num::Bool ? Num::Int : v.num, {as(v, v.num == Num::Bool ? Num::Int : v.num)});
    }
    Val absolute(Val v)
    {
        if (v.num != Num::Float) return v.num == Num::Uint ? v : made(IMAX, v.n, Num::Int, {as(v, Num::Int), negative(v)});
        for (uint32_t &b : v.bits) b &= 0x7fffffffu;
        return v.neg = false, v.abs = !v.known(), v;
    }
    Val truth(const Val &v) { return as(v, Num::Bool); }
    Val opposite(const Val &v) { return made(NOT, v.n, Num::Bool, {truth(v)}); }
    Val selected(const Val &yes, const Val &a, const Val &b)
    {
        const Num num = a.num == b.num ? a.num : common_num(a.num, b.num);
        const int n = std::max(yes.n, common(a, b));
        return made(MOVC, n, num, {truth(yes), as(a, num), as(b, num)});
    }
    Val binary(const std::string &op, const Val &a, const Val &b)
    {
        const int n = common(a, b);
        if (op == "&&" || op == "||") return made(op == "&&" ? AND : OR, n, Num::Bool, {truth(a), truth(b)});
        const Num num = common_num(a.num, b.num);
        const Val x = as(a, num), y = as(b, num);
        const bool real = num == Num::Float, sign = num == Num::Int;
        if (op == "==") return made(real ? EQ : IEQ, n, Num::Bool, {x, y});
        if (op == "!=") return made(real ? NE : INE, n, Num::Bool, {x, y});
        if (op == "<" || op == ">") return made(real ? LT : sign ? ILT : ULT, n, Num::Bool, op == "<" ? std::vector<Val>{x, y} : std::vector<Val>{y, x});
        if (op == ">=" || op == "<=") return made(real ? GE : sign ? IGE : UGE, n, Num::Bool, op == ">=" ? std::vector<Val>{x, y} : std::vector<Val>{y, x});
        if (op == "+") return made(real ? ADD : IADD, n, num, {x, y});
        if (op == "-") return made(real ? ADD : IADD, n, num, {x, negative(y)});
        if (op == "*") return made(real ? MUL : IMUL, n, num, {x, y});
        if (real && op == "/") return made(DIV, n, num, {x, y});
        if (op == "/" || op == "%") return rest_or_quotient(op == "%", x, y, n, num);
        if (real) fail(op + " needs whole numbers");
        if (op == "&") return made(AND, n, num, {x, y});
        if (op == "|") return made(OR, n, num, {x, y});
        if (op == "^") return made(XOR, n, num, {x, y});
        const Num left = a.num == Num::Bool ? Num::Int : a.num; // the number of places has no say in what comes out
        if (op == "<<") return made(ISHL, n, left, {as(a, left), y});
        if (op == ">>") return made(left == Num::Uint ? USHR : ISHR, n, left, {as(a, left), y});
        fail("an operator " + op);
    }
    Val rest_or_quotient(bool rest, const Val &x, const Val &y, int n, Num num)
    {
        if (num == Num::Float) { // what is left has the sign of x
            const Val q = made(DIV, n, num, {x, y}), part = made(FRC, n, num, {absolute(q)});
            return made(MUL, n, num, {selected(made(GE, n, Num::Bool, {q, negative(q)}), part, negative(part)), y});
        }
        const bool sign = num == Num::Int;
        const Val p = sign ? absolute(x) : x, q = sign ? absolute(y) : y;
        const Val quotient = made(UDIV, n, Num::Uint, {p, q});
        const Val out = !rest ? quotient : made(IADD, n, Num::Uint, {p, negative(made(IMUL, n, Num::Uint, {quotient, q}))});
        if (!sign) return out;
        const Val below = made(ILT, n, Num::Bool, {rest ? x : made(XOR, n, num, {x, y}), whole_number(0)});
        return selected(below, negative(as(out, num)), as(out, num));
    }
    Val dot(const Val &a, const Val &b)
    {
        const int n = common(a, b);
        if (common_num(a.num, b.num) == Num::Float && n > 1) return made(n == 2 ? DP2 : n == 3 ? DP3 : DP4, 1, Num::Float, {as(first(a, n), Num::Float), as(first(b, n), Num::Float)});
        const Val product = binary("*", first(a, n), first(b, n));
        Val sum = component(product, 0);
        for (int i = 1; i < n; ++i) sum = binary("+", sum, component(product, i));
        return sum;
    }
    Val kept(const Val &v) // as it is now, whatever happens to the variable that it is in
    {
        const bool still = v.known() || v.file == CONSTANT || v.file == INPUT || v.file == RESOURCE || v.file == SAMPLER || v.file == UAV || (v.file == TEMP && !changes[(size_t)v.a]);
        return still && (v.rel < 0 || !changes[(size_t)v.rel]) && (v.block_rel < 0 || !changes[(size_t)v.block_rel]) ? v : copied(v);
    }
    Val copied(const Val &v)
    {
        const int reg = new_register();
        put(MOV, {to(reg, v.n)}, {v});
        Val out = at_register(reg, v.n, v.num);
        return out.uneven = v.uneven, out;
    }

    // -- How a type lies in memory -----------------------------------------------------------------------------

    static int up(int x, int by) { return (x + by - 1) / by * by; }
    int size_of(const Type &t, Layout l) const
    {
        if (t.elements) { const Type one = t.element(); return stride_of(one, l) * (t.elements - 1) + size_of(one, l); }
        if (t.is_struct()) {
            int at = 0;
            for (const Field &f : program->structs.at(t.name).fields) at = place_of(f.type, at, l) + size_of(f.type, l);
            return at;
        }
        if (l == Layout::Registers) return 16 * (t.rows ? t.comps : 1);
        if (!t.rows) return 4 * t.comps;
        if (l == Layout::Tight) return 4 * t.rows * t.comps;
        return t.by_rows ? 16 * (t.rows - 1) + 4 * t.comps : 16 * (t.comps - 1) + 4 * t.rows;
    }
    int stride_of(const Type &element, Layout l) const { const int size = size_of(element, l); return l == Layout::Tight ? size : up(size, 16); }
    // Where one begins that comes behind the first `at` bytes ("Packing Rules for Constant Variables").
    int place_of(const Type &t, int at, Layout l) const
    {
        if (l == Layout::Tight) return at;
        const bool own = l == Layout::Registers || t.elements || t.rows || t.is_struct();
        return own || at / 16 != (at + 4 * t.comps - 1) / 16 ? up(at, 16) : at;
    }
    // The places of the numbers of a vector, or of a matrix: column after column.
    static std::vector<int> number_places(const Type &t, int at, Layout l)
    {
        std::vector<int> out;
        const int tight = t.by_rows ? 4 * t.comps : 4 * t.rows, line = l == Layout::Tight ? tight : 16;
        for (int c = 0; c < t.comps; ++c) {
            if (!t.rows) { out.push_back(at + 4 * c); continue; }
            for (int r = 0; r < t.rows; ++r) out.push_back(at + (t.by_rows && l != Layout::Registers ? r * line + 4 * c : c * line + 4 * r));
        }
        return out;
    }
    // Calls what with the type and the place of each number, vector and column in a type.
    template <class F> void leaves(const Type &t, int at, Layout l, F &&what) const
    {
        if (t.elements) {
            const Type one = t.element();
            for (int i = 0, by = stride_of(one, l); i < t.elements; ++i) leaves(one, at + i * by, l, what);
        } else if (t.is_struct()) {
            int inside = 0;
            for (const Field &f : program->structs.at(t.name).fields) {
                inside = place_of(f.type, inside, l);
                leaves(f.type, at + inside, l, what);
                inside += size_of(f.type, l);
            }
        } else {
            const std::vector<int> all = number_places(t, at, l);
            if (!t.rows) return what(t, all);
            for (int c = 0; c < t.comps; ++c) what(column_of(t), std::vector<int>(all.begin() + c * t.rows, all.begin() + (c + 1) * t.rows));
        }
    }
    int parts_of(const Type &t) const { return t.is_object() ? 1 : program->registers(t); }

    // -- Values of more than one part --------------------------------------------------------------------------

    static Value value_of(const Val &v) { return {type_of(v.num, v.n), {v}}; }
    static Value nothing() { Type t; t.kind = Type::Void, t.comps = 0; return {t, {}}; }
    // The numbers in the order in which the language writes them down: a matrix by rows.
    std::vector<Val> numbers_of(const Value &v) const
    {
        if (v.type.is_object() || v.type.kind == Type::Void) fail("that has no value");
        std::vector<Val> out;
        size_t part = 0;
        order(v.type, v, part, out);
        return out;
    }
    void order(const Type &t, const Value &v, size_t &part, std::vector<Val> &out) const
    {
        if (t.elements) { const Type one = t.element(); for (int i = 0; i < t.elements; ++i) order(one, v, part, out); return; }
        if (t.is_struct()) { for (const Field &f : program->structs.at(t.name).fields) order(f.type, v, part, out); return; }
        for (int r = 0; r < t.rows; ++r) for (int c = 0; c < t.comps; ++c) out.push_back(component(v.part[part + (size_t)c], r));
        for (int i = 0; !t.rows && i < t.comps; ++i) out.push_back(component(v.part[part], i));
        part += (size_t)(t.rows ? t.comps : 1);
    }
    // One register with these numbers. They stay where they are when they are in one already.
    Val gathered(const std::vector<Val> &numbers, Num num)
    {
        std::vector<Val> all;
        for (const Val &x : numbers) all.push_back(as(x, num));
        Val v = all[0];
        v.n = (int)all.size();
        bool same = true;
        for (size_t i = 0; i < all.size(); ++i) {
            same = same && all[i].known() == v.known() && (v.known() || same_register(all[i], v));
            v.swiz[i] = all[i].swiz[0], v.bits[i] = all[i].bits[0];
        }
        if (same) return v;
        const int reg = new_register();
        std::vector<Dst> to_all;
        for (int i = 0; i < v.n; ++i) { Dst d; d.a = reg, d.mask = (uint8_t)(1u << i); to_all.push_back(d); }
        move(to_all, all);
        return at_register(reg, v.n, num);
    }
    // Numbers to single places, with one instruction for those that lie in one register and come from one.
    void move(const std::vector<Dst> &to_all, const std::vector<Val> &from, const Val *yes = nullptr)
    {
        std::vector<char> done(from.size());
        for (size_t i = 0; i < from.size(); ++i) {
            if (done[i]) continue;
            Dst d = to_all[i];
            Val v = from[i];
            const Val old_is = v;
            for (size_t j = i; j < from.size(); ++j) {
                const Dst &e = to_all[j];
                if (done[j] || e.file != d.file || e.a != d.a || e.b != d.b || from[j].known() != old_is.known() || (!old_is.known() && !same_register(from[j], old_is))) continue;
                done[j] = 1, d.mask |= e.mask;
                for (int k = 0; k < 4; ++k) if (e.mask >> k & 1) v.swiz[k] = from[j].swiz[0], v.bits[k] = from[j].bits[0];
            }
            v.n = 4;
            if (!yes) { put(MOV, {d}, {v}); continue; }
            Val old; old.file = d.file, old.a = d.a, old.b = d.b, old.rel = d.rel, old.rel_at = d.rel_at, old.n = 4;
            put(MOVC, {d}, {*yes, v, old});
        }
    }
    Val vector(const Value &v)
    {
        if (!v.type.is_vector()) fail("a number or vector is needed here");
        return v.part[0];
    }
    Value from_numbers(const Type &type, const std::vector<Val> &numbers)
    {
        Value v{type, {}};
        size_t at = 0;
        const auto take = [&](const Type &t, auto &&self) -> void {
            if (t.elements) { const Type one = t.element(); for (int i = 0; i < t.elements; ++i) self(one, self); return; }
            if (t.is_struct()) { for (const Field &f : program->structs.at(t.name).fields) self(f.type, self); return; }
            const size_t n = (size_t)(t.rows ? t.rows * t.comps : t.comps);
            if (at + n > numbers.size()) fail(std::to_string(numbers.size()) + " numbers are not enough for this type");
            for (int c = 0; c < (t.rows ? t.comps : 1); ++c) {
                std::vector<Val> part;
                for (int i = 0; i < (t.rows ? t.rows : t.comps); ++i) part.push_back(numbers[at + (size_t)(t.rows ? i * t.comps + c : i)]);
                v.part.push_back(gathered(part, num_of(t)));
            }
            at += n;
        };
        take(type, take);
        if (at != numbers.size()) fail(std::to_string(numbers.size()) + " numbers where " + std::to_string(at) + " are needed");
        return v;
    }
    std::vector<Num> kinds_of(const Type &t) const
    {
        std::vector<Num> out;
        leaves(t, 0, Layout::Registers, [&](const Type &leaf, const std::vector<int> &) { out.push_back(num_of(leaf)); });
        return out;
    }
    // As the language makes one type from another without being asked: one number for all of them, the first ones of a longer vector,
    // the upper left of a larger matrix.
    Value converted(const Value &v, const Type &type)
    {
        if (v.type.kind == Type::Void || type.kind == Type::Void) fail("that has no value");
        const bool one = v.type.is_vector() && v.type.comps == 1;
        if (type.is_object() || v.type.is_object()) {
            if (type.object != v.type.object || type.elements != v.type.elements) fail("a " + (type.object.empty() ? "number" : type.object) + " is needed here");
            return v;
        }
        if (!one && (type.elements != v.type.elements || type.name != v.type.name)) fail("a value of another type is needed here");
        Value out{type, {}};
        if (one) {
            leaves(type, 0, Layout::Registers, [&](const Type &t, const std::vector<int> &) {
                Val all = as(v.part[0], num_of(t));
                all = spread(all), all.n = t.comps;
                out.part.push_back(all);
            });
            return out;
        }
        if (type.elements || type.is_struct()) {
            if (type.rows != v.type.rows || type.comps != v.type.comps) fail("an array of another type is needed here");
            const std::vector<Num> kinds = kinds_of(type);
            for (size_t i = 0; i < v.part.size(); ++i) out.part.push_back(as(v.part[i], kinds[i]));
            return out;
        }
        if (!type.rows != !v.type.rows) { // float4 and float1x4 are the same numbers, and a vector goes to a matrix of one row or column
            const Type &m = type.rows ? type : v.type;
            const int n = m.rows * m.comps;
            if ((m.rows == 1 || m.comps == 1) && n == (type.rows ? v.type.comps : type.comps)) return from_numbers(type, numbers_of(v));
            fail("a matrix and a vector do not go together here");
        }
        if (type.rows > v.type.rows || type.comps > v.type.comps) fail("a vector of " + std::to_string(v.type.comps) + " numbers where " + std::to_string(type.comps) + " are needed");
        if (!type.rows) return out.part.push_back(as(first(v.part[0], type.comps), num_of(type))), out;
        for (int c = 0; c < type.comps; ++c) out.part.push_back(as(first(v.part[(size_t)c], type.rows), num_of(type)));
        return out;
    }
    Value kept(const Value &v)
    {
        Value own = v;
        for (Val &p : own.part) p = kept(p);
        return own;
    }
    Value parts(const Value &v, const Type &type, int at) const
    {
        const int n = parts_of(type);
        return {type, {v.part.begin() + at, v.part.begin() + at + n}};
    }
    // Something done with each vector of a value, or of two that are alike.
    template <class F> Value each(const Value &v, F &&what)
    {
        if (v.type.is_struct() || v.type.elements || v.type.is_object() || v.type.kind == Type::Void) fail("numbers are needed here");
        Value out{v.type, {}};
        for (const Val &p : v.part) out.part.push_back(what(p));
        const Type now = type_of(out.part[0].num, v.type.rows ? v.type.comps : out.part[0].n);
        return out.type = now, out.type.rows = v.type.rows, out;
    }
    template <class F> Value each(const Value &a, const Value &b, F &&what)
    {
        if (a.type.is_vector() && b.type.is_vector()) return value_of(what(a.part[0], b.part[0]));
        const Type &m = a.type.rows ? a.type : b.type;
        if (!m.rows || a.type.elements || b.type.elements || a.type.is_struct() || b.type.is_struct()) fail("numbers are needed here");
        Type ta = m, tb = m;
        if (a.type.rows && b.type.rows) ta.rows = tb.rows = std::min(a.type.rows, b.type.rows), ta.comps = tb.comps = std::min(a.type.comps, b.type.comps);
        ta.kind = a.type.kind, ta.is_unsigned = a.type.is_unsigned, tb.kind = b.type.kind, tb.is_unsigned = b.type.is_unsigned;
        const Value x = converted(a, ta), y = converted(b, tb);
        Value out{ta, {}};
        for (size_t i = 0; i < x.part.size(); ++i) out.part.push_back(what(x.part[i], y.part[i]));
        const Type now = type_of(out.part[0].num, ta.comps);
        return out.type = now, out.type.rows = ta.rows, out;
    }
    Value operated(const std::string &op, const Value &a, const Value &b) { return each(a, b, [&](const Val &x, const Val &y) { return binary(op, x, y); }); }
    Value transposed(const Value &m)
    {
        if (!m.type.rows || m.type.elements) fail("transpose needs a matrix");
        Type t = m.type;
        std::swap(t.rows, t.comps);
        Value out{t, {}};
        for (int c = 0; c < t.comps; ++c) {
            std::vector<Val> column;
            for (int r = 0; r < t.rows; ++r) column.push_back(component(m.part[(size_t)r], c));
            out.part.push_back(gathered(column, num_of(t)));
        }
        return out;
    }
    Value multiplied(const Value &a, const Value &b)
    {
        if (a.type.elements || b.type.elements || a.type.is_struct() || b.type.is_struct()) fail("mul needs numbers");
        if ((a.type.is_vector() && a.type.comps == 1) || (b.type.is_vector() && b.type.comps == 1)) return operated("*", a, b);
        if (a.type.is_vector() && b.type.is_vector()) return value_of(dot(a.part[0], b.part[0]));
        const auto with_column = [&](const Value &m, const Val &v, int n) { // the columns, each as often as the vector says
            Val sum = binary("*", m.part[0], component(v, 0));
            for (int i = 1; i < n; ++i) {
                const Val f = component(v, i);
                if (sum.num == Num::Float) sum = made(MAD, sum.n, Num::Float, {as(m.part[(size_t)i], Num::Float), as(f, Num::Float), sum});
                else sum = binary("+", sum, binary("*", m.part[(size_t)i], f));
            }
            return sum;
        };
        if (a.type.is_vector()) { // a row
            std::vector<Val> out;
            const int n = std::min(a.type.comps, b.type.rows);
            for (const Val &column : b.part) out.push_back(dot(first(a.part[0], n), first(column, n)));
            return value_of(gathered(out, out[0].num));
        }
        if (b.type.is_vector()) return value_of(with_column(a, b.part[0], std::min(a.type.comps, b.type.comps)));
        Type t = type_of(common_num(num_of(a.type), num_of(b.type)), b.type.comps);
        t.rows = a.type.rows;
        Value out{t, {}};
        for (const Val &column : b.part) out.part.push_back(with_column(a, column, std::min(a.type.comps, b.type.rows)));
        return out;
    }
};

}
}

#endif
