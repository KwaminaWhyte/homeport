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
    /* A name with a folder is a file of its own; "." is the folder the program is in. */
    CHECK(CreateDirectoryA("profile-test", NULL) || GetLastError() == ERROR_ALREADY_EXISTS);
    FILE *file = fopen("profile-test/Own.ini", "w");
    CHECK(file && fputs("; a note\r\n[Sound]\r\nVolume = 80 \r\nName=\"a b\"\r\n[Last]\r\nx=1\r\n", file) >= 0 && !fclose(file));
    const char *own = ".\\Profile-Test\\own.ini";
    CHECK(GetPrivateProfileStringA("Sound", "Volume", "", text, sizeof text, own) == 2 && !strcmp(text, "80"));
    CHECK(GetPrivateProfileStringA("Sound", "Name", "", text, sizeof text, own) == 3 && !strcmp(text, "a b"));
    CHECK(GetPrivateProfileIntA("Last", "x", 5, own) == 1 && GetPrivateProfileIntA("Last", "y", 5, own) == 5);
    CHECK(GetPrivateProfileStringA(NULL, NULL, "", text, sizeof text, own) == 11 && !memcmp(text, "Sound\0Last\0", 12));
    CHECK(GetPrivateProfileStringA("Sound", NULL, "", text, sizeof text, own) == 12 && !memcmp(text, "Volume\0Name\0", 13));
    CHECK(GetPrivateProfileStringA("Sound", NULL, "", text, 9, own) == 7 && !memcmp(text, "Volume\0\0", 9));
    CHECK(WritePrivateProfileStringA("Sound", "Volume", "70", own) && GetPrivateProfileIntA("Sound", "Volume", 0, own) == 70);
    CHECK(WritePrivateProfileStringA("Sound", "Name", NULL, own) && !GetPrivateProfileStringA("Sound", "Name", "", text, sizeof text, own));
    CHECK(WritePrivateProfileStringA("Sound", NULL, NULL, own) && GetPrivateProfileIntA("Sound", "Volume", 3, own) == 3);
    CHECK(GetPrivateProfileIntA("Last", "x", 5, own) == 1);
    return failures != 0;
}
