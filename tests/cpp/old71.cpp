// What a program of Visual C++ 2003 asks of msvcp71.dll. Its compiler put the places inside std::string and the streams into the program's own
// code, so they are read here by number, as Advanced Strategic Command reads them, next to the library's functions by name.
#define KIT_OLD __declspec(dllimport)
#include "../../kit/third_party/cpp/old/streams71.h"
namespace std {
extern template class KIT_OLD basic_string<char, char_traits<char>, allocator<char>>;
extern template KIT_OLD bool __cdecl operator==(const string &, const string &);
extern template KIT_OLD bool __cdecl operator==(const string &, const char *);
extern template KIT_OLD bool __cdecl operator!=(const char *, const string &);
extern template KIT_OLD bool __cdecl operator<(const string &, const string &);
extern template KIT_OLD bool __cdecl operator>(const string &, const string &);
extern template KIT_OLD ostream &__cdecl operator<<(ostream &, const char *);
class logic_error : public exception { string text; }; // a program has these classes itself, and catches what the library throws by their names
class out_of_range : public logic_error {};
class length_error : public logic_error {};
class bad_alloc : public exception {};
}
extern "C" {
__declspec(dllimport) __declspec(noreturn) void __cdecl exit(int);
__declspec(dllimport) int __cdecl remove(const char *);
}
// Streams of its own a program begins and ends with these two, in room that it has reserved: 148 bytes. The last argument says that the object is whole.
#define KIT_NAMED(name) __declspec(dllimport) name
KIT_NAMED(void *) __thiscall out_begins(void *, const char *, int mode, int sharing, int whole) __asm__("??0?$basic_ofstream@DU?$char_traits@D@std@@@std@@QAE@PBDHH@Z");
KIT_NAMED(void *) __thiscall in_begins(void *, const char *, int mode, int sharing, int whole) __asm__("??0?$basic_ifstream@DU?$char_traits@D@std@@@std@@QAE@PBDHH@Z");
KIT_NAMED(void) __thiscall out_ends(void *) __asm__("??_D?$basic_ofstream@DU?$char_traits@D@std@@@std@@QAEXXZ");
KIT_NAMED(void) __thiscall in_ends(void *) __asm__("??_D?$basic_ifstream@DU?$char_traits@D@std@@@std@@QAEXXZ");
KIT_NAMED(void *) __thiscall out_empty(void *, int whole) __asm__("??0?$basic_ofstream@DU?$char_traits@D@std@@@std@@QAE@XZ");
KIT_NAMED(void) __thiscall out_opens(void *, const char *, int mode, int sharing) __asm__("?open@?$basic_ofstream@DU?$char_traits@D@std@@@std@@QAEXPBDHH@Z");
KIT_NAMED(void) __thiscall out_closes(void *) __asm__("?close@?$basic_ofstream@DU?$char_traits@D@std@@@std@@QAEXXZ");
struct Out {
    Out() { memset(place, 0x55, sizeof place), out_empty(place, 1); }
    explicit Out(const char *name) { memset(place, 0x55, sizeof place), out_begins(place, name, std::ios_base::out, 0x1b6, 1); }
    ~Out() { out_ends(place); }
    std::ostream &stream() { return *reinterpret_cast<std::ostream *>(place); }
    alignas(4) char place[148 + 16];
};
struct In {
    explicit In(const char *name) { memset(place, 0x55, sizeof place), in_begins(place, name, std::ios_base::in, 0x1b6, 1); }
    ~In() { in_ends(place); }
    std::istream &stream() { return *reinterpret_cast<std::istream *>(place); }
    alignas(4) char place[152 + 16];
};
static bool untouched(const char *place) { for (int i = 0; i < 16; ++i) if (place[i] != 0x55) return false; return true; }
using std::string;
static int failed;
static int at(const void *object, int place) { return *reinterpret_cast<const int *>(static_cast<const char *>(object) + place); }
static const char *shared(const void *stream) { return static_cast<const char *>(stream) + reinterpret_cast<const int *>(at(stream, 0))[1]; } // where the program finds the state
static bool same(const char *a, const char *b) { return strlen(a) == strlen(b) && !memcmp(a, b, strlen(a)); }
static void say(const char *what, bool right)
{
    std::cout << (right ? "ok      " : "FAILED  ") << what << std::endl;
    failed += !right;
}
static const char *text_of(const string &s) { return at(&s, 24) < 16 ? reinterpret_cast<const char *>(&s) + 4 : reinterpret_cast<const char *>(at(&s, 4)); }

static void strings()
{
    string a("fifteen letters"), b(a), c("0123456789abcdef"), none;
    say("a short text lies in the object", at(&a, 20) == 15 && at(&a, 24) == 15 && same(text_of(a), "fifteen letters") && text_of(b) == reinterpret_cast<char *>(&b) + 4);
    say("a longer one outside", at(&c, 20) == 16 && at(&c, 24) >= 16 && same(text_of(c), "0123456789abcdef"));
    say("an empty one", at(&none, 20) == 0 && !*text_of(none));
    a += '!', a += " and more", a += a;
    say("joined, with itself too", same(text_of(a), "fifteen letters! and morefifteen letters! and more"));
    a.erase(16, string::npos), a.insert(0, b).insert(7, "XY", 2);
    say("erase and insert", same(text_of(a), "fifteenXY lettersfifteen letters!"));
    a.replace(7, 2, c).replace(0, 7, "8");
    say("replace", same(text_of(a), "80123456789abcdef lettersfifteen letters!"));
    a.assign(a, 1, 10);
    say("a part of itself", a == "0123456789" && at(&a, 20) == 10);
    a.assign(text_of(a) + 3, 4), b = a, c = "of a program";
    say("a part of itself by its place", b == "3456" && c == "of a program" && "of" != c);
    const string path("maps/units/tank.unit");
    say("find", path.find("units", 0) == 5 && path.find("/", 5, 1) == 10 && path.find('x', 0) == string::npos && path.find("", 20, 0) == 20 && path.find("", 21, 0) == string::npos);
    say("rfind", path.rfind("/", string::npos, 1) == 10 && path.rfind("/", 9, 1) == 4 && path.rfind("maps", 3, 4) == 0 && path.rfind("unit", string::npos, 4) == 16);
    say("find one of several", path.find_first_of("./", 0, 2) == 4 && path.find_last_of("./", string::npos, 2) == 15 && path.find_first_not_of("amps", 0, 4) == 4
        && path.find_last_not_of("tinu", string::npos, 4) == 15 && path.find_last_of("m", 0, 1) == 0 && path.find_last_of("z", 0, 1) == string::npos);
    say("substr", path.substr(5, 5) == "units" && path.substr(16, 100) == "unit" && path.substr(20, 1).empty());
    say("order", string("abc") < string("abd") && string("b") > string("abc") && string("ab") < string("abc") && string("\xe4") > string("z") && !(b == c));
    string big;
    for (int i = 0; i < 5000; ++i) big += "0123456789";
    say("fifty thousand letters", at(&big, 20) == 50000 && big.substr(49990, 10) == "0123456789");
}
template <class E, class F> static bool throws(F what, const char *says)
{
    try { what(); } catch (const E &e) { return same(e.what(), says); } catch (...) {}
    return false;
}
static void thrown()
{
    const string s("text");
    say("out_of_range", throws<std::out_of_range>([&] { s.substr(5, 1); }, "invalid string position"));
    say("length_error, caught as exception", throws<exception>([&] { string(s).append(string::npos - 3, 'x'); }, "string too long"));
    say("the base of strings", throws<std::out_of_range>([&] { reinterpret_cast<const std::_String_base &>(s)._Xran(); }, "invalid string position") && throws<std::length_error>([&] { reinterpret_cast<const std::_String_base &>(s)._Xlen(); }, "string too long"));
    say("bad_alloc", throws<std::bad_alloc>([] { std::_Nomemory(); }, "bad allocation"));
    struct Asks { bool &told; ~Asks() { told = std::uncaught_exception(); } };
    bool during = false, after = true;
    try { Asks one = {during}; throw 1; } catch (int) { after = std::uncaught_exception(); }
    say("uncaught_exception", during && !after);
}
static void letters()
{
    typedef std::char_traits<char> Traits;
    char letter = 'a', room[8] = "abcdef";
    Traits::assign(letter, '\xe4');
    say("letters one by one", letter == '\xe4' && Traits::eq('a', 'a') && !Traits::eq('a', 'b') && Traits::lt('a', 'b') && Traits::length("four") == 4 && Traits::compare("ab", "ac", 2) < 0 && Traits::compare("ab", "ac", 1) == 0);
    say("moved over each other", Traits::move(room + 1, room, 5) == room + 1 && same(room, "aabcde") && Traits::copy(room, "xy", 2) == room && Traits::assign(room + 2, 2, '-') == room + 2 && same(room, "xy--de"));
    say("found", Traits::find(room, 6, 'd') == room + 4 && !Traits::find(room, 4, 'd') && !Traits::find(room, 0, 'x'));
}
static void opened_later()
{
    const char *const name = "old71_later.txt";
    Out file;
    say("a stream without a file", untouched(file.place + 148) && at(shared(&file.stream()), 8) == 0);
    out_closes(file.place);
    say("closing none is an error", at(shared(&file.stream()), 8) == 2);
    file.stream().clear(0, false), out_opens(file.place, name, 2, 0x40), file.stream() << "later", out_closes(file.place);
    say("opened, written and closed", at(shared(&file.stream()), 8) == 0);
    {
        In back(name);
        char line[16];
        back.stream().getline(line, 16);
        say("and read again", same(line, "later"));
    }
    out_opens(file.place, "no such folder/file", 2, 0x40);
    say("a folder that is not there", at(shared(&file.stream()), 8) == 2);
    remove(name);
}
static void files()
{
    const char *const name = "old71_test.txt";
    {
        Out file(name);
        std::ostream &out = file.stream();
        say("it stays in its room", untouched(file.place + 148));
        const char *const ios = shared(&out);
        say("a new file", at(ios, 8) == 0 && at(ios, 0x28) != 0 && at(ios, 0x2c) == 0 && (at(ios, 0x10) & 0x1c0) == 0 && ios[0x30] == ' ');
        const_cast<int &>(reinterpret_cast<const int &>(ios[0x18])) = 6;
        out << "right" << std::endl;
        const_cast<int &>(reinterpret_cast<const int &>(ios[0x18])) = 6, const_cast<int &>(reinterpret_cast<const int &>(ios[0x10])) |= 0x40;
        out << "left" << "|" << std::endl << "the last";
        say("the width counts once", at(ios, 0x18) == 0);
        std::_Mutex *const lock = reinterpret_cast<std::_Mutex *>(at(ios, 0x28) + 4); // as a program does before it writes
        lock->_Lock(), lock->_Lock(), lock->_Unlock(), lock->_Unlock();
        const auto buffer = reinterpret_cast<std::basic_streambuf<char, std::char_traits<char>> *>(at(ios, 0x28));
        say("one letter", buffer->sputc('\xff') == 255);
    }
    {
        In file(name);
        std::istream &in = file.stream();
        say("and one to read too", untouched(file.place + 152));
        const char *const ios = shared(&in);
        char line[16], small[4];
        in.getline(line, 16);
        say("the first line", same(line, " right") && at(ios, 8) == 0);
        in.getline(small, 4);
        say("a line longer than its room", same(small, "lef") && at(ios, 8) == 2);
        in.clear(0, false), in.getline(line, 16);
        say("the rest of it", same(line, "t  |") && at(ios, 8) == 0);
        in.getline(line, 16);
        say("a line without an end", same(line, "the last\xff") && at(ios, 8) == 1);
        in.clear(0, false), in.getline(line, 16);
        say("no more", !*line && at(ios, 8) == 3);
    }
    remove(name);
    In nothing("there is no such file");
    std::istream &none = nothing.stream();
    say("a file that is not there", at(shared(&none), 8) == 2);
    const_cast<int &>(reinterpret_cast<const int &>(shared(&none)[0xc])) = 4;
    say("a stream that throws", throws<exception>([&] { none.clear(4, false); }, "ios_base::badbit set"));
}
extern "C" void start()
{
    strings(), letters(), thrown(), files(), opened_later();
    say("cerr writes at once", (at(shared(&std::cerr), 0x10) & 2) && at(shared(&std::cout), 8) == 0);
    std::cout << (failed ? "FAILED" : "all passed") << std::endl;
    exit(failed != 0);
}
