#include "midi_synth.h"
#include "midi_apple.h"

#include <SDL3/SDL.h>
#include <dirent.h>
#include <fluidsynth.h>
#include <limits.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#define GAIN 0.5
enum { CHUNK = MIDI_APPLE_PART };

struct MidiSynth {
    pthread_mutex_t lock;
    fluid_settings_t *settings;
    fluid_synth_t *fluid;
    void *apple; /* when there is no `fluid` */
    bool general; /* no bank of a program's own */
};

extern void shim_log(const char *format, ...) __attribute__((weak));

static pthread_mutex_t spare_lock = PTHREAD_MUTEX_INITIALIZER;
static MidiSynth *spare; /* the last one closed: programs open and close the device for each piece, and a big bank takes long to load */

static void note(const char *format, ...)
{
    char text[PATH_MAX + 160];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof text, format, args);
    va_end(args);
    if (shim_log) shim_log("%s", text);
    else fprintf(stderr, "rr95: %s\n", text);
}

static void fluid_note(int level, const char *message, void *data)
{
    (void)data;
    note("FluidSynth %s: %s", level <= FLUID_ERR ? "error" : "warning", message);
}

static bool readable(const char *path)
{
    return path && *path && !access(path, R_OK);
}

static bool first_bank_in(const char *folder, char *out, size_t size)
{
    DIR *dir = opendir(folder);
    if (!dir) return false;
    char best[256] = "";
    for (struct dirent *entry; (entry = readdir(dir));) {
        const char *dot = strrchr(entry->d_name, '.');
        if (!dot || (strcasecmp(dot, ".sf2") && strcasecmp(dot, ".sf3") && strcasecmp(dot, ".dls"))) continue;
        if (strlen(entry->d_name) < sizeof best && (!*best || strcmp(entry->d_name, best) < 0))
            snprintf(best, sizeof best, "%s", entry->d_name);
    }
    closedir(dir);
    int length = *best ? snprintf(out, size, "%s/%s", folder, best) : -1;
    return length > 0 && (size_t)length < size && readable(out);
}

static bool copy_if_readable(const char *path, char *out, size_t size)
{
    if (!readable(path) || strlen(path) >= size) return false;
    memcpy(out, path, strlen(path) + 1);
    return true;
}

static bool find_bank(char *out, size_t size)
{
    const char *chosen = getenv("RR95_SOUNDFONT");
    if (chosen && *chosen) return copy_if_readable(chosen, out, size);
    char folder[PATH_MAX];
    const char *base = SDL_GetBasePath();
    int length = base ? snprintf(folder, sizeof folder, "%srr95data/SOUNDFONTS", base) : -1;
    if (length > 0 && (size_t)length < sizeof folder && first_bank_in(folder, out, size)) return true;
    length = base ? snprintf(out, size, "%srr95data/SOUNDFONTS/default/GM.sf2", base) : -1;
    if (length > 0 && (size_t)length < size && readable(out)) return true;
    const char *data = getenv("XDG_DATA_HOME"), *home = getenv("HOME");
    length = data && *data == '/' ? snprintf(folder, sizeof folder, "%s/soundfonts", data)
           : home && *home ? snprintf(folder, sizeof folder, "%s/.local/share/soundfonts", home) : -1;
    if (length > 0 && (size_t)length < sizeof folder && first_bank_in(folder, out, size)) return true;
    return false;
}

/* What others put on the computer. On a Mac its own sounds go first: the bank that comes with FluidSynth is a small sample. */
static bool find_standard_bank(fluid_settings_t *settings, char *out, size_t size)
{
    char *standard = NULL;
    if (fluid_settings_getstr_default(settings, "synth.default-soundfont", &standard) == FLUID_OK &&
        copy_if_readable(standard, out, size))
        return true;
    static const char *const shared[] = {
        "/usr/share/soundfonts/default.sf2", "/usr/share/soundfonts/FluidR3_GM.sf2",
        "/usr/share/sounds/sf2/default-GM.sf2", "/usr/share/sounds/sf2/FluidR3_GM.sf2",
        "/usr/share/sounds/sf3/default-GM.sf3", "/usr/share/soundfonts/FluidR3_GM.sf3",
    };
    for (size_t i = 0; i < sizeof shared / sizeof shared[0]; ++i)
        if (copy_if_readable(shared[i], out, size)) return true;
    return false;
}

static void quiet_fluid(void)
{
    const char *no_drivers[] = {NULL};
    fluid_audio_driver_register(no_drivers);
    for (int level = FLUID_PANIC; level < LAST_LOG_LEVEL; ++level)
        fluid_set_log_function(level, level <= FLUID_WARN ? fluid_note : NULL, NULL);
}

static bool ends_with(const char *path, const char *end)
{
    size_t length = strlen(path), tail = strlen(end);
    return length > tail && !strcasecmp(path + length - tail, end);
}

static bool open_fluid(MidiSynth *synth, const char *bank)
{
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, quiet_fluid);
    if (!(synth->settings = new_fluid_settings())) return false;
    fluid_settings_setnum(synth->settings, "synth.sample-rate", MIDI_RATE);
    fluid_settings_setnum(synth->settings, "synth.gain", GAIN);
    fluid_settings_setint(synth->settings, "synth.lock-memory", 0);
    char standard[PATH_MAX];
    if (!bank && find_standard_bank(synth->settings, standard, sizeof standard)) bank = standard;
    uint64_t start = SDL_GetTicksNS();
    if (bank && (synth->fluid = new_fluid_synth(synth->settings)) && fluid_synth_sfload(synth->fluid, bank, 1) != FLUID_FAILED) {
        note("MIDI music: FluidSynth %s with %s, loaded in %llu ms", fluid_version_str(), bank,
             (unsigned long long)((SDL_GetTicksNS() - start) / 1000000));
        return true;
    }
    if (bank) note("MIDI music: FluidSynth could not load %s", bank);
    if (synth->fluid) delete_fluid_synth(synth->fluid);
    delete_fluid_settings(synth->settings);
    synth->fluid = NULL, synth->settings = NULL;
    return false;
}

static bool open_apple(MidiSynth *synth, const char *bank)
{
    if (!(synth->apple = midi_apple_open(bank, MIDI_RATE))) return false;
    note("MIDI music: the synthesizer of macOS with %s", bank ? bank : "its own sounds");
    return true;
}

MidiSynth *rr95_midi_synth_open(const char *bank)
{
    MidiSynth *synth = NULL;
    if (!bank) {
        pthread_mutex_lock(&spare_lock);
        synth = spare, spare = NULL;
        pthread_mutex_unlock(&spare_lock);
        if (synth) return synth;
    }
    if (!(synth = calloc(1, sizeof *synth))) return NULL;
    pthread_mutex_init(&synth->lock, NULL);
    synth->general = !bank;
    char found[PATH_MAX];
    if (!bank && find_bank(found, sizeof found)) bank = found;
    const bool dls = bank && ends_with(bank, ".dls");
    bool ready = bank && (dls ? open_apple(synth, bank) : open_fluid(synth, bank) || open_apple(synth, bank));
    if (!ready && synth->general) ready = open_apple(synth, NULL) || open_fluid(synth, NULL);
    if (ready) return synth;
    note("MIDI music: silent, no sounds found (put a SoundFont in rr95data/SOUNDFONTS or set RR95_SOUNDFONT)");
    pthread_mutex_destroy(&synth->lock);
    free(synth);
    return NULL;
}

void rr95_midi_synth_close(MidiSynth *synth)
{
    if (!synth) return;
    if (synth->general) {
        rr95_midi_synth_reset(synth);
        pthread_mutex_lock(&spare_lock);
        MidiSynth *other = spare;
        spare = synth, synth = other;
        pthread_mutex_unlock(&spare_lock);
        if (!synth) return;
    }
    if (synth->fluid) delete_fluid_synth(synth->fluid);
    if (synth->settings) delete_fluid_settings(synth->settings);
    if (synth->apple) midi_apple_close(synth->apple);
    pthread_mutex_destroy(&synth->lock);
    free(synth);
}

/* Under the lock. */
static void apple_all(MidiSynth *synth, uint8_t kind, uint8_t first, uint8_t second)
{
    for (uint8_t channel = 0; channel < MIDI_CHANNELS; ++channel) midi_apple_message(synth->apple, kind | channel, first, second);
}

void rr95_midi_synth_reset(MidiSynth *synth)
{
    if (!synth) return;
    pthread_mutex_lock(&synth->lock);
    if (synth->fluid) fluid_synth_system_reset(synth->fluid);
    else {
        static const uint8_t set[][2] = {{120, 0}, {121, 0}, {0, 0}, {32, 0}, {7, 100}, {10, 64}, {91, 40}, {93, 0}, {101, 0}, {100, 0}, {6, 2}, {38, 0}, {101, 127}, {100, 127}};
        for (size_t i = 0; i < sizeof set / sizeof *set; ++i) apple_all(synth, 0xb0, set[i][0], set[i][1]);
        apple_all(synth, 0xc0, 0, 0);
        apple_all(synth, 0xe0, 0, 64);
        /* It ends its notes when it plays on, and with them those that begin before that. */
        float left[MIDI_APPLE_PART], right[MIDI_APPLE_PART];
        midi_apple_render(synth->apple, left, right, MIDI_APPLE_PART);
    }
    pthread_mutex_unlock(&synth->lock);
}

void rr95_midi_synth_short(MidiSynth *synth, uint32_t message)
{
    if (!synth || (message & 0xf0) < 0x80 || (message & 0xf0) == 0xf0) return;
    const int channel = message & 15, a = message >> 8 & 127, b = message >> 16 & 127;
    pthread_mutex_lock(&synth->lock);
    fluid_synth_t *fluid = synth->fluid;
    if (!fluid) midi_apple_message(synth->apple, (uint8_t)message, (uint8_t)a, (uint8_t)b);
    else switch (message >> 4 & 15) {
    case 8: fluid_synth_noteoff(fluid, channel, a); break;
    case 9: if (b) fluid_synth_noteon(fluid, channel, a, b); else fluid_synth_noteoff(fluid, channel, a); break;
    case 10: fluid_synth_key_pressure(fluid, channel, a, b); break;
    case 11: fluid_synth_cc(fluid, channel, a, b); break;
    case 12: fluid_synth_program_change(fluid, channel, a); break;
    case 13: fluid_synth_channel_pressure(fluid, channel, a); break;
    case 14: fluid_synth_pitch_bend(fluid, channel, a | b << 7); break;
    }
    pthread_mutex_unlock(&synth->lock);
}

void rr95_midi_synth_long(MidiSynth *synth, const uint8_t *data, uint32_t bytes)
{
    if (!synth || !data || bytes <= 2 || data[0] != 0xf0 || data[bytes - 1] != 0xf7) return;
    pthread_mutex_lock(&synth->lock);
    if (synth->fluid) fluid_synth_sysex(synth->fluid, (const char *)data + 1, (int)bytes - 2, NULL, NULL, NULL, 0);
    else midi_apple_exclusive(synth->apple, data, bytes);
    pthread_mutex_unlock(&synth->lock);
}

void rr95_midi_synth_notes_off(MidiSynth *synth)
{
    if (!synth) return;
    pthread_mutex_lock(&synth->lock);
    if (synth->fluid) {
        for (int channel = 0; channel < MIDI_CHANNELS; ++channel) fluid_synth_cc(synth->fluid, channel, 64, 0); /* the pedal holds them else */
        fluid_synth_all_notes_off(synth->fluid, -1);
    } else apple_all(synth, 0xb0, 64, 0), apple_all(synth, 0xb0, 123, 0);
    pthread_mutex_unlock(&synth->lock);
}

void rr95_midi_synth_mix(MidiSynth *synth, float *stereo, uint32_t frames)
{
    float left[CHUNK], right[CHUNK];
    if (!synth) return;
    pthread_mutex_lock(&synth->lock);
    while (frames) {
        const uint32_t count = frames < CHUNK ? frames : CHUNK;
        if (synth->fluid ? fluid_synth_write_float(synth->fluid, (int)count, left, 0, 1, right, 0, 1) != FLUID_OK
                         : !midi_apple_render(synth->apple, left, right, count)) break;
        for (uint32_t i = 0; i < count; ++i) stereo[i * 2] += left[i], stereo[i * 2 + 1] += right[i];
        stereo += count * 2;
        frames -= count;
    }
    pthread_mutex_unlock(&synth->lock);
}
