// Writes .x files, as text and in the binary form, and packs both.
#include "x_file.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <zlib.h>

namespace xfile {

namespace {

enum : uint16_t { A_NAME = 1, A_STRING = 2, AN_INTEGER = 3, A_GUID = 5, INTEGERS = 6, REALS = 7, OPEN = 10, CLOSE = 11, OPEN_BRACKET = 14, CLOSE_BRACKET = 15, DOT = 18, SEMICOLON = 20, TEMPLATE_WORD = 31, ARRAY = 52 };
struct Named { Type type; const char *name; uint16_t code; size_t size; };
constexpr Named TYPES[] = {{Type::WORD16, "WORD", 40, 2}, {Type::DWORD32, "DWORD", 41, 4}, {Type::FLOAT32, "FLOAT", 42, 4}, {Type::FLOAT64, "DOUBLE", 43, 8},
                           {Type::BYTE8, "UCHAR", 45, 1}, {Type::TEXT, "STRING", 49, 0}, {Type::WIDE_TEXT, "UNICODE", 50, 0}};
const Named &named(Type type) { return *std::find_if(std::begin(TYPES), std::end(TYPES), [&](const Named &one) { return one.type == type; }); }
template <class T> T load(const uint8_t *at) { T out; return std::memcpy(&out, at, sizeof out), out; }

// Goes through data as its template says. The sink gets each value, and is told where one array element or member ends.
struct Sink {
    virtual ~Sink() = default;
    virtual void value(Type, const uint8_t *) = 0;
    virtual void next(bool whole) = 0; // another element of an array comes; whether each has members of its own
    virtual void end(int depth) = 0; // of a member
};
struct Walk {
    const uint8_t *at, *end;
    size_t pointer_size;

    bool go(const Template &type, Sink &sink, int depth = 0)
    {
        std::vector<uint32_t> numbers(type.members.size());
        for (size_t i = 0; i < type.members.size(); ++i) {
            const Member &member = type.members[i];
            const bool inner = member.type == Type::TEMPLATE;
            const size_t size = inner ? 0 : member.type == Type::TEXT || member.type == Type::WIDE_TEXT ? pointer_size : named(member.type).size;
            uint64_t count = 1;
            for (const Member::Size &one : member.sizes) {
                const uint64_t n = one.member < 0 ? one.fixed : numbers[static_cast<size_t>(one.member)];
                if (n && count > UINT32_MAX / n) return false;
                count *= n;
            }
            if (inner && member.inner->empty) count = 0;
            for (uint64_t n = 0; n < count; ++n) {
                if (n) sink.next(inner);
                if (inner) {
                    if (!go(*member.inner, sink, depth + 1)) return false;
                    continue;
                }
                if (static_cast<size_t>(end - at) < size) return false;
                if (member.type == Type::DWORD32) numbers[i] = load<uint32_t>(at);
                else if (member.type == Type::WORD16) numbers[i] = load<uint16_t>(at);
                else if (member.type == Type::BYTE8) numbers[i] = *at;
                sink.value(member.type, at);
                at += size;
            }
            sink.end(depth);
        }
        return true;
    }
};

std::string as_text(const Object &object, const uint8_t *place, bool wide)
{
    const auto offset = static_cast<uint32_t>(place - (object.own.empty() ? object.data : object.own.data()));
    for (const Object::Text &text : object.texts) {
        if (text.place != offset || !text.at) continue;
        if (!wide) return reinterpret_cast<const char *>(text.at);
        std::string out;
        for (const uint8_t *at = text.at; at[0] || at[1]; at += 2) out += at[1] ? '?' : static_cast<char>(at[0]);
        return out;
    }
    return {};
}
// Without an exponent, which not every reader knows, and with as many digits as the number needs to come back.
float as_float(const char *text) { return std::strtof(text, nullptr); }
double as_double(const char *text) { return std::strtod(text, nullptr); }
template <class T> std::string digits(T value, T (*back)(const char *))
{
    char text[1200];
    if (value != value || value - value != 0) return "0.000000"; // there is no way to write these
    for (int places = 6; places < 800; ++places) {
        std::snprintf(text, sizeof text, "%.*f", places, static_cast<double>(value));
        for (char &c : text) { if (!c) break; if (c == ',') c = '.'; }
        if (back(text) == value) break;
    }
    return text;
}

struct TextSink final : Sink {
    std::string out;
    const Object &object;
    int on_line = 0;
    explicit TextSink(const Object &object) : object(object) {}
    void value(Type type, const uint8_t *at) override
    {
        switch (type) {
        case Type::WORD16: out += std::to_string(load<uint16_t>(at)); break;
        case Type::DWORD32: out += std::to_string(load<uint32_t>(at)); break;
        case Type::BYTE8: out += std::to_string(*at); break;
        case Type::FLOAT32: out += digits<float>(load<float>(at), as_float); break;
        case Type::FLOAT64: out += digits<double>(load<double>(at), as_double); break;
        default: out += '"' + as_text(object, at, type == Type::WIDE_TEXT) + '"'; break;
        }
    }
    void next(bool whole) override
    {
        out += ',';
        if (whole || ++on_line == 16) out += "\n ", on_line = 0;
    }
    void end(int depth) override
    {
        out += ';', on_line = 0;
        if (!depth) out += "\n ";
    }
};
struct BinarySink final : Sink {
    std::vector<uint8_t> out, list;
    const Object &object;
    uint16_t kind = 0;
    explicit BinarySink(const Object &object) : object(object) {}
    template <class T> static void append(std::vector<uint8_t> &to, T value)
    {
        const auto *at = reinterpret_cast<const uint8_t *>(&value);
        to.insert(to.end(), at, at + sizeof value);
    }
    void flush()
    {
        if (list.empty()) return;
        append(out, kind), append(out, static_cast<uint32_t>(list.size() / 4));
        out.insert(out.end(), list.begin(), list.end());
        list.clear();
    }
    template <class T> void listed(uint16_t wanted, T value)
    {
        if (kind != wanted) flush();
        kind = wanted, append(list, value);
    }
    void value(Type type, const uint8_t *at) override
    {
        switch (type) {
        case Type::WORD16: return listed(INTEGERS, static_cast<uint32_t>(load<uint16_t>(at)));
        case Type::DWORD32: return listed(INTEGERS, load<uint32_t>(at));
        case Type::BYTE8: return listed(INTEGERS, static_cast<uint32_t>(*at));
        case Type::FLOAT32: return listed(REALS, load<float>(at));
        case Type::FLOAT64: return listed(REALS, static_cast<float>(load<double>(at))); // the file says that its numbers have 32 bits
        default: break;
        }
        flush();
        const std::string text = as_text(object, at, type == Type::WIDE_TEXT);
        append(out, uint16_t(A_STRING)), append(out, static_cast<uint32_t>(text.size()));
        out.insert(out.end(), text.begin(), text.end());
        append(out, uint16_t(SEMICOLON));
    }
    void next(bool) override {}
    void end(int) override {}
};
struct Counting final : Sink { // finds the places of the pointers
    const uint8_t *start;
    std::vector<std::pair<uint32_t, bool>> texts;
    explicit Counting(const uint8_t *start) : start(start) {}
    void value(Type type, const uint8_t *at) override
    {
        if (type == Type::TEXT || type == Type::WIDE_TEXT) texts.push_back({static_cast<uint32_t>(at - start), type == Type::WIDE_TEXT});
    }
    void next(bool) override {}
    void end(int) override {}
};

std::string text_of(const Id &id)
{
    char text[40];
    std::snprintf(text, sizeof text, "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x", id[3], id[2], id[1], id[0], id[5], id[4], id[7], id[6], id[8], id[9], id[10], id[11], id[12],
                  id[13], id[14], id[15]);
    return text;
}

} // namespace

std::shared_ptr<const Template> find_template(const Templates &all, const Id &id)
{
    for (const auto &[name, one] : all) if (one->id == id) return one;
    return nullptr;
}

std::unique_ptr<Object> make_object(std::shared_ptr<const Template> type, std::string name, const Id &id)
{
    auto made = std::make_unique<Object>();
    made->type = std::move(type), made->name = std::move(name), made->id = id;
    return made;
}
void put(Object &object, const void *value, size_t size)
{
    object.own.insert(object.own.end(), static_cast<const uint8_t *>(value), static_cast<const uint8_t *>(value) + size);
    object.data = object.own.data(), object.size = static_cast<uint32_t>(object.own.size());
}
void put(Object &object, uint32_t value) { put(object, &value, sizeof value); }
void put(Object &object, float value) { put(object, &value, sizeof value); }
void put(Object &object, const std::string &value)
{
    const uint64_t nothing = 0;
    object.own_texts.push_back(value);
    object.texts.push_back({static_cast<uint32_t>(object.own.size()), reinterpret_cast<const uint8_t *>(object.own_texts.back().c_str()), false});
    put(object, &nothing, object.pointer_size);
}
Problem put_data(Object &object, const void *data, size_t size, size_t pointer_size, const std::function<const uint8_t *(uint64_t)> &text)
{
    object.pointer_size = pointer_size;
    if (size) put(object, data, size);
    Counting places(object.own.data());
    Walk walk = {object.own.data(), object.own.data() + object.own.size(), pointer_size};
    if (!walk.go(*object.type, places) || walk.at != walk.end) return BAD_VALUE;
    for (const auto &[place, wide] : places.texts) {
        uint64_t pointer = 0;
        std::memcpy(&pointer, &object.own[place], pointer_size);
        const uint8_t *at = pointer ? text(pointer) : nullptr;
        if (!at) return BAD_VALUE;
        size_t bytes = 0;
        while (at[bytes] || (wide && at[bytes + 1])) bytes += wide ? 2 : 1;
        object.own_texts.emplace_back(reinterpret_cast<const char *>(at), bytes + (wide ? 2 : 1));
        object.texts.push_back({place, reinterpret_cast<const uint8_t *>(object.own_texts.back().data()), wide});
    }
    return FINE;
}

void Writer::token(uint16_t code) { BinarySink::append(out_, code); }
void Writer::line(int depth) { out_.push_back('\n'), out_.insert(out_.end(), static_cast<size_t>(depth), ' '); }
void Writer::name(const std::string &text)
{
    if (!text_) token(A_NAME), BinarySink::append(out_, static_cast<uint32_t>(text.size()));
    for (char c : text) {
        // In a text file a name ends at these.
        const bool fits = !text_ || (static_cast<uint8_t>(c) > ' ' && !std::strchr("{}[]<>,;\"#", c));
        out_.push_back(static_cast<uint8_t>(fits ? c : '_'));
    }
}
void Writer::id(const Id &id)
{
    if (!text_) return token(A_GUID), BinarySink::append(out_, id);
    const std::string text = '<' + text_of(id) + '>';
    out_.insert(out_.end(), text.begin(), text.end());
}

void Writer::add(const Template &type)
{
    const auto word = [&](const char *text, uint16_t code) {
        if (text_) out_.insert(out_.end(), text, text + std::strlen(text));
        else token(code);
    };
    const auto space = [&](int depth) { if (text_) line(depth); };
    word("template ", TEMPLATE_WORD), name(type.name), word(" {", OPEN);
    space(1), id(type.id);
    for (const Member &member : type.members) {
        space(1);
        if (!member.sizes.empty()) word("array ", ARRAY);
        if (member.type == Type::TEMPLATE) name(member.inner->name);
        else word(named(member.type).name, named(member.type).code);
        if (!member.name.empty()) {
            if (text_) out_.push_back(' ');
            name(member.name);
        }
        for (const Member::Size &size : member.sizes) {
            word("[", OPEN_BRACKET);
            if (size.member >= 0) name(type.members[static_cast<size_t>(size.member)].name);
            else if (text_) word(std::to_string(size.fixed).c_str(), 0);
            else token(AN_INTEGER), BinarySink::append(out_, size.fixed);
            word("]", CLOSE_BRACKET);
        }
        word(";", SEMICOLON);
    }
    if (type.open || !type.inside.empty()) {
        space(1), word("[", OPEN_BRACKET);
        for (int i = 0; type.open && i < 3; ++i) word(".", DOT);
        for (size_t i = 0; !type.open && i < type.inside.size(); ++i) {
            if (i) word(", ", 19);
            name(type.inside[i].name);
            if (text_) out_.push_back(' ');
            if (type.inside[i].id != NO_ID) id(type.inside[i].id);
        }
        word("]", CLOSE_BRACKET);
    }
    space(0), word("}", CLOSE), space(0);
    if (text_) line(0);
}

Problem Writer::add(const Object &object) { return add(object, 0); }
Problem Writer::add(const Object &object, int depth)
{
    name(object.type->name);
    if (!object.name.empty()) {
        if (text_) out_.push_back(' ');
        name(object.name);
    }
    if (text_) out_.push_back(' '), out_.push_back('{'), line(1);
    else token(OPEN);
    if (object.id != NO_ID) {
        id(object.id);
        if (text_) line(1);
    }
    Walk walk = {object.data, object.data + object.size, object.pointer_size};
    if (text_) {
        TextSink sink(object);
        if (!walk.go(*object.type, sink)) return BAD_VALUE;
        out_.insert(out_.end(), sink.out.begin(), sink.out.end());
    } else {
        BinarySink sink(object);
        if (!walk.go(*object.type, sink)) return BAD_VALUE;
        sink.flush();
        out_.insert(out_.end(), sink.out.begin(), sink.out.end());
    }
    if (walk.at != walk.end) return BAD_VALUE;
    for (const Child &child : object.children) {
        if (const auto *inner = std::get_if<std::shared_ptr<Object>>(&child)) {
            if (Problem problem = add(**inner, depth + 1)) return problem;
            continue;
        }
        const Reference &to = std::get<Reference>(child);
        if (text_) out_.push_back('{'), out_.push_back(' ');
        else token(OPEN);
        if (!to.name.empty()) name(to.name);
        if (text_) out_.push_back(' ');
        if (to.id != NO_ID) id(to.id);
        if (text_) out_.push_back('}'), line(1);
        else token(CLOSE);
    }
    if (text_) out_.push_back('}'), line(depth ? 1 : 0);
    else token(CLOSE);
    return FINE;
}

std::vector<uint8_t> Writer::file() const
{
    enum : size_t { BLOCK = 32768 };
    const char *start = text_ ? packed_ ? "xof 0303tzip0032" : "xof 0303txt 0032" : packed_ ? "xof 0303bzip0032" : "xof 0303bin 0032";
    std::vector<uint8_t> out(start, start + 16);
    if (!packed_) return out.insert(out.end(), out_.begin(), out_.end()), out;
    BinarySink::append(out, static_cast<uint32_t>(out_.size() + 16));
    for (size_t at = 0; at < out_.size(); at += BLOCK) {
        const size_t size = std::min<size_t>(BLOCK, out_.size() - at);
        z_stream z = {};
        if (deflateInit2(&z, Z_BEST_COMPRESSION, Z_DEFLATED, -15, 9, Z_DEFAULT_STRATEGY) != Z_OK) return {};
        if (at) deflateSetDictionary(&z, &out_[at - BLOCK], BLOCK);
        std::vector<uint8_t> small(deflateBound(&z, size));
        z.next_in = const_cast<Bytef *>(&out_[at]), z.avail_in = static_cast<uInt>(size);
        z.next_out = small.data(), z.avail_out = static_cast<uInt>(small.size());
        const int result = deflate(&z, Z_FINISH);
        small.resize(small.size() - z.avail_out);
        deflateEnd(&z);
        if (result != Z_STREAM_END) return {};
        BinarySink::append(out, static_cast<uint16_t>(size)), BinarySink::append(out, static_cast<uint16_t>(small.size() + 2));
        out.push_back('C'), out.push_back('K');
        out.insert(out.end(), small.begin(), small.end());
    }
    return out;
}

} // namespace xfile
