/* MCI command strings: parses "open", "play", "status" and the rest into mciSendCommandA calls.
 * The grammar follows Microsoft's MCI command string documentation; numbers and keywords are
 * case-insensitive and quoted names keep spaces. */
#include "internal.h"

#include <mmsystem.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define MCIERR_SUCCESS 0u

typedef struct Parser {
    const char *at;
    bool bad;
} Parser;

static void string_log(const char *format, ...) __attribute__((format(printf, 1, 2)));
static void string_log(const char *format, ...)
{
    if (!getenv("GUEST_TRACE")) return;
    va_list args;
    va_start(args, format);
    fprintf(stderr, "mci: ");
    vfprintf(stderr, format, args);
    fprintf(stderr, "\n");
    va_end(args);
}

static bool token(Parser *p, char *out, size_t size)
{
    const char *at = p->at;
    while (*at == ' ' || *at == '\t' || *at == '\r' || *at == '\n') ++at;
    if (!*at) {
        p->at = at;
        out[0] = 0;
        return false;
    }
    size_t length = 0;
    if (*at == '"') {
        ++at;
        while (*at && *at != '"') {
            if (length + 1 < size) out[length++] = *at;
            ++at;
        }
        if (*at != '"') {
            p->bad = true;
            out[0] = 0;
            return false;
        }
        ++at;
    } else {
        while (*at && *at != ' ' && *at != '\t' && *at != '\r' && *at != '\n') {
            if (length + 1 < size) out[length++] = *at;
            ++at;
        }
    }
    out[length] = 0;
    p->at = at;
    return true;
}

static bool number(const char *text, DWORD *value)
{
    if (!text || !*text) return false;
    char *end = NULL;
    unsigned long parsed = strtoul(text, &end, 10);
    if (!end || *end || parsed > 0xffffffffu) return false;
    *value = (DWORD)parsed;
    return true;
}

static bool parse_transport_flags(Parser *parser, DWORD_PTR *flags)
{
    char word[64];
    while (token(parser, word, sizeof word)) {
        if (!strcasecmp(word, "wait")) *flags |= MCI_WAIT;
        else if (!strcasecmp(word, "notify")) *flags |= MCI_NOTIFY;
        else return false;
    }
    return true;
}

static MCIERROR mci_string_open(Parser *parser, HWND callback)
{
    char element[1024] = "", type[64] = "", alias[64] = "", word[64];
    bool have_type = false, have_alias = false;
    DWORD_PTR flags = MCI_OPEN_ELEMENT;
    while (token(parser, word, sizeof word)) {
        if (!strcasecmp(word, "type")) {
            if (!token(parser, type, sizeof type)) return MCIERR_MISSING_STRING_ARGUMENT;
            have_type = true, flags |= MCI_OPEN_TYPE;
        } else if (!strcasecmp(word, "alias")) {
            if (!token(parser, alias, sizeof alias)) return MCIERR_MISSING_STRING_ARGUMENT;
            have_alias = true, flags |= MCI_OPEN_ALIAS;
        } else if (!strcasecmp(word, "shareable")) {
            flags |= MCI_OPEN_SHAREABLE;
        } else if (!strcasecmp(word, "wait")) {
            flags |= MCI_WAIT;
        } else if (!strcasecmp(word, "notify")) {
            flags |= MCI_NOTIFY;
        } else if (!element[0]) {
            snprintf(element, sizeof element, "%s", word);
        } else {
            return MCIERR_UNRECOGNIZED_KEYWORD;
        }
    }
    if (parser->bad) return MCIERR_NO_CLOSING_QUOTE;
    if (!element[0]) return MCIERR_FILENAME_REQUIRED;
    MCI_OPEN_PARMSA parms = {0};
    parms.dwCallback = (DWORD_PTR)(uintptr_t)callback;
    parms.lpstrDeviceType = have_type ? type : NULL;
    parms.lpstrElementName = element;
    parms.lpstrAlias = have_alias ? alias : NULL;
    return mciSendCommandA(0, MCI_OPEN, flags, (DWORD_PTR)(uintptr_t)&parms);
}

MCIERROR WINAPI mciSendStringA(LPCSTR command, LPSTR out, UINT size, HWND callback)
{
    if (out && size) out[0] = 0;
    if (!command || !*command) return MCIERR_MISSING_COMMAND_STRING;
    Parser parser = {command, false};
    char verb[32];
    if (!token(&parser, verb, sizeof verb)) return MCIERR_MISSING_COMMAND_STRING;
    if (!strcasecmp(verb, "open")) return mci_string_open(&parser, callback);
    static const char *const verbs[] = {"close", "play", "stop", "pause", "resume", "seek", "status", "set", "info", "break"};
    bool known = false;
    for (size_t i = 0; i < sizeof verbs / sizeof *verbs; ++i) known |= strcasecmp(verb, verbs[i]) == 0;
    if (!known) {
        string_log("string command \"%s\" is not supported", verb);
        return MCIERR_UNRECOGNIZED_COMMAND;
    }
    char name[64];
    if (!token(&parser, name, sizeof name)) {
        if (strcasecmp(verb, "close") == 0) return MCIERR_MISSING_DEVICE_NAME;
        return MCIERR_MISSING_PARAMETER;
    }
    if (parser.bad) return MCIERR_NO_CLOSING_QUOTE;
    if (!strcasecmp(verb, "close") && !strcasecmp(name, "all")) {
        DWORD_PTR flags = 0;
        if (!parse_transport_flags(&parser, &flags)) return MCIERR_UNRECOGNIZED_KEYWORD;
        if (parser.bad) return MCIERR_NO_CLOSING_QUOTE;
        MCI_GENERIC_PARMS parms = {(DWORD_PTR)(uintptr_t)callback};
        return mciSendCommandA(MCI_ALL_DEVICE_ID, MCI_CLOSE, flags, (DWORD_PTR)(uintptr_t)&parms);
    }
    MCIDEVICEID id = mciGetDeviceIDA(name);
    if (!id) return MCIERR_INVALID_DEVICE_NAME;
    if (!strcasecmp(verb, "close") || !strcasecmp(verb, "stop") || !strcasecmp(verb, "pause") || !strcasecmp(verb, "resume")) {
        UINT message = !strcasecmp(verb, "close") ? MCI_CLOSE : !strcasecmp(verb, "stop") ? MCI_STOP
                       : !strcasecmp(verb, "pause") ? MCI_PAUSE : MCI_RESUME;
        DWORD_PTR flags = 0;
        if (!parse_transport_flags(&parser, &flags)) return MCIERR_UNRECOGNIZED_KEYWORD;
        if (parser.bad) return MCIERR_NO_CLOSING_QUOTE;
        MCI_GENERIC_PARMS parms = {(DWORD_PTR)(uintptr_t)callback};
        return mciSendCommandA(id, message, flags, (DWORD_PTR)(uintptr_t)&parms);
    }
    if (!strcasecmp(verb, "play")) {
        DWORD_PTR flags = 0;
        MCI_PLAY_PARMS parms = {0};
        parms.dwCallback = (DWORD_PTR)(uintptr_t)callback;
        while (token(&parser, name, sizeof name)) {
            if (!strcasecmp(name, "from")) {
                if (!token(&parser, name, sizeof name) || !number(name, &parms.dwFrom)) return MCIERR_BAD_INTEGER;
                flags |= MCI_FROM;
            } else if (!strcasecmp(name, "to")) {
                if (!token(&parser, name, sizeof name) || !number(name, &parms.dwTo)) return MCIERR_BAD_INTEGER;
                flags |= MCI_TO;
            } else if (!strcasecmp(name, "wait")) {
                flags |= MCI_WAIT;
            } else if (!strcasecmp(name, "notify")) {
                flags |= MCI_NOTIFY;
            } else {
                return MCIERR_UNRECOGNIZED_KEYWORD;
            }
        }
        if (parser.bad) return MCIERR_NO_CLOSING_QUOTE;
        return mciSendCommandA(id, MCI_PLAY, flags, (DWORD_PTR)(uintptr_t)&parms);
    }
    if (!strcasecmp(verb, "seek")) {
        DWORD_PTR flags = 0;
        MCI_SEEK_PARMS parms = {0};
        parms.dwCallback = (DWORD_PTR)(uintptr_t)callback;
        while (token(&parser, name, sizeof name)) {
            if (!strcasecmp(name, "to")) {
                if (!token(&parser, name, sizeof name)) return MCIERR_MISSING_PARAMETER;
                if (!strcasecmp(name, "start")) flags |= MCI_SEEK_TO_START;
                else if (!strcasecmp(name, "end")) flags |= MCI_SEEK_TO_END;
                else if (!number(name, &parms.dwTo)) return MCIERR_BAD_INTEGER;
                else flags |= MCI_TO;
            } else if (!strcasecmp(name, "wait")) {
                flags |= MCI_WAIT;
            } else if (!strcasecmp(name, "notify")) {
                flags |= MCI_NOTIFY;
            } else {
                return MCIERR_UNRECOGNIZED_KEYWORD;
            }
        }
        if (parser.bad) return MCIERR_NO_CLOSING_QUOTE;
        if (!(flags & (MCI_SEEK_TO_START | MCI_SEEK_TO_END | MCI_TO))) return MCIERR_MISSING_PARAMETER;
        return mciSendCommandA(id, MCI_SEEK, flags, (DWORD_PTR)(uintptr_t)&parms);
    }
    if (!strcasecmp(verb, "status")) {
        char item[64], second[64];
        if (!token(&parser, item, sizeof item)) return MCIERR_MISSING_PARAMETER;
        DWORD dwItem = 0;
        if (!strcasecmp(item, "mode")) dwItem = MCI_STATUS_MODE;
        else if (!strcasecmp(item, "length")) dwItem = MCI_STATUS_LENGTH;
        else if (!strcasecmp(item, "position")) dwItem = MCI_STATUS_POSITION;
        else if (!strcasecmp(item, "ready")) dwItem = MCI_STATUS_READY;
        else if (!strcasecmp(item, "current track")) dwItem = MCI_STATUS_CURRENT_TRACK;
        else if (!strcasecmp(item, "number of tracks")) dwItem = MCI_STATUS_NUMBER_OF_TRACKS;
        else if (!strcasecmp(item, "media present")) dwItem = MCI_STATUS_MEDIA_PRESENT;
        else if (!strcasecmp(item, "time") && token(&parser, second, sizeof second) && !strcasecmp(second, "format")) dwItem = MCI_STATUS_TIME_FORMAT;
        else if (!strcasecmp(item, "format tag")) dwItem = MCI_WAVE_STATUS_FORMATTAG;
        else if (!strcasecmp(item, "channels")) dwItem = MCI_WAVE_STATUS_CHANNELS;
        else if (!strcasecmp(item, "bitspersample") || !strcasecmp(item, "bits per sample")) dwItem = MCI_WAVE_STATUS_BITSPERSAMPLE;
        else if (!strcasecmp(item, "samplespersec")) dwItem = MCI_WAVE_STATUS_SAMPLESPERSEC;
        else if (!strcasecmp(item, "bytespersec")) dwItem = MCI_WAVE_STATUS_AVGBYTESPERSEC;
        else if (!strcasecmp(item, "alignment")) dwItem = MCI_WAVE_STATUS_BLOCKALIGN;
        else return MCIERR_UNRECOGNIZED_KEYWORD;
        DWORD_PTR flags = MCI_STATUS_ITEM;
        if (!parse_transport_flags(&parser, &flags)) return MCIERR_UNRECOGNIZED_KEYWORD;
        if (parser.bad) return MCIERR_NO_CLOSING_QUOTE;
        MCI_STATUS_PARMS parms = {0};
        parms.dwCallback = (DWORD_PTR)(uintptr_t)callback;
        parms.dwItem = dwItem;
        MCIERROR error = mciSendCommandA(id, MCI_STATUS, flags, (DWORD_PTR)(uintptr_t)&parms);
        if (error) return error;
        if (out && size) {
            if (dwItem == MCI_STATUS_MODE) {
                const char *mode = parms.dwReturn == MCI_MODE_PLAY ? "playing" : parms.dwReturn == MCI_MODE_PAUSE ? "paused"
                                 : parms.dwReturn == MCI_MODE_STOP ? "stopped" : "not ready";
                snprintf(out, size, "%s", mode);
            } else if (dwItem == MCI_STATUS_READY || dwItem == MCI_STATUS_MEDIA_PRESENT) {
                snprintf(out, size, "%s", parms.dwReturn ? "true" : "false");
            } else {
                snprintf(out, size, "%lu", (unsigned long)parms.dwReturn);
            }
        }
        return MCIERR_SUCCESS;
    }
    if (!strcasecmp(verb, "set")) {
        char word[64];
        MCI_SET_PARMS parms = {0};
        parms.dwCallback = (DWORD_PTR)(uintptr_t)callback;
        DWORD_PTR flags = 0;
        if (!token(&parser, word, sizeof word)) return MCIERR_MISSING_PARAMETER;
        if (!strcasecmp(word, "time")) {
            if (!token(&parser, word, sizeof word) || strcasecmp(word, "format") || !token(&parser, word, sizeof word))
                return MCIERR_UNRECOGNIZED_KEYWORD;
            if (!strcasecmp(word, "ms") || !strcasecmp(word, "milliseconds")) parms.dwTimeFormat = MCI_FORMAT_MILLISECONDS;
            else if (!strcasecmp(word, "bytes")) parms.dwTimeFormat = MCI_FORMAT_BYTES;
            else if (!strcasecmp(word, "samples")) parms.dwTimeFormat = MCI_FORMAT_SAMPLES;
            else return MCIERR_BAD_TIME_FORMAT;
            flags = MCI_SET_TIME_FORMAT;
        } else if (!strcasecmp(word, "audio")) {
            bool on = false, off = false, have_channel = false;
            while (token(&parser, word, sizeof word)) {
                if (!strcasecmp(word, "on")) on = true;
                else if (!strcasecmp(word, "off")) off = true;
                else if (!strcasecmp(word, "all")) parms.dwAudio = MCI_SET_AUDIO_ALL, have_channel = true;
                else if (!strcasecmp(word, "left")) parms.dwAudio = MCI_SET_AUDIO_LEFT, have_channel = true;
                else if (!strcasecmp(word, "right")) parms.dwAudio = MCI_SET_AUDIO_RIGHT, have_channel = true;
                else return MCIERR_UNRECOGNIZED_KEYWORD;
            }
            if (on == off || !have_channel) return MCIERR_MISSING_PARAMETER;
            flags = MCI_SET_AUDIO | (on ? MCI_SET_ON : MCI_SET_OFF);
            return mciSendCommandA(id, MCI_SET, flags, (DWORD_PTR)(uintptr_t)&parms);
        } else {
            return MCIERR_UNRECOGNIZED_KEYWORD;
        }
        if (!parse_transport_flags(&parser, &flags)) return MCIERR_UNRECOGNIZED_KEYWORD;
        if (parser.bad) return MCIERR_NO_CLOSING_QUOTE;
        return mciSendCommandA(id, MCI_SET, flags, (DWORD_PTR)(uintptr_t)&parms);
    }
    if (!strcasecmp(verb, "info")) {
        char word[64];
        DWORD_PTR flags;
        if (!token(&parser, word, sizeof word)) return MCIERR_MISSING_PARAMETER;
        if (!strcasecmp(word, "product")) flags = MCI_INFO_PRODUCT;
        else if (!strcasecmp(word, "file")) flags = MCI_INFO_FILE;
        else return MCIERR_UNRECOGNIZED_KEYWORD;
        if (!parse_transport_flags(&parser, &flags)) return MCIERR_UNRECOGNIZED_KEYWORD;
        if (parser.bad) return MCIERR_NO_CLOSING_QUOTE;
        MCI_INFO_PARMSA parms = {0};
        parms.dwCallback = (DWORD_PTR)(uintptr_t)callback;
        parms.lpstrReturn = out;
        parms.dwRetSize = size;
        return mciSendCommandA(id, MCI_INFO, flags, (DWORD_PTR)(uintptr_t)&parms);
    }
    if (!strcasecmp(verb, "break")) {
        DWORD_PTR flags = 0;
        if (!parse_transport_flags(&parser, &flags)) return MCIERR_UNRECOGNIZED_KEYWORD;
        MCI_GENERIC_PARMS parms = {(DWORD_PTR)(uintptr_t)callback};
        return mciSendCommandA(id, MCI_BREAK, flags, (DWORD_PTR)(uintptr_t)&parms);
    }
    string_log("string command \"%s\" is not supported", verb);
    return MCIERR_UNRECOGNIZED_COMMAND;
}
