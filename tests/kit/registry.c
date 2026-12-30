/* The registry: names without regard to case, sizes, missing values, keys inside keys, and several programs of a game at once. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

const char kit_program_name[] = "registry_test";

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "line %d: %s\n", __LINE__, #condition); return 1; } } while (0)

/* Each program writes values of its own while the others do. None may be lost. */
static int several_programs(void)
{
    enum { PROGRAMS = 4, VALUES = 25 };
    HKEY key;
    DWORD number, size;
    char name[32];
    CHECK(RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\Several", 0, NULL, 0, KEY_ALL_ACCESS, NULL, &key, NULL) == ERROR_SUCCESS);
    for (int i = 0; i < PROGRAMS; ++i) {
        pid_t child = fork();
        CHECK(child >= 0);
        if (child) continue;
        for (DWORD at = 0; at < VALUES; ++at) {
            snprintf(name, sizeof name, "%d of %u", i, at);
            if (RegSetValueExA(key, name, 0, REG_DWORD, (const BYTE *)&at, sizeof at) != ERROR_SUCCESS) _exit(1);
        }
        _exit(0);
    }
    for (int i = 0, status; i < PROGRAMS; ++i) CHECK(wait(&status) > 0 && WIFEXITED(status) && !WEXITSTATUS(status));
    for (int i = 0; i < PROGRAMS; ++i) for (DWORD at = 0; at < VALUES; ++at) {
        snprintf(name, sizeof name, "%d of %u", i, at);
        size = sizeof number;
        CHECK(RegQueryValueExA(key, name, NULL, NULL, (BYTE *)&number, &size) == ERROR_SUCCESS && number == at);
        CHECK(RegDeleteValueA(key, name) == ERROR_SUCCESS);
    }
    CHECK(RegCloseKey(key) == ERROR_SUCCESS && RegDeleteKeyA(HKEY_CURRENT_USER, "Software\\Several") == ERROR_SUCCESS);
    return 0;
}

int main(void)
{
    HKEY key, same;
    DWORD made, type, size;
    char text[32];
    /* Windows always has these two: MFC opens the first to save a program's settings. */
    CHECK(RegOpenKeyExA(HKEY_CURRENT_USER, "software", 0, KEY_READ | KEY_WRITE, &key) == ERROR_SUCCESS);
    CHECK(RegCreateKeyExA(key, "Maker", 0, NULL, 0, KEY_ALL_ACCESS, NULL, &same, &made) == ERROR_SUCCESS && made);
    CHECK(RegCloseKey(same) == ERROR_SUCCESS && RegDeleteKeyA(key, "Maker") == ERROR_SUCCESS && RegCloseKey(key) == ERROR_SUCCESS);
    CHECK(RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software", 0, KEY_READ, &key) == ERROR_SUCCESS && RegCloseKey(key) == ERROR_SUCCESS);
    CHECK(RegCreateKeyExA(HKEY_LOCAL_MACHINE, "Software\\Company\\Game", 0, NULL, 0, KEY_ALL_ACCESS, NULL, &key, &made) == ERROR_SUCCESS);
    CHECK(RegSetValueExA(key, "Name", 0, REG_SZ, (const BYTE *)"a b%\\", 5) == ERROR_SUCCESS); /* without its ending zero */
    CHECK(RegSetValueExA(key, "Bytes", 0, REG_BINARY, (const BYTE *)"\0\n\xff", 3) == ERROR_SUCCESS);
    CHECK(RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\company\\game\\", 0, KEY_READ, &same) == ERROR_SUCCESS);

    memset(text, 'x', sizeof text);
    size = sizeof text;
    CHECK(RegQueryValueExA(same, "NAME", NULL, &type, (BYTE *)text, &size) == ERROR_SUCCESS);
    CHECK(type == REG_SZ && size == 5 && !strcmp(text, "a b%\\"));
    size = 0;
    CHECK(RegQueryValueExA(same, "bytes", NULL, NULL, NULL, &size) == ERROR_SUCCESS && size == 3);
    size = 2;
    CHECK(RegQueryValueExA(same, "bytes", NULL, NULL, (BYTE *)text, &size) == ERROR_MORE_DATA && size == 3);
    CHECK(RegQueryValueExA(same, "bytes", NULL, NULL, (BYTE *)text, &size) == ERROR_SUCCESS && !memcmp(text, "\0\n\xff", 3));
    CHECK(RegQueryValueExA(same, "missing", NULL, NULL, NULL, &size) == ERROR_FILE_NOT_FOUND);
    CHECK(RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Company", 0, KEY_READ, &same) == ERROR_FILE_NOT_FOUND);

    CHECK(RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software", 0, KEY_READ, &same) == ERROR_SUCCESS);
    size = sizeof text;
    CHECK(RegEnumKeyExA(same, 0, text, &size, NULL, NULL, NULL, NULL) == ERROR_SUCCESS && !strcmp(text, "Company") && size == 7);
    size = sizeof text;
    CHECK(RegEnumKeyExA(same, 1, text, &size, NULL, NULL, NULL, NULL) == ERROR_NO_MORE_ITEMS);
    CHECK(RegDeleteKeyA(same, "Company") == ERROR_ACCESS_DENIED);
    CHECK(RegDeleteValueA(key, "name") == ERROR_SUCCESS && RegDeleteValueA(key, "name") == ERROR_FILE_NOT_FOUND);
    CHECK(RegCloseKey(key) == ERROR_SUCCESS && RegCloseKey(key) == ERROR_INVALID_HANDLE);

    char path[1024];
    snprintf(path, sizeof path, "%s/Library/Application Support/registry_test/registry.txt", getenv("HOME"));
    CHECK(GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES);
    return several_programs();
}
