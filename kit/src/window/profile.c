/* The .INI calls. Files named without a folder go to Application Support/<program>, where Windows used its own folder. */
#include "kit.h"
#include "../platform/posix/internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

static bool profile_path(const char *name, char *out, size_t size)
{
    const char *home = getenv("HOME");
    if (strpbrk(name, "/\\")) return rr95_native_path_for_create(name, out, size);
    if (!home || !*home) return false;
    snprintf(out, size, "%s/Library/Application Support/%s", home, kit_program_name);
    mkdir(out, 0700);
    int length = snprintf(out, size, "%s/Library/Application Support/%s/%s", home, kit_program_name, name);
    return length > 0 && (size_t)length < size;
}

static char *trim(char *text)
{
    text += strspn(text, " \t");
    size_t length = strcspn(text, "\r\n");
    while (length && strchr(" \t", text[length - 1])) --length;
    text[length] = 0;
    return text;
}

static bool is_section(const char *line, const char *section)
{
    size_t length = strlen(section);
    return line[0] == '[' && !strncasecmp(line + 1, section, length) && line[1 + length] == ']';
}

/* The value may have blanks around it, and quotes, which are not given to the program. */
static char *value_of(char *line, const char *key)
{
    size_t length = strlen(key);
    if (strncasecmp(line, key, length)) return NULL;
    line += length, line += strspn(line, " \t");
    if (*line != '=') return NULL;
    line = trim(line + 1), length = strlen(line);
    if (length > 1 && (*line == '"' || *line == '\'') && line[length - 1] == *line) line[length - 1] = 0, ++line;
    return line;
}

/* The names of all sections, or of the keys of one, each ended by a 0, and one more 0. */
static DWORD profile_names(FILE *file, const char *section, char *out, DWORD size)
{
    char line[1024];
    bool inside = false;
    DWORD used = 0;
    out[0] = 0;
    if (size > 1) out[1] = 0;
    while (file && size > 1 && fgets(line, sizeof line, file)) {
        char *text = trim(line);
        size_t length = 0;
        if (*text == '[') {
            inside = section && is_section(text, section);
            if (!section) length = strcspn(++text, "]");
        } else if (inside && *text != ';' && strchr(text, '=')) length = strcspn(text, "=");
        while (length && strchr(" \t", text[length - 1])) --length;
        if (!length) continue;
        size_t room = size - 2 - used;
        if (length >= room) {
            memcpy(out + used, text, room), out[size - 2] = out[size - 1] = 0;
            return size - 2;
        }
        memcpy(out + used, text, length), used += (DWORD)length;
        out[used++] = 0, out[used] = 0;
    }
    return used;
}

DWORD WINAPI GetPrivateProfileStringA(LPCSTR section, LPCSTR key, LPCSTR fallback, LPSTR out, DWORD size, LPCSTR name)
{
    char path[1024], line[1024];
    bool inside = false;
    if (!size || !out) return 0;
    FILE *file = profile_path(name ? name : "win.ini", path, sizeof path) ? fopen(path, "r") : NULL;
    if (!section || !key) {
        DWORD used = profile_names(file, section, out, size);
        if (file) fclose(file);
        return used;
    }
    snprintf(out, size, "%s", fallback ? fallback : "");
    while (file && fgets(line, sizeof line, file)) {
        char *text = trim(line), *value;
        if (*text == '[') inside = is_section(text, section);
        else if (inside && (value = value_of(text, key))) {
            snprintf(out, size, "%s", value);
            break;
        }
    }
    if (file) fclose(file);
    return (DWORD)strlen(out);
}

/* Without a value the key goes, and without a key the whole section. */
BOOL WINAPI WritePrivateProfileStringA(LPCSTR section, LPCSTR key, LPCSTR value, LPCSTR name)
{
    char path[1024], temporary[1040], line[1024], copy[1024];
    if (!section) return TRUE; /* asks for what is kept in memory to be written, and nothing is kept */
    if (!profile_path(name ? name : "win.ini", path, sizeof path)) return FALSE;
    snprintf(temporary, sizeof temporary, "%s.tmp", path);
    FILE *in = fopen(path, "r"), *out = fopen(temporary, "w");
    if (!out) {
        if (in) fclose(in);
        return FALSE;
    }
    bool inside = false, written = !key || !value;
    while (in && fgets(line, sizeof line, in)) {
        strcpy(copy, line);
        char *text = trim(copy);
        if (*text == '[') {
            if (inside && !written) written = fprintf(out, "%s=%s\n", key, value) > 0;
            inside = is_section(text, section);
            if (inside && !key) continue;
        } else if (inside && !key) {
            continue;
        } else if (inside) {
            strcpy(line, text);
            if (value_of(line, key)) {
                if (!written) written = fprintf(out, "%s=%s\n", key, value) > 0;
                continue;
            }
        }
        fprintf(out, "%s\n", text);
    }
    if (!written && !inside) fprintf(out, "[%s]\n", section);
    if (!written) fprintf(out, "%s=%s\n", key, value);
    if (in) fclose(in);
    return !fclose(out) && !rename(temporary, path);
}

static char *profile_narrow(const WCHAR *text)
{
    if (!text) return NULL;
    int needed = WideCharToMultiByte(CP_ACP, 0, text, -1, NULL, 0, NULL, NULL);
    if (needed <= 0) return NULL;
    char *out = malloc((size_t)needed);
    if (!out) return NULL;
    if (!WideCharToMultiByte(CP_ACP, 0, text, -1, out, needed, NULL, NULL)) {
        free(out);
        return NULL;
    }
    return out;
}

static char *profile_file_name(const WCHAR *file)
{
    if (file) return profile_narrow(file);
    char *out = malloc(8);
    if (out) strcpy(out, "win.ini");
    return out;
}

DWORD WINAPI GetPrivateProfileStringW(LPCWSTR section, LPCWSTR key, LPCWSTR fallback, LPWSTR out, DWORD size, LPCWSTR file)
{
    if (!out || !size || !section || !key) return 0;
    char *section_a = profile_narrow(section), *key_a = profile_narrow(key), *fallback_a = profile_narrow(fallback);
    char *file_a = profile_file_name(file);
    DWORD result = 0;
    if (section_a && key_a && file_a) {
        size_t room = (size_t)size < 0x100000 ? (size_t)size * 2 + 2 : 0x200002;
        char *narrow = calloc(room, 1);
        if (narrow) {
            DWORD got = GetPrivateProfileStringA(section_a, key_a, fallback_a ? fallback_a : "", narrow, (DWORD)room, file_a);
            int made = MultiByteToWideChar(CP_ACP, 0, narrow, -1, out, (int)size);
            if (!made) {
                out[0] = 0;
                result = 0;
            } else {
                result = (DWORD)(made - 1);
            }
            (void)got;
            free(narrow);
        } else {
            out[0] = 0;
        }
    } else {
        out[0] = 0;
    }
    free(section_a), free(key_a), free(fallback_a), free(file_a);
    return result;
}

BOOL WINAPI WritePrivateProfileStringW(LPCWSTR section, LPCWSTR key, LPCWSTR value, LPCWSTR file)
{
    if (!section || !key || !value) return FALSE;
    char *section_a = profile_narrow(section), *key_a = profile_narrow(key), *value_a = profile_narrow(value);
    char *file_a = profile_file_name(file);
    BOOL done = section_a && key_a && value_a && file_a &&
                WritePrivateProfileStringA(section_a, key_a, value_a, file_a);
    free(section_a), free(key_a), free(value_a), free(file_a);
    return done;
}

UINT WINAPI GetPrivateProfileIntW(LPCWSTR section, LPCWSTR key, INT fallback, LPCWSTR file)
{
    char *section_a = profile_narrow(section), *key_a = profile_narrow(key);
    char *file_a = profile_file_name(file);
    UINT result = (UINT)fallback;
    if (section_a && key_a && file_a) result = GetPrivateProfileIntA(section_a, key_a, fallback, file_a);
    free(section_a), free(key_a), free(file_a);
    return result;
}
