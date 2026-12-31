// Reads and writes DirectX's .x files: templates, which say how data is laid out, and the data itself. Text, binary, and both compressed.
// Nothing here is Direct3D's or Windows', so whoever needs what is in such a file can use it.
#ifndef KIT_X_FILE_H
#define KIT_X_FILE_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <variant>
#include <vector>

namespace xfile {

// DXFILEERR_ codes, without what makes HRESULTs of them.
enum Problem {
    FINE = 0, BAD_VALUE = 851, BAD_MEMORY = 854, NOT_FOUND = 855, BAD_FILE_TYPE = 861, BAD_VERSION = 862, BAD_FLOAT_SIZE = 863,
    BAD_COMPRESSION = 864, BAD_FILE = 865, PARSE_ERROR = 866, NO_TEMPLATE = 867, BAD_ARRAY_SIZE = 868, BAD_REFERENCE = 869, NO_MORE_OBJECTS = 871
};

using Id = std::array<uint8_t, 16>; // a GUID as it is in memory
constexpr Id NO_ID = {};

enum class Type : uint8_t { WORD16, DWORD32, FLOAT32, FLOAT64, BYTE8, TEXT, WIDE_TEXT, TEMPLATE };
struct Template;
struct Member {
    std::string name;
    Type type = Type::DWORD32;
    std::shared_ptr<const Template> inner; // of a TEMPLATE
    struct Size { uint32_t fixed = 0; int member = -1; }; // a number, or the member before it that has the number
    std::vector<Size> sizes; // of an array, one for each dimension
};
struct Template {
    std::string name;
    Id id = NO_ID;
    std::vector<Member> members;
    int depth = 1; // of templates in templates
    bool empty = true; // no value belongs to it, however often it is there
    struct Allowed { std::string name; Id id = NO_ID; };
    std::vector<Allowed> inside; // what may be in its objects besides
    bool open = false; // anything
};
using Templates = std::unordered_map<std::string, std::shared_ptr<const Template>>; // by name in small letters

struct Object;
struct Reference { std::string name; Id id = NO_ID; };
using Child = std::variant<std::shared_ptr<Object>, Reference>;
struct Object {
    std::shared_ptr<const Template> type;
    std::string name;
    Id id = NO_ID;
    // The members one after the other, with nothing between them. A text is a pointer here, and Files::place says where it goes.
    uint8_t *data = nullptr;
    uint32_t size = 0;
    struct Part { uint32_t start, size; };
    std::vector<Part> parts; // where each member of the template is
    struct Text { uint32_t place; const uint8_t *at; bool wide; };
    std::vector<Text> texts; // each pointer in the data, in order, and the text itself
    size_t pointer_size = sizeof(void *);
    std::vector<uint8_t> own; // the data of one that was made here and not read
    std::deque<std::string> own_texts;
    std::vector<Child> children;
};

// Where the data of a file lies. A program gets pointers into it.
struct Room {
    virtual ~Room() = default;
    virtual uint8_t *take(size_t size) = 0; // aligned to 8 bytes; null when there is none left
    size_t pointer_size = sizeof(void *);
    std::function<uint64_t(const void *)> address = [](const void *at) { return reinterpret_cast<uintptr_t>(at); };
};

class Tokens;
class File {
public:
    File(std::unique_ptr<Room> room, Templates known);
    ~File();
    File(const File &) = delete;
    File &operator=(const File &) = delete;
    Problem open(std::vector<uint8_t> bytes); // reads the header, and unpacks what is compressed
    Problem templates_only(); // reads all of it
    Problem templates_among(); // the same, but skips what is not a template
    // The object at this place of those at the top, which are read as they are asked for. After the last: NO_MORE_OBJECTS. After a
    // damaged one: what is wrong with it.
    Problem at(size_t index, Object **out);
    Object *find(const std::string *name, const Id *id); // anywhere in the file; both have to fit when both are given
    const Templates &templates() const { return templates_; }

private:
    struct Text { size_t place; std::string text; bool wide; };
    struct Values { std::vector<uint8_t> bytes; std::vector<Text> texts; };
    Problem more();
    Problem read_template();
    Problem read_member(Template &whole);
    Problem read_object(std::string_view type, int depth, std::unique_ptr<Object> &out);
    Problem read_values(const Template &type, Values &values, std::vector<Object::Part> *parts);
    Problem read_value(Type type, Values &values, uint32_t *number);
    Problem keep(Object &object, Values &values);
    Object *find_in(Object &object, const std::string *name, const Id *id);

    std::unique_ptr<Room> room_;
    std::unique_ptr<Tokens> tokens_;
    Templates templates_;
    std::deque<std::unique_ptr<Object>> objects_;
    std::vector<uint8_t> bytes_;
    Problem ended_ = FINE;
};

// x_tokens.cpp: checks the 16 bytes at the start, and gives what comes after them.
struct Header { bool binary = false, wide_floats = false; };
Problem unpack(std::vector<uint8_t> &bytes, Header &header);

struct Token {
    enum Kind : uint8_t { END, NAME, TEXT, INTEGER, REAL, ID, OPEN, CLOSE, OPEN_BRACKET, CLOSE_BRACKET, SEPARATOR, BROKEN };
    Kind kind = END;
    std::string_view text; // as it is in the file; empty for a number of a binary one
    int64_t integer = 0;
    double real = 0;
    Id id = NO_ID;
};
class Tokens {
public:
    Tokens(const uint8_t *at, const uint8_t *end, Header header) : at_(at), end_(end), header_(header) {}
    const Token &look() // the next one, which stays the next one
    {
        if (!there_) next_ = header_.binary ? binary() : text(), there_ = true;
        return next_;
    }
    const Token &look_past_separators()
    {
        while (look().kind == Token::SEPARATOR) take();
        return next_;
    }
    void take() { there_ = next_.kind == Token::END || next_.kind == Token::BROKEN; } // nothing comes after those

private:
    Token text();
    Token binary();
    template <class T> bool read(T &out);
    const uint8_t *at_, *end_;
    Header header_;
    Token next_;
    bool there_ = false;
    uint32_t listed_ = 0; // so many numbers of a binary list are still to come
    bool listed_reals_ = false, after_text_ = false;
};

// x_write.cpp
std::shared_ptr<const Template> find_template(const Templates &all, const Id &id);
std::unique_ptr<Object> make_object(std::shared_ptr<const Template> type, std::string name = {}, const Id &id = NO_ID);
void put(Object &object, const void *value, size_t size);
void put(Object &object, uint32_t value);
void put(Object &object, float value);
void put(Object &object, const std::string &value);
// Puts a program's data into the object. `text` gives the text at a pointer of the program's, or null. BAD_VALUE when the data has not the
// size that the template and the counts in it say.
Problem put_data(Object &object, const void *data, size_t size, size_t pointer_size, const std::function<const uint8_t *(uint64_t)> &text);

class Writer {
public:
    Writer(bool text, bool packed) : text_(text), packed_(packed) {}
    void add(const Template &type);
    Problem add(const Object &object); // BAD_VALUE for data that its template does not describe
    std::vector<uint8_t> file() const;

private:
    Problem add(const Object &object, int depth);
    void line(int depth);
    void name(const std::string &text);
    void id(const Id &id);
    void token(uint16_t code);
    bool text_, packed_;
    std::vector<uint8_t> out_;
};

} // namespace xfile

#endif
