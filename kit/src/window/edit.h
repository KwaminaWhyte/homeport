/* What an edit field keeps, for edit.c and for rich_edit.c, which is an edit field that knows more messages. */
#ifndef KIT_EDIT_H
#define KIT_EDIT_H

#include "window.h"

typedef struct Edit {
    int caret, anchor, limit;
    int first;   /* of one line: the first character that shows */
    int top;     /* of many: the first line that shows */
    bool follow; /* the line with the caret has to be seen */
    bool changed; /* by the user or EM_REPLACESEL, for EM_GETMODIFY */
    bool dragging;
    int *starts, lines, room, width; /* where each line starts, for this width and font */
    HFONT font;
    bool laid;
    char *before;          /* what the last change took away, for WM_UNDO; NULL: nothing to undo */
    int before_at, after;  /* where, and how much came instead */
    /* Of a rich edit alone: */
    struct Rich *rich;
    bool quiet; /* does not tell of changes */
    bool hides; /* the selection */
    bool colored, grounded;
    COLORREF color, ground;
} Edit;

void kit_edit_replace(Window *window, Edit *edit, const char *with); /* the selection */
void kit_edit_select(Window *window, Edit *edit, int from, int to);  /* the caret comes to stand at `to` */
bool kit_edit_clipboard(Window *window, Edit *edit, UINT message); /* edit_clipboard.c: WM_CUT, WM_COPY, WM_PASTE, WM_CLEAR and WM_UNDO */
void kit_edit_note(Edit *edit, const char *text, int from, int to, int added); /* before a change */
int kit_edit_line_of(Window *window, Edit *edit, int at);
int kit_edit_line_start(Window *window, Edit *edit, int line); /* or the length of the text */

#endif
