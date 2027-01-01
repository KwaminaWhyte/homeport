// The C++ library of Visual C++ 2008, for 32-bit programs: std::string, and the streams as far as a program needs them that brings a stream
// buffer of its own. Written from the C++ standard of 2003 and Microsoft's documentation; streams90.h says where the sizes come from.
#include "streams90.h"
extern "C" {
#define KIT_C __declspec(dllimport)
KIT_C bool __cdecl __uncaught_exception();
KIT_C void __stdcall InitializeCriticalSection(void *);
KIT_C void __stdcall DeleteCriticalSection(void *);
KIT_C void __stdcall EnterCriticalSection(void *);
KIT_C void __stdcall LeaveCriticalSection(void *);
}
void __cdecl operator delete[](void *block, size_t) noexcept { free(block); } // the tables of virtual functions ask for it

// -- Exceptions: programs catch them by these names ------------------------------------------------------------------------------------------
namespace std {
class bad_alloc : public exception { public: bad_alloc() : exception("bad allocation") {} };
class logic_error : public exception {
public:
    explicit logic_error(const string &text) : what_(text) {}
    const char *what() const override { return what_.c_str(); }
private:
    string what_;
};
class out_of_range : public logic_error { public: explicit out_of_range(const string &text) : logic_error(text) {} };
class length_error : public logic_error { public: explicit length_error(const string &text) : logic_error(text) {} };
class runtime_error : public exception {
public:
    explicit runtime_error(const string &text) : what_(text) {}
    const char *what() const override { return what_.c_str(); }
private:
    string what_;
};
class ios_base::failure : public runtime_error { public: explicit failure(const string &text) : runtime_error(text) {} };
void _Nomemory() { throw bad_alloc(); }
void wrong_place() { throw out_of_range("invalid string position"); }
void too_long() { throw length_error("string too long"); }
void _String_base::_Xran() { wrong_place(); }
void _String_base::_Xlen() { too_long(); }
bool uncaught_exception() { return __uncaught_exception(); }

// -- std::string and what it is made of --------------------------------------------------------------------------------------------------------
void char_traits<char>::assign(char &to, const char &c) { to = c; }
bool char_traits<char>::eq(const char &a, const char &b) { return a == b; }
int char_traits<char>::compare(const char *a, const char *b, size_t n) { return memcmp(a, b, n); }
size_t char_traits<char>::length(const char *s) { return strlen(s); }
char *char_traits<char>::_Copy_s(char *to, size_t room, const char *s, size_t n) { return static_cast<char *>(memcpy(to, s, n < room ? n : room)); }
char char_traits<char>::to_char_type(const int &c) { return static_cast<char>(c); }
int char_traits<char>::to_int_type(const char &c) { return static_cast<unsigned char>(c); }
bool char_traits<char>::eq_int_type(const int &a, const int &b) { return a == b; }
int char_traits<char>::eof() { return -1; }
int char_traits<char>::not_eof(const int &c) { return c == -1 ? 0 : c; }
unsigned short *allocator<unsigned short>::allocate(size_t n)
{
    void *const block = n <= ~0u / 2 ? malloc(n ? 2 * n : 1) : nullptr;
    if (!block) _Nomemory();
    return static_cast<unsigned short *>(block);
}
void allocator<unsigned short>::deallocate(unsigned short *block, size_t) { free(block); }
unsigned int(numeric_limits<unsigned int>::max)() { return ~0u; }
template class KIT_OLD basic_string<char, char_traits<char>, allocator<char>>;
#define KIT_EXPORTED(op) \
    template KIT_OLD bool __cdecl operator op(const string &, const string &); \
    template KIT_OLD bool __cdecl operator op(const char *, const string &); \
    template KIT_OLD bool __cdecl operator op(const string &, const char *);
KIT_EXPORTED(==) KIT_EXPORTED(!=) KIT_EXPORTED(<) KIT_EXPORTED(>) KIT_EXPORTED(<=) KIT_EXPORTED(>=)

// -- The buffer --------------------------------------------------------------------------------------------------------------------------------
const long _BADOFF = -1;
#define KIT_BUFFER(type) template <class E, class Tr> type basic_streambuf<E, Tr>
KIT_BUFFER()::basic_streambuf() : section(malloc(24)), first_in(), next_in(), last_in(), first_out(), next_out(), last_out(), more()
{
    if (!section) _Nomemory();
    InitializeCriticalSection(section);
}
KIT_BUFFER()::~basic_streambuf() { DeleteCriticalSection(section), free(section); }
KIT_BUFFER(void)::_Lock() { EnterCriticalSection(section); }
KIT_BUFFER(void)::_Unlock() { LeaveCriticalSection(section); }
KIT_BUFFER(E *)::eback() const { return first_in; }
KIT_BUFFER(E *)::gptr() const { return next_in; }
KIT_BUFFER(E *)::egptr() const { return last_in; }
KIT_BUFFER(E *)::pbase() const { return first_out; }
KIT_BUFFER(E *)::pptr() const { return next_out; }
KIT_BUFFER(E *)::epptr() const { return last_out; }
KIT_BUFFER(void)::gbump(int n) { next_in += n; }
KIT_BUFFER(void)::pbump(int n) { next_out += n; }
KIT_BUFFER(void)::setg(E *first, E *next, E *last) { first_in = first, next_in = next, last_in = last; }
KIT_BUFFER(void)::setp(E *first, E *last) { first_out = next_out = first, last_out = last; }
KIT_BUFFER(void)::setp(E *first, E *next, E *last) { first_out = first, next_out = next, last_out = last; }
KIT_BUFFER(E *)::_Pninc() { return next_out++; }
KIT_BUFFER(int)::sputc(E c) { return next_out < last_out ? Tr::to_int_type(*next_out++ = c) : overflow(Tr::to_int_type(c)); }
KIT_BUFFER(int)::sputn(const E *s, int n) { return xsputn(s, n); }
KIT_BUFFER(int)::pubsync() { return sync(); }
KIT_BUFFER(int)::overflow(int) { return -1; }
KIT_BUFFER(int)::pbackfail(int) { return -1; }
KIT_BUFFER(int)::showmanyc() { return 0; }
KIT_BUFFER(int)::underflow() { return -1; }
KIT_BUFFER(int)::uflow() { return underflow() == -1 ? -1 : Tr::to_int_type(*next_in++); }
KIT_BUFFER(int)::taken(E *to, int n)
{
    int done = 0;
    while (done < n) {
        int part = static_cast<int>(last_in - next_in);
        if (part > 0) {
            if (part > n - done) part = n - done;
            memcpy(to + done, next_in, static_cast<size_t>(part)), next_in += part, done += part;
        } else {
            const int c = uflow();
            if (c == -1) break;
            to[done++] = static_cast<E>(c);
        }
    }
    return done;
}
KIT_BUFFER(int)::xsgetn(E *to, int n) { return taken(to, n); }
KIT_BUFFER(int)::_Xsgetn_s(E *to, size_t room, int n) { return taken(to, n > 0 && static_cast<size_t>(n) > room ? static_cast<int>(room) : n); }
KIT_BUFFER(int)::xsputn(const E *s, int n)
{
    int done = 0;
    while (done < n) {
        int part = static_cast<int>(last_out - next_out);
        if (part > 0) {
            if (part > n - done) part = n - done;
            memcpy(next_out, s + done, static_cast<size_t>(part)), next_out += part, done += part;
        } else if (overflow(Tr::to_int_type(s[done])) == -1) break;
        else ++done;
    }
    return done;
}
KIT_BUFFER(fpos<int>)::seekoff(long, int, int) { return _BADOFF; }
KIT_BUFFER(fpos<int>)::seekpos(fpos<int>, int) { return _BADOFF; }
template <class E, class Tr> basic_streambuf<E, Tr> *basic_streambuf<E, Tr>::setbuf(E *, int) { return this; }
KIT_BUFFER(int)::sync() { return 0; }
KIT_BUFFER(void)::imbue(const locale &) {}

// -- The state ---------------------------------------------------------------------------------------------------------------------------------
bool ios_base::good() const { return !state_; }
int ios_base::flags() const { return flags_; }
int ios_base::width() const { return width_; }
int ios_base::width(int now)
{
    const int before = width_;
    return width_ = now, before;
}
void ios_base::clear(int now, bool again)
{
    state_ = now & (eofbit | failbit | badbit);
    const int wrong = state_ & throws_;
    if (!wrong) return;
    if (again) throw;
    throw failure(wrong & badbit ? "ios_base::badbit set" : wrong & failbit ? "ios_base::failbit set" : "ios_base::eofbit set");
}
#define KIT_IOS(type) template <class E, class Tr> type basic_ios<E, Tr>
KIT_IOS()::basic_ios() : buffer(nullptr), tied(nullptr), fill_(' ') {}
KIT_IOS()::~basic_ios() {}
// Each part of an iostream does this, so it must not matter how often. A program may have made this part itself, and then only this fills it in.
KIT_IOS(void)::init(basic_streambuf<E, Tr> *of, bool) { this->begin(), buffer = of, tied = nullptr, fill_ = ' ', this->state_ = of ? 0 : ios_base::badbit; }
KIT_IOS(void)::clear(int now, bool again) { ios_base::clear(buffer ? now : now | ios_base::badbit, again); }
KIT_IOS(void)::setstate(int more, bool again) { if (more) clear(this->state_ | more, again); }
template <class E, class Tr> basic_streambuf<E, Tr> *basic_ios<E, Tr>::rdbuf() const { return buffer; }
template <class E, class Tr> basic_ostream<E, Tr> *basic_ios<E, Tr>::tie() const { return tied; }
KIT_IOS(E)::fill() const { return fill_; }

// -- Streams -----------------------------------------------------------------------------------------------------------------------------------
// What a stream does before and after it writes: hold the buffer, write out what the tied stream still has, and see that all is well.
template <class E, class Tr> struct Turn {
    explicit Turn(basic_ostream<E, Tr> &of) : stream(of)
    {
        if (stream.rdbuf()) stream.rdbuf()->_Lock();
        if (stream.good() && stream.tie()) stream.tie()->flush();
        good = stream.good();
    }
    ~Turn() { if (stream.rdbuf()) stream.rdbuf()->_Unlock(); }
    basic_ostream<E, Tr> &stream;
    bool good;
};
template <class E, class Tr> basic_ostream<E, Tr>::basic_ostream(basic_streambuf<E, Tr> *of, bool standard_one) { this->init(of, standard_one); }
template <class E, class Tr> basic_ostream<E, Tr>::~basic_ostream() {}
template <class E, class Tr> void basic_ostream<E, Tr>::_Osfx()
{
    if ((this->flags() & ios_base::unitbuf) && this->rdbuf() && this->rdbuf()->pubsync() == -1) this->setstate(ios_base::badbit, false);
}
template <class E, class Tr> basic_ostream<E, Tr> &basic_ostream<E, Tr>::flush()
{
    if (this->good() && this->rdbuf()->pubsync() == -1) this->setstate(ios_base::badbit, false);
    return *this;
}
template <class E, class Tr> basic_ostream<E, Tr> &basic_ostream<E, Tr>::operator<<(basic_ostream &(__cdecl *what)(basic_ostream &)) { return what(*this); }
template <class E, class Tr> basic_istream<E, Tr>::basic_istream(basic_streambuf<E, Tr> *of, bool standard_one) : count(0) { this->init(of, standard_one); }
template <class E, class Tr> basic_istream<E, Tr>::~basic_istream() {}
template <class E, class Tr> basic_iostream<E, Tr>::basic_iostream(basic_streambuf<E, Tr> *of) : basic_istream<E, Tr>(of), basic_ostream<E, Tr>(of) {}
template <class E, class Tr> basic_iostream<E, Tr>::~basic_iostream() {}

static void put(ostream &out, char c)
{
    int wrong = 0;
    {
        const Turn<char, char_traits<char>> turn(out);
        if (!turn.good || out.rdbuf()->sputc(c) == -1) wrong = ios_base::badbit;
        if (!uncaught_exception()) out._Osfx();
    }
    out.setstate(wrong, false);
}
ostream &ends(ostream &out) { return put(out, 0), out; }
ostream &endl(ostream &out) { return put(out, '\n'), out.flush(); }
template <class Tr> ostream &__cdecl operator<<(basic_ostream<char, Tr> &out, const char *text)
{
    int wrong = 0;
    const int length = static_cast<int>(strlen(text));
    {
        const Turn<char, Tr> turn(out);
        if (!turn.good) wrong = ios_base::badbit;
        else {
            const bool left = (out.flags() & ios_base::adjustfield) == ios_base::left;
            int spare = out.width() > length ? out.width() - length : 0;
            for (; !left && spare && !wrong; --spare) if (out.rdbuf()->sputc(out.fill()) == -1) wrong = ios_base::badbit;
            if (!wrong && out.rdbuf()->sputn(text, length) != length) wrong = ios_base::badbit;
            for (; spare && !wrong; --spare) if (out.rdbuf()->sputc(out.fill()) == -1) wrong = ios_base::badbit;
            out.width(0);
        }
        if (!uncaught_exception()) out._Osfx();
    }
    out.setstate(wrong, false);
    return out;
}
template class basic_streambuf<char, char_traits<char>>;
template class basic_ios<char, char_traits<char>>;
template class basic_ostream<char, char_traits<char>>;
template class basic_istream<char, char_traits<char>>;
template class basic_iostream<char, char_traits<char>>;
template KIT_OLD ostream &__cdecl operator<<(ostream &, const char *);
}
