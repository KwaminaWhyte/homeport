/* Edit fields and the clipboard, and taking the last change back. Microsoft Learn: "Edit Controls", "EM_UNDO". */
#include "clipboard.h"
#include "edit.h"

#include <stdlib.h>
#include <string.h>

/* Letters that are typed one after another are one change. */
void kit_edit_note(Edit *edit, const char *text, int from, int to, int added)
{
    if (edit->before && from == to && from == edit->before_at + edit->after) { edit->after += added; return; }
    char *taken = malloc((size_t)(to - from) + 1);
    if (!taken) return;
    memcpy(taken, text + from, (size_t)(to - from));
    taken[to - from] = 0;
    free(edit->before);
    edit->before = taken, edit->before_at = from, edit->after = added;
}

static bool copy(const Window *window, const Edit *edit)
{
    const int from = min(edit->caret, edit->anchor), length = max(edit->caret, edit->anchor) - from;
    if (!length || window->style & ES_PASSWORD || !OpenClipboard(handle_of(window))) return false;
    EmptyClipboard();
    char *block = kit_clipboard_memory.alloc((size_t)length + 1);
    if (block) memcpy(block, window->text + from, (size_t)length), block[length] = 0;
    const bool done = block && SetClipboardData(CF_TEXT, block);
    CloseClipboard();
    return done;
}

static bool paste(Window *window, Edit *edit)
{
    char *text = NULL;
    if (!OpenClipboard(handle_of(window))) return false;
    const char *block = GetClipboardData(CF_TEXT);
    if (block) text = strndup(block, kit_clipboard_memory.size((HANDLE)(uintptr_t)block));
    CloseClipboard();
    if (text && !(window->style & ES_MULTILINE)) text[strcspn(text, "\r\n")] = 0;
    const bool fits = text && (!(window->style & ES_NUMBER) || !text[strspn(text, "0123456789")]);
    if (fits) kit_edit_replace(window, edit, text);
    free(text);
    return fits;
}

bool kit_edit_clipboard(Window *window, Edit *edit, UINT message)
{
    const bool still = (window->style & ES_READONLY) != 0;
    if (message == WM_COPY) return copy(window, edit);
    if (still) return false;
    if (message == WM_PASTE) return paste(window, edit);
    if (message == WM_CUT && !copy(window, edit)) return false;
    if (message != WM_UNDO) return edit->caret != edit->anchor ? kit_edit_replace(window, edit, ""), true : false;
    if (!edit->before) return false;
    char *back = edit->before;
    edit->before = NULL;
    kit_edit_select(window, edit, edit->before_at, edit->before_at + edit->after);
    const int from = edit->before_at, limit = edit->limit;
    edit->limit = 0;
    kit_edit_replace(window, edit, back); /* which notes this change, so the next undoing is a redoing */
    edit->limit = limit;
    kit_edit_select(window, edit, from, from + (int)strlen(back));
    free(back);
    return true;
}
