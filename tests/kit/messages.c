/* FormatMessage: the system's texts, a program's own with what is put in, lines of a width, and a module's table. */
#include <windows.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

enum { STRING = FORMAT_MESSAGE_FROM_STRING, SYSTEM = FORMAT_MESSAGE_FROM_SYSTEM, ARRAY = FORMAT_MESSAGE_ARGUMENT_ARRAY, PLAIN = FORMAT_MESSAGE_IGNORE_INSERTS };
static char text[256];
static bool gives(DWORD flags, const char *source, const DWORD_PTR *list, const char *wanted)
{
    const DWORD length = FormatMessageA(flags | ARRAY, source, 0, 0, text, sizeof text, (va_list *)(void *)(uintptr_t)list);
    if (length == strlen(wanted) && !strcmp(text, wanted)) return true;
    return fprintf(stderr, "got: %s\n", text), false;
}
static DWORD with_a_list(const char *source, ...)
{
    va_list list;
    va_start(list, source);
    const DWORD length = FormatMessageA(STRING, source, 0, 0, text, sizeof text, &list);
    va_end(list);
    return length;
}

int main(void)
{
    const DWORD_PTR words[] = {(DWORD_PTR)"one", (DWORD_PTR)"two", 42, (DWORD_PTR)-5, 6, 3, (DWORD_PTR)"letters"};
    CHECK(gives(STRING, "%2 and %1", words, "two and one"));
    CHECK(gives(STRING, "%3!d! %4!d! %3!04X! %3!-5u!|", words, "42 -5 002A 42   |"));
    CHECK(gives(STRING, "[%5!*.*s!]", words, "[   let]"));
    CHECK(gives(STRING, "%% %n%t%.%!%rx%0 not this", words, "% \r\n\t.!\rx"));
    CHECK(gives(STRING | PLAIN, "%1 stays%n", NULL, "%1 stays\r\n"));
    CHECK(gives(STRING, "a line\nand another\n", NULL, "a line\r\nand another\r\n"));
    CHECK(gives(STRING | FORMAT_MESSAGE_MAX_WIDTH_MASK, "a line\r\nand another%n", NULL, "a line and another\r\n"));
    CHECK(gives(STRING | 10, "words that go on", NULL, "words that\r\ngo on"));
    CHECK(with_a_list("%1!d!, %2!s!, %3!ld!", 7, "eight", 9L) == 11 && !strcmp(text, "7, eight, 9"));
    CHECK(!FormatMessageA(STRING, "%1", 0, 0, text, sizeof text, NULL) && GetLastError() == ERROR_INVALID_PARAMETER);
    CHECK(!FormatMessageA(0, NULL, 5, 0, text, sizeof text, NULL) && GetLastError() == ERROR_INVALID_PARAMETER);
    CHECK(!FormatMessageA(STRING, "too long", 0, 0, text, 8, NULL) && GetLastError() == ERROR_INSUFFICIENT_BUFFER);
    CHECK(FormatMessageA(SYSTEM | PLAIN, NULL, 193, 0, text, sizeof text, NULL) && !strncmp(text, "%1 is not", 9));
    CHECK(!FormatMessageA(SYSTEM, NULL, 0x20001234, 0, text, sizeof text, NULL) && GetLastError() == ERROR_MR_MID_NOT_FOUND);
    WCHAR *made = NULL;
    const WCHAR form[] = {'%', '1', ' ', '%', '2', '!', 'S', '!', 0}, wide[] = {0x3a9, 0};
    const DWORD_PTR mixed[] = {(DWORD_PTR)wide, (DWORD_PTR)"narrow"};
    CHECK(FormatMessageW(STRING | ARRAY | FORMAT_MESSAGE_ALLOCATE_BUFFER, form, 0, 0, (LPWSTR)&made, 0, (va_list *)(void *)(uintptr_t)mixed) == 8 && made && made[0] == 0x3a9 && made[2] == 'n');
    LocalFree(made);
    if (failures) return 1;
    puts("Messages passed.");
    return 0;
}
