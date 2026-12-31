/* Names of 8 and 3 letters, as MS-DOS had them: LONGFI~1.TXT. Windows keeps one for each file. Here they are worked out from the folder's
 * other names, in the order of the alphabet, so they stay the same as long as the folder does. Microsoft Learn: "Naming Files, Paths, and Namespaces". */
#include "short_names.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum { BASE = 8, KEPT = 6, KIND = 3 };
typedef struct Key { char base[KEPT + 1], kind[KIND + 1]; } Key;

static bool allowed(unsigned char c) { return isalnum(c) || (c < 0x80 && c > ' ' && strchr("!#$%&'()-@^_`{}~", c)); }

static bool is_short(const char *name)
{
    const char *dot = strchr(name, '.');
    const size_t base = dot ? (size_t)(dot - name) : strlen(name), kind = dot ? strlen(dot + 1) : 0;
    if (!base || base > BASE || kind > KIND || (dot && !kind)) return false;
    for (const char *p = name; *p; ++p) if (p != dot && !allowed((unsigned char)*p)) return false;
    return true;
}

static void add(char *to, size_t room, const char *from, const char *end)
{
    size_t used = 0;
    for (; from < end && used < room; ++from) {
        const unsigned char c = (unsigned char)*from;
        if (c == ' ' || c == '.' || (c & 0xc0) == 0x80) continue; /* and the later bytes of a letter */
        to[used++] = allowed(c) ? (char)toupper(c) : '_';
    }
    to[used] = 0;
}
static Key key_of(const char *name)
{
    Key key;
    const char *end = name + strlen(name), *dot = strrchr(name, '.');
    if (dot == name) dot = NULL;
    add(key.base, KEPT, name, dot ? dot : end);
    add(key.kind, KIND, dot ? dot + 1 : end, end);
    return key;
}

static int by_name(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

/* Every long name of the folder with its short one, until `found` has what it wants. */
static bool each(const char *folder, bool (*found)(void *context, const char *name, const char *made), void *context)
{
    DIR *open = opendir(folder);
    char **names = NULL;
    size_t count = 0, room = 0;
    bool done = false;
    if (!open) return false;
    for (struct dirent *entry; (entry = readdir(open));) {
        if (is_short(entry->d_name) || !strcmp(entry->d_name, ".") || !strcmp(entry->d_name, "..")) continue;
        if (count == room) {
            char **more = realloc(names, (room = room * 2 + 64) * sizeof *more);
            if (!more) break;
            names = more;
        }
        if (!(names[count] = strdup(entry->d_name))) break;
        ++count;
    }
    closedir(open);
    if (count) qsort(names, count, sizeof *names, by_name);
    Key *keys = count ? malloc(count * sizeof *keys) : NULL;
    for (size_t i = 0; keys && i < count && !done; ++i) {
        int number = 1;
        char made[16], end[8], path[4096];
        keys[i] = key_of(names[i]);
        for (size_t j = 0; j < i; ++j) number += !memcmp(keys[j].base, keys[i].base, strlen(keys[i].base) + 1) && !strcmp(keys[j].kind, keys[i].kind);
        do { /* another file may have that very name */
            snprintf(end, sizeof end, "~%d", number++ % 100000);
            snprintf(made, sizeof made, "%.*s%s%s%s", (int)(BASE - strlen(end)), keys[i].base, end, *keys[i].kind ? "." : "", keys[i].kind);
            snprintf(path, sizeof path, "%s/%s", folder, made);
            open = NULL;
        } while (number < 100000 && rr95_entry_exists(path));
        done = found(context, names[i], made);
    }
    for (size_t i = 0; i < count; ++i) free(names[i]);
    free(names), free(keys);
    return done;
}

typedef struct Wanted { const char *name; char *out; size_t size; } Wanted;
static bool same_long(void *context, const char *name, const char *made)
{
    const Wanted *wanted = context;
    return !strcmp(name, wanted->name) && (snprintf(wanted->out, wanted->size, "%s", made), true);
}
static bool same_short(void *context, const char *name, const char *made)
{
    const Wanted *wanted = context;
    return !strcasecmp(made, wanted->name) && (snprintf(wanted->out, wanted->size, "%s", name), true);
}

bool rr95_short_name(const char *folder, const char *name, char *out, size_t size)
{
    Wanted wanted = {name, out, size};
    return !is_short(name) && each(folder, same_long, &wanted);
}
bool rr95_long_name(const char *folder, const char *name, char *out, size_t size)
{
    const char *mark = strrchr(name, '~');
    Wanted wanted = {name, out, size};
    return mark && isdigit((unsigned char)mark[1]) && is_short(name) && each(folder, same_short, &wanted);
}
