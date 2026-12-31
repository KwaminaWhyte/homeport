// Managed code calls a function of Windows, of a converted DLL or of Burst through a small wrapper that Mono compiles for each signature.
// Mono tells here which one it is, so that every argument is found: the Mac counts whole numbers and numbers with a point apart and packs
// what is on the stack, and Windows gives each argument a place by its number and takes large structures by address.
#include "managed_shapes64.h"

#include <cstring>
#include <dlfcn.h>
#include <mutex>
#include <unordered_map>

namespace {

bool by_value(uint32_t size) { return size == 1 || size == 2 || size == 4 || size == 8; } // for Windows

uint64_t widened(uint64_t value, const ManagedPart &part)
{
    if (part.size >= 8 || !part.size) return value;
    const unsigned spare = 64 - 8 * part.size;
    return part.negative ? static_cast<uint64_t>(static_cast<int64_t>(value << spare) >> spare) : value << spare >> spare;
}

struct Reader {
    const ManagedRegisters &from;
    const unsigned char *rest;
    unsigned whole = 0, points = 0;

    void packed(void *to, size_t size, size_t align)
    {
        rest = reinterpret_cast<const unsigned char *>((reinterpret_cast<uint64_t>(rest) + align - 1) & ~(align - 1));
        std::memcpy(to, rest, size), rest += size;
    }
    uint64_t number(const ManagedPart &part)
    {
        uint64_t value = 0;
        const bool point = part.kind == ManagedPart::POINT;
        unsigned &used = point ? points : whole;
        if (used < 8) value = (point ? from.points : from.whole)[used++];
        else packed(&value, part.size, part.size);
        if (point && part.size == 4) value &= 0xffffffff;
        return point ? value : widened(value, part);
    }
    void structure(const ManagedPart &part, unsigned char *to)
    {
        if (part.points) {
            const size_t each = part.size / part.points;
            if (points + part.points <= 8) {
                for (unsigned i = 0; i < part.points; ++i) std::memcpy(to + i * each, &from.points[points++], each);
            } else points = 8, packed(to, part.size, part.align);
            return;
        }
        const unsigned words = (part.size + 7) / 8;
        if (whole + words <= 8) std::memcpy(to, &from.whole[whole], part.size), whole += words;
        else whole = 8, packed(to, part.size, part.align < 8 ? 8 : part.align);
    }
};

} // namespace

ManagedWords managed_words64(const ManagedShape &shape, const ManagedRegisters &from, const uint64_t *stack)
{
    ManagedWords made;
    const ManagedPart &answer = shape.answer;
    if (answer.kind == ManagedPart::STRUCTURE && !by_value(answer.size)) {
        if (answer.size > 16 && !answer.points) made.answer = from.result;
        else made.copies.emplace_back((answer.size + 7) / 8), made.answer = reinterpret_cast<uint64_t>(made.copies.back().data());
        made.words.push_back(made.answer);
    }
    Reader reader{from, reinterpret_cast<const unsigned char *>(stack)};
    static const ManagedPart address{ManagedPart::WHOLE, 8};
    for (const ManagedPart &part : shape.parts) {
        if (part.kind != ManagedPart::STRUCTURE) made.words.push_back(reader.number(part));
        else if (part.size > 16 && !part.points) made.words.push_back(reader.number(address)); // the Mac gives the address of a copy as well
        else {
            std::vector<uint64_t> copy((part.size + 7) / 8);
            reader.structure(part, reinterpret_cast<unsigned char *>(copy.data()));
            if (by_value(part.size)) made.words.push_back(copy[0]);
            else made.copies.push_back(std::move(copy)), made.words.push_back(reinterpret_cast<uint64_t>(made.copies.back().data()));
        }
    }
    return made;
}

void managed_answer64(const ManagedShape &shape, const ManagedWords &given, uint64_t whole, uint64_t point, ManagedRegisters &to)
{
    const ManagedPart &answer = shape.answer;
    if (answer.kind == ManagedPart::POINT) to.points[0] = point;
    else if (answer.kind == ManagedPart::WHOLE) to.whole[0] = widened(whole, answer);
    else if (answer.kind == ManagedPart::STRUCTURE && !(answer.size > 16 && !answer.points)) {
        uint64_t bytes[4] = {whole};
        if (!by_value(answer.size)) std::memcpy(bytes, reinterpret_cast<const void *>(given.answer), answer.size);
        if (!answer.points) std::memcpy(to.whole, bytes, 16);
        const size_t each = answer.points ? answer.size / answer.points : 0;
        for (unsigned i = 0; i < answer.points; ++i) to.points[i] = 0, std::memcpy(&to.points[i], reinterpret_cast<unsigned char *>(bytes) + i * each, each);
    }
}

// -- Asking Mono -----------------------------------------------------------------------------------------------------------

namespace {

// Mono's library is open to all when managed code runs (bridge64_mono.cpp). Its names for the kinds of types are those of ECMA-335.
template<class F> F *of_mono(const char *name) { return reinterpret_cast<F *>(dlsym(RTLD_DEFAULT, name)); }
#define MONO(answer, name, ...) static auto *const name = of_mono<answer(__VA_ARGS__)>(#name)

bool is_static_field(void *field)
{
    MONO(uint32_t, mono_field_get_flags, void *);
    return mono_field_get_flags(field) & 0x10;
}

// Whether a structure is made of numbers with a point alone, all of one size, and how many.
bool only_points(void *type, uint32_t &each, unsigned &count, int depth = 0)
{
    MONO(void *, mono_type_get_underlying_type, void *);
    MONO(int, mono_type_get_type, void *);
    MONO(void *, mono_class_from_mono_type, void *);
    MONO(void *, mono_class_get_fields, void *, void **);
    MONO(void *, mono_field_get_type, void *);
    type = mono_type_get_underlying_type(type);
    const int kind = mono_type_get_type(type);
    if (kind == 0x0c || kind == 0x0d) {
        const uint32_t size = kind == 0x0c ? 4 : 8;
        if (each && each != size) return false;
        each = size;
        return ++count <= 4;
    }
    if ((kind != 0x11 && kind != 0x15) || depth > 8) return false;
    void *place = nullptr;
    void *const structure = mono_class_from_mono_type(type);
    while (void *field = mono_class_get_fields(structure, &place)) {
        if (!is_static_field(field) && !only_points(mono_field_get_type(field), each, count, depth + 1)) return false;
    }
    return count > 0;
}

ManagedPart part_of(void *type)
{
    using P = ManagedPart;
    MONO(int, mono_type_is_byref, void *);
    MONO(void *, mono_type_get_underlying_type, void *);
    MONO(int, mono_type_get_type, void *);
    MONO(void *, mono_class_from_mono_type, void *);
    MONO(int, mono_class_value_size, void *, uint32_t *);
    MONO(int, mono_class_is_valuetype, void *);
    MONO(const char *, mono_class_get_name, void *);
    const P pointer{P::WHOLE, 8};
    if (mono_type_is_byref(type)) return pointer;
    type = mono_type_get_underlying_type(type); // of an enumeration
    switch (mono_type_get_type(type)) {
    case 0x01: return {};
    case 0x02: return {P::WHOLE, 4};            // managed code hands a truth value over as Windows' BOOL
    case 0x03: return {P::WHOLE, 2};
    case 0x04: return {P::WHOLE, 1, 0, 8, true};
    case 0x05: return {P::WHOLE, 1};
    case 0x06: return {P::WHOLE, 2, 0, 8, true};
    case 0x07: return {P::WHOLE, 2};
    case 0x08: return {P::WHOLE, 4, 0, 8, true};
    case 0x09: return {P::WHOLE, 4};
    case 0x0c: return {P::POINT, 4};
    case 0x0d: return {P::POINT, 8};
    case 0x11: case 0x15: break;
    default: return pointer;
    }
    void *const structure = mono_class_from_mono_type(type);
    if (!mono_class_is_valuetype(structure) || !std::strcmp(mono_class_get_name(structure), "HandleRef")) return pointer; // that one is its handle
    uint32_t align = 0, each = 0;
    unsigned count = 0;
    P part{P::STRUCTURE, static_cast<uint32_t>(mono_class_value_size(structure, &align))};
    if (only_points(type, each, count) && each * count == part.size) part.points = static_cast<uint8_t>(count);
    part.align = static_cast<uint8_t>(align ? align : 8);
    return part;
}

ManagedShape *asked_of_mono(uint64_t back)
{
    MONO(void *, mono_domain_get, void);
    MONO(void *, mono_jit_info_table_find, void *, void *);
    MONO(void *, mono_jit_info_get_method, void *);
    MONO(const char *, mono_method_get_name, void *);
    MONO(void *, mono_method_signature, void *);
    MONO(void *, mono_signature_get_params, void *, void **);
    MONO(void *, mono_signature_get_return_type, void *);
    if (!mono_domain_get || !mono_jit_info_table_find || !mono_domain_get()) return nullptr;
    void *const info = mono_jit_info_table_find(mono_domain_get(), reinterpret_cast<void *>(back));
    void *const method = info ? mono_jit_info_get_method(info) : nullptr;
    void *const signature = method ? mono_method_signature(method) : nullptr;
    if (!signature) return nullptr;
    auto *shape = new ManagedShape;
    shape->answer = part_of(mono_signature_get_return_type(signature));
    void *place = nullptr;
    while (void *type = mono_signature_get_params(signature, &place)) shape->parts.push_back(part_of(type));
    // The wrapper for a call through a pointer has that pointer in front.
    if (!std::strncmp(mono_method_get_name(method), "wrapper_native_indirect", 23) && !shape->parts.empty()) shape->parts.erase(shape->parts.begin());
    return shape;
}

} // namespace

const ManagedShape *managed_shape_at64(uint64_t back)
{
    static std::mutex &one = *new std::mutex; // never destroyed: Mono's threads run while the program ends
    static auto &known = *new std::unordered_map<uint64_t, const ManagedShape *>;
    static thread_local uint64_t last_back;
    static thread_local const ManagedShape *last;
    if (back == last_back && back) return last;
    const std::lock_guard<std::mutex> hold(one);
    const auto [found, fresh] = known.try_emplace(back, nullptr);
    if (fresh) found->second = asked_of_mono(back);
    return last_back = back, last = found->second;
}
