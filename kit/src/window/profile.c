/* The .INI calls. Files named without a folder go to Application Support/<program>, where Windows used its own folder.
 * A file is in 8-bit letters, or in 16-bit ones when it begins with their mark, and it stays what it is when it is written to.
 * Here the text of the first is as it lies there and that of the second is UTF-8, so that both are read in one way. */
#include "kit.h"
#include "../platform/posix/internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

static bool profile_path(const char *name, char *out, size_t size)
{
    const char *home = getenv("HOME");
    if (strpbrk(name, "/\\")) return rr95_native_path_for_create(name, out, size);
    if (!home || !*home) return false;
    snprintf(out, size, "%s/Library/Application Support/%s", home, kit_program_name);
    mkdir(out, 0700);
    int length = snprintf(out, size, "%s/Library/Application Support/%s/%s", home, kit_program_name, name);
    return length > 0 && (size_t)length < size;
}

static char *trim(char *text)
{
    text += strspn(text, " \t");
    size_t length = strcspn(text, "\r\n");
    while (length && strchr(" \t", text[length - 1])) --length;
    text[length] = 0;
    return text;
}

static bool is_section(const char *line, const char *section)
{
    size_t length = strlen(section);
    return line[0] == '[' && !strncasecmp(line + 1, section, length) && line[1 + length] == ']';
}

/* The value may have blanks around it, and quotes, which are not given to the program. */
static char *value_of(char *line, const char *key)
{
    size_t length = strlen(key);
    if (strncasecmp(line, key, length)) return NULL;
    line += length, line += strspn(line, " \t");
    if (*line != '=') return NULL;
    line = trim(line + 1), length = strlen(line);
    if (length > 1 && (*line == '"' || *line == '\'') && line[length - 1] == *line) line[length - 1] = 0, ++line;
    return line;
}

typedef struct Ini { char *text; size_t size, at; UINT page; bool big; } Ini; /* big: the higher byte of a letter comes first */

static char *to_page(const WCHAR *text, int length, UINT page, int *made)
{
    const int needed = WideCharToMultiByte(page, 0, text, length, NULL, 0, NULL, NULL);
    char *out = malloc((size_t)needed + 1);
    if (!out) return NULL;
    *made = needed ? WideCharToMultiByte(page, 0, text, length, out, needed, NULL, NULL) : 0;
    out[*made] = 0;
    return out;
}

static WCHAR *from_page(const char *text, int length, UINT page, int *made)
{
    const int needed = MultiByteToWideChar(page, 0, text, length, NULL, 0);
    WCHAR *out = malloc(((size_t)needed + 1) * sizeof *out);
    if (!out) return NULL;
    *made = needed ? MultiByteToWideChar(page, 0, text, length, out, needed) : 0;
    out[*made] = 0;
    return out;
}

static void swap_bytes(unsigned char *text, size_t size)
{
    for (size_t i = 0; i + 1 < size; i += 2) {
        const unsigned char first = text[i];
        text[i] = text[i + 1], text[i + 1] = first;
    }
}

static bool ini_open(Ini *ini, const char *path)
{
    enum { MOST = 1 << 28 };
    struct stat about;
    FILE *file = fopen(path, "rb");
    *ini = (Ini){.page = CP_ACP};
    if (!file) return false;
    if (!fstat(fileno(file), &about) && S_ISREG(about.st_mode) && about.st_size < MOST) {
        ini->text = malloc((size_t)about.st_size + 1);
        if (ini->text) ini->size = fread(ini->text, 1, (size_t)about.st_size, file), ini->text[ini->size] = 0;
    }
    fclose(file);
    if (!ini->text) return false;
    unsigned char *bytes = (unsigned char *)ini->text;
    if (ini->size < 2 || bytes[0] + bytes[1] != 0xff + 0xfe || (bytes[0] != 0xff && bytes[0] != 0xfe)) return true;
    int made = 0;
    ini->page = CP_UTF8, ini->big = bytes[0] == 0xfe;
    if (ini->big) swap_bytes(bytes + 2, ini->size - 2);
    char *text = to_page((const WCHAR *)(const void *)(bytes + 2), (int)((ini->size - 2) / 2), CP_UTF8, &made);
    free(ini->text);
    ini->text = text, ini->size = (size_t)made;
    return text;
}

/* The next line, ended by a 0 where its end was; `length` counts that end. NULL after the last. */
static char *next_line(Ini *ini, size_t *length, char *end)
{
    if (ini->at >= ini->size) return NULL;
    char *line = ini->text + ini->at, *last = memchr(line, '\n', ini->size - ini->at);
    *length = last ? (size_t)(last + 1 - line) : ini->size - ini->at;
    *end = 0;
    if (last) *end = '\n', *last = 0;
    ini->at += *length;
    return line;
}

/* The names of all sections, or of the keys of one, each ended by a 0. */
static void names_in(Ini *ini, const char *section, FILE *out)
{
    size_t length;
    char *line, end;
    bool inside = false;
    while ((line = next_line(ini, &length, &end))) {
        char *text = trim(line);
        length = 0;
        if (*text == '[') {
            inside = section && is_section(text, section);
            if (!section) length = strcspn(++text, "]");
        } else if (inside && *text != ';' && strchr(text, '=')) length = strcspn(text, "=");
        while (length && strchr(" \t", text[length - 1])) --length;
        if (length) fwrite(text, 1, length, out), fputc(0, out);
    }
}

static const char *find_value(Ini *ini, const char *section, const char *key)
{
    size_t length;
    char *line, end, *value;
    bool inside = false;
    while ((line = next_line(ini, &length, &end))) {
        char *text = trim(line);
        if (*text == '[') inside = is_section(text, section);
        else if (inside && (value = value_of(text, key))) return value;
    }
    return NULL;
}

/* A name that the program gave, in the letters of the file. */
static char *in_letters_of(const Ini *ini, const void *name, bool wide)
{
    int made = 0;
    if (!name) return NULL;
    if (wide) return to_page(name, -1, ini->page, &made);
    if (ini->page == CP_ACP) return strdup(name);
    WCHAR *letters = from_page(name, -1, CP_ACP, &made);
    char *out = letters ? to_page(letters, -1, ini->page, &made) : NULL;
    free(letters);
    return out;
}

/* Text of the file as the program's letters; `length` counts them afterwards. */
static void *for_program(const char *text, UINT page, bool wide, int *length)
{
    if (!wide && page == CP_ACP) {
        char *copy = malloc((size_t)*length + 1);
        if (copy) memcpy(copy, text, (size_t)*length), copy[*length] = 0;
        return copy;
    }
    WCHAR *letters = from_page(text, *length, page, length);
    if (wide || !letters) return letters;
    char *out = to_page(letters, *length, CP_ACP, length);
    free(letters);
    return out;
}

/* Both kinds of letters. `size` counts letters, and so does what is returned. */
static DWORD read_ini(const void *section, const void *key, const void *fallback, void *out, DWORD size, const char *name, bool wide)
{
    const size_t letter = wide ? sizeof(WCHAR) : 1;
    char path[1024];
    Ini ini = {.page = CP_ACP};
    if (!size || !out) return 0;
    const bool there = profile_path(name ? name : "win.ini", path, sizeof path) && ini_open(&ini, path), list = !section || !key;
    char *own_section = in_letters_of(&ini, section, wide), *own_key = in_letters_of(&ini, key, wide), *names = NULL;
    void *found = NULL;
    int length = 0;
    if (list) {
        size_t used = 0;
        FILE *all = open_memstream(&names, &used);
        if (all && there) names_in(&ini, own_section, all);
        if (all && !fclose(all)) length = (int)used, found = for_program(names, ini.page, wide, &length);
    } else {
        const char *value = there && own_section && own_key ? find_value(&ini, own_section, own_key) : NULL;
        if (value) length = (int)strlen(value), found = for_program(value, ini.page, wide, &length);
    }
    const DWORD ends = list ? 2 : 1; /* the zeros after it */
    const void *from = found ? found : list ? NULL : fallback;
    if (!found) length = !from ? 0 : wide ? lstrlenW(from) : (int)strlen(from);
    DWORD used = (DWORD)length, room = size > ends ? size - ends : 0;
    if (used > room) used = room; /* the last name of a list is cut */
    memset(out, 0, (size_t)(size < used + ends ? size : used + ends) * letter);
    if (used) memcpy(out, from, used * letter);
    free(found), free(names), free(own_section), free(own_key), free(ini.text);
    return used;
}

/* What was written, in the letters of the file. */
static bool ini_save(const Ini *ini, const char *path, const char *text, size_t size)
{
    char temporary[1040];
    int length = 0;
    snprintf(temporary, sizeof temporary, "%s.tmp", path);
    WCHAR *letters = ini->page == CP_UTF8 ? from_page(text, (int)size, CP_UTF8, &length) : NULL;
    if (ini->page == CP_UTF8 && !letters) return false;
    FILE *out = fopen(temporary, "wb");
    if (out && letters) {
        const size_t bytes = (size_t)length * sizeof *letters;
        if (ini->big) swap_bytes((unsigned char *)letters, bytes);
        fwrite(ini->big ? "\xfe\xff" : "\xff\xfe", 1, 2, out), fwrite(letters, 1, bytes, out);
    } else if (out) {
        fwrite(text, 1, size, out);
    }
    free(letters);
    const bool good = out && !ferror(out);
    return (!out || !fclose(out)) && good && !rename(temporary, path);
}

/* Without a value the key goes, and without a key the whole section. The other lines stay as they are. */
static BOOL write_ini(const void *section, const void *key, const void *value, const char *name, bool wide)
{
    char path[1024], *made = NULL, *line, end;
    size_t size = 0, length;
    Ini ini;
    if (!section) return TRUE; /* asks for what is kept in memory to be written, and nothing is kept */
    if (!profile_path(name ? name : "win.ini", path, sizeof path)) return FALSE;
    if (!ini_open(&ini, path) && !access(path, F_OK)) return FALSE; /* it is there, but not to be read: it is not written over */
    char *own_section = in_letters_of(&ini, section, wide), *own_key = in_letters_of(&ini, key, wide), *own_value = in_letters_of(&ini, value, wide);
    FILE *out = open_memstream(&made, &size);
    bool inside = false, written = !key || !value, good = out && own_section && (!key || own_key) && (!value || own_value);
    const char *first = ini.text ? memchr(ini.text, '\n', ini.size) : NULL;
    const char *over = ini.page == CP_UTF8 || (first && first > ini.text && first[-1] == '\r') ? "\r\n" : "\n"; /* as its first line ends */
    while (good && (line = next_line(&ini, &length, &end))) {
        char *copy = strdup(line), *text = copy ? trim(copy) : NULL;
        bool keep = true;
        if (!text) {
            good = false;
            break;
        }
        if (*text == '[') {
            if (inside && !written) written = fprintf(out, "%s=%s%s", own_key, own_value, over) > 0;
            inside = is_section(text, own_section);
            keep = !inside || own_key;
        } else if (inside) {
            keep = own_key && !value_of(text, own_key);
            if (!keep && !written) written = fprintf(out, "%s=%s%s", own_key, own_value, over) > 0;
        }
        if (keep) {
            if (end) line[length - 1] = end;
            fwrite(line, 1, length, out);
            if (!end) fputs(over, out); /* the last line had none */
        }
        free(copy);
    }
    if (good && !written && !inside) fprintf(out, "[%s]%s", own_section, over);
    if (good && !written) fprintf(out, "%s=%s%s", own_key, own_value, over);
    good = out && !fclose(out) && good && ini_save(&ini, path, made, size);
    free(made), free(own_section), free(own_key), free(own_value), free(ini.text);
    return good;
}

DWORD WINAPI GetPrivateProfileStringA(LPCSTR section, LPCSTR key, LPCSTR fallback, LPSTR out, DWORD size, LPCSTR name) { return read_ini(section, key, fallback, out, size, name, false); }
BOOL WINAPI WritePrivateProfileStringA(LPCSTR section, LPCSTR key, LPCSTR value, LPCSTR name) { return write_ini(section, key, value, name, false); }

static char *file_name(const WCHAR *file)
{
    int made = 0;
    return file ? to_page(file, -1, CP_ACP, &made) : NULL;
}

DWORD WINAPI GetPrivateProfileStringW(LPCWSTR section, LPCWSTR key, LPCWSTR fallback, LPWSTR out, DWORD size, LPCWSTR file)
{
    char *name = file_name(file);
    const DWORD result = read_ini(section, key, fallback, out, size, name, true);
    free(name);
    return result;
}

BOOL WINAPI WritePrivateProfileStringW(LPCWSTR section, LPCWSTR key, LPCWSTR value, LPCWSTR file)
{
    char *name = file_name(file);
    const BOOL done = write_ini(section, key, value, name, true);
    free(name);
    return done;
}

UINT WINAPI GetPrivateProfileIntW(LPCWSTR section, LPCWSTR key, INT fallback, LPCWSTR file)
{
    WCHAR text[64];
    char number[64];
    size_t i = 0;
    if (!GetPrivateProfileStringW(section, key, NULL, text, 64, file)) return (UINT)fallback;
    for (; i < 63 && text[i] && text[i] < 0x80; ++i) number[i] = (char)text[i];
    number[i] = 0;
    return (UINT)strtol(number, NULL, 0);
}
