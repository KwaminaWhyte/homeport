/* Where a program keeps things outside its own folder, for Homeport's Saves tab: many games save in Documents or in what Windows calls
 * AppData. They are written down in Application Support/<program>/kit-places.txt, a line each, from the player's home folder on:
 *     folder  Documents/My Games/Example     the program made it or asked for it to be made. A folder of a company's folder at the deepest
 *     file    Documents/example.sav          a file that it wrote and that lies in none of those
 * A file that the player chose in a dialog is the player's, and is not written down. Homeport decides what of this counts. */
#include "places.h"
#include "internal.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { MOST = 400 };
extern const char kit_program_name[] __attribute__((weak));
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static uint64_t seen[MOST * 2];
static int seen_count, written;
static bool begun;

static uint64_t hash_of(const char *kind, const char *text)
{
    uint64_t hash = 0xcbf29ce484222325u;
    for (const char *p = kind; *p; ++p) hash = (hash ^ (unsigned char)*p) * 0x100000001b3u;
    for (const char *p = text; *p; ++p) hash = (hash ^ (unsigned char)*p) * 0x100000001b3u;
    return hash;
}
static bool is_seen(uint64_t hash)
{
    for (int i = 0; i < seen_count; ++i) if (seen[i] == hash) return true;
    return false;
}
static void now_seen(uint64_t hash) { if (seen_count < MOST * 2) seen[seen_count++] = hash; }

static bool own_folder(char *out, size_t size)
{
    const char *home = getenv("HOME");
    if (!home || !&kit_program_name[0]) return false;
    int length = snprintf(out, size, "%s/Library/Application Support/%s/", home, kit_program_name);
    return length > 0 && (size_t)length + 32 < size;
}

/* What was written down in the runs before, or by another program of the game. */
static void begin(const char *own)
{
    char path[4096], line[4200];
    begun = true;
    snprintf(path, sizeof path, "%skit-places.txt", own);
    FILE *file = fopen(path, "r");
    while (file && fgets(line, sizeof line, file)) {
        char *name = strchr(line, '\t');
        if (!name) continue;
        *name++ = 0, name[strcspn(name, "\n")] = 0;
        now_seen(hash_of(line, name)), ++written;
    }
    if (file) fclose(file);
}

/* The path from the home folder on, and in *rest what follows a folder that holds those of many programs. NULL for any other place. */
static const char *place_of(const char *native, char *whole, size_t size, const char **rest)
{
    static const char *const shared[] = {"Documents/My Games/", "Documents/", "Saved Games/", "Library/Application Support/"};
    const char *home = getenv("HOME");
    size_t length = home ? strlen(home) : 0;
    while (length > 1 && home[length - 1] == '/') --length;
    if (!length || strpbrk(native, "\t\n") || strstr(native, "/../")) return NULL;
    if (native[0] != '/') {
        if (!getcwd(whole, size)) return NULL;
        const size_t used = strlen(whole);
        while (native[0] == '.' && native[1] == '/') native += 2;
        if (native[0] == '.' || used + strlen(native) + 2 > size) return NULL;
        whole[used] = '/', strcpy(whole + used + 1, native);
        native = whole;
    }
    if (strncmp(native, home, length) || native[length] != '/') return NULL;
    native += length + 1;
    for (size_t i = 0; i < sizeof shared / sizeof *shared; ++i) {
        const size_t part = strlen(shared[i]);
        if (strncasecmp(native, shared[i], part)) continue;
        *rest = native + part;
        return **rest && strcasecmp(*rest, "My Games") && strcasecmp(*rest, "My Games/") ? native : NULL;
    }
    return NULL;
}

static void put(const char *own, const char *kind, const char *name)
{
    char path[4096], line[4200];
    const uint64_t hash = hash_of(kind, name);
    if (is_seen(hash) || written >= MOST) return;
    now_seen(hash);
    const int length = snprintf(line, sizeof line, "%s\t%s\n", kind, name);
    if (length <= 0 || (size_t)length >= sizeof line) return;
    mkdir(own, 0755);
    snprintf(path, sizeof path, "%skit-places.txt", own);
    int file = open(path, O_WRONLY | O_APPEND | O_CREAT | O_CLOEXEC, 0644); /* one write a line: the game's other programs add theirs */
    if (file < 0) return;
    if (write(file, line, (size_t)length) == length) ++written;
    close(file);
}

static void note(const char *native, bool folder, bool chosen)
{
    const int error = errno;
    char own[4096], whole[4096], name[4096];
    const char *rest = NULL, *place;
    if (own_folder(own, sizeof own) && strncmp(native, own, strlen(own)) && (place = place_of(native, whole, sizeof whole, &rest))) {
        snprintf(name, sizeof name, "%s", place);
        char *second = strchr(name + (rest - place), '/'), *third = second ? strchr(second + 1, '/') : NULL;
        pthread_mutex_lock(&lock);
        if (!begun) begin(own);
        if (folder) {
            if (third) *third = 0;
            const size_t length = strlen(name);
            if (length && name[length - 1] == '/') name[length - 1] = 0;
            snprintf(whole, sizeof whole, "Library/Application Support/%s", kit_program_name);
            if (strcmp(name, whole)) put(own, "folder", name);
        } else {
            bool inside = false; /* a folder that is written down already */
            if (third) *third = 0, inside = is_seen(hash_of("folder", name)), *third = '/';
            if (chosen) now_seen(hash_of("file", name));
            else if (!inside) put(own, "file", name);
        }
        pthread_mutex_unlock(&lock);
    }
    errno = error;
}

void rr95_place_folder(const char *native) { note(native, true, false); }
void rr95_place_file(const char *native) { note(native, false, false); }
void rr95_place_chosen(const char *native) { note(native, false, true); }
