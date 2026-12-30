// Our own, for building the C++ library.
#pragma once
#include "vcruntime_exception.h"
struct __std_type_info_data { const char *_UndecoratedName; const char _DecoratedName[1]; };
struct __type_info_node { void *memory; __type_info_node *next; };
extern __type_info_node __type_info_root_node;
extern "C" {
_VCRTIMP int __cdecl __std_type_info_compare(const __std_type_info_data *, const __std_type_info_data *);
_VCRTIMP size_t __cdecl __std_type_info_hash(const __std_type_info_data *);
_VCRTIMP const char *__cdecl __std_type_info_name(__std_type_info_data *, __type_info_node *);
}
class type_info {
public:
    type_info(const type_info &) = delete;
    type_info &operator=(const type_info &) = delete;
    size_t hash_code() const noexcept { return __std_type_info_hash(&_Data); }
    bool operator==(const type_info &other) const noexcept { return !__std_type_info_compare(&_Data, &other._Data); }
    bool operator!=(const type_info &other) const noexcept { return __std_type_info_compare(&_Data, &other._Data) != 0; }
    bool before(const type_info &other) const noexcept { return __std_type_info_compare(&_Data, &other._Data) < 0; }
    const char *name() const noexcept { return __std_type_info_name(&_Data, &__type_info_root_node); }
    const char *raw_name() const noexcept { return _Data._DecoratedName; }
    virtual ~type_info() noexcept;
private:
    mutable __std_type_info_data _Data;
};
namespace std {
using ::type_info;
class bad_cast : public exception {
public:
    bad_cast() noexcept : exception("bad cast", 1) {}
    static bad_cast __construct_from_string_literal(const char *const _Message) noexcept { return bad_cast(_Message, 1); }
private:
    bad_cast(const char *const _Message, int) noexcept : exception(_Message, 1) {}
};
class bad_typeid : public exception {
public:
    bad_typeid() noexcept : exception("bad typeid", 1) {}
private:
    friend class __non_rtti_object;
    bad_typeid(const char *const _Message, int) noexcept : exception(_Message, 1) {}
};
class __non_rtti_object : public bad_typeid { __non_rtti_object(const char *const _Message, int) noexcept : bad_typeid(_Message, 1) {} };
}
