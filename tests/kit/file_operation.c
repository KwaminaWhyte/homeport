/* SHFileOperation in a folder of its own: what it copies, moves and deletes, and what it leaves alone. */
#include <windows.h>
#include <shellapi.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../../kit/src/window/kit.h"

const char kit_program_name[] = "file_operation_test";
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static void write_file(const char *name, const char *text)
{
    FILE *file = fopen(name, "w");
    CHECK(file != NULL);
    if (file) fputs(text, file), fclose(file);
}
static bool holds(const char *name, const char *text)
{
    char found[64] = "";
    FILE *file = fopen(name, "r");
    if (!file) return false;
    if (!fgets(found, sizeof found, file)) found[0] = 0;
    fclose(file);
    return !strcmp(found, text);
}
static bool there(const char *name) { struct stat info; return !lstat(name, &info); }

static BOOL aborted;
static int run(UINT kind, const char *from, const char *to, UINT flags)
{
    SHFILEOPSTRUCTA about = {.wFunc = kind, .pFrom = from, .pTo = to, .fFlags = (WORD)flags, .fAnyOperationsAborted = 7};
    const int result = SHFileOperationA(&about);
    return aborted = about.fAnyOperationsAborted, result;
}

int main(void)
{
    enum { QUIET = FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI };
    char folder[64] = "/tmp/homeport-files-XXXXXX", home[80]; /* the rest of it is zeros, as a list of names ends with two */
    if (!mkdtemp(folder) || chdir(folder)) return 2;
    snprintf(home, sizeof home, "%s/home", folder);
    mkdir("home", 0700), mkdir("home/Documents", 0700), write_file("home/Documents/letter", "dear"), setenv("HOME", home, 1);
    mkdir("a", 0700), mkdir("a/deep", 0700), write_file("a/one.txt", "one"), write_file("a/deep/two.txt", "two"), write_file("b.txt", "b");
    mkdir("outside", 0700), write_file("outside/keep", "keep");
    CHECK(!symlink("../outside", "a/link"));

    CHECK(run(FO_COPY, "b.txt\0", "c.txt\0", QUIET) == 0 && holds("c.txt", "b") && holds("b.txt", "b") && !aborted);
    CHECK(run(FO_COPY, "b.txt\0c.txt\0", "new\\way\0", QUIET) == 0 && holds("new/way/b.txt", "b") && holds("new/way/c.txt", "b")); /* several: the folder is made */
    CHECK(run(FO_COPY, "a\0", "into\0", QUIET) != 0 && !there("into/link/keep")); /* a link to a folder is not followed */
    CHECK(run(FO_DELETE, "a\\link\0", NULL, QUIET) == 0 && !there("a/link") && holds("outside/keep", "keep"));
    CHECK(run(FO_COPY, "a\0", "second\0", QUIET) == 0 && holds("second/deep/two.txt", "two"));
    mkdir("within", 0700);
    CHECK(run(FO_COPY, "a\\*.*\0", "within\0", QUIET | FOF_FILESONLY) == 0 && holds("within/one.txt", "one") && !there("within/deep"));
    CHECK(run(FO_COPY, "a\0", "a\\deep\\again\0", QUIET) == 0x7d && !there("a/deep/again")); /* not into itself */
    CHECK(run(FO_MOVE, "a\0", "within\0", QUIET) == 0 && !there("a") && holds("within/a/deep/two.txt", "two"));
    write_file("one.txt", "new one");
    CHECK(run(FO_MOVE, "one.txt\0", "within\0", QUIET | FOF_RENAMEONCOLLISION) == 0 && holds("within/one.txt", "one") && holds("within/one (2).txt", "new one"));
    write_file("one.txt", "newer");
    CHECK(run(FO_MOVE, "one.txt\0", "within\0", QUIET) == 0 && holds("within/one.txt", "newer") && !there("one.txt"));
    CHECK(run(FO_RENAME, "b.txt\0", "d.txt\0", QUIET) == 0 && holds("d.txt", "b") && !there("b.txt"));
    CHECK(run(FO_COPY, "d.txt\0c.txt\0", "x.txt\0y.txt\0", QUIET | FOF_MULTIDESTFILES) == 0 && holds("x.txt", "b") && holds("y.txt", "b"));
    CHECK(run(FO_COPY, "d.txt\0c.txt\0", "x.txt\0", QUIET | FOF_MULTIDESTFILES) == 0x7a);
    CHECK(run(FO_COPY, "none\0", "x\0", QUIET) == ERROR_FILE_NOT_FOUND && run(9, "d.txt\0", "x\0", QUIET) == ERROR_INVALID_PARAMETER);

    /* Nobody agrees: nothing goes. */
    kit_test_option("--answer", "0:Files=No");
    CHECK(run(FO_DELETE, "second\0", NULL, 0) == ERROR_CANCELLED && aborted && holds("second/deep/two.txt", "two"));
    CHECK(run(FO_COPY, "within\\one.txt\0", "d.txt\0", 0) == ERROR_CANCELLED && aborted && holds("d.txt", "b"));
    kit_test_option("--answer", "0:Files=Yes");
    CHECK(!symlink("../outside", "second/link"));
    CHECK(run(FO_DELETE, "second\0", NULL, 0) == 0 && !aborted && !there("second") && holds("outside/keep", "keep"));

    /* What was to be undone can be found again. */
    CHECK(run(FO_DELETE, "x.txt\0", NULL, QUIET | FOF_ALLOWUNDO) == 0 && !there("x.txt") && holds("home/.Trash/x.txt", "b"));
    write_file("x.txt", "another");
    CHECK(run(FO_DELETE, "x.txt\0", NULL, QUIET | FOF_ALLOWUNDO) == 0 && holds("home/.Trash/x.txt", "b") && holds("home/.Trash/x (2).txt", "another"));

    /* The player's own folders and the disk stay, whatever the program asks for. */
    CHECK(run(FO_DELETE, "home\0", NULL, QUIET) == 0x74 && run(FO_DELETE, "home\\Documents\0", NULL, QUIET) == 0x74 && run(FO_MOVE, "home\0", "gone\0", QUIET) == 0x74);
    CHECK(run(FO_DELETE, folder, NULL, QUIET) == 0x74 && holds("home/Documents/letter", "dear"));
    CHECK(run(FO_DELETE, "home\\Documents\\letter\0", NULL, QUIET) == 0 && !there("home/Documents/letter"));

    char command[96];
    snprintf(command, sizeof command, "/bin/rm -rf %s", folder);
    if (chdir("/") || system(command)) ++failures;
    if (failures) return 1;
    puts("Copying, moving and deleting files passed.");
    return 0;
}
