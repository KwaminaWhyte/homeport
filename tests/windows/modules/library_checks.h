// What a program finds of its DLLs in memory, for both sizes: the list in the process block, and what windows are made of.
API void *__stdcall LoadMenuA(void *, const char *); API int __stdcall GetMenuItemCount(void *); API int __stdcall DestroyMenu(void *);
API void *__stdcall CreateDialogParamA(void *, const char *, void *, void *, void *); API int __stdcall DestroyWindow(void *);
API int __stdcall GetWindowTextA(void *, char *, int); API void *__stdcall GetDlgItem(void *, int); API void *__stdcall LoadAcceleratorsA(void *, const char *);
API void *__stdcall LoadBitmapA(void *, const char *); API int __stdcall GetObjectA(void *, int, void *);

struct Text { unsigned short bytes, room; const wchar_t *text; };
struct Link { Link *next, *last; };
struct Listed { Link loaded, placed, begun; void *base, *entry; u32 size; Text path, name; };
struct Loader { u32 size, ready; void *unused; Link loaded, placed, begun; };
struct Block { u32 flags; void *unused, *base; Loader *loader; struct { u32 size[4]; void *more[5]; Text folder; void *handle; Text path, image, line; } *start; };
static Block *process_block()
{
#ifdef _WIN64
    Block *block;
    __asm__("movq %%gs:0x60, %0" : "=r"(block));
    return block;
#else
    __asm { mov eax, fs:[30h] }
#endif
}
static bool ends_with(const Text &text, const char *end)
{
    u32 size = 0;
    while (end[size]) ++size;
    if (text.bytes / 2 < size || text.room != text.bytes + 2) return false;
    for (u32 i = 0; i < size; ++i) if ((text.text[text.bytes / 2 - size + i] | 32) != (end[i] | 32)) return false;
    return true;
}
static int listed(const void *base, const char *name) // how many of the three lists know it
{
    Loader *loader = process_block()->loader;
    int count = 0;
    Link *const heads[] = {&loader->loaded, &loader->placed, &loader->begun};
    for (int list = 0; list < 3; ++list) {
        for (Link *link = heads[list]->next; link != heads[list]; link = link->next) {
            const Listed *one = (const Listed *)(link - list);
            if (link->next->last != link) return -1;
            count += one->base == base && one->size >= 0x1000 && ends_with(one->name, name) && ends_with(one->path, name) && one->path.bytes > one->name.bytes;
        }
    }
    return count;
}
static bool program_listed(void *base)
{
    char path[300];
    const char *name = path;
    GetModuleFileNameA(base, path, 300);
    for (const char *at = path; *at; ++at) if (*at == '\\') name = at + 1;
    const Block *block = process_block();
    const Listed *first = (const Listed *)block->loader->loaded.next;
    return block->base == base && first->base == base && listed(base, name) == 2 && ends_with(block->start->image, name) && block->start->line.bytes;
}
static bool makes_windows(void *library)
{
    void *menu = LoadMenuA(library, (const char *)5), *dialog = CreateDialogParamA(library, (const char *)6, nullptr, nullptr, nullptr);
    struct { int type, width, height, row; unsigned short planes, bits; void *data; } picture = {};
    char title[40] = {}, inside[40] = {};
    const bool named = dialog && GetWindowTextA(dialog, title, 40) == 12 && title[0] == 'F' && GetWindowTextA(GetDlgItem(dialog, 77), inside, 40) == 6 && inside[0] == 'i';
    if (dialog) DestroyWindow(dialog);
    const bool good = menu && GetMenuItemCount(menu) == 3 && named && LoadAcceleratorsA(library, (const char *)9)
        && GetObjectA(LoadBitmapA(library, (const char *)12), sizeof picture, &picture) && picture.width == 2 && picture.height == 1;
    if (menu) DestroyMenu(menu);
    return good;
}
