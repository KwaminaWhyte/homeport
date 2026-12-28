/* MessageBox, as a Mac alert. A test run answers it from its --answer options, or with the default button. */
#include "quiet.h"
#include "window.h"

#include <stdio.h>
#include <string.h>

typedef struct Choice { int id; const char *text; } Choice;

static const struct { int count; Choice choices[3]; } sets[] = {
    [MB_OK] = {1, {{IDOK, "OK"}}},
    [MB_OKCANCEL] = {2, {{IDOK, "OK"}, {IDCANCEL, "Cancel"}}},
    [MB_ABORTRETRYIGNORE] = {3, {{IDABORT, "Abort"}, {IDRETRY, "Retry"}, {IDIGNORE, "Ignore"}}},
    [MB_YESNOCANCEL] = {3, {{IDYES, "Yes"}, {IDNO, "No"}, {IDCANCEL, "Cancel"}}},
    [MB_YESNO] = {2, {{IDYES, "Yes"}, {IDNO, "No"}}},
    [MB_RETRYCANCEL] = {2, {{IDRETRY, "Retry"}, {IDCANCEL, "Cancel"}}}};

static char answer[16];

void kit_script_answer(const char *button) { snprintf(answer, sizeof answer, "%s", button); }

int WINAPI MessageBoxA(HWND hwnd, LPCSTR text, LPCSTR caption, UINT type)
{
    (void)hwnd;
    UINT kind = type & MB_TYPEMASK;
    if (kind >= SDL_arraysize(sets)) kind = MB_OK;
    int count = sets[kind].count, chosen = (int)(type >> 8 & 0xf);
    const Choice *choices = sets[kind].choices;
    if (!caption) caption = "Error";
    if (!text) text = "";
    if (chosen >= count) chosen = 0;
    fprintf(stderr, "message \"%s\": %s\n", caption, text);
    if (kit_shown()) kit_present();
    if (kit_scripted()) {
        for (int i = 0; i < count; ++i) {
            if (!SDL_strcasecmp(answer, choices[i].text)) chosen = i;
        }
        return choices[chosen].id;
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
