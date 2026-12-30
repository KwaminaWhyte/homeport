/* GetDateFormat and GetTimeFormat: format pictures as Microsoft documents them. The names of days and months are the Mac's own
 * for the language. */
#include "internal.h"

#include <langinfo.h>
#include <stdio.h>
#include <string.h>
#include <xlocale.h>

int kit_text_result(const char *text, LPSTR out, int size); /* nls.c */
LANGID kit_locale_name(LCID locale, char *out, size_t size);

typedef struct Picture {
    char text[512];
    size_t used;
    const SYSTEMTIME *time;
    unsigned day_of_week;
    locale_t names;
    DWORD flags;
} Picture;

static void add(Picture *p, const char *text)
{
    size_t length = strlen(text);
    if (length >= sizeof p->text - p->used) length = sizeof p->text - p->used - 1;
    memcpy(p->text + p->used, text, length);
    p->text[p->used += length] = 0;
}
static void add_number(Picture *p, unsigned value, int digits)
{
    char text[16];
    snprintf(text, sizeof text, "%0*u", digits, value);
    add(p, text);
}
/* A name from the Mac, which is UTF-8, in the program's code page. */
static void add_name(Picture *p, nl_item item)
{
    WCHAR wide[64];
    char text[64];
    const char *name = nl_langinfo_l(item, p->names);
    if (MultiByteToWideChar(CP_UTF8, 0, name, -1, wide, 64) && WideCharToMultiByte(CP_ACP, 0, wide, -1, text, sizeof text, NULL, NULL)) add(p, text);
}

/* Text between single quotes stays as it is, and two of them in it are one. Gives the place after it. */
static const char *quoted(Picture *p, const char *at)
{
    for (++at; *at; ++at) {
        if (*at == '\'' && *++at != '\'') return at;
        const char one[2] = {*at, 0};
        add(p, one);
    }
    return at;
}

static void add_date_part(Picture *p, char kind, int count)
{
    static const nl_item days[] = {DAY_1, DAY_2, DAY_3, DAY_4, DAY_5, DAY_6, DAY_7};
    static const nl_item short_days[] = {ABDAY_1, ABDAY_2, ABDAY_3, ABDAY_4, ABDAY_5, ABDAY_6, ABDAY_7};
    static const nl_item months[] = {MON_1, MON_2, MON_3, MON_4, MON_5, MON_6, MON_7, MON_8, MON_9, MON_10, MON_11, MON_12};
    static const nl_item short_months[] = {ABMON_1, ABMON_2, ABMON_3, ABMON_4, ABMON_5, ABMON_6, ABMON_7, ABMON_8, ABMON_9, ABMON_10, ABMON_11, ABMON_12};
    const SYSTEMTIME *t = p->time;
    if (kind == 'd') count < 3 ? add_number(p, t->wDay, count) : add_name(p, count == 3 ? short_days[p->day_of_week] : days[p->day_of_week]);
    else if (kind == 'M') count < 3 ? add_number(p, t->wMonth, count) : add_name(p, count == 3 ? short_months[t->wMonth - 1] : months[t->wMonth - 1]);
    else if (kind == 'y') count < 3 ? add_number(p, t->wYear % 100, 2) : add_number(p, t->wYear, 4); /* "y" counts as "yy" */
    /* 'g', the era: the calendar here has none, and it is left out */
}

/* Which letters end up in the text; what separates a part that is left out goes too. */
static void add_date(Picture *p, const char *format)
{
    while (*format) {
        const char kind = *format;
        if (kind == '\'') { format = quoted(p, format); continue; }
        int count = 0;
        if (strchr("dMyg", kind)) {
            while (format[count] == kind) ++count;
            add_date_part(p, kind, count);
            format += count;
            continue;
        }
        const char one[2] = {kind, 0};
        add(p, one);
        ++format;
    }
}
static void add_time(Picture *p, const char *format)
{
    const SYSTEMTIME *t = p->time;
    size_t kept = 0;      /* the text up to the last part that was shown */
    bool dropped = false; /* the part before this was left out, so what separates it from the next one is too */
    while (*format) {
        const char kind = *format;
        if (!strchr("hHmst", kind)) {
            const size_t before = p->used;
            if (kind == '\'') format = quoted(p, format);
            else {
                const char one[2] = {kind, 0};
                add(p, one);
                ++format;
            }
            if (dropped) p->text[p->used = before] = 0;
            continue;
        }
        int count = 0;
        while (format[count] == kind) ++count;
        format += count;
        if (count > 2) count = 2;
        const bool marker = kind == 't';
        if ((marker && p->flags & TIME_NOTIMEMARKER) || (kind == 's' && p->flags & (TIME_NOSECONDS | TIME_NOMINUTESORSECONDS)) ||
            (kind == 'm' && p->flags & TIME_NOMINUTESORSECONDS)) {
            /* Goes back over what came between: "h:mm:ss tt" becomes "h:mm tt". */
            if (!dropped) p->text[p->used = kept] = 0;
            dropped = marker;
            continue;
        }
        if (dropped) dropped = false;
        const bool twelve = kind == 'h' && !(p->flags & TIME_FORCE24HOURFORMAT);
        if (kind == 'h' || kind == 'H') add_number(p, twelve ? (t->wHour % 12 ? t->wHour % 12 : 12) : t->wHour, count);
        else if (kind == 'm') add_number(p, t->wMinute, count);
        else if (kind == 's') add_number(p, t->wSecond, count);
        else add(p, count == 1 ? (t->wHour < 12 ? "A" : "P") : t->wHour < 12 ? "AM" : "PM");
        kept = p->used;
    }
}

static int refuse(DWORD error)
{
    SetLastError(error);
    return 0;
}
static LANGID start(Picture *p, LCID locale, DWORD flags, const SYSTEMTIME *time)
{
    char name[32];
    const LANGID id = kit_locale_name(locale, name, sizeof name - 6);
    strcat(name, ".UTF-8");
    p->names = newlocale(LC_TIME_MASK, name, NULL); /* NULL when the Mac does not know it: English */
    p->flags = flags;
    p->time = time;
    return id;
}
static int finish(Picture *p, LPSTR out, int size)
{
    if (p->names) freelocale(p->names);
    return kit_text_result(p->text, out, size);
}

int WINAPI GetDateFormatA(LCID locale, DWORD flags, const SYSTEMTIME *date, LPCSTR format, LPSTR out, int size)
{
    enum { KINDS = DATE_SHORTDATE | DATE_LONGDATE | DATE_YEARMONTH | DATE_MONTHDAY };
    const DWORD kind = flags & KINDS;
    if (kind & (kind - 1) || (format && kind)) return refuse(ERROR_INVALID_FLAGS);
    SYSTEMTIME now;
    if (!date) {
        GetLocalTime(&now);
        date = &now;
    }
    static const BYTE lengths[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const unsigned y = date->wYear, m = date->wMonth, d = date->wDay;
    const bool leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
    if (y < 1601 || y > 30827 || !m || m > 12 || !d || d > lengths[m - 1] + (unsigned)(m == 2 && leap)) return refuse(ERROR_INVALID_PARAMETER);
    Picture p = {0};
    const LANGID id = start(&p, locale, flags, date);
    /* The program's own day of the week may be wrong: Zeller's rule, with January and February in the year before. */
    const unsigned year = m < 3 ? y - 1 : y, month = m < 3 ? m + 12 : m;
    p.day_of_week = (d + 13 * (month + 1) / 5 + year + year / 4 - year / 100 + year / 400 + 6) % 7;
    const bool american = id == 0x0409, points = PRIMARYLANGID(id) == LANG_GERMAN || PRIMARYLANGID(id) == LANG_FINNISH;
    if (!format && kind == DATE_LONGDATE) format = american ? "dddd, MMMM d, yyyy" : PRIMARYLANGID(id) == LANG_GERMAN ? "dddd, d. MMMM yyyy" : "dddd d MMMM yyyy";
    else if (!format && kind == DATE_YEARMONTH) format = "MMMM yyyy";
    else if (!format && kind == DATE_MONTHDAY) format = american ? "MMMM d" : "d MMMM";
    else if (!format) format = american ? "M/d/yyyy" : points ? "dd.MM.yyyy" : "dd/MM/yyyy";
    add_date(&p, format);
    return finish(&p, out, size);
}

int WINAPI GetTimeFormatA(LCID locale, DWORD flags, const SYSTEMTIME *time, LPCSTR format, LPSTR out, int size)
{
    SYSTEMTIME now;
    if (!time) {
        GetLocalTime(&now);
        time = &now;
    }
    if (time->wHour > 23 || time->wMinute > 59 || time->wSecond > 59 || time->wMilliseconds > 999) return refuse(ERROR_INVALID_PARAMETER);
    Picture p = {0};
    const LANGID id = start(&p, locale, flags, time);
    if (!format) format = id != 0x0409 ? "HH:mm:ss" : flags & TIME_FORCE24HOURFORMAT ? "HH:mm:ss" : "h:mm:ss tt";
    add_time(&p, format);
    return finish(&p, out, size);
}

/* The wide forms, through the code page. */
typedef int(WINAPI *Narrow)(LCID, DWORD, const SYSTEMTIME *, LPCSTR, LPSTR, int);
static int wide(Narrow call, LCID locale, DWORD flags, const SYSTEMTIME *time, LPCWSTR format, LPWSTR out, int size)
{
    char picture[512], text[512];
    if (format && !WideCharToMultiByte(CP_ACP, 0, format, -1, picture, sizeof picture, NULL, NULL)) return 0;
    const int length = call(locale, flags, time, format ? picture : NULL, text, sizeof text);
    if (!length || !size) return length;
    if (!out || length > size) return refuse(ERROR_INSUFFICIENT_BUFFER);
    return MultiByteToWideChar(CP_ACP, 0, text, -1, out, size);
}
int WINAPI GetDateFormatW(LCID locale, DWORD flags, const SYSTEMTIME *date, LPCWSTR format, LPWSTR out, int size)
{
    return wide(GetDateFormatA, locale, flags, date, format, out, size);
}
int WINAPI GetTimeFormatW(LCID locale, DWORD flags, const SYSTEMTIME *time, LPCWSTR format, LPWSTR out, int size)
{
    return wide(GetTimeFormatA, locale, flags, time, format, out, size);
}
