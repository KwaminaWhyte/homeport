/* The words of Rich Text Format that make text, from Microsoft's specification of it. How the text looks is left out. */
#include "rtf.h"

#include <windows.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { DEEPEST = 64 };

typedef struct Out { char *text; size_t length, room; } Out;

static void put(Out *out, const char *text, size_t length)
{
    if (out->text && out->length + length + 1 > out->room) {
        size_t room = (out->length + length) * 2 + 64;
        char *more = realloc(out->text, room);
        if (!more) free(out->text);
        out->text = more, out->room = room;
    }
    if (!out->text) return;
    memcpy(out->text + out->length, text, length);
    out->text[out->length += length] = 0;
}

static void put_wide(Out *out, int number)
{
    WCHAR wide = (WCHAR)number;
    char narrow[8];
    int length = WideCharToMultiByte(CP_ACP, 0, &wide, 1, narrow, sizeof narrow, NULL, NULL);
    if (length > 0) put(out, narrow, (size_t)length);
}

/* What a group is for when it starts with one of these: not text of the document. */
static bool is_aside(const char *word)
{
    static const char *const words[] = {"fonttbl", "colortbl", "stylesheet", "info", "pict", "object", "header", "headerl", "headerr", "headerf", "footer", "footerl",
                                        "footerr", "footerf", "footnote", "listtable", "listoverridetable", "rsidtbl", "generator", "themedata", "datastore", "fldinst", "xe", "tc"};
    for (size_t i = 0; i < sizeof words / sizeof *words; ++i) if (!strcmp(word, words[i])) return true;
    return false;
}

static bool put_word(Out *out, const char *word)
{
    static const struct { const char *word, *text; int wide; } words[] = {
        {"par", "\r\n", 0}, {"line", "\r\n", 0}, {"sect", "\r\n", 0}, {"page", "\r\n", 0}, {"row", "\r\n", 0}, {"tab", "\t", 0}, {"cell", "\t", 0},
        {"emdash", NULL, 0x2014}, {"endash", NULL, 0x2013}, {"bullet", NULL, 0x2022}, {"lquote", NULL, 0x2018}, {"rquote", NULL, 0x2019},
        {"ldblquote", NULL, 0x201c}, {"rdblquote", NULL, 0x201d}, {"emspace", " ", 0}, {"enspace", " ", 0}};
    for (size_t i = 0; i < sizeof words / sizeof *words; ++i) {
        if (strcmp(word, words[i].word)) continue;
        if (words[i].text) put(out, words[i].text, strlen(words[i].text));
        else put_wide(out, words[i].wide);
        return true;
    }
    return false;
}

static int digit(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
static bool letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

char *kit_rtf_text(const char *rtf, size_t length)
{
    struct { bool aside; int after; } groups[DEEPEST] = {{false, 1}}; /* after: how many characters stand for a Unicode one in older readers */
    int depth = 0, skip = 0;
    const char *end = rtf + length;
    if (length < 5 || strncmp(rtf, "{\\rtf", 5)) return NULL;
    Out out = {calloc(1, 64), 0, 64};
    while (rtf < end && *rtf && out.text) {
        char c = *rtf++;
        if (c == '{') {
            if (++depth < DEEPEST) groups[depth] = groups[depth - 1];
            skip = 0;
        } else if (c == '}') {
            if (--depth <= 0) break;
            skip = 0;
        } else if (c == '\r' || c == '\n') {
            continue;
        } else if (depth >= DEEPEST) {
            continue; /* no reader goes this deep; what is there is left out */
        } else if (c != '\\' || rtf == end) {
            if (skip) --skip;
            else if (!groups[depth].aside) put(&out, &c, 1);
        } else if (letter(*rtf)) {
            char word[33];
            size_t size = 0;
            while (rtf < end && letter(*rtf)) {
                if (size < sizeof word - 1) word[size++] = *rtf;
                ++rtf;
            }
            word[size] = 0;
            bool minus = rtf < end && *rtf == '-', given = false;
            long number = 0;
            for (rtf += minus; rtf < end && *rtf >= '0' && *rtf <= '9'; ++rtf) {
                given = true;
                if (number < 100000000) number = number * 10 + (*rtf - '0');
            }
            if (minus) number = -number;
            if (rtf < end && *rtf == ' ') ++rtf;
            if (is_aside(word)) groups[depth].aside = true;
            else if (!strcmp(word, "bin") && number > 0) rtf += min((size_t)number, (size_t)(end - rtf));
            else if (!strcmp(word, "uc") && given) groups[depth].after = (int)max(min(number, 100L), 0L);
            else if (skip) --skip;
            else if (groups[depth].aside) continue;
            else if (!strcmp(word, "u") && given) put_wide(&out, (int)number), skip = groups[depth].after;
            else put_word(&out, word);
        } else {
            char mark = *rtf++;
            if (mark == '*') groups[depth].aside = true; /* a reader that does not know the group leaves it out */
            else if (mark == '\'') {
                int high = rtf < end ? digit(*rtf) : -1, low = rtf + 1 < end ? digit(rtf[1]) : -1;
                if (high < 0 || low < 0) continue;
                c = (char)(high * 16 + low), rtf += 2;
                if (skip) --skip;
                else if (!groups[depth].aside) put(&out, &c, 1);
            } else if (skip) --skip;
            else if (groups[depth].aside) continue;
            else if (mark == '\\' || mark == '{' || mark == '}') put(&out, &mark, 1);
            else if (mark == '~') put(&out, " ", 1);
            else if (mark == '_') put(&out, "-", 1);
            else if (mark == '\r' || mark == '\n') put(&out, "\r\n", 2);
            else if (mark == '\t') put(&out, "\t", 1);
        }
    }
    return out.text;
}

char *kit_text_rtf(const char *text)
{
    Out out = {calloc(1, 64), 0, 64};
    const char *head = "{\\rtf1\\ansi\\deff0{\\fonttbl{\\f0 System;}}\r\n";
    put(&out, head, strlen(head));
    for (; *text; ++text) {
        char code[8];
        unsigned char c = (unsigned char)*text;
        if (c == '\r' && text[1] == '\n') continue;
        if (c == '\r' || c == '\n') put(&out, "\\par\r\n", 6);
        else if (c == '\t') put(&out, "\\tab ", 5);
        else if (c == '\\' || c == '{' || c == '}') put(&out, (char[]){'\\', (char)c}, 2);
        else if (c >= 0x80) put(&out, code, (size_t)snprintf(code, sizeof code, "\\'%02x", c));
        else put(&out, text, 1);
    }
    put(&out, "}\r\n", 3);
    return out.text;
}

/* A backslash with what belongs to it is only passed once all of it has come. */
bool kit_rtf_ended(RtfEnd *end, const char *rtf, size_t length)
{
    while (!end->found && end->at < length) {
        char c = rtf[end->at];
        size_t next = end->at + 1;
        if (c == '{') ++end->depth;
        else if (c == '}') end->found = --end->depth <= 0;
        else if (!end->depth && (!c || !strchr("\r\n\t ", c))) end->found = true;
        else if (c == '\\') {
            while (next < length && ((rtf[next] | 32) >= 'a') && ((rtf[next] | 32) <= 'z')) ++next;
            bool word = next > end->at + 1, bytes = next - end->at == 4 && !memcmp(rtf + end->at, "\\bin", 4);
            while (word && next < length && ((rtf[next] >= '0' && rtf[next] <= '9') || rtf[next] == '-')) ++next;
            if (next >= length) return false;
            if (!word) ++next;
            if (bytes) next += 1 + strtoul(rtf + end->at + 4, NULL, 10); /* and the space before them */
        }
        end->at = next;
    }
    return end->found;
}
