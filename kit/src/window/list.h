/* A list view: listview.c keeps the rows and answers the messages, list_look.c knows where things are and draws them. */
#ifndef KIT_LIST_H
#define KIT_LIST_H

#include "window.h"

#include <commctrl.h>

enum { COLUMNS = 32, LIST_TEXT = 512 };

typedef struct Row {
    char *text[COLUMNS];
    UINT asks; /* the columns whose text the program gives only when asked, a bit for each */
    LPARAM data;
    UINT state;
    int image;
    bool placed; /* by the program, at `at` in a view with icons */
    POINT at;
} Row;

typedef struct List {
    HFONT font;
    struct { char text[128]; int width, format; } columns[COLUMNS];
    int column_count, row_count, room;
    int top; /* the first line that shows: a row of the report or of icons, a column in LVS_LIST */
    Row *rows;
    DWORD extended;
    HIMAGELIST images[LVSIL_STATE + 1]; /* the program's, by LVSIL_ number */
    HIMAGELIST boxes; /* the kit's own, for LVS_EX_CHECKBOXES */
    UINT asked_states; /* what LVM_SETCALLBACKMASK leaves to the program */
    COLORREF color, back, text_back;
    SIZE spacing; /* 0: as the system has it */
    int list_width, widest; /* of LVS_LIST as the program wants it; of all names, 0: to be measured */
    bool wide; /* the program's texts have 16-bit letters */
    bool dragging;
} List;

/* Where the rows go in the window as it is now. */
typedef struct Look {
    int view;        /* LVS_REPORT and so on */
    bool sideways;   /* lines go down, and one scrolls across */
    int header;
    RECT area;       /* without the header, and without the bar unless it is a report */
    SIZE cell;       /* of one row or icon */
    int per_line, lines, fit; /* fit: whole lines that show */
    RECT bar, thumb; /* empty when everything fits */
} Look;

List *kit_list_of(HWND hwnd); /* NULL once it is gone, which any notification can do */
/* listview.c: what may have to be asked for. `room` has LIST_TEXT bytes. The answer is never NULL. */
const char *kit_list_text(HWND hwnd, int row, int column, char *room);
int kit_list_image(HWND hwnd, int row); /* below 0: none */
UINT kit_list_state(HWND hwnd, int row);

/* list_look.c */
Look kit_list_look(HWND hwnd);
RECT kit_list_place(HWND hwnd, const Look *look, int row, int part); /* LVIR_, or STATE_PART: the picture for its state */
enum { STATE_PART = 12 };
int kit_list_hit(HWND hwnd, const Look *look, POINT point, UINT *flags, int *column);
int kit_list_fitting(HWND hwnd, int column, bool header);
void kit_list_scroll(HWND hwnd, int top);
void kit_list_show(HWND hwnd, int row);
void kit_list_draw(HWND hwnd, HDC dc);
HIMAGELIST kit_list_boxes(int before_them);

#endif
