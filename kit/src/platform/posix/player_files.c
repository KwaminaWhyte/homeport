/* What the game's installer would have put into the player's own folders: Homeport found it in the installer and put it into the app
 * (app/player_files.py), as Contents/Resources/player with a folder for each of Windows' folders below. It is copied to the player once,
 * at the first start, as an installer does it. A file that is there already stays, and one that the player throws away stays away. */
#include "internal.h"
#include "processes.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <shlobj.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

extern const char kit_program_name[] __attribute__((weak));
enum { TEXT = 4096, DEEPEST = 32 };

static bool make_folder(const char *path) /* and those above it */
{
    char part[TEXT];
    if ((size_t)snprintf(part, sizeof part, "%s", path) >= sizeof part) return false;
    for (char *at = part + 1; (at = strchr(at, '/')); *at++ = '/') *at = 0, mkdir(part, 0755);
    return !mkdir(part, 0755) || errno == EEXIST;
}

/* Under another name until it is whole, as the program may end at any time. */
static bool copy_file(const char *from, const char *to)
{
    struct stat there;
    char unfinished[TEXT + 32], data[65536];
    if (!lstat(to, &there)) return true;
    snprintf(unfinished, sizeof unfinished, "%s.%d", to, (int)getpid());
    int in = open(from, O_RDONLY | O_CLOEXEC | O_NOFOLLOW), out = in < 0 ? -1 : open(unfinished, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0644);
    ssize_t got = -1;
    bool good = out >= 0;
    while (good && (got = read(in, data, sizeof data)) > 0) good = write(out, data, (size_t)got) == got;
    if (in >= 0) close(in);
    if (out >= 0) good = !close(out) && good && !got;
    good = good && (!lstat(to, &there) || !rename(unfinished, to));
    if (out >= 0) unlink(unfinished); /* gone already when it was renamed */
    return good;
}

static bool copy_folder(const char *from, const char *to, int depth)
{
    DIR *all = opendir(from);
    if (!all) return errno == ENOENT;
    bool good = depth < DEEPEST && make_folder(to);
    for (struct dirent *one; good && (one = readdir(all));) {
        char source[TEXT], target[TEXT];
        struct stat what;
        if (!strcmp(one->d_name, ".") || !strcmp(one->d_name, "..")) continue;
        good = (size_t)snprintf(source, sizeof source, "%s/%s", from, one->d_name) < sizeof source && (size_t)snprintf(target, sizeof target, "%s/%s", to, one->d_name) < sizeof target &&
               !lstat(source, &what);
        if (good && S_ISDIR(what.st_mode)) good = copy_folder(source, target, depth + 1);
        else if (good && S_ISREG(what.st_mode)) good = copy_file(source, target);
    }
    closedir(all);
    return good;
}

void kit_player_files(void)
{
    UTF8_NAMES;
    static const struct { const char *name; int folder; } folders[] = {{"Documents", CSIDL_PERSONAL}, {"AppData", CSIDL_APPDATA}, {"LocalAppData", CSIDL_LOCAL_APPDATA}};
    char resources[TEXT], done[TEXT], from[TEXT + 32], windows[MAX_PATH], to[TEXT];
    struct stat what;
    if (!rr95_host_resources(resources, sizeof resources - 8) || stat(strcat(resources, "/player"), &what) || !S_ISDIR(what.st_mode)) return;
    if (!kit_support_path(done, sizeof done, "player files copied") || !access(done, F_OK)) return;
    bool good = true;
    for (size_t i = 0; i < sizeof folders / sizeof *folders; ++i) {
        snprintf(from, sizeof from, "%s/%s", resources, folders[i].name);
        if (stat(from, &what)) continue;
        good = SHGetFolderPathA(NULL, folders[i].folder | CSIDL_FLAG_CREATE, NULL, SHGFP_TYPE_CURRENT, windows) == S_OK && rr95_native_path(windows, to, sizeof to) && copy_folder(from, to, 0) && good;
    }
    const int file = good ? open(done, O_WRONLY | O_CREAT | O_CLOEXEC, 0644) : -1; /* or it is tried again at the next start */
    if (file >= 0) close(file);
    else fprintf(stderr, "%s: not all of the player's files could be copied\n", kit_program_name);
}
