/* Starts a Windows program's own WinMain. */
#include "held_keys.h"
#include "kit.h"
#include "person.h"
#include "quiet.h"
#include "screen.h"
#include "settings.h"
#include "../platform/posix/host.h"
#include "../platform/posix/internal.h"
#include "../platform/posix/network.h"
#include "../platform/posix/processes.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern const char kit_start_folder[];
bool kit_scripted(void); /* script.c */

/* It is named from the game's folder, which the program itself need not lie in. */
static void enter_start_folder(const char *game)
{
    UTF8_NAMES; /* both parts */
    char path[MAX_PATH * 4];
    if (!rr95_windows_path(game, path, sizeof path)) return;
    size_t length = strlen(path);
    snprintf(path + length, sizeof path - length, "\\%s", kit_start_folder);
    if (!SetCurrentDirectoryA(path)) fprintf(stderr, "%s: cannot start in %s\n", kit_program_name, path);
}

/* The program's name in quotes, then its arguments, without the kit's test options. */
static char command_line[32768];
LPSTR WINAPI GetCommandLineA(void) { return command_line; }

/* Hidden runs choose SDL's silent drivers in the environment. They are for the kit's SDL, and not for one that the game brings along,
 * which knows only those of Windows. */
static void keep_drivers(void)
{
    static const char *const names[] = {SDL_HINT_VIDEO_DRIVER, SDL_HINT_AUDIO_DRIVER};
    for (size_t i = 0; i < sizeof names / sizeof *names; ++i) {
        const char *chosen = getenv(names[i]);
        if (!chosen) continue;
        SDL_SetHintWithPriority(names[i], chosen, SDL_HINT_OVERRIDE);
        kit_process_keeps(names[i], chosen); /* the programs it starts are as hidden */
        unsetenv(names[i]);
    }
}

/* What another program of the game wrote after the name of this one. */
static const char *after_the_name(const char *command)
{
    while (*command == ' ' || *command == '\t') ++command;
    if (*command == '"') command += 1 + strcspn(command + 1, "\""), command += *command == '"';
    else command += strcspn(command, " \t");
    return command + strspn(command, " \t");
}

int main(int argc, char **argv)
{
    const char *start_folder, *given = kit_process_begin(&start_folder);
    char command[2048] = "", name[MAX_PATH * 4] = "";
    const bool network_as_chosen = kit_network_begin();
    for (int i = 1; i < argc; ++i) {
        int used = i + 1 < argc ? kit_test_option(argv[i], argv[i + 1]) : 0;
        if (used) {
            if (!strcmp(argv[i], "--clock") || !strcmp(argv[i], "--screen") || !strcmp(argv[i], "--quit") || !strcmp(argv[i], "--picture")) kit_process_test_option(argv[i], argv[i + 1]);
            i += used - 1;
            continue;
        }
        size_t length = strlen(command);
        const char *quote = !*argv[i] || strpbrk(argv[i], " \t") ? "\"" : "";
        char own[2048];
        if (kit_own_page() && rr95_program_text(argv[i], own, sizeof own)) argv[i] = strdup(own);
        snprintf(command + length, sizeof command - length, "%s%s%s%s", length ? " " : "", quote, argv[i], quote);
    }
    signal(SIGPIPE, SIG_IGN); /* sending to someone who has left is an error on Windows, not the end of the program */
    keep_drivers();
    if (!kit_start_video()) {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return 1;
    }
    kit_screen_look();
    if (!network_as_chosen) {
        kit_tell("%s: the network could not be switched off for it\n", kit_program_name);
        if (!kit_scripted())
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, kit_program_name, "You chose no network for this game, and your Mac did not switch it off. So the game was not started.\n\nYou can change that in Homeport, in the game's settings.", NULL);
        return 1;
    }
    kit_settings_start();
    kit_quiet_start();
    kit_last_start();
    kit_played_start();
    GetModuleFileNameA(NULL, name, sizeof name);
    char *arguments = command;
    if (given) {
        if (!rr95_program_text(given, command_line, sizeof command_line)) snprintf(command_line, sizeof command_line, "%s", given);
        arguments = command_line + (after_the_name(command_line) - command_line);
    } else snprintf(command_line, sizeof command_line, "\"%s\"%s%s", name, *command ? " " : "", command);
    /* Windows starts a program in its own folder, where games look for their files. */
    char folder[4096];
    if (!rr95_host_prepare_game_folder()) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, kit_program_name, "The game's files could not be copied. Is the disk full?", NULL);
        return 1;
    }
    kit_player_files();
    char *slash = rr95_host_executable(folder, sizeof folder) ? strrchr(folder, '/') : NULL;
    if (slash) *slash = 0;
    if (!slash || chdir(folder)) fprintf(stderr, "%s: cannot start in its own folder\n", kit_program_name);
    if (start_folder) {
        if (chdir(start_folder)) fprintf(stderr, "%s: cannot start in %s\n", kit_program_name, start_folder);
    } else if (slash && *kit_start_folder) enter_start_folder(folder);
    HRSRC manifest = FindResourceA(NULL, (LPCSTR)(uintptr_t)1, (LPCSTR)(uintptr_t)24); /* RT_MANIFEST */
    if (manifest && kit_screen_says_sharp(LockResource(LoadResource(NULL, manifest)), SizeofResource(NULL, manifest))) kit_screen_sharp();
    int result = WinMain(GetModuleHandleA(NULL), NULL, arguments, SW_SHOWNORMAL);
    SDL_Quit();
    return result;
}
