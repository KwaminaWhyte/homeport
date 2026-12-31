#include "x_file.h"

#include <algorithm>
#include <cctype>
#include <cstring>

namespace xfile {

namespace {

enum : int { DEEPEST_TEMPLATE = 32, DEEPEST_OBJECT = 512 }; // more than any skeleton needs, less than a thread's stack has

std::string small(std::string_view text)
{
    std::string out(text);
    for (char &c : out) c = static_cast<char>(std::tolower(static_cast<uint8_t>(c)));
    return out;
}
bool same(std::string_view a, std::string_view b) { return a.size() == b.size() && small(a) == small(b); }

bool plain_type(std::string_view name, Type &out)
{
    static constexpr struct { std::string_view name; Type type; } TYPES[] = {
        {"DWORD", Type::DWORD32}, {"FLOAT", Type::FLOAT32}, {"WORD", Type::WORD16}, {"STRING", Type::TEXT}, {"UCHAR", Type::BYTE8}, {"DOUBLE", Type::FLOAT64}, {"CHAR", Type::BYTE8},
        {"BYTE", Type::BYTE8}, {"SWORD", Type::WORD16}, {"SDWORD", Type::DWORD32}, {"LPSTR", Type::TEXT}, {"CSTRING", Type::TEXT}, {"UNICODE", Type::WIDE_TEXT}};
    for (const auto &one : TYPES) if (same(name, one.name)) return out = one.type, true;
    return false;
}

template <class T> void append(std::vector<uint8_t> &bytes, T value)
{
    const size_t at = bytes.size();
    bytes.resize(at + sizeof value);
    std::memcpy(&bytes[at], &value, sizeof value);
}

} // namespace

File::File(std::unique_ptr<Room> room, Templates known) : room_(std::move(room)), templates_(std::move(known)) {}
File::~File() = default;

Problem File::open(std::vector<uint8_t> bytes)
{
    Header header;
    bytes_ = std::move(bytes);
    if (Problem problem = unpack(bytes_, header)) return problem;
    tokens_ = std::make_unique<Tokens>(bytes_.data(), bytes_.data() + bytes_.size() - 1, header); // without the zero after the end
    return FINE;
}

Problem File::templates_only()
{
    for (;;) {
        const Token next = tokens_->look_past_separators();
        if (next.kind == Token::END) return FINE;
        if (next.kind != Token::NAME || !same(next.text, "template")) return PARSE_ERROR;
        if (Problem problem = read_template()) return problem;
    }
}

Problem File::templates_among()
{
    for (int depth = 0;; tokens_->take()) {
        const Token next = tokens_->look();
        if (next.kind == Token::END) return depth ? PARSE_ERROR : FINE;
        if (next.kind == Token::BROKEN) return PARSE_ERROR;
        while (!depth && tokens_->look().kind == Token::NAME && same(tokens_->look().text, "template")) if (Problem problem = read_template()) return problem;
        depth += tokens_->look().kind == Token::OPEN ? 1 : tokens_->look().kind == Token::CLOSE ? -1 : 0;
    }
}

Problem File::at(size_t index, Object **out)
{
    while (index >= objects_.size()) if (Problem problem = more()) return problem;
    return *out = objects_[index].get(), FINE;
}

Object *File::find(const std::string *name, const Id *id)
{
    Object *object = nullptr;
    for (size_t i = 0; at(i, &object) == FINE; ++i) if (Object *found = find_in(*object, name, id)) return found;
    return nullptr;
}

Object *File::find_in(Object &object, const std::string *name, const Id *id)
{
    if ((!name || object.name == *name) && (!id || object.id == *id)) return &object;
    for (Child &child : object.children) {
        if (auto *inner = std::get_if<std::shared_ptr<Object>>(&child)) if (Object *found = find_in(**inner, name, id)) return found;
    }
    return nullptr;
}

// The next object at the top, and the templates before it.
Problem File::more()
{
    while (!ended_) {
        const Token next = tokens_->look_past_separators();
        if (next.kind == Token::END) ended_ = NO_MORE_OBJECTS;
        else if (next.kind != Token::NAME) ended_ = PARSE_ERROR;
        else if (same(next.text, "template")) ended_ = read_template();
        else {
            std::unique_ptr<Object> object;
            tokens_->take();
            if ((ended_ = read_object(next.text, 1, object)) == FINE) return objects_.push_back(std::move(object)), FINE;
        }
    }
    return ended_;
}

// template Name { <GUID> member; member; [restrictions] }. What may be inside an object is not checked: programs skip what they do not know.
Problem File::read_template()
{
    auto made = std::make_shared<Template>();
    tokens_->take(); // the word template
    if (tokens_->look().kind != Token::NAME) return PARSE_ERROR;
    made->name = tokens_->look().text;
    tokens_->take();
    if (tokens_->look().kind != Token::OPEN) return PARSE_ERROR;
    tokens_->take();
    if (tokens_->look().kind == Token::ID) made->id = tokens_->look().id, tokens_->take();
    for (;;) {
        const Token next = tokens_->look_past_separators();
        if (next.kind == Token::CLOSE) break;
        if (next.kind == Token::OPEN_BRACKET) {
            do {
                tokens_->take();
                const Token &one = tokens_->look();
                if (one.kind == Token::END || one.kind == Token::BROKEN) return PARSE_ERROR;
                if (one.kind == Token::NAME && one.text[0] == '.') made->open = true;
                else if (one.kind == Token::NAME) made->inside.push_back({std::string(one.text)});
                else if (one.kind == Token::ID && !made->inside.empty()) made->inside.back().id = one.id;
            } while (tokens_->look().kind != Token::CLOSE_BRACKET);
            tokens_->take();
        } else if (next.kind != Token::NAME) return PARSE_ERROR;
        else if (Problem problem = read_member(*made)) return problem;
    }
    tokens_->take();
    templates_[small(made->name)] = std::move(made);
    return FINE;
}

Problem File::read_member(Template &whole)
{
    Member member;
    const bool array = same(tokens_->look().text, "array");
    if (array) tokens_->take();
    if (tokens_->look().kind != Token::NAME) return PARSE_ERROR;
    if (!plain_type(tokens_->look().text, member.type)) {
        const auto found = templates_.find(small(tokens_->look().text));
        if (found == templates_.end()) return NO_TEMPLATE;
        member.type = Type::TEMPLATE, member.inner = found->second;
        whole.depth = std::max(whole.depth, member.inner->depth + 1);
        if (whole.depth > DEEPEST_TEMPLATE) return PARSE_ERROR;
    }
    tokens_->take();
    if (tokens_->look().kind == Token::NAME) member.name = tokens_->look().text, tokens_->take();
    bool none = member.type == Type::TEMPLATE && member.inner->empty;
    while (array && tokens_->look().kind == Token::OPEN_BRACKET) {
        tokens_->take();
        const Token &size = tokens_->look();
        Member::Size one;
        if (size.kind == Token::INTEGER && size.integer >= 0 && size.integer <= UINT32_MAX) one.fixed = static_cast<uint32_t>(size.integer), none |= !one.fixed;
        else if (size.kind == Token::NAME) {
            for (size_t i = 0; i < whole.members.size(); ++i) if (same(whole.members[i].name, size.text)) one.member = static_cast<int>(i);
            if (one.member < 0) return BAD_ARRAY_SIZE;
            const Member &count = whole.members[static_cast<size_t>(one.member)];
            if (!count.sizes.empty() || (count.type != Type::DWORD32 && count.type != Type::WORD16 && count.type != Type::BYTE8)) return BAD_ARRAY_SIZE;
        } else return PARSE_ERROR;
        tokens_->take();
        if (tokens_->look().kind != Token::CLOSE_BRACKET) return PARSE_ERROR;
        tokens_->take();
        member.sizes.push_back(one);
    }
    if (array && member.sizes.empty()) return PARSE_ERROR;
    if (tokens_->look().kind != Token::SEPARATOR && tokens_->look().kind != Token::CLOSE) return PARSE_ERROR;
    whole.empty &= none;
    whole.members.push_back(std::move(member));
    return FINE;
}

// Type name { <GUID> values; objects; { reference } }. The type has been read.
Problem File::read_object(std::string_view type, int depth, std::unique_ptr<Object> &out)
{
    const auto found = templates_.find(small(type));
    if (found == templates_.end()) return NO_TEMPLATE;
    if (depth > DEEPEST_OBJECT) return PARSE_ERROR;
    auto object = std::make_unique<Object>();
    object->type = found->second;
    // A name may be all digits.
    const auto is_name = [](const Token &token) { return token.kind == Token::NAME || (!token.text.empty() && (token.kind == Token::INTEGER || token.kind == Token::REAL)); };
    if (is_name(tokens_->look())) object->name = tokens_->look().text, tokens_->take();
    if (tokens_->look().kind != Token::OPEN) return PARSE_ERROR;
    tokens_->take();
    if (tokens_->look().kind == Token::ID) object->id = tokens_->look().id, tokens_->take();
    {
        Values values;
        if (Problem problem = read_values(*object->type, values, &object->parts)) return problem;
        if (Problem problem = keep(*object, values)) return problem;
    }
    for (;;) {
        const Token next = tokens_->look_past_separators();
        if (next.kind == Token::CLOSE) break;
        if (next.kind != Token::OPEN && next.kind != Token::NAME) return PARSE_ERROR;
        tokens_->take();
        if (next.kind == Token::NAME) {
            std::unique_ptr<Object> child;
            if (Problem problem = read_object(next.text, depth + 1, child)) return problem;
            object->children.emplace_back(std::move(child));
            continue;
        }
        Reference reference;
        if (is_name(tokens_->look_past_separators())) reference.name = tokens_->look().text, tokens_->take();
        if (tokens_->look_past_separators().kind == Token::ID) reference.id = tokens_->look().id, tokens_->take();
        if (tokens_->look_past_separators().kind != Token::CLOSE || (reference.name.empty() && reference.id == NO_ID)) return BAD_REFERENCE;
        tokens_->take();
        object->children.emplace_back(std::move(reference));
    }
    tokens_->take();
    out = std::move(object);
    return FINE;
}

Problem File::read_values(const Template &type, Values &values, std::vector<Object::Part> *parts)
{
    std::vector<uint32_t> numbers(type.members.size()); // for the sizes of arrays
    for (size_t i = 0; i < type.members.size(); ++i) {
        const Member &member = type.members[i];
        const size_t start = values.bytes.size();
        uint64_t count = 1;
        for (const Member::Size &size : member.sizes) {
            const uint64_t one = size.member < 0 ? size.fixed : numbers[static_cast<size_t>(size.member)];
            if (one && count > UINT32_MAX / one) return BAD_ARRAY_SIZE;
            count *= one;
        }
        if (member.type == Type::TEMPLATE && member.inner->empty) count = 0; // nothing in the file would end it
        for (; count; --count) {
            if (Problem problem = member.type == Type::TEMPLATE ? read_values(*member.inner, values, nullptr) : read_value(member.type, values, &numbers[i])) return problem;
        }
        if (values.bytes.size() > INT32_MAX) return BAD_MEMORY;
        if (parts) parts->push_back({static_cast<uint32_t>(start), static_cast<uint32_t>(values.bytes.size() - start)});
    }
    return FINE;
}

Problem File::read_value(Type type, Values &values, uint32_t *number)
{
    const Token &token = tokens_->look_past_separators();
    if (type == Type::TEXT || type == Type::WIDE_TEXT) {
        if (token.kind != Token::TEXT) return PARSE_ERROR;
        values.texts.push_back({values.bytes.size(), std::string(token.text), type == Type::WIDE_TEXT});
        values.bytes.resize(values.bytes.size() + room_->pointer_size);
        return tokens_->take(), FINE;
    }
    if (token.kind != Token::INTEGER && token.kind != Token::REAL) return PARSE_ERROR;
    const double real = token.kind == Token::REAL ? token.real : static_cast<double>(token.integer);
    if (type == Type::FLOAT32) append(values.bytes, static_cast<float>(real));
    else if (type == Type::FLOAT64) append(values.bytes, real);
    else {
        if (!(real >= INT32_MIN && real <= UINT32_MAX)) return PARSE_ERROR;
        *number = static_cast<uint32_t>(static_cast<int64_t>(real));
        if (type == Type::DWORD32) append(values.bytes, *number);
        else if (type == Type::WORD16) append(values.bytes, static_cast<uint16_t>(*number)), *number &= 0xffff;
        else append(values.bytes, static_cast<uint8_t>(*number)), *number &= 0xff;
    }
    return tokens_->take(), FINE;
}

Problem File::keep(Object &object, Values &values)
{
    size_t size = values.bytes.size() + 1; // each object has a place of its own, even one without data
    for (const Text &text : values.texts) size += (text.text.size() + 1) * (text.wide ? 2 : 1) + 1;
    object.data = room_->take(size);
    if (!object.data) return BAD_MEMORY;
    object.size = static_cast<uint32_t>(values.bytes.size());
    object.pointer_size = room_->pointer_size;
    uint8_t *next = object.data + object.size;
    for (const Text &text : values.texts) {
        if (text.wide) next += (next - object.data) & 1;
        const uint64_t address = room_->address(next);
        std::memcpy(&values.bytes[text.place], &address, room_->pointer_size); // the low half comes first
        object.texts.push_back({static_cast<uint32_t>(text.place), next, text.wide});
        for (char c : text.text) {
            *next++ = static_cast<uint8_t>(c);
            if (text.wide) *next++ = 0;
        }
        *next++ = 0;
        if (text.wide) *next++ = 0;
    }
    if (object.size) std::memcpy(object.data, values.bytes.data(), object.size);
    return FINE;
}

} // namespace xfile
