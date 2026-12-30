/* The assembler of Direct3D 9 shaders. Written from Microsoft's reference of the instructions of vs_1_1 to vs_3_0 and ps_1_1 to
 * ps_3_0, and its description of the shader codes. It checks what a line may say in its shader model: names, how many
 * operands, kinds of registers. How many registers and instructions a card has is for Direct3D, when it is given the code. */
#include "shader_assembler.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <map>
#include <stdexcept>
#include <utility>

namespace {

[[noreturn]] void wrong(const std::string &why) { throw std::runtime_error(why); }

// -- Text to words ---------------------------------------------------------------------------------------------------------

using Words = std::vector<std::string>;
bool letter(char c) { return std::isalpha(static_cast<unsigned char>(c)) || c == '_'; }
bool digit(char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }
bool number_word(const std::string &w) { return digit(w[0]) || (w[0] == '.' && w.size() > 1); }
std::string lower(std::string w)
{
    for (char &c : w) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return w;
}

Words words_of(const std::string &line)
{
    Words out;
    for (size_t i = 0; i < line.size();) {
        const size_t start = i;
        if (std::isspace(static_cast<unsigned char>(line[i]))) { ++i; continue; }
        if (letter(line[i])) {
            while (i < line.size() && (letter(line[i]) || digit(line[i]))) ++i;
        } else if (digit(line[i]) || (line[i] == '.' && i + 1 < line.size() && digit(line[i + 1]) && (out.empty() || !letter(out.back()[0])))) {
            const bool hex = line[i] == '0' && i + 1 < line.size() && (line[i + 1] | 32) == 'x';
            for (i += hex ? 2 : 0; i < line.size(); ++i) {
                const bool power = !hex && (line[i] == '+' || line[i] == '-') && (line[i - 1] | 32) == 'e';
                if (!power && !(hex ? std::isxdigit(static_cast<unsigned char>(line[i])) != 0 : digit(line[i]) || line[i] == '.' || (line[i] | 32) == 'e')) break;
            }
            out.push_back(line.substr(start, i - start));
            if (i < line.size() && !hex && (line[i] | 32) == 'f') ++i;
            continue;
        } else ++i;
        out.push_back(line.substr(start, i - start));
    }
    return out;
}

/* A line without its comment: // and ; to the end, and between the other two marks over many lines. */
std::string plain(const std::string &line, bool &inside)
{
    std::string out;
    for (size_t i = 0; i < line.size(); ++i) {
        const bool two = i + 1 < line.size();
        if (inside) {
            if (two && line[i] == '*' && line[i + 1] == '/') inside = false, ++i, out += ' ';
        } else if (line[i] == ';' || (two && line[i] == '/' && line[i + 1] == '/')) break;
        else if (two && line[i] == '/' && line[i + 1] == '*') inside = true, ++i;
        else out += line[i];
    }
    return out;
}

/* #define of plain names and #if with one value: what shaders written as instructions use. */
class Prepared {
public:
    bool active() const { return open_.empty() || open_.back().now; }
    Words with_names(const Words &in, int depth = 0) const
    {
        Words out;
        if (depth > 32) wrong("a name of #define stands for itself");
        for (const std::string &w : in) {
            const auto found = names_.find(w);
            if (found == names_.end()) { out.push_back(w); continue; }
            const Words more = with_names(found->second, depth + 1);
            out.insert(out.end(), more.begin(), more.end());
        }
        return out;
    }
    void directive(const std::string &line, const Words &w)
    {
        const std::string what = w.size() > 1 ? w[1] : "";
        if (what == "if" || what == "ifdef" || what == "ifndef") {
            const bool before = active();
            bool holds = false;
            if (before) holds = what == "if" ? truth(Words(w.begin() + 2, w.end())) : w.size() > 2 && names_.count(w[2]) == (what == "ifdef");
            open_.push_back({before, holds, before && holds});
        } else if (what == "else" || what == "elif") {
            if (open_.empty()) wrong("#" + what + " without #if");
            Open &o = open_.back();
            const bool holds = o.before && !o.taken && (what == "else" || truth(Words(w.begin() + 2, w.end())));
            o.now = holds, o.taken |= holds;
        } else if (what == "endif") {
            if (open_.empty()) wrong("#endif without #if");
            open_.pop_back();
        } else if (!active()) {
            return;
        } else if (what == "define") {
            if (w.size() < 3 || !letter(w[2][0])) wrong("#define without a name");
            const size_t end = line.find(w[2], line.find("define") + 6) + w[2].size();
            if (end < line.size() && line[end] == '(') wrong("#define " + w[2] + "() with parameters is not known here");
            names_[w[2]] = Words(w.begin() + 3, w.end());
        } else if (what == "undef") {
            if (w.size() > 2) names_.erase(w[2]);
        } else if (what == "error") {
            wrong(line);
        } else if (what != "line" && what != "pragma" && !what.empty()) {
            wrong("#" + what + " is not known here");
        }
    }
    void finish() const { if (!open_.empty()) wrong("#if without #endif"); }

private:
    struct Open { bool before, taken, now; };
    bool truth(const Words &in) const
    {
        Words w;
        for (size_t i = 0; i < in.size(); ++i) { // defined X and defined(X)
            if (in[i] != "defined") { w.push_back(in[i]); continue; }
            const bool brackets = i + 1 < in.size() && in[i + 1] == "(";
            i += brackets ? 2 : 1;
            if (i >= in.size() || (brackets && (i + 1 >= in.size() || in[i + 1] != ")"))) wrong("defined without a name");
            w.push_back(names_.count(in[i]) ? "1" : "0");
            i += brackets;
        }
        w = with_names(w);
        const bool opposite = w.size() == 2 && w[0] == "!";
        const std::string value = w.size() == 1 || opposite ? w.back() : "";
        if (value.empty() || (!number_word(value) && !letter(value[0]))) wrong("#if with more than one value is not known here");
        return (number_word(value) && std::strtol(value.c_str(), nullptr, 0) != 0) != opposite; // a name that nobody defined is 0
    }
    std::map<std::string, Words> names_;
    std::vector<Open> open_;
};

// -- What there is ---------------------------------------------------------------------------------------------------------

/* Models as major << 8 | minor: 2_x, 2_a and 2_b are 2.1, and the models in software are 2.255 and 3.255. */
struct Instruction {
    const char *name;
    uint16_t code;
    int8_t results, sources;
    uint16_t vertex, vertex_last, pixel, pixel_last; // 0: not for these shaders
    uint8_t control;
};
constexpr uint16_t ANY = 0xffff;
const Instruction INSTRUCTIONS[] = {
    {"nop", 0, 0, 0, 0x100, ANY, 0x100, ANY, 0}, {"mov", 1, 1, 1, 0x100, ANY, 0x100, ANY, 0}, {"add", 2, 1, 2, 0x100, ANY, 0x100, ANY, 0},
    {"sub", 3, 1, 2, 0x100, ANY, 0x100, ANY, 0}, {"mad", 4, 1, 3, 0x100, ANY, 0x100, ANY, 0}, {"mul", 5, 1, 2, 0x100, ANY, 0x100, ANY, 0},
    {"rcp", 6, 1, 1, 0x100, ANY, 0x200, ANY, 0}, {"rsq", 7, 1, 1, 0x100, ANY, 0x200, ANY, 0}, {"dp3", 8, 1, 2, 0x100, ANY, 0x100, ANY, 0},
    {"dp4", 9, 1, 2, 0x100, ANY, 0x102, ANY, 0}, {"min", 10, 1, 2, 0x100, ANY, 0x200, ANY, 0}, {"max", 11, 1, 2, 0x100, ANY, 0x200, ANY, 0},
    {"slt", 12, 1, 2, 0x100, ANY, 0, 0, 0}, {"sge", 13, 1, 2, 0x100, ANY, 0, 0, 0}, {"exp", 14, 1, 1, 0x100, ANY, 0x200, ANY, 0},
    {"log", 15, 1, 1, 0x100, ANY, 0x200, ANY, 0}, {"lit", 16, 1, 1, 0x100, ANY, 0, 0, 0}, {"dst", 17, 1, 2, 0x100, ANY, 0, 0, 0},
    {"lrp", 18, 1, 3, 0x200, ANY, 0x100, ANY, 0}, {"frc", 19, 1, 1, 0x100, ANY, 0x200, ANY, 0}, {"m4x4", 20, 1, 2, 0x100, ANY, 0x200, ANY, 0},
    {"m4x3", 21, 1, 2, 0x100, ANY, 0x200, ANY, 0}, {"m3x4", 22, 1, 2, 0x100, ANY, 0x200, ANY, 0}, {"m3x3", 23, 1, 2, 0x100, ANY, 0x200, ANY, 0},
    {"m3x2", 24, 1, 2, 0x100, ANY, 0x200, ANY, 0}, {"call", 25, 0, 1, 0x200, ANY, 0x201, ANY, 0}, {"callnz", 26, 0, 2, 0x200, ANY, 0x201, ANY, 0},
    {"loop", 27, 0, 2, 0x200, ANY, 0x300, ANY, 0}, {"ret", 28, 0, 0, 0x200, ANY, 0x201, ANY, 0}, {"endloop", 29, 0, 0, 0x200, ANY, 0x300, ANY, 0},
    {"label", 30, 0, 1, 0x200, ANY, 0x201, ANY, 0}, {"pow", 32, 1, 2, 0x200, ANY, 0x200, ANY, 0}, {"crs", 33, 1, 2, 0x200, ANY, 0x200, ANY, 0},
    {"sgn", 34, 1, 3, 0x200, ANY, 0, 0, 0}, {"abs", 35, 1, 1, 0x200, ANY, 0x200, ANY, 0},
    {"nrm", 36, 1, 1, 0x200, ANY, 0x200, ANY, 0}, {"sincos", 37, 1, 3, 0x200, 0x2ff, 0x200, 0x2ff, 0}, {"sincos", 37, 1, 1, 0x300, ANY, 0x300, ANY, 0},
    {"rep", 38, 0, 1, 0x200, ANY, 0x201, ANY, 0}, {"endrep", 39, 0, 0, 0x200, ANY, 0x201, ANY, 0}, {"if", 40, 0, 1, 0x200, ANY, 0x201, ANY, 0},
    {"else", 42, 0, 0, 0x200, ANY, 0x201, ANY, 0}, {"endif", 43, 0, 0, 0x200, ANY, 0x201, ANY, 0}, {"break", 44, 0, 0, 0x201, ANY, 0x201, ANY, 0},
    {"mova", 46, 1, 1, 0x200, ANY, 0, 0, 0}, {"texcoord", 64, 1, 0, 0, 0, 0x100, 0x103, 0}, {"texcrd", 64, 1, 1, 0, 0, 0x104, 0x104, 0},
    {"texkill", 65, 1, 0, 0, 0, 0x100, ANY, 0}, {"tex", 66, 1, 0, 0, 0, 0x100, 0x103, 0}, {"texld", 66, 1, 1, 0, 0, 0x104, 0x104, 0},
    {"texld", 66, 1, 2, 0, 0, 0x200, ANY, 0}, {"texldp", 66, 1, 2, 0, 0, 0x200, ANY, 1}, {"texldb", 66, 1, 2, 0, 0, 0x200, ANY, 2},
    {"texbem", 67, 1, 1, 0, 0, 0x100, 0x103, 0}, {"texbeml", 68, 1, 1, 0, 0, 0x100, 0x103, 0}, {"texreg2ar", 69, 1, 1, 0, 0, 0x100, 0x103, 0},
    {"texreg2gb", 70, 1, 1, 0, 0, 0x100, 0x103, 0}, {"texm3x2pad", 71, 1, 1, 0, 0, 0x100, 0x103, 0}, {"texm3x2tex", 72, 1, 1, 0, 0, 0x100, 0x103, 0},
    {"texm3x3pad", 73, 1, 1, 0, 0, 0x100, 0x103, 0}, {"texm3x3tex", 74, 1, 1, 0, 0, 0x100, 0x103, 0}, {"texm3x3spec", 76, 1, 2, 0, 0, 0x100, 0x103, 0},
    {"texm3x3vspec", 77, 1, 1, 0, 0, 0x100, 0x103, 0}, {"expp", 78, 1, 1, 0x100, ANY, 0, 0, 0}, {"logp", 79, 1, 1, 0x100, ANY, 0, 0, 0},
    {"cnd", 80, 1, 3, 0, 0, 0x100, 0x104, 0}, {"texreg2rgb", 82, 1, 1, 0, 0, 0x102, 0x103, 0}, {"texdp3tex", 83, 1, 1, 0, 0, 0x102, 0x103, 0},
    {"texm3x2depth", 84, 1, 1, 0, 0, 0x103, 0x103, 0}, {"texdp3", 85, 1, 1, 0, 0, 0x102, 0x103, 0}, {"texm3x3", 86, 1, 1, 0, 0, 0x102, 0x103, 0},
    {"texdepth", 87, 1, 0, 0, 0, 0x104, 0x104, 0}, {"cmp", 88, 1, 3, 0, 0, 0x102, ANY, 0}, {"bem", 89, 1, 2, 0, 0, 0x104, 0x104, 0},
    {"dp2add", 90, 1, 3, 0, 0, 0x200, ANY, 0}, {"dsx", 91, 1, 1, 0, 0, 0x201, ANY, 0}, {"dsy", 92, 1, 1, 0, 0, 0x201, ANY, 0},
    {"texldd", 93, 1, 4, 0, 0, 0x201, ANY, 0}, {"texldl", 95, 1, 2, 0x300, ANY, 0x300, ANY, 0}, {"breakp", 96, 0, 1, 0x201, ANY, 0x201, ANY, 0},
    {"phase", 0xfffd, 0, 0, 0, 0, 0x104, 0x104, 0},
};
/* With a comparison behind the name: if_gt, break_lt, setp_ne. */
const Instruction COMPARED[] = {{"if", 41, 0, 2, 0x201, ANY, 0x201, ANY, 0}, {"break", 45, 0, 2, 0x201, ANY, 0x201, ANY, 0}, {"setp", 94, 1, 2, 0x201, ANY, 0x201, ANY, 0}};
const char *const COMPARISONS[] = {"", "gt", "eq", "ge", "lt", "ne", "le"};

/* The kinds of registers, by their number in the codes. */
enum Kind { TEMPORARY, INPUT, CONSTANT, ADDRESS, RASTER, COLOR, OUTPUT, WHOLE, TARGET, DEPTH, SAMPLER, CONSTANT_2, CONSTANT_3, CONSTANT_4, TRUTH, LOOP, HALF, MISCELLANEOUS, LABEL, PREDICATE };
enum Use { READ = 1, WRITE = 2 };
struct RegisterName { const char *name; Kind kind; bool counted; int index; uint8_t vertex, pixel; uint16_t first, last; };
const RegisterName REGISTERS[] = {
    {"r", TEMPORARY, true, 0, READ | WRITE, READ | WRITE, 0x100, ANY}, {"v", INPUT, true, 0, READ, READ, 0x100, ANY}, {"c", CONSTANT, true, 0, READ, READ, 0x100, ANY},
    {"a", ADDRESS, true, 0, READ | WRITE, 0, 0x100, ANY}, {"t", ADDRESS, true, 0, 0, READ | WRITE, 0x100, 0x2ff}, {"i", WHOLE, true, 0, READ, READ, 0x200, ANY},
    {"b", TRUTH, true, 0, READ, READ, 0x200, ANY}, {"s", SAMPLER, true, 0, READ, READ, 0x200, ANY}, {"l", LABEL, true, 0, READ, READ, 0x200, ANY},
    {"p", PREDICATE, true, 0, READ | WRITE, READ | WRITE, 0x201, ANY}, {"al", LOOP, false, 0, READ, READ, 0x200, ANY},
    {"opos", RASTER, false, 0, WRITE, 0, 0x100, 0x2ff}, {"ofog", RASTER, false, 1, WRITE, 0, 0x100, 0x2ff}, {"opts", RASTER, false, 2, WRITE, 0, 0x100, 0x2ff},
    {"od", COLOR, true, 0, WRITE, 0, 0x100, 0x2ff}, {"ot", OUTPUT, true, 0, WRITE, 0, 0x100, 0x2ff}, {"o", OUTPUT, true, 0, WRITE, 0, 0x300, ANY},
    {"oc", TARGET, true, 0, 0, WRITE, 0x200, ANY}, {"odepth", DEPTH, false, 0, 0, WRITE, 0x200, ANY},
    {"vpos", MISCELLANEOUS, false, 0, 0, READ, 0x300, ANY}, {"vface", MISCELLANEOUS, false, 1, 0, READ, 0x300, ANY},
};
const char *const USAGES[] = {"position", "blendweight", "blendindices", "normal", "psize", "texcoord", "tangent", "binormal", "tessfactor", "positiont", "color", "fog", "depth", "sample"};

// -- Words to codes --------------------------------------------------------------------------------------------------------

class Assembler {
public:
    explicit Assembler(std::vector<uint32_t> &code) : code_(code) {}
    void line(Words w) // mostly one instruction, but the end of a line has no meaning of its own
    {
        words_ = std::move(w), at_ = 0;
        while (more()) {
            if (ended_) wrong("nothing may stand behind end");
            if (version_) statement();
            else version();
        }
    }
    void finish()
    {
        if (!version_) wrong("there is no shader: it begins with its model, such as vs_1_1");
        code_.push_back(0x0000ffff);
    }

private:
    struct Register { Kind kind; uint32_t index; bool relative; uint32_t by; std::string name; };

    bool more() const { return at_ < words_.size(); }
    std::string peek() const { return more() ? words_[at_] : std::string(); }
    std::string take()
    {
        if (!more()) wrong("the line ends too early");
        return words_[at_++];
    }
    bool accept(const char *w) { return more() && words_[at_] == w ? ++at_, true : false; }
    void expect(const char *w) { if (!accept(w)) wrong(std::string("'") + w + "' is missing" + (more() ? " before '" + peek() + "'" : " at the end")); }

    void version() // vs_1_1, vs.1.1, ps_2_x
    {
        std::string all = lower(take());
        while (more() && all.size() < 6 && (peek() == "." || number_word(peek()) || all.back() == '.')) all += lower(take());
        for (char &c : all) if (c == '.') c = '_';
        vertex_ = all.compare(0, 3, "vs_") == 0;
        if ((!vertex_ && all.compare(0, 3, "ps_")) || all.size() < 6 || !digit(all[3]) || all[4] != '_') wrong("'" + all + "' is no shader model: a shader begins with one, such as vs_1_1 or ps_2_0");
        const std::string minor = all.substr(5);
        const uint32_t major = static_cast<uint32_t>(all[3] - '0');
        const uint32_t small = minor == "sw" ? 255 : major == 2 && (minor == "x" || minor == "a" || (minor == "b" && !vertex_)) ? 1 : minor.size() == 1 && digit(minor[0]) ? static_cast<uint32_t>(minor[0] - '0') : 256;
        const uint32_t most = major == 1 ? vertex_ ? 1 : 4 : 0;
        if (major < 1 || major > 3 || (small > most && small != 255 && !(major == 2 && small == 1 && !digit(minor[0]))) || (small == 255 && major < 2)) wrong(all + " is not a model of Direct3D 9");
        version_ = major << 8 | small;
        code_.push_back((vertex_ ? 0xfffe0000 : 0xffff0000) | version_);
    }

    bool there(uint16_t vertex, uint16_t vertex_last, uint16_t pixel, uint16_t pixel_last) const
    {
        const uint16_t first = vertex_ ? vertex : pixel, last = vertex_ ? vertex_last : pixel_last;
        return first && version_ >= first && version_ <= last;
    }

    void statement()
    {
        uint32_t extra = 0, predicate = 0;
        if (accept("+")) {
            if (vertex_ || version_ >= 0x200) wrong("two instructions at once are of ps_1_1 to ps_1_4");
            extra |= 0x40000000;
        }
        if (accept("(")) {
            predicate = source();
            if ((predicate >> 28 & 7) != (PREDICATE & 7) || !(predicate & 0x1000)) wrong("only p0 may stand before an instruction");
            expect(")");
            extra |= 0x10000000;
        }
        std::vector<std::string> parts; // the name, and what is said behind it
        const std::string whole = take(), name = lower(whole);
        for (size_t from = 0; from <= name.size();) {
            const size_t end = std::min(name.find('_', from), name.size());
            parts.push_back(name.substr(from, end - from));
            from = end + 1;
        }
        const size_t start = code_.size();
        code_.push_back(0);
        uint32_t head = 0;
        if (name == "end") { code_.pop_back(), ended_ = true; return; }
        if (name == "def" || name == "defi" || name == "defb") head = constant(name);
        else if (parts[0] == "dcl") head = declaration(parts);
        else head = instruction(whole, parts, predicate, extra);
        if (version_ >= 0x200) head |= static_cast<uint32_t>(code_.size() - start - 1) << 24;
        code_[start] = head | extra;
    }

    uint32_t instruction(const std::string &whole, std::vector<std::string> parts, uint32_t predicate, uint32_t extra)
    {
        uint32_t control = 0;
        const Instruction *found = nullptr;
        bool known = false;
        if (parts.size() > 1)
            for (uint32_t i = 1; i <= 6; ++i)
                if (parts[1] == COMPARISONS[i])
                    for (const Instruction &one : COMPARED)
                        if (parts[0] == one.name) known = true, control = i, found = there(one.vertex, one.vertex_last, one.pixel, one.pixel_last) ? &one : nullptr;
        if (control) parts.erase(parts.begin() + 1);
        else {
            const bool predicated = parts[0] == "break" && (peek() == "p0" || peek() == "!"); // break p0 and breakp p0 are one
            for (const Instruction &one : INSTRUCTIONS) {
                if ((predicated ? "breakp" : parts[0]) != one.name) continue;
                known = true;
                if (there(one.vertex, one.vertex_last, one.pixel, one.pixel_last)) found = &one, control = one.control;
            }
        }
        if (!found) wrong("'" + whole + "' " + (known ? "is not an instruction of this shader model" : "is no instruction"));
        uint32_t how = 0;
        for (size_t i = 1; i < parts.size(); ++i) how |= result_modifier(parts[i], whole);
        if (how && !found->results) wrong("'" + whole + "': there is no result to change");
        bool first = true;
        if (found->results) {
            result(how, found->code != 65, extra ? predicate : 0);
            first = false;
        } else if (extra & 0x10000000) {
            wrong("(p0) needs an instruction with a result");
        }
        for (int i = 0; i < found->sources; ++i, first = false) {
            if (!first) expect(",");
            const size_t place = code_.size();
            code_.push_back(0);
            const uint32_t word = source();
            code_[place] = word;
        }
        return found->code | control << 16;
    }

    uint32_t result_modifier(const std::string &part, const std::string &whole) const
    {
        static const struct { const char *name; uint32_t bits; } ALL[] = {{"sat", 1u << 20}, {"pp", 2u << 20}, {"centroid", 4u << 20},
            {"x2", 1u << 24}, {"x4", 2u << 24}, {"x8", 3u << 24}, {"d2", 15u << 24}, {"d4", 14u << 24}, {"d8", 13u << 24}};
        for (const auto &one : ALL) {
            if (part != one.name) continue;
            if (one.bits >> 24 && (vertex_ || version_ >= 0x200)) break;
            if (one.bits >> 20 == 1 && vertex_ && version_ < 0x300) break;
            if ((one.bits >> 20 == 2 || one.bits >> 20 == 4) && (vertex_ || version_ < 0x200)) break;
            return one.bits;
        }
        wrong("'" + whole + "': _" + part + " is not known in this shader model");
    }

    Register read_register()
    {
        Register out = {TEMPORARY, 0, false, 0, take()};
        std::string base = lower(out.name), tail;
        while (!base.empty() && digit(base.back())) tail.insert(tail.begin(), base.back()), base.pop_back();
        const RegisterName *found = nullptr;
        for (const RegisterName &one : REGISTERS)
            if (base == one.name && there(one.vertex ? one.first : 0, one.last, one.pixel ? one.first : 0, one.last)) found = &one;
        if (!found || (!found->counted && !tail.empty())) wrong("'" + out.name + "' is no register of this shader model");
        out.kind = found->kind;
        unsigned long number = static_cast<unsigned long>(found->index);
        if (tail.size() > 5) wrong("'" + out.name + "': there is no such register");
        if (!tail.empty()) number = std::strtoul(tail.c_str(), nullptr, 10);
        bool counted = !tail.empty() || !found->counted;
        if (found->counted && accept("[")) {
            for (bool again = true; again; again = accept("+")) {
                const std::string w = peek();
                if (!w.empty() && number_word(w)) { number += std::strtoul(take().c_str(), nullptr, 0); continue; }
                if (out.relative) wrong("two registers in one [ ]");
                const Register by = read_register();
                uint32_t each = 0xe4;
                if (accept(".")) each = parts_of(take(), true);
                if (by.kind != LOOP && !(by.kind == ADDRESS && vertex_)) wrong("only a0 and aL may stand in [ ]");
                out.relative = true, out.by = word_of(by.kind, by.index) | each << 16;
            }
            expect("]");
            counted = true;
        }
        if (!counted) wrong("'" + out.name + "': the number of the register is missing");
        if (number > (out.kind == CONSTANT ? 8191u : 2047u)) wrong("'" + out.name + "': there is no such register");
        if (out.kind == CONSTANT && number > 2047) out.kind = static_cast<Kind>(CONSTANT_2 + number / 2048 - 1), number %= 2048;
        out.index = static_cast<uint32_t>(number);
        return out;
    }
    static uint32_t word_of(uint32_t kind, uint32_t index) { return 0x80000000 | (kind & 7) << 28 | (kind & 0x18) << 8 | index; }
    uint8_t use_of(const Register &r) const
    {
        uint8_t use = 0;
        for (const RegisterName &one : REGISTERS)
            if (one.kind == (r.kind >= CONSTANT_2 && r.kind <= CONSTANT_4 ? CONSTANT : r.kind)) use |= vertex_ ? one.vertex : one.pixel;
        return use;
    }

    static int part_of(char c)
    {
        static const char ALL[] = "xyzwrgba";
        const char *at = std::strchr(ALL, c);
        return c && at ? static_cast<int>((at - ALL) & 3) : -1;
    }
    /* .x and the like: a mask of a result, or which part goes where in a source, the last one for all that follow. */
    static uint32_t parts_of(const std::string &word, bool swizzle)
    {
        const std::string w = lower(word);
        uint32_t out = 0;
        int last = -1;
        bool good = !w.empty() && w.size() <= 4;
        for (size_t i = 0; good && i < w.size(); ++i) {
            const int part = part_of(w[i]);
            good = part >= 0 && (swizzle || part > last);
            if (good) out |= swizzle ? static_cast<uint32_t>(part) << (2 * i) : 1u << part;
            last = part;
        }
        if (!good) wrong("'." + word + "' does not name parts of a register");
        for (size_t i = w.size(); swizzle && i < 4; ++i) out |= static_cast<uint32_t>(last) << (2 * i);
        return out;
    }

    void result(uint32_t how, bool written, uint32_t predicate = 0)
    {
        const Register r = read_register();
        if (written && !(use_of(r) & WRITE)) wrong("'" + r.name + "' cannot be written");
        uint32_t mask = 15;
        if (accept(".")) mask = parts_of(take(), false);
        code_.push_back(word_of(r.kind, r.index) | mask << 16 | how | (r.relative ? 0x2000 : 0));
        if (r.relative && (vertex_ && version_ >= 0x300)) code_.push_back(r.by);
        else if (r.relative) wrong("a result with [ ] is of vs_3_0");
        if (predicate) code_.push_back(predicate);
    }

    /* The code of a source. What stands in [ ] is one more code of its own, from model 2 on. */
    uint32_t source()
    {
        bool negative = false, opposite = false, comp = false;
        if (accept("-")) negative = true;
        else if (accept("!")) opposite = true;
        else if (peek() == "1" && at_ + 1 < words_.size() && words_[at_ + 1] == "-") comp = true, at_ += 2;
        if (!more()) wrong("the line ends too early");
        std::string &word = words_[at_];
        const size_t cut = word.find('_');
        const std::string full = word, tail = cut == std::string::npos ? "" : lower(word.substr(cut + 1));
        std::string how = tail;
        if (cut != std::string::npos) word.erase(cut);
        const Register r = read_register();
        if (!(use_of(r) & READ)) wrong("'" + full + "' cannot be read");
        uint32_t swizzle = 0xe4;
        const auto parts = [&] {
            if (!accept(".")) return;
            std::string w = take();
            const size_t more_said = w.find('_'); // r0.a_bias
            if (more_said != std::string::npos && how.empty()) how = lower(w.substr(more_said + 1)), w.erase(more_said);
            swizzle = parts_of(w, true);
        };
        parts();
        if (how.empty() && more() && peek()[0] == '_') how = lower(take().substr(1)), parts(); // c[a0.x]_abs
        static const struct { const char *name; uint32_t plain, negative; uint16_t first, last; bool vertex; } ALL[] = {{"bias", 2, 3, 0x100, 0x104, false}, {"bx2", 4, 5, 0x100, 0x104, false},
            {"x2", 7, 8, 0x104, 0x104, false}, {"dz", 9, 0, 0x104, 0x104, false}, {"db", 9, 0, 0x104, 0x104, false}, {"dw", 10, 0, 0x104, 0x104, false}, {"da", 10, 0, 0x104, 0x104, false}, {"abs", 11, 12, 0x300, ANY, true}};
        uint32_t modifier = negative ? 1 : comp ? 6 : opposite ? 13 : 0;
        if (comp && (vertex_ || version_ >= 0x200)) wrong("1 - '" + full + "' is of ps_1_1 to ps_1_4");
        if (opposite && r.kind != TRUTH && r.kind != PREDICATE) wrong("! is for b and p registers alone");
        if (!how.empty()) {
            const auto *found = &ALL[0];
            for (found = ALL; found != ALL + sizeof ALL / sizeof *ALL; ++found) if (how == found->name) break;
            if (found == ALL + sizeof ALL / sizeof *ALL || version_ < found->first || version_ > found->last || (vertex_ && !found->vertex) || comp || opposite || (negative && !found->negative))
                wrong("'" + full + "': _" + how + " is not known here");
            modifier = negative ? found->negative : found->plain;
        }
        if (r.relative && !vertex_ && version_ < 0x300) wrong("[ ] is not of this shader model");
        const uint32_t out = word_of(r.kind, r.index) | swizzle << 16 | modifier << 24 | (r.relative ? 0x2000 : 0);
        if (r.relative && version_ >= 0x200) code_.push_back(r.by);
        return out;
    }

    uint32_t constant(const std::string &name)
    {
        const Kind kind = name == "def" ? CONSTANT : name == "defi" ? WHOLE : TRUTH;
        if (kind != CONSTANT && !there(0x200, ANY, 0x201, ANY)) wrong("'" + name + "' is not an instruction of this shader model");
        const Register r = read_register();
        if (r.kind != kind && !(kind == CONSTANT && r.kind >= CONSTANT_2 && r.kind <= CONSTANT_4)) wrong("'" + name + "' cannot set '" + r.name + "'");
        code_.push_back(word_of(r.kind, r.index) | 0x000f0000);
        for (int i = 0; i < (kind == TRUTH ? 1 : 4); ++i) {
            expect(",");
            const bool negative = accept("-");
            if (!negative) accept("+");
            const std::string w = lower(take());
            if (kind == TRUTH && (w == "true" || w == "false")) { code_.push_back(w == "true"); continue; }
            if (!number_word(w)) wrong("'" + w + "' is no number");
            char *end = nullptr;
            uint32_t bits = 0;
            if (kind == CONSTANT) {
                const float value = (negative ? -1.f : 1.f) * std::strtof(w.c_str(), &end);
                std::memcpy(&bits, &value, 4);
            } else {
                bits = static_cast<uint32_t>(std::strtoul(w.c_str(), &end, 0));
                bits = kind == TRUTH ? bits != 0 : negative ? 0 - bits : bits;
            }
            if (*end) wrong("'" + w + "' is no " + (kind == CONSTANT ? "number" : "whole number"));
            code_.push_back(bits);
        }
        return kind == CONSTANT ? 81 : kind == WHOLE ? 48 : 47;
    }

    uint32_t declaration(const std::vector<std::string> &parts) // dcl_texcoord1_pp v0.xy, dcl_2d s0
    {
        if (!there(0x100, ANY, 0x200, ANY)) wrong("dcl is not an instruction of this shader model");
        uint32_t meaning = 0x80000000, how = 0;
        bool named = false, texture = false;
        for (size_t i = 1; i < parts.size(); ++i) {
            const uint32_t kind = parts[i] == "2d" ? 2 : parts[i] == "cube" ? 3 : parts[i] == "volume" ? 4 : 0;
            if (kind && !named) { meaning |= kind << 27, named = texture = true; continue; }
            std::string base = parts[i], tail;
            while (!base.empty() && digit(base.back())) tail.insert(tail.begin(), base.back()), base.pop_back();
            uint32_t usage = 0;
            while (usage < 14 && base != USAGES[usage]) ++usage;
            if (usage < 14 && !named) {
                const unsigned long index = std::strtoul(tail.c_str(), nullptr, 10);
                if (tail.size() > 2 || index > 15) wrong("dcl_" + parts[i] + ": the number goes to 15");
                meaning |= usage | static_cast<uint32_t>(index) << 16, named = true;
                continue;
            }
            if (parts[i] != "pp" && parts[i] != "centroid" && parts[i] != "sat") wrong("dcl_" + parts[i] + " is not known");
            how |= result_modifier(parts[i], "dcl_" + parts[i]);
        }
        code_.push_back(meaning);
        const size_t place = code_.size();
        result(how, false);
        const uint32_t kind = (code_[place] >> 28 & 7) | (code_[place] >> 8 & 0x18);
        if (kind == SAMPLER ? !texture && version_ >= 0x200 : texture) wrong(texture ? "dcl_2d, dcl_cube and dcl_volume are for s registers" : "a sampler is declared with dcl_2d, dcl_cube or dcl_volume");
        const bool fits = kind == SAMPLER || kind == INPUT || (kind == OUTPUT && version_ >= 0x300) || (kind == ADDRESS && !vertex_) || kind == MISCELLANEOUS;
        if (!fits) wrong("this register is not declared");
        return 31;
    }

    std::vector<uint32_t> &code_;
    Words words_;
    size_t at_ = 0;
    uint32_t version_ = 0;
    bool vertex_ = false, ended_ = false;
};

} // namespace

bool shader_assemble(const std::string &text, std::vector<uint32_t> &code, std::string &error)
{
    code.clear(), error.clear();
    size_t number = 0;
    try {
        Prepared prepared;
        Assembler assembler(code);
        bool inside = false;
        const size_t all = std::min(text.find('\0'), text.size()); // the size that a program tells may count the zero behind it
        for (size_t at = 0; at < all;) {
            const size_t end = std::min(text.find('\n', at), all);
            const std::string line = plain(text.substr(at, end - at), inside);
            at = end + 1, ++number;
            const Words words = words_of(line);
            if (!words.empty() && words[0] == "#") {
                prepared.directive(line, words);
                if (words.size() > 2 && words[1] == "line" && prepared.active() && digit(words[2][0])) number = std::strtoul(words[2].c_str(), nullptr, 10) - 1;
            }
            else if (prepared.active()) assembler.line(prepared.with_names(words));
        }
        prepared.finish();
        assembler.finish();
        return true;
    } catch (const std::exception &problem) {
        error = "(" + std::to_string(number) + "): error: " + problem.what();
        code.clear();
        return false;
    }
}
