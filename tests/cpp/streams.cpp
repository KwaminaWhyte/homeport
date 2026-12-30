// What open source games ask of the C++ library: streams of text, files and memory, places (locale), exceptions kept for later, threads.
#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <string>
#include <codecvt>
#include <locale>
#include <regex>
#include <random>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <future>
#include <functional>
#include <system_error>
#include <ctime>
#include <cstdio>
#include <map>
#include <algorithm>
static int failed;
static void say(const char *what, bool right)
{
    std::cout << (right ? "ok      " : "FAILED  ") << what << std::endl;
    failed += !right;
}
struct Upper : std::streambuf { // a buffer of the program's own: the library calls into it
    std::string text;
    int overflow(int c) override { if (c != EOF) text += char(c >= 'a' && c <= 'z' ? c - 32 : c); return c; }
    std::streamsize xsputn(const char *s, std::streamsize n) override { for (std::streamsize i = 0; i < n; ++i) overflow(static_cast<unsigned char>(s[i])); return n; }
};
struct Letters : std::streambuf { // without a buffer: one at a time through uflow
    int at = 0;
    int underflow() override { return at < 5 ? 'a' + at : EOF; }
    int uflow() override { return at < 5 ? 'a' + at++ : EOF; }
};
static void numbers()
{
    std::ostringstream out;
    out << std::hex << std::showbase << 255u << ' ' << std::oct << 8l << ' ' << std::dec << std::showpos << 5 << std::noshowpos << ' ' << 1.5f << ' ' << 1e100 << ' ' << std::scientific << 12345.678 << ' ' << 18446744073709551615ull << ' ' << std::left << std::setw(5) << 7 << '|' << std::internal << std::setfill('0') << std::setw(6) << -42;
    say("numbers into text", out.str() == "0xff 010 +5 1.5 1e+100 1.234568e+04 18446744073709551615 7    |-00042");
    std::istringstream in("12 -7 0x1f 3.5 1 4000000000 65535 nonsense");
    int a = 0, b = 0, h = 0; double d = 0; bool t = false; unsigned long u = 0; unsigned short s = 0; int n = 9;
    in >> a >> b >> std::hex >> h >> std::dec >> d >> t >> u >> s;
    say("text into numbers", a == 12 && b == -7 && h == 31 && d == 3.5 && t && u == 4000000000ul && s == 65535 && in.good());
    in >> n;
    say("what is not a number", in.fail() && !in.bad() && n == 0);
    std::istringstream wide("99999999999"); int big = 0; wide >> big;
    say("too big a number", wide.fail() && big == 2147483647);
    std::istringstream line("one two\nthree\n\nfour"); std::string x; std::string all;
    while (std::getline(line, x)) all += x + ";";
    say("lines", all == "one two;three;;four;" && line.eof());
    std::wostringstream w; w << L"wide " << 12 << L' ' << 2.5; std::wstring word; std::wistringstream(w.str()) >> word;
    say("wide text", w.str() == L"wide 12 2.5" && word == L"wide");
    char buffer[8]; std::istringstream part("abcdefghij"); part.read(buffer, 4); part.seekg(-2, std::ios::end); part.get(buffer[4]);
    say("read, seekg and get", !std::string(buffer, 5).compare("abcdi") && part.tellg() == std::streampos(9) && part.peek() == 'j');
}
static void buffers()
{
    Upper upper; std::ostream out(&upper); out << "written " << 5 << std::endl;
    say("a buffer of its own", upper.text == "WRITTEN 5\n");
    Letters letters; std::istream in(&letters); std::string got; in >> got;
    say("a buffer without a buffer", got == "abcde" && in.eof());
    std::streambuf *before = std::cout.rdbuf(&upper); std::cout << "caught"; std::cout.rdbuf(before);
    say("cout into another buffer", upper.text == "WRITTEN 5\nCAUGHT");
    say("cerr is tied to cout", std::cerr.tie() == &std::cout && std::cin.tie() == &std::cout && (std::cerr.flags() & std::ios::unitbuf));
    std::istringstream bad("x"); bad.exceptions(std::ios::failbit); int n = 0; std::string told;
    try { bad >> n; } catch (const std::ios_base::failure &e) { told = e.what(); }
    say("a stream that throws", told.find("ios_base::failbit set") == 0);
}
static void files()
{
    const char *name = "streams_test.txt";
    { std::ofstream out(name); out << "first\nsecond " << 2 << "\n"; }
    { std::ifstream in(name, std::ios::binary | std::ios::ate); say("a text file has two bytes at a line's end", in.tellg() == std::streampos(17)); }
    { std::ofstream out(name, std::ios::app); out << "third\n"; }
    std::ifstream in(name); std::string a, b, c, d;
    std::getline(in, a), std::getline(in, b), std::getline(in, c);
    say("a file by lines", a == "first" && b == "second 2" && c == "third" && !std::getline(in, d) && in.eof());
    std::fstream both(name, std::ios::in | std::ios::out | std::ios::binary); both.seekp(3); both << "XY"; both.seekg(0); both >> a;
    say("a file for both", a == "firXY"); both.close();
    { std::ofstream out(L"streams_test.txt", std::ios::binary | std::ios::trunc); std::string big(100000, 'q'); out << big; out.put('!'); }
    std::ifstream large(name, std::ios::binary); std::string text((std::istreambuf_iterator<char>(large)), std::istreambuf_iterator<char>());
    say("a large file", text.size() == 100001 && text.back() == '!' && text[99999] == 'q'); large.close();
    say("a file that is not there", !std::ifstream("no such file") && !std::remove(name));
}
static void places()
{
    std::tm when{}; when.tm_year = 99, when.tm_mon = 11, when.tm_mday = 31, when.tm_hour = 23, when.tm_wday = 5;
    std::ostringstream out; out << std::put_time(&when, "%Y-%m-%d %H:%M %a %B");
    say("put_time", out.str() == "1999-12-31 23:00 Fri December");
    struct Comma : std::numpunct<char> { char do_decimal_point() const override { return ','; } char do_thousands_sep() const override { return '.'; } std::string do_grouping() const override { return "\3"; } };
    std::ostringstream money; money.imbue(std::locale(std::locale::classic(), new Comma)); money << 1234567 << ' ' << 2.5;
    say("a facet of its own", money.str() == "1.234.567 2,5");
    std::string word = "MiXed"; std::transform(word.begin(), word.end(), word.begin(), [](char c) { return std::tolower(c, std::locale::classic()); });
    say("tolower with a locale", word == "mixed");
    say("a locale keeps the name that it was asked for by", std::locale().name() == "C" && std::locale("C").name() == "C" && std::locale("").name() == "");
    std::string unknown; try { std::locale nowhere("Nowhere_Land.1"); } catch (const std::runtime_error &e) { unknown = e.what(); }
    say("a language that is not there", unknown == "bad locale name" && std::locale().name() == "C");
    std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>> convert;
    say("UTF-8 and back", convert.to_bytes(L"\u00e9\u20ac") == "\xc3\xa9\xe2\x82\xac" && convert.from_bytes("\xc3\xa9") == L"\u00e9");
    std::smatch found; const std::string text = "Track 12: Kyalami";
    say("regex", std::regex_match(text, found, std::regex("track (\\d+): (\\w+)", std::regex::icase)) && found[1] == "12" && found[2] == "Kyalami" && std::regex_replace(text, std::regex("[aeiou]"), "_") == "Tr_ck 12: Ky_l_m_");
    int code = -1; try { std::regex wrong("(a"); } catch (const std::regex_error &e) { code = e.code(); }
    say("a wrong regex", code == std::regex_constants::error_paren);
    std::random_device device; const unsigned one = device(), two = device(), three = device();
    say("random_device", one != two || two != three);
}
struct Counted { static int alive; int value; Counted(int v) : value(v) { ++alive; } Counted(const Counted &o) : value(o.value) { ++alive; } ~Counted() { --alive; } };
int Counted::alive;
static void kept()
{
    std::string what; std::exception_ptr one;
    try { throw std::runtime_error("kept for later"); } catch (...) { one = std::current_exception(); }
    try { std::rethrow_exception(one); } catch (const std::exception &e) { what = e.what(); }
    say("exception_ptr", one && what == "kept for later" && !std::current_exception());
    {
        std::exception_ptr two = std::make_exception_ptr(Counted(5)), three = two; int value = 0;
        try { std::rethrow_exception(three); } catch (const Counted &c) { value = c.value; }
        say("an object of its own in it", value == 5 && two == three && Counted::alive == 1);
    }
    say("and its end", Counted::alive == 0);
    try { std::function<void()>()(); } catch (const std::bad_function_call &e) { what = e.what(); }
    say("an empty function", what == "bad function call");
    std::string text("abc"); int n = 0;
    try { text.at(10); } catch (const std::out_of_range &) { ++n; }
    try { std::stoi("zero"); } catch (const std::invalid_argument &) { ++n; }
    try { text.resize(static_cast<size_t>(-1)); } catch (const std::length_error &) { ++n; }
    say("the library's own", n == 3);
    say("the text of an error", std::generic_category().message(2) == "no such file or directory" && std::error_code(2, std::system_category()) == std::errc::no_such_file_or_directory);
    std::promise<int> promise; std::future<int> future = promise.get_future(); promise.set_exception(std::make_exception_ptr(std::logic_error("through a promise")));
    try { future.get(); } catch (const std::logic_error &e) { what = e.what(); }
    say("through a promise", what == "through a promise");
    try { std::promise<int> p; p.get_future(); p.get_future(); } catch (const std::future_error &e) { what = e.code().message(); }
    say("future_error", what == "future already retrieved");
}
static void threads()
{
    std::mutex lock; std::condition_variable changed; int turn = 0, sum = 0; bool done = false;
    std::thread other([&] { for (int i = 0; i < 50; ++i) { std::unique_lock<std::mutex> l(lock); changed.wait(l, [&] { return turn == 1; }); sum += i; turn = 0; changed.notify_all(); } done = true; });
    for (int i = 0; i < 50; ++i) { std::unique_lock<std::mutex> l(lock); turn = 1; changed.notify_all(); changed.wait(l, [&] { return turn == 0; }); }
    other.join();
    say("two threads in turn", done && sum == 1225 && other.get_id() == std::thread::id());
    std::mutex quiet; std::condition_variable never; std::unique_lock<std::mutex> l(quiet);
    say("wait_for ends by time", never.wait_for(l, std::chrono::milliseconds(20)) == std::cv_status::timeout);
    std::recursive_mutex twice; twice.lock(), twice.lock(), twice.unlock(), twice.unlock();
    static std::once_flag once; int times = 0; for (int i = 0; i < 3; ++i) std::call_once(once, [&] { ++times; });
    say("call_once", times == 1);
    std::promise<int> promise; std::thread giver([&] { std::this_thread::sleep_for(std::chrono::milliseconds(5)); promise.set_value(11); });
    say("a value from a thread", promise.get_future().get() == 11); giver.join();
    std::thread a([] {}); int code = 0; a.join(); try { a.join(); } catch (const std::system_error &e) { code = e.code().value(); }
    say("joined twice", code == static_cast<int>(std::errc::invalid_argument));
}
int main()
{
    numbers(), buffers(), files(), places(), kept(), threads();
    std::cout << (failed ? "FAILED" : "all passed") << std::endl;
    return failed != 0;
}
