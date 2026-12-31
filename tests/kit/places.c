/* What a program keeps outside its own folder is written down for Homeport, and what is the player's or another program's is not. */
#include <windows.h>
#include <errno.h>
#include <shlobj.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../kit/src/platform/posix/places.h"

const char kit_program_name[] = "places_test";
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n%s", __LINE__, #x, said()); return 1; } } while (0)

static char text[65536], at[1024];
static const char *said(void)
{
    char path[1024];
    snprintf(path, sizeof path, "%s\\Library\\Application Support\\places_test\\kit-places.txt", at);
    FILE *file = fopen(path, "rb");
    text[file ? fread(text, 1, sizeof text - 1, file) : 0] = 0;
    if (file) fclose(file);
    return text;
}
static const char *in(const char *rest)
{
    static char out[4][1024];
    static int turn;
    char *path = out[turn = (turn + 1) % 4];
    snprintf(path, 1024, "%s\\%s", at, rest);
    return path;
}
static bool put(const char *path)
{
    HANDLE file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    return file != INVALID_HANDLE_VALUE && CloseHandle(file);
}
static int lines(void) { int count = 0; for (const char *p = said(); *p; ++p) count += *p == '\n'; return count; }

int main(void)
{
    /* A home of its own, or a run before this one would show. */
    char home[] = "/tmp/homeport-places-XXXXXX", settled[1024], file[1024];
    CHECK(mkdtemp(home) && !setenv("HOME", home, 1));
    snprintf(at, sizeof at, "Z:%s", home);
    for (char *p = at; *p; ++p) if (*p == '/') *p = '\\';
    CHECK(SHCreateDirectoryExA(NULL, in("Library\\Application Support\\places_test\\game"), NULL) == 0);
    CHECK(SHGetFolderPathA(NULL, CSIDL_PERSONAL, NULL, 0, settled) == S_OK);
    CHECK(SetCurrentDirectoryA(in("Library\\Application Support\\places_test\\game")));
    CHECK(put("save.dat") && put(in("Library\\Application Support\\places_test\\other.ini")) && put(in("elsewhere.txt")) && !*said()); /* its own, and no place of games */

    CHECK(CreateDirectoryA(in("Documents\\My Games"), NULL) && !*said()); /* it holds other games' too */
    CHECK(CreateDirectoryA(in("Documents\\My Games\\Example"), NULL) && put(in("Documents\\My Games\\Example\\one.sav")));
    CHECK(!strcmp(said(), "folder\tDocuments/My Games/Example\nfile\tDocuments/My Games/Example/one.sav\n"));
    CHECK(CreateDirectoryA(in("Library\\Application Support\\Company"), NULL) && CreateDirectoryA(in("Library\\Application Support\\Company\\Game"), NULL));
    CHECK(CreateDirectoryA(in("Library\\Application Support\\Company\\Game\\Deep"), NULL) && put(in("Library\\Application Support\\Company\\Game\\Deep\\a.sav")));
    CHECK(strstr(said(), "folder\tLibrary/Application Support/Company\nfolder\tLibrary/Application Support/Company/Game\n") && !strstr(text, "Deep"));

    int before = lines();
    SetLastError(0);
    CHECK(!CreateDirectoryA(in("Library\\Application Support\\Company\\Game"), NULL) && GetLastError() == ERROR_ALREADY_EXISTS && put(in("Documents\\My Games\\Example\\one.sav")));
    CHECK(lines() == before); /* once is enough */
    CHECK(MoveFileA("save.dat", in("Documents\\moved.sav")) && strstr(said(), "file\tDocuments/moved.sav\n"));
    CHECK(CopyFileA(in("Documents\\moved.sav"), in("Documents\\copied.sav"), TRUE) && strstr(said(), "file\tDocuments/copied.sav\n"));

    before = lines();
    snprintf(file, sizeof file, "%s/Documents/chosen.txt", home);
    errno = 5;
    rr95_place_chosen(file);
    CHECK(errno == 5 && put(in("Documents\\chosen.txt")) && lines() == before);
    CHECK(CloseHandle(CreateFileA(in("Documents\\moved.sav"), GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL)) && lines() == before);
    for (int i = 0; i < 600; ++i) {
        snprintf(file, sizeof file, "Documents\\%d.sav", i);
        CHECK(put(in(file)));
    }
    CHECK(lines() == 400);
    return 0;
}
