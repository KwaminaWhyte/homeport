// Code generation for the small HLSL compiler: Direct3D 9 shader bytecode for vs_3_0, vs_2_0, ps_3_0 and ps_2_0.
#include "hlsl_compile.h"
#include "hlsl_functions.h"
#include "hlsl_words.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace hlsl {
namespace {

int semantic_usage(const std::string &s)
{
    if (s == "POSITION") return 0;
    if (s == "BLENDWEIGHT") return 1;
    if (s == "BLENDINDICES") return 2;
    if (s == "NORMAL") return 3;
    if (s == "PSIZE") return 4;
    if (s == "TEXCOORD") return 5;
    if (s == "TANGENT") return 6;
    if (s == "BINORMAL") return 7;
    if (s == "TESSFACTOR") return 8;
    if (s == "POSITIONT") return 9;
    if (s == "COLOR") return 10;
    if (s == "FOG") return 11;
    if (s == "DEPTH") return 12;
    if (s == "SAMPLE") return 13;
    throw std::runtime_error("shader: unknown semantic " + s);
}
// How the end of a statement is reached: always, on some ways only, or never because all ways jump.
enum class Flow { Runs, Some, Never };
Flow both(Flow a, Flow b) { return a == b ? a : Flow::Some; }

const std::string *root_name(const Expr *e) // of a place: a in a.b[2].x
{
    while (e && (e->kind == Expr::Field || e->kind == Expr::Index)) e = e->args[0].get();
    return e && e->kind == Expr::Ident ? &e->text : nullptr;
}
bool gives_back(const Program &program, const std::string &function, size_t argument)
{
    for (const Function &f : program.named(function)) if (argument < f.params.size() && f.params[argument].out) return true;
    if (function == "sincos") return argument > 0;
    if (function == "modf") return argument == 1;
    return false;
}
// Calls what for each statement and expression in s.
template <class S, class E> void walk(const Expr *e, S &&statement, E &&expression)
{
    if (!e) return;
    expression(*e);
    for (const auto &a : e->args) walk(a.get(), statement, expression);
}
template <class S, class E> void walk(const Stmt *s, S &&statement, E &&expression)
{
    if (!s) return;
    statement(*s);
    walk(s->expr.get(), statement, expression), walk(s->init.get(), statement, expression), walk(s->cond.get(), statement, expression);
    for (const auto &one : s->list) walk(one.get(), statement, expression);
    walk(s->then_part.get(), statement, expression), walk(s->else_part.get(), statement, expression);
}
std::set<std::string> written_names(const Program &program, const Stmt *body)
{
    std::set<std::string> names;
    const auto add = [&](const Expr *e) { if (const std::string *name = root_name(e)) names.insert(*name); };
    walk(body, [&](const Stmt &s) { if (s.kind == Stmt::Assign) add(s.expr.get()); },
        [&](const Expr &e) { for (size_t i = 0; e.kind == Expr::Call && i < e.args.size(); ++i) if (gives_back(program, e.text, i)) add(e.args[i].get()); });
    return names;
}

struct Loop {
    bool unrolled = false;
    bool skipped = false, broken = false, returned = false; // what was seen in it: continue, break, return
    bool left() const { return broken || returned; }
};
// The function that is being compiled: each call is put in where it stands.
struct Call {
    Type type;
    std::vector<std::map<std::string, Value>> scopes;
    const std::set<std::string> *written = nullptr;
    Value value;          // what it returns
    bool stored = false;  // in registers of its own, because there is more than one return
    int away = -1;        // a register: 0, or CONTINUE, BREAK or RETURN once the rest is to be left out
    int depth = 0;        // of conditions and loops
    std::vector<Loop> loops;
};
enum { CONTINUE = 1, BREAK = 2, RETURN = 3, MOST_TURNS = 255, MOST_UNROLLED = 512 };

struct Compiler : Functions {
    std::map<std::string, Value> globals;
    std::map<const Function *, std::set<std::string>> written;
    bool globals_change = false;
    std::map<const Expr *, int> chosen; // the element that an index stands for, while each is written in turn
    Call *call = nullptr;
    int calls = 0;
    long work = 0, unrolled = 1;

    void step() { if (++work > 1000000) throw std::runtime_error("shader: too much to compile"); }
    const std::set<std::string> &written_in(const Function &f)
    {
        const auto found = written.find(&f);
        return found != written.end() ? found->second : written[&f] = written_names(*program, f.body.get());
    }

    // -- Places and values ------------------------------------------------------------------------------------

    Value lookup(const std::string &name)
    {
        for (size_t i = call ? call->scopes.size() : 0; i--;) {
            const auto found = call->scopes[i].find(name);
            if (found != call->scopes[i].end()) return found->second;
        }
        const auto found = globals.find(name);
        if (found == globals.end()) throw std::runtime_error("shader: unknown variable " + name);
        return found->second;
    }
    Value kept(const Value &v) // as it is now, whatever happens to the variable that it is in
    {
        if (v.type.is_object()) return v;
        Value own{v.type, {}};
        for (const Val &p : v.part) own.part.push_back(p.known || (p.fixed && p.from < 0 && p.reg_type != 4 && p.reg_type != 5 && p.reg_type != 6 && p.reg_type != 8) ? p : result(OP_MOV, p.type.comps, {make_src(p, p.type.comps)}, p.type.kind));
        return own;
    }
    bool changes(const Expr *e) const // something that was read before it
    {
        bool any = false;
        walk(e, [](const Stmt &) {}, [&](const Expr &x) {
            if (x.kind != Expr::Call) return;
            any |= globals_change && !program->named(x.text).empty();
            for (size_t i = 0; i < x.args.size(); ++i) any |= gives_back(*program, x.text, i);
        });
        return any;
    }
    std::vector<Value> all(const std::vector<std::shared_ptr<Expr>> &args)
    {
        std::vector<Value> out;
        for (const auto &a : args) {
            if (!out.empty() && changes(a.get())) for (Value &v : out) v = kept(v);
            out.push_back(eval(a.get()));
        }
        return out;
    }
    Value part_of(const Value &v, const Type &type, int at) const
    {
        const int n = type.is_object() ? 1 : program->registers(type);
        return {type, {v.part.begin() + at, v.part.begin() + at + n}};
    }
    Value field(const Value &base, const std::string &name)
    {
        if (base.type.elements || base.type.is_object()) throw std::runtime_error("shader: no field " + name);
        if (base.type.is_struct()) {
            int at = 0;
            for (const Field &f : program->structs.at(base.type.name).fields) {
                if (f.name == name) return part_of(base, f.type, at);
                at += program->registers(f.type);
            }
            throw std::runtime_error("shader: no field " + name);
        }
        Value out{base.type, {}};
        std::vector<Val> numbers;
        if (base.type.rows) { // _m00_m01 or _11_12
            for (size_t i = 0; i < name.size(); i += name.compare(i, 2, "_m") ? 3 : 4) {
                const size_t digits = i + (name.compare(i, 2, "_m") ? 1 : 2);
                const int first = digits == i + 1 ? '1' : '0';
                if (name[i] != '_' || digits + 2 > name.size()) throw std::runtime_error("shader: no field " + name);
                const int r = name[digits] - first, c = name[digits + 1] - first;
                if (r < 0 || r >= base.type.rows || c < 0 || c >= base.type.comps) throw std::runtime_error("shader: no field " + name);
                numbers.push_back(component(base.part[(size_t)c], r));
            }
        } else {
            const std::vector<Val> own = numbers_of(base);
            for (char c : name) {
                const int i = swiz_index(c);
                if (i >= (int)own.size()) throw std::runtime_error("shader: ." + name + " is outside the vector");
                numbers.push_back(own[(size_t)i]);
            }
        }
        if (numbers.empty() || numbers.size() > 4) throw std::runtime_error("shader: bad swizzle ." + name);
        out.type.rows = 0, out.type.comps = (int)numbers.size(), out.part = numbers;
        return out.part.size() == 1 ? out : compact(out);
    }
    // In one part when the numbers are in one register already, or known.
    static Value compact(const Value &v)
    {
        Val one = v.part[0];
        one.type.comps = v.type.comps;
        for (size_t i = 0; i < v.part.size(); ++i) {
            const Val &x = v.part[i];
            if (x.known != one.known || (!x.known && (x.fixed != one.fixed || x.reg_type != one.reg_type || x.reg_index != one.reg_index || x.vreg != one.vreg || x.from != one.from || x.mod != one.mod))) return v;
            one.number[i] = x.number[0], one.swiz[i] = x.swiz[0];
        }
        return {v.type, {one}};
    }
    static int elements_of(const Type &t) { return t.elements ? t.elements : t.rows ? t.rows : t.is_vector() ? t.comps : 0; }
    Value element(const Value &base, int i)
    {
        const Type &t = base.type;
        if (i < 0 || i >= elements_of(t)) throw std::runtime_error("shader: an index is outside of its array");
        if (t.elements) {
            const Type one = t.element();
            return part_of(base, one, i * (one.is_object() ? 1 : program->registers(one)));
        }
        Value out{t, {}};
        out.type.rows = 0;
        if (!t.rows) return out.type.comps = 1, out.part = {numbers_of(base)[(size_t)i]}, out;
        for (const Val &column : base.part) out.part.push_back(component(column, i));
        return compact(out);
    }
    Value indexed(const Expr *e)
    {
        const Value base = eval(e->args[0].get());
        const auto choice = chosen.find(e);
        if (choice != chosen.end()) return element(base, choice->second);
        const Val at = whole(vector(eval(e->args[1].get())));
        if (at.type.comps != 1) throw std::runtime_error("shader: an index must be one number");
        const int count = elements_of(base.type);
        if (at.known) return element(base, (int)at.number[0]);
        if (!count || base.type.is_object() || base.type.kind == Type::Sampler) throw std::runtime_error("shader: this cannot be indexed while the shader runs");
        bool constants_only = (vs2 || vs3) && base.type.elements;
        for (const Val &p : base.part) constants_only = constants_only && !p.known && p.fixed && p.reg_type == 2 && p.from < 0;
        if (constants_only) {
            Value out = element(base, 0);
            const Val from = result(OP_MOV, 1, {make_src(times(at, literal((float)out.part.size())), 1)});
            for (Val &p : out.part) p.from = from.vreg;
            return out;
        }
        Value out = element(base, 0);
        for (int i = 1; i < count; ++i) {
            const Val here = compared("==", at, literal((float)i));
            out = chosen_value(here, element(base, i), out);
        }
        return out;
    }
    Value chosen_value(const Val &yes, const Value &a, const Value &b)
    {
        if (a.type.is_vector()) return value_of(selected(yes, vector(a), vector(b)));
        Value out{a.type, {}};
        for (size_t i = 0; i < a.part.size(); ++i) out.part.push_back(selected(yes, a.part[i], b.part[i]));
        return out;
    }
    Value eval(const Expr *e)
    {
        if (!e) throw std::runtime_error("shader: missing expression");
        step();
        switch (e->kind) {
        case Expr::Literal: return value_of(known({e->number}, e->is_int ? Type::Int : e->text == "true" || e->text == "false" ? Type::Bool : Type::Float));
        case Expr::Ident: return lookup(e->text);
        case Expr::Field: return field(eval(e->args[0].get()), e->text);
        case Expr::Index: return indexed(e);
        case Expr::Call: return called(e);
        case Expr::Cast: {
            const Value v = eval(e->args[0].get());
            if (v.type.is_object() || (v.type.is_vector() && v.type.comps == 1)) return converted(v, e->type);
            const bool other = v.type.elements != e->type.elements || v.type.name != e->type.name || !v.type.rows != !e->type.rows;
            return other ? from_numbers(e->type, numbers_of(v)) : converted(v, e->type);
        }
        case Expr::Unary: {
            Value v = eval(e->args[0].get());
            if (v.type.is_struct() || v.type.elements || v.type.is_object()) throw std::runtime_error("shader: " + e->text + " needs numbers");
            if (e->text == "!") return value_of(compared("==", truth(vector(v)), literal(0)));
            if (e->text == "-") for (Val &p : v.part) p = negative(p);
            else if (e->text != "+") throw std::runtime_error("shader: unsupported unary operator " + e->text);
            if (v.type.kind == Type::Bool) v.type.kind = Type::Int;
            return v;
        }
        case Expr::Binary: {
            const std::vector<Value> v = all(e->args);
            return operated(e->text, v[0], v[1]);
        }
        case Expr::Ternary: {
            const Val yes = truth(vector(eval(e->args[0].get())));
            if (yes.known && yes.type.comps == 1) return eval(e->args[yes.number[0] ? 1 : 2].get());
            const Value a = eval(e->args[1].get()), b = eval(e->args[2].get());
            if (a.type.is_vector() && b.type.is_vector()) return value_of(selected(yes, vector(a), vector(b)));
            if (yes.type.comps != 1) throw std::runtime_error("shader: ? needs one number for this");
            return chosen_value(yes, a, converted(b, a.type));
        }
        case Expr::InitList: case Expr::Assign: break;
        }
        throw std::runtime_error("shader: a list of values outside a declaration");
    }
    Value operated(const std::string &op, const Value &a, const Value &b)
    {
        if (a.type.is_vector() && b.type.is_vector()) return value_of(binary(op, vector(a), vector(b)));
        const Value &matrix = a.type.rows ? a : b;
        if (!matrix.type.rows || matrix.type.elements || a.type.elements || b.type.elements) throw std::runtime_error("shader: " + op + " needs numbers");
        const Value x = converted(a, matrix.type), y = converted(b, matrix.type);
        Value out{matrix.type, {}};
        for (size_t i = 0; i < x.part.size(); ++i) out.part.push_back(binary(op, x.part[i], y.part[i]));
        out.type.kind = out.part[0].type.kind;
        return out;
    }
    void listed(const Expr *e, std::vector<Val> &numbers)
    {
        if (e->kind == Expr::InitList) {
            for (const auto &a : e->args) listed(a.get(), numbers);
            return;
        }
        for (const Val &v : numbers_of(eval(e))) numbers.push_back(v);
        if (numbers.size() > 16384) throw std::runtime_error("shader: too many values");
    }
    Value first_of(const Expr *e, const Type &type) // the value that a declaration gives
    {
        if (e->kind != Expr::InitList) return converted(eval(e), type);
        std::vector<Val> numbers;
        listed(e, numbers);
        return from_numbers(type, numbers);
    }
    // Writes to a place. An index that is only known while the shader runs is each of its numbers in turn.
    void write(const Expr *place, const Value &value)
    {
        for (const Expr *e = place; e->kind == Expr::Field || e->kind == Expr::Index; e = e->args[0].get()) {
            if (e->kind != Expr::Index || chosen.count(e)) continue;
            const Val at = whole(vector(eval(e->args[1].get())));
            if (at.known) continue;
            const Val now = result(OP_MOV, 1, {make_src(at, 1)});
            const int count = elements_of(eval(e->args[0].get()).type);
            for (int i = 0; i < count; ++i) {
                chosen[e] = i;
                const Value old = eval(place);
                write(place, chosen_value(compared("==", now, literal((float)i)), converted(value, old.type), old));
            }
            chosen.erase(e);
            return;
        }
        if (!root_name(place)) throw std::runtime_error("shader: expression is not assignable");
        give(eval(place), value);
    }
    void give(const Value &to, const Value &value)
    {
        if (to.type.is_object() || to.type.kind == Type::Void) throw std::runtime_error("shader: value cannot be assigned");
        if (!to.type.elements && !to.type.is_struct()) return assign(to, value);
        const Value from = converted(value, to.type);
        for (size_t i = 0; i < to.part.size(); ++i) assign(value_of(to.part[i]), value_of(from.part[i]));
    }

    // -- Calls ------------------------------------------------------------------------------------------------

    Value called(const Expr *e)
    {
        const std::string &name = e->text;
        if (name.empty()) { // float4(a, b)
            const std::vector<Value> args = all(e->args);
            if (args.size() == 1 && (args[0].type.comps == 1 || args[0].type.rows) && !args[0].type.elements) return converted(args[0], e->type);
            std::vector<Val> numbers;
            for (const Value &v : args) for (const Val &x : numbers_of(v)) numbers.push_back(x);
            return from_numbers(e->type, numbers);
        }
        if (!program->named(name).empty()) return inlined(program->named(name), e);
        int size = 0, shape = 0;
        std::string way;
        if (texture_call(name, size, shape, way)) return value_of(texture_value(name, all(e->args)));
        const auto need = [&](size_t n) { if (e->args.size() != n) throw std::runtime_error("shader: wrong number of arguments to " + name); };
        if (name == "sincos") {
            need(3);
            const Val x = as_float(vector(eval(e->args[0].get()))), sine = wave(x, true), cosine = wave(x, false);
            write(e->args[1].get(), value_of(sine)), write(e->args[2].get(), value_of(cosine));
            return {struct_type(""), {}};
        }
        if (name == "modf") {
            need(2);
            const Val x = as_float(vector(kept(eval(e->args[0].get())))), n = as_float(whole(x));
            write(e->args[1].get(), value_of(n));
            return value_of(sub(x, n));
        }
        if (name != "mul" && name != "transpose" && name != "determinant" && name != "clip" && !arguments_of(name)) throw std::runtime_error("shader: unknown function " + name);
        const std::vector<Value> args = all(e->args);
        if (name == "mul") return need(2), multiplied(args[0], args[1]);
        if (name == "transpose") return need(1), transposed(args[0]);
        if (name == "determinant") return need(1), value_of(determinant(args[0]));
        if (name == "clip") return need(1), clip(vector(args[0])), Value{struct_type(""), {}};
        std::vector<Val> values;
        for (const Value &v : args) values.push_back(vector(v));
        return value_of(function(name, values));
    }
    void begin(Call &c, const Function &f)
    {
        c.type = f.ret, c.written = &written_in(f);
        c.scopes.emplace_back();
        c.away = new_vreg();
        set_away(c, 0);
        int returns = 0;
        walk(f.body.get(), [&](const Stmt &s) { returns += s.kind == Stmt::Return; }, [](const Expr &) {});
        const auto &list = f.body->list;
        c.stored = f.ret.kind != Type::Void && returns && (returns > 1 || list.empty() || list.back()->kind != Stmt::Return);
        if (c.stored) c.value = fresh(f.ret);
    }
    void set_away(const Call &c, int why)
    {
        Dst d; d.vreg = c.away, d.mask = 1;
        emit_op(OP_MOV, d, {make_src(literal((float)why), 1)});
    }
    // Of functions with one name the one whose parameters are nearest to what is handed over; of two as near the first.
    static const Function &nearest(const std::vector<Function> &all, const std::vector<Value> &args)
    {
        const Function *best = nullptr;
        int least = 0;
        for (const Function &f : all) {
            if (f.params.size() < args.size() || (f.params.size() > args.size() && !f.params[args.size()].init)) continue;
            int far_off = 0;
            for (size_t i = 0; i < args.size(); ++i) {
                const Type &has = args[i].type, &wants = f.params[i].type;
                const bool one = has.is_vector() && has.comps == 1, shape = has.elements == wants.elements && has.name == wants.name && !has.rows == !wants.rows && has.is_object() == wants.is_object();
                if (has == wants) continue;
                if (shape && has.rows == wants.rows && has.comps == wants.comps) far_off += 1; // a whole number for one with a point
                else if (one && !wants.is_object()) far_off += 10;
                else if (shape && has.rows >= wants.rows && has.comps >= wants.comps) far_off += 100 + has.rows - wants.rows + has.comps - wants.comps; // cut
                else far_off += 10000;
            }
            if (!best || far_off < least) best = &f, least = far_off;
        }
        if (!best) throw std::runtime_error("shader: wrong number of arguments to " + all[0].name);
        return *best;
    }
    Value inlined(const std::vector<Function> &all_of_name, const Expr *e)
    {
        if (++calls > 32) throw std::runtime_error("shader: function calls are too deep");
        std::vector<Value> args = all(e->args);
        const Function &f = nearest(all_of_name, args);
        for (size_t i = args.size(); i < f.params.size(); ++i) { // those that have a value of their own
            if (!f.params[i].init || f.params[i].out) throw std::runtime_error("shader: wrong number of arguments to " + f.name);
            Call *const here = call;
            call = nullptr;
            args.push_back(first_of(f.params[i].init.get(), f.params[i].type));
            call = here;
        }
        bool gives = false;
        for (const Param &p : f.params) gives |= p.out;
        Call mine;
        begin(mine, f);
        std::vector<Value> handed;
        for (size_t i = 0; i < args.size(); ++i) {
            const Param &p = f.params[i];
            Value v;
            if (p.in) v = converted(args[i], p.type);
            if (p.out || (!p.type.is_object() && (mine.written->count(p.name) || globals_change))) {
                const Value own = fresh(p.type);
                if (p.in) give(own, v);
                v = own;
            }
            mine.scopes[0][p.name] = v;
            handed.push_back(v);
        }
        Call *const outer = call;
        call = &mine;
        statement(f.body.get());
        call = outer;
        Value out = mine.value;
        if (f.ret.kind == Type::Void) out.type.kind = Type::Void;
        else if (out.part.empty()) throw std::runtime_error("shader: " + f.name + " returns nothing");
        else if (gives) out = kept(out);
        for (size_t i = 0; i < args.size(); ++i) if (f.params[i].out) write(e->args[i].get(), handed[i]);
        --calls;
        return out;
    }

    // -- Statements -------------------------------------------------------------------------------------------

    void open_if(const Val &yes)
    {
        emit_flow(OP_IFC, 1, {make_src(yes, 1), make_src(literal(0.5f), 1)}); // greater than
        ++call->depth;
    }
    void other_way() { emit_flow(OP_ELSE); }
    void close_if() { emit_flow(OP_ENDIF), --call->depth; }
    Val gone() { return compared(">", vreg_val(scalar_type(1), call->away), literal(0)); }
    Flow statement(const Stmt *s)
    {
        std::vector<const Stmt *> one = {s};
        return statements(one, 0);
    }
    // The statements from the given one on. What stands behind an if that has jumped away is done on the other way only.
    Flow statements(const std::vector<const Stmt *> &list, size_t at)
    {
        for (; at < list.size(); ++at) {
            const Stmt *s = list[at];
            if (!s) continue;
            step();
            Flow flow = Flow::Runs;
            if (s->kind == Stmt::If) {
                const Val yes = truth(vector(eval(s->cond.get())));
                if (yes.type.comps != 1) throw std::runtime_error("shader: if condition must be scalar");
                if (yes.known) flow = scoped(yes.number[0] ? s->then_part.get() : s->else_part.get());
                else {
                    open_if(yes);
                    const Flow a = scoped(s->then_part.get());
                    if (a == Flow::Never) {
                        other_way();
                        Flow b = scoped(s->else_part.get());
                        if (b != Flow::Never) b = rest(list, at + 1, b);
                        close_if();
                        return both(a, b);
                    }
                    Flow b = Flow::Runs;
                    if (s->else_part) other_way(), b = scoped(s->else_part.get());
                    close_if();
                    flow = both(a, b);
                }
            } else flow = simple(s);
            if (flow == Flow::Never) return flow;
            if (flow == Flow::Some) return both(flow, rest(list, at + 1, flow));
        }
        return Flow::Runs;
    }
    Flow rest(const std::vector<const Stmt *> &list, size_t at, Flow before)
    {
        if (before == Flow::Runs || at >= list.size()) return at >= list.size() ? before : statements(list, at);
        const Val stay = compared("<=", vreg_val(scalar_type(1), call->away), literal(0));
        open_if(stay);
        const Flow flow = statements(list, at);
        close_if();
        return flow == Flow::Never ? flow : Flow::Some;
    }
    Flow scoped(const Stmt *s)
    {
        if (!s) return Flow::Runs;
        call->scopes.emplace_back();
        const Flow flow = statement(s);
        call->scopes.pop_back();
        return flow;
    }
    Flow simple(const Stmt *s)
    {
        switch (s->kind) {
        case Stmt::Block: {
            std::vector<const Stmt *> list;
            for (const auto &one : s->list) list.push_back(one.get());
            if (s->name == "names") return statements(list, 0); // int a, b;
            call->scopes.emplace_back();
            const Flow flow = statements(list, 0);
            call->scopes.pop_back();
            return flow;
        }
        case Stmt::Var: declare(s); break;
        case Stmt::Assign: {
            if (s->op == "=") {
                const Type type = s->init->kind == Expr::InitList ? eval(s->expr.get()).type : Type();
                write(s->expr.get(), s->init->kind == Expr::InitList ? first_of(s->init.get(), type) : eval(s->init.get()));
                break;
            }
            const Value now = eval(s->expr.get());
            const Value before = changes(s->init.get()) ? kept(now) : now;
            write(s->expr.get(), operated(s->op.substr(0, 1), before, eval(s->init.get())));
            break;
        }
        case Stmt::ExprStmt: (void)eval(s->expr.get()); break;
        case Stmt::Discard: clip(literal(-1)); break;
        case Stmt::Return: return returned(s);
        case Stmt::While: case Stmt::DoWhile: return loop(s, nullptr, MOST_TURNS, false);
        case Stmt::For: return counted(s);
        case Stmt::Break: case Stmt::Continue: {
            if (call->loops.empty()) throw std::runtime_error("shader: break outside a loop");
            Loop &l = call->loops.back();
            set_away(*call, s->kind == Stmt::Break ? BREAK : CONTINUE);
            if (s->kind == Stmt::Continue) l.skipped = true;
            else {
                l.broken = true;
                if (!l.unrolled) emit_flow(OP_BREAK);
            }
            return Flow::Never;
        }
        case Stmt::If: return statement(s);
        case Stmt::Switch: case Stmt::Case: throw std::runtime_error("shader: switch is not supported in this model");
        }
        return Flow::Runs;
    }
    void declare(const Stmt *s)
    {
        if (s->type.is_object() || s->type.kind == Type::Void) throw std::runtime_error("shader: a variable of this type is not supported");
        Type type = s->type;
        if (type.elements < 0) {
            if (!s->expr || s->expr->kind != Expr::InitList) throw std::runtime_error("shader: " + s->name + " has no size");
            type.elements = (int)s->expr->args.size();
        }
        if (program->registers(type) > 256) throw std::runtime_error("shader: " + s->name + " is too large for a variable");
        Value value;
        if (s->expr) value = first_of(s->expr.get(), type);
        // One that keeps its first value needs no register of its own when that is known.
        bool all_known = s->expr && !call->written->count(s->name);
        for (const Val &p : value.part) all_known = all_known && p.known;
        if (!all_known) {
            const Value own = fresh(type);
            if (s->expr) give(own, value);
            value = own;
        }
        call->scopes.back()[s->name] = value;
    }
    Flow returned(const Stmt *s)
    {
        if ((call->type.kind == Type::Void) != !s->expr) throw std::runtime_error("shader: a return of another type");
        if (s->expr) {
            const Value v = converted(s->expr->kind == Expr::InitList ? first_of(s->expr.get(), call->type) : eval(s->expr.get()), call->type);
            if (call->stored) give(call->value, v);
            else call->value = v;
        }
        set_away(*call, RETURN);
        bool open = false;
        for (Loop &l : call->loops) l.returned = true, open = !l.unrolled;
        if (open) emit_flow(OP_BREAK);
        return Flow::Never;
    }

    // -- Loops ------------------------------------------------------------------------------------------------

    void reset(int most) // the reasons up to most end here
    {
        const Val away = vreg_val(scalar_type(1), call->away);
        assign(value_of(away), value_of(selected(compared("<=", away, literal((float)most)), literal(0), away)));
    }
    // One turn: the body, and what a continue does not leave out.
    Flow turn(const Stmt *s)
    {
        call->loops.back().skipped = false;
        Flow flow = scoped(s->then_part.get());
        if (call->loops.back().skipped) reset(CONTINUE), flow = Flow::Some;
        return flow;
    }
    void leave_if(const Val &yes)
    {
        if (yes.known && !yes.number[0]) return;
        if (yes.known) return emit_flow(OP_BREAK);
        open_if(yes), emit_flow(OP_BREAK), close_if();
    }
    Flow after(const Loop &l) // the end of a loop: a break is over, a return is not
    {
        if (l.broken && l.returned) reset(BREAK);
        else if (l.broken) set_away(*call, 0);
        return l.returned ? Flow::Some : Flow::Runs;
    }
    Flow loop(const Stmt *s, const Stmt *then, int turns, bool sure)
    {
        const int reg = (int)int_defs.size();
        if (reg > 15) throw std::runtime_error("shader: too many loops");
        int_defs.push_back({reg, turns});
        Src count; count.fixed = true, count.reg_type = 7, count.reg_index = reg;
        const auto finished = [&] {
            if (s->cond && !sure) leave_if(compared("==", truth(vector(eval(s->cond.get()))), literal(0)));
        };
        call->loops.push_back({});
        emit_flow(OP_REP, 0, {count});
        ++call->depth;
        if (s->kind != Stmt::DoWhile) finished();
        const Flow flow = turn(s);
        if (flow != Flow::Never) {
            if (call->loops.back().returned) leave_if(gone()); // from a loop in this one
            if (then) statement(then);
            if (s->kind == Stmt::DoWhile) finished();
        }
        emit_flow(OP_ENDREP);
        --call->depth;
        const Loop done = call->loops.back();
        call->loops.pop_back();
        return after(done);
    }
    // for (int i = 0; i < 8; ++i): how often, when that is known here, with the counter's value in each turn.
    bool turns_of(const Stmt *s, std::string &name, std::vector<Val> &values)
    {
        const Stmt *first = s->list[0].get(), *then = s->list[1].get();
        if (!s->cond || then->kind != Stmt::Assign || then->expr->kind != Expr::Ident) return false;
        name = then->expr->text;
        const Expr *start = first->kind == Stmt::Var && first->name == name ? first->expr.get()
            : first->kind == Stmt::Assign && first->op == "=" && first->expr->kind == Expr::Ident && first->expr->text == name ? first->init.get() : nullptr;
        if (!start || start->kind == Expr::InitList || written_names(*program, s->then_part.get()).count(name) || changes(s->cond.get()) || changes(start) || changes(then->init.get())) return false;
        const size_t code_before = code.size(), born_before = born.size();
        const int address_before = address;
        const Type type = first->kind == Stmt::Var ? first->type : lookup(name).type;
        bool good = type.is_vector() && type.comps == 1;
        if (good) {
            call->scopes.emplace_back();
            Val now = vector(converted(eval(start), type));
            while (good && now.known) {
                call->scopes.back()[name] = value_of(now);
                const Val on = truth(vector(eval(s->cond.get())));
                good = on.known && on.type.comps == 1 && values.size() <= 4096;
                if (!good || !on.number[0]) break;
                values.push_back(now);
                const Val by = vector(eval(then->init.get()));
                now = vector(converted(value_of(then->op == "=" ? by : arithmetic(then->op.substr(0, 1), now, by)), type));
            }
            good = good && now.known;
            values.push_back(now); // what it is afterwards
            call->scopes.pop_back();
        }
        code.resize(code_before), born.resize(born_before), address = address_before;
        return good;
    }
    Flow counted(const Stmt *s)
    {
        std::string name;
        std::vector<Val> values;
        call->scopes.emplace_back();
        Flow flow = Flow::Runs;
        const bool sure = turns_of(s, name, values);
        const long turns = (long)values.size() - 1;
        bool used = false;
        walk(s->then_part.get(), [](const Stmt &) {}, [&](const Expr &e) { used |= e.kind == Expr::Ident && e.text == name; });
        used |= ps2; // a pixel shader of model 2 has no loops: all turns are written out
        if (sure && (turns <= 1 || (used && turns * unrolled <= MOST_UNROLLED))) {
            unrolled *= std::max(turns, 1L);
            flow = in_turn(s, name, values);
            unrolled /= std::max(turns, 1L);
        } else {
            statement(s->list[0].get());
            if (sure && turns > MOST_TURNS) throw std::runtime_error("shader: a loop of " + std::to_string(turns) + " turns");
            flow = loop(s, s->list[1].get(), sure ? (int)turns : MOST_TURNS, sure);
        }
        call->scopes.pop_back();
        return flow;
    }
    // Each turn written out, with a counter that is known in it.
    Flow in_turn(const Stmt *s, const std::string &name, const std::vector<Val> &values)
    {
        const bool outside = s->list[0]->kind == Stmt::Assign;
        const Value variable = outside ? lookup(name) : Value{};
        Loop mine;
        mine.unrolled = true;
        call->loops.push_back(mine);
        int open = 0;
        for (size_t i = 0; i < values.size(); ++i) {
            if (outside) give(variable, value_of(values[i]));
            if (i + 1 == values.size()) break;
            call->scopes.emplace_back();
            call->scopes.back()[name] = value_of(values[i]);
            const bool skipped = turn(s) != Flow::Runs;
            call->scopes.pop_back();
            if (!skipped || !call->loops.back().left()) continue;
            open_if(compared("<=", vreg_val(scalar_type(1), call->away), literal(0))); // the turns after it are inside
            ++open;
        }
        while (open--) close_if();
        const Loop done = call->loops.back();
        call->loops.pop_back();
        return after(done);
    }

    // -- The entry point --------------------------------------------------------------------------------------

    int next_input = 0, next_output = 0;
    bool is_vs = false;
    void add_dcl(int reg_type, int reg_index, int usage, int usage_index, int texture_type)
    {
        Dcl d; d.reg_type = reg_type, d.reg_index = reg_index, d.usage = usage, d.usage_index = usage_index, d.texture_type = texture_type;
        dcls.push_back(d);
    }
    static Val at_register(const Type &type, int reg_type, int reg_index)
    {
        Val v; v.type = type, v.fixed = true, v.reg_type = reg_type, v.reg_index = reg_index;
        return v;
    }
    Val input(const Type &type, const std::string &semantic, int number)
    {
        if (!is_vs && (semantic == "VPOS" || semantic == "VFACE")) {
            const int index = semantic == "VFACE";
            for (const Dcl &d : dcls) if (d.reg_type == 17 && d.reg_index == index) return at_register(type, 17, index);
            return add_dcl(17, index, 0, 0, 0), at_register(type, 17, index);
        }
        int reg_type = 1, index = 0;
        if (ps2) place_ps2(semantic_usage(semantic), number, reg_type, index);
        else index = next_input++;
        if (next_input > (is_vs ? 16 : 10)) throw std::runtime_error("shader: too many input registers");
        add_dcl(reg_type, index, semantic_usage(semantic), number, 0);
        return at_register(type, reg_type, index);
    }
    Val output(const Type &type, const std::string &semantic, int number)
    {
        int reg_type = 0, index = 0;
        if (vs2) place_vs2(semantic_usage(semantic), number, reg_type, index);
        else if (vs3) {
            reg_type = 6, index = next_output++;
            if (next_output > 12) throw std::runtime_error("shader: too many output registers");
            add_dcl(6, index, semantic_usage(semantic), number, 0);
        } else if (semantic == "DEPTH") reg_type = 9;
        else {
            if (semantic != "COLOR" || number > 3) throw std::runtime_error("shader: pixel shader output must be COLOR");
            reg_type = 8, index = number;
        }
        return at_register(type, reg_type, index);
    }
    // A register for each part of a parameter or a result, by the semantics of its fields; an array and the columns of a matrix
    // count on from its own.
    template <class F> void by_meaning(const Type &type, const std::string &name, const std::string &semantic, int number, F &&place, Value &out)
    {
        if (type.is_struct()) {
            if (type.elements) throw std::runtime_error("shader: an array of structs cannot go in or out");
            for (const Field &f : program->structs.at(type.name).fields) by_meaning(f.type, f.name, f.semantic, f.semantic_index, place, out);
            return;
        }
        if (type.is_object()) throw std::runtime_error("shader: " + name + " cannot go in or out of a shader yet");
        if (semantic.empty()) throw std::runtime_error("shader: entry point parameter " + name + " has no semantic");
        std::vector<Type> types;
        types_of_parts(type, types);
        for (const Type &t : types) out.part.push_back(place(t, semantic, number++));
    }
    Value own_copy(const Value &v)
    {
        const Value own = fresh(v.type);
        return give(own, v), own;
    }
    void entry(const Function &f)
    {
        if (!f.body) throw std::runtime_error("shader: " + f.name + " has no body");
        const auto in = [&](const Type &t, const std::string &s, int n) { return input(t, s, n); };
        const auto out = [&](const Type &t, const std::string &s, int n) { return output(t, s, n); };
        Call mine;
        begin(mine, f);
        call = &mine;
        std::vector<std::pair<Value, Value>> outputs; // to the registers, from places that can be read again
        for (const Param &p : f.params) {
            if (p.uniform || p.type.is_object()) {
                const auto set = globals.find("$" + p.name); // it is none when nothing reads it
                if (set != globals.end()) mine.scopes[0][p.name] = mine.written->count(p.name) && !p.type.is_object() ? own_copy(set->second) : set->second;
                continue;
            }
            Value from{p.type, {}}, to{p.type, {}};
            if (p.in) by_meaning(p.type, p.name, p.semantic, p.semantic_index, in, from);
            if (p.out) by_meaning(p.type, p.name, p.semantic, p.semantic_index, out, to);
            if (p.out || mine.written->count(p.name)) {
                const Value own = fresh(p.type);
                if (p.in) give(own, from);
                from = own;
            }
            if (p.out) outputs.push_back({to, from});
            mine.scopes[0][p.name] = from;
        }
        Value to{f.ret, {}};
        const bool returns = f.ret.kind != Type::Void;
        if (returns) by_meaning(f.ret, f.name, f.semantic.empty() && !is_vs ? "COLOR" : f.semantic, f.semantic_index, out, to);
        statement(f.body.get());
        if (returns && mine.value.part.empty()) throw std::runtime_error("shader: " + f.name + " returns nothing");
        if (returns) give(to, mine.value);
        for (const auto &[place, value] : outputs) give(place, value);
        call = nullptr;
    }
    void add_globals()
    {
        std::set<std::string> changed;
        for (const auto &named : program->functions) {
            for (const Function &f : named.second) for (const std::string &name : written_in(f)) changed.insert(name);
        }
        for (const Global &g : program->globals) {
            Value v{g.type, {}};
            if (g.fixed) {
                if (!g.used) continue;
                v = g.init ? first_of(g.init.get(), g.type) : converted(value_of(literal(0)), g.type);
                if (changed.count(g.name)) {
                    const Value own = fresh(g.type);
                    give(own, v);
                    v = own, globals_change = true;
                }
                globals[g.name] = v;
                continue;
            }
            if (!g.reg_type) continue; // not used
            const bool sampler = g.type.kind == Type::Sampler;
            if (g.reg_type != (sampler ? 's' : 'c')) throw std::runtime_error(sampler ? "shader: sampler must use an s register" : "shader: constant must use a c register");
            std::vector<Type> types;
            types_of_parts(g.type, types);
            for (size_t i = 0; i < types.size(); ++i) {
                v.part.push_back(at_register(types[i], sampler ? 10 : 2, g.reg_index + (int)i));
                if (sampler) samplers.insert(g.reg_index + (int)i);
                else reserved_const.insert(g.reg_index + (int)i);
            }
            globals[g.name] = v;
        }
    }
    std::set<int> samplers;
};

bool compile_shader(const char *source, size_t size, const char *entry_name, const char *profile,
    std::vector<uint32_t> &code, std::string &error)
{
    try {
        Program program = parse_program(preprocess(std::string(source, size)));
        place_globals(program, entry_name);
        Compiler c;
        c.program = &program;
        uint32_t version = 0;
        int constants = 256;
        if (!std::strcmp(profile, "vs_2_0")) c.is_vs = c.vs2 = true, version = 0xFFFE0200u;
        else if (!std::strcmp(profile, "vs_3_0")) c.is_vs = c.vs3 = true, version = 0xFFFE0300u;
        else if (!std::strcmp(profile, "ps_3_0")) c.ps3 = true, constants = 224, version = 0xFFFF0300u;
        else if (!std::strcmp(profile, "ps_2_0")) c.ps2 = true, constants = 32, version = 0xFFFF0200u;
        else throw std::runtime_error(std::string("shader: unsupported profile ") + profile);
        c.next_const = constants - 1;
        const std::vector<Function> &entry = program.named(entry_name);
        if (entry.empty()) throw std::runtime_error(std::string("shader: no function ") + entry_name);
        c.add_globals();
        c.entry(entry[0]);
        for (int s : c.samplers) c.add_dcl(10, s, 0, 0, c.sampler_shape.count(s) ? c.sampler_shape[s] : 2);
        c.drop_unused();
        Words words{c};
        words.drop_unreadable();
        code = words.encode(version);
        return true;
    } catch (const std::exception &ex) {
        error = ex.what();
        return false;
    }
}

} // namespace

bool first_value(const Program &program, const Global &global, std::vector<float> &value)
{
    if (!global.init || global.type.is_object()) return false;
    try {
        Compiler c;
        c.program = &program;
        for (const Global &g : program.globals) {
            if (!g.fixed || !g.init || g.type.is_object()) continue;
            try {
                c.globals[g.name] = c.first_of(g.init.get(), g.type);
            } catch (const std::exception &) { // of no use here, and others may do without it
            }
        }
        const Value v = c.first_of(global.init.get(), global.type);
        for (const Val &p : v.part) {
            if (!p.known) return false;
            for (int i = 0; i < 4; ++i) value.push_back(i < p.type.comps ? p.number[i] : 0);
        }
        return true;
    } catch (const std::exception &) {
        return false;
    }
}

} // namespace hlsl

bool hlsl_compile(const char *source, size_t size, const char *entry, const char *profile,
    std::vector<uint32_t> &code, std::string &error)
{
    return hlsl::compile_shader(source, size, entry, profile, code, error);
}
