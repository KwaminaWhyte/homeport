/* Windows paths ignore case, and drop trailing spaces and dots from each part. */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

int main(void)
{
    char folder[MAX_PATH], file[MAX_PATH], odd[MAX_PATH];
    CHECK(GetTempPathA(sizeof folder, folder));
    snprintf(file, sizeof file, "%skit_path_names.txt", folder);
    DeleteFileA(file);
    HANDLE handle = CreateFileA(file, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    CHECK(handle != INVALID_HANDLE_VALUE);
    DWORD written = 0;
    CHECK(WriteFile(handle, "ok", 2, &written, NULL) && written == 2);
    CloseHandle(handle);
    snprintf(odd, sizeof odd, "%sKIT_PATH_NAMES.TXT . ", folder);
    handle = CreateFileA(odd, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    CHECK(handle != INVALID_HANDLE_VALUE);
    char text[4] = "";
    DWORD got = 0;
    CHECK(handle != INVALID_HANDLE_VALUE && ReadFile(handle, text, 2, &got, NULL) && got == 2 && !memcmp(text, "ok", 2));
    if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle);
    CHECK(GetFileAttributesA(odd) != INVALID_FILE_ATTRIBUTES);
    DeleteFileA(file);
    if (failures) return 1;
    puts("Path names passed.");
    return 0;
}
