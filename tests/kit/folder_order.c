/* FindFirstFile and FindNextFile give names in the order that NTFS keeps them: by capital letters, "." and ".." first. */
#include <windows.h>

#include <stdio.h>
#include <string.h>

int main(void)
{
    static const char *const made[] = {"b.txt", "_c.txt", "10.txt", "B2.txt", "a_b.txt", "2.txt", "A.txt", "other.dat", "ab.txt", "1_first.txt"};
    static const char *const sorted[] = {"10.txt", "1_first.txt", "2.txt", "A.txt", "ab.txt", "a_b.txt", "b.txt", "B2.txt", "_c.txt"};
    char folder[MAX_PATH], path[MAX_PATH * 2];
    GetTempPathA(sizeof folder - 16, folder);
    strcat(folder, "folder_order");
    CreateDirectoryA(folder, NULL);
    for (int i = 0; i < (int)(sizeof made / sizeof *made); ++i) {
        snprintf(path, sizeof path, "%s\\%s", folder, made[i]);
        CloseHandle(CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL));
    }
    int failures = 0, count = 0;
    WIN32_FIND_DATAA found;
    snprintf(path, sizeof path, "%s\\*.txt", folder);
    HANDLE find = FindFirstFileA(path, &found);
    if (find == INVALID_HANDLE_VALUE) return fprintf(stderr, "nothing found\n"), 1;
    do {
        if (count >= (int)(sizeof sorted / sizeof *sorted) || strcmp(found.cFileName, sorted[count])) fprintf(stderr, "%d is %s\n", count, found.cFileName), ++failures;
        ++count;
    } while (FindNextFileA(find, &found));
    if (GetLastError() != ERROR_NO_MORE_FILES || count != (int)(sizeof sorted / sizeof *sorted)) fprintf(stderr, "%d names\n", count), ++failures;
    FindClose(find);
    snprintf(path, sizeof path, "%s\\*", folder);
    find = FindFirstFileA(path, &found);
    if (strcmp(found.cFileName, ".") || !FindNextFileA(find, &found) || strcmp(found.cFileName, "..")) fprintf(stderr, "the folder itself does not come first\n"), ++failures;
    FindClose(find);
    for (int i = 0; i < (int)(sizeof made / sizeof *made); ++i) {
        snprintf(path, sizeof path, "%s\\%s", folder, made[i]);
        DeleteFileA(path);
    }
    RemoveDirectoryA(folder);
    return failures != 0;
}
