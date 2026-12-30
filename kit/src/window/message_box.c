/* MessageBox, as a Mac alert. A hidden run has nobody who reads it, and the box may hold an agreement. So the run ends there, with
 * the text in the log and a picture, unless --answer <ms>:<title>=<button> says what to press for that title. Only a box with
 * nothing but OK, after the first key or button of the run, is pressed away by itself. */
#include "person.h"
#include "quiet.h"
#include "window.h"
#include "../platform/posix/internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct Choice { int id; const char *text; } Choice;

static const struct { int count; Choice choices[3]; } sets[] = {
    [MB_OK] = {1, {{IDOK, "OK"}}},
    [MB_OKCANCEL] = {2, {{IDOK, "OK"}, {IDCANCEL, "Cancel"}}},
    [MB_ABORTRETRYIGNORE] = {3, {{IDABORT, "Abort"}, {IDRETRY, "Retry"}, {IDIGNORE, "Ignore"}}},
    [MB_YESNOCANCEL] = {3, {{IDYES, "Yes"}, {IDNO, "No"}, {IDCANCEL, "Cancel"}}},
    [MB_YESNO] = {2, {{IDYES, "Yes"}, {IDNO, "No"}}},
    [MB_RETRYCANCEL] = {2, {{IDRETRY, "Retry"}, {IDCANCEL, "Cancel"}}}};

enum { ANSWERS = 32, NOBODY_ANSWERED = 78 };
static char answers[ANSWERS][1024]; /* <title>=<button>, the newest last */
static int answer_count;
static bool had_input;

void kit_box_after_input(void) { had_input = true; }

void kit_script_answer(const char *answer)
{
    if (!strchr(answer, '=')) {
        fprintf(stderr, "--answer needs the title of the box: --answer <ms>:<title>=<button>, not \"%s\"\n", answer);
        exit(2);
    }
    if (answer_count == ANSWERS) memmove(answers, answers + 1, sizeof answers - sizeof *answers), --answer_count;
    snprintf(answers[answer_count++], sizeof *answers, "%s", answer);
}

/* What was said for this title, or -1. */
static int answered(const char *caption, const Choice *choices, int count)
{
    for (int i = answer_count; i--;) {
        const char *button = strrchr(answers[i], '=');
        const size_t length = (size_t)(button++ - answers[i]);
        if (strlen(caption) != length || strncmp(caption, answers[i], length)) continue;
        for (int k = 0; k < count; ++k) {
            if (!SDL_strcasecmp(button, choices[k].text)) return k;
        }
    }
    return -1;
}

/* For a window of the Mac's own that a hidden run cannot see: what was said for its title, whole, or NULL. */
const char *kit_answer_for(const char *caption)
{
    const size_t length = strlen(caption);
    for (int i = answer_count; i--;) if (!strncmp(answers[i], caption, length) && answers[i][length] == '=') return answers[i] + length + 1;
    return NULL;
}

bool kit_is_hidden(void)
{
    const char *driver = SDL_GetCurrentVideoDriver();
    if (!driver) driver = getenv("SDL_VIDEO_DRIVER");
    return kit_scripted() || answer_count || (driver && (!strcmp(driver, "dummy") || !strcmp(driver, "offscreen")));
}

/* No code of the program runs after this: it could take the silence for a yes. */
static _Noreturn void end_here(const char *caption, const Choice *choices, int count)
{
    char picture[1024];
    const char *home = getenv("HOME");
    kit_tell("this hidden run ends at that box, as nobody has read it; the buttons are");
    for (int i = 0; i < count; ++i) kit_tell("%s %s", i ? "," : "", choices[i].text);
    kit_tell(". To press one: --answer 0:%s=%s\n", caption, choices[0].text);
    snprintf(picture, sizeof picture, "%s/Library/Application Support/%s", home ? home : ".", kit_program_name);
    SDL_CreateDirectory(picture);
    snprintf(picture + strlen(picture), sizeof picture - strlen(picture), "/message-box.png");
    if (kit_shown()) kit_save_picture(picture);
    else kit_tell("no picture: the program has no window yet\n");
    fflush(NULL);
    if (kit_let_go_of_wheels) kit_let_go_of_wheels();
    _exit(NOBODY_ANSWERED);
}

static int show(LPCSTR text, LPCSTR caption, UINT type, bool ours)
{
    UINT kind = type & MB_TYPEMASK;
    if (kind >= SDL_arraysize(sets)) kind = MB_OK;
    int count = sets[kind].count, chosen = (int)(type >> 8 & 0xf);
    const Choice *choices = sets[kind].choices;
    if (!caption) caption = "Error";
    if (!text) text = "";
    char shown_text[8192], shown_caption[1024]; /* the Mac's own window takes UTF-8 */
    if (rr95_native_utf8(text, shown_text, sizeof shown_text)) text = shown_text;
    if (rr95_native_utf8(caption, shown_caption, sizeof shown_caption)) caption = shown_caption;
    if (chosen >= count) chosen = 0;
    kit_tell("message \"%s\": %s\n", caption, text);
    kit_last_message();
    if (kit_shown()) kit_present();
    if (kit_is_hidden()) {
        const int said = answered(caption, choices, count);
        if (said < 0 && !ours && (count > 1 || !had_input)) end_here(caption, choices, count);
        return choices[said < 0 ? chosen : said].id;
    }
    SDL_MessageBoxButtonData buttons[3];
    for (int i = 0; i < count; ++i) {
        SDL_MessageBoxButtonFlags keys = i == chosen ? SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT : 0;
        if (choices[i].id == IDCANCEL) keys |= SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT;
        buttons[i] = (SDL_MessageBoxButtonData){keys, choices[i].id, choices[i].text};
    }
    UINT icon = type & MB_ICONMASK;
    SDL_MessageBoxFlags look = icon == MB_ICONHAND ? SDL_MESSAGEBOX_ERROR : icon == MB_ICONEXCLAMATION ? SDL_MESSAGEBOX_WARNING : SDL_MESSAGEBOX_INFORMATION;
    SDL_MessageBoxData box = {look | SDL_MESSAGEBOX_BUTTONS_LEFT_TO_RIGHT, kit_shown(), caption, text, count, buttons, NULL};
    int id = 0;
    kit_quiet_outside(true); /* the player reads it */
    bool answered = SDL_ShowMessageBox(&box, &id);
    kit_quiet_outside(false);
    /* Closing the box without a button means Cancel where there is one. */
    if (!answered || id < 0) id = kind == MB_OKCANCEL || kind == MB_YESNOCANCEL || kind == MB_RETRYCANCEL ? IDCANCEL : choices[chosen].id;
    return id;
}

int WINAPI MessageBoxA(HWND hwnd, LPCSTR text, LPCSTR caption, UINT type) { return (void)hwnd, show(text, caption, type, false); }

/* The kit's own question. */
bool kit_ask(const char *text) { return show(text, kit_program_name, MB_YESNO | MB_DEFBUTTON2 | MB_ICONEXCLAMATION, true) == IDYES; }

/* The kit's own word to the player, which is no question: a hidden run goes on. */
void kit_say(const char *text) { show(text, kit_program_name, MB_OK | MB_ICONHAND, true); }
