// Uniscribe (usp10): from text to the glyphs of a line. Every character becomes one glyph from left to right, as in the scripts of
// Europe; letters that join, swap places or run from right to left are drawn one by one.
#include "bridge64.h"

#include <algorithm>
#include <vector>

struct Item { int place; uint16_t script, state; }; // SCRIPT_ITEM with its SCRIPT_ANALYSIS
struct Offset { LONG across, up; };
enum : uint16_t { CLUSTER_START = 1 << 4, ZERO_WIDTH = 1 << 6 };                            // SCRIPT_VISATTR
enum : uint8_t { SOFT_BREAK = 1, WHITE_SPACE = 2, CHAR_STOP = 4, WORD_STOP = 8 };            // SCRIPT_LOGATTR
static const HRESULT PENDING = static_cast<HRESULT>(0x8000000au);

static bool is_space(WCHAR c) { return c == ' ' || (c >= 9 && c <= 13) || c == 0x3000; }
static bool is_wide(WCHAR c) { return (c >= 0x3040 && c < 0xa000) || (c >= 0xac00 && c < 0xd7a4) || (c >= 0xf900 && c < 0xfb00); } // a line may end after each
static bool is_second(WCHAR c) { return c >= 0xdc00 && c < 0xe000; }

static HRESULT own_ScriptItemize(const WCHAR *text, int count, int room, const void *, const uint16_t *state, Item *out, int *made)
{
    if (!text || count <= 0 || !out || room < 2) return E_INVALIDARG;
    const uint16_t first = state ? *state : 0;
    out[0] = {0, 0, first}, out[1] = {count, 0, first};
    if (made) *made = 1;
    return S_OK;
}
static HRESULT own_ScriptShape(HDC dc, void **, const WCHAR *text, int count, int room, void *, WORD *glyphs, WORD *cluster, WORD *shown, int *made)
{
    if (!dc) return PENDING;
    if (count > room) return E_OUTOFMEMORY;
    std::vector<WORD> found(static_cast<size_t>(count) + 1);
    if (GetGlyphIndicesW(dc, text, count, found.data(), GGI_MARK_NONEXISTING_GLYPHS) == GDI_ERROR) return E_FAIL;
    int n = 0;
    for (int i = 0; i < count; ++i) {
        if (i && is_second(text[i])) { cluster[i] = static_cast<WORD>(n - 1); continue; } // both halves of a character are one glyph
        cluster[i] = static_cast<WORD>(n);
        glyphs[n] = found[static_cast<size_t>(i)] == 0xffff ? 0 : found[static_cast<size_t>(i)];
        shown[n++] = CLUSTER_START | (text[i] < ' ' || (text[i] >= 0x200b && text[i] <= 0x200f) ? ZERO_WIDTH : 0);
    }
    *made = n;
    return S_OK;
}
static HRESULT own_ScriptPlace(HDC dc, void **, const WORD *glyphs, int count, const WORD *shown, void *, int *advances, Offset *offsets, ABC *all)
{
    if (!dc) return PENDING;
    std::vector<ABC> widths(static_cast<size_t>(std::max(count, 1)));
    if (count && !GetCharABCWidthsI(dc, 0, static_cast<UINT>(count), const_cast<WORD *>(glyphs), widths.data())) return E_FAIL;
    int total = 0;
    for (int i = 0; i < count; ++i) {
        const ABC &w = widths[static_cast<size_t>(i)];
        advances[i] = shown && shown[i] & ZERO_WIDTH ? 0 : w.abcA + static_cast<int>(w.abcB) + w.abcC;
        if (offsets) offsets[i] = {0, 0};
        total += advances[i];
    }
    if (all) {
        *all = {};
        if (count) all->abcA = widths[0].abcA, all->abcC = widths[static_cast<size_t>(count) - 1].abcC;
        all->abcB = static_cast<UINT>(total - all->abcA - all->abcC);
    }
    return S_OK;
}
// The order of runs with different directions in one line: from the highest level down, whatever is at that level or above is turned round.
static HRESULT own_ScriptLayout(int count, const BYTE *levels, int *logical, int *visual)
{
    std::vector<int> order(static_cast<size_t>(std::max(count, 0)));
    for (int i = 0; i < count; ++i) order[static_cast<size_t>(i)] = i;
    int most = 0;
    for (int i = 0; i < count; ++i) most = std::max<int>(most, levels[i]);
    for (int level = most; level > 0; --level) {
        for (int i = 0; i < count; ++i) {
            if (levels[order[static_cast<size_t>(i)]] < level) continue;
            int end = i;
            while (end < count && levels[order[static_cast<size_t>(end)]] >= level) ++end;
            std::reverse(order.begin() + i, order.begin() + end);
            i = end;
        }
    }
    for (int i = 0; i < count; ++i) {
        if (logical) logical[i] = order[static_cast<size_t>(i)];
        if (visual) visual[order[static_cast<size_t>(i)]] = i;
    }
    return S_OK;
}
static HRESULT own_ScriptGetLogicalWidths(const void *, int count, int glyphs, const int *widths, const WORD *cluster, const WORD *, int *out)
{
    for (int i = 0; i < count;) {
        int end = i + 1, all = 0;
        while (end < count && cluster[end] == cluster[i]) ++end;
        for (int g = cluster[i], last = end < count ? cluster[end] : glyphs; g < last; ++g) all += widths[g];
        for (int k = i; k < end; ++k) out[k] = all / (end - i) + (k - i < all % (end - i));
        i = end;
    }
    return S_OK;
}
static HRESULT own_ScriptBreak(const WCHAR *text, int count, const void *, uint8_t *out)
{
    for (int i = 0; i < count; ++i) {
        const bool after_space = i && is_space(text[i - 1]);
        out[i] = is_space(text[i]) ? WHITE_SPACE : 0;
        if (!is_second(text[i])) out[i] |= CHAR_STOP;
        if (!is_space(text[i]) && (!i || after_space)) out[i] |= WORD_STOP;
        if (i && !is_space(text[i]) && (after_space || is_wide(text[i]) || is_wide(text[i - 1]))) out[i] |= SOFT_BREAK;
    }
    return S_OK;
}
static HRESULT own_ScriptFreeCache(void **cache) { return cache ? *cache = nullptr, S_OK : E_INVALIDARG; }

BRIDGE_TABLE64(guest_script64) {
    OWN64(ScriptItemize), OWN64(ScriptShape), OWN64(ScriptPlace), OWN64(ScriptLayout), OWN64(ScriptGetLogicalWidths), OWN64(ScriptBreak), OWN64(ScriptFreeCache),
    {nullptr, nullptr, nullptr},
};
