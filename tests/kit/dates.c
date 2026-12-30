/* GetDateFormat and GetTimeFormat follow their format pictures, as Microsoft's pages describe them. */
#include <windows.h>

#include <stdio.h>
#include <string.h>

static int failures;
static void same(const char *what, int length, const char *got, const char *want)
{
    const int ok = length == (int)strlen(want) + 1 && !strcmp(got, want);
    printf("%-7s %s: \"%s\"\n", ok ? "ok" : "FAILED", what, length ? got : "nothing");
    failures += !ok;
}
static void check(const char *what, int ok)
{
    printf("%-7s %s\n", ok ? "ok" : "FAILED", what);
    failures += !ok;
}

int main(void)
{
    enum { US = 0x409, GERMAN = 0x407 };
    const SYSTEMTIME t = {.wYear = 2003, .wMonth = 2, .wDayOfWeek = 1, .wDay = 8, .wHour = 15, .wMinute = 4, .wSecond = 9}; /* a Saturday, not a Monday */
    char text[128];
    static const struct { const char *format, *want; } dates[] = {
        {"ddd',' MMM dd yy", "Sat, Feb 08 03"}, /* the example on the page has the same picture */
        {"dddd d MMMM yyyy", "Saturday 8 February 2003"}, {"yyyy-MM-dd", "2003-02-08"}, {"d/M/yy", "8/2/03"},
        {"'day' d 'o''clock'", "day 8 o'clock"}, {"yyyyMMdd", "20030208"}, {"", ""},
    };
    for (size_t i = 0; i < sizeof dates / sizeof *dates; ++i) same(dates[i].format, GetDateFormatA(US, 0, &t, dates[i].format, text, sizeof text), text, dates[i].want);
    same("the short date", GetDateFormatA(US, 0, &t, NULL, text, sizeof text), text, "2/8/2003");
    same("the long date", GetDateFormatA(US, DATE_LONGDATE, &t, NULL, text, sizeof text), text, "Saturday, February 8, 2003");
    same("the year and month", GetDateFormatA(US, DATE_YEARMONTH, &t, NULL, text, sizeof text), text, "February 2003");
    same("the German short date", GetDateFormatA(GERMAN, 0, &t, NULL, text, sizeof text), text, "08.02.2003");
    same("a German day", GetDateFormatA(GERMAN, 0, &t, "dddd", text, sizeof text), text, "Samstag");

    static const struct { DWORD flags; const char *format, *want; } times[] = {
        {0, "hh':'mm':'ss tt", "03:04:09 PM"}, {0, "h:m:s t", "3:4:9 P"}, {0, "HH:mm", "15:04"}, {0, "H 'h' mm", "15 h 04"}, {0, "mm:ss", "04:09"},
        {TIME_NOSECONDS, "h:mm:ss tt", "3:04 PM"}, {TIME_NOMINUTESORSECONDS, "h:mm:ss tt", "3 PM"}, {TIME_NOTIMEMARKER, "h:mm:ss tt", "3:04:09"},
        {TIME_NOSECONDS | TIME_NOTIMEMARKER, "h:mm:ss tt", "3:04"}, {TIME_FORCE24HOURFORMAT, "hh:mm", "15:04"}, {TIME_NOTIMEMARKER, "tt h:mm", "3:04"},
    };
    for (size_t i = 0; i < sizeof times / sizeof *times; ++i) same(times[i].format, GetTimeFormatA(US, times[i].flags, &t, times[i].format, text, sizeof text), text, times[i].want);
    same("the usual time", GetTimeFormatA(US, 0, &t, NULL, text, sizeof text), text, "3:04:09 PM");
    same("without seconds", GetTimeFormatA(US, TIME_NOSECONDS, &t, NULL, text, sizeof text), text, "3:04 PM");
    same("the German time", GetTimeFormatA(GERMAN, 0, &t, NULL, text, sizeof text), text, "15:04:09");
    SYSTEMTIME other = t;
    other.wHour = 0;
    same("midnight", GetTimeFormatA(US, 0, &other, "h tt", text, sizeof text), text, "12 AM");

    check("the room it needs", GetDateFormatA(US, 0, &t, "yyyy", NULL, 0) == 5);
    SetLastError(0);
    check("too little room", !GetDateFormatA(US, 0, &t, "yyyy", text, 4) && GetLastError() == ERROR_INSUFFICIENT_BUFFER);
    SetLastError(0);
    check("a format and a kind of date", !GetDateFormatA(US, DATE_LONGDATE, &t, "yyyy", text, sizeof text) && GetLastError() == ERROR_INVALID_FLAGS);
    other = t, other.wDay = 29;
    SetLastError(0);
    check("a day that is not there", !GetDateFormatA(US, 0, &other, NULL, text, sizeof text) && GetLastError() == ERROR_INVALID_PARAMETER);
    other = t, other.wHour = 24;
    SetLastError(0);
    check("an hour that is not there", !GetTimeFormatA(US, 0, &other, NULL, text, sizeof text) && GetLastError() == ERROR_INVALID_PARAMETER);

    static const WCHAR picture[] = {'M', 'M', 'M', ' ', 'd', 0}, want[] = {'F', 'e', 'b', ' ', '8', 0};
    WCHAR wide[16];
    check("wide text", GetDateFormatW(US, 0, &t, picture, wide, 16) == 6 && !memcmp(wide, want, sizeof want));
    check("the room wide text needs", GetTimeFormatW(US, 0, &t, NULL, NULL, 0) == 11);
    printf("%d failed\n", failures);
    return failures != 0;
}
