// The C++ library of Visual C++ 2003, for 32-bit programs: std::string and as much of the streams as the programs at hand ask for. Written
// from the C++ standard and Microsoft's documentation; the places in the objects are those that open source programs read (see the headers).
#include "streams71.h"
extern "C" {
#define KIT_C __declspec(dllimport)
KIT_C File *__cdecl _fsopen(const char *, const char *, int);
KIT_C int __cdecl fclose(File *);
KIT_C int __cdecl fgetc(File *);
KIT_C int __cdecl ungetc(int, File *);
KIT_C int __cdecl fputc(int, File *);
KIT_C size_t __cdecl fwrite(const void *, size_t, size_t, File *);
KIT_C int __cdecl fflush(File *);
KIT_C int __cdecl fseek(File *, long, int);
KIT_C char *__cdecl __p__iob();
KIT_C void __stdcall InitializeCriticalSection(void *);
KIT_C void __stdcall DeleteCriticalSection(void *);
KIT_C void __stdcall EnterCriticalSection(void *);
KIT_C void __stdcall LeaveCriticalSection(void *);
}
KIT_C bool __cdecl uncaught_exception();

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
bool uncaught_exception() { return ::uncaught_exception(); }
void _String_base::_Xran() const { wrong_place(); }
void _String_base::_Xlen() const { too_long(); }

void char_traits<char>::assign(char &to, const char &c) { to = c; }
char *char_traits<char>::assign(char *to, size_t n, char c) { return static_cast<char *>(memset(to, static_cast<unsigned char>(c), n)); }
bool char_traits<char>::eq(const char &a, const char &b) { return a == b; }
bool char_traits<char>::lt(const char &a, const char &b) { return a < b; }
int char_traits<char>::compare(const char *a, const char *b, size_t n) { return memcmp(a, b, n); }
size_t char_traits<char>::length(const char *s) { return strlen(s); }
char *char_traits<char>::copy(char *to, const char *s, size_t n) { return static_cast<char *>(memcpy(to, s, n)); }
char *char_traits<char>::move(char *to, const char *s, size_t n) { return static_cast<char *>(memmove(to, s, n)); }
const char *char_traits<char>::find(const char *s, size_t n, const char &c)
{
    for (; n; --n, ++s) if (*s == c) return s;
    return nullptr;
}

// -- std::string -------------------------------------------------------------------------------------------------------------------------------
template class KIT_OLD _String_val<char, allocator<char>>;
template class KIT_OLD basic_string<char, char_traits<char>, allocator<char>>;
#define KIT_EXPORTED(op) \
    template KIT_OLD bool __cdecl operator op(const string &, const string &); \
    template KIT_OLD bool __cdecl operator op(const char *, const string &); \
    template KIT_OLD bool __cdecl operator op(const string &, const char *);
KIT_EXPORTED(==) KIT_EXPORTED(!=) KIT_EXPORTED(<) KIT_EXPORTED(>) KIT_EXPORTED(<=) KIT_EXPORTED(>=)

// -- Streams -----------------------------------------------------------------------------------------------------------------------------------
_Mutex::_Mutex() : section(malloc(24)) { if (!section) _Nomemory(); InitializeCriticalSection(section); }
_Mutex::~_Mutex() { DeleteCriticalSection(section), free(section); }
void _Mutex::_Lock() { EnterCriticalSection(section); }
void _Mutex::_Unlock() { LeaveCriticalSection(section); }

void ios_base::clear(int now, bool again)
{
    state = now & (eofbit | failbit | badbit);
    const int wrong = state & throws;
    if (!wrong) return;
    if (again) throw;
    throw failure(wrong & badbit ? "ios_base::badbit set" : wrong & failbit ? "ios_base::failbit set" : "ios_base::eofbit set");
}

template <class E, class Tr> int basic_streambuf<E, Tr>::sputc(E c) { return overflow(static_cast<unsigned char>(c)); }

template <class E, class Tr> bool basic_filebuf<E, Tr>::open(const char *name, int mode, int sharing)
{
    const bool in = mode & ios_base::in, out = mode & (ios_base::out | ios_base::app), more = mode & ios_base::app;
    if (file) return false;
    if ((!in && !out) || ((mode & ios_base::trunc) && (more || !out))) return false; // the pairs that the standard has no fopen for
    char how[4], *p = how;
    *p++ = more ? 'a' : out && (!in || (mode & ios_base::trunc)) ? 'w' : 'r';
    if (in && out) *p++ = '+';
    if (mode & ios_base::binary) *p++ = 'b';
    *p = 0;
    if (!(file = _fsopen(name, how, sharing))) return false;
    mine = true;
    return !(mode & ios_base::ate) || !fseek(file, 0, 2) || (close(), false);
}
template <class E, class Tr> bool basic_filebuf<E, Tr>::close()
{
    const bool good = file && (!mine || !fclose(file));
    return file = nullptr, mine = false, good;
}
template <class E, class Tr> int basic_filebuf<E, Tr>::overflow(int c) { return !file ? -1 : c == -1 ? 0 : fputc(c, file); }
template <class E, class Tr> int basic_filebuf<E, Tr>::pbackfail(int c) { return file && c != -1 ? ungetc(c, file) : -1; }
template <class E, class Tr> int basic_filebuf<E, Tr>::uflow() { return file ? fgetc(file) : -1; }
template <class E, class Tr> int basic_filebuf<E, Tr>::underflow()
{
    const int c = uflow();
    return c == -1 ? -1 : ungetc(c, file);
}
template <class E, class Tr> int basic_filebuf<E, Tr>::xsputn(const E *s, int n) { return file && n > 0 ? static_cast<int>(fwrite(s, 1, static_cast<size_t>(n), file)) : 0; }
template <class E, class Tr> int basic_filebuf<E, Tr>::sync() { return !file ? 0 : fflush(file); }

// What a stream does before and after it reads or writes: hold the buffer, write out what the tied stream still has, and see that all is well.
template <class E, class Tr> struct Turn {
    explicit Turn(basic_ios<E, Tr> &of) : stream(of)
    {
        if (stream.buffer) stream.buffer->lock._Lock();
        if (!stream.state && stream.tied) stream.tied->flush();
        good = !stream.state;
    }
    ~Turn() { if (stream.buffer) stream.buffer->lock._Unlock(); }
    basic_ios<E, Tr> &stream;
    bool good;
};
template <class E, class Tr> void basic_ostream<E, Tr>::_Osfx()
{
    if ((this->flags & ios_base::unitbuf) && this->buffer && this->buffer->pubsync() == -1) this->set(ios_base::badbit);
}
template <class E, class Tr> basic_ostream<E, Tr> &basic_ostream<E, Tr>::flush()
{
    if (!this->state && this->buffer->pubsync() == -1) this->set(ios_base::badbit);
    return *this;
}
template <class E, class Tr> basic_ostream<E, Tr> &basic_ostream<E, Tr>::operator<<(basic_ostream &(__cdecl *what)(basic_ostream &)) { return what(*this); }
template <class Tr> ostream &__cdecl operator<<(basic_ostream<char, Tr> &out, const char *text)
{
    int wrong = 0;
    const int length = static_cast<int>(strlen(text));
    {
        const Turn<char, Tr> turn(out);
        if (!turn.good) wrong = ios_base::badbit;
        else {
            const bool left = (out.flags & ios_base::adjustfield) == ios_base::left;
            int spare = out.width > length ? out.width - length : 0;
            for (; !left && spare && !wrong; --spare) if (out.buffer->sputc(out.fill) == -1) wrong = ios_base::badbit;
            if (!wrong && out.buffer->sputn(text, length) != length) wrong = ios_base::badbit;
            for (; spare && !wrong; --spare) if (out.buffer->sputc(out.fill) == -1) wrong = ios_base::badbit;
            out.width = 0;
        }
        if (!uncaught_exception()) out._Osfx();
    }
    if (wrong) out.set(wrong);
    return out;
}
ostream &endl(ostream &out)
{
    int wrong = 0;
    {
        const Turn<char, char_traits<char>> turn(out);
        if (!turn.good || out.buffer->sputc('\n') == -1) wrong = ios_base::badbit;
    }
    if (wrong) out.set(wrong);
    return out.flush();
}
template <class E, class Tr> basic_istream<E, Tr> &basic_istream<E, Tr>::getline(E *to, int room)
{
    int wrong = 0;
    count = 0;
    {
        const Turn<E, Tr> turn(*this);
        if (!turn.good || room <= 0) wrong = ios_base::failbit;
        else for (;;) {
            const int c = this->buffer->sbumpc();
            if (c == -1) { wrong = count ? ios_base::eofbit : ios_base::eofbit | ios_base::failbit; break; }
            if (c == '\n') { ++count; break; } // counted, and not kept
            if (room == 1) { this->buffer->unread(c), wrong = ios_base::failbit; break; } // the line is longer than the room
            *to++ = static_cast<E>(c), --room, ++count;
        }
        if (room > 0) *to = 0;
    }
    if (wrong) this->set(wrong);
    return *this;
}
template <class E, class Tr> basic_ofstream<E, Tr>::basic_ofstream() : basic_ostream<E, Tr>(&own) {}
template <class E, class Tr> void basic_ofstream<E, Tr>::open(const char *name, int mode, int sharing)
{
    if (!own.open(name, mode | ios_base::out, sharing)) this->set(ios_base::failbit);
}
template <class E, class Tr> void basic_ofstream<E, Tr>::close()
{
    if (!own.close()) this->set(ios_base::failbit);
}
template <class E, class Tr> basic_ofstream<E, Tr>::basic_ofstream(const char *name, int mode, int sharing) : basic_ostream<E, Tr>(&own)
{
    if (!own.open(name, mode | ios_base::out, sharing)) this->set(ios_base::failbit);
}
template <class E, class Tr> basic_ifstream<E, Tr>::basic_ifstream(const char *name, int mode, int sharing) : basic_istream<E, Tr>(&own)
{
    if (!own.open(name, mode | ios_base::in, sharing)) this->set(ios_base::failbit);
}
template class basic_streambuf<char, char_traits<char>>;
template class basic_filebuf<char, char_traits<char>>;
template class basic_ostream<char, char_traits<char>>;
template class basic_istream<char, char_traits<char>>;
template class basic_ofstream<char, char_traits<char>>;
template class basic_ifstream<char, char_traits<char>>;
template KIT_OLD ostream &__cdecl operator<<(ostream &, const char *);

// The end of a stream with its shared base, which a program calls for a stream of its own. The compiler makes it where it is needed.
__attribute__((used, optnone, noinline)) static void ended(ofstream *out, ifstream *in) { out->ofstream::~ofstream(), in->ifstream::~ifstream(); }
#pragma comment(linker, "/export:??_D?$basic_ofstream@DU?$char_traits@D@std@@@std@@QAEXXZ")
#pragma comment(linker, "/export:??_D?$basic_ifstream@DU?$char_traits@D@std@@@std@@QAEXXZ")

static File *standard(int which) { return reinterpret_cast<File *>(__p__iob() + 32 * which); }
static basic_filebuf<char, char_traits<char>> to_out(standard(1)), to_errors(standard(2));
ostream cout(&to_out), cerr(&to_errors);
static const int errors_at_once = cerr.flags |= ios_base::unitbuf;
}
