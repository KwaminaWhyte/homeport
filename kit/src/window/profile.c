/* The .INI calls. Files named without a folder go to Application Support/<program>, where Windows used its own folder. */
#include "kit.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

static bool profile_path(const char *name, char *out, size_t size)
{
    const char *home = getenv("HOME");
    if (!home || !*home || strpbrk(name, "/\\")) return false;
    snprintf(out, size, "%s/Library/Application Support/%s", home, kit_program_name);
    mkdir(out, 0700);
    int length = snprintf(out, size, "%s/Library/Application Support/%s/%s", home, kit_program_name, name);
    return length > 0 && (size_t)length < size;
}

static char *trim(char *text)
{
    text += strspn(text, " \t");
    text[strcspn(text, "\r\n")] = 0;
    return text;
}

static bool is_section(const char *line, const char *section)
{
    size_t length = strlen(section);
    return line[0] == '[' && !strncasecmp(line + 1, section, length) && line[1 + length] == ']';
}

static char *value_of(char *line, const char *key)
{
    size_t length = strlen(key);
    return !strncasecmp(line, key, length) && line[length] == '=' ? line + length + 1 : NULL;
}

DWORD WINAPI GetPrivateProfileStringA(LPCSTR section, LPCSTR key, LPCSTR fallback, LPSTR out, DWORD size, LPCSTR name)
{
    char path[1024], line[1024];
    bool inside = false;
    if (!size || !section || !key) return 0;
    snprintf(out, size, "%s", fallback ? fallback : "");
    FILE *file = profile_path(name, path, sizeof path) ? fopen(path, "r") : NULL;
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

BOOL WINAPI WritePrivateProfileStringA(LPCSTR section, LPCSTR key, LPCSTR value, LPCSTR name)
{
    char path[1024], temporary[1040], line[1024], copy[1024];
    if (!section || !key || !value || !profile_path(name, path, sizeof path)) return FALSE;
    snprintf(temporary, sizeof temporary, "%s.tmp", path);
    FILE *in = fopen(path, "r"), *out = fopen(temporary, "w");
    if (!out) {
        if (in) fclose(in);
        return FALSE;
    }
    bool inside = false, written = false;
    while (in && fgets(line, sizeof line, in)) {
        strcpy(copy, line);
        char *text = trim(copy);
        if (*text == '[') {
            if (inside && !written) written = fprintf(out, "%s=%s\n", key, value) > 0;
            inside = is_section(text, section);
        } else if (inside && value_of(text, key)) {
            if (!written) written = fprintf(out, "%s=%s\n", key, value) > 0;
            continue;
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
