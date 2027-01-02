/* What the panel over the game shows, see panel.h: how the pictures come, and what the game and the Mac do meanwhile. */
#ifndef KIT_NUMBERS_H
#define KIT_NUMBERS_H

#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* -- frame_times.c: how long each picture took -- */

enum { KIT_FRAMES_KEPT = 8192, KIT_FRAMES_SECONDS = 30 }; /* the figures look back so far, at most */

typedef struct KitFrames {
    int count;                       /* pictures in that time; the figures below are 0 while there are none */
    double rate, now;                /* pictures in the last second, and how long each took in ms */
    double mean, least, most, late;  /* in ms; 99 of a hundred pictures took no longer than `late` */
    double low1, low01;              /* pictures a second over the slowest hundredth and thousandth; 0 before there are 100 and 1000 */
    uint64_t all;                    /* pictures since the numbers were asked for */
} KitFrames;

void kit_frames_follow(bool on);          /* forgets what was before */
void kit_frames_note(uint64_t now);       /* a picture is shown, at `now` in nanoseconds. Any thread; costs next to nothing */
KitFrames kit_frames_read(uint64_t now);
int kit_frames_recent(float *ms, int most); /* the last ones, the oldest first */

/* -- numbers.c -- */

/* What Direct3D has done since its device was made. DXVK hands the same over: kit_graphics_counts in d3d9/kit_d3d9_host.h. */
typedef struct KitCounts { uint64_t draws, dispatches, passes, pipelines, making; } KitCounts;
bool kit_counts_wanted(void);                   /* any thread, before the next one */
void kit_counts_give(const KitCounts *counts);  /* at each picture */

typedef enum { KIT_HEAT_UNKNOWN, KIT_HEAT_NORMAL, KIT_HEAT_WARM, KIT_HEAT_HOT, KIT_HEAT_CRITICAL } KitHeat;
typedef enum { KIT_HELD_UNKNOWN, KIT_HELD_LIMIT, KIT_HELD_DISPLAY, KIT_HELD_GRAPHICS, KIT_HELD_PROCESSOR } KitHeld;
enum { KIT_MOST_CORES = 64 };

/* A share is 0 to 1. A number below 0 is not known, and then it is not shown. */
typedef struct KitNumbers {
    KitFrames frames;
    KitHeld held;                    /* what keeps it from more pictures, when that is certain */
    int refresh, limit;              /* of the display, and the player's own or 0 */

    char processor[64];
    int cores, fast, slow;           /* 0 and 0 where all are the same */
    float game, whole;               /* of all cores together: this game, and everything */
    float busiest;                   /* thread of the game, of one core */
    float core[KIT_MOST_CORES];

    char graphics[64];
    int graphics_cores;
    float graphics_whole;            /* how busy it is with everything */
    float graphics_game;             /* and with the game alone */
    double graphics_ms;              /* the game's for each picture */
    int64_t graphics_memory, graphics_most;

    int64_t memory, memory_used, memory_game, swap; /* bytes */
    int pressure;                    /* 1 normal, 2 warning, 4 critical, 0 not known */
    KitHeat heat;
    int64_t read_all;                /* bytes from disks since the game started */
    double reads, writes;            /* bytes a second */

    bool counted;                    /* Direct3D hands over its counts */
    KitCounts counts;                /* draws, dispatches and passes for each picture, the others in all */
    int told_across, told_down, across, down; /* the picture as the game knows it, and as it is shown in pixels */
} KitNumbers;

/* Only what is certain, never a guess. */
KitHeld kit_numbers_held(const KitNumbers *numbers);
/* Everything but the frames, and the shares since the last call. One thread only. numbers_darwin.m */
void kit_numbers_take(KitNumbers *numbers, uint64_t pictures);

/* Nanoseconds that the graphics chip worked for this program since the first call, -1 when that is not told. It counts while the last call said
 * so. graphics_time_darwin.m */
int64_t kit_graphics_worked(bool go_on);

/* The thread that takes the numbers and draws the panel: none of it is done on the game's time. */
void kit_numbers_follow(bool on);
void kit_numbers_size(int told_across, int told_down, int across, int down, int refresh, int limit);

#ifdef __cplusplus
}
#endif
#endif
