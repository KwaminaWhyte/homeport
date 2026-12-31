/* Rich edit controls: an edit field that also takes the messages of riched32.dll and riched20.dll. The whole text has one look; formats of a
 * part, pictures, printing and undoing are not done. Lines end with \r\n inside, which the programs of version 1 count as two characters and
 * those of the later ones as one. */
#include "edit.h"
#include "rtf.h"

#include <richedit.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct Rich {
    int version; /* 1, or 2 for all later ones */
    bool wide;   /* texts that come with its own messages have 16-bit letters */
    DWORD events;
    CHARFORMATA look;
    HFONT font; /* of that look */
} Rich;

enum { FIRST_LIMIT = 32767, OPTIONS = ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_NOHIDESEL | ES_READONLY | 0x1000 /* ES_WANTRETURN */ };

static const char *text_of(const Window *window) { return window->text ? window->text : ""; }

/* One line in the log for each thing that is not done. */
static LRESULT not_done(UINT message, const char *what, LRESULT answer)
{
    static bool told[256];
    UINT which = (message - WM_USER) & 255;
    if (!told[which]) fprintf(stderr, "rich edit: %s is not done (message 0x%x)\n", what, message);
    told[which] = true;
    return answer;
}

/* The program's count of characters up to a place, and the place for its count. */
static LONG count_to(const Rich *rich, const char *text, int at)
{
    int count = at;
    if (rich->version > 1) for (int i = 0; i + 1 < at; ++i) count -= text[i] == '\r' && text[i + 1] == '\n';
    return count;
}
static int place_for(const Rich *rich, const char *text, LONG count)
{
    int at = 0, length = (int)strlen(text);
    if (count < 0 || rich->version == 1) return count < 0 ? length : min((int)count, length);
    for (; count > 0 && at < length; --count) at += text[at] == '\r' && text[at + 1] == '\n' ? 2 : 1;
    return at;
}

/* Every line's end as \r\n. */
static char *with_ends(const char *text, size_t length)
{
    char *made = malloc(length * 2 + 1), *out = made;
    if (!made) return NULL;
    for (size_t i = 0; i < length && text[i]; ++i) {
        if (text[i] != '\r' && text[i] != '\n') *out++ = text[i];
        else {
            *out++ = '\r', *out++ = '\n';
            if (text[i] == '\r' && i + 2 < length && text[i + 1] == '\r' && text[i + 2] == '\n') i += 2; /* where a line was only shown as two */
            else if (text[i] == '\r' && i + 1 < length && text[i + 1] == '\n') ++i;
        }
    }
    *out = 0;
    return made;
}

/* A part of the text as this version gives it: with \r alone from version 2 on. Returns the characters without the last 0. */
static LRESULT give_part(const Rich *rich, const char *text, int from, int to, void *out, int most)
{
    char *part = malloc((size_t)max(to - from, 0) + 1);
    int length = 0;
    if (!part) return 0;
    for (int i = from; i < to; ++i) if (rich->version == 1 || text[i] != '\n' || !i || text[i - 1] != '\r') part[length++] = text[i];
    part[length] = 0;
    if (rich->wide) length = kit_wide_copy(part, out, most < 0 ? length + 1 : most);
    else {
        if (most >= 0) length = min(length, max(most - 1, 0)), part[length] = 0;
        memcpy(out, part, (size_t)length + 1);
    }
    free(part);
    return length;
}

static void put_text(Window *window, Edit *edit, const char *text, size_t length, bool selection)
{
    char *made = with_ends(text, length);
    int limit = edit->limit;
    if (!made) return;
    if (!selection) edit->anchor = 0, edit->caret = (int)strlen(text_of(window));
    edit->limit = 0; /* it holds for what the user types */
    kit_edit_replace(window, edit, made);
    edit->limit = limit;
    if (!selection) edit->caret = edit->anchor = edit->top = edit->first = 0;
    free(made);
}

/* Reading and writing through the program's function */

/* A field of one line takes no more than that. */
static bool ends_line(const char *text, size_t *length)
{
    for (size_t i = 0; i < *length; ++i) if (text[i] >= '\n' && text[i] <= '\r') return *length = i, true;
    return false;
}

/* The program may give its text for ever: Microsoft's description of EditStreamCallback says when no more is asked for. */
static LRESULT stream_in(Window *window, Edit *edit, UINT kind, EDITSTREAM *stream)
{
    enum { PIECE = 4096 };
    HWND hwnd = handle_of(window);
    char *all = malloc(PIECE + 2);
    size_t length = 0;
    RtfEnd end = {0};
    stream->dwError = 0;
    while (all && stream->pfnCallback) {
        LONG done = 0;
        stream->dwError = stream->pfnCallback(stream->dwCookie, (LPBYTE)all + length, PIECE, &done);
        if (stream->dwError || done <= 0) break;
        length += (size_t)min(done, PIECE);
        if (kind & SF_RTF ? kit_rtf_ended(&end, all, length) : !(window->style & ES_MULTILINE) && !(kind & SF_UNICODE) && ends_line(all, &length)) break;
        char *more = realloc(all, length + PIECE + 2);
        if (!more) free(all);
        all = more;
    }
    if (!all || window_of(hwnd) != window || window->data != edit) return free(all), 0;
    all[length] = all[length + 1] = 0;
    char *text = all;
    if (kind & SF_RTF) text = kit_rtf_text(all, length);
    else if (kind & SF_UNICODE) text = kit_narrow((const WCHAR *)(void *)(all + (length > 1 && !memcmp(all, "\xff\xfe", 2) ? 2 : 0)), -1);
    if (text) put_text(window, edit, text, text == all ? length : strlen(text), (kind & SFF_SELECTION) != 0);
    else if (!stream->dwError) stream->dwError = (DWORD)-16; /* this is no rich text */
    LRESULT read = text ? (LRESULT)(text == all ? strlen(all) : strlen(text)) : 0;
    if (text != all) kind & SF_RTF ? free(text) : kit_narrow_free(text);
    free(all);
    return read;
}

static LRESULT stream_out(const Window *window, const Edit *edit, UINT kind, EDITSTREAM *stream)
{
    bool part = (kind & SFF_SELECTION) != 0;
    const char *all = text_of(window);
    int from = part ? min(edit->caret, edit->anchor) : 0, to = part ? max(edit->caret, edit->anchor) : (int)strlen(all);
    char *bytes = malloc((size_t)(to - from) + 1);
    size_t length = (size_t)(to - from), at = 0;
    if (bytes) memcpy(bytes, all + from, length), bytes[length] = 0;
    if (bytes && kind & SF_RTF) {
        char *rtf = kit_text_rtf(bytes);
        free(bytes);
        bytes = rtf, length = rtf ? strlen(rtf) : 0;
    } else if (bytes && kind & SF_UNICODE) {
        WCHAR *wide = malloc((length + 1) * sizeof *wide);
        if (wide) length = (size_t)kit_wide_copy(bytes, wide, (int)length + 1) * sizeof *wide;
        free(bytes);
        bytes = (char *)wide;
    }
    stream->dwError = bytes ? 0 : ERROR_NOT_ENOUGH_MEMORY;
    while (bytes && at < length && !stream->dwError && stream->pfnCallback) {
        LONG size = (LONG)min(length - at, (size_t)4096), done = size;
        stream->dwError = stream->pfnCallback(stream->dwCookie, (LPBYTE)bytes + at, size, &done);
        if (stream->dwError || done <= 0) break;
        at += (size_t)min(done, size);
    }
    free(bytes);
    return (LRESULT)at;
}

/* Looks of the text and of the control */

static void use_look(Window *window, Edit *edit)
{
    const CHARFORMATA *look = &edit->rich->look;
    LOGFONTA font = {.lfHeight = -max((int)((look->yHeight * 96 + 720) / 1440), 1), .lfWeight = look->dwEffects & CFE_BOLD ? FW_BOLD : FW_NORMAL,
                     .lfItalic = (look->dwEffects & CFE_ITALIC) != 0, .lfUnderline = (look->dwEffects & CFE_UNDERLINE) != 0,
                     .lfStrikeOut = (look->dwEffects & CFE_STRIKEOUT) != 0, .lfCharSet = look->bCharSet, .lfPitchAndFamily = look->bPitchAndFamily};
    snprintf(font.lfFaceName, sizeof font.lfFaceName, "%s", look->szFaceName);
    HFONT made = kit_own_font(&font);
    if (made) {
        window->font = made;
        if (edit->rich->font) DeleteObject(edit->rich->font);
        edit->rich->font = made;
    }
    edit->laid = false; /* a new font may have the old one's handle */
    edit->colored = !(look->dwEffects & CFE_AUTOCOLOR), edit->color = look->crTextColor;
    InvalidateRect(handle_of(window), NULL, TRUE);
}

/* The look as the font of WM_SETFONT gives it. */
static void look_of_font(const Window *window, Rich *rich)
{
    LOGFONTA font;
    if (!GetObjectA(window->font ? (HGDIOBJ)window->font : GetStockObject(SYSTEM_FONT), sizeof font, &font)) return;
    rich->look.yHeight = abs(font.lfHeight) * 1440 / 96;
    rich->look.dwEffects = (rich->look.dwEffects & CFE_AUTOCOLOR) | (font.lfWeight >= FW_BOLD ? CFE_BOLD : 0) | (font.lfItalic ? CFE_ITALIC : 0) |
                           (font.lfUnderline ? CFE_UNDERLINE : 0) | (font.lfStrikeOut ? CFE_STRIKEOUT : 0);
    rich->look.bCharSet = font.lfCharSet, rich->look.bPitchAndFamily = font.lfPitchAndFamily;
    snprintf(rich->look.szFaceName, sizeof rich->look.szFaceName, "%s", font.lfFaceName);
}

/* CHARFORMATA, CHARFORMATW and the longer ones of version 2, whose first fields are the same: the size tells which it is. */
static bool wide_look(UINT size) { return size == sizeof(CHARFORMATW) || size == 116; }

static LRESULT set_look(Window *window, Edit *edit, WPARAM where, const CHARFORMATA *from)
{
    enum { KNOWN = CFM_BOLD | CFM_ITALIC | CFM_UNDERLINE | CFM_STRIKEOUT };
    CHARFORMATA *look = &edit->rich->look;
    int length = (int)strlen(text_of(window)), first = min(edit->caret, edit->anchor), last = max(edit->caret, edit->anchor);
    if (from->cbSize < sizeof *from) return 0;
    if (where & SCF_SELECTION && length && (first > 0 || last < length)) return not_done(EM_SETCHARFORMAT, "another look for a part of the text", 0);
    look->dwEffects = (look->dwEffects & ~(from->dwMask & KNOWN)) | (from->dwEffects & from->dwMask & KNOWN);
    if (from->dwMask & CFM_COLOR) look->crTextColor = from->crTextColor, look->dwEffects = (look->dwEffects & ~(DWORD)CFE_AUTOCOLOR) | (from->dwEffects & CFE_AUTOCOLOR);
    if (from->dwMask & CFM_SIZE && from->yHeight > 0) look->yHeight = from->yHeight;
    if (from->dwMask & CFM_CHARSET) look->bCharSet = from->bCharSet;
    if (from->dwMask & CFM_FACE) {
        char *name = wide_look(from->cbSize) ? kit_narrow(((const CHARFORMATW *)(const void *)from)->szFaceName, -1) : NULL;
        snprintf(look->szFaceName, sizeof look->szFaceName, "%.*s", LF_FACESIZE - 1, name ? name : from->szFaceName);
        look->bPitchAndFamily = from->bPitchAndFamily;
        kit_narrow_free(name);
    }
    use_look(window, edit);
    return 1;
}

static LRESULT get_look(const Rich *rich, CHARFORMATA *out)
{
    UINT size = out->cbSize;
    if (size < sizeof *out) return 0;
    memset(out, 0, min(size, 116u));
    memcpy(out, &rich->look, offsetof(CHARFORMATA, szFaceName));
    if (wide_look(size)) kit_wide_copy(rich->look.szFaceName, ((CHARFORMATW *)(void *)out)->szFaceName, LF_FACESIZE);
    else memcpy(out->szFaceName, rich->look.szFaceName, sizeof out->szFaceName);
    out->cbSize = size;
    out->dwMask = CFM_BOLD | CFM_ITALIC | CFM_UNDERLINE | CFM_STRIKEOUT | CFM_COLOR | CFM_SIZE | CFM_FACE | CFM_CHARSET;
    return (LRESULT)out->dwMask;
}

static LRESULT options(Window *window, UINT how, DWORD with)
{
    DWORD now = window->style & OPTIONS;
    now = how == ECOOP_SET ? with : how == ECOOP_OR ? now | with : how == ECOOP_AND ? now & with : how == ECOOP_XOR ? now ^ with : now;
    window->style = (window->style & ~(DWORD)OPTIONS) | (now & OPTIONS);
    InvalidateRect(handle_of(window), NULL, TRUE);
    return (LRESULT)(window->style & OPTIONS);
}

/* Looking for text */

static bool letter(char c) { return IsCharAlphaNumericA(c) != 0; }

static bool found_at(const char *text, int at, const char *wanted, int length, UINT flags)
{
    if (flags & FR_MATCHCASE ? strncmp(text + at, wanted, (size_t)length) : strncasecmp(text + at, wanted, (size_t)length)) return false;
    return !(flags & FR_WHOLEWORD) || ((!at || !letter(text[at - 1])) && !letter(text[at + length]));
}

static LRESULT find(const Rich *rich, const char *text, UINT flags, const FINDTEXTA *what, CHARRANGE *where, bool wide)
{
    char *narrow = wide ? kit_narrow((const WCHAR *)(const void *)what->lpstrText, -1) : NULL;
    const char *wanted = narrow ? narrow : what->lpstrText;
    int length = wanted ? (int)strlen(wanted) : 0, from = place_for(rich, text, max(what->chrg.cpMin, 0)), to = place_for(rich, text, what->chrg.cpMax), at = -1;
    bool down = rich->version == 1 || flags & FR_DOWN;
    if (!down && what->chrg.cpMax < 0) to = 0;
    if (length && down) {
        for (int i = from; at < 0 && i + length <= to; ++i) if (found_at(text, i, wanted, length, flags)) at = i;
    } else if (length) {
        for (int i = from - length; at < 0 && i >= to; --i) if (found_at(text, i, wanted, length, flags)) at = i;
    }
    kit_narrow_free(narrow);
    if (where) *where = at < 0 ? (CHARRANGE){-1, -1} : (CHARRANGE){count_to(rich, text, at), count_to(rich, text, at + length)};
    return at < 0 ? -1 : count_to(rich, text, at);
}

/* EM_SETTEXTEX and EM_GETTEXTEX of version 3 */

static LRESULT set_text_as(Window *window, Edit *edit, const SETTEXTEX *how, const void *given)
{
    char *narrow = how->codepage == 1200 && given ? kit_narrow(given, -1) : NULL;
    const char *text = narrow ? narrow : given ? given : "";
    char *plain = kit_rtf_text(text, strlen(text));
    put_text(window, edit, plain ? plain : text, strlen(plain ? plain : text), (how->flags & ST_SELECTION) != 0);
    LRESULT result = how->flags & ST_SELECTION ? (LRESULT)strlen(plain ? plain : text) : 1;
    free(plain);
    kit_narrow_free(narrow);
    return result;
}

static LRESULT get_text_as(const Window *window, const Edit *edit, const GETTEXTEX *how, void *out)
{
    bool part = (how->flags & GT_SELECTION) != 0, wide = how->codepage == 1200;
    Rich as = {.version = how->flags & GT_USECRLF ? 1 : 2, .wide = wide};
    int from = part ? min(edit->caret, edit->anchor) : 0, to = part ? max(edit->caret, edit->anchor) : (int)strlen(text_of(window)), room = (int)(how->cb / (wide ? 2 : 1));
    return room > 0 ? give_part(&as, text_of(window), from, to, out, room) : 0;
}

/* Its own messages. The selection of version 1 has both characters of a line's end. */
static LRESULT own_message(Window *window, Edit *edit, UINT message, WPARAM wparam, LPARAM lparam)
{
    Rich *rich = edit->rich;
    const char *text = text_of(window);
    int from = min(edit->caret, edit->anchor), to = max(edit->caret, edit->anchor);
    switch (message) {
    case EM_EXGETSEL: *(CHARRANGE *)lparam = (CHARRANGE){count_to(rich, text, from), count_to(rich, text, to)}; return 0;
    case EM_EXSETSEL: {
        CHARRANGE range = *(const CHARRANGE *)lparam;
        if (range.cpMin < 0) kit_edit_select(window, edit, edit->caret, edit->caret);
        else kit_edit_select(window, edit, place_for(rich, text, range.cpMin), place_for(rich, text, range.cpMax));
        edit->follow = true;
        return count_to(rich, text, edit->caret);
    }
    case EM_EXLIMITTEXT: edit->limit = lparam ? (int)min((DWORD)lparam, 0x7ffffffeu) : 0x10000; return 0;
    case EM_EXLINEFROMCHAR: return kit_edit_line_of(window, edit, lparam < 0 ? from : place_for(rich, text, (LONG)lparam));
    case EM_GETSELTEXT: return give_part(rich, text, from, to, (void *)lparam, -1);
    case EM_GETTEXTRANGE: {
        const TEXTRANGEA *range = (const TEXTRANGEA *)lparam;
        return give_part(rich, text, place_for(rich, text, max(range->chrg.cpMin, 0)), place_for(rich, text, range->chrg.cpMax), range->lpstrText, -1);
    }
    case EM_FINDTEXT: return find(rich, text, (UINT)wparam, (const FINDTEXTA *)lparam, NULL, rich->wide);
    case EM_FINDTEXTEX: return find(rich, text, (UINT)wparam, (const FINDTEXTA *)lparam, &((FINDTEXTEXA *)lparam)->chrgText, rich->wide);
    case EM_FINDTEXTW: return find(rich, text, (UINT)wparam, (const FINDTEXTA *)lparam, NULL, true);
    case EM_FINDTEXTEXW: return find(rich, text, (UINT)wparam, (const FINDTEXTA *)lparam, &((FINDTEXTEXA *)lparam)->chrgText, true);
    case EM_GETCHARFORMAT: return get_look(rich, (CHARFORMATA *)lparam);
    case EM_SETCHARFORMAT: return set_look(window, edit, wparam, (const CHARFORMATA *)lparam);
    case EM_GETPARAFORMAT: {
        PARAFORMAT *out = (PARAFORMAT *)lparam;
        if (out->cbSize < sizeof *out) return 0;
        *out = (PARAFORMAT){.cbSize = out->cbSize, .dwMask = PFM_ALIGNMENT, .wAlignment = PFA_LEFT};
        return PFM_ALIGNMENT;
    }
    case EM_SETPARAFORMAT: {
        const PARAFORMAT *set = (const PARAFORMAT *)lparam;
        return !set->dwMask || (set->dwMask == PFM_ALIGNMENT && set->wAlignment == PFA_LEFT) ? 1 : not_done(message, "a paragraph's own look", 0);
    }
    case EM_GETEVENTMASK: return (LRESULT)rich->events;
    case EM_SETEVENTMASK: {
        DWORD before = rich->events;
        rich->events = (DWORD)lparam, edit->quiet = !(rich->events & ENM_CHANGE);
        return (LRESULT)before;
    }
    case EM_HIDESELECTION: edit->hides = wparam != 0, InvalidateRect(handle_of(window), NULL, TRUE); return 0;
    case EM_SELECTIONTYPE: return from == to ? SEL_EMPTY : SEL_TEXT | (to - from > 1 ? SEL_MULTICHAR : 0);
    case EM_SETBKGNDCOLOR: {
        COLORREF before = edit->grounded ? edit->ground : GetSysColor(COLOR_WINDOW);
        edit->grounded = !wparam, edit->ground = (COLORREF)lparam;
        InvalidateRect(handle_of(window), NULL, TRUE);
        return (LRESULT)before;
    }
    case EM_STREAMIN: return stream_in(window, edit, (UINT)wparam, (EDITSTREAM *)lparam);
    case EM_STREAMOUT: return stream_out(window, edit, (UINT)wparam, (EDITSTREAM *)lparam);
    case EM_GETOPTIONS: return options(window, 0, 0);
    case EM_SETOPTIONS: return options(window, (UINT)wparam, (DWORD)lparam);
    case EM_SETTEXTEX: return set_text_as(window, edit, (const SETTEXTEX *)wparam, (const void *)lparam);
    case EM_GETTEXTEX: return get_text_as(window, edit, (const GETTEXTEX *)wparam, (void *)lparam);
    case EM_GETTEXTLENGTHEX: {
        const GETTEXTLENGTHEX *how = (const GETTEXTLENGTHEX *)wparam;
        int length = (int)strlen(text);
        return (how->flags & GTL_USECRLF ? length : count_to(&(Rich){.version = 2}, text, length)) * (how->flags & GTL_NUMBYTES && how->codepage == 1200 ? 2 : 1);
    }
    case EM_GETTEXTMODE: return TM_RICHTEXT | 8 /* TM_MULTILEVELUNDO */ | 32 /* TM_MULTICODEPAGE */;
    case EM_SETTEXTMODE: case EM_GETAUTOURLDETECT: case EM_SETUNDOLIMIT: return 0; /* one change can be undone, and there are no links */
    case EM_CANPASTE: return wparam ? wparam == CF_TEXT && IsClipboardFormatAvailable(CF_TEXT) : IsClipboardFormatAvailable(CF_TEXT);
    case EM_PASTESPECIAL: return SendMessageA(handle_of(window), WM_PASTE, 0, 0);
    case EM_AUTOURLDETECT: return wparam ? not_done(message, "finding links", E_NOTIMPL) : 0;
    case EM_SETTARGETDEVICE: return !wparam && !lparam ? 1 : not_done(message, "lines of another width than the window's", 0);
    case EM_GETOLEINTERFACE: case EM_SETOLECALLBACK: return not_done(message, "a picture or another object in the text", 0);
    case EM_FORMATRANGE: return not_done(message, "printing", 0);
    default: return not_done(message, "this", 0);
    }
}

/* An edit field's messages that count characters or carry something else here. */
static bool counts_characters(UINT message, bool *in, bool *out)
{
    *in = message == EM_SETSEL || message == EM_LINEFROMCHAR || message == EM_LINELENGTH;
    *out = message == EM_LINEINDEX;
    return *in || *out;
}

static LRESULT edit_message(Window *window, Edit *edit, HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    const Rich *rich = edit->rich;
    const char *text = text_of(window);
    bool in, out;
    if (message == EM_GETSEL) {
        LONG from = count_to(rich, text, min(edit->caret, edit->anchor)), to = count_to(rich, text, max(edit->caret, edit->anchor));
        if (wparam) *(DWORD *)wparam = (DWORD)from;
        if (lparam) *(DWORD *)lparam = (DWORD)to;
        return from > 0xffff || to > 0xffff ? -1 : MAKELONG(from, to);
    }
    if (message == EM_SETLIMITTEXT && !wparam) wparam = 64000;
    if (message == EM_POSFROMCHAR) { /* the point is written, and the character comes second */
        LRESULT at = kit_edit_proc(hwnd, message, (WPARAM)place_for(rich, text, (LONG)lparam), 0);
        *(POINT *)wparam = (POINT){(SHORT)LOWORD(at), (SHORT)HIWORD(at)};
        return 0;
    }
    if (message == EM_CHARFROMPOS) {
        const POINT *point = (const POINT *)lparam;
        LRESULT at = kit_edit_proc(hwnd, message, 0, MAKELPARAM(point->x, point->y)); /* 16 bits of the character, so from the line's start */
        int start = kit_edit_line_start(window, edit, HIWORD(at));
        return count_to(rich, text, start + (WORD)(LOWORD(at) - LOWORD(start)));
    }
    if (rich->version > 1 && counts_characters(message, &in, &out)) {
        if (in && (int)wparam >= 0) wparam = (WPARAM)place_for(rich, text, (LONG)wparam);
        if (message == EM_SETSEL && (int)lparam >= 0) lparam = place_for(rich, text, (LONG)lparam);
        LRESULT result = kit_edit_proc(hwnd, message, wparam, lparam);
        return out && result > 0 ? count_to(rich, text, (int)result) : result;
    }
    if ((message == EM_REPLACESEL || message == WM_SETTEXT) && lparam) {
        const char *given = (const char *)lparam;
        char *plain = message == WM_SETTEXT && rich->version > 1 ? kit_rtf_text(given, strlen(given)) : NULL, *made = with_ends(plain ? plain : given, strlen(plain ? plain : given));
        LRESULT result = made ? kit_edit_proc(hwnd, message, wparam, (LPARAM)made) : 0;
        free(plain), free(made);
        return result;
    }
    return kit_edit_proc(hwnd, message, wparam, lparam);
}

/* The program may answer what the user does itself: then nothing comes of it here. */
static bool taken(const Window *window, const Rich *rich, UINT message, WPARAM wparam, LPARAM lparam)
{
    bool key = message >= WM_KEYFIRST && message <= WM_KEYLAST, mouse = message >= WM_MOUSEFIRST && message <= WM_MOUSELAST;
    if (!(key && rich->events & ENM_KEYEVENTS) && !(mouse && rich->events & ENM_MOUSEEVENTS)) return false;
    MSGFILTER about = {{handle_of(window), (UINT_PTR)window->id, EN_MSGFILTER}, message, wparam, lparam};
    return SendMessageA(window->parent, WM_NOTIFY, about.nmhdr.idFrom, (LPARAM)&about) != 0;
}

static LRESULT rich_message(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam, int version, bool wide)
{
    Window *window = window_of(hwnd);
    if (message == WM_NCCREATE) {
        Rich *rich = calloc(1, sizeof *rich);
        if (!rich || !kit_edit_proc(hwnd, message, wparam, lparam)) return free(rich), FALSE;
        *rich = (Rich){.version = version, .wide = wide, .look = {.cbSize = sizeof rich->look, .dwEffects = CFE_AUTOCOLOR}};
        look_of_font(window, rich);
        Edit *edit = window->data;
        edit->rich = rich, edit->quiet = true, edit->limit = FIRST_LIMIT;
        return TRUE;
    }
    Edit *edit = window ? window->data : NULL;
    if (!edit) return DefWindowProcA(hwnd, message, wparam, lparam);
    Rich *rich = edit->rich;
    if (message == WM_NCDESTROY) {
        LRESULT result = kit_edit_proc(hwnd, message, wparam, lparam);
        if (rich->font) DeleteObject(rich->font);
        return free(rich), result;
    }
    if (taken(window, rich, message, wparam, lparam)) return 0;
    if (window_of(hwnd) != window || window->data != edit) return 0;
    int caret = edit->caret, anchor = edit->anchor;
    bool own = message >= EM_CANPASTE && message <= WM_USER + 255;
    LRESULT result = own ? own_message(window, edit, message, wparam, lparam) : edit_message(window, edit, hwnd, message, wparam, lparam);
    if (window_of(hwnd) != window || window->data != edit) return result;
    if (message == WM_SETFONT) look_of_font(window, rich), edit->laid = false;
    if ((caret != edit->caret || anchor != edit->anchor) && rich->events & ENM_SELCHANGE) {
        const char *text = text_of(window);
        int from = min(edit->caret, edit->anchor), to = max(edit->caret, edit->anchor);
        SELCHANGE about = {{hwnd, (UINT_PTR)window->id, EN_SELCHANGE}, {count_to(rich, text, from), count_to(rich, text, to)},
                           (WORD)(from == to ? SEL_EMPTY : SEL_TEXT | (to - from > 1 ? SEL_MULTICHAR : 0))};
        SendMessageA(window->parent, WM_NOTIFY, about.nmhdr.idFrom, (LPARAM)&about);
    }
    return result;
}

LRESULT CALLBACK kit_rich_edit_10(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) { return rich_message(hwnd, message, wparam, lparam, 1, false); }
LRESULT CALLBACK kit_rich_edit_20a(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) { return rich_message(hwnd, message, wparam, lparam, 2, false); }
LRESULT CALLBACK kit_rich_edit_20w(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) { return rich_message(hwnd, message, wparam, lparam, 2, true); }
