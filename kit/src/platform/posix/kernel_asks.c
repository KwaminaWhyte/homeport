/* What larger games ask about the PC when they start: how much room its disk has, how fast its processors are, WIN.INI in wide letters, and
 * small things beside it: a key of the registry with all that is in it, and the time of MS-DOS as OLE counts it. */
#include "internal.h"

#include <sys/mount.h>
#include <unistd.h>

/* Every folder is on the Mac's disk. NULL is the current one. */
BOOL WINAPI GetDiskFreeSpaceExA(LPCSTR folder, PULARGE_INTEGER mine, PULARGE_INTEGER total, PULARGE_INTEGER unused)
{
    (void)folder;
    struct statfs disk;
    if (statfs(".", &disk) && statfs("/", &disk)) return SetLastError(ERROR_PATH_NOT_FOUND), FALSE;
    if (mine) mine->QuadPart = (ULONGLONG)disk.f_bavail * disk.f_bsize;
    if (total) total->QuadPart = (ULONGLONG)disk.f_blocks * disk.f_bsize;
    if (unused) unused->QuadPart = (ULONGLONG)disk.f_bfree * disk.f_bsize;
    return TRUE;
}
BOOL WINAPI GetDiskFreeSpaceExW(LPCWSTR folder, PULARGE_INTEGER mine, PULARGE_INTEGER total, PULARGE_INTEGER unused)
{
    (void)folder;
    return GetDiskFreeSpaceExA(NULL, mine, total, unused);
}
BOOL WINAPI GetDiskFreeSpaceW(LPCWSTR root, LPDWORD sectors, LPDWORD bytes, LPDWORD unused, LPDWORD total)
{
    (void)root;
    return GetDiskFreeSpaceA(NULL, sectors, bytes, unused, total);
}

/* macOS does not tell the speed of an Apple processor. This is what the performance cores of the first ones have. */
enum { MHZ = 3200, PROCESSOR_INFORMATION_LEVEL = 11 };
LONG WINAPI CallNtPowerInformation(int level, PVOID in, ULONG in_size, PVOID out, ULONG out_size)
{
    (void)in, (void)in_size;
    if (level != PROCESSOR_INFORMATION_LEVEL) return (LONG)0xc00000bb; /* STATUS_NOT_SUPPORTED */
    if (!out) return (LONG)0xc000000d;                                 /* STATUS_INVALID_PARAMETER */
    long count = sysconf(_SC_NPROCESSORS_ONLN);
    count = count < 1 ? 1 : count > 32 ? 32 : count; /* a 32-bit program is told of no more */
    struct { ULONG number, most, now, limit, deepest, idle; } *each = out;
    if (out_size < (ULONG)count * sizeof *each) return (LONG)0xc0000023; /* STATUS_BUFFER_TOO_SMALL */
    for (long i = 0; i < count; ++i) each[i].number = (ULONG)i, each[i].most = each[i].now = each[i].limit = MHZ, each[i].deepest = each[i].idle = 0;
    return 0;
}

/* Nobody at Microsoft hears of it: macOS makes the report. */
int WINAPI ReportFault(PVOID exception, DWORD options) { (void)exception, (void)options; return 3; /* frrvErr */ }

static const WCHAR WIN_INI[] = {'w', 'i', 'n', '.', 'i', 'n', 'i', 0};
UINT WINAPI GetProfileIntW(LPCWSTR section, LPCWSTR key, INT fallback) { return GetPrivateProfileIntW(section, key, fallback, WIN_INI); }
DWORD WINAPI GetProfileStringW(LPCWSTR section, LPCWSTR key, LPCWSTR fallback, LPWSTR out, DWORD size) { return GetPrivateProfileStringW(section, key, fallback, out, size, WIN_INI); }
BOOL WINAPI WriteProfileStringW(LPCWSTR section, LPCWSTR key, LPCWSTR value) { return WritePrivateProfileStringW(section, key, value, WIN_INI); }

/* A key with everything in it. */
LONG WINAPI SHDeleteKeyW(HKEY key, LPCWSTR name)
{
    HKEY inner = NULL;
    LONG error = RegOpenKeyExW(key, name, 0, KEY_ALL_ACCESS, &inner);
    if (error) return error;
    WCHAR child[256];
    for (DWORD size = 256; !error && !RegEnumKeyExW(inner, 0, child, &size, NULL, NULL, NULL, NULL); size = 256) error = SHDeleteKeyW(inner, child);
    RegCloseKey(inner);
    if (error) return error;
    error = RegDeleteKeyW(key, name);
    return error == ERROR_FILE_NOT_FOUND ? ERROR_SUCCESS : error; /* the kit forgets a key that only held others with the last of them */
}
LONG WINAPI SHDeleteKeyA(HKEY key, LPCSTR name)
{
    WCHAR wide[256] = {0}; /* no key has a longer name */
    if (!name || !MultiByteToWideChar(CP_ACP, 0, name, -1, wide, 256)) return ERROR_FILE_NOT_FOUND;
    return SHDeleteKeyW(key, wide);
}

/* The time of MS-DOS as OLE counts it: days since 30 December 1899, where 1 January 1980 is the 29221st. */
enum { DAYS_1980 = 29221 };
int WINAPI DosDateTimeToVariantTime(USHORT date, USHORT clock, double *out)
{
    static const int before[] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
    const int year = date >> 9, month = date >> 5 & 15, day = date & 31, hour = clock >> 11, minute = clock >> 5 & 63, second = (clock & 31) * 2;
    if (!out || month < 1 || month > 12 || day < 1 || hour > 23 || minute > 59 || second > 59) return FALSE;
    const int leap = !(year & 3) && year != 120; /* 2100 is none */
    const int days = year * 365 + (year + 3) / 4 - (year > 120) + before[month - 1] + (month > 2 && leap) + day - 1;
    return *out = DAYS_1980 + days + (hour * 3600 + minute * 60 + second) / 86400.0, TRUE;
}
int WINAPI VariantTimeToDosDateTime(double time, USHORT *date, USHORT *clock)
{
    if (!date || !clock || !(time >= DAYS_1980) || time >= DAYS_1980 + 46751) return FALSE; /* to the end of 2107 */
    const long long seconds = (long long)((time - DAYS_1980) * 86400 + 0.5);
    const USHORT of_day = (USHORT)(seconds % 86400 / 3600 << 11 | seconds % 3600 / 60 << 5 | seconds % 60 / 2);
    FILETIME file;
    SYSTEMTIME first = {.wYear = 1980, .wMonth = 1, .wDay = 1}, t;
    if (!SystemTimeToFileTime(&first, &file)) return FALSE;
    const ULONGLONG at = ((ULONGLONG)file.dwHighDateTime << 32 | file.dwLowDateTime) + (ULONGLONG)seconds * 10000000;
    file = (FILETIME){.dwLowDateTime = (DWORD)at, .dwHighDateTime = (DWORD)(at >> 32)};
    if (!FileTimeToSystemTime(&file, &t)) return FALSE;
    return *date = (USHORT)((t.wYear - 1980) << 9 | t.wMonth << 5 | t.wDay), *clock = of_day, TRUE;
}
