/* SHFileOperation: copies, moves, renames and deletes files and whole folders. It goes through the kit's own file calls, one name after
 * another, so it can do nothing that the program could not do with them. It never follows a link to a folder, never deletes a disk, the
 * player's home folder or a folder right in it, and asks where Windows asks. What is to be undone later goes to the Trash. */
#include "internal.h"

#include <errno.h>
#include <pwd.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { LONGEST = 1024, DE_SAMEFILE = 0x71, DE_DIFFDIR = 0x73, DE_ROOTDIR = 0x74, DE_ACCESSDENIEDSRC = 0x78, DE_PATHTOODEEP = 0x79, DE_MANYDEST = 0x7a,
       DE_INVALIDFILES = 0x7c, DE_DESTSAMETREE = 0x7d, DE_FLDDESTISFILE = 0x7e, DE_FILEDESTISFLD = 0x80, CANCELLED = 1223 /* ERROR_CANCELLED */ };

typedef struct Work { HWND owner; UINT flags; bool aborted, all; /* all: the player has said yes once for this call */ } Work;
typedef struct Pair { char from[LONGEST], to[LONGEST]; } Pair;

static int failed(void) { return (int)(GetLastError() ? GetLastError() : ERROR_GEN_FAILURE); }

/* The thing itself, not what a link shows. */
static bool look(const char *path, struct stat *out)
{
    char native[4096];
    return rr95_native_path(path, native, sizeof native) && !lstat(native, out);
}
static bool is_folder(const char *path) { struct stat info; return look(path, &info) && S_ISDIR(info.st_mode); }
static bool is_there(const char *path) { struct stat info; return look(path, &info); }
static bool same_thing(const char *one, const char *other)
{
    struct stat a, b;
    return look(one, &a) && look(other, &b) && a.st_dev == b.st_dev && a.st_ino == b.st_ino;
}

/* Whether `path` is `folder` or lies in it, by what is on the disk. A name that is not there yet lies where its parent does. */
static bool is_within(const char *path, const char *folder)
{
    char native[4096], real_folder[PATH_MAX], real_path[PATH_MAX];
    if (!rr95_native_path(folder, native, sizeof native) || !realpath(native, real_folder) || !rr95_native_path_for_create(path, native, sizeof native)) return false;
    while (!realpath(native, real_path)) {
        char *slash = strrchr(native, '/');
        if (!slash || slash == native) return false;
        *slash = 0;
    }
    const size_t length = strlen(real_folder);
    return !strncmp(real_path, real_folder, length) && (!real_path[length] || real_path[length] == '/');
}

/* The disk itself, the player's home folder with all that it lies in, and the folders right in it, such as Documents. */
static bool is_too_much(const char *path)
{
    const char *homes[2] = {getenv("HOME"), NULL};
    const struct passwd *entry = getpwuid(getuid());
    char native[4096], real_path[PATH_MAX], home[PATH_MAX];
    if (!rr95_native_path(path, native, sizeof native) || !realpath(native, real_path)) return false;
    if (entry) homes[1] = entry->pw_dir;
    if (!strcmp(real_path, "/")) return true;
    for (int i = 0; i < 2; ++i) {
        const size_t length = strlen(real_path);
        if (!homes[i] || !realpath(homes[i], home)) continue;
        if (!strncmp(home, real_path, length) && (!home[length] || home[length] == '/')) return true;
        const size_t whole = strlen(home);
        if (is_folder(path) && !strncmp(real_path, home, whole) && real_path[whole] == '/' && !strchr(real_path + whole + 1, '/')) return true;
    }
    return false;
}

static const char *last_part(const char *path)
{
    const char *part = path;
    for (const char *at = path; *at; ++at) if ((*at == '\\' || *at == '/' || *at == ':') && at[1]) part = at + 1;
    return part;
}
static bool join(char *out, const char *folder, const char *name)
{
    const size_t length = strlen(folder);
    const bool ends = length && strchr("\\/", folder[length - 1]);
    return snprintf(out, LONGEST, "%s%s%s", folder, ends ? "" : "\\", name) < LONGEST;
}

/* Yes unless the player says no. */
static bool agreed(Work *work, const char *question, const char *name)
{
    char text[LONGEST + 128];
    if (work->flags & FOF_NOCONFIRMATION || work->all) return true;
    snprintf(text, sizeof text, question, name);
    if (MessageBoxA(work->owner, text, "Files", MB_YESNO | MB_ICONEXCLAMATION | MB_DEFBUTTON2) != IDYES) return work->aborted = true, false;
    return work->all = true;
}

/* Each name in a folder. The list is made before anything changes. */
typedef struct Names { char **name; int count; } Names;
static void forget(Names *names)
{
    for (int i = 0; i < names->count; ++i) free(names->name[i]);
    free(names->name);
}
static bool matching(const char *pattern, Names *out)
{
    WIN32_FIND_DATAA found;
    HANDLE search = FindFirstFileA(pattern, &found);
    *out = (Names){0};
    if (search == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_FILE_NOT_FOUND;
    do {
        if (!strcmp(found.cFileName, ".") || !strcmp(found.cFileName, "..")) continue;
        char **grown = realloc(out->name, (size_t)(out->count + 1) * sizeof *grown);
        if (!grown) break;
        out->name = grown, grown[out->count++] = strdup(found.cFileName);
    } while (FindNextFileA(search, &found));
    return FindClose(search), true;
}

typedef int (*Step)(Work *work, const char *from, const char *to);
static int for_each_in(Work *work, const char *from, const char *to, Step step)
{
    Names names;
    int error = 0;
    Pair *pair = malloc(sizeof *pair);
    if (!pair) return ERROR_NOT_ENOUGH_MEMORY;
    if (!join(pair->from, from, "*")) return free(pair), DE_PATHTOODEEP;
    if (!matching(pair->from, &names)) return free(pair), failed();
    for (int i = 0; i < names.count && !error; ++i) {
        if (!join(pair->from, from, names.name[i]) || (to && !join(pair->to, to, names.name[i]))) error = DE_PATHTOODEEP;
        else error = step(work, pair->from, to ? pair->to : NULL);
    }
    forget(&names), free(pair);
    return error;
}

static int delete_one(Work *work, const char *path, const char *none)
{
    (void)none;
    if (!is_folder(path)) { /* a link goes, and not what it leads to; Windows has another call for one to a folder */
        const DWORD kind = GetFileAttributesA(path);
        return (kind != INVALID_FILE_ATTRIBUTES && kind & FILE_ATTRIBUTE_DIRECTORY ? RemoveDirectoryA(path) : DeleteFileA(path)) ? 0 : failed();
    }
    int error = for_each_in(work, path, NULL, delete_one);
    return error ? error : RemoveDirectoryA(path) ? 0 : failed();
}

/* A name beside others of the same name. */
static bool free_name(char *path)
{
    char first[LONGEST];
    snprintf(first, sizeof first, "%s", path);
    char *dot = strrchr(last_part(first), '.');
    char end[LONGEST] = "";
    if (dot && dot != last_part(first)) snprintf(end, sizeof end, "%s", dot), *dot = 0;
    for (int i = 2; i < 10000; ++i) {
        if (snprintf(path, LONGEST, "%s (%d)%s", first, i, end) >= LONGEST) return false;
        if (!is_there(path)) return true;
    }
    return false;
}

static int to_trash(const char *path)
{
    char trash[LONGEST], place[LONGEST], native[4096];
    const char *home = getenv("HOME");
    if (!home || !*home) return DE_ACCESSDENIEDSRC;
    snprintf(native, sizeof native, "%s/.Trash", home);
    if (mkdir(native, 0700) && errno != EEXIST) return DE_ACCESSDENIEDSRC;
    if (!rr95_windows_path(native, trash, sizeof trash) || !join(place, trash, last_part(path))) return DE_PATHTOODEEP;
    if (is_there(place) && !free_name(place)) return DE_PATHTOODEEP;
    return MoveFileExA(path, place, 0) ? 0 : failed(); /* on another disk it stays: it is not deleted for good when it was to be undone */
}

static int copy_one(Work *work, const char *from, const char *to)
{
    char other[LONGEST];
    struct stat info;
    if (!look(from, &info)) return ERROR_FILE_NOT_FOUND;
    if (S_ISLNK(info.st_mode) && GetFileAttributesA(from) & FILE_ATTRIBUTE_DIRECTORY) return DE_ACCESSDENIEDSRC;
    if (S_ISDIR(info.st_mode)) {
        if (is_there(to) && !is_folder(to)) return DE_FLDDESTISFILE;
        if (!is_folder(to) && !CreateDirectoryA(to, NULL)) return failed();
        return for_each_in(work, from, to, copy_one);
    }
    if (is_folder(to)) return DE_FILEDESTISFLD;
    if (same_thing(from, to)) return DE_SAMEFILE;
    if (is_there(to)) {
        if (work->flags & FOF_RENAMEONCOLLISION) {
            snprintf(other, sizeof other, "%s", to);
            if (!free_name(other)) return DE_PATHTOODEEP;
            to = other;
        } else if (!agreed(work, "\"%s\" is there already. Replace it?", last_part(to))) return CANCELLED;
    }
    return CopyFileA(from, to, FALSE) ? 0 : failed();
}

static int move_one(Work *work, const char *from, const char *to)
{
    char other[LONGEST];
    if (same_thing(from, to)) return DE_SAMEFILE;
    if (is_there(to) && work->flags & FOF_RENAMEONCOLLISION) {
        snprintf(other, sizeof other, "%s", to);
        if (!free_name(other)) return DE_PATHTOODEEP;
        to = other;
    }
    if (!is_there(to)) {
        if (MoveFileExA(from, to, 0)) return 0;
        if (GetLastError() != ERROR_NOT_SAME_DEVICE) return failed();
    } else if (is_folder(from) != is_folder(to)) return is_folder(from) ? DE_FLDDESTISFILE : DE_FILEDESTISFLD;
    else if (!is_folder(from)) {
        if (!agreed(work, "\"%s\" is there already. Replace it?", last_part(to))) return CANCELLED;
        return MoveFileExA(from, to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED) ? 0 : failed();
    }
    int error = copy_one(work, from, to); /* onto a folder that is there, or another disk: what is copied whole is taken away here */
    return error ? error : delete_one(work, from, NULL);
}

/* The folders on the way to this name. */
static bool make_way(const char *path)
{
    char way[LONGEST];
    snprintf(way, sizeof way, "%s", path);
    for (char *at = way + 1; *at; ++at) {
        if ((*at != '\\' && *at != '/') || at[-1] == ':') continue;
        const char kept = *at;
        *at = 0;
        if (!is_there(way) && !CreateDirectoryA(way, NULL)) return false;
        *at = kept;
    }
    return true;
}

static int one(Work *work, UINT kind, const char *from, const char *to)
{
    if (kind == FO_DELETE || kind == FO_MOVE || kind == FO_RENAME) if (is_too_much(from)) return DE_ROOTDIR;
    if (!is_there(from)) return ERROR_FILE_NOT_FOUND;
    if (kind != FO_DELETE && is_folder(from) && is_within(to, from)) return same_thing(from, to) ? DE_SAMEFILE : DE_DESTSAMETREE;
    if (kind == FO_DELETE) return work->flags & FOF_ALLOWUNDO ? to_trash(from) : delete_one(work, from, NULL);
    if (kind == FO_RENAME) return MoveFileExA(from, to, 0) ? 0 : failed();
    if (!make_way(to)) return failed();
    return kind == FO_COPY ? copy_one(work, from, to) : move_one(work, from, to);
}

/* The names of a list, with those that a pattern stands for in their place. */
static int names_of(const char *list, UINT flags, Names *out)
{
    *out = (Names){0};
    for (; list && *list; list += strlen(list) + 1) {
        const char *part = last_part(list);
        Names found = {0};
        const bool pattern = strpbrk(part, "*?");
        if (strlen(list) >= LONGEST) return DE_PATHTOODEEP;
        if (pattern && !matching(list, &found)) return failed();
        for (int i = 0; i < (pattern ? found.count : 1); ++i) {
            char whole[LONGEST * 2];
            if (pattern) snprintf(whole, sizeof whole, "%.*s%s", (int)(part - list), list, found.name[i]);
            else snprintf(whole, sizeof whole, "%s", list);
            size_t length = strlen(whole);
            while (length > 1 && strchr("\\/", whole[length - 1]) && whole[length - 2] != ':') whole[--length] = 0;
            if (pattern && flags & FOF_FILESONLY && is_folder(whole)) continue;
            char **grown = realloc(out->name, (size_t)(out->count + 1) * sizeof *grown);
            if (grown) out->name = grown, grown[out->count++] = strdup(whole);
        }
        forget(&found);
    }
    return out->count || !list || !*list ? 0 : ERROR_FILE_NOT_FOUND;
}

int WINAPI SHFileOperationA(LPSHFILEOPSTRUCTA about)
{
    if (!about || !about->pFrom || !*about->pFrom || about->wFunc < FO_MOVE || about->wFunc > FO_RENAME) return ERROR_INVALID_PARAMETER;
    const UINT kind = about->wFunc;
    if (kind != FO_DELETE && (!about->pTo || !*about->pTo)) return ERROR_INVALID_PARAMETER;
    Work work = {.owner = about->hwnd, .flags = about->fFlags};
    Names from, to = {0};
    about->fAnyOperationsAborted = FALSE, about->hNameMappings = NULL;
    int error = names_of(about->pFrom, work.flags, &from);
    if (!error && kind != FO_DELETE) error = names_of(about->pTo, 0, &to);
    const bool each = work.flags & FOF_MULTIDESTFILES && kind != FO_DELETE;
    if (!error && each && to.count != from.count) error = DE_MANYDEST;
    if (!error && kind == FO_RENAME && from.count != 1) error = DE_INVALIDFILES;
    if (!error && kind == FO_DELETE && !agreed(&work, from.count == 1 ? "Delete \"%s\"?" : "Delete \"%s\" and the others?", last_part(from.count ? from.name[0] : ""))) error = CANCELLED;
    work.all = work.all && kind != FO_DELETE;
    for (int i = 0; i < from.count && !error; ++i) {
        char place[LONGEST];
        const char *target = kind == FO_DELETE ? NULL : to.name[each ? i : 0];
        /* Into the folder that is there, or that several go to. */
        if (target && !each && kind != FO_RENAME && (from.count > 1 || is_folder(target))) {
            if (!join(place, target, last_part(from.name[i]))) { error = DE_PATHTOODEEP; break; }
            target = place;
        }
        error = one(&work, kind, from.name[i], target);
    }
    about->fAnyOperationsAborted = work.aborted;
    forget(&from), forget(&to);
    return error;
}

/* As UTF-8, which can write every name. */
static char *narrow_list(LPCWSTR list)
{
    int letters = 0;
    while (list && list[letters]) while (list[letters++]) {}
    char *out = calloc((size_t)letters * 3 + 2, 1);
    if (out && letters) WideCharToMultiByte(CP_UTF8, 0, list, letters, out, letters * 3, NULL, NULL);
    return out;
}
int WINAPI SHFileOperationW(LPSHFILEOPSTRUCTW about)
{
    UTF8_NAMES;
    if (!about) return ERROR_INVALID_PARAMETER;
    char *from = narrow_list(about->pFrom), *to = narrow_list(about->pTo);
    SHFILEOPSTRUCTA narrow = {.hwnd = about->hwnd, .wFunc = about->wFunc, .pFrom = from, .pTo = to, .fFlags = about->fFlags};
    const int result = from && to ? SHFileOperationA(&narrow) : ERROR_NOT_ENOUGH_MEMORY;
    about->fAnyOperationsAborted = narrow.fAnyOperationsAborted, about->hNameMappings = NULL;
    free(from), free(to);
    return result;
}
