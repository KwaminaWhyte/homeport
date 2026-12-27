#include <windows.h>
#include <stdio.h>
#include <string.h>

const char kit_program_name[] = "kit-profile-test";
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

int main(void)
{
    char text[64];
    CHECK(WritePrivateProfileStringA("Ski", "FS", "1 2 3", "game.ini"));
    CHECK(WritePrivateProfileStringA("Other", "FS", "9", "game.ini"));
    CHECK(WritePrivateProfileStringA("Ski", "GS", "4", "game.ini"));
    CHECK(WritePrivateProfileStringA("ski", "fs", "7", "game.ini"));
    CHECK(GetPrivateProfileStringA("Ski", "FS", "none", text, sizeof text, "game.ini") == 1 && !strcmp(text, "7"));
    CHECK(GetPrivateProfileStringA("Ski", "GS", "none", text, sizeof text, "game.ini") == 1 && !strcmp(text, "4"));
    CHECK(GetPrivateProfileStringA("Other", "FS", "none", text, sizeof text, "GAME.INI") == 1 && !strcmp(text, "9"));
    CHECK(GetPrivateProfileStringA("Other", "GS", "none", text, sizeof text, "game.ini") == 4 && !strcmp(text, "none"));
    return failures != 0;
}
