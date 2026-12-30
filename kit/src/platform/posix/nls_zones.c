/* Times in a time zone that the program describes, with the dates when its clocks change. */
#include "internal.h"

#define MINUTE 600000000ll /* in the 100 nanoseconds of a file time */
#define DAY (1440 * MINUTE)

static bool ticks_of(const SYSTEMTIME *time, LONGLONG *ticks)
{
    FILETIME file;
    if (!SystemTimeToFileTime(time, &file)) return false;
    *ticks = (LONGLONG)((ULONGLONG)file.dwHighDateTime << 32 | file.dwLowDateTime);
    return true;
}
static bool time_of(LONGLONG ticks, SYSTEMTIME *time)
{
    const FILETIME file = {(DWORD)ticks, (DWORD)((ULONGLONG)ticks >> 32)};
    return FileTimeToSystemTime(&file, time);
}

/* When the clocks change in that year, by the clock before the change. Without a year in it, a date is a weekday of the month: the
 * first to the fourth, or 5 for the last. */
static bool change_of(const SYSTEMTIME *rule, WORD year, LONGLONG *ticks)
{
    if (rule->wYear) return rule->wYear == year && ticks_of(rule, ticks);
    SYSTEMTIME day = *rule, first;
    day.wYear = year, day.wDay = 1;
    if (rule->wDay < 1 || rule->wDay > 5 || rule->wDayOfWeek > 6 || !ticks_of(&day, ticks) || !time_of(*ticks, &first)) return false;
    *ticks += ((rule->wDayOfWeek + 7 - first.wDayOfWeek) % 7 + 7 * (rule->wDay - 1)) * DAY;
    if (rule->wDay == 5 && time_of(*ticks, &first) && first.wMonth != rule->wMonth) *ticks -= 7 * DAY;
    return true;
}

static bool in_summer(const TIME_ZONE_INFORMATION *zone, LONGLONG utc)
{
    SYSTEMTIME local;
    LONGLONG begin, end;
    if (!zone->StandardDate.wMonth || !zone->DaylightDate.wMonth || !time_of(utc - (zone->Bias + zone->StandardBias) * MINUTE, &local)) return false;
    if (!change_of(&zone->DaylightDate, local.wYear, &begin) || !change_of(&zone->StandardDate, local.wYear, &end)) return false;
    begin += (zone->Bias + zone->StandardBias) * MINUTE, end += (zone->Bias + zone->DaylightBias) * MINUTE;
    return begin < end ? utc >= begin && utc < end : utc >= begin || utc < end; /* in the south the summer goes over the new year */
}

BOOL WINAPI SystemTimeToTzSpecificLocalTime(const TIME_ZONE_INFORMATION *zone, const SYSTEMTIME *from, LPSYSTEMTIME to)
{
    LONGLONG utc;
    if (!from || !to) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    if (!ticks_of(from, &utc)) return FALSE;
    if (!zone) {
        const FILETIME time = {(DWORD)utc, (DWORD)((ULONGLONG)utc >> 32)};
        FILETIME local;
        return FileTimeToLocalFileTime(&time, &local) && FileTimeToSystemTime(&local, to);
    }
    return time_of(utc - (zone->Bias + (in_summer(zone, utc) ? zone->DaylightBias : zone->StandardBias)) * MINUTE, to);
}
