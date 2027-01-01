/* What --press, --mouse, --shot and the other test options do, each at its time. */
#include "window.h"
#include "screen.h"
#include "settings.h"
#include "clock.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SCRIPT = 8192 };
typedef struct Script { Uint64 at; char kind; char text[1024]; } Script;
static Script script[SCRIPT];
static int script_count, script_next;

static FILE *orders; /* --orders <file>: steps that somebody writes while the program runs, one in a line, such as "press Return" */

bool kit_scripted(void) { return script_count != 0 || orders; }
Uint64 kit_script_next(void)
{
    const Uint64 next = script_next < script_count ? script[script_next].at : UINT64_MAX;
    return orders ? SDL_min(next, kit_ticks() + 50) : next;
}

static void add_script(Uint64 at, char kind, const char *text)
{
    if (script_count == SCRIPT) {
        fprintf(stderr, "too many test steps: at most %d\n", SCRIPT);
        exit(2);
    }
    int place = script_count++;
    for (; place && script[place - 1].at > at; --place) script[place] = script[place - 1];
    script[place] = (Script){.at = at, .kind = kind};
    snprintf(script[place].text, sizeof script[place].text, "%s", text);
}

int kit_test_option(const char *name, const char *value)
{
    static const struct { const char *name; char kind; } options[] = {
        {"--press", 'k'}, {"--hold", 'h'}, {"--shot", 's'}, {"--picture", 's'}, {"--quit", 'q'}, {"--mouse", 'm'}, {"--size", 'z'},
        {"--click", 'l'}, {"--right-click", 'r'}, {"--double-click", 'd'}, {"--answer", 'a'},
        {"--wheel", 'w'}, {"--wheel-across", 'x'}, {"--focus", 'f'}, {"--pad", 'p'}};
    enum { TAP = 80 }; /* how long a person holds a key or button; shorter is missed by programs that look now and then */
    char kind = 0, text[sizeof script[0].text], *end;
    for (size_t i = 0; i < SDL_arraysize(options); ++i) {
        if (!strcmp(name, options[i].name)) kind = options[i].kind;
    }
    if (value && !strcmp(name, "--clock") && (!strcmp(value, "virtual") || !strcmp(value, "real"))) {
        if (value[0] == 'v') kit_clock_virtual(); else kit_clock_real();
        return 2;
    }
    if (value && !strcmp(name, "--screen")) return kit_screen_pretend(value) ? 2 : 0;
    if (value && !strcmp(name, "--orders")) return (orders = fopen(value, "r")) ? 2 : 0;
    if (!value || !kind) return 0;
    Uint64 at = strtoull(value, &end, 10), length = TAP;
    if (kind != 'q' && *end != ':') return 0;
    if (kind == 'a' && !at) return kit_script_answer(end + 1), 2; /* a box may come before the first message */
    /* The program is about to move to its own folder. */
    char *folder = kind == 's' && end[1] != '/' ? SDL_GetCurrentDirectory() : NULL;
    snprintf(text, sizeof text, "%s%s", folder ? folder : "", kind == 'q' ? "" : end + 1);
    SDL_free(folder);
    char *last = kind == 'h' ? strrchr(text, ':') : NULL;
    if (kind == 'h' && !last) last = strrchr(text, ',');
    if (last) *last = 0, length = strtoull(last + 1, NULL, 10), kind = 'k';
    if (last && sscanf(text, "%*d,%d", &(int){0}) == 1) kind = 'l'; /* a place holds the left button there */
    add_script(at, kind, text);
    if (kind == 'k') add_script(at + length, 'u', text);
    if (kind == 'l' || kind == 'r') add_script(at + length, kind == 'l' ? 'L' : 'R', text);
    if (kind == 'd') add_script(at + TAP, 'L', text), add_script(at + TAP * 2, 'l', text), add_script(at + TAP * 3, 'L', text);
    return 2;
}

/* A line without its end is still being written: it is read again later. */
static void read_orders(void)
{
    char line[sizeof script[0].text], name[32], value[sizeof line + 24];
    for (long from = ftell(orders); clearerr(orders), fgets(line, sizeof line, orders); from = ftell(orders)) {
        if (!strchr(line, '\n')) { fseek(orders, from, SEEK_SET); return; }
        line[strcspn(line, "\r\n")] = 0;
        const size_t length = strcspn(line, " ");
        snprintf(name, sizeof name, "--%.*s", (int)SDL_min(length, 24), line);
        snprintf(value, sizeof value, "%llu%s%s", (unsigned long long)kit_ticks(), line[length] ? ":" : "", line[length] ? line + length + 1 : "");
        if (line[0] && kit_test_option(name, value) != 2) fprintf(stderr, "no such step: %s\n", line);
    }
}

void kit_script_run(void)
{
    if (orders) read_orders();
    while (script_next < script_count && script[script_next].at <= kit_ticks()) {
        if (kit_picture_waiting && script[script_next].kind != 'q') return; /* it must show what came before */
        const Script *entry = &script[script_next++];
        int x = 0, y = 0;
        if (entry->kind == 'q') kit_leave_hidden(kit_first_window());
        else if (entry->kind == 'a') kit_script_answer(entry->text);
        else if (entry->kind == 'f') kit_activate(entry->text[0] != '0');
        else if (entry->kind == 'p') kit_test_pad(entry->text);
        else if (entry->kind == 'w') kit_mouse_wheel(SDL_atoi(entry->text));
        else if (entry->kind == 'x') kit_mouse_wheel_across(SDL_atoi(entry->text));
        else if ((entry->kind == 'k' || entry->kind == 'u') && kit_button_named(entry->text) >= 0) kit_mouse_button((UINT)kit_button_named(entry->text), entry->kind == 'k');
        else if (entry->kind == 'k' || entry->kind == 'u') {
            SDL_Keycode pressed = SDL_GetKeyFromName(entry->text), key = kit_settings_key(pressed);
            kit_change_key(key, entry->kind == 'k', false);
            if (entry->kind == 'k' && key == pressed && strlen(entry->text) == 1) kit_text(entry->text);
            if (entry->kind == 'k' && key == pressed && !strcmp(entry->text, "Space")) kit_text(" ");
        } else if (entry->kind == 's') {
            kit_shoot(entry->text);
        } else if (sscanf(entry->text, "%d,%d", &x, &y) == 2) {
            if (entry->kind == 'z') {
                kit_test_size(x, y);
                continue;
            }
            kit_mouse_move((POINT){x, y - kit_menu_height()});
            if (entry->kind != 'm') kit_mouse_button(entry->kind == 'r' || entry->kind == 'R', entry->kind == 'l' || entry->kind == 'r' || entry->kind == 'd');
        }
    }
}
