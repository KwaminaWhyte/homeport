/* The variables of a converted DLL as its file has them. Windows maps a DLL anew each time it is loaded after it was freed; here its memory
 * stays where it is, so what the DLL may write to is kept before it first runs, and put back before it runs again. */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct ModuleData {
    unsigned char *at, *kept;
    size_t size, filled; /* the rest are zeros */
    struct ModuleData *next;
} ModuleData;

static inline uint32_t module_data_u32(const unsigned char *at) { uint32_t value; memcpy(&value, at, 4); return value; }
static inline uint32_t module_data_u16(const unsigned char *at) { return (uint32_t)at[0] | (uint32_t)at[1] << 8; }

/* Called with the DLL's place in memory each time before its DllMain is told of the process. *first holds what was kept. */
static inline void module_data_fresh(ModuleData **first, unsigned char *image)
{
    enum { WRITABLE = (int)0x80000000 }; /* IMAGE_SCN_MEM_WRITE */
    for (const ModuleData *part = *first; part; part = part->next) {
        if (part->filled) memcpy(part->at, part->kept, part->filled);
        memset(part->at + part->filled, 0, part->size - part->filled);
    }
    if (*first) return;
    const unsigned char *pe = image + module_data_u32(image + 0x3c), *section = pe + 24 + module_data_u16(pe + 20);
    const uint32_t image_size = module_data_u32(pe + 24 + 56);
    for (uint32_t i = 0; i < module_data_u16(pe + 6); ++i, section += 40) {
        const uint32_t address = module_data_u32(section + 12), size = module_data_u32(section + 8), raw = module_data_u32(section + 16);
        if (!(module_data_u32(section + 36) & (uint32_t)WRITABLE) || address >= image_size) continue;
        const uint32_t pages = (size + 0xfff) & ~0xfffu; /* a section ends with its last page, however much of it the file has */
        size_t whole = !size || (raw > size && raw < pages) ? raw : raw >= pages ? pages : size;
        if (whole > image_size - address) whole = image_size - address;
        ModuleData *part = calloc(1, sizeof *part);
        if (!part) return;
        *part = (ModuleData){.at = image + address, .size = whole, .filled = whole, .next = *first};
        while (part->filled && !part->at[part->filled - 1]) --part->filled;
        if (part->filled && !(part->kept = malloc(part->filled))) { free(part); return; }
        if (part->filled) memcpy(part->kept, part->at, part->filled);
        *first = part;
    }
}
