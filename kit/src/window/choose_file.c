/* The windows for choosing a file or a folder: the Mac's own. In a hidden run nobody can use one, so --answer <ms>:<title>=<path> does. */
#include "quiet.h"
#include "window.h"
#include "../platform/posix/internal.h"
#include "../platform/posix/places.h"

#include <commdlg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { FILTERS = 32, LONG_NAME = 4096 };

DWORD kit_dialog_error;
DWORD WINAPI CommDlgExtendedError(void) { return kit_dialog_error; }

typedef struct Choice { bool going; char *names; /* each with a zero, and one zero more */ int filter; } Choice;

static void add_name(Choice *choice, const char *name)
{
    size_t length = 0, more = strlen(name) + 1;
    while (choice->names && choice->names[length]) length += strlen(choice->names + length) + 1;
    char *grown = realloc(choice->names, length + more + 1);
    if (!grown) return;
    memcpy(grown + length, name, more), grown[length + more] = 0, choice->names = grown;
}

/* SDL calls this from its event loop, which kit_run_while keeps going. */
static void SDLCALL chosen(void *context, const char *const *files, int filter)
{
    Choice *choice = context;
    if (!files) kit_tell("the Mac's window for a file did not open: %s\n", SDL_GetError());
    for (; files && *files; ++files) add_name(choice, *files);
    choice->filter = filter, choice->going = false;
}

static bool ask(HWND owner, SDL_FileDialogType type, const char *title, const char *start, const SDL_DialogFileFilter *filters, int count, bool many, Choice *choice)
{
    char shown[1024];
    if (!rr95_native_utf8(title, shown, sizeof shown)) SDL_strlcpy(shown, title, sizeof shown);
    if (kit_is_hidden()) {
        const char *answer = kit_answer_for(shown);
        kit_tell("choose \"%s\": %s\n", shown, answer ? answer : "nobody can in a hidden run; the program is told Cancel. To answer: --answer 0:<title>=<path>");
        if (answer) add_name(choice, answer);
        return choice->names != NULL;
    }
    SDL_PropertiesID about = SDL_CreateProperties();
    const bool was_able = owner && IsWindowEnabled(owner);
    SDL_SetStringProperty(about, SDL_PROP_FILE_DIALOG_TITLE_STRING, shown);
    if (*start) SDL_SetStringProperty(about, SDL_PROP_FILE_DIALOG_LOCATION_STRING, start);
    if (count) SDL_SetPointerProperty(about, SDL_PROP_FILE_DIALOG_FILTERS_POINTER, (void *)(uintptr_t)filters), SDL_SetNumberProperty(about, SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER, count);
    SDL_SetBooleanProperty(about, SDL_PROP_FILE_DIALOG_MANY_BOOLEAN, many);
    SDL_SetPointerProperty(about, SDL_PROP_FILE_DIALOG_WINDOW_POINTER, kit_shown());
    if (was_able) EnableWindow(owner, FALSE);
    kit_quiet_outside(true);
    choice->going = true;
    SDL_ShowFileDialogWithProperties(type, chosen, choice, about);
    kit_run_while(&choice->going);
    while (choice->going) SDL_PumpEvents(), SDL_Delay(10); /* the program is to quit, but the answer still comes to this choice */
    kit_quiet_outside(false);
    SDL_DestroyProperties(about);
    if (was_able) EnableWindow(owner, TRUE), SetForegroundWindow(owner);
    return choice->names != NULL;
}

/* From names, each with its patterns "*.txt;*.doc", to what the Mac takes: "txt;doc". A pattern that it cannot take shows all files. */
static int filters_of(const char *from, SDL_DialogFileFilter *filters, char *room, size_t size)
{
    int count = 0;
    size_t used = 0;
    while (from && *from && count < FILTERS) {
        const char *patterns = from + strlen(from) + 1, *at = patterns;
        char *out = room + used;
        size_t length = 0;
        bool all = !*patterns;
        filters[count].name = from;
        while (*at && !all) {
            while (*at == ' ' || *at == ';') ++at;
            size_t one = strcspn(at, ";");
            if (!one) break;
            while (one && at[one - 1] == ' ') --one;
            all = one < 3 || strncmp(at, "*.", 2) || used + length + one + 2 > size;
            for (size_t i = 2; i < one && !all; ++i) all = !SDL_isalnum((unsigned char)at[i]) && !strchr("-_.", at[i]);
            if (all) break;
            if (length) out[length++] = ';';
            memcpy(out + length, at + 2, one - 2), length += one - 2, out[length] = 0;
            at += strcspn(at, ";");
        }
        if (used + length + 3 > size) break;
        if (all || !length) out[0] = '*', length = 1;
        out[length] = 0, filters[count++].pattern = out, used += length + 1;
        from = *patterns ? patterns + strlen(patterns) + 1 : NULL;
    }
    return count;
}

/* The folder to begin in, with the file's name where the program gave one. */
static void start_at(const OPENFILENAMEA *dialog, char *out, size_t size)
{
    char native[LONG_NAME] = "";
    const char *file = dialog->lpstrFile ? dialog->lpstrFile : "";
    const bool whole = strchr(file, '\\') || strchr(file, '/') || strchr(file, ':');
    out[0] = 0;
    if (whole && rr95_native_path_for_create(file, out, size)) return;
    if (!rr95_native_path(dialog->lpstrInitialDir && *dialog->lpstrInitialDir ? dialog->lpstrInitialDir : ".", native, sizeof native)) return;
    char *absolute = realpath(native, NULL);
    snprintf(out, size, "%s/%s", absolute ? absolute : native, file);
    free(absolute);
}

static bool fail(DWORD error) { return kit_dialog_error = error, false; }

static bool give(OPENFILENAMEA *dialog, const Choice *choice, bool save)
{
    char name[LONG_NAME], utf8[LONG_NAME], *file = dialog->lpstrFile;
    size_t used = 0;
    for (const char *from = choice->names; *from; from += strlen(from) + 1) {
        rr95_place_chosen(from);
        if (!rr95_windows_path(from, utf8, sizeof utf8) || !rr95_program_text(utf8, name, sizeof name)) return fail(CDERR_DIALOGFAILURE);
        char *last = strrchr(name, '\\'), *dot = strrchr(last ? last : name, '.');
        const bool many = choice->names[strlen(choice->names) + 1] != 0;
        if (save && !dot && dialog->lpstrDefExt && *dialog->lpstrDefExt) {
            const size_t length = strlen(name);
            snprintf(name + length, sizeof name - length, ".%s", dialog->lpstrDefExt);
            last = strrchr(name, '\\'), dot = strrchr(name, '.');
        }
        if (many && last) { /* the folder once, then only names */
            if (!used) *last = 0;
            const char *part = used ? last + 1 : name;
            const size_t length = strlen(part) + 1, more = used ? 0 : strlen(last + 1) + 1;
            if (used + length + more + 1 > dialog->nMaxFile) return fail(FNERR_BUFFERTOOSMALL);
            memcpy(file + used, part, length), used += length;
            if (more) dialog->nFileOffset = (WORD)used, memcpy(file + used, last + 1, more), used += more;
            file[used] = 0;
            continue;
        }
        if (strlen(name) + 1 > dialog->nMaxFile) return fail(FNERR_BUFFERTOOSMALL);
        strcpy(file, name);
        dialog->nFileOffset = (WORD)(last ? last + 1 - name : 0), dialog->nFileExtension = (WORD)(dot ? dot + 1 - name : 0);
        if (dialog->lpstrFileTitle && dialog->nMaxFileTitle) snprintf(dialog->lpstrFileTitle, dialog->nMaxFileTitle, "%s", last ? last + 1 : name);
        dialog->Flags &= ~(DWORD)OFN_EXTENSIONDIFFERENT;
        if (dot && dialog->lpstrDefExt && SDL_strcasecmp(dot + 1, dialog->lpstrDefExt)) dialog->Flags |= OFN_EXTENSIONDIFFERENT;
    }
    dialog->Flags &= ~(DWORD)OFN_READONLY;
    if (choice->filter >= 0) dialog->nFilterIndex = (DWORD)choice->filter + 1;
    return true;
}

static BOOL choose(OPENFILENAMEA *dialog, bool save)
{
    char start[LONG_NAME], room[LONG_NAME];
    SDL_DialogFileFilter filters[FILTERS];
    Choice choice = {.filter = -1};
    kit_dialog_error = 0;
    if (!dialog || !dialog->lpstrFile || dialog->nMaxFile < 2) return fail(CDERR_INITIALIZATION);
    start_at(dialog, start, sizeof start);
    const int count = filters_of(dialog->lpstrFilter, filters, room, sizeof room);
    const char *title = dialog->lpstrTitle && *dialog->lpstrTitle ? dialog->lpstrTitle : save ? "Save As" : "Open";
    const bool good = ask(dialog->hwndOwner, save ? SDL_FILEDIALOG_SAVEFILE : SDL_FILEDIALOG_OPENFILE, title, start, filters, count,
                          !save && dialog->Flags & OFN_ALLOWMULTISELECT, &choice) && give(dialog, &choice, save);
    free(choice.names);
    return good;
}

BOOL WINAPI GetOpenFileNameA(LPOPENFILENAMEA dialog) { return choose(dialog, false); }
BOOL WINAPI GetSaveFileNameA(LPOPENFILENAMEA dialog) { return choose(dialog, true); }

bool kit_choose_folder(HWND owner, const char *title, const char *start, char *out, size_t size)
{
    char native[LONG_NAME] = "", utf8[LONG_NAME];
    Choice choice = {.filter = -1};
    if (start && *start && !rr95_native_path(start, native, sizeof native)) native[0] = 0;
    bool good = ask(owner, SDL_FILEDIALOG_OPENFOLDER, title && *title ? title : "Browse for Folder", native, NULL, 0, false, &choice);
    if (good && !(rr95_windows_path(choice.names, utf8, sizeof utf8) && rr95_program_text(utf8, out, size))) good = false;
    free(choice.names);
    return good;
}
