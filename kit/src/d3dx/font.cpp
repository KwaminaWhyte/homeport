/* ID3DXFont: text from the fonts that GDI has, each glyph kept in a texture and drawn as a sprite. Written for the kit from
 * Microsoft's D3DX reference. */
#include "drawing.h"

#include <algorithm>
#include <cstdio>
#include <new>
#include <unordered_map>
#include <vector>

extern "C" {
extern const GUID IID_ID3DXFont = {0xd79dbb70, 0x5f21, 0x4d36, {0xbb, 0xc2, 0xff, 0x52, 0x5c, 0x21, 0x3c, 0xdc}};
}

namespace {

/* GDI's number of a glyph, or a character with this bit for a font without outlines. */
constexpr UINT CHARACTER = 0x10000;
constexpr int LARGEST = 4096; /* pixels of a texture */

struct Glyph {
    int sheet = -1; /* none: nothing to see */
    RECT box = {};
    int left = 0, top = 0, advance = 0; /* from the upper left corner of its cell */
};
struct Sheet {
    IDirect3DTexture9 *texture;
    int size, x, y, row; /* where the next glyph goes, and how high the row is */
    bool changed;
};
struct Line {
    size_t first, last;
    int width;
};
using Text = std::vector<WCHAR>;

Text text_of(LPCWSTR text, INT count)
{
    Text out;
    for (INT i = 0; text && (count < 0 || i < count) && text[i]; ++i) out.push_back(text[i]);
    return out;
}
Text text_of(LPCSTR text, INT count)
{
    int length = 0;
    while (text && (count < 0 || length < count) && text[length]) ++length;
    Text out(size_t(length) + 1);
    out.resize(size_t(length ? std::max(MultiByteToWideChar(CP_ACP, 0, text, length, out.data(), length), 0) : 0));
    return out;
}

class Font final : public KitD3dxObject<ID3DXFont> {
public:
    Font(IDirect3DDevice9 *device, const D3DXFONT_DESCW &desc) : KitD3dxObject(device, IID_ID3DXFont), desc_(desc) {}

    HRESULT open()
    {
        LOGFONTW wanted = {};
        wanted.lfHeight = desc_.Height, wanted.lfWidth = LONG(desc_.Width), wanted.lfWeight = LONG(desc_.Weight), wanted.lfItalic = desc_.Italic != 0;
        wanted.lfCharSet = desc_.CharSet, wanted.lfOutPrecision = desc_.OutputPrecision, wanted.lfQuality = desc_.Quality, wanted.lfPitchAndFamily = desc_.PitchAndFamily;
        std::copy(desc_.FaceName, desc_.FaceName + LF_FACESIZE, wanted.lfFaceName);
        dc_ = CreateCompatibleDC(nullptr);
        font_ = dc_ ? CreateFontIndirectW(&wanted) : nullptr;
        if (!font_) return E_FAIL;
        before_ = SelectObject(dc_, font_);
        SetTextColor(dc_, RGB(255, 255, 255)), SetBkColor(dc_, RGB(0, 0, 0)), SetBkMode(dc_, OPAQUE);
        return ::GetTextMetricsA(dc_, &metrics_) ? D3D_OK : E_FAIL;
    }

    HRESULT STDMETHODCALLTYPE GetDescA(D3DXFONT_DESCA *desc) override
    {
        if (!desc) return D3DERR_INVALIDCALL;
        std::memcpy(desc, &desc_, offsetof(D3DXFONT_DESCA, FaceName)); /* the same up to the name */
        std::memset(desc->FaceName, 0, sizeof desc->FaceName);
        WideCharToMultiByte(CP_ACP, 0, desc_.FaceName, -1, desc->FaceName, LF_FACESIZE - 1, nullptr, nullptr);
        return D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE GetDescW(D3DXFONT_DESCW *desc) override
    {
        if (!desc) return D3DERR_INVALIDCALL;
        *desc = desc_;
        return D3D_OK;
    }
    BOOL STDMETHODCALLTYPE GetTextMetricsA(TEXTMETRICA *metrics) override
    {
        if (metrics) *metrics = metrics_;
        return metrics != nullptr;
    }
    BOOL STDMETHODCALLTYPE GetTextMetricsW(TEXTMETRICW *metrics) override
    {
        if (!metrics) return FALSE;
        const TEXTMETRICA &m = metrics_;
        *metrics = {m.tmHeight, m.tmAscent, m.tmDescent, m.tmInternalLeading, m.tmExternalLeading, m.tmAveCharWidth, m.tmMaxCharWidth, m.tmWeight, m.tmOverhang,
                    m.tmDigitizedAspectX, m.tmDigitizedAspectY, WCHAR(BYTE(m.tmFirstChar)), WCHAR(BYTE(m.tmLastChar)), WCHAR(BYTE(m.tmDefaultChar)), WCHAR(BYTE(m.tmBreakChar)),
                    m.tmItalic, m.tmUnderlined, m.tmStruckOut, m.tmPitchAndFamily, m.tmCharSet};
        return TRUE;
    }
    HDC STDMETHODCALLTYPE GetDC() override { return dc_; }

    HRESULT STDMETHODCALLTYPE GetGlyphData(UINT number, LPDIRECT3DTEXTURE9 *texture, RECT *black_box, POINT *cell) override
    {
        if (texture) *texture = nullptr;
        const Glyph *glyph = number < CHARACTER ? glyph_of(number) : nullptr;
        if (!glyph) return D3DERR_INVALIDCALL;
        if (black_box) *black_box = glyph->box;
        if (cell) *cell = {glyph->advance, 0};
        if (texture && glyph->sheet >= 0) finish_sheets(), *texture = sheets_[size_t(glyph->sheet)].texture, (*texture)->AddRef();
        return D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE PreloadCharacters(UINT first, UINT last) override
    {
        for (UINT c = first; c <= std::min(last, 0xffffu); ++c) glyph_of(number_of(WCHAR(c)));
        return D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE PreloadGlyphs(UINT first, UINT last) override
    {
        for (UINT g = first; g <= std::min(last, 0xffffu) && glyph_of(g);) ++g;
        return D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE PreloadTextA(LPCSTR text, INT count) override { return text ? preload(text_of(text, count)) : D3DERR_INVALIDCALL; }
    HRESULT STDMETHODCALLTYPE PreloadTextW(LPCWSTR text, INT count) override { return text ? preload(text_of(text, count)) : D3DERR_INVALIDCALL; }

    INT STDMETHODCALLTYPE DrawTextA(LPD3DXSPRITE sprite, LPCSTR text, INT count, RECT *rect, DWORD format, D3DCOLOR color) override
    {
        return text ? draw(sprite, text_of(text, count), rect, format, color) : 0;
    }
    INT STDMETHODCALLTYPE DrawTextW(LPD3DXSPRITE sprite, LPCWSTR text, INT count, RECT *rect, DWORD format, D3DCOLOR color) override
    {
        return text ? draw(sprite, text_of(text, count), rect, format, color) : 0;
    }

    HRESULT STDMETHODCALLTYPE OnLostDevice() override
    {
        if (sprite_) sprite_->OnLostDevice();
        if (own_pool_ != D3DPOOL_MANAGED) forget();
        return D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE OnResetDevice() override { return sprite_ ? sprite_->OnResetDevice() : D3D_OK; }

private:
    ~Font() override
    {
        forget();
        if (sprite_) sprite_->Release();
        if (before_) SelectObject(dc_, before_);
        if (font_) DeleteObject(font_);
        if (dc_) DeleteDC(dc_);
    }
    void forget()
    {
        for (const Sheet &s : sheets_) s.texture->Release();
        sheets_.clear(), glyphs_.clear();
    }

    UINT number_of(WCHAR character)
    {
        const auto known = numbers_.find(character);
        if (known != numbers_.end()) return known->second;
        WORD glyph = 0;
        const UINT number = GetGlyphIndicesW(dc_, &character, 1, &glyph, 0) == GDI_ERROR ? CHARACTER | UINT(WORD(character)) : glyph;
        return numbers_[character] = number;
    }

    const Glyph *glyph_of(UINT number)
    {
        const auto known = glyphs_.find(number);
        if (known != glyphs_.end()) return &known->second;
        Glyph glyph;
        std::vector<BYTE> cells; /* how much of each pixel the glyph covers */
        int width = 0, height = 0;
        if (!(number & CHARACTER ? drawn_by_gdi(WCHAR(number), glyph, cells, width, height) : drawn_from_outline(number, glyph, cells, width, height))) return nullptr;
        if (std::any_of(cells.begin(), cells.end(), [](BYTE c) { return c != 0; }) && !place(cells, width, height, glyph)) return nullptr;
        return &(glyphs_[number] = glyph);
    }
    bool drawn_from_outline(UINT number, Glyph &glyph, std::vector<BYTE> &cells, int &width, int &height)
    {
        static const MAT2 same = {{0, 1}, {0, 0}, {0, 0}, {0, 1}};
        const bool hard = desc_.Quality == NONANTIALIASED_QUALITY;
        const UINT how = (hard ? GGO_BITMAP : GGO_GRAY8_BITMAP) | GGO_GLYPH_INDEX;
        GLYPHMETRICS m;
        const DWORD bytes = GetGlyphOutlineW(dc_, number, how, &m, 0, nullptr, &same);
        if (bytes == GDI_ERROR) return false;
        glyph.left = int(m.gmptGlyphOrigin.x), glyph.top = int(metrics_.tmAscent - m.gmptGlyphOrigin.y), glyph.advance = m.gmCellIncX;
        if (!bytes) return true;
        std::vector<BYTE> rows(bytes);
        if (GetGlyphOutlineW(dc_, number, how, &m, bytes, rows.data(), &same) == GDI_ERROR) return false;
        width = int(m.gmBlackBoxX), height = int(m.gmBlackBoxY);
        const size_t row = bytes / size_t(height);
        cells.resize(size_t(width) * size_t(height));
        for (size_t y = 0; y < size_t(height); ++y) {
            for (size_t x = 0; x < size_t(width); ++x) {
                cells[y * size_t(width) + x] = hard ? (rows[y * row + x / 8] >> (7 - x % 8) & 1 ? 255 : 0) : BYTE(rows[y * row + x] * 255 / 64);
            }
        }
        return true;
    }
    bool drawn_by_gdi(WCHAR character, Glyph &glyph, std::vector<BYTE> &cells, int &width, int &height)
    {
        SIZE size;
        if (!GetTextExtentPoint32W(dc_, &character, 1, &size)) return false;
        glyph.advance = width = int(size.cx), height = int(size.cy);
        if (width <= 0 || height <= 0) return true;
        BITMAPINFO info = {};
        info.bmiHeader.biSize = sizeof info.bmiHeader, info.bmiHeader.biWidth = width, info.bmiHeader.biHeight = -height;
        info.bmiHeader.biPlanes = 1, info.bmiHeader.biBitCount = 32;
        void *bits = nullptr;
        HBITMAP picture = CreateDIBSection(dc_, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (!picture) return false;
        HGDIOBJ old = SelectObject(dc_, picture);
        const bool done = TextOutW(dc_, 0, 0, &character, 1);
        for (size_t i = 0; i < size_t(width) * size_t(height); ++i) cells.push_back(static_cast<const BYTE *>(bits)[i * 4]);
        SelectObject(dc_, old), DeleteObject(picture);
        return done;
    }

    bool place(const std::vector<BYTE> &cells, int width, int height, Glyph &glyph)
    {
        const int across = width + 2, down = height + 2; /* clear pixels around it, for filters */
        if (across > LARGEST || down > LARGEST) return false;
        Sheet *sheet = nullptr;
        for (Sheet &s : sheets_) {
            if (s.x + across > s.size && s.y + s.row + down <= s.size && across <= s.size) s.x = 0, s.y += s.row, s.row = 0;
            if (s.x + across <= s.size && s.y + down <= s.size) { sheet = &s; break; }
        }
        if (!sheet && !(sheet = new_sheet(std::max({across, down, int(metrics_.tmHeight) * 4})))) return false;
        const RECT box = {sheet->x + 1, sheet->y + 1, sheet->x + 1 + width, sheet->y + 1 + height};
        D3DLOCKED_RECT locked;
        if (FAILED(sheet->texture->LockRect(0, &locked, &box, 0))) return false;
        for (int y = 0; y < height; ++y) {
            auto *row = reinterpret_cast<DWORD *>(static_cast<BYTE *>(locked.pBits) + y * locked.Pitch);
            for (int x = 0; x < width; ++x) row[x] = DWORD(cells[size_t(y) * size_t(width) + size_t(x)]) << 24 | 0xffffff;
        }
        sheet->texture->UnlockRect(0);
        glyph.sheet = int(sheet - sheets_.data()), glyph.box = box;
        sheet->x += across, sheet->row = std::max(sheet->row, down), sheet->changed = true;
        return true;
    }
    Sheet *new_sheet(int least)
    {
        int size = 256;
        while (size < least && size < LARGEST) size *= 2;
        const UINT levels = desc_.MipLevels == D3DX_DEFAULT ? 0 : desc_.MipLevels;
        IDirect3DTexture9 *texture = nullptr;
        HRESULT hr = device_->CreateTexture(UINT(size), UINT(size), levels, 0, D3DFMT_A8R8G8B8, own_pool_, &texture, nullptr);
        if (FAILED(hr) && own_pool_ == D3DPOOL_MANAGED) { /* a Direct3D 9Ex device does not manage textures */
            hr = device_->CreateTexture(UINT(size), UINT(size), levels, D3DUSAGE_DYNAMIC, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &texture, nullptr);
            if (SUCCEEDED(hr)) own_pool_ = D3DPOOL_DEFAULT;
        }
        D3DLOCKED_RECT locked;
        if (FAILED(hr)) return nullptr;
        if (FAILED(texture->LockRect(0, &locked, nullptr, 0))) return texture->Release(), nullptr;
        for (int y = 0; y < size; ++y) std::fill_n(reinterpret_cast<DWORD *>(static_cast<BYTE *>(locked.pBits) + y * locked.Pitch), size, 0xffffffu);
        texture->UnlockRect(0);
        sheets_.push_back({texture, size, 0, 0, 0, true});
        return &sheets_.back();
    }
    void finish_sheets() /* the smaller pictures of each */
    {
        for (Sheet &s : sheets_) {
            if (s.changed && s.texture->GetLevelCount() > 1) D3DXFilterTexture(s.texture, nullptr, 0, D3DX_DEFAULT);
            s.changed = false;
        }
    }

    HRESULT preload(const Text &text)
    {
        for (WCHAR c : text) if (c >= ' ') glyph_of(number_of(c));
        return D3D_OK;
    }

    /* How far the pen goes for one character. */
    int step(WCHAR c, int pen, DWORD format)
    {
        if (c == '\t' && format & DT_EXPANDTABS) {
            const int tab = std::max(int(metrics_.tmAveCharWidth) * 8, 1);
            return tab - pen % tab;
        }
        if (c == '\r' || c == '\n') return 0;
        const Glyph *glyph = glyph_of(number_of(c == '\t' ? WCHAR(' ') : c));
        return glyph ? glyph->advance : 0;
    }
    std::vector<Line> lines_of(const Text &text, int room, DWORD format)
    {
        std::vector<Line> lines;
        const bool one = format & DT_SINGLELINE, wrap = format & DT_WORDBREAK && !one;
        size_t first = 0;
        while (first < text.size()) {
            size_t i = first, word_end = first, next_word = first; /* the end of the last whole word, and where the text would go on */
            int pen = 0, word_pen = 0;
            bool broken = false;
            for (; i < text.size() && (one || (text[i] != '\n' && text[i] != '\r')); ++i) {
                if (text[i] == ' ' || text[i] == '\t') {
                    if (i == first || (text[i - 1] != ' ' && text[i - 1] != '\t')) word_end = i, word_pen = pen;
                    next_word = i + 1;
                }
                pen += step(text[i], pen, format);
                if (wrap && pen > room && text[i] != ' ' && text[i] != '\t' && next_word > first && word_end > first) { broken = true; break; }
            }
            if (broken) {
                lines.push_back({first, word_end, word_pen});
                first = next_word;
                continue;
            }
            lines.push_back({first, i, pen});
            if (i < text.size()) i += i + 1 < text.size() && text[i] != text[i + 1] && (text[i + 1] == '\n' || text[i + 1] == '\r') ? 2 : 1;
            first = i;
        }
        return lines;
    }

    INT draw(ID3DXSprite *sprite, const Text &text, RECT *rect, DWORD format, D3DCOLOR color)
    {
        try {
            return draw_lines(sprite, text, rect, format, color);
        } catch (const std::bad_alloc &) {
            return 0;
        }
    }
    INT draw_lines(ID3DXSprite *sprite, const Text &text, RECT *rect, DWORD format, D3DCOLOR color)
    {
        const RECT area = rect ? *rect : RECT{0, 0, 0, 0};
        const int high = int(metrics_.tmHeight);
        const std::vector<Line> lines = lines_of(text, int(area.right - area.left), format);
        const int height = int(lines.size()) * high;
        int widest = 0;
        for (const Line &l : lines) widest = std::max(widest, l.width);
        if (format & DT_CALCRECT) {
            if (rect) rect->right = rect->left + widest, rect->bottom = rect->top + height;
            return height;
        }
        int top = int(area.top);
        if (format & DT_SINGLELINE && format & DT_VCENTER) top += (int(area.bottom - area.top) - height) / 2;
        else if (format & DT_SINGLELINE && format & DT_BOTTOM) top = int(area.bottom) - height;
        const bool clipped = rect && !(format & DT_NOCLIP);
        for (WCHAR c : text) if (c >= ' ') glyph_of(number_of(c)); /* first all of them, so that each texture is finished once */
        finish_sheets();
        const bool own = !sprite;
        if (own) {
            if (!sprite_ && FAILED(D3DXCreateSprite(device_, &sprite_))) return 0;
            sprite = sprite_;
            if (FAILED(sprite->Begin(D3DXSPRITE_ALPHABLEND | D3DXSPRITE_SORT_TEXTURE))) return 0;
        }
        int y = top;
        for (const Line &l : lines) {
            int left = int(area.left), pen = 0;
            if (format & DT_CENTER) left += (int(area.right - area.left) - l.width) / 2;
            else if (format & DT_RIGHT) left = int(area.right) - l.width;
            for (size_t i = l.first; i < l.last; ++i) {
                if (text[i] >= ' ') show(sprite, glyph_of(number_of(text[i])), left + pen, y, clipped ? &area : nullptr, color);
                pen += step(text[i], pen, format);
            }
            y += high;
        }
        if (own) sprite->End();
        return y - int(area.top);
    }
    void show(ID3DXSprite *sprite, const Glyph *glyph, int x, int y, const RECT *clip, D3DCOLOR color)
    {
        if (!glyph || glyph->sheet < 0) return;
        RECT from = glyph->box;
        x += glyph->left, y += glyph->top;
        if (clip) {
            const LONG left = std::max<LONG>(clip->left - x, 0), top = std::max<LONG>(clip->top - y, 0);
            const LONG right = std::max<LONG>(x + (from.right - from.left) - clip->right, 0), bottom = std::max<LONG>(y + (from.bottom - from.top) - clip->bottom, 0);
            from.left += left, from.top += top, from.right -= right, from.bottom -= bottom;
            x += int(left), y += int(top);
            if (from.left >= from.right || from.top >= from.bottom) return;
        }
        const D3DXVECTOR3 place = {float(x), float(y), 0};
        sprite->Draw(sheets_[size_t(glyph->sheet)].texture, &from, nullptr, &place, color);
    }

    D3DXFONT_DESCW desc_;
    HDC dc_ = nullptr;
    HFONT font_ = nullptr;
    HGDIOBJ before_ = nullptr;
    TEXTMETRICA metrics_ = {};
    D3DPOOL own_pool_ = D3DPOOL_MANAGED;
    ID3DXSprite *sprite_ = nullptr;
    std::unordered_map<WCHAR, UINT> numbers_;
    std::unordered_map<UINT, Glyph> glyphs_;
    std::vector<Sheet> sheets_;
};

} // namespace

HRESULT WINAPI D3DXCreateFontIndirectW(LPDIRECT3DDEVICE9 device, const D3DXFONT_DESCW *desc, LPD3DXFONT *font)
{
    if (font) *font = nullptr;
    if (!device || !desc || !font) return D3DERR_INVALIDCALL;
    Font *made = new (std::nothrow) Font(device, *desc);
    if (!made) return E_OUTOFMEMORY;
    const HRESULT hr = made->open();
    if (FAILED(hr)) return made->Release(), hr;
    *font = made;
    return D3D_OK;
}
HRESULT WINAPI D3DXCreateFontIndirectA(LPDIRECT3DDEVICE9 device, const D3DXFONT_DESCA *desc, LPD3DXFONT *font)
{
    if (font) *font = nullptr;
    if (!desc) return D3DERR_INVALIDCALL;
    D3DXFONT_DESCW wide = {};
    std::memcpy(&wide, desc, offsetof(D3DXFONT_DESCA, FaceName));
    const Text name = text_of(desc->FaceName, LF_FACESIZE - 1);
    std::copy(name.begin(), name.end(), wide.FaceName);
    return D3DXCreateFontIndirectW(device, &wide, font);
}
HRESULT WINAPI D3DXCreateFontW(LPDIRECT3DDEVICE9 device, INT height, UINT width, UINT weight, UINT mip_levels, BOOL italic, DWORD char_set, DWORD output_precision,
                               DWORD quality, DWORD pitch_and_family, LPCWSTR face, LPD3DXFONT *font)
{
    D3DXFONT_DESCW desc = {height, width, weight, mip_levels, italic, BYTE(char_set), BYTE(output_precision), BYTE(quality), BYTE(pitch_and_family), {}};
    const Text name = text_of(face, LF_FACESIZE - 1);
    std::copy(name.begin(), name.end(), desc.FaceName);
    return D3DXCreateFontIndirectW(device, &desc, font);
}
HRESULT WINAPI D3DXCreateFontA(LPDIRECT3DDEVICE9 device, INT height, UINT width, UINT weight, UINT mip_levels, BOOL italic, DWORD char_set, DWORD output_precision,
                               DWORD quality, DWORD pitch_and_family, LPCSTR face, LPD3DXFONT *font)
{
    Text name = text_of(face, LF_FACESIZE - 1);
    name.push_back(0);
    return D3DXCreateFontW(device, height, width, weight, mip_levels, italic, char_set, output_precision, quality, pitch_and_family, name.data(), font);
}
