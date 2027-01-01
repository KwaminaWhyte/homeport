// What a program of Visual C++ 2008 asks of msvcp90.dll when it has a stream buffer and a stream of its own. Sizes, offsets and the numbers of
// virtual functions stand here as numbers, as they were read in FreeCAD 0.13, and not by the library's own header.
#define KIT_OLD __declspec(dllimport)
#include "../../kit/third_party/cpp/old/streams90.h"
namespace std {
extern template class KIT_OLD basic_string<char, char_traits<char>, allocator<char>>;
extern template KIT_OLD bool __cdecl operator==(const string &, const char *);
extern template KIT_OLD ostream &__cdecl operator<<(ostream &, const char *);
class logic_error : public exception { string text; }; // a program has these classes itself, and catches what the library throws by their names
class out_of_range : public logic_error {};
class length_error : public logic_error {};
}
extern "C" {
__declspec(dllimport) void __cdecl exit(int);
__declspec(dllimport) size_t __cdecl fwrite(const void *, size_t, size_t, void *);
__declspec(dllimport) char *__cdecl __iob_func();
}
using std::string;
typedef std::char_traits<char> Traits;
static int failed;
static void print(const char *text) { fwrite(text, 1, strlen(text), __iob_func() + 32); }
static void say(const char *what, bool right) { print(right ? "ok      " : "FAILED  "), print(what), print("\n"), failed += !right; }
static int at(const void *object, int place) { return *reinterpret_cast<const int *>(static_cast<const char *>(object) + place); }
static bool same(const char *a, const char *b) { return strlen(a) == strlen(b) && !memcmp(a, b, strlen(a)); }

static int ended;
class Memory : public std::streambuf { // hands over four letters at a time both ways
public:
    explicit Memory(const char *text) : from(text) { setp(out, out + 4); }
    ~Memory() override { ++ended; }
    string written;
    int first_member() const { return static_cast<int>(reinterpret_cast<const char *>(&from) - reinterpret_cast<const char *>(this)); }
    bool room_is_kept() const { return pbase() == out && epptr() == out + 4 && pptr() >= out && pptr() <= out + 4; }
    void begin_at(int n) { setp(out, out + n, out + 4); }
    int waiting() const { return static_cast<int>(pptr() - pbase()); }
    int syncs = 0;
protected:
    int overflow(int c) override
    {
        written.append(pbase(), static_cast<size_t>(pptr() - pbase())), setp(out, out + 4);
        if (!Traits::eq_int_type(c, Traits::eof())) *_Pninc() = Traits::to_char_type(c);
        return Traits::not_eof(c);
    }
    int underflow() override
    {
        if (gptr() < egptr()) return Traits::to_int_type(*gptr());
        int n = 0;
        while (n < 4 && from[n]) in[n] = from[n], ++n;
        from += n, setg(in, in, in + n);
        return n ? Traits::to_int_type(in[0]) : Traits::eof();
    }
    int sync() override { return ++syncs, overflow(Traits::eof()) == Traits::eof() ? -1 : 0; }
private:
    const char *from;
    char out[4], in[4];
};
class Stream : public std::iostream {
public:
    explicit Stream(const char *text) : std::iostream(nullptr), own(text) { init(&own, false); }
    Memory own;
};

typedef int(__thiscall *Takes)(void *, char *, size_t, int);
typedef int(__thiscall *Gets)(void *, char *, int);
typedef void *(__thiscall *Seeks)(void *, void *, long, int, int);
typedef int(__thiscall *Asks)(void *);
template <class F> static F numbered(void *buffer, int which) { return reinterpret_cast<F>(reinterpret_cast<const int *>(at(buffer, 0))[which]); }

static void buffers()
{
    Memory one("0123456789");
    say("a program's members begin at 60", one.first_member() >= 60 && sizeof(std::streambuf) == 60);
    say("letters go through its own four", one.sputn("abcdefghij", 10) == 10 && one.written == "abcdefgh" && one.waiting() == 2 && one.room_is_kept());
    say("one letter", one.sputc('\xff') == 255 && one.waiting() == 3 && one.pubsync() == 0 && one.written == "abcdefghij\xff");
    one.begin_at(3);
    say("a place to begin at", one.waiting() == 3);
    char to[16] = {};
    say("function 6 gets", numbered<Gets>(&one, 6)(&one, to, 6) == 6 && same(to, "012345"));
    say("function 7 keeps to the room", numbered<Takes>(&one, 7)(&one, to, 3, 9) == 3 && !memcmp(to, "678345", 6));
    say("function 5 takes one and 4 looks", numbered<Asks>(&one, 4)(&one) == '9' && numbered<Asks>(&one, 5)(&one) == '9' && numbered<Asks>(&one, 5)(&one) == -1);
    int place[8] = {7, 7, 7, 7, 7, 7, 7, 7};
    say("function 9 says that it cannot seek", numbered<Seeks>(&one, 9)(&one, place, 0, 1, 1) == place && place[0] == std::_BADOFF && !place[2] && !place[3] && !place[4] && place[6] == 7);
    say("functions 3 and 12", numbered<Asks>(&one, 3)(&one) == 0 && numbered<Asks>(&one, 12)(&one) == 0 && one.syncs == 2);
}
static void streams()
{
    {
        Stream both("");
        const int *const shared = reinterpret_cast<const int *>(at(&both, 0)); // where a program finds the state
        say("the state lies behind everything", shared[0] == 0 && shared[1] == static_cast<int>(sizeof(Stream)) - 52);
        std::ostream &out = both;
        say("the half that writes is at 8", reinterpret_cast<char *>(&out) - reinterpret_cast<char *>(&both) == 8);
        say("a new stream", both.good() && !both.width() && both.fill() == ' ' && !both.tie() && both.rdbuf() == &both.own && (both.flags() & 0x1c0) == 0);
        say("width", both.width(5) == 0 && both.width() == 5);
        out << "abc" << "|" << std::ends;
        say("the width counts once, and a zero ends", both.width() == 0 && both.own.pubsync() == 0 && both.own.written.size() == 7 && !memcmp(both.own.written.c_str(), "  abc|", 7));
        out.flush()._Osfx();
        say("flush", both.own.syncs == 2);
        both.setstate(2, false), out << "lost";
        say("a stream that has failed takes no more", !both.good() && both.own.waiting() == 0);
        both.clear(0, false);
        say("and does again", both.good());
    }
    say("each buffer ended once", ended == 2);
}
template <class E, class F> static bool throws(F what, const char *says)
{
    try { what(); } catch (const E &e) { return same(e.what(), says); } catch (...) {}
    return false;
}
static void rest()
{
    const string a("fifteen letters"), b(a), c("0123456789abcdef");
    say("strings are laid out as in 2003", sizeof a == 28 && at(&b, 20) == 15 && at(&b, 24) == 15 && !memcmp(reinterpret_cast<const char *>(&b) + 4, "fifteen letters", 16) && same(reinterpret_cast<const char *>(at(&c, 4)), "0123456789abcdef"));
    say("out_of_range", throws<std::out_of_range>([] { std::_String_base::_Xran(); }, "invalid string position"));
    say("length_error, caught as exception", throws<std::exception>([] { std::_String_base::_Xlen(); }, "string too long"));
    struct Sees { bool &told; ~Sees() { told = std::uncaught_exception(); } };
    bool during = false, after = true;
    try { Sees one = {during}; throw 1; } catch (int) { after = std::uncaught_exception(); }
    say("uncaught_exception", during && !after);
    char letter = 'a', room[4] = {};
    Traits::assign(letter, 'z'), Traits::_Copy_s(room, 4, "abc", 3);
    say("char_traits", letter == 'z' && same(room, "abc") && Traits::length("four") == 4 && Traits::compare("ab", "ac", 2) < 0 && Traits::eq('a', 'a') && Traits::to_int_type('\xff') == 255 && Traits::not_eof(-1) != -1);
    std::allocator<unsigned short> wide;
    unsigned short *const some = wide.allocate(100);
    some[99] = 7, wide.deallocate(some, 100);
    say("allocator and numeric_limits", (std::numeric_limits<unsigned>::max)() == 0xffffffffu);
}
extern "C" void start()
{
    buffers(), streams(), rest();
    print(failed ? "FAILED\n" : "all passed\n");
    exit(failed != 0);
}
