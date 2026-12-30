// Microsoft's C library for 32-bit programs that import it from msvcrt.dll: starting and ending, memory, sorting and numbers, and
// the variables that programs read. Text is in bridge_crt_text.cpp, files and time in bridge_crt_files.cpp, exceptions in
// bridge_crt_throw.cpp.
#include "bridge_crt.h"

#include <cstdlib>
#include <vector>

#include "crt_numbers.h"

extern "C" {
extern char **environ;
int rr95_rand(void);
void rr95_srand(unsigned seed);
}
uint32_t crt_letters(), crt_standard_files(), crt_class_table(const std::string &symbol);

int *crt_errno() { return &crt_own<int, struct Errno>(); }
static int *own__errno() { return crt_errno(); }
static int *own___doserrno() { return &(crt_own<int, struct DosErrno>() = static_cast<int>(GetLastError())); }
static int own__set_errno(int value) { return *crt_errno() = value, 0; }
static int own__get_errno(int *out) { return *out = *crt_errno(), 0; }

uint32_t crt_constant(const void *data, size_t size)
{
    static std::map<std::string, uint32_t> known;
    uint32_t &address = known[std::string(static_cast<const char *>(data), size)];
    return address ? address : address = guest_copy(data, size);
}
static uint32_t constant(const std::string &text) { return crt_constant(text.c_str(), text.size() + 1); }
static uint32_t constant(const std::u16string &text) { return crt_constant(text.c_str(), (text.size() + 1) * 2); }

// -- The variables of the library, and the words of the command line ------------------------------------------------------

// By Microsoft's rules for the arguments of a C program: 2n backslashes and a quote are n backslashes and the quote's work,
// 2n+1 are n backslashes and a quote, and two quotes inside a quoted part are one.
static std::vector<std::string> words_of(const char *line)
{
    std::vector<std::string> words(1);
    if (*line == '"') for (++line; *line && *line++ != '"';) words[0] += line[-1];
    else while (*line && *line != ' ' && *line != '\t') words[0] += *line++;
    for (;;) {
        while (*line == ' ' || *line == '\t') ++line;
        if (!*line) return words;
        std::string word;
        for (bool quoted = false; *line && (quoted || (*line != ' ' && *line != '\t'));) {
            size_t slashes = 0;
            while (*line == '\\') ++slashes, ++line;
            if (*line != '"') {
                word.append(slashes, '\\');
                if (*line && (quoted || (*line != ' ' && *line != '\t'))) word += *line++;
                continue;
            }
            word.append(slashes / 2, '\\');
            if (slashes % 2 || (quoted && line[1] == '"')) word += '"', line += slashes % 2 ? 1 : 2;
            else quoted = !quoted, ++line;
        }
        words.push_back(word);
    }
}
static std::string as_it_is(const std::string &text) { return text; }
static std::u16string wide(const std::string &text) { return to_wide64(text.data(), text.size()); }
template <class As> static uint32_t list_of(const std::vector<std::string> &all, As as) // addresses, and a null behind them
{
    std::vector<uint32_t> places;
    for (const std::string &one : all) places.push_back(constant(as(one)));
    places.push_back(0);
    return guest_copy(places.data(), places.size() * 4);
}
static std::vector<std::string> variables()
{
    std::vector<std::string> all;
    for (char **v = environ; *v; ++v) all.emplace_back(*v);
    return all;
}
static uint32_t word(uint32_t value) { return guest_copy(&value, 4); }
static uint32_t place_of(const std::string &name)
{
    if (name == "_iob") return crt_standard_files();
    if (name == "_pctype" || name == "_pwctype") return word(crt_letters());
    if (name == "_ctype") return crt_letters() - 2;
    if (name == "__mb_cur_max") return word(1);
    // The C locale, where a letter is a byte and no page of letters is named. Programs made with MinGW look here for each number with a point.
    if (name == "__lc_codepage" || name == "__lc_collate_cp" || name == "__setlc_active" || name == "__unguarded_readlc_active") return word(0);
    if (name == "__lc_handle") return guest_copy(std::vector<uint32_t>(6).data(), 24);
    if (name == "_dstbias") return word(static_cast<uint32_t>(-3600));
    if (name == "_adjust_fdiv" || name == "_fmode" || name == "_commode") return word(0);
    if (name == "_acmdln") return word(guest_command_line(false));
    if (name == "_wcmdln") return word(guest_command_line(true));
    if (name == "__argc") return word(static_cast<uint32_t>(words_of(crt_place<char>(guest_command_line(false))).size()));
    if (name == "__argv") return word(list_of(words_of(crt_place<char>(guest_command_line(false))), as_it_is));
    if (name == "__wargv") return word(list_of(words_of(crt_place<char>(guest_command_line(false))), wide));
    if (name == "_environ" || name == "__initenv") return word(list_of(variables(), as_it_is));
    if (name == "_wenviron" || name == "__winitenv") return word(list_of(variables(), wide));
    if (name == "_pgmptr") return word(constant(words_of(crt_place<char>(guest_command_line(false)))[0]));
    if (name == "_wpgmptr") return word(constant(wide(words_of(crt_place<char>(guest_command_line(false)))[0])));
    const DWORD version = GetVersion(), major = version & 255, minor = version >> 8 & 255;
    if (name == "_osver") return word(version >> 16 & 0x7fff);
    if (name == "_winmajor") return word(major);
    if (name == "_winminor") return word(minor);
    if (name == "_winver") return word(major << 8 | minor);
    if (name == "_osplatform") return word(2); // Windows NT
    if (name == "_HUGE") {
        const double infinite = HUGE_VAL;
        return guest_copy(&infinite, sizeof infinite);
    }
    if (name == "_timezone") return tzset(), word(static_cast<uint32_t>(timezone));
    if (name == "_daylight") return tzset(), word(static_cast<uint32_t>(daylight));
    if (name == "_tzname") return tzset(), list_of({tzname[0], tzname[1]}, as_it_is);
    if (name == "_sys_nerr") return word(43);
    if (name == "_sys_errlist") {
        std::vector<std::string> all;
        for (int i = 0; i < 44; ++i) all.emplace_back(std::strerror(i));
        return list_of(all, as_it_is);
    }
    // What msvcrt keeps about each open file. Parts of the library that sit in the program ask it whether a file holds wide text.
    enum { ONE = 64, EACH = 32, BLOCKS = 64 };
    if (name == "__badioinfo" || name == "__pioinfo") {
        std::vector<uint8_t> none(ONE * EACH);
        for (size_t i = 0; i < none.size(); i += ONE) std::memset(&none[i], 0xff, 4), none[i + 4] = name == "__pioinfo"; // no handle; open
        const uint32_t block = guest_copy(none.data(), none.size());
        if (name == "__badioinfo") return block;
        const std::vector<uint32_t> blocks(BLOCKS, block);
        return guest_copy(blocks.data(), sizeof(uint32_t) * BLOCKS);
    }
    if (name == "_mbctype" || name == "_mbcasemap") {
        uint8_t kinds[260] = {}; // from the letter -1 on: 4 begins a letter of two bytes, 8 ends one
        for (unsigned c = 0; name == "_mbctype" && kit_own_page() && kit_own_page()->leads[1] && c < 256; ++c)
            kinds[c + 1] = static_cast<uint8_t>((kit_lead_byte(CP_ACP, static_cast<BYTE>(c)) ? 4 : 0) | (c >= 0x40 && c != 0x7f && c != 0xff ? 8 : 0));
        return guest_copy(kinds, sizeof kinds);
    }
    if (name == "??_7exception@@6B@" || name == "??_7bad_cast@@6B@" || name == "??_7bad_typeid@@6B@" || name == "??_7__non_rtti_object@@6B@" || name == "??_7type_info@@6B@"
        || name == "??_7exception@std@@6B@" || name == "??_7bad_cast@std@@6B@" || name == "??_7bad_typeid@std@@6B@" || name == "??_7__non_rtti_object@std@@6B@" || name == "??_7bad_exception@std@@6B@")
        return crt_class_table(name);
    return 0;
}
uint32_t guest_data_symbol(const char *name)
{
    static std::map<std::string, uint32_t> known;
    auto found = known.find(name);
    return found != known.end() ? found->second : known[name] = place_of(name);
}
#define CRT_PLACE(name, data) {name, [](Cpu *c) { crt_finish(c, guest_data_symbol(data)); }}
#define CRT_VALUE(name, data) {name, [](Cpu *c) { crt_finish(c, M32(guest_data_symbol(data))); }}

template <bool Wide> static void main_arguments(Cpu *c) // count, words, variables, whether * and ? stand for files, how to start
{
    M32(argument(c, 0)) = M32(guest_data_symbol("__argc"));
    M32(argument(c, 1)) = M32(guest_data_symbol(Wide ? "__wargv" : "__argv"));
    M32(argument(c, 2)) = M32(guest_data_symbol(Wide ? "_wenviron" : "_environ"));
    crt_finish(c, 0);
}
static void own__initterm(const guest_u32 *from, const guest_u32 *to) { for (; from < to; ++from) if (*from) guest_callback(*from, nullptr, 0); }
static int own__initterm_e(const guest_u32 *from, const guest_u32 *to)
{
    int wrong = 0;
    for (; from < to && !wrong; ++from) if (*from) wrong = static_cast<int>(guest_callback(*from, nullptr, 0));
    return wrong;
}

// -- Ending ------------------------------------------------------------------------------------------------------

static std::vector<uint32_t> at_end; // what atexit was given, for the last to be called first
static GuestCall own__onexit(GuestCall function) { return at_end.push_back(function.address), function; }
static int own_atexit(GuestCall function) { return at_end.push_back(function.address), 0; }
// A DLL has a table of its own, which grows. Its start-up code calls what is in there.
static GuestCall own___dllonexit(GuestCall function, uint32_t *begin, uint32_t *end)
{
    if (!*begin) return {0};
    const uint32_t used = *end - *begin;
    if (used + 4 > guest_size(*begin)) {
        const uint32_t more = guest_alloc(std::max<uint32_t>(2 * used, 128));
        if (!more) return {0};
        std::memcpy(&M8(more), &M8(*begin), used);
        guest_free(*begin);
        *begin = more, *end = more + used;
    }
    M32(*end) = function.address, *end += 4;
    return function;
}
static void own__cexit()
{
    while (!at_end.empty()) {
        const uint32_t function = at_end.back();
        at_end.pop_back();
        if (function) guest_callback(function, nullptr, 0);
    }
    std::fflush(nullptr);
}
static void own__c_exit() { std::fflush(nullptr); }
static void own__exit(int code) { std::fflush(nullptr), last_words(code), ExitProcess(static_cast<UINT>(code)); }
static void own_exit(int code) { own__cexit(), last_words(code), ExitProcess(static_cast<UINT>(code)); }
static void own_abort() { std::fflush(nullptr), kit_tell("the program called abort\n"), last_words(3), std::_Exit(3); }
static GuestCall terminate_handler;
static GuestCall own_set_terminate(GuestCall function) { return std::exchange(terminate_handler, function); }
void crt_terminate()
{
    if (terminate_handler.address) guest_callback(terminate_handler.address, nullptr, 0);
    own_abort();
}
static void own_terminate() { crt_terminate(); }
static void own__amsg_exit(int code)
{
    std::fflush(nullptr), std::fprintf(stderr, "the program's C library ended it with runtime error R60%02d\n", code);
    own__exit(255);
}
static void own__purecall() { guest_stop("it called a method that no class of the object has"); }
static void own__assert(const char *what, const char *file, unsigned line) { guest_stop("%s (%s, line %u) is not true, says the program", what, file, line); }
static int own__XcptFilter(unsigned, void *) { return 0; } // the search goes on, and ends with the program's last filter

static GuestCall signal_handlers[32];
static GuestCall own_signal(int number, GuestCall handler)
{
    if (number <= 0 || number >= 32) return *crt_errno() = EINVAL, GuestCall{~0u};
    return std::exchange(signal_handlers[number], handler);
}
static int own_raise(int number) // 0 stands for what happens without a handler: the program ends; 1 for nothing
{
    if (number <= 0 || number >= 32) return *crt_errno() = EINVAL, -1;
    const uint32_t handler = signal_handlers[number].address;
    if (handler == 1) return 0;
    signal_handlers[number] = {0};
    if (!handler && number == 22 /* SIGABRT */) own_abort();
    if (!handler) own__exit(3);
    const uint32_t argument = static_cast<uint32_t>(number);
    return guest_callback(handler, &argument, 1), 0;
}
static void raw___pxcptinfoptrs(Cpu *c) { crt_finish(c, crt_constant("\0\0\0", 4)); } // what a handler of a fault finds there: only raise calls them, so nothing

// Settings that change nothing here.
static int own_nothing() { return 0; }
static void own__lock(int) {} // the program's threads take turns, and none stops in the middle of these

// -- The processor's own settings for numbers with a point ------------------------------------------------------------

enum : uint32_t { MASKS = 0x8001f, ROUNDING = 0x300, PRECISION = 0x30000, INFINITY_KIND = 0x40000 };
static const uint32_t mask_bits[][2] = {{0x10, 1}, {0x80000, 2}, {8, 4}, {4, 8}, {2, 0x10}, {1, 0x20}}; // the library's, and the processor's
static uint32_t settings(const Cpu *c)
{
    uint32_t out = (c->fcw >> 10 & 3) << 8 | (c->fcw & 0x1000 ? INFINITY_KIND : 0);
    for (auto [ours, theirs] : mask_bits) if (c->fcw & theirs) out |= ours;
    const uint32_t precision = c->fcw >> 8 & 3;
    return out | (precision == 3 ? 0 : precision == 2 ? 0x10000 : 0x20000);
}
static uint32_t set_settings(uint32_t value, uint32_t mask)
{
    Cpu *c = guest_cpu();
    const uint32_t now = (settings(c) & ~mask) | (value & mask), rounding = now >> 8 & 3, precision = now >> 16 & 3;
    uint32_t word = rounding << 10 | (precision == 0 ? 0x300 : precision == 1 ? 0x200 : 0) | (now & INFINITY_KIND ? 0x1000 : 0) | 0x40, masks = 0;
    for (auto [ours, theirs] : mask_bits) if (now & ours) masks |= theirs;
    c->fcw = word | masks;
    c->mxcsr = (c->mxcsr & ~0x7f80u) | masks << 7 | rounding << 13;
    return settings(c);
}
unsigned crt_float_settings(unsigned value, unsigned mask) { return set_settings(value, mask); }
static unsigned own__control87(unsigned value, unsigned mask) { return set_settings(value, mask); }
static unsigned own__controlfp(unsigned value, unsigned mask) { return set_settings(value, mask & ~0x80000u); }
static int own__controlfp_s(unsigned *now, unsigned value, unsigned mask)
{
    const unsigned result = own__controlfp(value, mask);
    return now ? *now = result, 0 : 0;
}
static unsigned own__statusfp()
{
    unsigned out = 0;
    for (auto [ours, theirs] : mask_bits) if (guest_cpu()->fsw & theirs) out |= ours;
    return out;
}
static unsigned own__clearfp()
{
    const unsigned out = own__statusfp();
    return guest_cpu()->fsw &= ~0xffu, guest_cpu()->mxcsr &= ~0x3fu, out;
}
unsigned crt_float_status(bool clear) { return clear ? own__clearfp() : own__statusfp(); }
static void own__fpreset() { guest_cpu()->fcw = 0x27f, guest_cpu()->fsw = 0, guest_cpu()->top = 0, guest_cpu()->mxcsr = 0x1f80; }

// -- Memory ------------------------------------------------------------------------------------------------------------------

static void *own_malloc(unsigned size)
{
    const uint32_t block = guest_alloc(size);
    if (!block) *crt_errno() = ENOMEM;
    return crt_place(block);
}
static void *own_calloc(unsigned count, unsigned size)
{
    const uint64_t total = static_cast<uint64_t>(count) * size;
    if (total > 0x7fffffffu) return *crt_errno() = ENOMEM, nullptr;
    void *block = own_malloc(static_cast<unsigned>(total));
    return block ? std::memset(block, 0, static_cast<size_t>(total)) : nullptr;
}
static void own_free(void *block) { crt_free(block); }
static unsigned own__msize(void *block) { return block ? guest_size(guest_address(block)) : ~0u; }
static void *own_realloc(void *old, unsigned size)
{
    if (!old) return own_malloc(size);
    if (!size) return crt_free(old), nullptr;
    void *fresh = own_malloc(size);
    if (!fresh) return nullptr;
    std::memcpy(fresh, old, std::min(size, own__msize(old)));
    return crt_free(old), fresh;
}
static void *own__recalloc(void *old, unsigned count, unsigned size)
{
    const uint64_t total = static_cast<uint64_t>(count) * size;
    if (total > 0x7fffffffu) return *crt_errno() = ENOMEM, nullptr;
    const unsigned before = old ? own__msize(old) : 0;
    void *fresh = own_realloc(old, static_cast<unsigned>(total));
    if (fresh && total > before) std::memset(static_cast<char *>(fresh) + before, 0, static_cast<size_t>(total) - before);
    return fresh;
}
static void *own__expand(void *block, unsigned size) { return block && size <= own__msize(block) ? block : nullptr; } // it never moves
static int own__heapchk() { return -2; } // _HEAPOK
static int own__heapwalk(void *) { return -5; } // _HEAPEND
static void *own__aligned_malloc(unsigned size, unsigned alignment) // the word before it tells where the whole block begins
{
    alignment = std::max(alignment, 16u);
    if (alignment & (alignment - 1) || size > 0x7fffffffu - alignment) return *crt_errno() = EINVAL, nullptr;
    const uint32_t whole = guest_alloc(size + alignment + 4);
    if (!whole) return *crt_errno() = ENOMEM, nullptr;
    const uint32_t block = (whole + 4 + alignment - 1) & ~(alignment - 1);
    M32(block - 4) = whole;
    return crt_place(block);
}
static void own__aligned_free(void *block) { if (block) guest_free(M32(guest_address(block) - 4)); }
static void *own__aligned_realloc(void *old, unsigned size, unsigned alignment)
{
    if (!size) return own__aligned_free(old), nullptr;
    void *fresh = own__aligned_malloc(size, alignment);
    if (!fresh || !old) return fresh;
    const uint32_t at = guest_address(old), whole = M32(at - 4);
    std::memcpy(fresh, old, std::min(size, guest_size(whole) - (at - whole)));
    return own__aligned_free(old), fresh;
}
static void *own_memmove(void *to, const void *from, size_t count) { return count ? std::memmove(to, from, count) : to; }
static void *own_memset(void *to, int value, size_t count) { return count ? std::memset(to, value, count) : to; }
static int own_memcmp(const void *a, const void *b, size_t count) { return count ? std::memcmp(a, b, count) : 0; }

// -- Sorting, searching and chance ---------------------------------------------------------------------------------------

static int asked(GuestCall compare, const void *a, const void *b)
{
    const uint32_t both[] = {guest_address(a), guest_address(b)};
    return static_cast<int>(guest_callback(compare.address, both, 2));
}
static int asked_with(GuestCall compare, uint32_t with, const void *a, const void *b)
{
    const uint32_t all[] = {with, guest_address(a), guest_address(b)};
    return static_cast<int>(guest_callback(compare.address, all, 3));
}
// Equal elements keep their order. The program's function sees them in a copy, which stays as it is until the end.
template <class Less> static void sort_stable(char *base, unsigned count, unsigned size, Less less)
{
    if (count < 2 || !size) return;
    const uint32_t copy = guest_copy(base, static_cast<size_t>(count) * size);
    if (!copy) return sort(base, count, size, less);
    std::vector<uint32_t> order(count);
    for (unsigned i = 0; i < count; ++i) order[i] = copy + i * size;
    std::stable_sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) { return less(crt_place<char>(a), crt_place<char>(b)); });
    for (unsigned i = 0; i < count; ++i) std::memcpy(base + static_cast<size_t>(i) * size, &M8(order[i]), size);
    guest_free(copy);
}
static void own_qsort(char *base, unsigned count, unsigned size, GuestCall compare)
    { sort_stable(base, count, size, [&](const char *a, const char *b) { return asked(compare, a, b) < 0; }); }
static void own_qsort_s(char *base, unsigned count, unsigned size, GuestCall compare, uint32_t with)
    { sort_stable(base, count, size, [&](const char *a, const char *b) { return asked_with(compare, with, a, b) < 0; }); }
static const void *own_bsearch(const void *key, const char *base, unsigned count, unsigned size, GuestCall compare)
{
    for (size_t low = 0, high = count; low < high;) {
        const size_t middle = (low + high) / 2;
        const int order = asked(compare, key, base + middle * size);
        if (!order) return base + middle * size;
        if (order < 0) high = middle; else low = middle + 1;
    }
    return nullptr;
}
static const void *own__lfind(const void *key, const char *base, unsigned *count, unsigned size, GuestCall compare)
{
    for (size_t i = 0; i < *count; ++i) if (!asked(compare, key, base + i * size)) return base + i * size;
    return nullptr;
}
static const void *own__lsearch(const void *key, char *base, unsigned *count, unsigned size, GuestCall compare)
{
    if (const void *found = own__lfind(key, base, count, size, compare)) return found;
    return std::memcpy(base + static_cast<size_t>((*count)++) * size, key, size);
}
static int own_rand() { return rr95_rand(); }
static void own_srand(unsigned seed) { rr95_srand(seed); }
static int own_rand_s(unsigned *out) { return arc4random_buf(out, sizeof *out), 0; }

// -- The environment -------------------------------------------------------------------------------------------------------------

static const char *own_getenv(const char *name) { return std::getenv(name); }
static uint32_t own__wgetenv(const WCHAR *name)
{
    const char *value = std::getenv(to_narrow64(name, text_length64(name)).c_str());
    return value ? constant(wide(value)) : 0;
}
static int own__putenv(const char *text)
{
    const std::string all = text;
    const size_t is = all.find('=');
    if (is == std::string::npos) return -1;
    return is + 1 == all.size() ? unsetenv(all.substr(0, is).c_str()) : setenv(all.substr(0, is).c_str(), all.c_str() + is + 1, 1);
}
static int own__wputenv(const WCHAR *text) { return own__putenv(to_narrow64(text, text_length64(text)).c_str()); }
static int own__putenv_s(const char *name, const char *value) { return *value ? setenv(name, value, 1) : unsetenv(name); }
static int own_getenv_s(size_t *needed, char *out, size_t room, const char *name)
{
    const char *value = std::getenv(name);
    *needed = value ? std::strlen(value) + 1 : 0;
    if (!value) return (room ? *out = 0 : 0), 0;
    return *needed > room ? ERANGE : (std::memcpy(out, value, *needed), 0);
}
static void own__searchenv(const char *file, const char *variable, char *out)
{
    const char *list = std::getenv(variable);
    std::string folders = std::string(".;") + (list ? list : "");
    for (size_t at = 0, end; at < folders.size(); at = end + 1) {
        end = std::min(folders.find(';', at), folders.size());
        const std::string path = end - at == 1 ? file : folders.substr(at, end - at) + "\\" + file;
        if (path.size() < MAX_PATH && GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES) return void(std::strcpy(out, path.c_str()));
    }
    *out = 0;
}
static int own__getpid() { return static_cast<int>(GetCurrentProcessId()); }
static int own_system(const char *command) { return command ? *crt_errno() = ENOENT, -1 : 0; } // there is no command line to run it
static void own__sleep(unsigned milliseconds) { Sleep(milliseconds); }
static int own__beep(unsigned, unsigned) { return 0; }

// -- Numbers that lie on the processor's stack instead: what a compiler calls for sin(x) and the like ------------------------

typedef double (*One)(double);
typedef double (*Two)(double, double);
template <One F> static void on_stack(Cpu *c) { crt_push(c, F(crt_pop(c))), c->esp += 4; }
template <Two F> static void two_on_stack(Cpu *c)
{
    const double second = crt_pop(c), first = crt_pop(c);
    crt_push(c, F(first, second)), c->esp += 4;
}
static void raw__ftol(Cpu *c) // to a whole number of 64 bits, towards zero; it takes the number off the stack
{
    const auto value = static_cast<uint64_t>(fpu_int(std::trunc(crt_pop(c)), 64));
    c->eax = static_cast<uint32_t>(value), c->edx = static_cast<uint32_t>(value >> 32), c->esp += 4;
}

#define CRT_NOTHING(name) CRT_AS(name, own_nothing)
#define CRT_STACK(name, function) {name, on_stack<static_cast<One>(&::function)>}
#define CRT_STACK2(name, function) {name, two_on_stack<static_cast<Two>(&::function)>}
#define CRT_MATH(name) {#name, cdecl_call<static_cast<One>(&::name)>}
#define CRT_MATH2(name) {#name, cdecl_call<static_cast<Two>(&::name)>}
#define CRT_BESSEL(name, function) {name, cdecl_call<static_cast<One>(&::function)>}
BRIDGE_TABLE(guest_bridge_crt) {
    CRT(_errno), CRT(__doserrno), CRT(_set_errno), CRT(_get_errno), {"__getmainargs", main_arguments<false>}, {"__wgetmainargs", main_arguments<true>}, CRT(_initterm), CRT(_initterm_e),
    CRT_PLACE("__p__fmode", "_fmode"), CRT_PLACE("__p__commode", "_commode"), CRT_PLACE("__p__acmdln", "_acmdln"), CRT_PLACE("__p__wcmdln", "_wcmdln"), CRT_PLACE("__p___argc", "__argc"),
    CRT_PLACE("__p___argv", "__argv"), CRT_PLACE("__p___wargv", "__wargv"), CRT_PLACE("__p__environ", "_environ"), CRT_PLACE("__p__wenviron", "_wenviron"),
    CRT_PLACE("__p___initenv", "__initenv"), CRT_PLACE("__p___winitenv", "__winitenv"), CRT_PLACE("__p__pgmptr", "_pgmptr"), CRT_PLACE("__p__wpgmptr", "_wpgmptr"),
    CRT_PLACE("__p__osver", "_osver"), CRT_PLACE("__p__winver", "_winver"), CRT_PLACE("__p__winmajor", "_winmajor"), CRT_PLACE("__p__winminor", "_winminor"), CRT_PLACE("__p__pctype", "_pctype"),
    CRT_PLACE("__p__timezone", "_timezone"), CRT_PLACE("__p__daylight", "_daylight"), CRT_PLACE("__p__tzname", "_tzname"), CRT_PLACE("__p__mbctype", "_mbctype"), CRT_PLACE("__p___mb_cur_max", "__mb_cur_max"),
    CRT(_onexit), CRT(atexit), CRT_AS("_crt_atexit", own_atexit), CRT_AS("_Exit", own__exit), CRT_AS("quick_exit", own__exit), CRT(__dllonexit), CRT(_cexit), CRT(_c_exit), CRT(_exit), CRT(exit), CRT(abort), CRT(terminate), CRT(set_terminate), CRT_AS("?terminate@@YAXXZ", own_terminate),
    CRT_AS("?set_terminate@@YAP6AXXZP6AXXZ@Z", own_set_terminate),
    CRT(_amsg_exit), CRT(_purecall), CRT(_assert), CRT(_XcptFilter), CRT(signal), CRT(raise), {"__pxcptinfoptrs", raw___pxcptinfoptrs}, CRT(_lock), CRT_AS("_unlock", own__lock),
    CRT_NOTHING("__set_app_type"), CRT_NOTHING("__setusermatherr"), CRT_NOTHING("_set_error_mode"), CRT_NOTHING("_set_invalid_parameter_handler"), CRT_NOTHING("_set_purecall_handler"),
    CRT_NOTHING("_set_new_mode"), CRT_NOTHING("_callnewh"), CRT_NOTHING("?_set_new_handler@@YAP6AHI@ZP6AHI@Z@Z"), CRT_NOTHING("?set_new_handler@@YAP6AXXZP6AXXZ@Z"), CRT_NOTHING("?_set_new_mode@@YAHH@Z"),
    CRT_NOTHING("_heapmin"), CRT_NOTHING("_set_sbh_threshold"), CRT_NOTHING("_get_sbh_threshold"), CRT_NOTHING("__lconv_init"), CRT_NOTHING("_resetstkoflw"),
    CRT(_control87), CRT(_controlfp), CRT(_controlfp_s), CRT(_statusfp), CRT(_clearfp), CRT(_fpreset), CRT_PLACE("__fpecode", "_commode"),
    CRT(malloc), CRT(calloc), CRT(realloc), CRT(_recalloc), CRT(free), CRT(_msize), CRT(_expand), CRT(_heapchk), CRT(_heapwalk), CRT(_aligned_malloc), CRT(_aligned_realloc), CRT(_aligned_free),
    CRT_AS("??2@YAPAXI@Z", own_malloc), CRT_AS("??_U@YAPAXI@Z", own_malloc), CRT_AS("??3@YAXPAX@Z", own_free), CRT_AS("??_V@YAXPAX@Z", own_free),
    CRT(memmove), CRT_AS("memcpy", own_memmove), CRT(memset), CRT(memcmp), CRT(memcpy_s), CRT(memmove_s), CRT(_memicmp), CRT(qsort), CRT(qsort_s), CRT(bsearch), CRT(_lfind), CRT(_lsearch),
    CRT(rand), CRT(srand), CRT(rand_s), CRT(abs), CRT_AS("labs", own_abs), CRT_AS("_abs64", own_llabs), CRT(div), CRT_AS("ldiv", own_div), CRT(_rotl), CRT(_rotr), CRT_AS("_lrotl", own__rotl),
    CRT_AS("_lrotr", own__rotr), CRT(_rotl64), CRT(_rotr64), CRT(_byteswap_ulong), CRT(_byteswap_ushort), CRT(_byteswap_uint64),
    CRT(getenv), CRT(_wgetenv), CRT(_putenv), CRT(_wputenv), CRT(_putenv_s), CRT(getenv_s), CRT(_searchenv), CRT(_getpid), CRT(system), CRT(_sleep), CRT(_beep),
    CRT_MATH(sin), CRT_MATH(cos), CRT_MATH(tan), CRT_MATH(asin), CRT_MATH(acos), CRT_MATH(atan), CRT_MATH(sinh), CRT_MATH(cosh), CRT_MATH(tanh), CRT_MATH(exp), CRT_MATH(log), CRT_MATH(log10),
    CRT_MATH(sqrt), CRT_MATH(ceil), CRT_MATH(floor), CRT_MATH(fabs), CRT_MATH2(atan2), CRT_MATH2(pow), CRT_MATH2(fmod), CRT(modf), CRT(frexp), CRT(ldexp), CRT(_hypot), CRT_AS("hypot", own__hypot),
    CRT(_copysign), CRT(_chgsign), CRT(_finite), CRT(_isnan), CRT(_fpclass), CRT(_nextafter), CRT_AS("_logb", own_logb), CRT_AS("_scalb", own_scalbn), CRT_BESSEL("_j0", j0),
    CRT_BESSEL("_j1", j1), CRT_BESSEL("_y0", y0), CRT_BESSEL("_y1", y1),
    CRT_STACK("_CIsin", sin), CRT_STACK("_CIcos", cos), CRT_STACK("_CItan", tan), CRT_STACK("_CIasin", asin), CRT_STACK("_CIacos", acos), CRT_STACK("_CIatan", atan), CRT_STACK("_CIsinh", sinh),
    CRT_STACK("_CIcosh", cosh), CRT_STACK("_CItanh", tanh), CRT_STACK("_CIexp", exp), CRT_STACK("_CIlog", log), CRT_STACK("_CIlog10", log10), CRT_STACK("_CIsqrt", sqrt),
    CRT_STACK2("_CIatan2", atan2), CRT_STACK2("_CIpow", pow), CRT_STACK2("_CIfmod", fmod), {"_ftol", raw__ftol}, {"_ftol2", raw__ftol}, {"_ftol2_sse", raw__ftol}, {nullptr, nullptr},
};
