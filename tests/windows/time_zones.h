// SystemTimeToTzSpecificLocalTime, the same checks for a 32-bit and a 64-bit program.
#pragma once
namespace zones {
struct Time { u16 year, month, weekday, day, hour, minute, second, thousandth; };
struct Zone { int bias; wchar_t name[32]; Time winter; int winter_bias; wchar_t summer_name[32]; Time summer; int summer_bias; };
static_assert(sizeof(Zone) == 172, "as on Windows");
API int __stdcall SystemTimeToTzSpecificLocalTime(const Zone *, const Time *, Time *);

static bool gives(const Zone &zone, Time from, u32 day, u32 hour)
{
    Time to = {};
    return SystemTimeToTzSpecificLocalTime(&zone, &from, &to) && to.year == from.year && to.day == day && to.hour == hour && to.minute == from.minute && to.second == from.second;
}
static void check_zones()
{
    Zone zone = {-60};
    Time to = {};
    const Time late = {2003, 2, 0, 28, 23, 30, 5, 0};
    say("an hour later", SystemTimeToTzSpecificLocalTime(&zone, &late, &to) && to.month == 3 && to.day == 1 && to.weekday == 6 && to.hour == 0 && to.minute == 30);
    // Berlin: from the last Sunday of March at 2 to the last Sunday of October at 3, both at 1 in Greenwich.
    zone.winter = {0, 10, 0, 5, 3}, zone.summer = {0, 3, 0, 5, 2}, zone.summer_bias = -60;
    say("summer time begins", gives(zone, {2003, 3, 0, 30, 0, 59, 59}, 30, 1) && gives(zone, {2003, 3, 0, 30, 1, 0, 0}, 30, 3));
    say("and ends", gives(zone, {2003, 10, 0, 26, 0, 59, 59}, 26, 2) && gives(zone, {2003, 10, 0, 26, 1, 0, 0}, 26, 2) && gives(zone, {2003, 10, 0, 26, 2, 0, 0}, 26, 3));
    // Sydney in 2009: from the first Sunday of October at 2 to the first Sunday of April at 3, both at 16 on the day before.
    zone = {-600}, zone.winter = {0, 4, 0, 1, 3}, zone.summer = {0, 10, 0, 1, 2}, zone.summer_bias = -60;
    say("a summer over the new year", gives(zone, {2009, 1, 0, 10, 5}, 10, 16) && gives(zone, {2009, 7, 0, 10, 5}, 10, 15) && gives(zone, {2009, 4, 0, 4, 15, 59}, 5, 2) && gives(zone, {2009, 4, 0, 4, 16}, 5, 2)
        && gives(zone, {2009, 10, 0, 3, 15, 59}, 4, 1) && gives(zone, {2009, 10, 0, 3, 16}, 4, 3));
    const Time month = {2003, 13, 0, 1}, day = {2003, 2, 0, 29}, leap = {2004, 2, 0, 29};
    say("days that do not exist", !SystemTimeToTzSpecificLocalTime(&zone, &month, &to) && !SystemTimeToTzSpecificLocalTime(&zone, &day, &to) && SystemTimeToTzSpecificLocalTime(&zone, &leap, &to));
}
}
