/* Where the Mac's own counts are not there, only the pictures are known. */
#include "numbers.h"

#include <string.h>

void kit_numbers_take(KitNumbers *numbers, uint64_t pictures)
{
    const KitFrames frames = numbers->frames;
    (void)pictures;
    memset(numbers, 0, sizeof *numbers);
    numbers->frames = frames;
    numbers->game = numbers->whole = numbers->busiest = numbers->graphics_whole = numbers->graphics_game = -1;
    numbers->graphics_ms = numbers->reads = numbers->writes = -1;
    numbers->graphics_memory = numbers->graphics_most = numbers->memory = numbers->memory_used = numbers->memory_game = numbers->swap = numbers->read_all = -1;
}

int64_t kit_graphics_worked(bool go_on)
{
    (void)go_on;
    return -1;
}
