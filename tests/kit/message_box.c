/* A hidden run and message boxes: nobody reads them, so a question ends the run, and so does any box before the first key or
 * button, unless the run was told what to press. The program starts itself once for each way. */
#include <windows.h>
#include "../../kit/src/window/kit.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

const char kit_program_name[] = "kit-message-box-test";
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static void after_a_key(void)
{
    const WNDCLASSA window_class = {.lpfnWndProc = DefWindowProcA, .lpszClassName = "test"};
    MSG message;
    RegisterClassA(&window_class);
    ShowWindow(CreateWindowExA(0, "test", "test", WS_POPUP, 0, 0, 64, 48, NULL, NULL, NULL, NULL), SW_SHOW);
    kit_test_option("--press", "20:A");
    while (GetMessageA(&message, NULL, 0, 0) && message.message != WM_KEYUP) DispatchMessageA(&message);
}

/* What each way returns when its box was pressed away. */
static int box(const char *way)
{
    const UINT kind = strstr(way, "question") ? MB_YESNO : strstr(way, "cancel") ? MB_OKCANCEL : MB_OK;
    if (strstr(way, "later")) after_a_key();
    if (strstr(way, "told")) kit_test_option("--answer", "0:The = terms=no"), kit_test_option("--answer", "0:Something else=Yes");
    if (strstr(way, "wrong")) kit_test_option("--answer", "0:The terms=Yes"), kit_test_option("--answer", "0:The = terms=Maybe");
    if (strstr(way, "without title")) kit_test_option("--answer", "0:Yes");
    if (strstr(way, "own")) kit_test_option("--answer", "0:The = terms=OK");
    return MessageBoxA(NULL, "By pressing this button you agree.", "The = terms", kind);
}

static char said[4096];
static int run(const char *program, const char *way)
{
    char command[2048];
    snprintf(command, sizeof command, "'%s' '%s' 2>&1", program, way);
    fflush(NULL);
    FILE *out = popen(command, "r");
    if (!out) return -1;
    said[fread(said, 1, sizeof said - 1, out)] = 0;
    const int ended = pclose(out);
    return WIFEXITED(ended) ? WEXITSTATUS(ended) : -1;
}

int main(int count, char **arguments)
{
    enum { ENDED = 78 };
    if (count > 1) return box(arguments[1]);
    char picture[1024];
    snprintf(picture, sizeof picture, "%s/Library/Application Support/%s/message-box.png", getenv("HOME"), kit_program_name);
    unlink(picture);

    CHECK(run(arguments[0], "question") == ENDED);
    CHECK(strstr(said, "message \"The = terms\": By pressing this button you agree.\n"));
    CHECK(strstr(said, "the buttons are Yes, No. To press one: --answer 0:The = terms=Yes\n"));
    CHECK(strstr(said, "no picture: the program has no window yet") && access(picture, F_OK));
    CHECK(run(arguments[0], "cancel") == ENDED && strstr(said, "the buttons are OK, Cancel."));
    CHECK(run(arguments[0], "at once") == ENDED && strstr(said, "you agree."));

    CHECK(run(arguments[0], "later question") == ENDED && strstr(said, "message-box.png") && !access(picture, F_OK));
    CHECK(run(arguments[0], "later") == IDOK && strstr(said, "you agree.") && !strstr(said, "ends at that box"));

    CHECK(run(arguments[0], "told question") == IDNO && strstr(said, "you agree."));
    CHECK(run(arguments[0], "own") == IDOK && run(arguments[0], "own cancel") == IDOK);
    CHECK(run(arguments[0], "own question") == ENDED); /* it has no such button */
    CHECK(run(arguments[0], "wrong question") == ENDED);
    CHECK(run(arguments[0], "without title, question") == 2 && strstr(said, "--answer needs the title of the box"));
    return failures != 0;
}
