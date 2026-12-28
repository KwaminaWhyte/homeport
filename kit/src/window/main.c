/* Starts a Windows program's own WinMain. */
#include "kit.h"
#include "quiet.h"
#include "settings.h"
#include "../platform/posix/host.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

extern const char kit_start_folder[];

static void enter_start_folder(void)
{
    char path[MAX_PATH * 4];
    DWORD length = GetModuleFileNameA(NULL, path, sizeof path);
    char *name = length && length < sizeof path ? strrchr(path, '\\') : NULL;
    if (!name) return;
    snprintf(name + 1, sizeof path - (size_t)(name + 1 - path), "%s", kit_start_folder);
    if (!SetCurrentDirectoryA(path)) fprintf(stderr, "%s: cannot start in %s\n", kit_program_name, path);
}

/* The program's name in quotes, then its arguments, without the kit's test options. */
static char command_line[MAX_PATH * 4 + 2048];
LPSTR WINAPI GetCommandLineA(void) { return command_line; }

int main(int argc, char **argv)
{
    char command[2048] = "", name[MAX_PATH * 4] = "";
    for (int i = 1; i < argc; ++i) {
        int used = i + 1 < argc ? kit_test_option(argv[i], argv[i + 1]) : 0;
        if (used) {
            i += used - 1;
            continue;
        }
        size_t length = strlen(command);
        snprintf(command + length, sizeof command - length, "%s%s", length ? " " : "", argv[i]);
    }
    signal(SIGPIPE, SIG_IGN); /* sending to someone who has left is an error on Windows, not the end of the program */
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return 1;
    }
    kit_settings_start();
    kit_quiet_start();
    GetModuleFileNameA(NULL, name, sizeof name);
    snprintf(command_line, sizeof command_line, "\"%s\"%s%s", name, *command ? " " : "", command);
    /* Windows starts a program in its own folder, where games look for their files. */
    char folder[4096];
    if (!rr95_host_prepare_game_folder()) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, kit_program_name, "The game's files could not be copied. Is the disk full?", NULL);
        return 1;
    }
    char *slash = rr95_host_executable(folder, sizeof folder) ? strrchr(folder, '/') : NULL;
    if (slash) *slash = 0;
    if (!slash || chdir(folder)) fprintf(stderr, "%s: cannot start in its own folder\n", kit_program_name);
    if (*kit_start_folder) enter_start_folder();
    int result = WinMain(GetModuleHandleA(NULL), NULL, command, SW_SHOWNORMAL);
    SDL_Quit();
    return result;
}
