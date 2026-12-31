// Direct3D 9 effects as text: made into a compiled one (fx_2_0), which the kit reads like any other. The HLSL compiler's parser
// reads the parameters; what an effect alone has, the states of samplers and passes, notes and techniques, is read here.
#include "../../kit/src/d3dx/effect_text.h"
#include "effect_includes.h"
#include "effect_states.h"
#include "hlsl_compile.h"
#include "hlsl_constants.h"
#include "shader_assembler.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <iterator>
#include <stdexcept>

bool (*effect_includes)(std::string &, const std::string &, const D3DXMACRO *, ID3DXInclude *, const char *, std::string &) = nullptr;

namespace effect_text {
namespace {

using Tokens = std::vector<std::string>;
enum : uint32_t { NUMBER, VECTOR, MATRIX_ROWS, OBJECT = 4, STRUCT };
enum : uint32_t { NOTHING, BOOLS, INTS, FLOATS, TEXT, TEXTURE, SAMPLER = 10, PIXEL_SHADER = 15, VERTEX_SHADER };
enum : uint32_t { COMPILED, NAMED }; // what the file has for a setting that is no plain value
constexpr uint32_t NO_TECHNIQUE = 0xffffffff;

std::string lower(std::string s)
{
    for (char &c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
[[noreturn]] void fail(const std::string &what) { throw std::runtime_error("effect: " + what); }
uint32_t whole(float v) { return uint32_t(int64_t(v > -2147483648.0f ? v < 4294967040.0f ? v : 4294967040.0f : -2147483648.0f)); } // also of numbers that are too large
uint32_t word(float v)
{
    uint32_t bits;
    std::memcpy(&bits, &v, 4);
    return bits;
}

struct Words {
    std::vector<uint32_t> all;
    uint32_t put(uint32_t word) { return all.push_back(word), uint32_t(all.size() - 1) * 4; }
    uint32_t put(const std::vector<uint32_t> &words) { return all.insert(all.end(), words.begin(), words.end()), uint32_t(all.size() - words.size()) * 4; }
    uint32_t bytes(const void *from, size_t count) // with its length, and filled up to whole words
    {
        const uint32_t at = put(uint32_t(count));
        const size_t start = all.size();
        all.resize(start + (count + 3) / 4);
        if (count) std::memcpy(&all[start], from, count);
        return at;
    }
    uint32_t text(const std::string &s) { return s.empty() ? put(0) : bytes(s.c_str(), s.size() + 1); }
};
// What a shader is made from: a function with a profile and the values for its uniform parameters, or instructions. Without either: none.
struct Shader {
    bool vertex = false;
    std::string entry, profile;
    std::vector<std::string> values;
    long instructions = -1; // which of the texts
    bool none() const { return entry.empty() && instructions < 0; }
};
// What a setting is set to: a number, a parameter by its name, or a shader.
struct Setting {
    uint32_t operation = 0, index = 0, kind = INTS, bits = 0;
    std::string name;
    Shader shader;
    hlsl::Type type;            // of more than one number, and
    std::vector<float> numbers; // these: a register of four for each vector, or for each column of a matrix
    bool object() const { return kind != INTS && kind != FLOATS; }
};

// Reads the words of one part of the text. The names of the parameters are known already.
struct Reader {
    const Tokens &all;
    size_t at;
    const hlsl::Program &program;

    const std::string &peek(size_t ahead = 0) const
    {
        static const std::string none;
        return at + ahead < all.size() ? all[at + ahead] : none;
    }
    const std::string &next()
    {
        if (at >= all.size()) fail("the text ends too early");
        return all[at++];
    }
    bool accept(const char *token) { return peek() == token && ++at; }
    void expect(const char *token) { if (!accept(token)) fail(std::string("expected '") + token + "', found '" + peek() + "'"); }
    static bool is_name(const std::string &t) { return !t.empty() && (std::isalpha(static_cast<unsigned char>(t[0])) || t[0] == '_'); }
    std::string name()
    {
        const std::string &t = next();
        if (!is_name(t)) fail("expected a name, found '" + t + "'");
        return t;
    }
    bool parameter(const std::string &name) const
    {
        for (const hlsl::Global &g : program.globals) if (!g.fixed && g.name == name) return true;
        return false;
    }
    bool named(std::string &found) // <name>, (name), or the name alone
    {
        const size_t closed = peek() == "<" || peek() == "(";
        if (!parameter(peek(closed)) || (closed && peek(2) != (peek() == "<" ? ">" : ")"))) return false;
        return found = peek(closed), at += closed ? 3 : 1, true;
    }
    bool number(uint32_t &bits, bool real)
    {
        const size_t start = at;
        const bool minus = accept("-");
        const std::string t = lower(peek());
        const bool said = t == "true" || t == "false";
        if (!said && (t.empty() || !(std::isdigit(static_cast<unsigned char>(t[0])) || t[0] == '.'))) return at = start, false;
        ++at;
        if (!t.compare(0, 2, "0x") && !real) return bits = uint32_t(std::strtoull(t.c_str(), nullptr, 16)), bits = minus ? 0 - bits : bits, true;
        float value = said ? t == "true" : std::strtof(t.c_str(), nullptr);
        value = minus ? -value : value;
        return bits = real ? word(value) : whole(value), true;
    }
    Shader shader(bool vertex) // compile vs_3_0 main(), or NULL
    {
        Shader s;
        s.vertex = vertex;
        if (lower(peek()) == "null") return ++at, s;
        if (lower(peek()) == "asm") return ++at, s.instructions = std::strtol(next().c_str() + 1, nullptr, 10), s; // "3": see take_instructions
        if (lower(peek()) != "compile") fail("a shader is compiled, instructions or NULL, found '" + peek() + "'");
        ++at, s.profile = name(), s.entry = name();
        if ((lower(s.profile)[0] == 'v') != vertex) fail("a shader of the wrong kind: " + s.profile);
        expect("(");
        if (accept(")")) return s;
        s.values.emplace_back();
        for (int within = 0; within || peek() != ")"; ++at) {
            const std::string &t = peek();
            if (t.empty() || t == ";") fail("expected ')' behind the values for " + s.entry);
            within += (t == "(" || t == "[" || t == "{") - (t == ")" || t == "]" || t == "}");
            if (t == "," && !within) s.values.emplace_back();
            else s.values.back() += t + ' ';
        }
        for (const std::string &v : s.values) if (v.empty()) fail("a value for " + s.entry + " is missing");
        return ++at, s;
    }
    // The numbers up to the ';' as a value of this type: { 1, 2 }, float4(1, 2, 3, 4), which Microsoft's page writes as float4<1, 2, 3, 4>,
    // or what can be worked out here. A type of one number takes as many as there are in { }, or the type that the text names.
    void literal(Setting &to, std::string type, const std::string &given)
    {
        Tokens words;
        for (int within = 0; within || peek() != ";";) {
            const std::string &t = next();
            within += (t == "(" || t == "{" || t == "[") - (t == ")" || t == "}" || t == "]");
            if (within < 0 || (is_name(t) && parameter(t))) fail("the value of " + given + " can only be numbers or a parameter alone so far, found '" + t + "'");
            words.push_back(t);
        }
        if (words.empty()) fail("the value of " + given + " is missing");
        const bool single = type == "float" || type == "int" || type == "bool", list = words[0] == "{";
        const size_t begins = !list && is_name(words[0]) && words.size() > 2 && (words[1] == "(" || words[1] == "<") ? words[0].find_first_of("1234") : std::string::npos;
        if (begins != std::string::npos && words[1] == "<" && words.back() == ">") words[1] = "(", words.back() = ")";
        if (single && begins != std::string::npos && (words[0].substr(0, begins) == "float" || words[0].substr(0, begins) == "int" || words[0].substr(0, begins) == "bool")) type = words[0];
        std::string size;
        if (list) {
            size_t numbers = 1;
            int inside = 0;
            for (const std::string &t : words) inside += (t == "(") - (t == ")"), numbers += t == "," && !inside;
            const size_t each = single ? type == "bool" ? 1 : 4 : 0;
            if (each == 4) type += "4";
            if (each) size = std::to_string((numbers + each - 1) / each);
            const size_t cross = type.find('x'), first = type.find_first_of("1234");
            const size_t whole = each ? (numbers + each - 1) / each * each : first == std::string::npos ? 1 : size_t(type[first] - '0') * (cross == std::string::npos ? 1 : size_t(type[cross + 1] - '0'));
            if (numbers > 1024) fail("the value of " + given + " is too long");
            words.pop_back();
            for (; numbers < whole; ++numbers) words.insert(words.end(), {",", "0"});
            words.push_back("}");
        }
        Tokens text = {type, "value"};
        if (!size.empty()) text.insert(text.end(), {"[", size, "]"});
        text.push_back("="), text.insert(text.end(), words.begin(), words.end()), text.push_back(";");
        const hlsl::Program inside = hlsl::parse_program(text);
        if (inside.globals.size() != 1 || !hlsl::first_value(inside, inside.globals[0], to.numbers)) fail("the value of " + given + " has another size, or cannot be worked out");
        to.type = inside.globals[0].type;
    }
    Setting fixed(const Fixed &f, uint32_t index, const std::string &given)
    {
        Setting to;
        if (index > f.most) fail("the number behind " + given);
        if (f.operation == KIT_FX_LIGHT_TYPE) {
            const State types[] = {{f.name, LIGHTS, false}};
            return to = state(types, f.operation, given), to;
        }
        to.operation = f.operation, to.kind = f.operation == KIT_FX_SAMPLER ? uint32_t(TEXTURE) : uint32_t(FLOATS); // a type that holds nothing: the sampler is named
        if (f.operation == KIT_FX_SAMPLER && lower(peek()) == "null") return ++at, to.operation = SET_SAMPLER_TEXTURE, to.kind = TEXTURE, to;
        const size_t start = at;
        if (named(to.name)) {
            for (const hlsl::Global &g : program.globals)
                if (g.name == to.name && (f.operation == KIT_FX_SAMPLER ? g.type.kind != hlsl::Type::Sampler : g.type.is_struct() || g.type.is_object())) fail("the value of " + given + " cannot be " + to.name);
            if (peek() == ";") return to;
            at = start, to.name.clear();
        }
        if (f.operation == KIT_FX_SAMPLER) fail("a sampler is set to a parameter or NULL, found '" + peek() + "'");
        return literal(to, f.type, given), to;
    }
    static uint32_t colour(const std::vector<float> &c) // as a render state has it, from red, green, blue and alpha
    {
        uint32_t bits = 0;
        for (const size_t i : {3, 0, 1, 2}) bits = bits << 8 | uint32_t(std::min(std::max(i < c.size() ? c[i] : 1.0f, 0.0f), 1.0f) * 255 + 0.5f);
        return bits;
    }
    template <size_t N> Setting state(const State (&states)[N], uint32_t first, const std::string &given)
    {
        const std::string called = lower(given);
        for (const State &s : states) {
            if (called != s.name) continue;
            Setting to;
            to.operation = first + uint32_t(&s - states), to.kind = s.number ? FLOATS : INTS;
            const size_t start = at;
            const bool vector = peek(1) == "<" || peek(1) == "(";
            if (vector && !s.number && (peek() == "float4" || peek() == "float3")) {
                const bool alpha = peek() == "float4";
                literal(to, "float", given);
                if (!alpha) to.numbers.resize(3);
                return to.bits = colour(to.numbers), to.numbers.clear(), to;
            }
            bool whole_value = true;
            do { // RED | GREEN
                const bool bracket = peek() == "(" && !parameter(peek(1)) && ++at;
                const std::string value = lower(peek());
                const Choice *c = s.choices;
                uint32_t bits = 0;
                while (c->name && value != c->name) ++c;
                if (c->name) ++at, bits = c->value;
                else if (named(to.name)) {
                    if (peek() != ";") fail("the value of " + given + " can only be a parameter alone so far, found '" + peek() + "'");
                    return to;
                }
                else if (!number(bits, s.number)) fail("the value of " + given + " can only be a number, a name or a parameter so far, found '" + peek() + "'");
                to.bits |= bits;
                if (bracket && !accept(")")) { whole_value = false; break; }
            } while (accept("|"));
            if (whole_value && peek() == ";") return to;
            at = start, literal(to, s.number ? "float" : "int", given); // 1.0 / 3
            return to.bits = s.number ? word(to.numbers.at(0)) : whole(to.numbers.at(0)), to.numbers.clear(), to;
        }
        fail("the state " + given + " is not supported yet");
    }
    Setting texture()
    {
        Setting to;
        to.operation = SET_SAMPLER_TEXTURE, to.kind = TEXTURE;
        if (lower(peek()) == "null") ++at;
        else if (!named(to.name)) fail("a texture is set to a parameter or NULL, found '" + peek() + "'");
        return to;
    }
    Setting pass_state()
    {
        const std::string given = name(), called = lower(given);
        uint32_t index = 0;
        const bool indexed = accept("[");
        const Fixed *own = std::find_if(std::begin(FIXED), std::end(FIXED), [&](const Fixed &f) { return called == f.name; });
        if (indexed && (!number(index, false) || (own == std::end(FIXED) && index > 15) || !accept("]"))) fail("the number behind " + given);
        expect("=");
        Setting to;
        const auto has = [&](const auto &states) { return std::any_of(std::begin(states), std::end(states), [&](const State &s) { return called == s.name; }); };
        if (called == "vertexshader" || called == "pixelshader") {
            const bool vertex = called[0] == 'v';
            to.operation = vertex ? SET_VERTEX_SHADER : SET_PIXEL_SHADER, to.kind = vertex ? VERTEX_SHADER : PIXEL_SHADER;
            if (!named(to.name)) to.shader = shader(vertex);
        } else if (called == "texture") to = texture();
        else if (own != std::end(FIXED)) to = fixed(*own, index, given);
        else if (has(STAGE_STATES)) to = state(STAGE_STATES, SET_STAGE, given);
        else if (has(SAMPLER_STATES)) to = state(SAMPLER_STATES, SET_SAMPLER_TEXTURE + 1, given);
        else if (!indexed) to = state(STATES, 0, given);
        else fail("the state " + given + " with a number is not supported yet");
        to.index = index;
        expect(";");
        return to;
    }
    Setting sampler_state()
    {
        const std::string given = name();
        expect("=");
        const Setting to = lower(given) == "texture" ? texture() : state(SAMPLER_STATES, SET_SAMPLER_TEXTURE + 1, given);
        expect(";");
        return to;
    }
};

struct Maker {
    const Tokens &tokens;
    const std::vector<std::string> &instructions; // the texts of shaders written that way
    const hlsl::Program program;
    Words data, parameters, techniques;
    struct Large { std::vector<uint32_t> place; uint32_t kind; std::string name; Shader shader; }; // of a setting: technique, pass, element and which
    struct Small { uint32_t object; std::string text; Shader shader; };
    std::vector<Large> large;
    std::vector<Small> small;
    uint32_t objects = 1; // object 0 is none
    uint32_t nothing = data.put(0);

    Maker(const Tokens &all, const std::vector<std::string> &texts) : tokens(all), instructions(texts), program(hlsl::parse_program(all)) {}

    // -- Types and values ----------------------------------------------------------------------------------------------------
    static uint32_t object_kind(const std::string &type)
    {
        const std::string t = lower(type);
        const bool sampler = !t.compare(0, 7, "sampler");
        if (t == "string") return TEXT;
        if (t == "vertexshader" || t == "pixelshader") return t[0] == 'v' ? VERTEX_SHADER : PIXEL_SHADER;
        const std::string size = t.substr(7);
        return (sampler ? SAMPLER : TEXTURE) + (size == "1d" ? 1 : size == "2d" ? 2 : size == "3d" ? 3 : size == "cube" ? 4 : 0);
    }
    std::vector<uint32_t> described(const hlsl::Type &t, uint32_t object, const std::string &name, const std::string &semantic)
    {
        const uint32_t name_at = name.empty() ? nothing : data.text(name), semantic_at = semantic.empty() ? nothing : data.text(semantic), elements = uint32_t(t.elements);
        if (t.is_object()) return {object, OBJECT, name_at, semantic_at, elements};
        if (!t.is_struct()) return {t.kind == hlsl::Type::Bool ? BOOLS : t.kind == hlsl::Type::Int ? INTS : FLOATS, t.rows ? MATRIX_ROWS : t.comps > 1 ? VECTOR : NUMBER, name_at, semantic_at, elements,
            uint32_t(t.comps), uint32_t(t.rows ? t.rows : 1)};
        const std::vector<hlsl::Field> &fields = program.structs.at(t.name).fields;
        std::vector<uint32_t> words = {NOTHING, STRUCT, name_at, semantic_at, elements, uint32_t(fields.size())};
        for (const hlsl::Field &f : fields) {
            if (f.type.is_object()) fail("an object in a struct (" + f.name + ")");
            const std::vector<uint32_t> member = described(f.type, 0, f.name, f.semantic);
            words.insert(words.end(), member.begin(), member.end());
        }
        return words;
    }
    // Takes the numbers from registers of four, where a matrix lies by columns, into words, row by row.
    void placed(const hlsl::Type &t, const std::vector<float> &from, size_t &reg, std::vector<uint32_t> &words) const
    {
        for (int e = 0; e < std::max(t.elements, 1); ++e) {
            if (t.is_struct()) {
                for (const hlsl::Field &f : program.structs.at(t.name).fields) placed(f.type, from, reg, words);
                continue;
            }
            for (int row = 0; row < std::max(t.rows, 1); ++row) {
                for (int i = 0; i < t.comps; ++i) {
                    const size_t place = t.rows ? (reg + size_t(i)) * 4 + size_t(row) : reg * 4 + size_t(i);
                    const float v = place < from.size() ? from[place] : 0;
                    words.push_back(t.kind == hlsl::Type::Float ? word(v) : t.kind == hlsl::Type::Bool ? v != 0 : whole(v));
                }
            }
            reg += size_t(t.rows ? t.comps : 1);
        }
    }
    uint32_t plain_type(uint32_t kind)
    {
        return kind == INTS || kind == FLOATS ? data.put({kind, NUMBER, nothing, nothing, 0, 1, 1}) : data.put({kind, OBJECT, nothing, nothing, 0});
    }
    // The four words of a setting. One that has more than a value is remembered with its place.
    std::vector<uint32_t> set(const Setting &s, std::vector<uint32_t> place)
    {
        if (!s.name.empty()) large.push_back({std::move(place), NAMED, s.name, {}});
        else if (!s.shader.none()) large.push_back({std::move(place), COMPILED, {}, s.shader});
        if (!s.numbers.empty()) {
            std::vector<uint32_t> words;
            size_t reg = 0;
            placed(s.type, s.numbers, reg, words);
            const uint32_t type = data.put(described(s.type, 0, "", ""));
            return {s.operation, s.index, type, data.put(words)};
        }
        const uint32_t type = plain_type(s.kind);
        return {s.operation, s.index, type, data.put(s.object() ? objects++ : s.bits)};
    }
    // The states of a sampler, or of each one of an array.
    std::vector<uint32_t> samplers(const hlsl::Global &g, uint32_t parameter)
    {
        std::vector<uint32_t> words;
        Reader in{tokens, g.object_at, program};
        const bool list = g.type.elements && g.object_at && in.accept("{");
        for (uint32_t e = 0; e < uint32_t(std::max(g.type.elements, 1)); ++e) {
            const size_t count_at = words.size();
            words.push_back(0);
            if (!g.object_at || (list && in.peek() == "}")) continue;
            if (in.peek() != "{" && lower(in.name()) != "sampler_state") fail("the first value of the sampler " + g.name);
            in.expect("{");
            for (; !in.accept("}"); ++words[count_at]) {
                const std::vector<uint32_t> one = set(in.sampler_state(), {NO_TECHNIQUE, parameter, e, words[count_at]});
                words.insert(words.end(), one.begin(), one.end());
            }
            if (list && !in.accept(",") && in.peek() != "}") fail("the samplers of " + g.name);
        }
        return words;
    }
    std::vector<uint32_t> first_objects(const hlsl::Global &g, uint32_t kind, const Tokens &from, const hlsl::Program &names)
    {
        std::vector<uint32_t> words;
        for (int e = 0; e < std::max(g.type.elements, 1); ++e) words.push_back(objects++);
        if (!g.object_at) return words;
        Reader in{from, g.object_at, names};
        if (g.type.elements || (kind != TEXT && kind != VERTEX_SHADER && kind != PIXEL_SHADER)) fail("a first value for " + g.name + " is not supported yet");
        if (kind == TEXT) {
            const std::string &text = in.next();
            if (text[0] != '"') fail("the text of " + g.name);
            small.push_back({words[0], text.substr(1, text.size() - 2), {}});
        } else small.push_back({words[0], {}, in.shader(kind == VERTEX_SHADER)});
        if (in.peek() != ";") fail("expected ';', found '" + in.peek() + "'");
        return words;
    }
    // Where a value's type and numbers are; `own` when it is a parameter and not a note.
    std::vector<uint32_t> value(const hlsl::Global &g, const Tokens &from, const hlsl::Program &names, bool own, uint32_t parameter)
    {
        const uint32_t kind = g.type.is_object() ? object_kind(from[g.type_at]) : 0;
        std::vector<uint32_t> words;
        if (g.type.kind == hlsl::Type::Void) fail("a parameter without a type (" + g.name + ")");
        if (g.type.kind == hlsl::Type::Sampler) {
            if (!own) fail("a sampler as a note");
            words = samplers(g, parameter);
        } else if (g.type.is_object()) words = first_objects(g, kind, from, names);
        else {
            if (!own && g.type.is_struct()) fail("a struct as a note");
            names.registers(g.type); // not too many
            std::vector<float> first;
            size_t reg = 0;
            if (g.init && !hlsl::first_value(names, g, first)) fail("the first value of " + g.name + " has another size, or cannot be worked out");
            placed(g.type, first, reg, words);
        }
        const std::vector<uint32_t> type = described(g.type, kind, g.name, g.semantic);
        const uint32_t type_at = data.put(type);
        return {type_at, data.put(words)};
    }
    // The notes < ... > from this place on, as pairs of a type and a value.
    std::vector<uint32_t> notes(size_t at)
    {
        std::vector<uint32_t> words;
        if (!at) return words;
        size_t end = at + 1;
        for (int within = 1; end < tokens.size() && (within += (tokens[end] == "<") - (tokens[end] == ">")); ++end) {}
        const Tokens part(tokens.begin() + long(at) + 1, tokens.begin() + long(end));
        const hlsl::Program inside = hlsl::parse_program(part);
        for (const hlsl::Global &g : inside.globals) {
            const std::vector<uint32_t> one = value(g, part, inside, false, 0);
            words.insert(words.end(), one.begin(), one.end());
        }
        return words;
    }

    // -- Techniques ----------------------------------------------------------------------------------------------------------
    static size_t skip_notes(Reader &in) // where they are, or 0
    {
        const size_t at = in.at;
        if (in.peek() != "<") return 0;
        for (int within = 0; within || in.at == at;) within += in.peek() == "<", within -= in.peek() == ">", in.next();
        return at;
    }
    void technique(size_t from, uint32_t number)
    {
        Reader in{tokens, from + 1, program};
        const auto head = [&] { // a name and the notes; gives the place for how many follow
            techniques.put(data.text(in.peek() == "{" || in.peek() == "<" ? "" : in.name()));
            const std::vector<uint32_t> words = notes(skip_notes(in));
            techniques.put(uint32_t(words.size() / 2));
            const size_t count_at = techniques.all.size();
            techniques.put(0), techniques.put(words), in.expect("{");
            return count_at;
        };
        const size_t passes_at = head();
        for (uint32_t pass = 0; !in.accept("}"); ++pass) {
            if (lower(in.name()) != "pass") fail("a technique has passes alone");
            const size_t states_at = head();
            for (uint32_t i = 0; !in.accept("}"); ++i) techniques.put(set(in.pass_state(), {number, pass, 0, i})), techniques.all[states_at] = i + 1;
            techniques.all[passes_at] = pass + 1;
        }
    }

    // -- Shaders -------------------------------------------------------------------------------------------------------------
    std::string source;
    // Another function without the uniform parameters, which calls the shader's with the values for them.
    Shader with_values(const Shader &s)
    {
        size_t at = 1, end = 0;
        std::vector<Tokens> parts;
        for (int within = 0; at + 1 < tokens.size() && !end; ++at) { // the one that has a body
            within += (tokens[at] == "{") - (tokens[at] == "}");
            if (within || tokens[at] != s.entry || tokens[at + 1] != "(") continue;
            parts.assign(1, {});
            size_t i = at + 2;
            for (int inside = 0; i < tokens.size() && (inside || tokens[i] != ")"); ++i) {
                inside += (tokens[i] == "(" || tokens[i] == "[" || tokens[i] == "{") - (tokens[i] == ")" || tokens[i] == "]" || tokens[i] == "}");
                if (tokens[i] == "," && !inside) parts.emplace_back();
                else parts.back().push_back(tokens[i]);
            }
            for (end = i + 1; end < tokens.size() && tokens[end] != "{" && tokens[end] != ";"; ++end) {}
            if (end < tokens.size() && tokens[end] == "{") break;
            end = 0;
        }
        if (parts.size() == 1 && (parts[0].empty() || parts[0] == Tokens{"void"})) parts.clear();
        const std::vector<hlsl::Function> &found = program.named(s.entry);
        if (!end || found.empty() || found[0].params.size() != parts.size()) fail("the function " + s.entry + " that gets values");
        Shader to = s;
        to.values.clear(), to.entry = "with_values_" + std::to_string(++wrapped) + "_" + s.entry;
        std::string kept, handed;
        size_t used = 0;
        for (size_t i = 0; i < parts.size(); ++i) {
            const hlsl::Param &p = found[0].params[i];
            std::string value = p.name;
            if (!p.uniform && !p.type.is_object()) {
                kept += kept.empty() ? "" : ", ";
                for (const std::string &t : parts[i]) kept += t + ' ';
            } else if (used < s.values.size()) value = "(" + s.values[used++] + ")";
            else if (p.init) {
                value = "(";
                for (size_t from = size_t(std::find(parts[i].begin(), parts[i].end(), "=") - parts[i].begin()) + 1; from < parts[i].size(); ++from) value += parts[i][from] + ' ';
                value += ")";
            } else fail("too few values for " + s.entry);
            handed += (i ? ", " : "") + value;
        }
        if (used < s.values.size()) fail("too many values for " + s.entry);
        const bool gives = found[0].ret.kind != hlsl::Type::Void;
        size_t behind = at + 2;
        for (int inside = 1; inside; ++behind) inside += (tokens[behind] == "(") - (tokens[behind] == ")");
        source += tokens[at - 1] + ' ' + to.entry + " (" + kept + ") ";
        for (; behind < end; ++behind) source += tokens[behind] + ' ';
        source += std::string("{ ") + (gives ? "return " : "") + s.entry + " (" + handed + ") ; } ";
        return to;
    }
    unsigned wrapped = 0;
    void compiled(Words &to, const Shader &s)
    {
        if (s.none()) { to.put(0); return; }
        std::vector<uint32_t> code;
        std::string error;
        if (s.instructions >= 0) {
            if (size_t(s.instructions) >= instructions.size()) fail("a shader's instructions");
            if (!shader_assemble(instructions[size_t(s.instructions)], code, error)) fail("asm " + error);
            if (code.empty() || (code[0] >> 16 == 0xfffe) != s.vertex) fail("instructions for the wrong kind of shader");
            to.bytes(code.data(), code.size() * 4);
            return;
        }
        if (!s.values.empty()) return compiled(to, with_values(s));
        if (!hlsl_compile(source.data(), source.size(), s.entry.c_str(), s.profile.c_str(), code, error)) throw std::runtime_error(s.entry + ": " + error);
        bool known = false;
        std::vector<BYTE> table = build_constant_table(source, s.entry.c_str(), s.profile.c_str(), 0, known);
        if (!known || code.empty()) fail("no table of constants for " + s.entry);
        put_constant_table(code, table);
        to.bytes(code.data(), code.size() * 4);
    }

    std::vector<uint32_t> run()
    {
        uint32_t count = 0;
        for (const hlsl::Global &g : program.globals) {
            if (g.fixed) continue;
            const std::vector<uint32_t> places = value(g, tokens, program, true, count++), words = notes(g.notes_at);
            parameters.put(places), parameters.put(g.shared), parameters.put(uint32_t(words.size() / 2)), parameters.put(words);
        }
        for (size_t i = 0; i < program.techniques.size(); ++i) technique(program.techniques[i], uint32_t(i));
        for (const std::string &t : tokens) source += t, source += ' ';
        Words contents;
        for (const Small &s : small) {
            contents.put(s.object);
            if (s.shader.none()) contents.text(s.text);
            else compiled(contents, s.shader);
        }
        for (const Large &l : large) {
            contents.put(l.place), contents.put(l.kind);
            if (l.kind == NAMED) contents.text(l.name);
            else compiled(contents, l.shader);
        }
        std::vector<uint32_t> file = {0xfeff0901, uint32_t(data.all.size()) * 4};
        const auto add = [&](const std::vector<uint32_t> &from) { file.insert(file.end(), from.begin(), from.end()); };
        add(data.all), add({count, uint32_t(program.techniques.size()), 0, objects});
        add(parameters.all), add(techniques.all), add({uint32_t(small.size()), uint32_t(large.size())}), add(contents.all);
        return file;
    }
};

// Shaders written as instructions, asm { ... }, have one of them in each line. The words that the rest is made from know no lines,
// so each end of a line there gets a mark, and the comments behind ; go. Macros work in them as everywhere.
const char MARK[] = "kit_line_ends_here";
std::string marked(const std::string &source)
{
    std::string out;
    bool in_word = false;
    for (size_t i = 0; i < source.size();) {
        const size_t start = i;
        const char c = source[i];
        const bool pair = c == '/' && i + 1 < source.size();
        if (c == '"') {
            for (++i; i < source.size() && source[i] != '"' && source[i] != '\n'; ++i) i += source[i] == '\\';
            i = std::min(i + 1, source.size());
        } else if (pair && source[i + 1] == '/') i = std::min(source.find('\n', i), source.size());
        else if (pair && source[i + 1] == '*') i = std::min(source.find("*/", i + 2), source.size() - 2) + 2;
        else ++i;
        out.append(source, start, i - start);
        const bool letter = std::isalnum(static_cast<unsigned char>(c)) || c == '_';
        const bool begins = letter && !in_word;
        in_word = letter;
        if (!begins || lower(source.substr(start, 3)) != "asm") continue;
        size_t open = start + 3;
        while (open < source.size() && std::isspace(static_cast<unsigned char>(source[open]))) ++open;
        if (open >= source.size() || source[open] != '{') continue;
        out.append(source, i, open + 1 - i), i = open + 1, in_word = false;
        for (bool ended = false; !ended && i < source.size();) {
            const size_t line_end = std::min(source.find('\n', i), source.size());
            std::string line = source.substr(i, line_end - i);
            const size_t comment = std::min(line.find(';'), line.find("//")), last = line.find('}');
            const size_t block = line.find("/*");
            if (block < std::min(comment, last)) {
                const size_t from = i + block, to = std::min(source.find("*/", from + 2), source.size() - 2) + 2;
                const bool lines = source.find('\n', from) < to;
                out.append(line, 0, block), out += ' ';
                if (lines) out += MARK, out += '\n';
                i = to;
                continue;
            }
            ended = last < comment;
            if (ended) line.resize(last);
            else if (comment < line.size()) line.resize(comment);
            const size_t first = line.find_first_not_of(" \t\r");
            out += line;
            if (first != std::string::npos && line[first] != '#') out += ' ', out += MARK, out += ' ';
            i = ended ? i + last : std::min(line_end + 1, source.size());
            if (!ended) out += '\n';
        }
    }
    return out;
}
Tokens take_instructions(const Tokens &from, std::vector<std::string> &texts)
{
    Tokens to;
    for (size_t i = 0; i < from.size(); ++i) {
        to.push_back(from[i]);
        if (lower(from[i]) != "asm" || i + 1 >= from.size() || from[i + 1] != "{") continue;
        std::string text;
        for (i += 2; i < from.size() && from[i] != "}"; ++i) text += from[i] == MARK ? "\n" : from[i] + ' ';
        if (i >= from.size()) fail("the text ends too early");
        to.push_back('"' + std::to_string(texts.size()) + '"'), texts.push_back(text);
    }
    return to;
}

bool make(const char *text, size_t bytes, const D3DXMACRO *macros, ID3DXInclude *include, const char *folder, std::vector<uint32_t> &file, std::string &error)
{
    try {
        std::string source;
        if (!effect_includes) fail("this program's bridge does not read effects as text");
        if (!effect_includes(source, std::string(text, bytes), macros, include, folder, error)) return false;
        std::vector<std::string> instructions;
        const Tokens tokens = take_instructions(hlsl::preprocess(marked(source)), instructions);
        file = Maker(tokens, instructions).run();
        return true;
    } catch (const std::exception &e) {
        error = e.what();
        return false;
    }
}
[[maybe_unused]] const bool set = (kit_d3dx_effect_text = make, true);

}
}
