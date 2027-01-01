/* The report of pace: the program runs itself with KIT_TRACE, shows pictures at times that are known, and reads what was written as it ended. */
#include "../../kit/src/window/kit.h"
#include "../../kit/src/window/pace.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CHECK(condition) do { if (!(condition)) return fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition), 1; } while (0)

static int show(void)
{
    uint64_t now = 1000000000;
    volatile double work = 0;
    kit_pace_note(now, 0);
    for (int i = 0; i < 100; ++i) now += (i < 90 ? 10 : i < 98 ? 20 : 700) * 1000000ull, kit_pace_note(now, 4000000);
    for (int i = 0; i < 30000000; ++i) work = work + sqrt(i);
    return 0;
}

int main(int count, char **arguments)
{
    if (count > 1) return show();
    const _Atomic uint32_t few[] = {0, 3, 0, 1}, none[4] = {0};
    CHECK(kit_pace_part(few, 4, 0.5) == 1 && kit_pace_part(few, 4, 0.75) == 1 && kit_pace_part(few, 4, 0.99) == 3 && !kit_pace_part(none, 4, 0.5));

    char path[] = "/tmp/pace-report-XXXXXX", command[4096], text[1024] = "";
    const int file = mkstemp(path);
    CHECK(file >= 0);
    snprintf(command, sizeof command, "KIT_TRACE='%s' '%s' show", path, arguments[0]);
    CHECK(!system(command));
    CHECK(read(file, text, sizeof text - 1) > 0);
    close(file), unlink(path);
    fputs(text, stderr);
    const char *line = strstr(text, " pace 100 pictures: middle 10.0 ms, 95th 20.0, 99th 500.0, longest 700.0, 2 over 50 ms; for each ");
    CHECK(line);
    float processor = 0, back = 0;
    CHECK(sscanf(strstr(line, "each ") + 5, "%f ms of the processor, %f held back", &processor, &back) == 2);
    CHECK(processor > 0.05f && processor < 50 && back == 4);

    snprintf(command, sizeof command, "KIT_TRACE= '%s' show 2>&1", arguments[0]);
    FILE *quiet = popen(command, "r");
    CHECK(quiet && fgetc(quiet) == EOF);
    CHECK(!pclose(quiet));
    return 0;
}
