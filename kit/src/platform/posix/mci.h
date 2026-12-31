/* What the files of the Media Control Interface share. mci.c has the open devices and plays those that are sound only; mci_sources.c, mci_cd.c
 * and mci_record.c are what they play from and record to; mci_digital.c has films with pictures; mci_string.c takes the commands as text. */
#ifndef RR95_POSIX_MCI_H
#define RR95_POSIX_MCI_H

#include <SDL3/SDL.h>
#include <digitalv.h>
#include <mmsystem.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MCIERR_SUCCESS 0u

typedef struct MciDevice MciDevice;
typedef struct MciFilm MciFilm;
typedef struct MciRecorder MciRecorder;

typedef struct MciSource {
    UINT type; /* MCI_DEVTYPE_* */
    const char *product;
    /* Fills `out` from the device's position on, up to `end`, and moves the position. Gives the bytes, 0 at the end. */
    uint32_t (*read)(MciDevice *d, uint8_t *out, uint32_t bytes, uint64_t end);
    void (*seek)(MciDevice *d);  /* to the device's position, before it is read there; NULL: not needed */
    void (*tail)(MciDevice *d, uint8_t *out, uint32_t bytes); /* what still sounds after the end; NULL: nothing */
    void (*close)(MciDevice *d); /* without the mutex, when nothing reads any more */
} MciSource;

struct MciDevice {
    bool used, closing, clearing, shareable, by_itself; /* by_itself: a command opened it, and its end closes it */
    MCIDEVICEID id;
    char alias[MAX_PATH];
    char *file;
    UINT type;                 /* MCI_DEVTYPE_* as the program sees it; a song or a wave may be opened as digital video */
    const MciSource *source;
    void *media;               /* the source's */
    MciFilm *film;             /* instead of a source */
    Uint8 *data;               /* a wave in memory; from SDL */
    SDL_AudioSpec spec;        /* of what the source gives */
    uint32_t block, byte_rate;
    uint64_t begin, bytes, position, play_end; /* begin: where the first track is; bytes: the end */
    uint32_t tail_left;        /* bytes of the source's tail that are still to come */
    DWORD time_format, state;
    bool repeats;
    uint64_t repeat_from;
    SDL_AudioStream *stream;
    HWND notify_window;
    bool notify_pending;
    bool audio_left, audio_right;
    DWORD volume, speed;       /* 1000 is plain */
    bool is_new;               /* a wave that was made here: its format can be set until something is in it */
    MciRecorder *recorder;
};

extern pthread_mutex_t mci_mutex;

void mci_log(const char *format, ...) __attribute__((format(printf, 1, 2)));
MciDevice *mci_lookup(MCIDEVICEID id); /* under the mutex, like all that take a device */
void mci_post_notify(HWND window, WPARAM flags, MCIDEVICEID device);
void mci_abort_notify(MciDevice *d);
void mci_finish(MciDevice *d);         /* it played or recorded to its end */
/* Between the program's numbers in its time format and bytes of the device's sound. */
uint64_t mci_bytes_for(const MciDevice *d, DWORD value);
DWORD mci_value_for(const MciDevice *d, uint64_t bytes);

/* A command to a device; mciSendCommandA without what concerns no device. */
MCIERROR mci_do(MCIDEVICEID id, UINT message, DWORD_PTR flags, void *parms);
MCIDEVICEID mci_named(const char *name);
DWORD mci_open_count(UINT type, DWORD number, char *name, size_t size);
const char *mci_type_name(size_t index, UINT *type, bool *there); /* NULL behind the last */
/* Set for converted 32-bit programs, whose windows have other numbers than here. */
extern HWND (*mci_window_of)(DWORD number);
extern DWORD (*mci_number_of)(HWND window);
void mci_closes_itself(MCIDEVICEID id); /* once it has played */

/* These fill in what the device plays from. `native` is the Mac's path. */
MCIERROR mci_open_wave(MciDevice *d, const char *native);
MCIERROR mci_open_song(MciDevice *d, const char *native);
void mci_new_wave(MciDevice *d);
bool mci_wave_format(MciDevice *d, WORD channels, DWORD rate, WORD bits); /* false: not one that can be played */
bool mci_song_time(const MciDevice *d, DWORD value, uint64_t *bytes);
bool mci_song_value(const MciDevice *d, uint64_t bytes, DWORD *value);
MCIERROR mci_song_status(const MciDevice *d, DWORD item, DWORD_PTR *result);
MCIERROR mci_song_set(MciDevice *d, DWORD_PTR flags, const MCI_SEQ_SET_PARMS *p);

/* An audio CD: its picture on the disk (.cue and .bin), a folder with a file for each track, or a real one that macOS has mounted. */
bool mci_cd_there(void);
MCIERROR mci_open_cd(MciDevice *d);
uint64_t mci_cd_bytes(const MciDevice *d, DWORD value);
DWORD mci_cd_value(const MciDevice *d, uint64_t bytes);
MCIERROR mci_cd_status(MciDevice *d, DWORD_PTR flags, DWORD item, DWORD track, DWORD_PTR *result);

MCIERROR mci_record(MCIDEVICEID id, DWORD_PTR flags, const MCI_RECORD_PARMS *p);
void mci_stop_recording(MCIDEVICEID id); /* without the mutex: it waits for the recording's thread */
MCIERROR mci_save(MCIDEVICEID id, const char *file);
MCIERROR mci_wave_set(MciDevice *d, DWORD_PTR flags, const MCI_WAVE_SET_PARMS *p);
MCIERROR mci_wave_delete(MciDevice *d, DWORD_PTR flags, const MCI_PLAY_PARMS *p);

/* Films, and sound files that macOS decodes: dshow/mci_film.cpp, over the kit's DirectShow graph. All without the mutex. */
MciFilm *mci_film_open(MCIDEVICEID id, const char *file, bool frames, DWORD_PTR flags, const MCI_DGV_OPEN_PARMSA *p);
MCIERROR mci_film_command(MCIDEVICEID id, MciFilm *film, UINT message, DWORD_PTR flags, void *parms);
void mci_film_close(MciFilm *film);

#ifdef __cplusplus
}
#endif

#endif
