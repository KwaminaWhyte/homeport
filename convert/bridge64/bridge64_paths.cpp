// The calls of shlwapi: names of files and folders as text, and comparing text. Each is written once for both kinds of characters.
#include "crt64.h"

template <class T> static T *end_of(T *text) { return text + text_length64(text); }
template <class T> static bool slash(T c) { return c == '\\' || c == '/'; }
template <class T> static T *copy_up_to(T *out, const T *from, size_t room)
{
    size_t n = std::min(text_length64(from), room - 1);
    std::memmove(out, from, n * sizeof(T));
    return out[n] = 0, out;
}
static DWORD attributes(const char *path) { return GetFileAttributesA(path); }
static DWORD attributes(const WCHAR *path) { return GetFileAttributesW(path); }

// How long the part is that cannot be taken off: "C:\", "\\server\share", "\", or nothing.
template <class T> static size_t root_length(const T *path)
{
    if (path[0] && path[1] == ':') return slash(path[2]) ? 3 : 2;
    if (!slash(path[0])) return 0;
    if (!slash(path[1])) return 1;
    size_t n = 2;
    for (int parts = 0; path[n]; ++n) if (slash(path[n]) && ++parts == 2) break;
    return n;
}
static int letter_size(const char *at) { return kit_letter_size(at, 2); }
static int letter_size(const WCHAR *) { return 1; }
template <class T> static T *name_part(T *path)
{
    T *name = path;
    for (T *at = path; *at; at += letter_size(at)) if ((slash(*at) || *at == ':') && at[1] && !slash(at[1])) name = at + 1;
    return name;
}
template <class T> static T *extension(T *path)
{
    T *dot = nullptr, *at = path;
    for (; *at; at += letter_size(at)) {
        if (*at == '.') dot = at;
        else if (slash(*at) || *at == ' ') dot = nullptr;
    }
    return dot ? dot : at;
}
template <class T> static T *add_backslash(T *path)
{
    const size_t n = text_length64(path);
    if (n >= MAX_PATH - 1) return nullptr;
    if (n && !slash(path[n - 1])) path[n] = '\\', path[n + 1] = 0;
    return end_of(path);
}
template <class T> static T *remove_backslash(T *path)
{
    const size_t n = text_length64(path);
    if (!n) return path;
    if (slash(path[n - 1]) && n > root_length(path)) path[n - 1] = 0;
    return path + n - 1;
}
template <class T> static BOOL remove_file(T *path)
{
    const size_t root = root_length(path), length = text_length64(path);
    size_t n = length;
    while (n > root && !slash(path[n - 1])) --n;
    while (n > root && slash(path[n - 1])) --n;
    path[n] = 0;
    return n != length;
}
template <class T> static BOOL canonical(T *out, const T *from)
{
    const size_t root = root_length(from);
    std::basic_string<char16_t> text;
    for (size_t i = 0; i < root; ++i) text += static_cast<char16_t>(from[i]);
    std::vector<std::u16string> parts;
    std::u16string part;
    for (const T *at = from + root;; ++at) {
        if (*at && !slash(*at)) { part += static_cast<char16_t>(static_cast<std::make_unsigned_t<T>>(*at)); continue; }
        if (part == u"..") { if (!parts.empty()) parts.pop_back(); }
        else if (part != u"." && (!part.empty() || !*at)) parts.push_back(part);
        part.clear();
        if (!*at) break;
    }
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i || (root && !slash(static_cast<T>(text.back())) && slash(from[root]))) text += u'\\';
        text += parts[i];
    }
    if (text.empty()) text = u"\\";
    if (text.size() >= MAX_PATH) return *out = 0, FALSE;
    for (size_t i = 0; i <= text.size(); ++i) out[i] = static_cast<T>(text.c_str()[i]);
    return TRUE;
}
template <class T> static T *combine(T *out, const T *folder, const T *file)
{
    T all[MAX_PATH * 2] = {};
    if (!out) return nullptr;
    if (!folder && !file) return *out = 0, nullptr;
    const size_t root = file ? root_length(file) : 0;
    if (folder && !(file && root > 1)) { // a file with a drive of its own stands alone
        if (text_length64(folder) >= MAX_PATH) return *out = 0, nullptr;
        copy_up_to(all, folder, MAX_PATH);
        if (root == 1) all[std::min<size_t>(root_length(all), 2)] = 0; // "\file" is on the folder's drive
    }
    T *at = end_of(all);
    if (file && *file) {
        if (at != all && !slash(at[-1]) && !slash(*file)) *at++ = '\\';
        copy_up_to(at, file, MAX_PATH);
    }
    return canonical(out, all) ? out : nullptr;
}
template <class T> static BOOL append(T *path, const T *more)
{
    while (slash(*more) && !slash(more[1])) ++more;
    T out[MAX_PATH];
    if (!combine<T>(out, path, more)) return FALSE;
    return copy_up_to(path, out, MAX_PATH), TRUE;
}
template <class T> static BOOL exists(const T *path) { return path && attributes(path) != INVALID_FILE_ATTRIBUTES; }
template <class T> static BOOL is_folder(const T *path)
{
    const DWORD is = path ? attributes(path) : INVALID_FILE_ATTRIBUTES;
    return is != INVALID_FILE_ATTRIBUTES && is & FILE_ATTRIBUTE_DIRECTORY ? FILE_ATTRIBUTE_DIRECTORY : 0;
}
template <class T> static BOOL is_relative(const T *path) { return !path || !root_length(path); }
template <class T> static BOOL is_unc(const T *path) { return path && slash(path[0]) && slash(path[1]) && path[2] != '?'; }
template <class T> static BOOL is_root(const T *path) { return *path && root_length(path) == text_length64(path) && !(path[1] == ':' && !path[2]); }
template <class T> static void remove_extension(T *path) { *extension(path) = 0; }
template <class T> static BOOL add_extension(T *path, const T *more)
{
    if (*extension(path) || text_length64(path) + text_length64(more) >= MAX_PATH) return FALSE;
    return copy_up_to(end_of(path), more, MAX_PATH), TRUE;
}
template <class T> static BOOL rename_extension(T *path, const T *more)
{
    T *at = extension(path);
    if (static_cast<size_t>(at - path) + text_length64(more) >= MAX_PATH) return FALSE;
    return copy_up_to(at, more, MAX_PATH), TRUE;
}
template <class T> static void strip_path(T *path) { const T *name = name_part(path); std::memmove(path, name, (text_length64(name) + 1) * sizeof(T)); }
template <class T> static BOOL strip_to_root(T *path)
{
    const size_t root = root_length(path);
    path[root] = 0;
    return root != 0;
}
template <class T> static T *skip_root(const T *path)
{
    size_t root = root_length(path);
    if (!root) return nullptr;
    if (slash(path[root])) ++root;
    return const_cast<T *>(path + root);
}
template <class T> static BOOL quote(T *path)
{
    const size_t n = text_length64(path);
    if (std::find(path, path + n, ' ') == path + n || n + 3 > MAX_PATH) return FALSE;
    std::memmove(path + 1, path, n * sizeof(T));
    path[0] = path[n + 1] = '"', path[n + 2] = 0;
    return TRUE;
}
template <class T> static BOOL unquote(T *path)
{
    const size_t n = text_length64(path);
    if (n < 2 || path[0] != '"' || path[n - 1] != '"') return FALSE;
    std::memmove(path, path + 1, (n - 2) * sizeof(T));
    return path[n - 2] = 0, TRUE;
}
template <class T> static bool matches(const T *name, const T *end, const T *mask, const T *mask_end)
{
    for (; mask != mask_end; ++mask) {
        if (*mask == '*') {
            for (const T *at = name; at <= end; ++at) if (matches(at, end, mask + 1, mask_end)) return true;
            return false;
        }
        if (name == end || (*mask != '?' && compared64(name, mask, 1, true, false))) return false;
        ++name;
    }
    return name == end;
}
template <class T> static BOOL match_spec(const T *name, const T *masks) // several with ; between
{
    for (const T *at = masks;; ++at) {
        while (*at == ' ') ++at;
        const T *end = at;
        while (*end && *end != ';') ++end;
        static const T all[] = {'*', '.', '*'};
        if ((end - at == 3 && !compared64(at, all, 3, false, false)) || matches(name, name + text_length64(name), at, end)) return TRUE;
        if (!*(at = end)) return FALSE;
    }
}

template <class T> static int text_compare(const T *a, const T *b) { return compared64(a, b, SIZE_MAX, false); }
template <class T> static int text_compare_fold(const T *a, const T *b) { return compared64(a, b, SIZE_MAX, true); }
template <class T> static int text_compare_part(const T *a, const T *b, int count) { return compared64(a, b, static_cast<size_t>(std::max(count, 0)), false); }
template <class T> static int text_compare_part_fold(const T *a, const T *b, int count) { return compared64(a, b, static_cast<size_t>(std::max(count, 0)), true); }
template <class T, bool Fold> static T *text_find(const T *text, const T *what)
{
    if (!text || !what || !*what) return nullptr;
    for (const size_t n = text_length64(what); *text; ++text) if (!compared64(text, what, n, Fold)) return const_cast<T *>(text);
    return nullptr;
}
template <class T, bool Last> static T *text_character(const T *text, WORD what)
{
    const T *found = nullptr;
    for (; text && *text; ++text) if (*text == static_cast<T>(what) && (found = text, !Last)) break;
    return const_cast<T *>(found);
}
template <class T> static int text_number(const T *text)
{
    const bool minus = *text == '-';
    unsigned value = 0;
    for (text += minus; *text >= '0' && *text <= '9'; ++text) value = value * 10 + static_cast<unsigned>(*text - '0');
    return static_cast<int>(minus ? 0u - value : value);
}

// A key with everything in it.
static LONG delete_tree(HKEY key, const WCHAR *name)
{
    HKEY inner = nullptr;
    if (LONG error = RegOpenKeyExW(key, name, 0, KEY_ALL_ACCESS, &inner)) return error;
    WCHAR child[256];
    LONG error = ERROR_SUCCESS;
    for (DWORD size = 256; !error && !RegEnumKeyExW(inner, 0, child, &size, nullptr, nullptr, nullptr, nullptr); size = 256) error = delete_tree(inner, child);
    RegCloseKey(inner);
    if (error) return error;
    error = RegDeleteKeyW(key, name);
    return error == ERROR_FILE_NOT_FOUND ? ERROR_SUCCESS : error; // the kit forgets a key that only held others with the last of them
}
static LONG own_SHDeleteKeyW(HKEY key, const WCHAR *name) { return delete_tree(key, name); }
static LONG own_SHDeleteKeyA(HKEY key, const char *name) { return delete_tree(key, reinterpret_cast<const WCHAR *>(to_wide64(name, std::strlen(name)).c_str())); }

#define FORM64(name, ...) {name, automatic64<&__VA_ARGS__>, reinterpret_cast<const void *>(&__VA_ARGS__)}
#define BOTH64(narrow, wide, function) FORM64(narrow, function<char>), FORM64(wide, function<WCHAR>)
BRIDGE_TABLE64(guest_paths64) {
    BOTH64("PathAddBackslashA", "PathAddBackslashW", add_backslash), BOTH64("PathRemoveBackslashA", "PathRemoveBackslashW", remove_backslash),
    BOTH64("PathAppendA", "PathAppendW", append), BOTH64("PathCombineA", "PathCombineW", combine), BOTH64("PathCanonicalizeA", "PathCanonicalizeW", canonical),
    BOTH64("PathFileExistsA", "PathFileExistsW", exists), BOTH64("PathIsDirectoryA", "PathIsDirectoryW", is_folder), BOTH64("PathIsRelativeA", "PathIsRelativeW", is_relative),
    BOTH64("PathIsUNCA", "PathIsUNCW", is_unc), BOTH64("PathIsRootA", "PathIsRootW", is_root), BOTH64("PathFindExtensionA", "PathFindExtensionW", extension),
    BOTH64("PathFindFileNameA", "PathFindFileNameW", name_part), BOTH64("PathRemoveExtensionA", "PathRemoveExtensionW", remove_extension),
    BOTH64("PathAddExtensionA", "PathAddExtensionW", add_extension), BOTH64("PathRenameExtensionA", "PathRenameExtensionW", rename_extension),
    BOTH64("PathRemoveFileSpecA", "PathRemoveFileSpecW", remove_file), BOTH64("PathStripPathA", "PathStripPathW", strip_path),
    BOTH64("PathStripToRootA", "PathStripToRootW", strip_to_root), BOTH64("PathSkipRootA", "PathSkipRootW", skip_root),
    BOTH64("PathQuoteSpacesA", "PathQuoteSpacesW", quote), BOTH64("PathUnquoteSpacesA", "PathUnquoteSpacesW", unquote), BOTH64("PathMatchSpecA", "PathMatchSpecW", match_spec),
    BOTH64("StrCmpA", "StrCmpW", text_compare), BOTH64("StrCmpIA", "StrCmpIW", text_compare_fold), BOTH64("StrCmpNA", "StrCmpNW", text_compare_part),
    BOTH64("StrCmpNIA", "StrCmpNIW", text_compare_part_fold), FORM64("StrStrA", text_find<char, false>), FORM64("StrStrW", text_find<WCHAR, false>),
    FORM64("StrStrIA", text_find<char, true>), FORM64("StrStrIW", text_find<WCHAR, true>), FORM64("StrChrA", text_character<char, false>),
    FORM64("StrChrW", text_character<WCHAR, false>), FORM64("StrRChrW", text_character<WCHAR, true>), BOTH64("StrToIntA", "StrToIntW", text_number),
    OWN64(SHDeleteKeyA), OWN64(SHDeleteKeyW), {nullptr, nullptr, nullptr},
};
