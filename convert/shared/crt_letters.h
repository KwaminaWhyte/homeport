// The _mbs functions of Microsoft's C library: text in the program's code page, where a letter may have two bytes. In page 1252 each
// has one, and they are the plain ones of crt_text.h, which takes this in.

static size_t letter_bytes(const char *text) { return static_cast<size_t>(kit_letter_size(text, 2)); }
static size_t letter_bytes(const uint8_t *text) { return letter_bytes(reinterpret_cast<const char *>(text)); }
static bool one_byte_each() { return !kit_own_page() || !kit_own_page()->leads[1]; }
static unsigned letter_at(const char *text) // both bytes, the first one above
{
    const auto *p = reinterpret_cast<const uint8_t *>(text);
    return letter_bytes(text) > 1 ? static_cast<unsigned>(p[0] << 8 | p[1]) : *p;
}

static uint8_t *own__mbsinc(uint8_t *text) { return text + letter_bytes(text); }
static uint8_t *own__mbsdec(uint8_t *start, uint8_t *text)
{
    return text > start ? reinterpret_cast<uint8_t *>(CharPrevA(reinterpret_cast<char *>(start), reinterpret_cast<char *>(text))) : nullptr;
}
static size_t letter_count(const char *text)
{
    size_t n = 0;
    for (; *text; text += letter_bytes(text)) ++n;
    return n;
}
static size_t bytes_of(const char *text, size_t letters) // that so many letters have
{
    const char *at = text;
    while (letters-- && *at) at += letter_bytes(at);
    return static_cast<size_t>(at - text);
}
static const char *letter_found(const char *text, unsigned letter)
{
    for (;; text += letter_bytes(text)) {
        if (letter_at(text) == letter) return text;
        if (!*text) return nullptr;
    }
}
static const char *letter_found_last(const char *text, unsigned letter)
{
    const char *found = nullptr;
    for (;; text += letter_bytes(text)) {
        if (letter_at(text) == letter) found = text;
        if (!*text) return found;
    }
}
static const char *letters_found(const char *text, const char *part)
{
    const size_t n = length(part);
    for (;; text += letter_bytes(text)) {
        if (!compared64(text, part, n, false)) return text;
        if (!*text) return nullptr;
    }
}
template <bool Of> static size_t letter_span(const char *text, const char *set) // in bytes
{
    const char *at = text;
    while (*at && (letter_found(set, letter_at(at)) != nullptr) == Of) at += letter_bytes(at);
    return static_cast<size_t>(at - text);
}
static const char *any_letter(const char *text, const char *set) { return text += letter_span<false>(text, set), *text ? text : nullptr; }
static char *next_letters(char *text, const char *between)
{
    char *&next = crt_own<char *, struct NextLetters>();
    if (!text && !(text = next)) return nullptr;
    text += letter_span<true>(text, between);
    if (!*text) return next = nullptr, nullptr;
    char *end = text + letter_span<false>(text, between);
    next = *end ? end + letter_bytes(end) : nullptr;
    return *end = 0, text;
}
static char *letters_copied(char *to, const char *from, size_t letters)
{
    const size_t n = bytes_of(from, letters), more = letters - std::min(letters, letter_count(std::string(from, n).c_str()));
    std::memmove(to, from, n), std::memset(to + n, 0, more);
    return to;
}
static char *letters_joined(char *to, const char *from, size_t letters) { return joined_part(to, from, bytes_of(from, letters)); }
// A letter that would be cut in the middle is left out.
static char *letter_bytes_joined(char *to, const char *from, size_t count)
{
    size_t n = 0;
    while (from[n] && n + letter_bytes(from + n) <= count) n += letter_bytes(from + n);
    return joined_part(to, from, n);
}
static int letters_compared(const char *a, const char *b, size_t letters) { return compared64(a, b, std::max(bytes_of(a, letters), bytes_of(b, letters)), false); }
static int letters_folded(const char *a, const char *b, size_t left, size_t right)
{
    return !kit_own_page() ? compared64(a, b, left, true) : CompareStringA(0, NORM_IGNORECASE, a, static_cast<int>(length_up_to(a, left)), b, static_cast<int>(length_up_to(b, right))) - CSTR_EQUAL;
}
static int letters_fold(const char *a, const char *b) { return letters_folded(a, b, ~0ull, ~0ull); }
static int letter_bytes_fold(const char *a, const char *b, size_t count) { return letters_folded(a, b, count, count); }
static int letters_fold_part(const char *a, const char *b, size_t letters)
    { return !letters ? 0 : one_byte_each() ? letters_folded(a, b, letters, letters) : letters_folded(a, b, bytes_of(a, letters), bytes_of(b, letters)); }
static char *letters_lowered(char *text) { return kit_own_page() ? CharLowerA(text) : lowered(text); }
static char *letters_raised(char *text) { return kit_own_page() ? CharUpperA(text) : raised(text); }
static char *letters_turned(char *text)
{
    std::string out;
    for (const char *at = text; *at; at += letter_bytes(at)) out.insert(0, at, letter_bytes(at));
    return static_cast<char *>(std::memcpy(text, out.c_str(), out.size() + 1));
}
static unsigned own__mbsnextc(const uint8_t *text) { return letter_bytes(text) > 1 ? static_cast<unsigned>(text[0] << 8 | text[1]) : *text; }
static int own__mbbtype(uint8_t byte, int before)
{
    enum { SINGLE = 0, FIRST = 1, SECOND = 2, WRONG = -1 };
    if (before == FIRST) return byte >= 0x40 && byte != 0x7f && byte != 0xff ? SECOND : WRONG;
    return own___ismbblead(byte) ? FIRST : SINGLE;
}
static int own__ismbbtrail(unsigned c) { return kit_own_page() && kit_own_page()->leads[1] && c >= 0x40 && c < 0xff && c != 0x7f ? 8 : 0; } // _M2
static size_t own__mbclen(const uint8_t *text) { return letter_bytes(text); }
static int own_mblen(const char *text, size_t room) { return !text || !*text ? 0 : room ? kit_letter_size(text, static_cast<int>(std::min<size_t>(room, 2))) : -1; }
static int own__getmbcp() { return kit_own_page() && kit_own_page()->leads[1] ? static_cast<int>(GetACP()) : 0; }
static int own__setmbcp(int) { return 0; }
