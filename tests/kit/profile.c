#include <windows.h>
#include <stdio.h>
#include <string.h>

const char kit_program_name[] = "kit-profile-test";
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

/* A file as an editor on Windows writes it: with its mark, in 16-bit letters of either order. */
static void write_wide(const char *name, const char *text, int big)
{
    FILE *file = fopen(name, "wb");
    CHECK(file);
    for (const char *mark = big ? "\xfe\xff" : "\xff\xfe"; *mark; ++mark) fputc(*mark, file);
    for (; *text; ++text) {
        const int letter = *text == '~' ? 0x20ac : *text == '^' ? 0x3b1 : (unsigned char)*text; /* a euro sign, and an alpha that 1252 does not have */
        fputc(big ? letter >> 8 : letter & 255, file), fputc(big ? letter & 255 : letter >> 8, file);
    }
    fclose(file);
}

static size_t bytes_of(const char *name, unsigned char *out, size_t size)
{
    FILE *file = fopen(name, "rb");
    const size_t got = file ? fread(out, 1, size, file) : 0;
    if (file) fclose(file);
    return got;
}

static int same_wide(const WCHAR *text, const char *right)
{
    while (*right && *text == (unsigned char)*right) ++text, ++right;
    return *text == (unsigned char)*right;
}

#define WIDE(name, ...) static const WCHAR name[] = {__VA_ARGS__, 0}
static void wide_files(void)
{
    WIDE(settings, 'S', 'e', 't', 't', 'i', 'n', 'g', 's');
    WIDE(version, 'v', 'e', 'r', 's', 'i', 'o', 'n');
    WIDE(money, 'M', 'o', 'n', 'e', 'y');
    WIDE(greek, 'G', 'r', 'e', 'e', 'k');
    WIDE(alpha, 0x3b1, 'b');
    WIDE(none, 'n', 'o', 'n', 'e');
    char text[64];
    WCHAR wide[64];
    unsigned char bytes[512], *end;
    for (int big = 0; big < 2; ++big) {
        const char *file = big ? "profile-test/big.ini" : "profile-test/little.ini";
        WCHAR name[64];
        for (size_t i = 0; i <= strlen(file); ++i) name[i] = (WCHAR)file[i];
        write_wide(file, "[Settings]\r\nLanguage=English\r\nVersion=1403\r\nMoney=5 ~\r\nGreek=^b\r\n\r\n[Main]\r\nx = 1", big);
        CHECK(GetPrivateProfileStringW(settings, version, none, wide, 64, name) == 4 && same_wide(wide, "1403"));
        CHECK(GetPrivateProfileStringA("settings", "Version", "", text, sizeof text, file) == 4 && !strcmp(text, "1403"));
        CHECK(GetPrivateProfileIntW(settings, version, 7, name) == 1403 && GetPrivateProfileIntA("Main", "x", 7, file) == 1);
        CHECK(GetPrivateProfileStringA("Settings", "Money", "", text, sizeof text, file) == 3 && !strcmp(text, "5 \x80"));
        CHECK(GetPrivateProfileStringW(settings, money, none, wide, 64, name) == 3 && wide[2] == 0x20ac);
        CHECK(GetPrivateProfileStringW(settings, greek, none, wide, 64, name) == 2 && !memcmp(wide, alpha, sizeof alpha));
        CHECK(GetPrivateProfileStringW(settings, alpha, none, wide, 64, name) == 4 && same_wide(wide, "none"));
        CHECK(GetPrivateProfileStringW(settings, version, none, wide, 3, name) == 2 && same_wide(wide, "14"));
        CHECK(GetPrivateProfileStringW(NULL, NULL, none, wide, 64, name) == 14 && same_wide(wide, "Settings") && same_wide(wide + 9, "Main") && !wide[14]);

        CHECK(WritePrivateProfileStringA("Settings", "Version", "1500", file) && WritePrivateProfileStringW(settings, alpha, greek, name));
        CHECK(WritePrivateProfileStringA("New", "a", "b", file) && WritePrivateProfileStringW(settings, money, NULL, name));
        const size_t size = bytes_of(file, bytes, sizeof bytes);
        CHECK(size > 2 && bytes[0] == (big ? 0xfe : 0xff) && bytes[1] == (big ? 0xff : 0xfe));
        for (size_t i = 2; i + 1 < size; i += 2) bytes[i / 2 - 1] = bytes[i + (size_t)big]; /* the lower bytes */
        end = bytes + size / 2 - 1, *end = 0;
        CHECK(!strcmp((char *)bytes, "[Settings]\r\nLanguage=English\r\nVersion=1500\r\nGreek=\xb1" "b\r\n\r\n\xb1" "b=Greek\r\n[Main]\r\nx = 1\r\n[New]\r\na=b\r\n"));
        CHECK(GetPrivateProfileStringW(settings, alpha, none, wide, 64, name) == 5 && same_wide(wide, "Greek"));
        CHECK(GetPrivateProfileStringW(settings, greek, none, wide, 64, name) == 2 && !memcmp(wide, alpha, sizeof alpha));
    }
}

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
    /* What a program did not ask to change stays as it was, down to the ends of the lines. */
    char all[256] = {0};
    CHECK(bytes_of("profile-test/Own.ini", (unsigned char *)all, sizeof all - 1) && !strcmp(all, "; a note\r\n[Last]\r\nx=1\r\n"));
    wide_files();
    return failures != 0;
}
