/* The items of a tree view: made, changed, sorted and deleted. */
#include "tree.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { FIRST_HANDLE = 0x10000 }; /* so that none looks like a small number */

Node *kit_tree_node(Tree *tree, HTREEITEM handle)
{
    uintptr_t at = (uintptr_t)handle - FIRST_HANDLE;
    if (handle == TVI_ROOT) return &tree->root;
    return at < (uintptr_t)tree->slots ? tree->nodes[at] : NULL;
}

bool kit_tree_below(const Node *node, const Node *above)
{
    while (node && node != above) node = node->parent;
    return node != NULL;
}

Node *kit_tree_next_shown(const Node *node)
{
    if (node->first && node->state & TVIS_EXPANDED) return node->first;
    while (node && !node->after) node = node->parent;
    return node ? node->after : NULL;
}

Node *kit_tree_before_shown(const Tree *tree, const Node *node)
{
    Node *before = node->before;
    if (!before) return node->parent == &tree->root ? NULL : node->parent;
    while (before->last && before->state & TVIS_EXPANDED) before = before->last;
    return before;
}

int kit_tree_row(const Tree *tree, const Node *node)
{
    int row = 0;
    for (const Node *at = tree->root.first; at; at = kit_tree_next_shown(at), ++row) if (at == node) return row;
    return -1;
}

Node *kit_tree_at_row(const Tree *tree, int row)
{
    Node *at = row < 0 ? NULL : tree->root.first;
    while (at && row-- > 0) at = kit_tree_next_shown(at);
    return at;
}

int kit_tree_rows(const Tree *tree)
{
    int rows = 0;
    for (const Node *at = tree->root.first; at; at = kit_tree_next_shown(at)) ++rows;
    return rows;
}

static void unlink_node(Node *node)
{
    Node *parent = node->parent;
    *(node->before ? &node->before->after : &parent->first) = node->after;
    *(node->after ? &node->after->before : &parent->last) = node->before;
    node->before = node->after = NULL;
}

static void link_after(Node *parent, Node *before, Node *node) /* before NULL: as the first */
{
    node->parent = parent, node->before = before, node->after = before ? before->after : parent->first;
    *(before ? &before->after : &parent->first) = node;
    *(node->after ? &node->after->before : &parent->last) = node;
}

static void set_parts(Node *node, const TVITEMA *item)
{
    if (item->mask & TVIF_TEXT) {
        char *text = item->pszText == LPSTR_TEXTCALLBACKA ? NULL : strdup(item->pszText ? item->pszText : "");
        free(node->text);
        node->text = text;
    }
    if (item->mask & TVIF_IMAGE) node->image = item->iImage;
    if (item->mask & TVIF_SELECTEDIMAGE) node->chosen_image = item->iSelectedImage;
    if (item->mask & TVIF_CHILDREN) node->children = item->cChildren;
    if (item->mask & TVIF_PARAM) node->data = item->lParam;
    if (item->mask & TVIF_STATE) node->state = (node->state & ~item->stateMask) | (item->state & item->stateMask);
}

/* The text for a comparison, in a buffer of TEXT_ROOM when the program is asked for it. */
static const char *text_of(HWND hwnd, Node *node, char *room)
{
    if (node->text) return node->text;
    TVITEMA item = {.mask = TVIF_TEXT, .pszText = room, .cchTextMax = TEXT_ROOM};
    kit_tree_ask(hwnd, node, &item);
    return room;
}

HTREEITEM kit_tree_insert(HWND hwnd, const TVINSERTSTRUCTA *what)
{
    Tree *tree = kit_tree_of(hwnd);
    Node *parent = what->hParent ? kit_tree_node(tree, what->hParent) : &tree->root, *before = NULL;
    if (!parent) return NULL;
    if (tree->slots == tree->room) {
        Node **more = realloc(tree->nodes, (size_t)(tree->room * 2 + 64) * sizeof *more);
        if (!more) return NULL;
        tree->nodes = more, tree->room = tree->room * 2 + 64;
    }
    Node *node = calloc(1, sizeof *node);
    if (!node) return NULL;
    node->children = AUTOMATIC, node->high = 1;
    TVITEMA item;
    memcpy(&item, &what->itemex, sizeof item);
    set_parts(node, &item);
    if (!node->text && !(item.mask & TVIF_TEXT)) node->text = strdup("");
    if (item.mask & TVIF_INTEGRAL) node->high = max(what->itemex.iIntegral, 1);
    node->handle = (HTREEITEM)(uintptr_t)(FIRST_HANDLE + tree->slots);
    tree->nodes[tree->slots++] = node, ++tree->items;
    if (what->hInsertAfter == TVI_FIRST) before = NULL;
    else if (what->hInsertAfter == TVI_SORT) {
        char mine[TEXT_ROOM] = "", other[TEXT_ROOM] = "";
        const char *text = text_of(hwnd, node, mine);
        for (Node *at = parent->first; at && lstrcmpiA(text_of(hwnd, at, other), text) <= 0; at = at->after) before = at;
    } else {
        before = kit_tree_node(tree, what->hInsertAfter);
        if (!before || before->parent != parent) before = parent->last;
    }
    link_after(parent, before, node);
    HTREEITEM handle = node->handle;
    if (node->state & TVIS_SELECTED) node->state &= ~(UINT)TVIS_SELECTED, kit_tree_select(hwnd, node, TVC_UNKNOWN);
    kit_tree_changed(hwnd);
    return handle;
}

/* Tells of each one, and gives its room back. The program may do anything meanwhile but keep the item. */
static void remove_node(HWND hwnd, HTREEITEM handle)
{
    Tree *tree = kit_tree_of(hwnd);
    Node *node = tree ? kit_tree_node(tree, handle) : NULL;
    while (node && node->first) {
        remove_node(hwnd, node->first->handle);
        tree = kit_tree_of(hwnd), node = tree ? kit_tree_node(tree, handle) : NULL;
    }
    if (!node) return;
    tree->nodes[(uintptr_t)handle - FIRST_HANDLE] = NULL, --tree->items;
    if (tree->caret == node) tree->caret = NULL;
    if (tree->drop == node) tree->drop = NULL;
    unlink_node(node);
    kit_tree_notify(hwnd, TVN_DELETEITEMA, 0, node, NULL, (POINT){0, 0});
    free(node->text), free(node);
}

bool kit_tree_delete(HWND hwnd, HTREEITEM handle)
{
    Tree *tree = kit_tree_of(hwnd);
    if (!handle || handle == TVI_ROOT) {
        if (tree->caret) tree->caret->state &= ~(UINT)TVIS_SELECTED, tree->caret = NULL;
        while ((tree = kit_tree_of(hwnd)) && tree->root.first) remove_node(hwnd, tree->root.first->handle);
    } else {
        Node *node = kit_tree_node(tree, handle);
        if (!node) return false;
        if (tree->caret && kit_tree_below(tree->caret, node)) { /* its neighbour is the chosen one from now on */
            Node *next = node->after ? node->after : node->before ? node->before : node->parent == &tree->root ? NULL : node->parent;
            kit_tree_select(hwnd, next, TVC_UNKNOWN);
        }
        remove_node(hwnd, handle);
    }
    if (kit_tree_of(hwnd)) kit_tree_changed(hwnd);
    return true;
}

bool kit_tree_get(HWND hwnd, TVITEMA *item)
{
    enum { ASKED = TVIF_TEXT | TVIF_IMAGE | TVIF_SELECTEDIMAGE | TVIF_CHILDREN };
    Node *node = kit_tree_node(kit_tree_of(hwnd), item->hItem);
    if (!node || !node->parent) return false;
    char room[TEXT_ROOM] = "";
    TVITEMA asked = {.pszText = room, .cchTextMax = TEXT_ROOM};
    UINT wanted = item->mask & ASKED;
    if (wanted & TVIF_TEXT && !node->text) asked.mask |= TVIF_TEXT;
    if (wanted & TVIF_IMAGE && node->image == I_IMAGECALLBACK) asked.mask |= TVIF_IMAGE;
    if (wanted & TVIF_SELECTEDIMAGE && node->chosen_image == I_IMAGECALLBACK) asked.mask |= TVIF_SELECTEDIMAGE;
    if (wanted & TVIF_CHILDREN && node->children == I_CHILDRENCALLBACK) asked.mask |= TVIF_CHILDREN;
    if (asked.mask) {
        kit_tree_ask(hwnd, node, &asked);
        Tree *tree = kit_tree_of(hwnd);
        if (!tree || kit_tree_node(tree, item->hItem) != node) return false;
    }
    if (item->mask & TVIF_TEXT && item->pszText && item->cchTextMax > 0) snprintf(item->pszText, (size_t)item->cchTextMax, "%s", node->text ? node->text : room);
    if (item->mask & TVIF_IMAGE) item->iImage = asked.mask & TVIF_IMAGE ? asked.iImage : node->image;
    if (item->mask & TVIF_SELECTEDIMAGE) item->iSelectedImage = asked.mask & TVIF_SELECTEDIMAGE ? asked.iSelectedImage : node->chosen_image;
    if (item->mask & TVIF_CHILDREN) item->cChildren = asked.mask & TVIF_CHILDREN ? asked.cChildren : node->children == AUTOMATIC ? node->first != NULL : node->children;
    if (item->mask & TVIF_PARAM) item->lParam = node->data;
    if (item->mask & TVIF_STATE) item->state = node->state; /* all of it, whatever the mask says */
    return true;
}

bool kit_tree_set(HWND hwnd, const TVITEMA *item)
{
    Node *node = kit_tree_node(kit_tree_of(hwnd), item->hItem);
    if (!node || !node->parent) return false;
    set_parts(node, item);
    kit_tree_changed(hwnd);
    return true;
}

bool kit_tree_sort(HWND hwnd, HTREEITEM handle, PFNTVCOMPARE compare, LPARAM data)
{
    Tree *tree = kit_tree_of(hwnd);
    Node *parent = handle ? kit_tree_node(tree, handle) : &tree->root;
    int count = 0, used = 0;
    if (!parent) return false;
    for (Node *at = parent->first; at; at = at->after) ++count;
    Node **list = malloc((size_t)max(count, 1) * sizeof *list);
    if (!list) return false;
    for (Node *at = parent->first; at; at = at->after) { /* equal ones stay in order */
        char mine[TEXT_ROOM] = "", other[TEXT_ROOM] = "";
        const char *text = compare ? NULL : text_of(hwnd, at, mine);
        int low = 0, high = used;
        while (low < high) {
            int middle = (low + high) / 2;
            if ((compare ? compare(list[middle]->data, at->data, data) : lstrcmpiA(text_of(hwnd, list[middle], other), text)) <= 0) low = middle + 1;
            else high = middle;
        }
        memmove(&list[low + 1], &list[low], (size_t)(used++ - low) * sizeof *list);
        list[low] = at;
    }
    parent->first = parent->last = NULL;
    for (int i = 0; i < used; ++i) link_after(parent, parent->last, list[i]);
    free(list);
    kit_tree_changed(hwnd);
    return true;
}
