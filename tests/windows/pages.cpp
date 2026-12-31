// A program made for another language than Western Europe's: its 8-bit letters, there and back, and in the names of files. It is
// converted once for each of the code pages in pages.cmake and asks which one it has. pages.sh makes files beside it that a program
// of that page does not write itself. Its exit code is the number of failures.
#include "report.h"

typedef unsigned short wide;
struct Info { u32 longest; unsigned char fallback[2], leads[14]; };
struct Found { u32 attributes, rest[10]; char name[260], other[14]; };
struct FoundWide { u32 attributes, rest[10]; wide name[260], other[14]; };
API u32 __stdcall GetACP();
API u32 __stdcall GetOEMCP();
API int __stdcall GetCPInfo(u32, Info *);
API unsigned short __stdcall GetSystemDefaultLangID();
API unsigned short __stdcall GetUserDefaultLangID();
API u32 __stdcall GetUserDefaultLCID();
API u32 __stdcall GetThreadLocale();
API int __stdcall GetSystemMetrics(int);
API int __stdcall IsDBCSLeadByte(unsigned char);
API int __stdcall MultiByteToWideChar(u32, u32, const char *, int, wide *, int);
API int __stdcall WideCharToMultiByte(u32, u32, const wide *, int, char *, int, const char *, int *);
API int __stdcall CompareStringA(u32, u32, const char *, int, const char *, int);
API int __stdcall lstrcmpiA(const char *, const char *);
API char *__stdcall CharNextA(const char *);
API char *__stdcall CharPrevA(const char *, const char *);
API char *__stdcall CharUpperA(char *);
API HANDLE __stdcall CreateFileA(const char *, u32, u32, void *, u32, u32, HANDLE);
API HANDLE __stdcall CreateFileW(const wide *, u32, u32, void *, u32, u32, HANDLE);
API int __stdcall CreateDirectoryA(const char *, void *);
API int __stdcall DeleteFileA(const char *);
API int __stdcall DeleteFileW(const wide *);
API int __stdcall RemoveDirectoryA(const char *);
API u32 __stdcall GetFileAttributesA(const char *);
API HANDLE __stdcall FindFirstFileA(const char *, Found *);
API HANDLE __stdcall FindFirstFileW(const wide *, FoundWide *);
API int __stdcall FindNextFileA(HANDLE, Found *);
API int __stdcall FindClose(HANDLE);
API u32 __stdcall GetFullPathNameA(const char *, u32, char *, char **);
API u32 __stdcall GetCurrentDirectoryA(u32, char *);
API int __stdcall SetCurrentDirectoryA(const char *);
API int __stdcall SetCurrentDirectoryW(const wide *);
extern "C" __declspec(dllimport) unsigned char *__cdecl _mbsrchr(const unsigned char *, u32);
extern "C" __declspec(dllimport) unsigned char *__cdecl _mbschr(const unsigned char *, u32);
extern "C" __declspec(dllimport) u32 __cdecl _mbslen(const unsigned char *);
extern "C" __declspec(dllimport) int __cdecl _mbsicmp(const unsigned char *, const unsigned char *);

enum : u32 { STRICT = 8, IGNORE_CASE = 1, WRITE = 0x40000000, READ = 0x80000000, NEW = 1, EXISTING = 3, NO_FILE = 0xffffffff };
static const HANDLE NONE = reinterpret_cast<HANDLE>(-1);

struct Page {
    u32 number, oem, language;
    const char *leads;
    const char *letter; wide code;             // one of its own
    const char *word; wide word_codes[4];      // a file's name; its second bytes look like a backslash or a letter where the page has such
    u32 word_letters;
    const char *small, *capital;               // must be the same without regard to case
    const char *like_a, *like_b;               // must not: only their second bytes are the two cases of a letter
    const char *marked;                        // what pages.sh keeps in two parts, "" when nothing is
};
static const Page pages[] = {
    {932, 932, 0x411, "\x81\x9f\xe0\xfc", "\x82\xe4", 0x3086, "\x83\x5c\x95\x5c", {0x30bd, 0x8868}, 2, "\x82\x81", "\x82\x60", "\x83\x61", "\x83\x41", "\x82\xaa"},
    {1251, 866, 0x419, "", "\xde", 0x42e, "\xcc\xe8\xf0", {0x41c, 0x438, 0x440}, 3, "\xec\xe8\xb8", "\xcc\xc8\xa8", "\xec", "\xed", "\xe9"},
    {936, 936, 0x804, "\x81\xfe", "\xd2\xbb", 0x4e00, "\x81\x5c\xd6\xd0", {0x4e57, 0x4e2d}, 2, "\xa3\xe1", "\xa3\xc1", "\x81\x61", "\x81\x41", ""},
    {1250, 852, 0x407 /* of many countries: the user's, here pages.cmake's */, "", "\x9c", 0x15b, "\xa3\xf3" "d", {0x141, 0xf3, 0x64}, 3, "\xb3\xf3\x9f", "\xa3\xd3\x8f", "\xb3", "\xb9", ""},
    {949, 949, 0x412, "\x81\xfe", "\xb0\xa1", 0xac00, "\xc7\xd1\xb1\xdb", {0xd55c, 0xae00}, 2, "\xa3\xe1", "\xa3\xc1", "\x81\x61", "\x81\x41", ""},
    {950, 950, 0x404, "\x81\xfe", "\xa4\x40", 0x4e00, "\xb3\x5c\xa5\x5c", {0x8a31, 0x529f}, 2, "\xa2\xe9", "\xa2\xcf", "\xa4\x61", "\xa4\x41", ""},
};

static u32 size_of(const char *text)
{
    u32 n = 0;
    for (const volatile char *p = text; *p; ++p) ++n;
    return n;
}
static bool same(const char *a, const char *b)
{
    const volatile char *p = a, *q = b;
    while (*p && *p == *q) ++p, ++q;
    return *p == *q;
}
static void join(char *out, const char *a, const char *b, const char *c = "")
{
    volatile char *to = out;
    const char *parts[] = {a, b, c};
    for (const char *part : parts) for (const volatile char *p = part; *p; ++p) *to++ = *p;
    *to = 0;
}

static void there_and_back(const Page &page)
{
    u32 letters = 0, elsewhere = 0, wrong = 0;
    for (u32 pair = 0; pair < 0x10000; ++pair) {
        const char two[2] = {static_cast<char>(pair >> 8), static_cast<char>(pair)};
        const bool one = pair < 0x100;
        if (one ? IsDBCSLeadByte(static_cast<unsigned char>(pair)) : !IsDBCSLeadByte(static_cast<unsigned char>(pair >> 8))) continue;
        const int size = one ? 1 : 2;
        wide code = 0, again = 1;
        if (MultiByteToWideChar(0, STRICT, two + one, size, &code, 1) != 1) continue;
        ++letters;
        char back[3] = {};
        int lost = 0;
        const int made = WideCharToMultiByte(0, 0, &code, 1, back, 3, nullptr, &lost);
        if (made == size && back[0] == two[one] && (one || back[1] == two[1])) continue;
        ++elsewhere; // it stands in the page twice: then the other place has the same letter
        if (lost || made < 1 || MultiByteToWideChar(page.number, STRICT, back, made, &again, 1) != 1 || again != code) ++wrong;
    }
    say_number("letters in the page: ", letters);
    say_number("of them there twice: ", elsewhere);
    say("each letter comes back as it was", !wrong && letters >= (page.leads[0] ? 7000u : 256u));
    say("most letters stand in the page once", elsewhere * 10 < letters);
}

static void texts(const Page &page)
{
    Info info = {};
    say("GetCPInfo", GetCPInfo(0, &info) && info.longest == (page.leads[0] ? 2u : 1u));
    say("GetSystemMetrics tells of letters of two bytes", (GetSystemMetrics(42) != 0) == (page.leads[0] != 0));
    bool leads = true;
    for (u32 i = 0; i < size_of(page.leads) + 1; ++i) leads &= info.leads[i] == static_cast<unsigned char>(page.leads[i]);
    say("the bytes that begin a letter of two", leads);
    say("the DOS page and the language of the system", GetOEMCP() == page.oem && GetSystemDefaultLangID() == page.language);
    say("and of the user", GetUserDefaultLangID() == page.language && GetUserDefaultLCID() == page.language && GetThreadLocale() == page.language);
    wide codes[8] = {};
    say("a letter of its own", MultiByteToWideChar(0, 0, page.letter, -1, codes, 8) == 2 && codes[0] == page.code);
    say("a word", MultiByteToWideChar(page.number, 0, page.word, -1, codes, 8) == static_cast<int>(page.word_letters) + 1 && codes[0] == page.word_codes[0] && codes[1] == page.word_codes[1]);
    const wide strange = 0x0e01; // Thai, in none of them
    char out[4] = {};
    int lost = 0;
    say("a letter that the page lacks", WideCharToMultiByte(0, 0, &strange, 1, out, 4, nullptr, &lost) == 1 && out[0] == '?' && lost);
    u32 steps = 0;
    const char *at = page.word;
    for (; *at && steps < 9; at = CharNextA(at)) ++steps;
    say("CharNext goes by letters", steps == page.word_letters);
    say("CharPrev finds where the last begins", CharNextA(CharPrevA(page.word, at)) == at && CharPrevA(page.word, at) != at);
    char text[8];
    join(text, page.small, "");
    say("CharUpper", same(CharUpperA(text), page.capital));
    join(text, page.like_a, "");
    say("CharUpper leaves the second byte alone", page.leads[0] ? same(CharUpperA(text), page.like_a) : true);
    say("lstrcmpi", !lstrcmpiA(page.small, page.capital) && lstrcmpiA(page.like_a, page.like_b));
    say("CompareString", CompareStringA(0x400, IGNORE_CASE, page.small, -1, page.capital, -1) == 2 && CompareStringA(0x400, 0, page.small, -1, page.capital, -1) != 2);
    char path[32];
    join(path, page.word, "\\", page.word);
    const auto *bytes = reinterpret_cast<const unsigned char *>(path);
    say("_mbsrchr and _mbschr", _mbsrchr(bytes, '\\') == bytes + size_of(page.word) && _mbschr(bytes, '\\') == bytes + size_of(page.word));
    say("_mbslen", _mbslen(bytes) == page.word_letters * 2 + 1);
}

static void files(const Page &page)
{
    char folder[300], path[300], full[600], *last = nullptr;
    join(folder, page.word, "");
    join(path, page.word, "\\", page.word);
    say("a folder", CreateDirectoryA(folder, nullptr));
    HANDLE file = CreateFileA(path, WRITE, 0, nullptr, NEW, 0, nullptr);
    say("a file in it", file != NONE && CloseHandle(file));
    say("GetFullPathName", GetFullPathNameA(path, sizeof full, full, &last) && last && same(last, page.word) && GetFileAttributesA(full) != NO_FILE);
    Found found = {};
    join(path, page.word, "\\*");
    HANDLE search = FindFirstFileA(path, &found);
    while (search != NONE && found.name[0] == '.' && FindNextFileA(search, &found)) {}
    say("FindFirstFile gives the name back", search != NONE && same(found.name, page.word));
    FindClose(search);
    join(path, page.word, "\\??", page.word_letters == 3 ? "?" : "");
    search = FindFirstFileA(path, &found); // ".." may come first
    while (search != NONE && found.name[0] == '.' && FindNextFileA(search, &found)) {}
    say("a question mark is one letter", search != NONE && same(found.name, page.word));
    FindClose(search);
    wide seen[8] = {}, codes[20] = {};
    FoundWide other = {};
    join(path, page.word, "\\", page.word);
    MultiByteToWideChar(0, 0, path, -1, codes, 20);
    search = FindFirstFileW(codes, &other);
    MultiByteToWideChar(0, 0, page.word, -1, seen, 8);
    bool alike = search != NONE;
    for (u32 i = 0; i <= page.word_letters; ++i) alike &= other.name[i] == seen[i];
    say("the wide call sees the same name", alike);
    FindClose(search);
    say("both go away", DeleteFileA(path) && RemoveDirectoryA(folder));

    if (page.marked[0]) {
        join(path, "marked\\*.txt", "");
        join(full, page.marked, ".txt");
        say("a letter that the Mac keeps in two parts", (search = FindFirstFileA(path, &found)) != NONE && same(found.name, full));
        FindClose(search);
        join(path, "marked\\", full);
        say("and a file with it", GetFileAttributesA(path) != NO_FILE);
    }
    // The player's folder may have any name. The page shows "?" for the letters that it lacks, and with that the way must lead back.
    static const wide strange[] = {'s', 't', 'r', 'a', 'n', 'g', 'e', '\\', 0x0e01, 'x', 0x0e02, 0};
    char before[600];
    GetCurrentDirectoryA(sizeof before, before);
    say("a folder with letters that the page lacks", SetCurrentDirectoryW(strange) && GetCurrentDirectoryA(sizeof full, full) && same(full + size_of(full) - 4, "\\?x?"));
    say("the way back into it", SetCurrentDirectoryA(before) && SetCurrentDirectoryA(full));
    join(path, full, "\\note.txt");
    file = CreateFileA(path, READ, 1, nullptr, EXISTING, 0, nullptr);
    say("a file in there", file != NONE && CloseHandle(file));
    join(path, full, "\\", page.word);
    file = CreateFileA(path, WRITE, 0, nullptr, NEW, 0, nullptr);
    say("a new file in there", file != NONE && CloseHandle(file) && DeleteFileA(path));
    static const wide foreign[] = {0x0e01, '.', 't', 'x', 't', 0};
    file = CreateFileW(foreign, WRITE, 0, nullptr, NEW, 0, nullptr);
    say("the wide calls keep every letter", file != NONE && CloseHandle(file) && FindClose(search = FindFirstFileW(foreign, &other)) && other.name[0] == 0x0e01 && DeleteFileW(foreign));
    SetCurrentDirectoryA(before);
}

extern "C" void start()
{
    const Page *mine = nullptr;
    for (const Page &page : pages) if (page.number == GetACP()) mine = &page;
    say_number("code page: ", GetACP());
    say("a page that this knows", mine);
    if (mine) there_and_back(*mine), texts(*mine), files(*mine);
    ExitProcess(failures);
}
