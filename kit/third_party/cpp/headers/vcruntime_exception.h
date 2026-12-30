// Our own, for building the C++ library.
#pragma once
#include "eh.h"
#include "corecrt_malloc.h"
struct __std_exception_data { const char *_What; bool _DoFree; };
extern "C" {
_VCRTIMP void __cdecl __std_exception_copy(const __std_exception_data *, __std_exception_data *);
_VCRTIMP void __cdecl __std_exception_destroy(__std_exception_data *);
_VCRTIMP int __cdecl __uncaught_exceptions(void);
_VCRTIMP bool __cdecl __uncaught_exception(void);
}
namespace std {
class exception {
public:
    exception() noexcept : _Data() {}
    explicit exception(const char *const _Message) noexcept : _Data() { const __std_exception_data from = {_Message, true}; __std_exception_copy(&from, &_Data); }
    exception(const char *const _Message, int) noexcept : _Data() { _Data._What = _Message; }
    exception(const exception &other) noexcept : _Data() { __std_exception_copy(&other._Data, &_Data); }
    exception &operator=(const exception &other) noexcept { if (this != &other) { __std_exception_destroy(&_Data); __std_exception_copy(&other._Data, &_Data); } return *this; }
    virtual ~exception() noexcept { __std_exception_destroy(&_Data); }
    [[nodiscard]] virtual const char *what() const { return _Data._What ? _Data._What : "Unknown exception"; }
private:
    __std_exception_data _Data;
};
class bad_exception : public exception { public: bad_exception() noexcept : exception("bad exception", 1) {} };
class bad_alloc : public exception {
public:
    bad_alloc() noexcept : exception("bad allocation", 1) {}
private:
    friend class bad_array_new_length;
    bad_alloc(const char *const _Message) noexcept : exception(_Message, 1) {}
};
class bad_array_new_length : public bad_alloc { public: bad_array_new_length() noexcept : bad_alloc("bad array new length") {} };
}
