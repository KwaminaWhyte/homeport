// The streams of Visual C++ 2003, as far as a program at hand uses them. Its code reads the state, the flags, the width, the buffer, the tied
// stream and the letter to fill with by itself, at the places written here, and it keeps an ofstream of 148 bytes on its stack. All of that
// was read from Advanced Strategic Command 1.16.4 (GPL). What is not known that way is private and called by no name of Microsoft's.
#pragma once
#include "string71.h"
struct File; // a FILE

class __declspec(dllimport) exception { // of msvcr71.dll, and in no namespace in that version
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

namespace std {
template <> struct char_traits<char> { // what the standard says of each; the lists of names that games import say which are there
    KIT_OLD static void __cdecl assign(char &to, const char &c);
    KIT_OLD static char *__cdecl assign(char *to, size_t n, char c);
    KIT_OLD static bool __cdecl eq(const char &a, const char &b);
    KIT_OLD static bool __cdecl lt(const char &a, const char &b);
    KIT_OLD static int __cdecl compare(const char *a, const char *b, size_t n);
    KIT_OLD static size_t __cdecl length(const char *s);
    KIT_OLD static char *__cdecl copy(char *to, const char *s, size_t n);
    KIT_OLD static char *__cdecl move(char *to, const char *s, size_t n);
    KIT_OLD static const char *__cdecl find(const char *s, size_t n, const char &c);
};
class _String_base {
public:
    [[noreturn]] KIT_OLD void _Xlen() const; // throws length_error
    [[noreturn]] KIT_OLD void _Xran() const; // throws out_of_range
};
class KIT_OLD _Mutex { // of a stream's buffer, which programs hold while they write
public:
    _Mutex();
    ~_Mutex();
    void _Lock();
    void _Unlock();
private:
    void *section;
};

class ios_base {
public:
    enum { eofbit = 1, failbit = 2, badbit = 4 };
    enum { skipws = 1, unitbuf = 2, left = 0x40, adjustfield = 0x1c0, dec = 0x200 };
    enum { in = 1, out = 2, ate = 4, app = 8, trunc = 0x10, binary = 0x20 };
    class failure;
    KIT_OLD void clear(int state, bool again);
    virtual ~ios_base() {}
protected:
    ios_base() : standard(0), state(0), throws(0), flags(skipws | dec), precision(6), width(0), more(), locale(nullptr) {}
public:
    unsigned standard;
    int state, throws, flags, precision, width;
    void *more[2], *locale;
};

template <class E, class Tr> class basic_streambuf {
public:
    virtual ~basic_streambuf() {}
    KIT_OLD int sputc(E c);
    int sbumpc() { return uflow(); }
    int unread(int c) { return pbackfail(c); }
    int pubsync() { return sync(); }
    int sputn(const E *s, int n) { return xsputn(s, n); }
    _Mutex lock;
protected:
    basic_streambuf() : pointers(), locale(nullptr) {}
    virtual int overflow(int = -1) { return -1; }
    virtual int pbackfail(int = -1) { return -1; }
    virtual int showmanyc() { return 0; }
    virtual int underflow() { return -1; }
    virtual int uflow() { return underflow(); }
    virtual int xsgetn(E *to, int n)
    {
        int done = 0;
        for (int c; done < n && (c = uflow()) != -1; ++done) to[done] = static_cast<E>(c);
        return done;
    }
    virtual int xsputn(const E *s, int n)
    {
        int done = 0;
        while (done < n && overflow(static_cast<unsigned char>(s[done])) != -1) ++done;
        return done;
    }
    virtual int sync() { return 0; }
private:
    void *pointers[12], *locale; // none of the programs looks into these, and there is no buffer here: the FILE has one
};

template <class E, class Tr> class basic_filebuf : public basic_streambuf<E, Tr> {
public:
    basic_filebuf(File *of_program = nullptr) : file(of_program), mine(false), rest() {}
    ~basic_filebuf() { close(); }
    bool open(const char *name, int mode, int sharing);
    bool close();
protected:
    int overflow(int c) override;
    int pbackfail(int c) override;
    int underflow() override;
    int uflow() override;
    int xsputn(const E *s, int n) override;
    int sync() override;
private:
    File *file;
    bool mine;
    void *rest[6];
};

template <class E, class Tr> class basic_ostream;
template <class E, class Tr> class basic_ios : public ios_base {
public:
    void set(int more) { clear((state | more) | (buffer ? 0 : badbit), false); }
    basic_streambuf<E, Tr> *buffer;
    basic_ostream<E, Tr> *tied;
    E fill;
protected:
    basic_ios() : buffer(nullptr), tied(nullptr), fill(' ') {}
};

template <class E, class Tr> class basic_ostream : virtual public basic_ios<E, Tr> {
public:
    explicit basic_ostream(basic_streambuf<E, Tr> *of) { this->buffer = of; if (!of) this->set(0); }
    ~basic_ostream() override {}
    KIT_OLD void _Osfx();
    KIT_OLD basic_ostream &__thiscall flush();
    KIT_OLD basic_ostream &__thiscall operator<<(basic_ostream &(__cdecl *what)(basic_ostream &));
};
template <class E, class Tr> class basic_istream : virtual public basic_ios<E, Tr> {
public:
    explicit basic_istream(basic_streambuf<E, Tr> *of) : count(0) { this->buffer = of; if (!of) this->set(0); }
    ~basic_istream() override {}
    KIT_OLD basic_istream &__thiscall getline(E *to, int room);
private:
    int count;
};
template <class E, class Tr> class basic_ofstream : public basic_ostream<E, Tr> {
public:
    KIT_OLD basic_ofstream();
    KIT_OLD basic_ofstream(const char *name, int mode, int sharing);
    KIT_OLD void open(const char *name, int mode, int sharing);
    KIT_OLD void close();
    ~basic_ofstream() override {}
private:
    basic_filebuf<E, Tr> own;
};
template <class E, class Tr> class basic_ifstream : public basic_istream<E, Tr> {
public:
    KIT_OLD basic_ifstream(const char *name, int mode, int sharing);
    ~basic_ifstream() override {}
private:
    basic_filebuf<E, Tr> own;
};
typedef basic_ostream<char, char_traits<char>> ostream;
typedef basic_istream<char, char_traits<char>> istream;
typedef basic_ofstream<char, char_traits<char>> ofstream;
typedef basic_ifstream<char, char_traits<char>> ifstream;
extern KIT_OLD ostream cout, cerr;
KIT_OLD ostream &__cdecl endl(ostream &);
template <class Tr> ostream &__cdecl operator<<(basic_ostream<char, Tr> &, const char *);
KIT_OLD bool __cdecl uncaught_exception();

static_assert(sizeof(ofstream) == 148, "as a program has it on its stack");
}
