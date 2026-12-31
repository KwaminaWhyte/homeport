// std::string as programs of Visual C++ 2003 know it. They read its length and its text by themselves, so the places are theirs: seen in the
// code of Advanced Strategic Command 1.16.4 (GPL), which looks at +20 for the length, at +24 for the room and at +4 for the text or a pointer to it.
// What the functions do is from the C++ standard of 1998. Functions with iterators are not here: no program at hand shows how those are laid out.
#pragma once
typedef unsigned int size_t;
extern "C" {
__declspec(dllimport) void *__cdecl malloc(size_t);
__declspec(dllimport) void __cdecl free(void *);
void *__cdecl memcpy(void *, const void *, size_t);
void *__cdecl memmove(void *, const void *, size_t);
void *__cdecl memset(void *, int, size_t);
int __cdecl memcmp(const void *, const void *, size_t);
size_t __cdecl strlen(const char *);
}
#ifndef KIT_OLD // __declspec(dllexport) in the library, dllimport in a program that is tried with it
#define KIT_OLD __declspec(dllexport)
#endif

namespace std {
[[noreturn]] KIT_OLD void __cdecl _Nomemory(); // throws bad_alloc
[[noreturn]] void wrong_place();               // throws out_of_range
[[noreturn]] void too_long();                  // throws length_error

template <class E> struct char_traits {};
template <class T> class allocator {};
template <class T, class A> class _String_val { // holds the allocator, which has nothing in it
public:
    _String_val() {}
    _String_val(const _String_val &) {}
    _String_val &operator=(const _String_val &) { return *this; }
protected:
    A allocator_;
};

template <class E, class Tr, class A> class basic_string : public _String_val<E, A> {
public:
    static const size_t npos;
    basic_string() { begin(); }
    explicit basic_string(const A &) { begin(); }
    basic_string(const basic_string &s) : _String_val<E, A>(s) { begin(), assign(s); }
    basic_string(const basic_string &s, size_t at, size_t n) { begin(), assign(s, at, n); }
    basic_string(const basic_string &s, size_t at, size_t n, const A &) { begin(), assign(s, at, n); }
    basic_string(const E *s, size_t n) { begin(), assign(s, n); }
    basic_string(const E *s, size_t n, const A &) { begin(), assign(s, n); }
    basic_string(const E *s) { begin(), assign(s); }
    basic_string(const E *s, const A &) { begin(), assign(s); }
    basic_string(size_t n, E c) { begin(), assign(n, c); }
    basic_string(size_t n, E c, const A &) { begin(), assign(n, c); }
    ~basic_string() { if (room >= SMALL) free(large); begin(); }

    basic_string &operator=(const basic_string &s) { return assign(s); }
    basic_string &operator=(const E *s) { return assign(s); }
    basic_string &operator=(E c) { return assign(1, c); }
    basic_string &operator+=(const basic_string &s) { return append(s); }
    basic_string &operator+=(const E *s) { return append(s); }
    basic_string &operator+=(E c) { return append(1, c); }
    basic_string &append(const basic_string &s) { return append(s, 0, npos); }
    basic_string &append(const basic_string &s, size_t at, size_t n) { return replace(used, 0, s, at, n); }
    basic_string &append(const E *s, size_t n) { return replace(used, 0, s, n); }
    basic_string &append(const E *s) { return append(s, strlen(s)); }
    basic_string &append(size_t n, E c) { return replace(used, 0, n, c); }
    basic_string &assign(const basic_string &s) { return this == &s ? *this : assign(s, 0, npos); }
    basic_string &assign(const basic_string &s, size_t at, size_t n) { return replace(0, npos, s, at, n); }
    basic_string &assign(const E *s, size_t n) { return replace(0, npos, s, n); }
    basic_string &assign(const E *s) { return assign(s, strlen(s)); }
    basic_string &assign(size_t n, E c) { return replace(0, npos, n, c); }
    basic_string &insert(size_t to, const basic_string &s) { return insert(to, s, 0, npos); }
    basic_string &insert(size_t to, const basic_string &s, size_t at, size_t n) { return replace(to, 0, s, at, n); }
    basic_string &insert(size_t to, const E *s, size_t n) { return replace(to, 0, s, n); }
    basic_string &insert(size_t to, const E *s) { return insert(to, s, strlen(s)); }
    basic_string &insert(size_t to, size_t n, E c) { return replace(to, 0, n, c); }
    basic_string &erase(size_t at = 0, size_t n = npos) { return make_way(at, n, 0), *this; }
    basic_string &replace(size_t to, size_t old, const basic_string &s) { return replace(to, old, s, 0, npos); }
    basic_string &replace(size_t to, size_t old, const basic_string &s, size_t at, size_t n)
    {
        if (at > s.used) wrong_place();
        return replace(to, old, s.text() + at, n < s.used - at ? n : s.used - at);
    }
    basic_string &replace(size_t to, size_t old, const E *s, size_t n)
    {
        if (n && s >= text() && s <= text() + used) { // a part of this text itself: from a copy, for it moves
            const basic_string part = copy_of(s, n);
            return replace(to, old, part.text(), n);
        }
        E *const place = make_way(to, old, n);
        if (n) memcpy(place, s, n);
        return *this;
    }
    basic_string &replace(size_t to, size_t old, const E *s) { return replace(to, old, s, strlen(s)); }
    basic_string &replace(size_t to, size_t old, size_t n, E c)
    {
        E *const place = make_way(to, old, n);
        if (n) memset(place, static_cast<unsigned char>(c), n);
        return *this;
    }

    E &at(size_t i) { return i < used ? text()[i] : (wrong_place(), *text()); }
    const E &at(size_t i) const { return i < used ? text()[i] : (wrong_place(), *text()); }
    E &operator[](size_t i) { return text()[i]; }
    const E &operator[](size_t i) const { return text()[i]; }
    const E *c_str() const { return text(); }
    const E *data() const { return text(); }
    size_t length() const { return used; }
    size_t size() const { return used; }
    size_t max_size() const { return npos - 1; }
    size_t capacity() const { return room; }
    bool empty() const { return !used; }
    void resize(size_t n) { resize(n, E()); }
    void resize(size_t n, E c) { n <= used ? erase(n) : append(n - used, c); }
    void reserve(size_t n = 0)
    {
        if (n <= room) return;
        const size_t before = used;
        make_way(used, 0, n - used), finish(before);
    }
    size_t copy(E *to, size_t n, size_t at = 0) const
    {
        if (at > used) wrong_place();
        if (n > used - at) n = used - at;
        return memcpy(to, text() + at, n), n;
    }
    void swap(basic_string &other)
    {
        char kept[sizeof *this]; // it holds no pointer into itself
        memcpy(kept, this, sizeof *this), memcpy(static_cast<void *>(this), &other, sizeof *this), memcpy(static_cast<void *>(&other), kept, sizeof *this);
    }
    basic_string substr(size_t at = 0, size_t n = npos) const { return basic_string(*this, at, n); }

    size_t find(const basic_string &s, size_t at = 0) const { return find(s.text(), at, s.used); }
    size_t find(const E *s, size_t at, size_t n) const
    {
        for (; at <= used && n <= used - at; ++at) if (!memcmp(text() + at, s, n)) return at;
        return npos;
    }
    size_t find(const E *s, size_t at = 0) const { return find(s, at, strlen(s)); }
    size_t find(E c, size_t at = 0) const { return find(&c, at, 1); }
    size_t rfind(const basic_string &s, size_t at = npos) const { return rfind(s.text(), at, s.used); }
    size_t rfind(const E *s, size_t at, size_t n) const
    {
        if (n > used) return npos;
        for (size_t i = (at < used - n ? at : used - n) + 1; i--;) if (!memcmp(text() + i, s, n)) return i;
        return npos;
    }
    size_t rfind(const E *s, size_t at = npos) const { return rfind(s, at, strlen(s)); }
    size_t rfind(E c, size_t at = npos) const { return rfind(&c, at, 1); }
    size_t find_first_of(const basic_string &s, size_t at = 0) const { return forward(s.text(), at, s.used, true); }
    size_t find_first_of(const E *s, size_t at, size_t n) const { return forward(s, at, n, true); }
    size_t find_first_of(const E *s, size_t at = 0) const { return forward(s, at, strlen(s), true); }
    size_t find_first_of(E c, size_t at = 0) const { return forward(&c, at, 1, true); }
    size_t find_first_not_of(const basic_string &s, size_t at = 0) const { return forward(s.text(), at, s.used, false); }
    size_t find_first_not_of(const E *s, size_t at, size_t n) const { return forward(s, at, n, false); }
    size_t find_first_not_of(const E *s, size_t at = 0) const { return forward(s, at, strlen(s), false); }
    size_t find_first_not_of(E c, size_t at = 0) const { return forward(&c, at, 1, false); }
    size_t find_last_of(const basic_string &s, size_t at = npos) const { return backward(s.text(), at, s.used, true); }
    size_t find_last_of(const E *s, size_t at, size_t n) const { return backward(s, at, n, true); }
    size_t find_last_of(const E *s, size_t at = npos) const { return backward(s, at, strlen(s), true); }
    size_t find_last_of(E c, size_t at = npos) const { return backward(&c, at, 1, true); }
    size_t find_last_not_of(const basic_string &s, size_t at = npos) const { return backward(s.text(), at, s.used, false); }
    size_t find_last_not_of(const E *s, size_t at, size_t n) const { return backward(s, at, n, false); }
    size_t find_last_not_of(const E *s, size_t at = npos) const { return backward(s, at, strlen(s), false); }
    size_t find_last_not_of(E c, size_t at = npos) const { return backward(&c, at, 1, false); }

    int compare(const basic_string &s) const { return compare(0, npos, s.text(), s.used); }
    int compare(size_t at, size_t n, const basic_string &s) const { return compare(at, n, s.text(), s.used); }
    int compare(size_t at, size_t n, const basic_string &s, size_t from, size_t m) const
    {
        if (from > s.used) wrong_place();
        return compare(at, n, s.text() + from, m < s.used - from ? m : s.used - from);
    }
    int compare(const E *s) const { return compare(0, npos, s, strlen(s)); }
    int compare(size_t at, size_t n, const E *s) const { return compare(at, n, s, strlen(s)); }
    int compare(size_t at, size_t n, const E *s, size_t m) const
    {
        if (at > used) wrong_place();
        if (n > used - at) n = used - at;
        const int order = memcmp(text() + at, s, n < m ? n : m);
        return order ? order : n < m ? -1 : n > m;
    }

private:
    enum { SMALL = 16 / sizeof(E) }; // texts up to one less lie in the object
    __forceinline void begin() { room = SMALL - 1, used = 0, small[0] = 0; }
    __forceinline E *text() { return room >= SMALL ? large : small; }
    __forceinline const E *text() const { return room >= SMALL ? large : small; }
    __forceinline void finish(size_t n) { used = n, text()[n] = 0; }
    static __forceinline basic_string copy_of(const E *s, size_t n) // s may lie in this very text
    {
        basic_string part;
        E *const to = part.make_way(0, 0, n);
        return memcpy(to, s, n), part;
    }
    E *make_way(size_t at, size_t old, size_t more) // for `more` letters in place of `old` ones at `at`; whoever asked writes them
    {
        if (at > used) wrong_place();
        if (old > used - at) old = used - at;
        const size_t behind = used - at - old;
        if (more > max_size() - (used - old)) too_long();
        const size_t now = used - old + more;
        if (now > room) {
            size_t bigger = now | (SMALL - 1);
            if (bigger < room + room / 2) bigger = room + room / 2;
            E *const place = bigger == npos ? nullptr : static_cast<E *>(malloc(bigger + 1));
            if (!place) _Nomemory();
            memcpy(place, text(), at), memcpy(place + at + more, text() + at + old, behind);
            if (room >= SMALL) free(large);
            large = place, room = bigger;
        } else if (old != more) memmove(text() + at + more, text() + at + old, behind);
        return finish(now), text() + at;
    }
    __forceinline static bool among(E c, const E *s, size_t n)
    {
        for (size_t i = 0; i < n; ++i) if (s[i] == c) return true;
        return false;
    }
    __forceinline size_t forward(const E *s, size_t at, size_t n, bool wanted) const
    {
        for (; at < used; ++at) if (among(text()[at], s, n) == wanted) return at;
        return npos;
    }
    __forceinline size_t backward(const E *s, size_t at, size_t n, bool wanted) const
    {
        for (size_t i = at < used ? at + 1 : used; i--;) if (among(text()[i], s, n) == wanted) return i;
        return npos;
    }
    union { E small[SMALL]; E *large; };
    size_t used, room; // room without the zero at the end
};
template <class E, class Tr, class A> const size_t basic_string<E, Tr, A>::npos = ~0u;
typedef basic_string<char, char_traits<char>, allocator<char>> string;
static_assert(sizeof(string) == 28, "as the programs have it");

#define KIT_COMPARED(op) \
    template <class E, class Tr, class A> bool __cdecl operator op(const basic_string<E, Tr, A> &a, const basic_string<E, Tr, A> &b) { return a.compare(b) op 0; } \
    template <class E, class Tr, class A> bool __cdecl operator op(const E *a, const basic_string<E, Tr, A> &b) { return 0 op b.compare(a); } \
    template <class E, class Tr, class A> bool __cdecl operator op(const basic_string<E, Tr, A> &a, const E *b) { return a.compare(b) op 0; }
KIT_COMPARED(==) KIT_COMPARED(!=) KIT_COMPARED(<) KIT_COMPARED(>) KIT_COMPARED(<=) KIT_COMPARED(>=)
}
