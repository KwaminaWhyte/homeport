/* FormatMessage: the system's texts, those of a module's message table and a program's own, with what is put in for %1 and the like.
 * Microsoft Learn: "FormatMessage function", "Message Text Files". */
#include "internal.h"
#include "format_message.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct Out { WCHAR *text; size_t length, room, line; unsigned width; } Out;

static void put(Out *out, WCHAR letter)
{
    if (out->length + 1 >= out->room) {
        const size_t room = out->room * 2 + 128;
        WCHAR *more = realloc(out->text, room * sizeof *more);
        if (!more) return;
        out->text = more, out->room = room;
    }
    out->text[out->length++] = letter;
    out->text[out->length] = 0;
    if (letter == '\n') out->line = out->length;
    if (out->width && out->length - out->line > out->width) { /* the last space of the line becomes its end */
        size_t at = out->length - 1;
        while (at > out->line && out->text[at] != ' ') --at;
        if (at == out->line) return; /* one long word */
        out->text[at] = '\r';
        const unsigned width = out->width;
        out->width = 0, put(out, 0), out->width = width;
        memmove(out->text + at + 2, out->text + at + 1, (out->length - at - 2) * sizeof *out->text);
        out->text[at + 1] = '\n', out->line = at + 2;
    }
}

static void put_text(Out *out, const WCHAR *text, int width, int most, bool left)
{
    int length = 0;
    while ((most < 0 || length < most) && text[length]) ++length;
    for (int i = length; !left && i < width; ++i) put(out, ' ');
    for (int i = 0; i < length; ++i) put(out, text[i]);
    for (int i = length; left && i < width; ++i) put(out, ' ');
}

/* %3!-8.8lX!: a number of an argument, and between the marks a form as printf has it. */
static const WCHAR *insert(Out *out, const WCHAR *at, const KitInserts *inserts, bool wide)
{
    int index = *at++ - '1', width = 0, most = -1;
    if (*at >= '0' && *at <= '9') index = (index + 1) * 10 + *at++ - '1';
    bool left = false, zeros = false, plus = false, other = false, small = false, big = false, half = false;
    WCHAR kind = 's';
    if (*at == '!') {
        for (++at; *at == '-' || *at == '0' || *at == '+' || *at == '#' || *at == ' '; ++at) left |= *at == '-', zeros |= *at == '0', plus |= *at == '+', other |= *at == '#';
        if (*at == '*') ++at, width = (int)inserts->number(inserts->context, index++);
        else for (; *at >= '0' && *at <= '9'; ++at) width = min(width * 10 + *at - '0', 4096);
        if (*at == '.') {
            most = 0, ++at;
            if (*at == '*') ++at, most = (int)inserts->number(inserts->context, index++);
            else for (; *at >= '0' && *at <= '9'; ++at) most = min(most * 10 + *at - '0', 4096);
        }
        if (at[0] == 'I' && at[1] == '6' && at[2] == '4') big = true, at += 3;
        else if (at[0] == 'I' && at[1] == '3' && at[2] == '2') at += 3;
        for (; *at == 'l' || *at == 'h' || *at == 'w'; ++at) big |= *at == 'l' && at[1] == 'l', small |= *at == 'l' || *at == 'w', half |= *at == 'h';
        kind = *at ? *at++ : 0;
        while (*at && *at != '!') ++at;
        if (*at) ++at;
    }
    const uint64_t value = inserts->number(inserts->context, index);
    if (kind == 's' || kind == 'S') {
        const bool letters = half ? false : small ? true : (kind == 's') == wide;
        const void *text = value ? inserts->text(value) : NULL;
        if (!text) text = letters ? (const void *)u"(null)" : "(null)";
        if (letters) return put_text(out, text, width, most, left), at;
        const int size = most < 0 ? -1 : (int)strnlen(text, (size_t)most), count = MultiByteToWideChar(CP_ACP, 0, text, size, NULL, 0);
        WCHAR *made = calloc((size_t)count + 1, sizeof *made);
        if (made && count) MultiByteToWideChar(CP_ACP, 0, text, size, made, count);
        if (made) put_text(out, made, width, -1, left);
        return free(made), at;
    }
    if (kind == 'c' || kind == 'C') return put_text(out, (WCHAR[]){(WCHAR)value, 0}, width, 1, left), at;
    char form[16], digits[4200];
    WCHAR shown[4200];
    if (kind == 'p') kind = 'X', most = inserts->pointer_digits, big = true;
    if (kind != 'd' && kind != 'i' && kind != 'u' && kind != 'x' && kind != 'X' && kind != 'o') return at;
    snprintf(form, sizeof form, "%%%s%s%s*.*ll%c", zeros && !left ? "0" : "", plus ? "+" : "", other ? "#" : "", (char)kind);
    const bool with_sign = kind == 'd' || kind == 'i';
    const long long number = big ? (long long)value : with_sign ? (long long)(half ? (short)value : (int)value) : (long long)(half ? (unsigned short)value : (unsigned)value);
    snprintf(digits, sizeof digits, form, left ? -width : width, most, number);
    for (size_t i = 0; (shown[i] = (WCHAR)digits[i]); ++i) {}
    put_text(out, shown, 0, -1, false);
    return at;
}

static bool expand(Out *out, const WCHAR *text, DWORD flags, const KitInserts *inserts, bool wide)
{
    const unsigned width = flags & FORMAT_MESSAGE_MAX_WIDTH_MASK;
    out->width = width == FORMAT_MESSAGE_MAX_WIDTH_MASK ? 0 : width;
    put(out, 0), out->length = 0;
    for (const WCHAR *at = text; *at;) {
        if (*at == '\r' || *at == '\n') {
            at += at[0] == '\r' && at[1] == '\n' ? 2 : 1;
            if (width) put(out, ' ');
            else put(out, '\r'), put(out, '\n');
        } else if (*at != '%' || !at[1]) put(out, *at++);
        else if (at[1] == '0') break;
        else if (at[1] >= '1' && at[1] <= '9') {
            if (flags & FORMAT_MESSAGE_IGNORE_INSERTS) put(out, *at++), put(out, *at++);
            else if (!inserts) return SetLastError(ERROR_INVALID_PARAMETER), false;
            else at = insert(out, at + 1, inserts, wide);
        } else {
            const WCHAR next = at[1];
            at += 2;
            if (next == 'n') put(out, '\r'), put(out, '\n');
            else put(out, next == 'r' ? '\r' : next == 't' ? '\t' : next == 'b' ? ' ' : next);
        }
    }
    return true;
}

/* A resource of the kind RT_MESSAGETABLE: blocks of numbers that follow each other, and for each its text. */
static WCHAR *from_module(HMODULE module, DWORD id)
{
    enum { MESSAGE_TABLE = 11, WIDE = 1 };
    HRSRC found = FindResourceA(module, (LPCSTR)(uintptr_t)1, (LPCSTR)(uintptr_t)MESSAGE_TABLE);
    const uint8_t *table = found ? LockResource(LoadResource(module, found)) : NULL;
    const size_t size = table ? SizeofResource(module, found) : 0;
    uint32_t blocks = 0, block[3];
    if (size >= 4) memcpy(&blocks, table, 4);
    for (uint32_t i = 0; i < blocks && 4 + (i + 1) * sizeof block <= size; ++i) {
        memcpy(block, table + 4 + i * sizeof block, sizeof block);
        if (id < block[0] || id > block[1]) continue;
        size_t at = block[2];
        for (uint32_t number = block[0]; at + 4 <= size; ++number) {
            uint16_t about[2];
            memcpy(about, table + at, sizeof about);
            if (about[0] < 4 || at + about[0] > size) break;
            if (number != id) { at += about[0]; continue; }
            const size_t bytes = about[0] - 4u;
            WCHAR *text = calloc(bytes + 1, sizeof *text);
            if (text && about[1] & WIDE) memcpy(text, table + at + 4, bytes);
            else if (text && bytes) MultiByteToWideChar(CP_ACP, 0, (const char *)table + at + 4, (int)strnlen((const char *)table + at + 4, bytes), text, (int)bytes);
            return text;
        }
    }
    return NULL;
}

static WCHAR *widened(const char *text)
{
    const int count = MultiByteToWideChar(CP_ACP, 0, text, -1, NULL, 0);
    WCHAR *made = calloc((size_t)count + 1, sizeof *made);
    if (made) MultiByteToWideChar(CP_ACP, 0, text, -1, made, count);
    return made;
}

void *kit_format_message(DWORD flags, const void *source, DWORD id, const KitInserts *inserts, bool wide, size_t *length)
{
    WCHAR *text = NULL;
    Out out = {0};
    if (!(flags & (FORMAT_MESSAGE_FROM_STRING | FORMAT_MESSAGE_FROM_HMODULE | FORMAT_MESSAGE_FROM_SYSTEM)) || (flags & FORMAT_MESSAGE_FROM_STRING && !source)) return SetLastError(ERROR_INVALID_PARAMETER), NULL;
    if (flags & FORMAT_MESSAGE_FROM_STRING) {
        if (!wide) text = widened(source);
        else {
            size_t count = 0;
            while (((const WCHAR *)source)[count]) ++count;
            if ((text = calloc(count + 1, sizeof *text))) memcpy(text, source, count * sizeof *text);
        }
    }
    if (!text && flags & FORMAT_MESSAGE_FROM_HMODULE) text = from_module((HMODULE)(uintptr_t)source, id);
    if (!text && flags & FORMAT_MESSAGE_FROM_SYSTEM) {
        const char *known = kit_message(id);
        char whole[512];
        if (known) snprintf(whole, sizeof whole, "%s\r\n", known), text = widened(whole);
    }
    if (!text) return SetLastError(ERROR_MR_MID_NOT_FOUND), NULL;
    const bool good = expand(&out, text, flags, inserts, wide);
    free(text);
    if (!good || !out.text) return free(out.text), NULL;
    *length = out.length;
    if (wide) return out.text;
    const int bytes = WideCharToMultiByte(CP_ACP, 0, out.text, -1, NULL, 0, NULL, NULL);
    char *narrow = calloc((size_t)bytes + 1, 1);
    if (narrow) WideCharToMultiByte(CP_ACP, 0, out.text, -1, narrow, bytes, NULL, NULL), *length = strlen(narrow);
    free(out.text);
    return narrow;
}

/* The program's list has eight bytes for each, also when it comes as a va_list. */
static uint64_t number_of(void *list, int index) { return ((const uint64_t *)list)[index]; }
static const void *text_of(uint64_t value) { return (const void *)(uintptr_t)value; }

static DWORD give(DWORD flags, const void *source, DWORD id, void *buffer, DWORD size, void *arguments, bool wide)
{
    if (!buffer) return SetLastError(ERROR_INVALID_PARAMETER), 0; /* also when it is only the place for an answer */
    const KitInserts inserts = {arguments && !(flags & FORMAT_MESSAGE_ARGUMENT_ARRAY) ? *(void **)arguments : arguments, number_of, text_of, 16};
    const size_t unit = wide ? sizeof(WCHAR) : 1;
    size_t length = 0;
    if (flags & FORMAT_MESSAGE_ALLOCATE_BUFFER) *(void **)buffer = NULL;
    void *made = kit_format_message(flags, source, id, inserts.context ? &inserts : NULL, wide, &length), *to = buffer;
    if (!made) return 0;
    if (flags & FORMAT_MESSAGE_ALLOCATE_BUFFER) *(void **)buffer = to = LocalAlloc(LMEM_ZEROINIT, max(length + 1, size) * unit);
    else if (length + 1 > size) to = NULL, SetLastError(ERROR_INSUFFICIENT_BUFFER);
    if (to) memcpy(to, made, (length + 1) * unit);
    free(made);
    return to ? (DWORD)length : 0;
}
DWORD WINAPI FormatMessageA(DWORD flags, LPCVOID source, DWORD id, DWORD language, LPSTR buffer, DWORD size, va_list *arguments) { (void)language; return give(flags, source, id, buffer, size, arguments, false); }
DWORD WINAPI FormatMessageW(DWORD flags, LPCVOID source, DWORD id, DWORD language, LPWSTR buffer, DWORD size, va_list *arguments) { (void)language; return give(flags, source, id, buffer, size, arguments, true); }
