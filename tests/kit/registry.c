/* The registry: names without regard to case, sizes, missing values, keys inside keys, letters of every
 * language, files of older kits, and several programs of a game at once. */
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

static const char *own_path;

static const char *store(void)
{
    static char path[1024];
    snprintf(path, sizeof path, "%s/Library/Application Support/registry_test/registry.txt", getenv("HOME"));
    return path;
}

/* A file of an older kit has names and texts in the program's code page. It is read as it is, and written anew. */
static int older_file(void)
{
    HKEY key;
    WCHAR text[16];
    char plain[16], line[256];
    DWORD size = sizeof text, type;
    CHECK(RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\Old", 0, NULL, 0, KEY_ALL_ACCESS, NULL, &key, NULL) == ERROR_SUCCESS && !RegCloseKey(key)); /* the folder */
    FILE *file = fopen(store(), "w");
    CHECK(file && fputs("key HKEY_CURRENT_USER\\Software\\Caf%E9\nvalue 1 K%FCche Tee%80%00\nvalue 3 Bytes %E9%00%01\n", file) > 0 && !fclose(file));
    CHECK(RegOpenKeyExW(HKEY_CURRENT_USER, u"software\\CAF\u00c9", 0, KEY_READ, &key) == ERROR_SUCCESS);
    CHECK(RegQueryValueExW(key, u"k\u00dcche", NULL, &type, (BYTE *)text, &size) == ERROR_SUCCESS && type == REG_SZ && size == 10 && !memcmp(text, u"Tee\u20ac", 10));
    size = sizeof plain;
    CHECK(RegQueryValueExA(key, "K\xfc" "che", NULL, NULL, (BYTE *)plain, &size) == ERROR_SUCCESS && size == 5 && !strcmp(plain, "Tee\x80"));
    size = sizeof plain;
    CHECK(RegQueryValueExA(key, "Bytes", NULL, NULL, (BYTE *)plain, &size) == ERROR_SUCCESS && size == 3 && !memcmp(plain, "\xe9\0\1", 3));
    CHECK(RegSetValueExA(key, "New", 0, REG_BINARY, NULL, 0) == ERROR_SUCCESS);
    CHECK((file = fopen(store(), "r")) && fgets(line, sizeof line, file) && !strcmp(line, "letters utf-8\n"));
    CHECK(fgets(line, sizeof line, file) && strstr(line, "Caf%C3%A9") && fgets(line, sizeof line, file) && strstr(line, "K%C3%BCche Tee%E2%82%AC%00") && !fclose(file));
    return RegCloseKey(key);
}

/* What the program's code page lacks is kept, as Windows keeps it: another program (a child here) reads it from the file. */
static int other_letters(void)
{
    static const WCHAR folder[] = u"C:\\\u6e38\u620f\\\u0418\u0433\u0440\u0430", smile[] = {0xd83d, 0xde00, 0}, half[] = {'a', 0xde00, 0xd83d, 'b', 0};
    static const WCHAR list[] = u"\u4e00\0two\0";
    HKEY key, inner;
    WCHAR text[64], name[64];
    char plain[64];
    DWORD size, type, keys, values, longest_key, longest_name, largest;
    CHECK(RegCreateKeyExW(HKEY_CURRENT_USER, u"Software\\\u0418\u0433\u0440\u0430", 0, NULL, 0, KEY_ALL_ACCESS, NULL, &key, NULL) == ERROR_SUCCESS);
    CHECK(RegSetValueExW(key, u"\u65e5\u672c", 0, REG_SZ, (const BYTE *)folder, sizeof folder) == ERROR_SUCCESS);
    CHECK(RegSetValueExW(key, u"Smile", 0, REG_EXPAND_SZ, (const BYTE *)smile, sizeof smile) == ERROR_SUCCESS);
    CHECK(RegSetValueExW(key, u"Half", 0, REG_SZ, (const BYTE *)half, sizeof half) == ERROR_SUCCESS);
    CHECK(RegSetValueExW(key, u"List", 0, REG_MULTI_SZ, (const BYTE *)list, sizeof list) == ERROR_SUCCESS);
    CHECK(RegCreateKeyExW(key, u"\u6e38\u620f", 0, NULL, 0, KEY_ALL_ACCESS, NULL, &inner, NULL) == ERROR_SUCCESS && !RegCloseKey(inner) && !RegCloseKey(key));
    pid_t child = fork();
    if (!child) { /* a copy of this program that has nothing in its memory */
        execl(own_path, own_path, "read", (char *)NULL);
        _exit(9);
    }
    int status;
    CHECK(waitpid(child, &status, 0) == child && WIFEXITED(status) && !WEXITSTATUS(status));
    CHECK(RegOpenKeyExW(HKEY_CURRENT_USER, u"SOFTWARE\\\u0438\u0413\u0420\u0410", 0, KEY_READ, &key) == ERROR_SUCCESS); /* its capitals are small ones too */
    size = sizeof text;
    CHECK(RegQueryValueExW(key, u"\u65e5\u672c", NULL, &type, (BYTE *)text, &size) == ERROR_SUCCESS && size == sizeof folder && !memcmp(text, folder, size));
    size = 0;
    CHECK(RegQueryValueExA(key, "List", NULL, NULL, NULL, &size) == ERROR_SUCCESS && size == 7);
    size = sizeof plain;
    CHECK(RegGetValueA(key, NULL, "Smile", RRF_RT_REG_SZ, &type, plain, &size) == ERROR_SUCCESS && type == REG_SZ && plain[0] == '?');
    size = 64;
    CHECK(RegEnumKeyExW(key, 0, name, &size, NULL, NULL, NULL, NULL) == ERROR_SUCCESS && size == 2 && name[0] == 0x6e38);
    CHECK(RegQueryInfoKeyW(key, NULL, NULL, NULL, &keys, &longest_key, NULL, &values, &longest_name, &largest, NULL, NULL) == ERROR_SUCCESS);
    CHECK(keys == 1 && values == 4 && longest_key == 2 && longest_name == 5 && largest == sizeof folder);
    CHECK(RegQueryInfoKeyA(key, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, &largest, NULL, NULL) == ERROR_SUCCESS && largest == sizeof folder / 2);
    CHECK(!RegDeleteKeyW(key, u"\u6e38\u620f") && !RegCloseKey(key) && !RegDeleteKeyW(HKEY_CURRENT_USER, u"Software\\\u0418\u0433\u0440\u0430"));
    return 0;
}
static int read_other_letters(void)
{
    HKEY key;
    WCHAR text[64];
    DWORD size = sizeof text;
    CHECK(RegOpenKeyExW(HKEY_CURRENT_USER, u"Software\\\u0418\u0433\u0440\u0430", 0, KEY_READ, &key) == ERROR_SUCCESS);
    CHECK(RegQueryValueExW(key, u"\u65e5\u672c", NULL, NULL, (BYTE *)text, &size) == ERROR_SUCCESS && size == 22 && text[3] == 0x6e38 && text[6] == 0x418 && !text[10]);
    size = sizeof text;
    CHECK(RegQueryValueExW(key, u"Smile", NULL, NULL, (BYTE *)text, &size) == ERROR_SUCCESS && size == 6 && text[0] == 0xd83d && text[1] == 0xde00);
    size = sizeof text;
    CHECK(RegQueryValueExW(key, u"Half", NULL, NULL, (BYTE *)text, &size) == ERROR_SUCCESS && size == 10 && text[1] == 0xde00 && text[2] == 0xd83d && text[3] == 'b');
    size = sizeof text;
    CHECK(RegQueryValueExW(key, u"List", NULL, NULL, (BYTE *)text, &size) == ERROR_SUCCESS && size == 14 && text[0] == 0x4e00 && text[2] == 't');
    return 0;
}

int main(int count, char **arguments)
{
    own_path = arguments[0];
    if (count > 1) return read_other_letters();
    if (older_file() || other_letters()) return 1;
    remove(store());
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

    CHECK(GetFileAttributesA(store()) != INVALID_FILE_ATTRIBUTES);
    return several_programs();
}
