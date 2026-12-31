/* The process block and its list of the modules that run, for both sizes of program. The fields are those that winternl.h and
 * Microsoft's debugger show. The list has the program and its own converted DLLs; Windows' libraries are not in memory here, so they are not in it.
 * runtime.c and runtime64.c say how wide a word is before they include this:
 *   BlockWord, BLOCK_WORD(address), block_room(size)   a word, one in memory, and zeroed memory of the program's */
#pragma once
#include <string.h>

enum { WIDE = sizeof(BlockWord), PLACES = 2 * WIDE /* a list's two words, and a text's */, ENTRY_SIZE = 40 * WIDE, LOADER = 0x800, PARAMETERS = 0x900,
       IMAGE_BASE = 2 * WIDE, LOADER_AT = 3 * WIDE, PARAMETERS_AT = 4 * WIDE, HEAP_AT = 6 * WIDE, LISTS = WIDE == 8 ? 0x10 : 0xc,
       OF_BASE = 3 * PLACES, OF_NAMES = OF_BASE + 3 * WIDE, OF_FLAGS = OF_NAMES + 2 * PLACES };
static BlockWord process_block;
static BlockWord module_entries[1 + 1024]; /* the program, then its DLLs */

static void block_text(BlockWord at, const WCHAR *text)
{
    const size_t size = lstrlenW(text) * sizeof *text;
    const BlockWord copy = block_room((uint32_t)size + 2);
    memcpy(&M8(copy), text, size);
    M16(at) = (uint16_t)size, M16(at + 2) = (uint16_t)(size + 2), BLOCK_WORD(at + WIDE) = copy;
}
/* In the order in which they were loaded, in which they lie in memory (Windows keeps the same order there), and in which they began. */
static void block_list_module(size_t which, const char *name, BlockWord base, BlockWord entry, uint32_t size)
{
    if (which >= sizeof module_entries / sizeof *module_entries || module_entries[which]) return;
    WCHAR path[1024], *end = path;
    GetModuleFileNameW(NULL, path, 700);
    for (WCHAR *c = path; *c; ++c) if (*c == '\\') end = c + 1;
    for (size_t i = 0; name && i < 300 && (end[i] = (unsigned char)name[i]); ++i) end[i + 1] = 0;
    for (WCHAR *c = end; *c; ++c) if (*c == '\\' || *c == '/') end = c + 1;
    const BlockWord at = module_entries[which] = block_room(ENTRY_SIZE), lists = process_block + LOADER + LISTS;
    for (uint32_t list = 0; list < 3u - !which; ++list) { /* the program itself has no DllMain */
        const BlockWord head = lists + list * PLACES, link = at + list * PLACES, last = BLOCK_WORD(head + WIDE);
        BLOCK_WORD(link) = head, BLOCK_WORD(link + WIDE) = last, BLOCK_WORD(last) = link, BLOCK_WORD(head + WIDE) = link;
    }
    BLOCK_WORD(at + OF_BASE) = base, BLOCK_WORD(at + OF_BASE + WIDE) = entry, M32(at + OF_BASE + 2 * WIDE) = size;
    block_text(at + OF_NAMES, path), block_text(at + OF_NAMES + PLACES, end);
    M32(at + OF_FLAGS) = which ? 0x4004 : 0x4000; /* a DLL, and it began */
    M16(at + OF_FLAGS + 4) = 0xffff, M16(at + OF_FLAGS + 6) = 0xffff;
}
static void block_forget_module(size_t which)
{
    if (which >= sizeof module_entries / sizeof *module_entries || !module_entries[which]) return;
    const BlockWord at = module_entries[which];
    for (uint32_t list = 0; list < 3; ++list) {
        const BlockWord next = BLOCK_WORD(at + list * PLACES), last = BLOCK_WORD(at + list * PLACES + WIDE);
        BLOCK_WORD(last) = next, BLOCK_WORD(next + WIDE) = last;
    }
    module_entries[which] = 0; /* the entry itself stays: a program may be at it */
}
/* The block is in zeroed memory of 4096 bytes. */
static void make_process_block(BlockWord at, BlockWord image, BlockWord entry, uint32_t size, BlockWord heap)
{
    const BlockWord loader = at + LOADER, parameters = at + PARAMETERS;
    process_block = at;
    BLOCK_WORD(at + IMAGE_BASE) = image, BLOCK_WORD(at + LOADER_AT) = loader, BLOCK_WORD(at + PARAMETERS_AT) = parameters;
    BLOCK_WORD(at + HEAP_AT) = heap;
    M32(loader) = LISTS + 3 * PLACES + 3 * WIDE, M8(loader + 4) = 1;
    for (BlockWord list = loader + LISTS; list < loader + LISTS + 3 * PLACES; list += PLACES) BLOCK_WORD(list) = BLOCK_WORD(list + WIDE) = list;
    SYSTEM_INFO system;
    GetSystemInfo(&system);
    M32(at + (WIDE == 8 ? 0xb8 : 0x64)) = system.dwNumberOfProcessors;
    const BlockWord version = at + (WIDE == 8 ? 0x118 : 0xa4);
    M32(version) = 10, M16(version + 8) = 19045, M32(version + 12) = 2;
    WCHAR text[1024];
    GetModuleFileNameW(NULL, text, 1024);
    block_text(parameters + (WIDE == 8 ? 0x60 : 0x38), text);
    const char *line = GetCommandLineA();
    const int length = (int)strlen(line) + 1;
    WCHAR *wide = calloc(length, sizeof *wide);
    MultiByteToWideChar(CP_ACP, 0, line, length, wide, length);
    block_text(parameters + (WIDE == 8 ? 0x70 : 0x40), wide);
    free(wide);
    M32(parameters) = M32(parameters + 4) = 0x700, M32(parameters + 8) = 1; /* its size, and that its texts have addresses, no distances */
    block_list_module(0, NULL, image, entry, size);
}
