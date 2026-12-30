// What a function of a shader of models 4 and 5 does, for the small HLSL compiler: expressions, statements and the functions that it calls,
// which all end up in the one that the program names.
#ifndef CONVERT_HLSL_BODY10_H
#define CONVERT_HLSL_BODY10_H

#include "hlsl_library10.h"

namespace hlsl10 {
namespace {

// After a statement: it goes on, it left for good (with break or continue), or the function returned; Perhaps: only a register tells.
enum class Flow { Runs, Left, Returned, Perhaps };

struct Known { // about the text of a function
    std::set<std::string> written, picked; // names that something is written to, and those with [a number] that is worked out
    std::set<std::string> read, calls;     // names and functions in it
    int returns = 0;
};
struct Inside { bool loop = false; bool returned = false; const Stmt *of = nullptr; }; // a loop or switch
struct Frame {                                                                          // a function that is being compiled
    const Function *function = nullptr;
    const Known *known = nullptr;
    std::vector<std::map<std::string, Variable>> names = std::vector<std::map<std::string, Variable>>(1);
    std::vector<Inside> inside = {};
    Variable result = {}, gone = {};
    bool only_one = false; // its only return is the last thing that it does
};

struct Body : Library {
    std::map<std::string, Variable> statics;  // static of the whole text
    std::map<const Global *, int> object_of;  // which resource, or which groupshared variable
    std::map<const Global *, std::pair<int, int>> constant_of; // which block, and where in it
    std::map<const Function *, Known> known_of;
    std::map<std::string, const Global *> global_of;
    Frame *frame = nullptr;
    int deep = 0;

    // -- What the text of a function tells -----------------------------------------------------------------------

    // The functions that a call can mean: of ".name", those of that name of any struct.
    std::vector<const Function *> meant(const std::string &name) const
    {
        std::vector<const Function *> all;
        if (name[0] != '.') for (const Function &f : program->named(name)) all.push_back(&f);
        else for (const auto &[of, list] : program->functions) {
            const size_t at = of.find("::");
            if (at != std::string::npos && of.compare(at + 2, std::string::npos, name, 1, std::string::npos) == 0) for (const Function &f : list) all.push_back(&f);
        }
        return all;
    }
    static const std::string &root_of(const Expr *e)
    {
        static const std::string none;
        while (e->kind == Expr::Field || e->kind == Expr::Index) e = e->args[0].get();
        return e->kind == Expr::Ident ? e->text : none;
    }
    void look(const Expr *e, Known &k) const
    {
        if (!e) return;
        if (e->kind == Expr::Ident) k.read.insert(e->text);
        if (e->kind == Expr::Assign) k.written.insert(root_of(e->args[0].get()));
        if (e->kind == Expr::Index && e->args[1]->kind != Expr::Literal) k.picked.insert(root_of(e->args[0].get()));
        if (e->kind == Expr::Call && !e->text.empty()) {
            k.calls.insert(e->text);
            const auto own = meant(e->text);
            for (size_t i = 0; i < e->args.size(); ++i) {
                bool writes = own.empty() && (side_effects(e->text) || (i && (e->text == ".GetDimensions" || e->text.compare(0, 12, ".Interlocked") == 0)));
                for (const Function *f : own) writes |= i < f->params.size() && f->params[i].out;
                if (writes) k.written.insert(root_of(e->args[i].get()));
            }
        }
        for (const auto &arg : e->args) look(arg.get(), k);
    }
    void look(const Stmt *s, Known &k) const
    {
        if (!s) return;
        k.returns += s->kind == Stmt::Return;
        look(s->expr.get(), k), look(s->cond.get(), k), look(s->init.get(), k);
        for (const auto &part : s->list) look(part.get(), k);
        look(s->then_part.get(), k), look(s->else_part.get(), k);
    }
    const Known &about(const Function &f)
    {
        const auto found = known_of.find(&f);
        if (found != known_of.end()) return found->second;
        Known k;
        look(f.body.get(), k);
        for (const Param &p : f.params) look(p.init.get(), k);
        return known_of[&f] = k;
    }
    // Every name that a function and those that it calls mention.
    void reached(const Function &f, std::set<const Function *> &seen, Known &all)
    {
        if (!seen.insert(&f).second) return;
        const Known k = about(f);
        all.read.insert(k.read.begin(), k.read.end()), all.written.insert(k.written.begin(), k.written.end()), all.picked.insert(k.picked.begin(), k.picked.end());
        for (const std::string &name : k.calls) {
            all.calls.insert(name);
            for (const Function *other : meant(name)) reached(*other, seen, all);
        }
    }
    // Some functions look at the pixels beside this one, so these have to work them out too.
    bool has_gradients(const Known &k, int depth = 0)
    {
        static const std::set<std::string> all = {".Sample", ".SampleBias", ".SampleCmp", ".CalculateLevelOfDetail", ".CalculateLevelOfDetailUnclamped", "ddx", "ddy", "ddx_coarse", "ddx_fine", "ddy_coarse", "ddy_fine", "fwidth"};
        for (const std::string &name : k.calls) {
            const auto own = meant(name);
            if (own.empty() && all.count(name)) return true;
            if (depth < 32) for (const Function *f : own) if (has_gradients(about(*f), depth + 1)) return true;
        }
        return false;
    }
    bool needs_neighbours(std::initializer_list<const Stmt *> parts)
    {
        if (!is_pixel) return false;
        Known k;
        for (const Stmt *s : parts) look(s, k);
        return has_gradients(k);
    }
    bool changes_things(const Expr *e) const // so that what was read before it has to be kept
    {
        const bool reads = e->text.compare(0, 7, ".Sample") == 0 || e->text.compare(0, 7, ".Gather") == 0 || e->text.compare(0, 5, ".Load") == 0;
        if (e->kind == Expr::Assign || (e->kind == Expr::Call && !reads && (!program->named(e->text).empty() || side_effects(e->text) || e->text[0] == '.'))) return true;
        for (const auto &arg : e->args) if (changes_things(arg.get())) return true;
        return false;
    }
    static bool has_array(const Program &program, const Type &t)
    {
        if (t.elements) return true;
        if (t.is_struct()) for (const Field &f : program.structs.at(t.name).fields) if (has_array(program, f.type)) return true;
        return false;
    }

    // -- Names -------------------------------------------------------------------------------------------------

    Variable *variable(const std::string &name)
    {
        for (size_t i = names->size(); i--;) { const auto found = (*names)[i].find(name); if (found != (*names)[i].end()) return &found->second; }
        const auto found = statics.find(name);
        return found == statics.end() ? nullptr : &found->second;
    }
    const Global *global(const std::string &name) const { const auto found = global_of.find(name); return found == global_of.end() ? nullptr : found->second; }
    // A new variable, or only its value when nothing is ever written to it.
    Variable with_value(const Type &type, const Value &value, bool written, bool picked)
    {
        const Value own = converted(value, type);
        const bool array = picked && !type.is_object() && has_array(*program, type);
        if (!written && !array) { Variable v; v.by_value = true, v.value = kept(own); return v; }
        const Variable v = fresh(type, array);
        return store(v.place, own, v.depth), v;
    }
    bool locate(const Expr *e, Place &p, int &depth) override
    {
        if (e->line) line = e->line;
        if (e->kind == Expr::Ident) {
            if (const Variable *v = variable(e->text)) {
                if (v->by_value) return false;
                return p = v->place, depth = v->depth, true;
            }
            const Global *g = global(e->text);
            if (!g) fail("the name " + e->text + " is unknown");
            if (g->type.is_object()) return false;
            p = Place(), p.type = g->type, depth = 0;
            if (g->of_group) return p.file = GROUP, p.a = object_of.at(g), p.layout = Layout::Tight, p.at = whole_number(0), p.element = g->type, true;
            const auto [block, at] = constant_of.at(g);
            if (blocks[(size_t)block].array) p.type.elements = blocks[(size_t)block].count, p.whole = true;
            return p.file = CONSTANT, p.a = block, p.layout = Layout::Constants, p.offset = at, true;
        }
        if (e->kind == Expr::Field) return locate(e->args[0].get(), p, depth) && (to_field(p, e->text), true);
        if (e->kind != Expr::Index) return false;
        if (is_object(e->args[0].get())) {
            const Value object = eval(e->args[0].get());
            if (object.type.elements || object.type.kind == Type::Sampler) return false;
            return p = element_of(object, vector(eval(e->args[1].get()))), depth = 0, true;
        }
        if (!locate(e->args[0].get(), p, depth)) return false;
        const Val index = vector(eval(e->args[1].get()));
        if (p.whole) return to_block(p, index), true;
        if (p.file == GROUP && p.type.elements && p.offset == 0 && p.rel < 0 && p.type.elements == p.element.elements) { // an element of the whole array
            if (index.known() && index.bits[0] >= (uint32_t)p.type.elements) fail("an index of " + std::to_string((int)index.bits[0]) + " in an array of " + std::to_string(p.type.elements));
            return p.type = p.element = p.type.element(), p.at = kept(as(component(index, 0), num_of_index(index))), true;
        }
        if (p.file == TEMP && p.type.elements && !index.known()) fail("an array that is part of a value cannot be picked from with a number yet");
        return to_element(p, index), true;
    }
    bool is_object(const Expr *e)
    {
        const bool one_of = e->kind == Expr::Index;
        if (one_of) e = e->args[0].get();
        if (e->kind != Expr::Ident) return false;
        const Variable *v = variable(e->text);
        const Global *g = v ? nullptr : global(e->text);
        if (v ? !v->by_value : !g) return false;
        const Type &t = v ? v->value.type : g->type;
        return t.is_object() && (!one_of || t.elements);
    }

    // -- Expressions -------------------------------------------------------------------------------------------

    Value literal(const Expr *e)
    {
        if (e->text == "true" || e->text == "false") return value_of(truth_of(e->text == "true"));
        if (!e->is_int) return value_of(number(e->number));
        const unsigned long long whole = std::strtoull(e->text.c_str(), nullptr, 0);
        if (whole > 0xffffffffull) fail(e->text + " does not fit into 32 bits");
        const bool is_unsigned = e->text.find_first_of("uU") != std::string::npos || whole > 0x7fffffff;
        return value_of(literal_bits((uint32_t)whole, is_unsigned ? Num::Uint : Num::Int));
    }
    Value object_value(const Global &g)
    {
        const int which = object_of.at(&g);
        const Resource &r = resources[(size_t)which];
        Val one;
        one.file = r.file, one.a = which, one.n = 4;
        return {g.type, {one}};
    }
    Value eval(const Expr *e) override
    {
        if (e->line) line = e->line;
        switch (e->kind) {
        case Expr::Literal: return literal(e);
        case Expr::Ident: {
            const Variable *v = variable(e->text);
            if (v && v->by_value) return v->value;
            if (const Global *g = v ? nullptr : global(e->text)) if (g->type.is_object()) return object_value(*g);
            Place p;
            int depth = 0;
            return locate(e, p, depth), load(p);
        }
        case Expr::Field: case Expr::Index: return part(e);
        case Expr::Call: return call(e);
        case Expr::Cast: return cast(eval(e->args[0].get()), e->type);
        case Expr::Unary: {
            const Value v = eval(e->args[0].get());
            if (e->text == "-") return each(v, [&](const Val &x) { return negative(x); });
            if (e->text == "!") return each(v, [&](const Val &x) { return opposite(x); });
            if (e->text == "~") return each(v, [&](const Val &x) {
                if (x.num == Num::Float) fail("~ needs a whole number");
                const Num num = x.num == Num::Bool ? Num::Int : x.num;
                return made(NOT, x.n, num, {as(x, num)});
            });
            return v;
        }
        case Expr::Binary: {
            Value a = eval(e->args[0].get());
            if (changes_things(e->args[1].get())) a = kept(a);
            return operated(e->text, a, eval(e->args[1].get()));
        }
        case Expr::Ternary: return choice(e);
        case Expr::InitList: fail("a list in { } stands only behind the = of a new variable");
        case Expr::Assign: return assigned(e);
        }
        fail("an expression of an unknown kind");
    }
    // Both are worked out, and each number is one of them ("Conditional operator").
    Value choice(const Expr *e)
    {
        Value yes = eval(e->args[0].get());
        if (changes_things(e->args[1].get()) || changes_things(e->args[2].get())) yes = kept(yes);
        Value a = eval(e->args[1].get());
        if (changes_things(e->args[2].get())) a = kept(a);
        const Value b = eval(e->args[2].get());
        const bool one = yes.type.is_vector() && yes.type.comps == 1;
        if (!one && !yes.type.is_vector()) {
            const Value both = each(a, b, [&](const Val &x, const Val &y) { return selected(truth_of(true), x, y); });
            Value out = both;
            const Value x = converted(a, both.type), y = converted(b, both.type), cond = converted(yes, bool_like(both.type));
            for (size_t i = 0; i < out.part.size(); ++i) out.part[i] = selected(cond.part[i], x.part[i], y.part[i]);
            return out;
        }
        const Val cond = truth(yes.part[0]);
        if (a.type.is_object() || b.type.is_object()) fail("a texture cannot be picked with ?:");
        if (a.type.is_struct() || a.type.elements) {
            const Value y = converted(b, a.type);
            Value out = a;
            if (!one) fail("one condition is needed here");
            for (size_t i = 0; i < out.part.size(); ++i) out.part[i] = selected(cond, a.part[i], y.part[i]);
            return out;
        }
        if (!one && a.type.is_vector() && b.type.is_vector()) {
            const Val x = a.part[0], y = b.part[0];
            const int n = std::min({cond.n, x.n == 1 ? 4 : x.n, y.n == 1 ? 4 : y.n});
            return value_of(selected(first(cond, n), first(x, n), first(y, n)));
        }
        return each(a, b, [&](const Val &x, const Val &y) { return selected(cond, x, y); });
    }
    static Type bool_like(Type t) { t.kind = Type::Bool, t.is_unsigned = false; return t; }
    Value cast(const Value &v, const Type &type)
    {
        if (v.type.is_object() || type.is_object() || same_type(v.type, type) || (v.type.is_vector() && v.type.comps == 1)) return converted(v, type);
        const bool alike = !type.is_struct() && !v.type.is_struct() && !type.elements && !v.type.elements && !type.rows == !v.type.rows;
        if (alike) return converted(v, type);
        std::vector<Val> numbers = numbers_of(v); // the first ones of a larger one
        size_t count = 0;
        leaves(type, 0, Layout::Registers, [&](const Type &t, const std::vector<int> &) { count += (size_t)t.comps; });
        if (numbers.size() > count) numbers.resize(count);
        return from_numbers(type, numbers);
    }
    // A part of something that lies nowhere, or of a variable.
    Value part(const Expr *e)
    {
        Place p;
        int depth = 0;
        if (locate(e, p, depth)) return load(p);
        const Value whole = eval(e->args[0].get());
        const Type &t = whole.type;
        if (e->kind == Expr::Field) {
            if (t.is_struct() && !t.elements) {
                int at = 0;
                for (const Field &f : program->structs.at(t.name).fields) {
                    if (f.name == e->text) return parts(whole, f.type, at);
                    at += parts_of(f.type);
                }
                fail("no field " + e->text);
            }
            if (t.elements || t.is_object() || t.kind == Type::Void) fail("no field " + e->text);
            std::vector<Val> some;
            for (int i : letters(t, e->text)) some.push_back(t.rows ? component(whole.part[(size_t)(i / t.rows)], i % t.rows) : component(whole.part[0], i));
            return value_of(gathered(some, whole.part[0].num));
        }
        const Val index = vector(eval(e->args[1].get()));
        const int count = t.elements ? t.elements : t.is_struct() ? 0 : t.rows ? t.rows : t.comps;
        if (index.known()) {
            const Val which = as(index, Num::Int);
            const int i = (int)which.bits[0];
            if (i < 0 || i >= count) fail("an index of " + std::to_string(i) + " in an array of " + std::to_string(count));
            if (t.is_object()) { Value one{t.element(), whole.part}; return one.part[0].b += i, one; }
            if (t.elements) return parts(whole, t.element(), i * parts_of(t.element()));
            if (!t.rows) return value_of(component(whole.part[0], i));
            std::vector<Val> row;
            for (const Val &column : whole.part) row.push_back(component(column, i));
            return value_of(gathered(row, row[0].num));
        }
        if (t.is_object()) {
            if (!count) fail("this has no elements");
            if (!five_one) fail("a texture that a number picks while the shader runs is of model 5.1");
            if (index.n != 1) fail("an index must be one number");
            Value one{t.element(), whole.part};
            return one.part[0].rel = plain(as(index, index.num == Num::Uint ? Num::Uint : Num::Int)), one.part[0].uneven = index.uneven, one;
        }
        const Variable v = fresh(t, t.elements != 0);
        p = v.place, store(p, whole, v.depth), to_element(p, index);
        return load(p);
    }
    Value listed(const Expr *list, const Type &type)
    {
        std::vector<Val> numbers;
        const auto take = [&](const Expr *e, auto &&self) -> void {
            if (e->kind == Expr::InitList) { for (const auto &arg : e->args) self(arg.get(), self); return; }
            for (const Val &v : numbers_of(kept(eval(e)))) numbers.push_back(v);
        };
        take(list, take);
        return from_numbers(type, numbers);
    }
    Value value_for(const Expr *e, const Type &type) { return e->kind == Expr::InitList ? listed(e, type) : converted(eval(e), type); }
    Value assigned(const Expr *e)
    {
        Place p;
        int depth = 0;
        if (!locate(e->args[0].get(), p, depth)) fail("this cannot be written to");
        if (e->text == "=") {
            const Value v = value_for(e->args[1].get(), p.type);
            return store(p, v, depth), v;
        }
        const bool behind = e->text == "++" || e->text == "--"; // its value is that of before
        const Value old = behind || changes_things(e->args[1].get()) ? kept(load(p)) : load(p);
        const Value now = converted(operated(behind ? e->text.substr(1) : e->text.substr(0, e->text.size() - 1), old, eval(e->args[1].get())), p.type);
        return store(p, now, depth), behind ? old : now;
    }

    // -- Functions ---------------------------------------------------------------------------------------------

    Value call(const Expr *e)
    {
        const int at_line = line;
        bool changing = false;
        for (const auto &arg : e->args) changing |= changes_things(arg.get());
        std::vector<Value> args;
        for (const auto &arg : e->args) args.push_back(changing ? kept(eval(arg.get())) : eval(arg.get()));
        line = at_line;
        if (e->text.empty()) { // float3(1, 2, 3)
            if (args.size() == 1) return cast(args[0], e->type);
            std::vector<Val> numbers;
            for (const Value &v : args) for (const Val &x : numbers_of(v)) numbers.push_back(x);
            return from_numbers(e->type, numbers);
        }
        if (e->text[0] == '.' && args[0].type.is_struct() && !args[0].type.elements) {
            const auto &all = program->named(args[0].type.name + "::" + e->text.substr(1));
            if (all.empty()) fail("no function " + e->text.substr(1));
            return inlined(best(all, args, e->text.substr(1)), e, args);
        }
        if (e->text[0] == '.') return method(e->text, e, args);
        const auto &own = program->named(e->text);
        if (!own.empty()) return inlined(best(own, args, e->text), e, args);
        Value out;
        if (!function(e->text, e, args, out)) fail("the function " + e->text + " is unknown");
        return out;
    }
    // How far a value is from what is asked for, and -1 when it does not go.
    static int cost_of(const Type &from, const Type &to)
    {
        if (same_type(from, to)) return num_of(from) == num_of(to) || from.is_object() ? 0 : num_of(from) != Num::Float && num_of(to) != Num::Float ? 1 : 2;
        if (from.is_object() || to.is_object() || from.kind == Type::Void) return -1;
        const int kind = num_of(from) == num_of(to) ? 0 : 1;
        if (from.is_vector() && from.comps == 1) return 10 + kind; // one number for all
        if (from.is_struct() || to.is_struct() || from.elements || to.elements) return -1;
        if (!from.rows != !to.rows) return from.comps * std::max(from.rows, 1) == to.comps * std::max(to.rows, 1) ? 60 : -1;
        return from.comps >= to.comps && from.rows >= to.rows ? 20 + kind + 2 * (from.comps - to.comps + from.rows - to.rows) : -1; // the one that loses least
    }
    const Function &best(const std::vector<Function> &all, const std::vector<Value> &args, const std::string &name) const
    {
        const Function *found = nullptr;
        int least = 0;
        for (const Function &f : all) {
            size_t needed = 0;
            for (const Param &p : f.params) needed += !p.init;
            int sum = args.size() >= needed && args.size() <= f.params.size() ? 0 : -1;
            for (size_t i = 0; sum >= 0 && i < args.size(); ++i) { const int one = cost_of(args[i].type, f.params[i].type); sum = one < 0 ? -1 : sum + one; }
            if (sum >= 0 && (!found || sum < least)) found = &f, least = sum;
        }
        if (!found) fail("no function " + name + " takes these " + std::to_string(args.size()) + " arguments");
        return *found;
    }
    Value inlined(const Function &f, const Expr *e, const std::vector<Value> &args)
    {
        if (++deep > 48) fail("the function " + f.name + " calls itself");
        const int at_line = line;
        const Known &k = about(f);
        struct Back { std::string name; Place to; int depth; };
        std::vector<Back> back;
        Frame mine;
        mine.function = &f, mine.known = &k;
        for (size_t i = 0; i < f.params.size(); ++i) {
            const Param &p = f.params[i];
            const bool written = p.out || k.written.count(p.name), picked = k.picked.count(p.name) != 0;
            if (p.name == "this") { // the one that it is called for, where it lies
                Variable self;
                if (!locate(e->args[0].get(), self.place, self.depth)) self = with_value(p.type, args[0], written && k.written.count(p.name), picked);
                mine.names[0][p.name] = self;
                continue;
            }
            if (p.out) {
                Back b{p.name, {}, 0};
                if (i >= args.size() || !locate(e->args[i].get(), b.to, b.depth)) fail("the argument " + p.name + " is written to, so it must be a variable");
                back.push_back(b);
            }
            if (!p.in) { mine.names[0][p.name] = fresh(p.type, picked && has_array(*program, p.type)); continue; }
            mine.names[0][p.name] = with_value(p.type, i < args.size() ? args[i] : value_for(p.init.get(), p.type), written, picked);
        }
        const Value out = run(mine);
        auto *const outer = names;
        names = &mine.names;
        std::vector<Value> given;
        for (const Back &b : back) given.push_back(load(mine.names[0][b.name].place));
        names = outer;
        for (size_t i = 0; i < back.size(); ++i) store(back[i].to, given[i], back[i].depth);
        return --deep, line = at_line, out;
    }
    Value run(Frame &mine) // what it returns
    {
        const Function &f = *mine.function;
        Frame *const outer = frame;
        auto *const outer_names = names;
        frame = &mine, names = &mine.names;
        const auto &list = f.body->list;
        mine.only_one = mine.known->returns == 1 && !list.empty() && list.back()->kind == Stmt::Return;
        if (!mine.only_one && mine.known->returns) {
            if (f.ret.kind != Type::Void) mine.result = fresh(f.ret);
            mine.gone = fresh(type_of(Num::Bool, 1));
            put(MOV, {to(mine.gone.place.a, 1)}, {truth_of(false)});
        }
        const Flow flow = block(list, 0);
        if (f.ret.kind != Type::Void && flow != Flow::Returned && !mine.known->returns) fail("the function " + f.name + " returns nothing");
        const Value out = f.ret.kind == Type::Void ? nothing() : mine.only_one ? mine.result.value : load(mine.result.place);
        frame = outer, names = outer_names;
        return out;
    }

    // -- Statements --------------------------------------------------------------------------------------------

    static Flow joined(Flow a, Flow b)
    {
        if (a == b) return a;
        return a == Flow::Left || b == Flow::Left ? Flow::Runs : Flow::Perhaps;
    }
    // While both ways of an if are worked out: a condition more, for all that is written.
    void enter(const Val &yes) { flat.push_back(kept(flat.empty() || flat.back().known() ? truth(yes) : made(AND, 1, Num::Bool, {flat.back(), truth(yes)}))); }
    // A part that does get a branch, although it is in one that has none.
    template <class F> void truly(F &&what)
    {
        if (flat.empty() || flat.back().known()) return what();
        put(IF, {}, {flat.back()}, IF_TRUE).scalars = 1;
        flat.push_back(truth_of(true)), what(), flat.pop_back();
        put(ENDIF, {}, {});
    }
    Flow block(const std::vector<std::shared_ptr<Stmt>> &list, size_t from)
    {
        for (size_t i = from; i < list.size(); ++i) {
            const Flow flow = statement(list[i].get());
            if (flow == Flow::Left || flow == Flow::Returned) return flow;
            if (flow == Flow::Runs) continue;
            if (i + 1 == list.size()) return flow;
            Known rest;
            for (size_t k = i + 1; k < list.size(); ++k) look(list[k].get(), rest);
            const Val still = opposite(load(frame->gone.place).part[0]);
            Flow after = Flow::Runs;
            if (is_pixel && has_gradients(rest)) enter(still), after = block(list, i + 1), flat.pop_back();
            else if (flat.empty() || flat.back().known()) put(IF, {}, {still}, IF_TRUE).scalars = 1, after = block(list, i + 1), put(ENDIF, {}, {});
            else enter(still), truly([&] { after = block(list, i + 1); }), flat.pop_back();
            return after == Flow::Returned ? Flow::Returned : Flow::Perhaps;
        }
        return Flow::Runs;
    }
    Flow scoped(const Stmt *s)
    {
        if (!s) return Flow::Runs;
        names->emplace_back();
        const Flow flow = statement(s);
        return names->pop_back(), flow;
    }
    Flow statement(const Stmt *s)
    {
        if (s->line) line = s->line;
        switch (s->kind) {
        case Stmt::Block: {
            if (s->name == "names") return block(s->list, 0);
            names->emplace_back();
            const Flow flow = block(s->list, 0);
            return names->pop_back(), flow;
        }
        case Stmt::Var: return declared(s), Flow::Runs;
        case Stmt::ExprStmt: return s->expr ? (void)eval(s->expr.get()) : void(), Flow::Runs;
        case Stmt::Return: return returned(s);
        case Stmt::If: return branched(s);
        case Stmt::For: case Stmt::While: case Stmt::DoWhile: { Flow flow = Flow::Runs; truly([&] { flow = looped(s); }); return flow; }
        case Stmt::Switch: { Flow flow = Flow::Runs; truly([&] { flow = switched(s); }); return flow; }
        case Stmt::Break: case Stmt::Continue: return left(s->kind == Stmt::Continue);
        case Stmt::Discard: return discard(truth_of(true)), Flow::Runs;
        case Stmt::Case: fail("case stands only in a switch");
        case Stmt::Assign: break;
        }
        fail("a statement of an unknown kind");
    }
    void declared(const Stmt *s)
    {
        Type type = s->type;
        if (type.elements < 0) {
            if (!s->expr || s->expr->kind != Expr::InitList) fail(s->name + " has no size");
            type.elements = (int)s->expr->args.size();
        }
        const bool picked = frame->known->picked.count(s->name) != 0;
        if (type.is_object() && !s->expr) fail("a texture or sampler inside a function needs a value");
        names->back()[s->name] = s->expr ? with_value(type, value_for(s->expr.get(), type), frame->known->written.count(s->name) != 0, picked) : fresh(type, picked && has_array(*program, type));
    }
    Flow returned(const Stmt *s)
    {
        const Function &f = *frame->function;
        if (!s->expr != (f.ret.kind == Type::Void)) fail("the function " + f.name + (s->expr ? " returns no value" : " returns a value"));
        if (frame->only_one) {
            if (s->expr) frame->result.value = kept(converted(eval(s->expr.get()), f.ret));
            return Flow::Returned;
        }
        if (s->expr) store(frame->result.place, eval(s->expr.get()), frame->result.depth);
        store(frame->gone.place, value_of(truth_of(true)), frame->gone.depth);
        if (frame->inside.empty()) return Flow::Returned;
        for (Inside &i : frame->inside) i.returned = true;
        return leave(BREAK, BREAKC), Flow::Left;
    }
    // Out of a loop or switch: under the conditions of the ifs without a branch that are around it.
    void leave(int op, int when)
    {
        if (flat.empty() || flat.back().known()) put(op, {}, {});
        else put(when, {}, {flat.back()}, IF_TRUE).scalars = 1;
    }
    Flow left(bool again)
    {
        const Inside *of = nullptr;
        for (const Inside &i : frame->inside) if (i.loop || !again) of = &i;
        if (!of) fail(again ? "continue stands only in a loop" : "break stands only in a loop or switch");
        if (!again) return leave(BREAK, BREAKC), Flow::Left;
        const bool sure = flat.empty() || flat.back().known();
        if (!sure) put(IF, {}, {flat.back()}, IF_TRUE).scalars = 1, flat.push_back(truth_of(true));
        const std::vector<Inside> around = frame->inside;
        next_turn(of->of);
        frame->inside = around;
        put(CONTINUE, {}, {});
        if (!sure) flat.pop_back(), put(ENDIF, {}, {});
        return Flow::Left;
    }
    void next_turn(const Stmt *loop) // what is done before the next one
    {
        if (loop->kind == Stmt::For) (void)statement(loop->list[1].get());
        if (loop->kind == Stmt::DoWhile) goes_on(loop->cond.get());
    }
    void goes_on(const Expr *cond)
    {
        if (!cond) return;
        const Val yes = condition(cond);
        if (yes.known()) { if (!yes.bits[0]) put(BREAK, {}, {}); return; }
        put(BREAKC, {}, {yes}).scalars = 1; // when it is 0
    }
    Val condition(const Expr *e)
    {
        const Val v = vector(eval(e));
        if (v.n != 1) fail("a condition must be one number");
        return truth(v);
    }
    // Behind a loop or switch: a return in it goes on to the end of the function.
    Flow behind()
    {
        const bool returned_inside = frame->inside.back().returned;
        frame->inside.pop_back();
        if (!returned_inside) return Flow::Runs;
        if (frame->inside.empty()) return Flow::Perhaps;
        put(BREAKC, {}, {load(frame->gone.place).part[0]}, IF_TRUE).scalars = 1;
        return Flow::Runs;
    }
    Flow looped(const Stmt *s)
    {
        names->emplace_back();
        if (s->kind == Stmt::For) (void)statement(s->list[0].get());
        put(LOOP, {}, {});
        frame->inside.push_back({true, false, s});
        if (s->kind != Stmt::DoWhile) goes_on(s->cond.get());
        const Flow flow = scoped(s->then_part.get());
        if (flow == Flow::Runs) next_turn(s);
        put(ENDLOOP, {}, {});
        const std::map<std::string, Variable> counters = names->back();
        names->pop_back();
        for (const auto &[name, v] : counters) if (!variable(name) && !global(name)) names->back()[name] = v; // the counter of a for loop is there behind it too
        return behind();
    }
    Flow switched(const Stmt *s)
    {
        const Val v = vector(eval(s->cond.get()));
        const Num num = v.num == Num::Uint ? Num::Uint : Num::Int;
        put(SWITCH, {}, {kept(as(component(v, 0), num))}).scalars = 1;
        frame->inside.push_back({false, false, s});
        names->emplace_back();
        const auto &list = s->then_part->list;
        for (size_t i = 0; i < list.size();) {
            if (list[i]->kind != Stmt::Case) fail("a switch begins with case or default");
            for (; i < list.size() && list[i]->kind == Stmt::Case; ++i) {
                line = list[i]->line;
                if (!list[i]->expr) { put(DEFAULT, {}, {}); continue; }
                const Val which = as(vector(eval(list[i]->expr.get())), num);
                if (!which.known()) fail("the number behind case must be known");
                put(CASE, {}, {which}).scalars = 1;
            }
            Flow flow = Flow::Runs;
            bool any = false;
            for (; i < list.size() && list[i]->kind != Stmt::Case; ++i) if (flow != Flow::Left) flow = statement(list[i].get()), any = true;
            if (flow == Flow::Left) continue;
            if (any && i < list.size()) fail("a case that goes on into the next one is not allowed in HLSL");
            put(BREAK, {}, {});
        }
        names->pop_back();
        put(ENDSWITCH, {}, {});
        return behind();
    }
    Flow branched(const Stmt *s)
    {
        const Val yes = condition(s->cond.get());
        if (yes.known()) return scoped((yes.bits[0] ? s->then_part : s->else_part).get());
        if (needs_neighbours({s->then_part.get(), s->else_part.get()})) {
            const Val sure = kept(yes);
            enter(sure);
            const Flow a = scoped(s->then_part.get());
            flat.pop_back();
            if (!s->else_part) return joined(a, Flow::Runs);
            enter(opposite(sure));
            const Flow b = scoped(s->else_part.get());
            return flat.pop_back(), joined(a, b);
        }
        Flow a = Flow::Runs, b = Flow::Runs;
        truly([&] {
            put(IF, {}, {yes}, IF_TRUE).scalars = 1;
            a = scoped(s->then_part.get());
            if (s->else_part) put(ELSE, {}, {}), b = scoped(s->else_part.get());
            put(ENDIF, {}, {});
        });
        return joined(a, b);
    }
};

}
}

#endif
