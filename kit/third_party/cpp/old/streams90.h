// The streams of Visual C++ 2008, for programs that build stream classes of their own on them. Such a program knows how large the library's
// classes are and the order of their virtual functions, and asks for the rest by name. Sizes and order were read in the code of FreeCAD 0.13 (LGPL):
// its own classes begin 60 bytes into a stream buffer, and its string streams are 136 bytes long. What lies where inside is this library's own.
#pragma once
#include "string71.h" // std::string is laid out as in 2003

namespace std {
class __declspec(dllimport) exception { // of msvcr90.dll
public:
    exception();
    exception(const char *const &);
    exception(const exception &);
    virtual ~exception();
    virtual const char *what() const;
private:
    const char *what_;
    int owned;
};
class locale;

template <> struct char_traits<char> {
    KIT_OLD static void __cdecl assign(char &to, const char &c);
    KIT_OLD static bool __cdecl eq(const char &a, const char &b);
    KIT_OLD static int __cdecl compare(const char *a, const char *b, size_t n);
    KIT_OLD static size_t __cdecl length(const char *s);
    KIT_OLD static char *__cdecl _Copy_s(char *to, size_t room, const char *s, size_t n);
    KIT_OLD static char __cdecl to_char_type(const int &c);
    KIT_OLD static int __cdecl to_int_type(const char &c);
    KIT_OLD static bool __cdecl eq_int_type(const int &a, const int &b);
    KIT_OLD static int __cdecl eof();
    KIT_OLD static int __cdecl not_eof(const int &c);
};
template <> class allocator<unsigned short> { // wchar_t of a program that has it as a number
public:
    KIT_OLD unsigned short *allocate(size_t n);
    KIT_OLD void deallocate(unsigned short *block, size_t n);
};
template <class T> class numeric_limits {};
template <> class numeric_limits<unsigned int> { public: KIT_OLD static unsigned int __cdecl(max)(); };
class _String_base {
public:
    [[noreturn]] KIT_OLD static void __cdecl _Xlen(); // throws length_error
    [[noreturn]] KIT_OLD static void __cdecl _Xran(); // throws out_of_range
};
extern KIT_OLD const long _BADOFF;

template <class State> class fpos {
public:
    fpos(long at = 0) : offset(at), place(0), state(0) {}
    operator long() const { return offset + static_cast<long>(place); }
private:
    long offset;
    long long place;
    State state;
};
static_assert(sizeof(fpos<int>) == 24, "as it goes to seekpos");

class ios_base {
public:
    enum { eofbit = 1, failbit = 2, badbit = 4 };
    enum { skipws = 1, unitbuf = 2, left = 0x40, adjustfield = 0x1c0, dec = 0x200 };
    enum { in = 1, out = 2 };
    enum { beg = 0, cur = 1, end = 2 };
    class failure;
    KIT_OLD bool __thiscall good() const;
    KIT_OLD int __thiscall flags() const;
    KIT_OLD int __thiscall width() const;
    KIT_OLD int __thiscall width(int now); // what it was
    KIT_OLD void __thiscall clear(int state, bool again);
    virtual ~ios_base() {}
protected:
    ios_base() { begin(); }
    __forceinline void begin() { standard = 0, state_ = throws_ = 0, flags_ = skipws | dec, precision_ = 6, width_ = 0, more[0] = more[1] = locale_ = nullptr; }
    unsigned standard;
    int state_, throws_, flags_, precision_, width_;
    void *more[2], *locale_;
};

template <class E, class Tr> class basic_streambuf {
public:
    KIT_OLD virtual ~basic_streambuf();
    KIT_OLD void __thiscall _Lock(); // programs hold it while they write
    KIT_OLD void __thiscall _Unlock();
    KIT_OLD int __thiscall sputc(E c);
    KIT_OLD int __thiscall sputn(const E *s, int n);
    KIT_OLD int __thiscall pubsync();
protected:
    KIT_OLD basic_streambuf();
    KIT_OLD E *__thiscall eback() const;
    KIT_OLD E *__thiscall gptr() const;
    KIT_OLD E *__thiscall egptr() const;
    KIT_OLD E *__thiscall pbase() const;
    KIT_OLD E *__thiscall pptr() const;
    KIT_OLD E *__thiscall epptr() const;
    KIT_OLD void __thiscall gbump(int n);
    KIT_OLD void __thiscall pbump(int n);
    KIT_OLD void __thiscall setg(E *first, E *next, E *last);
    KIT_OLD void __thiscall setp(E *first, E *last);
    KIT_OLD void __thiscall setp(E *first, E *next, E *last);
    KIT_OLD E *__thiscall _Pninc(); // where the next letter goes, and on
    // In the order of a program's tables.
    KIT_OLD virtual int __thiscall overflow(int c = -1);
    KIT_OLD virtual int __thiscall pbackfail(int c = -1);
    KIT_OLD virtual int __thiscall showmanyc();
    KIT_OLD virtual int __thiscall underflow();
    KIT_OLD virtual int __thiscall uflow();
    KIT_OLD virtual int __thiscall xsgetn(E *to, int n);
    KIT_OLD virtual int __thiscall _Xsgetn_s(E *to, size_t room, int n);
    KIT_OLD virtual int __thiscall xsputn(const E *s, int n);
    KIT_OLD virtual fpos<int> __thiscall seekoff(long by, int from, int which = 3);
    KIT_OLD virtual fpos<int> __thiscall seekpos(fpos<int> to, int which = 3);
    KIT_OLD virtual basic_streambuf *__thiscall setbuf(E *room, int n);
    KIT_OLD virtual int __thiscall sync();
    KIT_OLD virtual void __thiscall imbue(const locale &);
private:
    basic_streambuf(const basic_streambuf &);
    int taken(E *to, int n);
    void *section;
    E *first_in, *next_in, *last_in, *first_out, *next_out, *last_out;
    void *more[7];
};
static_assert(sizeof(basic_streambuf<char, char_traits<char>>) == 60, "a program's own members begin there");

template <class E, class Tr> class basic_ostream;
template <class E, class Tr> class basic_ios : public ios_base {
public:
    KIT_OLD void __thiscall clear(int state, bool again);
    KIT_OLD void __thiscall setstate(int more, bool again);
    KIT_OLD basic_streambuf<E, Tr> *__thiscall rdbuf() const;
    KIT_OLD basic_ostream<E, Tr> *__thiscall tie() const;
    KIT_OLD E __thiscall fill() const;
    KIT_OLD virtual ~basic_ios();
protected:
    KIT_OLD basic_ios();
    KIT_OLD void __thiscall init(basic_streambuf<E, Tr> *of, bool standard_one);
private:
    basic_streambuf<E, Tr> *buffer;
    basic_ostream<E, Tr> *tied;
    E fill_;
};
static_assert(sizeof(basic_ios<char, char_traits<char>>) == 52, "a program reserves as much behind its own stream");

template <class E, class Tr> class basic_ostream : virtual public basic_ios<E, Tr> {
public:
    KIT_OLD explicit basic_ostream(basic_streambuf<E, Tr> *of, bool standard_one = false);
    KIT_OLD virtual ~basic_ostream();
    KIT_OLD void __thiscall _Osfx();
    KIT_OLD basic_ostream &__thiscall flush();
    KIT_OLD basic_ostream &__thiscall operator<<(basic_ostream &(__cdecl *what)(basic_ostream &));
};
template <class E, class Tr> class basic_istream : virtual public basic_ios<E, Tr> {
public:
    KIT_OLD explicit basic_istream(basic_streambuf<E, Tr> *of, bool standard_one = false);
    KIT_OLD virtual ~basic_istream();
private:
    int count;
};
template <class E, class Tr> class basic_iostream : public basic_istream<E, Tr>, public basic_ostream<E, Tr> {
public:
    KIT_OLD explicit basic_iostream(basic_streambuf<E, Tr> *of);
    KIT_OLD virtual ~basic_iostream();
};
typedef basic_streambuf<char, char_traits<char>> streambuf;
typedef basic_ostream<char, char_traits<char>> ostream;
typedef basic_iostream<char, char_traits<char>> iostream;
static_assert(sizeof(iostream) == 12 + 52, "the state lies right behind, as the tables of FreeCAD's streams say");
KIT_OLD ostream &__cdecl ends(ostream &);
KIT_OLD ostream &__cdecl endl(ostream &);
template <class Tr> ostream &__cdecl operator<<(basic_ostream<char, Tr> &, const char *);
KIT_OLD bool __cdecl uncaught_exception();
}
