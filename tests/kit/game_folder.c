/* A game inside a Mac app runs from its own copy of the game's files, so it can save without changing the app. */
#include <windows.h>
#include "../../kit/src/platform/posix/host.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

const char kit_program_file[] = "program/The Game.exe"; /* a converted game's names.c says this */

#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static bool holds(const char *path, const char *text)
{
    char read[64] = "";
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    size_t got = fread(read, 1, sizeof read - 1, file);
    fclose(file);
    return got == strlen(text) && !memcmp(read, text, got);
}

static bool put(const char *path, const char *text)
{
    FILE *file = fopen(path, "wb");
    return file && fputs(text, file) >= 0 && !fclose(file);
}

/* What the copy of this program inside the app does: the game's part. */
static int inside(const char *expected)
{
    char native[4096], resources[4096], name[MAX_PATH * 4];
    CHECK(rr95_host_prepare_game_folder());
    CHECK(rr95_host_executable(native, sizeof native) && !strcmp(native, expected));
    CHECK(rr95_host_resources(resources, sizeof resources) && strstr(resources, "/Test Game.app/Contents/Resources"));
    CHECK(GetModuleFileNameA(NULL, name, sizeof name) && strstr(name, "\\Application Support\\testgame\\game\\program\\The Game.exe"));
    strstr(name, "\\program\\The Game.exe")[1] = 0;
    CHECK(SetCurrentDirectoryA(name));
    HANDLE level = CreateFileA("levels\\ONE.DAT", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    CHECK(level != INVALID_HANDLE_VALUE);
    CloseHandle(level);
    HANDLE save = CreateFileA("save.dat", GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, 0, NULL);
    CHECK(save != INVALID_HANDLE_VALUE);
    DWORD used, size = GetFileSize(save, NULL);
    SetFilePointer(save, 0, NULL, FILE_END);
    CHECK(WriteFile(save, "x", 1, &used, NULL));
    CloseHandle(save);
    return size ? 20 : 10; /* played before, or for the first time */
}

int main(int argc, char **argv)
{
    if (argc == 3 && !strcmp(argv[1], "--inside")) return inside(argv[2]);
#ifdef __APPLE__
    char own[4096], root[] = "/tmp/kit-game-folder-XXXXXX", real[4096], command[20000], path[4300], expected[4300];
    CHECK(rr95_host_prepare_game_folder()); /* nothing to do outside an app */
    CHECK(rr95_host_executable(own, sizeof own) && strstr(own, "game_folder"));
    CHECK(mkdtemp(root) && realpath(root, real));
    snprintf(command, sizeof command, "mkdir -p '%s/Test Game.app/Contents/MacOS' '%s/Test Game.app/Contents/Resources/game/levels' '%s/home' && "
             "cp '%s' '%s/Test Game.app/Contents/MacOS/testgame'", real, real, real, own, real);
    CHECK(!system(command));
    snprintf(path, sizeof path, "%s/Test Game.app/Contents/Resources/game/levels/one.dat", real);
    CHECK(put(path, "level"));
    snprintf(path, sizeof path, "%s/home", real);
    setenv("HOME", path, 1);
    snprintf(expected, sizeof expected, "%s/home/Library/Application Support/testgame/game/testgame", real);
    snprintf(command, sizeof command, "'%s/Test Game.app/Contents/MacOS/testgame' --inside '%s'", real, expected);
    int first = system(command), second = system(command);
    CHECK(WIFEXITED(first) && WEXITSTATUS(first) == 10);
    CHECK(WIFEXITED(second) && WEXITSTATUS(second) == 20); /* the save is still there */
    snprintf(path, sizeof path, "%s/home/Library/Application Support/testgame/game/save.dat", real);
    CHECK(holds(path, "xx"));
    snprintf(path, sizeof path, "%s/Test Game.app/Contents/Resources/game/save.dat", real);
    CHECK(access(path, F_OK)); /* and never in the app */
    snprintf(command, sizeof command, "ls '%s/home/Library/Application Support/testgame' | wc -l | tr -d ' \\n' | grep -qx 1", real);
    CHECK(!system(command)); /* no half copy left behind */
    snprintf(command, sizeof command, "rm -r '%s'", real);
    CHECK(!system(command));
#endif
    puts("ok");
    return 0;
}
