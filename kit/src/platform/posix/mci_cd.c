/* The CD audio device of MCI. A Mac has no disc drive, so the disc is looked for as what games come with today, in the program's folder
 * and in the current one:
 *   - a cue sheet (.cue) with its picture of the disc (BINARY) or a file for each track (WAVE, MP3, AIFF, ...), there or in "cdaudio";
 *   - a folder "cdaudio" with one sound file for each track, whose name ends in the track's number: "Track02.mp3";
 *   - an audio CD in a drive that macOS has mounted: a folder with a file for each track, like the one above.
 * Without any of them the device is not installed, as before.
 * Places are counted in bytes of the sound: 44100 frames of two 16-bit samples a second, 75 disc frames of 2352 bytes. The first track
 * starts at two seconds, as on every disc. */
#include "internal.h"
#include "mci.h"
#include "../../dshow/film.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#ifdef __APPLE__
#include <sys/mount.h>
#endif

enum { CD_BLOCK = 4, CD_FRAME = 2352, CD_RATE = 44100, CD_FIRST = 150, CD_TRACKS = 99, CD_LINE = 1024 };

typedef struct CdTrack {
    char *file;
    bool audio, there;
    bool raw;              /* the samples as they are, from `at` on; otherwise macOS decodes the file */
    uint64_t at;           /* bytes in the file; of the disc's sound when macOS decodes it */
    uint32_t sector;       /* bytes of a disc frame in the file */
    uint32_t start, frames; /* on the disc */
} CdTrack;

typedef struct Cd {
    CdTrack tracks[CD_TRACKS];
    int count;
    uint32_t end;
    int open;              /* the track that is being read, or -1 */
    FILE *file;
    Film *film;
    SDL_AudioStream *to_cd; /* from the film's rate */
    uint64_t next;         /* the place that comes next out of them */
} Cd;

static char *joined(const char *folder, const char *name)
{
    char *all = NULL;
    return asprintf(&all, "%s/%s", folder, name) < 0 ? NULL : all;
}

/* Where the samples of a plain wave file are. */
static bool wave_place(const char *path, uint64_t *at, uint64_t *bytes)
{
    FILE *f = fopen(path, "rb");
    uint8_t head[12], part[8], format[16] = {0};
    bool good = false;
    if (f && fread(head, 1, 12, f) == 12 && !memcmp(head, "RIFF", 4) && !memcmp(head + 8, "WAVE", 4)) {
        while (fread(part, 1, 8, f) == 8) {
            const uint32_t length = part[4] | part[5] << 8 | part[6] << 16 | (uint32_t)part[7] << 24;
            if (!memcmp(part, "data", 4)) {
                static const uint8_t cd[16] = {1, 0, 2, 0, 0x44, 0xac, 0, 0, 0x10, 0xb1, 2, 0, 4, 0, 16, 0};
                *at = (uint64_t)ftello(f), *bytes = length;
                good = !memcmp(format, cd, sizeof cd);
                break;
            }
            off_t next = ftello(f) + (off_t)length + (length & 1);
            if (!memcmp(part, "fmt ", 4) && length >= 16 && fread(format, 1, 16, f) != 16) break;
            if (fseeko(f, next, SEEK_SET)) break;
        }
    }
    if (f) fclose(f);
    return good;
}

/* How long a file of its own is, in disc frames. */
static bool track_file(CdTrack *t, bool binary)
{
    struct stat about;
    uint64_t bytes = 0;
    if (stat(t->file, &about) || !S_ISREG(about.st_mode)) return false;
    if (binary) t->raw = true, t->frames = (uint32_t)((uint64_t)about.st_size / t->sector);
    else if (wave_place(t->file, &t->at, &bytes)) t->raw = true, t->frames = (uint32_t)((bytes + CD_FRAME - 1) / CD_FRAME);
    else {
        FilmFacts facts;
        Film *film = film_open(t->file, &facts);
        if (!film) return false;
        film_close(film);
        if (!facts.sound) return false;
        t->frames = (uint32_t)(facts.seconds * 75 + 0.5);
    }
    return t->frames > 0;
}

static void lay_out(Cd *cd)
{
    uint32_t at = CD_FIRST;
    for (int i = 0; i < cd->count; ++i) cd->tracks[i].start = at, at += cd->tracks[i].frames;
    cd->end = at;
}

/* -- Cue sheets */

static const char *cue_word(const char *at, char *out, size_t size)
{
    size_t length = 0;
    while (*at && isspace((unsigned char)*at)) ++at;
    const bool quoted = *at == '"';
    at += quoted;
    for (; *at && (quoted ? *at != '"' : !isspace((unsigned char)*at)); ++at) if (length + 1 < size) out[length++] = *at;
    out[length] = 0;
    return at + (quoted && *at == '"');
}

static uint32_t sector_of(const char *mode)
{
    const char *size = strchr(mode, '/');
    if (!strcasecmp(mode, "CDG")) return 2448;
    return size && atoi(size + 1) > 0 ? (uint32_t)atoi(size + 1) : CD_FRAME;
}

/* The sheet names each track's place in frames of its file; the frames of the tracks before it can have other sizes. */
static bool read_cue(Cd *cd, const char *folder, const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    char line[CD_LINE], word[CD_LINE], *file = NULL;
    uint32_t index[CD_TRACKS] = {0};
    bool binary = false, big_end = false, own[CD_TRACKS] = {false}; /* own: the first track of its file */
    bool new_file = false;
    while (fgets(line, sizeof line, f)) {
        const char *at = cue_word(line, word, sizeof word);
        if (!strncmp(word, "\xef\xbb\xbf", 3)) memmove(word, word + 3, strlen(word) - 2);
        if (!strcasecmp(word, "FILE")) {
            at = cue_word(at, word, sizeof word);
            const char *name = strrchr(word, '\\') ? strrchr(word, '\\') + 1 : word;
            free(file);
            file = joined(folder, name);
            cue_word(at, word, sizeof word);
            big_end = !strcasecmp(word, "MOTOROLA");
            binary = big_end || !strcasecmp(word, "BINARY");
            new_file = true;
        } else if (!strcasecmp(word, "TRACK") && file && cd->count < CD_TRACKS) {
            CdTrack *t = &cd->tracks[cd->count];
            cue_word(cue_word(at, word, sizeof word), word, sizeof word);
            t->audio = !strcasecmp(word, "AUDIO") && !big_end;
            t->sector = sector_of(word);
            t->file = strdup(file);
            own[cd->count] = new_file, new_file = false;
            t->there = track_file(t, binary || !t->audio);
            ++cd->count;
        } else if (!strcasecmp(word, "INDEX") && cd->count) {
            unsigned number = 0, m = 0, s = 0, frame = 0;
            if (sscanf(at, "%u %u:%u:%u", &number, &m, &s, &frame) == 4 && number == 1) index[cd->count - 1] = (m * 60 + s) * 75 + frame;
        }
    }
    fclose(f);
    free(file);
    uint64_t at = 0;
    bool any = false;
    for (int i = 0; i < cd->count; ++i) {
        CdTrack *t = &cd->tracks[i];
        const uint32_t before = own[i] ? 0 : index[i - 1];
        if (own[i]) at = t->raw && t->at ? t->at : 0;
        else if (index[i] >= before) at += (uint64_t)(index[i] - before) * cd->tracks[i - 1].sector;
        if (own[i]) at += (uint64_t)index[i] * t->sector;
        t->at = at;
        const uint32_t whole = t->there ? t->frames : 0;
        if (i + 1 < cd->count && !own[i + 1]) t->frames = index[i + 1] > index[i] ? index[i + 1] - index[i] : 0;
        else if (i && !own[i] && t->raw) { /* the last of a file: what is left of it */
            struct stat about;
            t->frames = !stat(t->file, &about) && (uint64_t)about.st_size > at ? (uint32_t)(((uint64_t)about.st_size - at) / t->sector) : 0;
        } else t->frames = whole > index[i] ? whole - index[i] : 0;
        any |= t->audio && t->there && t->frames;
    }
    lay_out(cd);
    return any;
}

/* -- Folders with a file for each track */

static int track_number(const char *name)
{
    static const char *const kinds[] = {".wav", ".mp3", ".aif", ".aiff", ".aifc", ".flac", ".m4a", ".cda"};
    const char *dot = strrchr(name, '.');
    bool sound = false;
    if (!dot || name[0] == '.') return 0;
    for (size_t i = 0; i < sizeof kinds / sizeof *kinds; ++i) sound |= !strcasecmp(dot, kinds[i]);
    if (!sound) return 0;
    const char *digits = dot;
    while (digits > name && isdigit((unsigned char)digits[-1])) --digits;
    if (digits == dot) digits = name; /* macOS names the tracks of a disc "1 Audio Track.aiff" */
    const int number = isdigit((unsigned char)*digits) ? atoi(digits) : 0;
    return number <= CD_TRACKS ? number : 0;
}

static bool read_folder(Cd *cd, const char *folder)
{
    DIR *all = opendir(folder);
    if (!all) return false;
    bool any = false;
    for (struct dirent *one; (one = readdir(all));) {
        const int number = track_number(one->d_name);
        CdTrack *t = number ? &cd->tracks[number - 1] : NULL;
        if (!t || t->file) continue;
        t->file = joined(folder, one->d_name), t->sector = CD_FRAME;
        t->audio = t->there = t->file && track_file(t, false);
        any |= t->audio;
        if (number > cd->count) cd->count = number;
    }
    closedir(all);
    /* A game that has its music from track 2 on had its data in the first. */
    for (int i = 0; i < cd->count; ++i) if (!cd->tracks[i].audio) cd->tracks[i].frames = 75 * 4;
    lay_out(cd);
    return any;
}

/* -- Finding a disc */

static void cd_clear(Cd *cd)
{
    for (int i = 0; i < CD_TRACKS; ++i) free(cd->tracks[i].file);
    memset(cd, 0, sizeof *cd);
    cd->open = -1;
}

static bool cue_in(Cd *cd, const char *folder)
{
    struct dirent **names = NULL;
    const int count = scandir(folder, &names, NULL, alphasort);
    bool found = false;
    for (int i = 0; i < count; ++i) {
        const char *dot = strrchr(names[i]->d_name, '.');
        if (!found && dot && names[i]->d_name[0] != '.' && !strcasecmp(dot, ".cue")) {
            char *path = joined(folder, names[i]->d_name);
            cd_clear(cd);
            found = path && read_cue(cd, folder, path);
            free(path);
        }
        free(names[i]);
    }
    if (count >= 0) free(names);
    return found;
}

static bool cd_in(Cd *cd, const char *folder)
{
    char *own = joined(folder, "cdaudio");
    const bool found = cue_in(cd, folder) || (own && cue_in(cd, own)) || (cd_clear(cd), own && read_folder(cd, own));
    free(own);
    return found;
}

static bool find_cd(Cd *cd)
{
    char program[MAX_PATH] = "", native[4096];
    cd_clear(cd);
    GetModuleFileNameA(NULL, program, sizeof program);
    char *slash = strrchr(program, '\\');
    if (slash) *slash = 0;
    if (slash && rr95_native_path(program, native, sizeof native) && cd_in(cd, native)) return true;
    if (cd_in(cd, ".")) return true;
#ifdef __APPLE__
    struct statfs *disks = NULL;
    const int count = getmntinfo(&disks, MNT_NOWAIT);
    for (int i = 0; i < count; ++i) {
        cd_clear(cd);
        if (!strcmp(disks[i].f_fstypename, "cddafs") && read_folder(cd, disks[i].f_mntonname)) return true;
    }
#endif
    cd_clear(cd);
    return false;
}

bool mci_cd_there(void)
{
    Cd *cd = calloc(1, sizeof *cd);
    const bool there = cd && find_cd(cd);
    if (cd) cd_clear(cd);
    free(cd);
    return there;
}

/* -- Playing */

static void cd_shut(Cd *cd)
{
    if (cd->file) fclose(cd->file);
    film_close(cd->film);
    SDL_DestroyAudioStream(cd->to_cd);
    cd->file = NULL, cd->film = NULL, cd->to_cd = NULL, cd->open = -1;
}

static int track_at(const Cd *cd, uint64_t bytes)
{
    const uint64_t frame = bytes / CD_FRAME;
    int found = 0;
    for (int i = 0; i < cd->count; ++i) if (frame >= cd->tracks[i].start) found = i;
    return found;
}

static void cd_enter(Cd *cd, int number, uint64_t into)
{
    CdTrack *t = &cd->tracks[number];
    if (cd->open != number || (cd->to_cd && !cd->film)) cd_shut(cd);
    if (!t->audio || !t->there) return;
    if (t->raw) {
        if (!cd->file) cd->file = fopen(t->file, "rb");
        if (cd->file && fseeko(cd->file, (off_t)(t->at + into), SEEK_SET)) cd_shut(cd);
    } else {
        FilmFacts facts;
        const SDL_AudioSpec from = {SDL_AUDIO_S16LE, FILM_CHANNELS, FILM_RATE}, to = {SDL_AUDIO_S16LE, 2, CD_RATE};
        if (!cd->film) cd->film = film_open(t->file, &facts);
        if (!cd->to_cd) cd->to_cd = SDL_CreateAudioStream(&from, &to);
        if (!cd->film || !cd->to_cd) return cd_shut(cd);
        SDL_ClearAudioStream(cd->to_cd);
        film_seek(cd->film, (double)(t->at + into) / CD_BLOCK / CD_RATE);
    }
    cd->open = number;
}

static uint32_t cd_read(MciDevice *d, uint8_t *out, uint32_t bytes, uint64_t end)
{
    Cd *cd = d->media;
    if (d->position >= end) return 0;
    const int number = track_at(cd, d->position);
    const CdTrack *t = &cd->tracks[number];
    const uint64_t start = (uint64_t)t->start * CD_FRAME, over = start + (uint64_t)t->frames * CD_FRAME;
    if (end > over && over > d->position) end = over; /* the next track comes with the next call */
    if (bytes > end - d->position) bytes = (uint32_t)(end - d->position);
    if (cd->open != number || cd->next != d->position) cd_enter(cd, number, d->position > start ? d->position - start : 0);
    size_t got = 0;
    if (cd->file) got = fread(out, 1, bytes, cd->file);
    while (cd->film && got < bytes) {
        char part[8192];
        const int ready = SDL_GetAudioStreamData(cd->to_cd, out + got, (int)(bytes - got));
        if (ready > 0) { got += (size_t)ready; continue; }
        const size_t more = film_sound(cd->film, part, sizeof part);
        if (!more) { /* the end; what the conversion still holds comes with the flush */
            SDL_FlushAudioStream(cd->to_cd);
            const int rest = SDL_GetAudioStreamData(cd->to_cd, out + got, (int)(bytes - got));
            got += rest > 0 ? (size_t)rest : 0;
            break;
        }
        SDL_PutAudioStreamData(cd->to_cd, part, (int)more);
    }
    memset(out + got, 0, bytes - got); /* data tracks, gaps and what is missing at the end */
    d->position += bytes;
    cd->next = d->position;
    return bytes;
}

static void cd_close(MciDevice *d)
{
    Cd *cd = d->media;
    cd_shut(cd);
    cd_clear(cd);
    free(cd);
}

static const MciSource cd_source = {MCI_DEVTYPE_CD_AUDIO, "CD Audio", cd_read, NULL, NULL, cd_close};

MCIERROR mci_open_cd(MciDevice *d)
{
    Cd *cd = calloc(1, sizeof *cd);
    if (!cd) return MCIERR_OUT_OF_MEMORY;
    if (!find_cd(cd)) return free(cd), MCIERR_DEVICE_NOT_INSTALLED;
    mci_log("a disc with %d tracks: %s", cd->count, cd->tracks[cd->count - 1].file);
    d->media = cd;
    d->source = &cd_source;
    d->spec = (SDL_AudioSpec){SDL_AUDIO_S16LE, 2, CD_RATE};
    d->block = CD_BLOCK;
    d->byte_rate = CD_RATE * CD_BLOCK;
    d->begin = d->position = (uint64_t)cd->tracks[0].start * CD_FRAME;
    d->bytes = (uint64_t)cd->end * CD_FRAME;
    d->time_format = MCI_FORMAT_MSF;
    return MCIERR_SUCCESS;
}

/* A place that is not on the disc is far behind its end. */
uint64_t mci_cd_bytes(const MciDevice *d, DWORD value)
{
    const Cd *cd = d->media;
    if (d->time_format == MCI_FORMAT_MILLISECONDS) return (uint64_t)value * 75 / 1000 * CD_FRAME;
    if (d->time_format == MCI_FORMAT_MSF) return ((MCI_MSF_MINUTE(value) * 60u + MCI_MSF_SECOND(value)) * 75u + MCI_MSF_FRAME(value)) * (uint64_t)CD_FRAME;
    const int track = MCI_TMSF_TRACK(value);
    if (track < 1 || track > cd->count) return UINT64_MAX;
    const uint32_t into = (MCI_TMSF_MINUTE(value) * 60u + MCI_TMSF_SECOND(value)) * 75u + MCI_TMSF_FRAME(value);
    return (uint64_t)(cd->tracks[track - 1].start + into) * CD_FRAME;
}

static DWORD msf(uint32_t frames) { return MCI_MAKE_MSF(frames / 75 / 60, frames / 75 % 60, frames % 75); }

/* Lengths have no track of their own, so they come as minutes, seconds and frames in TMSF too. */
static DWORD cd_length(const MciDevice *d, uint32_t frames)
{
    return d->time_format == MCI_FORMAT_MILLISECONDS ? (DWORD)((uint64_t)frames * 1000 / 75) : msf(frames);
}

DWORD mci_cd_value(const MciDevice *d, uint64_t bytes)
{
    const Cd *cd = d->media;
    const uint32_t frame = (uint32_t)(bytes / CD_FRAME);
    if (d->time_format != MCI_FORMAT_TMSF) return cd_length(d, frame);
    const int track = track_at(cd, bytes);
    return msf(frame - cd->tracks[track].start) << 8 | (DWORD)(track + 1);
}

MCIERROR mci_cd_status(MciDevice *d, DWORD_PTR flags, DWORD item, DWORD track, DWORD_PTR *result)
{
    const Cd *cd = d->media;
    const bool one = (flags & MCI_TRACK) != 0;
    if (one && (track < 1 || track > (DWORD)cd->count)) return MCIERR_OUTOFRANGE;
    const CdTrack *t = one ? &cd->tracks[track - 1] : NULL;
    switch (item) {
    case MCI_STATUS_LENGTH: return *result = cd_length(d, t ? t->frames : cd->end - CD_FIRST), MCIERR_SUCCESS;
    case MCI_STATUS_POSITION:
        *result = mci_cd_value(d, t ? (uint64_t)t->start * CD_FRAME : flags & MCI_STATUS_START ? d->begin : d->position);
        return MCIERR_SUCCESS;
    case MCI_STATUS_NUMBER_OF_TRACKS: return *result = (DWORD)cd->count, MCIERR_SUCCESS;
    case MCI_STATUS_CURRENT_TRACK: return *result = (DWORD)track_at(cd, d->position) + 1, MCIERR_SUCCESS;
    case MCI_CDA_STATUS_TYPE_TRACK:
        if (!one) return MCIERR_MISSING_PARAMETER;
        return *result = t->audio ? MCI_CDA_TRACK_AUDIO : MCI_CDA_TRACK_OTHER, MCIERR_SUCCESS;
    default: return MCIERR_UNSUPPORTED_FUNCTION;
    }
}
