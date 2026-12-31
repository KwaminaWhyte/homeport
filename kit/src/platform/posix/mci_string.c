/* MCI commands as text, after Microsoft's descriptions of them: "open", "play", "status" and the rest become mciSendCommandA calls.
 * Words can be in any case, and a name in quotes can have spaces. */
#include "internal.h"
#include "mci.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

typedef struct Parser {
    const char *at;
    bool bad; /* a quote that does not end */
    MCIDEVICEID id;
    DWORD_PTR flags, callback;
    char *out;
    UINT size;
} Parser;

static void spaces(Parser *p) { while (*p->at && isspace((unsigned char)*p->at)) ++p->at; }

static bool token(Parser *p, char *out, size_t size)
{
    size_t length = 0;
    spaces(p);
    out[0] = 0;
    if (!*p->at) return false;
    const bool quoted = *p->at == '"';
    p->at += quoted;
    for (; *p->at && (quoted ? *p->at != '"' : !isspace((unsigned char)*p->at)); ++p->at) if (length + 1 < size) out[length++] = *p->at;
    out[length] = 0;
    if (quoted && *p->at != '"') return p->bad = true, false;
    p->at += quoted;
    return true;
}

/* One or more words that come next, and are then behind us. */
static bool word(Parser *p, const char *words)
{
    spaces(p);
    const char *at = p->at;
    for (; *words; ++words) {
        if (*words == ' ') {
            if (!isspace((unsigned char)*at)) return false;
            while (isspace((unsigned char)*at)) ++at;
        } else if (tolower((unsigned char)*at++) != *words) return false;
    }
    if (*at && !isspace((unsigned char)*at)) return false;
    return p->at = at, true;
}

/* A number, or a place of up to four of them such as track:minute:second:frame, the first in the lowest byte. */
static bool number(Parser *p, DWORD *value)
{
    char text[64], *end = text;
    if (!token(p, text, sizeof text)) return false;
    const bool below = text[0] == '-';
    const unsigned long first = strtoul(text + below, &end, 10);
    if (end == text + below) return false;
    *value = below ? 0u - (DWORD)first : (DWORD)first;
    if (!*end) return first <= 0xffffffffu;
    *value = (DWORD)first & 0xff;
    for (int place = 1; place < 4 && *end == ':'; ++place) *value |= (DWORD)(strtoul(end + 1, &end, 10) & 0xff) << place * 8;
    return !*end;
}

HWND (*mci_window_of)(DWORD number);
DWORD (*mci_number_of)(HWND window);

/* A program writes a window as the number that it knows it by. */
static bool window_number(Parser *p, HWND *window)
{
    char text[64], *end = text;
    if (!token(p, text, sizeof text)) return false;
    const unsigned long long value = text[0] == '-' ? (DWORD)strtol(text, &end, 0) : strtoull(text, &end, 0);
    *window = mci_window_of ? mci_window_of((DWORD)value) : (HWND)(uintptr_t)value;
    return end != text && !*end;
}

/* "wait", "notify" and "test", which can stand anywhere. */
static bool common(Parser *p)
{
    if (word(p, "wait")) return p->flags |= MCI_WAIT, true;
    if (word(p, "notify")) return p->flags |= MCI_NOTIFY, true;
    return false;
}

static bool ended(Parser *p) { return spaces(p), !*p->at; }

static MCIERROR send(Parser *p, UINT message, void *parms)
{
    if (p->bad) return MCIERR_NO_CLOSING_QUOTE;
    *(DWORD_PTR *)parms = p->callback;
    return mciSendCommandA(p->id, message, p->flags, (DWORD_PTR)(uintptr_t)parms);
}

typedef struct Name { const char *words; DWORD value; } Name;

static const Name *name_in(Parser *p, const Name *names)
{
    for (; names->words; ++names) if (word(p, names->words)) return names;
    return NULL;
}

/* -- Opening */

static MCIERROR open_it(Parser *p)
{
    char element[1024] = "", type[MAX_PATH] = "", alias[MAX_PATH] = "";
    bool have_element = false, made = false;
    MCI_DGV_OPEN_PARMSA parms = {0};
    DWORD value;
    if (word(p, "new")) made = true;
    while (!ended(p)) {
        if (common(p)) continue;
        if (word(p, "type")) {
            if (!token(p, type, sizeof type)) return MCIERR_MISSING_STRING_ARGUMENT;
            p->flags |= MCI_OPEN_TYPE;
        } else if (word(p, "alias")) {
            if (!token(p, alias, sizeof alias)) return MCIERR_MISSING_STRING_ARGUMENT;
            p->flags |= MCI_OPEN_ALIAS;
        } else if (word(p, "shareable") || word(p, "sharable")) p->flags |= MCI_OPEN_SHAREABLE;
        else if (word(p, "buffer")) { /* seconds; the wave is in memory anyway */
            if (!number(p, &value)) return MCIERR_BAD_INTEGER;
        } else if (word(p, "parent")) {
            if (!window_number(p, &parms.hWndParent)) return MCIERR_BAD_INTEGER;
            p->flags |= MCI_DGV_OPEN_PARENT;
        } else if (word(p, "style")) {
            if (word(p, "child")) parms.dwStyle |= WS_CHILD;
            else if (word(p, "popup")) parms.dwStyle |= WS_POPUP;
            else if (word(p, "overlapped")) parms.dwStyle |= WS_OVERLAPPEDWINDOW;
            else if (!number(p, &value)) return MCIERR_BAD_INTEGER;
            else parms.dwStyle |= value;
            p->flags |= MCI_DGV_OPEN_WS;
        } else if (word(p, "nostatic")) p->flags |= MCI_DGV_OPEN_NOSTATIC;
        else if (have_element || made) return MCIERR_UNRECOGNIZED_KEYWORD;
        else if (!token(p, element, sizeof element)) break;
        else have_element = true;
    }
    if (p->bad) return MCIERR_NO_CLOSING_QUOTE;
    if (made && !alias[0]) return MCIERR_NEW_REQUIRES_ALIAS;
    if (!have_element && !made) return MCIERR_MISSING_DEVICE_NAME;
    /* Without a type the first name is the device's, or a file that tells by its extension. */
    const bool device = have_element && !type[0];
    if (!device) p->flags |= MCI_OPEN_ELEMENT;
    else p->flags |= MCI_OPEN_TYPE;
    parms.lpstrDeviceType = device ? element : type[0] ? type : NULL;
    parms.lpstrElementName = device ? NULL : element;
    parms.lpstrAlias = alias[0] ? alias : NULL;
    const MCIERROR error = send(p, MCI_OPEN, &parms);
    if (!error && p->out && p->size) snprintf(p->out, p->size, "%u", (unsigned)parms.wDeviceID);
    return error;
}

/* -- Playing and moving */

static MCIERROR play(Parser *p)
{
    MCI_PLAY_PARMS parms = {0};
    while (!ended(p)) {
        if (common(p)) continue;
        if (word(p, "from")) {
            if (!number(p, &parms.dwFrom)) return MCIERR_BAD_INTEGER;
            p->flags |= MCI_FROM;
        } else if (word(p, "to")) {
            if (!number(p, &parms.dwTo)) return MCIERR_BAD_INTEGER;
            p->flags |= MCI_TO;
        } else if (word(p, "repeat")) p->flags |= MCI_DGV_PLAY_REPEAT;
        else if (word(p, "reverse")) p->flags |= MCI_DGV_PLAY_REVERSE;
        else if (!word(p, "fullscreen") && !word(p, "window")) return MCIERR_UNRECOGNIZED_KEYWORD; /* the program's window is what there is */
    }
    return send(p, MCI_PLAY, &parms);
}

static MCIERROR record(Parser *p)
{
    MCI_RECORD_PARMS parms = {0};
    while (!ended(p)) {
        if (common(p)) continue;
        if (word(p, "from")) {
            if (!number(p, &parms.dwFrom)) return MCIERR_BAD_INTEGER;
            p->flags |= MCI_FROM;
        } else if (word(p, "to")) {
            if (!number(p, &parms.dwTo)) return MCIERR_BAD_INTEGER;
            p->flags |= MCI_TO;
        } else if (word(p, "insert")) p->flags |= MCI_RECORD_INSERT;
        else if (word(p, "overwrite")) p->flags |= MCI_RECORD_OVERWRITE;
        else return MCIERR_UNRECOGNIZED_KEYWORD;
    }
    return send(p, MCI_RECORD, &parms);
}

static MCIERROR erase(Parser *p)
{
    MCI_PLAY_PARMS parms = {0};
    while (!ended(p)) {
        if (common(p)) continue;
        const bool from = word(p, "from");
        if (!from && !word(p, "to")) return MCIERR_UNRECOGNIZED_KEYWORD;
        if (!number(p, from ? &parms.dwFrom : &parms.dwTo)) return MCIERR_BAD_INTEGER;
        p->flags |= from ? MCI_FROM : MCI_TO;
    }
    return send(p, MCI_DELETE, &parms);
}

static MCIERROR seek(Parser *p)
{
    MCI_SEEK_PARMS parms = {0};
    while (!ended(p)) {
        if (common(p)) continue;
        if (!word(p, "to")) return MCIERR_UNRECOGNIZED_KEYWORD;
        if (word(p, "start")) p->flags |= MCI_SEEK_TO_START;
        else if (word(p, "end")) p->flags |= MCI_SEEK_TO_END;
        else if (ended(p)) return MCIERR_MISSING_PARAMETER;
        else if (!number(p, &parms.dwTo)) return MCIERR_BAD_INTEGER;
        else p->flags |= MCI_TO;
    }
    if (!(p->flags & (MCI_SEEK_TO_START | MCI_SEEK_TO_END | MCI_TO))) return MCIERR_MISSING_PARAMETER;
    return send(p, MCI_SEEK, &parms);
}

static MCIERROR step(Parser *p)
{
    MCI_DGV_STEP_PARMS parms = {0};
    while (!ended(p)) {
        if (common(p)) continue;
        if (word(p, "reverse")) p->flags |= MCI_DGV_STEP_REVERSE;
        else if (!word(p, "by") || !number(p, &parms.dwFrames)) return MCIERR_BAD_INTEGER;
        else p->flags |= MCI_DGV_STEP_FRAMES;
    }
    return send(p, MCI_STEP, &parms);
}

static MCIERROR cue(Parser *p)
{
    MCI_DGV_CUE_PARMS parms = {0};
    while (!ended(p)) {
        if (common(p) || word(p, "noshow")) continue;
        if (word(p, "input")) p->flags |= MCI_DGV_CUE_INPUT;
        else if (word(p, "output")) p->flags |= MCI_DGV_CUE_OUTPUT;
        else if (!word(p, "to") || !number(p, &parms.dwTo)) return MCIERR_UNRECOGNIZED_KEYWORD;
        else p->flags |= MCI_TO;
    }
    return send(p, MCI_CUE, &parms);
}

static MCIERROR simple(Parser *p, UINT message)
{
    MCI_GENERIC_PARMS parms = {0};
    while (!ended(p)) if (!common(p) && !(message == MCI_STOP && word(p, "hold"))) return MCIERR_UNRECOGNIZED_KEYWORD;
    return send(p, message, &parms);
}

/* -- Asking */

enum { OUT_NUMBER, OUT_MODE, OUT_BOOL, OUT_ON, OUT_FORMAT, OUT_PLACE, OUT_LENGTH, OUT_TRACK, OUT_DIVISION, OUT_PORT, OUT_CLOCK, OUT_TAG, OUT_WINDOW };
typedef struct Item { const char *words; DWORD item, kind; } Item;
static const Item items[] = {
    {"mode", MCI_STATUS_MODE, OUT_MODE}, {"length", MCI_STATUS_LENGTH, OUT_LENGTH}, {"position", MCI_STATUS_POSITION, OUT_PLACE},
    {"start position", MCI_STATUS_POSITION, OUT_PLACE}, {"ready", MCI_STATUS_READY, OUT_BOOL}, {"current track", MCI_STATUS_CURRENT_TRACK, OUT_NUMBER},
    {"number of tracks", MCI_STATUS_NUMBER_OF_TRACKS, OUT_NUMBER}, {"media present", MCI_STATUS_MEDIA_PRESENT, OUT_BOOL},
    {"time format", MCI_STATUS_TIME_FORMAT, OUT_FORMAT}, {"cdaudio type", MCI_CDA_STATUS_TYPE_TRACK, OUT_TRACK}, {"type", MCI_CDA_STATUS_TYPE_TRACK, OUT_TRACK},
    {"format tag", MCI_WAVE_STATUS_FORMATTAG, OUT_TAG}, {"channels", MCI_WAVE_STATUS_CHANNELS, OUT_NUMBER}, {"bitspersample", MCI_WAVE_STATUS_BITSPERSAMPLE, OUT_NUMBER},
    {"samplespersec", MCI_WAVE_STATUS_SAMPLESPERSEC, OUT_NUMBER}, {"bytespersec", MCI_WAVE_STATUS_AVGBYTESPERSEC, OUT_NUMBER},
    {"alignment", MCI_WAVE_STATUS_BLOCKALIGN, OUT_NUMBER}, {"level", MCI_WAVE_STATUS_LEVEL, OUT_NUMBER},
    {"tempo", MCI_SEQ_STATUS_TEMPO, OUT_NUMBER}, {"port", MCI_SEQ_STATUS_PORT, OUT_PORT}, {"slave", MCI_SEQ_STATUS_SLAVE, OUT_CLOCK},
    {"master", MCI_SEQ_STATUS_MASTER, OUT_CLOCK}, {"offset", MCI_SEQ_STATUS_OFFSET, OUT_NUMBER}, {"division type", MCI_SEQ_STATUS_DIVTYPE, OUT_DIVISION},
    {"window handle", MCI_DGV_STATUS_HWND, OUT_WINDOW}, {"palette handle", MCI_DGV_STATUS_HPAL, OUT_NUMBER}, {"speed", MCI_DGV_STATUS_SPEED, OUT_NUMBER},
    {"nominal frame rate", MCI_DGV_STATUS_FRAME_RATE, OUT_NUMBER}, {"frame rate", MCI_DGV_STATUS_FRAME_RATE, OUT_NUMBER}, {"volume", MCI_DGV_STATUS_VOLUME, OUT_NUMBER},
    {"audio", MCI_DGV_STATUS_AUDIO, OUT_ON}, {"video", MCI_DGV_STATUS_VIDEO, OUT_ON}, {"seek exactly", MCI_DGV_STATUS_SEEK_EXACTLY, OUT_ON},
    {"window visible", MCI_DGV_STATUS_WINDOW_VISIBLE, OUT_BOOL}, {"bitsperpel", MCI_DGV_STATUS_BITSPERPEL, OUT_NUMBER}, {"forward", MCI_DGV_STATUS_FORWARD, OUT_BOOL}};
static const Name formats[] = {
    {"ms", MCI_FORMAT_MILLISECONDS}, {"milliseconds", MCI_FORMAT_MILLISECONDS}, {"millisecond", MCI_FORMAT_MILLISECONDS}, {"bytes", MCI_FORMAT_BYTES},
    {"samples", MCI_FORMAT_SAMPLES}, {"tmsf", MCI_FORMAT_TMSF}, {"msf", MCI_FORMAT_MSF}, {"hms", MCI_FORMAT_HMS}, {"frames", MCI_FORMAT_FRAMES},
    {"song pointer", MCI_SEQ_FORMAT_SONGPTR}, {"smpte 24", MCI_FORMAT_SMPTE_24}, {"smpte 25", MCI_FORMAT_SMPTE_25},
    {"smpte 30 drop", MCI_FORMAT_SMPTE_30DROP}, {"smpte 30", MCI_FORMAT_SMPTE_30}, {0}};

static const char *name_of(const Name *names, DWORD value)
{
    for (; names->words; ++names) if (names->value == value) return names->words;
    return "";
}

static void place_text(char *out, UINT size, DWORD format, DWORD value, bool length)
{
    const unsigned a = value & 0xff, b = value >> 8 & 0xff, c = value >> 16 & 0xff, d = value >> 24;
    if (format == MCI_FORMAT_MSF || (length && format == MCI_FORMAT_TMSF)) snprintf(out, size, "%02u:%02u:%02u", a, b, c);
    else if (format == MCI_FORMAT_TMSF || (format >= MCI_FORMAT_SMPTE_24 && format <= MCI_FORMAT_SMPTE_30DROP)) snprintf(out, size, "%02u:%02u:%02u:%02u", a, b, c, d);
    else snprintf(out, size, "%lu", (unsigned long)value);
}

static MCIERROR status(Parser *p)
{
    static const Name modes[] = {{"not ready", MCI_MODE_NOT_READY}, {"stopped", MCI_MODE_STOP}, {"playing", MCI_MODE_PLAY}, {"recording", MCI_MODE_RECORD},
                                 {"seeking", MCI_MODE_SEEK}, {"paused", MCI_MODE_PAUSE}, {"open", MCI_MODE_OPEN}, {0}};
    static const Name divisions[] = {{"PPQN", MCI_SEQ_DIV_PPQN}, {"SMPTE 24 frame", MCI_SEQ_DIV_SMPTE_24}, {"SMPTE 25 frame", MCI_SEQ_DIV_SMPTE_25},
                                     {"SMPTE 30 drop frame", MCI_SEQ_DIV_SMPTE_30DROP}, {"SMPTE 30 frame", MCI_SEQ_DIV_SMPTE_30}, {0}};
    static const Name clocks[] = {{"file", MCI_SEQ_FILE}, {"midi", MCI_SEQ_MIDI}, {"smpte", MCI_SEQ_SMPTE}, {"none", MCI_SEQ_NONE}, {0}};
    MCI_STATUS_PARMS parms = {0};
    const Item *found = NULL;
    char quoted[64];
    spaces(p);
    if (*p->at == '"' && token(p, quoted, sizeof quoted)) { /* "format tag" in quotes */
        Parser inside = {.at = quoted};
        for (size_t i = 0; i < sizeof items / sizeof *items && !found; ++i) if (word(&inside, items[i].words)) found = &items[i];
    }
    while (!ended(p)) {
        if (common(p)) continue;
        if (word(p, "track")) {
            if (!number(p, &parms.dwTrack)) return MCIERR_BAD_INTEGER;
            p->flags |= MCI_TRACK;
            continue;
        }
        if (found) return MCIERR_UNRECOGNIZED_KEYWORD;
        if (word(p, "start position")) p->flags |= MCI_STATUS_START, found = &items[3];
        for (size_t i = 0; i < sizeof items / sizeof *items && !found; ++i) if (word(p, items[i].words)) found = &items[i];
        if (!found) return p->bad ? MCIERR_NO_CLOSING_QUOTE : MCIERR_UNRECOGNIZED_KEYWORD;
    }
    if (!found) return MCIERR_MISSING_PARAMETER;
    parms.dwItem = found->item;
    p->flags |= MCI_STATUS_ITEM;
    if (found->item == MCI_DGV_STATUS_FRAME_RATE && found->words[0] == 'n') p->flags |= MCI_DGV_STATUS_NOMINAL;
    MCIERROR error = send(p, MCI_STATUS, &parms);
    if (error || !p->out || !p->size) return error;
    const DWORD value = (DWORD)parms.dwReturn;
    const char *text = NULL;
    switch (found->kind) {
    case OUT_MODE: text = name_of(modes, value); break;
    case OUT_BOOL: text = value ? "true" : "false"; break;
    case OUT_ON: text = value ? "on" : "off"; break;
    case OUT_FORMAT: text = value == MCI_FORMAT_MILLISECONDS ? "milliseconds" : name_of(formats, value); break;
    case OUT_TRACK: text = value == MCI_CDA_TRACK_AUDIO ? "audio" : "other"; break;
    case OUT_DIVISION: text = name_of(divisions, value); break;
    case OUT_CLOCK: text = name_of(clocks, value); break;
    case OUT_PORT: text = value == MCI_SEQ_MAPPER ? "mapper" : value == MCI_SEQ_NONE ? "none" : NULL; break;
    case OUT_TAG: text = value == WAVE_FORMAT_PCM ? "pcm" : NULL; break;
    case OUT_WINDOW: if (mci_number_of) parms.dwReturn = mci_number_of((HWND)(uintptr_t)parms.dwReturn); break;
    case OUT_PLACE:
    case OUT_LENGTH: {
        MCI_STATUS_PARMS format = {.dwItem = MCI_STATUS_TIME_FORMAT};
        mciSendCommandA(p->id, MCI_STATUS, MCI_STATUS_ITEM, (DWORD_PTR)(uintptr_t)&format);
        return place_text(p->out, p->size, (DWORD)format.dwReturn, value, found->kind == OUT_LENGTH), MCIERR_SUCCESS;
    }
    default: break;
    }
    if (text) snprintf(p->out, p->size, "%s", text);
    else snprintf(p->out, p->size, "%llu", (unsigned long long)parms.dwReturn);
    return MCIERR_SUCCESS;
}

static MCIERROR info(Parser *p)
{
    MCI_INFO_PARMSA parms = {.lpstrReturn = p->out, .dwRetSize = p->size};
    while (!ended(p)) {
        if (common(p)) continue;
        if (word(p, "product")) p->flags |= MCI_INFO_PRODUCT;
        else if (word(p, "file")) p->flags |= MCI_INFO_FILE;
        else return MCIERR_UNRECOGNIZED_KEYWORD;
    }
    return send(p, MCI_INFO, &parms);
}

static MCIERROR capability(Parser *p)
{
    static const Name names[] = {
        {"can record", MCI_GETDEVCAPS_CAN_RECORD}, {"has audio", MCI_GETDEVCAPS_HAS_AUDIO}, {"has video", MCI_GETDEVCAPS_HAS_VIDEO},
        {"device type", MCI_GETDEVCAPS_DEVICE_TYPE}, {"uses files", MCI_GETDEVCAPS_USES_FILES}, {"compound device", MCI_GETDEVCAPS_COMPOUND_DEVICE},
        {"can eject", MCI_GETDEVCAPS_CAN_EJECT}, {"can play", MCI_GETDEVCAPS_CAN_PLAY}, {"can save", MCI_GETDEVCAPS_CAN_SAVE},
        {"inputs", MCI_WAVE_GETDEVCAPS_INPUTS}, {"outputs", MCI_WAVE_GETDEVCAPS_OUTPUTS}, {0}};
    static const Name types[] = {{"waveaudio", MCI_DEVTYPE_WAVEFORM_AUDIO}, {"sequencer", MCI_DEVTYPE_SEQUENCER}, {"cdaudio", MCI_DEVTYPE_CD_AUDIO}, {"digitalvideo", MCI_DEVTYPE_DIGITAL_VIDEO}, {0}};
    MCI_GETDEVCAPS_PARMS parms = {0};
    const Name *name = NULL;
    while (!ended(p)) {
        if (common(p)) continue;
        if (name || !(name = name_in(p, names))) return MCIERR_UNRECOGNIZED_KEYWORD;
    }
    if (!name) return MCIERR_MISSING_PARAMETER;
    parms.dwItem = name->value;
    p->flags |= MCI_GETDEVCAPS_ITEM;
    const MCIERROR error = send(p, MCI_GETDEVCAPS, &parms);
    if (error || !p->out || !p->size) return error;
    if (name->value == MCI_GETDEVCAPS_DEVICE_TYPE) snprintf(p->out, p->size, "%s", name_of(types, parms.dwReturn));
    else if (name->value >= MCI_WAVE_GETDEVCAPS_INPUTS) snprintf(p->out, p->size, "%lu", (unsigned long)parms.dwReturn);
    else snprintf(p->out, p->size, "%s", parms.dwReturn ? "true" : "false");
    return MCIERR_SUCCESS;
}

/* -- Setting. Several can stand in one command. */

static bool on_or_off(Parser *p)
{
    if (word(p, "on")) return p->flags |= MCI_SET_ON, true;
    if (word(p, "off")) return p->flags |= MCI_SET_OFF, true;
    return false;
}

static MCIERROR set(Parser *p)
{
    /* The blocks of the devices begin alike and go on differently, so each kind of setting is a command of its own. */
    MCI_SET_PARMS plain = {0};
    MCI_WAVE_SET_PARMS wave = {0};
    MCI_SEQ_SET_PARMS song = {0};
    MCI_DGV_SET_PARMS film = {0};
    DWORD_PTR waves = 0, songs = 0, films = 0, plains = 0;
    DWORD value = 0;
    bool channel = false;
    while (!ended(p)) {
        if (common(p)) continue;
        if (word(p, "time format")) {
            const Name *format = name_in(p, formats);
            if (!format) return MCIERR_BAD_TIME_FORMAT;
            plain.dwTimeFormat = format->value, plains |= MCI_SET_TIME_FORMAT;
        } else if (word(p, "audio")) {
            const DWORD_PTR kept = p->flags;
            p->flags = 0;
            for (bool more = true; more;) {
                if (word(p, "all")) plain.dwAudio = MCI_SET_AUDIO_ALL, channel = true;
                else if (word(p, "left")) plain.dwAudio = MCI_SET_AUDIO_LEFT, channel = true;
                else if (word(p, "right")) plain.dwAudio = MCI_SET_AUDIO_RIGHT, channel = true;
                else more = on_or_off(p);
            }
            const DWORD_PTR on = p->flags;
            p->flags = kept;
            if (on != MCI_SET_ON && on != MCI_SET_OFF) return MCIERR_MISSING_PARAMETER;
            (void)channel; /* without one it is all */
            plains |= MCI_SET_AUDIO | on;
        } else if (word(p, "door open")) plains |= MCI_SET_DOOR_OPEN;
        else if (word(p, "door closed")) plains |= MCI_SET_DOOR_CLOSED;
        else if (word(p, "video on")) films |= MCI_SET_VIDEO | MCI_SET_ON;
        else if (word(p, "video off")) films |= MCI_SET_VIDEO | MCI_SET_OFF;
        else if (word(p, "seek exactly on")) films |= MCI_DGV_SET_SEEK_EXACTLY | MCI_SET_ON;
        else if (word(p, "seek exactly off")) films |= MCI_DGV_SET_SEEK_EXACTLY | MCI_SET_OFF;
        else if (word(p, "speed")) {
            if (!number(p, &film.dwSpeed)) return MCIERR_BAD_INTEGER;
            films |= MCI_DGV_SET_SPEED;
        } else if (word(p, "format tag")) {
            if (word(p, "pcm")) value = WAVE_FORMAT_PCM;
            else if (!number(p, &value)) return MCIERR_BAD_INTEGER;
            wave.wFormatTag = (WORD)value, waves |= MCI_WAVE_SET_FORMATTAG;
        } else if (word(p, "any input") || word(p, "any output")) {
        } else if (word(p, "tempo")) {
            if (!number(p, &song.dwTempo)) return MCIERR_BAD_INTEGER;
            songs |= MCI_SEQ_SET_TEMPO;
        } else if (word(p, "offset")) {
            if (!number(p, &song.dwOffset)) return MCIERR_BAD_INTEGER;
            songs |= MCI_SEQ_SET_OFFSET;
        } else if (word(p, "port")) {
            if (word(p, "mapper")) song.dwPort = MCI_SEQ_MAPPER;
            else if (word(p, "none")) song.dwPort = MCI_SEQ_NONE;
            else if (!number(p, &song.dwPort)) return MCIERR_BAD_INTEGER;
            songs |= MCI_SEQ_SET_PORT;
        } else if (word(p, "master midi") || word(p, "master none") || word(p, "master smpte") || word(p, "slave file") || word(p, "slave midi") || word(p, "slave none") || word(p, "slave smpte")) {
            return MCIERR_UNSUPPORTED_FUNCTION;
        } else {
            static const Name numbers[] = {{"alignment", MCI_WAVE_SET_BLOCKALIGN}, {"bitspersample", MCI_WAVE_SET_BITSPERSAMPLE}, {"bytespersec", MCI_WAVE_SET_AVGBYTESPERSEC},
                                           {"channels", MCI_WAVE_SET_CHANNELS}, {"samplespersec", MCI_WAVE_SET_SAMPLESPERSEC}, {"input", MCI_WAVE_INPUT}, {"output", MCI_WAVE_OUTPUT}, {0}};
            const Name *which = name_in(p, numbers);
            if (!which) return MCIERR_UNRECOGNIZED_KEYWORD;
            if (!number(p, &value)) return MCIERR_BAD_INTEGER;
            waves |= which->value;
            switch (which->value) {
            case MCI_WAVE_SET_BLOCKALIGN: wave.nBlockAlign = (WORD)value; break;
            case MCI_WAVE_SET_BITSPERSAMPLE: wave.wBitsPerSample = (WORD)value; break;
            case MCI_WAVE_SET_AVGBYTESPERSEC: wave.nAvgBytesPerSec = value; break;
            case MCI_WAVE_SET_CHANNELS: wave.nChannels = (WORD)value; break;
            case MCI_WAVE_SET_SAMPLESPERSEC: wave.nSamplesPerSec = value; break;
            case MCI_WAVE_INPUT: wave.wInput = value; break;
            default: wave.wOutput = value; break;
            }
        }
    }
    if (p->bad) return MCIERR_NO_CLOSING_QUOTE;
    if (!(plains | waves | songs | films)) return MCIERR_MISSING_PARAMETER;
    const DWORD_PTR given = p->flags;
    MCIERROR error = MCIERR_SUCCESS;
    const struct { DWORD_PTR flags; void *parms; } parts[] = {{plains, &plain}, {waves, &wave}, {songs, &song}, {films, &film}};
    for (size_t i = 0, left = !!plains + !!waves + !!songs + !!films; i < 4 && !error; ++i) {
        if (!parts[i].flags) continue;
        p->flags = parts[i].flags | (--left ? given & ~(DWORD_PTR)MCI_NOTIFY : given); /* one notice, after the last */
        error = send(p, MCI_SET, parts[i].parms);
    }
    return error;
}

static MCIERROR set_audio(Parser *p)
{
    MCI_DGV_SETAUDIO_PARMSA parms = {0};
    while (!ended(p)) {
        if (common(p) || on_or_off(p)) continue;
        if (word(p, "left")) p->flags |= MCI_DGV_SETAUDIO_LEFT;
        else if (word(p, "right")) p->flags |= MCI_DGV_SETAUDIO_RIGHT;
        else if (!word(p, "volume to") && !word(p, "volume")) return MCIERR_UNRECOGNIZED_KEYWORD;
        else if (!number(p, &parms.dwValue)) return MCIERR_BAD_INTEGER;
        else parms.dwItem = MCI_DGV_SETAUDIO_VOLUME, p->flags |= MCI_DGV_SETAUDIO_ITEM | MCI_DGV_SETAUDIO_VALUE;
    }
    return send(p, MCI_SETAUDIO, &parms);
}

static MCIERROR set_video(Parser *p)
{
    MCI_DGV_SETVIDEO_PARMSA parms = {0};
    while (!ended(p)) if (!common(p) && !on_or_off(p)) return MCIERR_UNRECOGNIZED_KEYWORD;
    return send(p, MCI_SETVIDEO, &parms);
}

/* -- Windows and pictures */

static bool rectangle(Parser *p, RECT *r)
{
    DWORD v[4];
    for (int i = 0; i < 4; ++i) if (!number(p, &v[i])) return false;
    return *r = (RECT){(LONG)v[0], (LONG)v[1], (LONG)v[2], (LONG)v[3]}, true;
}

static MCIERROR put(Parser *p, bool where)
{
    MCI_DGV_RECT_PARMS parms = {0};
    static const Name names[] = {{"destination", MCI_DGV_PUT_DESTINATION}, {"source", MCI_DGV_PUT_SOURCE}, {"window client", MCI_DGV_PUT_CLIENT | MCI_DGV_PUT_WINDOW},
                                 {"window", MCI_DGV_PUT_WINDOW}, {"frame", MCI_DGV_PUT_FRAME}, {"video", MCI_DGV_PUT_VIDEO}, {0}};
    while (!ended(p)) {
        if (common(p)) continue;
        const Name *name = name_in(p, names);
        if (name) p->flags |= name->value;
        else if (where && word(p, "max")) p->flags |= MCI_DGV_WHERE_MAX;
        else if (where || !word(p, "at")) return MCIERR_UNRECOGNIZED_KEYWORD;
        else if (!rectangle(p, &parms.rc)) return MCIERR_BAD_INTEGER;
        else p->flags |= MCI_DGV_RECT;
    }
    if (where && p->flags & MCI_DGV_PUT_CLIENT) p->flags &= ~(DWORD_PTR)MCI_DGV_PUT_CLIENT; /* that bit is "max" in this command */
    const MCIERROR error = send(p, where ? MCI_WHERE : MCI_PUT, &parms);
    if (!error && where && p->out && p->size)
        snprintf(p->out, p->size, "%d %d %d %d", (int)parms.rc.left, (int)parms.rc.top, (int)parms.rc.right, (int)parms.rc.bottom);
    return error;
}

static MCIERROR window(Parser *p)
{
    MCI_DGV_WINDOW_PARMSA parms = {0};
    static const Name states[] = {{"hide", SW_HIDE}, {"iconic", SW_MINIMIZE}, {"minimized", SW_MINIMIZE}, {"minimize", SW_MINIMIZE}, {"maximized", SW_SHOWMAXIMIZED}, {"min noactive", SW_SHOWMINNOACTIVE},
                                  {"no action", SW_SHOWNA}, {"na", SW_SHOWNA}, {"noactivate", SW_SHOWNOACTIVATE}, {"normal", SW_SHOWNORMAL}, {"restore", SW_RESTORE}, {"show", SW_SHOW}, {0}};
    char text[MAX_PATH];
    while (!ended(p)) {
        if (common(p) || word(p, "stretch") || word(p, "fixed")) continue;
        if (word(p, "handle")) {
            if (!word(p, "default") && !window_number(p, &parms.hWnd)) return MCIERR_BAD_INTEGER;
            p->flags |= MCI_DGV_WINDOW_HWND;
        } else if (word(p, "state") || word(p, "show")) {
            const Name *state = name_in(p, states);
            if (!state) return MCIERR_UNRECOGNIZED_KEYWORD;
            parms.nCmdShow = state->value, p->flags |= MCI_DGV_WINDOW_STATE;
        } else if (word(p, "text")) {
            if (!token(p, text, sizeof text)) return MCIERR_MISSING_STRING_ARGUMENT;
            parms.lpstrText = text, p->flags |= MCI_DGV_WINDOW_TEXT;
        } else return MCIERR_UNRECOGNIZED_KEYWORD;
    }
    return send(p, MCI_WINDOW, &parms);
}

/* -- Files and the rest */

static MCIERROR save(Parser *p)
{
    MCI_SAVE_PARMSA parms = {0};
    char file[1024] = "";
    while (!ended(p)) {
        if (common(p)) continue;
        if (file[0]) return MCIERR_EXTRA_CHARACTERS;
        if (!token(p, file, sizeof file)) break;
        parms.lpfilename = file;
    }
    return send(p, MCI_SAVE, &parms);
}

static MCIERROR system_info(Parser *p, const char *device)
{
    static const Name types[] = {{"waveaudio", MCI_DEVTYPE_WAVEFORM_AUDIO}, {"sequencer", MCI_DEVTYPE_SEQUENCER}, {"cdaudio", MCI_DEVTYPE_CD_AUDIO}, {"avivideo", MCI_DEVTYPE_DIGITAL_VIDEO},
                                 {"mpegvideo", MCI_DEVTYPE_DIGITAL_VIDEO}, {"digitalvideo", MCI_DEVTYPE_DIGITAL_VIDEO}, {0}};
    MCI_SYSINFO_PARMSA parms = {0};
    DWORD count = 0;
    Parser name = {.at = device};
    p->id = strcasecmp(device, "all") ? 0 : MCI_ALL_DEVICE_ID;
    if (!p->id) {
        const Name *type = name_in(&name, types);
        if (!type) return MCIERR_INVALID_DEVICE_NAME;
        parms.wDeviceType = type->value;
    }
    while (!ended(p)) {
        if (common(p)) continue;
        if (word(p, "quantity")) p->flags |= MCI_SYSINFO_QUANTITY;
        else if (word(p, "open")) p->flags |= MCI_SYSINFO_OPEN;
        else if (word(p, "installname")) p->flags |= MCI_SYSINFO_INSTALLNAME, parms.dwNumber = 1;
        else if (word(p, "name")) {
            if (!number(p, &parms.dwNumber)) return MCIERR_BAD_INTEGER;
            p->flags |= MCI_SYSINFO_NAME;
        } else return MCIERR_UNRECOGNIZED_KEYWORD;
    }
    const bool counts = (p->flags & MCI_SYSINFO_QUANTITY) != 0;
    parms.lpstrReturn = counts ? (LPSTR)&count : p->out;
    parms.dwRetSize = counts ? sizeof count : p->size;
    const MCIERROR error = send(p, MCI_SYSINFO, &parms);
    if (!error && counts && p->out && p->size) snprintf(p->out, p->size, "%lu", (unsigned long)count);
    return error;
}

MCIERROR WINAPI mciSendStringA(LPCSTR command, LPSTR out, UINT size, HWND callback)
{
    if (out && size) out[0] = 0;
    if (!command) return MCIERR_MISSING_COMMAND_STRING;
    Parser p = {.at = command, .callback = (DWORD_PTR)(uintptr_t)callback, .out = out, .size = size};
    char name[1024];
    enum { CLOSE = 1, PLAY, STOP, PAUSE, RESUME, SEEK, STATUS, SET, INFO, BREAK, CAPABILITY, RECORD, SAVE, ERASE, CUE, STEP, SETAUDIO, SETVIDEO, PUT, WHERE, WINDOW, UPDATE, REALIZE, SYSINFO };
    static const Name verbs[] = {
        {"close", CLOSE}, {"play", PLAY}, {"stop", STOP}, {"pause", PAUSE}, {"resume", RESUME}, {"seek", SEEK}, {"status", STATUS}, {"set", SET}, {"info", INFO},
        {"break", BREAK}, {"capability", CAPABILITY}, {"record", RECORD}, {"save", SAVE}, {"delete", ERASE}, {"cue", CUE}, {"step", STEP}, {"setaudio", SETAUDIO},
        {"setvideo", SETVIDEO}, {"put", PUT}, {"where", WHERE}, {"window", WINDOW}, {"update", UPDATE}, {"realize", REALIZE}, {"sysinfo", SYSINFO}, {0}};
    if (ended(&p)) return MCIERR_MISSING_COMMAND_STRING;
    if (word(&p, "open")) return open_it(&p);
    const Name *verb = name_in(&p, verbs);
    if (!verb) return mci_log("command \"%s\" is not known", command), MCIERR_UNRECOGNIZED_COMMAND;
    if (!token(&p, name, sizeof name)) return p.bad ? MCIERR_NO_CLOSING_QUOTE : MCIERR_MISSING_DEVICE_NAME;
    if (verb->value == SYSINFO) return system_info(&p, name);
    p.id = mciGetDeviceIDA(name);
    if (p.id == MCI_ALL_DEVICE_ID) {
        if (verb->value != CLOSE) return MCIERR_CANNOT_USE_ALL;
        return simple(&p, MCI_CLOSE);
    }
    /* A device or file that is not open is opened for the one command, and closed after it. */
    bool by_itself = false;
    if (!p.id && verb->value != CLOSE) {
        MCI_OPEN_PARMSA parms = {.lpstrDeviceType = name};
        if (strstr(p.at, "notify") && verb->value != PLAY) return MCIERR_NOTIFY_ON_AUTO_OPEN;
        const MCIERROR error = mciSendCommandA(0, MCI_OPEN, MCI_OPEN_TYPE, (DWORD_PTR)(uintptr_t)&parms);
        if (error) return error == MCIERR_DEVICE_TYPE_REQUIRED || error == MCIERR_EXTENSION_NOT_FOUND ? MCIERR_INVALID_DEVICE_NAME : error;
        p.id = parms.wDeviceID;
        by_itself = true;
    }
    if (!p.id) return MCIERR_INVALID_DEVICE_NAME;
    const MCIDEVICEID id = p.id;
    MCIERROR error = MCIERR_UNSUPPORTED_FUNCTION;
    switch (verb->value) {
    case CLOSE: return simple(&p, MCI_CLOSE);
    case STOP: error = simple(&p, MCI_STOP); break;
    case PAUSE: error = simple(&p, MCI_PAUSE); break;
    case RESUME: error = simple(&p, MCI_RESUME); break;
    case UPDATE: error = simple(&p, MCI_UPDATE); break;
    case REALIZE: error = simple(&p, MCI_REALIZE); break;
    case PLAY: error = play(&p); break;
    case SEEK: error = seek(&p); break;
    case STATUS: error = status(&p); break;
    case SET: error = set(&p); break;
    case INFO: error = info(&p); break;
    case CAPABILITY: error = capability(&p); break;
    case RECORD: error = record(&p); break;
    case SAVE: error = save(&p); break;
    case ERASE: error = erase(&p); break;
    case CUE: error = cue(&p); break;
    case STEP: error = step(&p); break;
    case SETAUDIO: error = set_audio(&p); break;
    case SETVIDEO: error = set_video(&p); break;
    case PUT: error = put(&p, false); break;
    case WHERE: error = put(&p, true); break;
    case WINDOW: error = window(&p); break;
    case BREAK: { /* "on <key>" or "off" */
        MCI_BREAK_PARMS parms = {0};
        error = send(&p, MCI_BREAK, &parms);
        break;
    }
    default: break;
    }
    if (by_itself && !error && verb->value == PLAY) mci_closes_itself(id);
    else if (by_itself) mciSendCommandA(id, MCI_CLOSE, 0, 0);
    if (error) mci_log("\"%s\": %u", command, (unsigned)error);
    return error;
}
