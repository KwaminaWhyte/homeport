/* The Mac's disk hands out names in no order. Windows gives no promise either, but NTFS keeps a folder sorted by capital letters, and
 * games that number what they find count on it. "." and ".." come first. */
#include "folder_names.h"
#include "internal.h"

#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

static int capital(unsigned char c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
static int rank(const char *name) { return !strcmp(name, ".") ? 0 : !strcmp(name, "..") ? 1 : 2; }

static int by_name(const void *left, const void *right)
{
    const char *a = *(char *const *)left, *b = *(char *const *)right;
    if (rank(a) != rank(b)) return rank(a) - rank(b);
    size_t i = 0;
    while (a[i] && capital((unsigned char)a[i]) == capital((unsigned char)b[i])) ++i;
    const int apart = capital((unsigned char)a[i]) - capital((unsigned char)b[i]);
    return apart ? apart : strcmp(a, b); /* names that differ in small letters alone */
}

/* As Windows would have it, for a program of another page than 1252. */
static char *stored(const char *name)
{
    WCHAR wide[1024];
    char out[sizeof wide / sizeof *wide * 3];
    const int made = kit_own_page() ? MultiByteToWideChar(CP_UTF8, 0, name, -1, wide, 1024) : 0;
    return strdup(made && WideCharToMultiByte(CP_UTF8, 0, wide, (int)kit_compose(wide, (size_t)made), out, sizeof out, NULL, NULL) ? out : name);
}

bool rr95_names_read(RRNames *names, const char *folder)
{
    memset(names, 0, sizeof *names);
    DIR *dir = opendir(folder);
    if (!dir) return false;
    size_t room = 0;
    bool good = true;
    for (struct dirent *entry; good && (entry = readdir(dir));) {
        if (names->count == room) {
            room = room ? room * 2 : 64;
            char **larger = realloc(names->all, room * sizeof *larger);
            if (larger) names->all = larger;
            good = larger != NULL;
        }
        if (good) good = (names->all[names->count] = stored(entry->d_name)) != NULL;
        if (good) ++names->count;
    }
    closedir(dir);
    if (!good) {
        rr95_names_free(names);
        errno = ENOMEM;
        return false;
    }
    if (names->count) qsort(names->all, names->count, sizeof *names->all, by_name);
    return true;
}

const char *rr95_names_next(RRNames *names) { return names->next < names->count ? names->all[names->next++] : NULL; }

void rr95_names_free(RRNames *names)
{
    for (size_t i = 0; i < names->count; ++i) free(names->all[i]);
    free(names->all);
    memset(names, 0, sizeof *names);
}

static int fold(int c)
{
    return c >= 'A' && c <= 'Z' ? c + 32 : c;
}

/* The next letter of UTF-8, small; the program of page 1252 goes by bytes. */
static uint32_t next_letter(const char **text)
{
    WCHAR wide[2] = {0};
    int bytes = 1;
    if (kit_own_page()) while (((*text)[bytes] & 0xc0) == 0x80) ++bytes;
    if (bytes == 1 || !MultiByteToWideChar(CP_UTF8, 0, *text, bytes, wide, 2)) wide[0] = (WCHAR)fold((unsigned char)**text);
    *text += bytes;
    return wide[1] ? (uint32_t)wide[1] << 16 | wide[0] : bytes > 1 ? kit_lower(wide[0]) : wide[0];
}

static bool wild_match(const char *pattern, const char *name)
{
    if (!strcmp(pattern, "*") || !strcmp(pattern, "*.*")) return true;
    while (*pattern) {
        if (*pattern == '*') {
            while (*pattern == '*') ++pattern;
            if (!*pattern) return true;
            if (!strcmp(pattern, ".") && !strchr(name, '.')) return true;
            for (const char *p = name; *p; ++p) {
                if (wild_match(pattern, p)) return true;
            }
            return false;
        }
        if (!*name) return !strcmp(pattern, ".");
        const bool any = *pattern == '?';
        if (next_letter(&pattern) != next_letter(&name) && !any) return false;
    }
    return !*name;
}

int rr95_wild_match(const char *pattern, const char *name)
{
    return wild_match(pattern, name);
}
