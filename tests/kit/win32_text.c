#include <windows.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

/* A Windows long is 32 bits: %ld must not read a native 64-bit long. */
int main(void)
{
    char text[1025];
    volatile int negative = -61;
    CHECK(wsprintfA(text, "%ld", negative) == 3 && !strcmp(text, "-61"));
    CHECK(wsprintfA(text, "%7ld|%-5ld|%05ld", negative, negative, negative) == 19 && !strcmp(text, "    -61|-61  |-0061"));
    CHECK(wsprintfA(text, "%lu %lX", 0xffffffffu, 0xabcdef01u) == 19 && !strcmp(text, "4294967295 ABCDEF01"));
    CHECK(wsprintfA(text, "%d%% of %s, %c", negative, "ld %ld", 'l') == 17 && !strcmp(text, "-61% of ld %ld, l"));
    CHECK(wsprintfA(text, "%s", "") == 0 && !text[0]);
    const WCHAR wide[] = {'c', 0xe9, 0x2013, 0xc4, 0};
    WCHAR back[8];
    /* One byte a letter. The DOS page of a program of 1252 is read as 1252: see nls.c. */
    CHECK(CharToOemW(wide, text) && !memcmp(text, "c\xe9\x96\xc4", 5));
    CHECK(OemToCharW(text, back) && !memcmp(back, wide, sizeof wide));
    CHECK(!CharToOemW(NULL, text) && !OemToCharW("a", NULL));
    if (failures) return 1;
    puts("Windows text formatting passed.");
    return 0;
}
