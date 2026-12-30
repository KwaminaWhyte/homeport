// Palettes. Drawing uses RGB colours, so one that is selected or realized changes nothing: they are kept for what the program asks of them.
#include "bridge.h"

#include <algorithm>
#include <unordered_map>

namespace {

enum : uint32_t { FIRST = 0x40000000u, LARGEST = 1024, SYSTEM = 0 }; // the program sees these numbers as handles
struct Palette { bool used; std::vector<PALETTEENTRY> entries; };
std::vector<Palette> palettes;
std::unordered_map<uint32_t, uint32_t> selected;

uint32_t make(std::vector<PALETTEENTRY> entries)
{
    palettes.push_back({true, std::move(entries)});
    return FIRST + static_cast<uint32_t>(palettes.size() - 1);
}
// The 20 colours that Windows itself uses, which are also DEFAULT_PALETTE.
const PALETTEENTRY WINDOWS[20] = {{0, 0, 0, 0}, {128, 0, 0, 0}, {0, 128, 0, 0}, {128, 128, 0, 0}, {0, 0, 128, 0}, {128, 0, 128, 0}, {0, 128, 128, 0}, {192, 192, 192, 0}, {192, 220, 192, 0}, {166, 202, 240, 0},
    {255, 251, 240, 0}, {160, 160, 164, 0}, {128, 128, 128, 0}, {255, 0, 0, 0}, {0, 255, 0, 0}, {255, 255, 0, 0}, {0, 0, 255, 0}, {255, 0, 255, 0}, {0, 255, 255, 0}, {255, 255, 255, 0}};
void need_default() { if (palettes.empty()) make({WINDOWS, WINDOWS + 20}); }

Palette *palette_at(uint32_t handle)
{
    need_default();
    uint32_t index = handle - FIRST;
    return index < palettes.size() && palettes[index].used ? &palettes[index] : nullptr;
}

void bridge_CreatePalette(Cpu *c)
{
    need_default();
    uint32_t at = argument(c, 0), count = at ? M16(at + 2) : 0;
    if (!count || count > LARGEST) return SetLastError(ERROR_INVALID_PARAMETER), finish(c, 0, 1);
    auto first = pointer<PALETTEENTRY>(at + 4);
    finish(c, make({first, first + count}), 1);
}
void bridge_CreateHalftonePalette(Cpu *c) // Windows' colours at both ends, and an even spread of the others
{
    need_default();
    std::vector<PALETTEENTRY> all(WINDOWS, WINDOWS + 10);
    for (int i = 0; i < 216; ++i) all.push_back({static_cast<BYTE>(i % 6 * 51), static_cast<BYTE>(i / 6 % 6 * 51), static_cast<BYTE>(i / 36 * 51), 0});
    for (int i = 0; i < 20; ++i) all.push_back({static_cast<BYTE>(8 + i * 12), static_cast<BYTE>(8 + i * 12), static_cast<BYTE>(8 + i * 12), 0});
    all.insert(all.end(), WINDOWS + 10, WINDOWS + 20);
    finish(c, make(std::move(all)), 1);
}
void bridge_SelectPalette(Cpu *c)
{
    need_default();
    uint32_t dc = argument(c, 0), palette = argument(c, 1), before = selected.count(dc) ? selected[dc] : FIRST + SYSTEM;
    if (!palette_at(palette)) return finish(c, 0, 3);
    selected[dc] = palette;
    finish(c, before, 3);
}
void bridge_RealizePalette(Cpu *c) { finish(c, 0, 1); } // no entry had to change
void bridge_ResizePalette(Cpu *c)
{
    Palette *p = palette_at(argument(c, 0));
    uint32_t count = argument(c, 1);
    bool good = p && count && count <= LARGEST;
    if (good) p->entries.resize(count);
    finish(c, good, 2);
}
template <bool Set> void entries(Cpu *c)
{
    Palette *p = palette_at(argument(c, 0));
    uint32_t start = argument(c, 1), count = argument(c, 2), at = argument(c, 3), have = p ? static_cast<uint32_t>(p->entries.size()) : 0;
    if (!at && !Set) return finish(c, have, 4);
    if (!p || !at || start >= have) return finish(c, 0, 4);
    count = std::min(count, have - start);
    if (Set) std::memcpy(&p->entries[start], &M8(at), count * sizeof(PALETTEENTRY));
    else std::memcpy(&M8(at), &p->entries[start], count * sizeof(PALETTEENTRY));
    finish(c, count, 4);
}
// The kit draws straight to RGB colours and has no system palette; report a neutral gray ramp.
void bridge_GetSystemPaletteEntries(Cpu *c)
{
    uint32_t start = argument(c, 1), count = argument(c, 2), to = argument(c, 3);
    if (!to) return finish(c, 0, 4);
    for (uint32_t i = 0; i < count; ++i) {
        uint8_t v = static_cast<uint8_t>((start + i) * 255 / (count > 1 ? count - 1 : 1));
        PALETTEENTRY e = {v, v, v, 0};
        std::memcpy(&M8(to + i * static_cast<uint32_t>(sizeof e)), &e, sizeof e);
    }
    finish(c, count, 4);
}
void bridge_GetNearestPaletteIndex(Cpu *c)
{
    Palette *p = palette_at(argument(c, 0));
    uint32_t color = argument(c, 1), best = 0;
    int nearest = INT32_MAX;
    if (!p) return finish(c, CLR_INVALID, 2);
    for (size_t i = 0; i < p->entries.size(); ++i) {
        const PALETTEENTRY &e = p->entries[i];
        int r = e.peRed - GetRValue(color), g = e.peGreen - GetGValue(color), b = e.peBlue - GetBValue(color), away = r * r + g * g + b * b;
        if (away < nearest) nearest = away, best = static_cast<uint32_t>(i);
    }
    finish(c, best, 2);
}

// What works on any object of the GDI.
enum { DEFAULT_PALETTE_ = 15, PALETTE_KIND = 5 };
void bridge_GetStockObject(Cpu *c)
{
    need_default();
    finish(c, argument(c, 0) == DEFAULT_PALETTE_ ? FIRST + SYSTEM : number_of(GetStockObject(static_cast<int>(argument(c, 0)))), 1);
}
void bridge_DeleteObject(Cpu *c)
{
    uint32_t handle = argument(c, 0);
    if (Palette *p = palette_at(handle)) {
        if (handle != FIRST + SYSTEM) *p = {};
        return finish(c, 1, 1);
    }
    finish(c, static_cast<uint32_t>(DeleteObject(object_or_number(handle))), 1);
}
void bridge_UnrealizeObject(Cpu *c)
{
    uint32_t handle = argument(c, 0);
    finish(c, palette_at(handle) ? 1 : static_cast<uint32_t>(UnrealizeObject(object_or_number(handle))), 1);
}
void bridge_GetObjectType(Cpu *c)
{
    uint32_t handle = argument(c, 0);
    finish(c, palette_at(handle) ? PALETTE_KIND + 0u : GetObjectType(object_or_number(handle)), 1);
}

} // namespace

uint32_t guest_palette_size(uint32_t handle)
{
    Palette *p = palette_at(handle);
    return p ? static_cast<uint32_t>(p->entries.size()) : 0;
}

BRIDGE_TABLE(guest_bridge_palettes) {
    OWN(CreatePalette), OWN(CreateHalftonePalette), OWN(SelectPalette), OWN(RealizePalette), OWN(ResizePalette), {"GetPaletteEntries", entries<false>}, {"SetPaletteEntries", entries<true>},
    OWN(GetSystemPaletteEntries), OWN(GetNearestPaletteIndex), OWN(GetStockObject), OWN(DeleteObject), OWN(UnrealizeObject), OWN(GetObjectType),
    {nullptr, nullptr},
};
