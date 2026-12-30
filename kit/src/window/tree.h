/* The items of a tree view, for tree_items.c, which keeps them, and tree_view.c, which shows them and answers the player. */
#ifndef KIT_TREE_H
#define KIT_TREE_H

#include "window.h"

#include <commctrl.h>

typedef struct Node {
    struct Node *parent, *first, *last, *before, *after;
    HTREEITEM handle;
    char *text; /* NULL when the program is asked each time */
    LPARAM data;
    UINT state;
    int image, chosen_image, high; /* high: in rows, for the program alone */
    int children;                  /* as the program said, or AUTOMATIC */
} Node;

typedef struct Tree {
    Node root;
    Node **nodes; /* by handle; a handle is never given twice, as programs keep them */
    int slots, room, items;
    Node *caret, *drop;
    int top; /* the first row that shows */
    HIMAGELIST images, states;
    int indent, tall; /* tall: 0 for what the font needs */
    COLORREF color, back;
    bool wide; /* the program's texts have 16-bit letters */
    HTREEITEM pressed;
    POINT press;
    bool sliding;
} Tree;

enum { AUTOMATIC = -2, TEXT_ROOM = 260 };

/* tree_view.c */
Tree *kit_tree_of(HWND hwnd); /* NULL once it is gone, which any notification can do */
LRESULT kit_tree_notify(HWND hwnd, UINT code, UINT action, const Node *old, const Node *now, POINT point);
bool kit_tree_select(HWND hwnd, Node *node, UINT action);
void kit_tree_changed(HWND hwnd);
/* What the program gives only when asked: these parts of an item, into `item`, whose text is a buffer of TEXT_ROOM. */
void kit_tree_ask(HWND hwnd, Node *node, TVITEMA *item);

/* tree_items.c */
Node *kit_tree_node(Tree *tree, HTREEITEM handle); /* the root for TVI_ROOT, NULL for one that is gone */
HTREEITEM kit_tree_insert(HWND hwnd, const TVINSERTSTRUCTA *what);
bool kit_tree_delete(HWND hwnd, HTREEITEM handle); /* TVI_ROOT or NULL for all */
bool kit_tree_get(HWND hwnd, TVITEMA *item);
bool kit_tree_set(HWND hwnd, const TVITEMA *item);
bool kit_tree_sort(HWND hwnd, HTREEITEM parent, PFNTVCOMPARE compare, LPARAM data); /* by text without a function */
Node *kit_tree_next_shown(const Node *node);
Node *kit_tree_before_shown(const Tree *tree, const Node *node);
int kit_tree_row(const Tree *tree, const Node *node); /* -1 below a closed one */
Node *kit_tree_at_row(const Tree *tree, int row);
int kit_tree_rows(const Tree *tree);
bool kit_tree_below(const Node *node, const Node *above); /* or the same */

#endif
