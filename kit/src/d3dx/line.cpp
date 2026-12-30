/* ID3DXLine: lines of any width in the pixels of the screen, with patterns and soft edges. Written for the kit from Microsoft's
 * D3DX reference. */
#include "drawing.h"

#include <algorithm>
#include <cmath>
#include <new>
#include <vector>

extern "C" {
extern const GUID IID_ID3DXLine = {0xd379ba7f, 0x9042, 0x4ac4, {0x9f, 0x5e, 0x58, 0x19, 0x2a, 0x4c, 0x6b, 0xd8}};
}

namespace {

struct Point {
    float x, y, z;
};
struct Corner {
    float x, y, z, rhw;
    D3DCOLOR color;
    enum { FVF = D3DFVF_XYZRHW | D3DFVF_DIFFUSE };
};

Point between(const Point &a, const Point &b, float t) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t}; }

/* The part of 0 to 1 where a value that goes from a to b is not below 0. */
bool keep_above(float a, float b, float &from, float &to)
{
    if (a < 0 && b < 0) return false;
    if (a < 0) from = std::max(from, a / (a - b));
    else if (b < 0) to = std::min(to, a / (a - b));
    return from <= to;
}

class Line final : public KitD3dxObject<ID3DXLine> {
public:
    explicit Line(IDirect3DDevice9 *device) : KitD3dxObject(device, IID_ID3DXLine) {}

    HRESULT STDMETHODCALLTYPE Begin() override
    {
        if (begun_) return D3DERR_INVALIDCALL;
        const HRESULT hr = states_.keep(device_);
        if (FAILED(hr)) return hr;
        kit_d3dx_draw_states(device_, true, false);
        device_->SetTexture(0, nullptr);
        begun_ = true;
        return D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE End() override
    {
        if (!begun_) return D3DERR_INVALIDCALL;
        states_.give_back();
        begun_ = false;
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Draw(const D3DXVECTOR2 *points, DWORD count, D3DCOLOR color) override
    {
        if (!points) return D3DERR_INVALIDCALL;
        return drawn([&] {
            float along = 0;
            for (DWORD i = 1; i < count; ++i) add({points[i - 1].x, points[i - 1].y, 0}, {points[i].x, points[i].y, 0}, color, along);
        });
    }
    HRESULT STDMETHODCALLTYPE DrawTransform(const D3DXVECTOR3 *points, DWORD count, const D3DXMATRIX *transform, D3DCOLOR color) override
    {
        if (!points || !transform) return D3DERR_INVALIDCALL;
        return drawn([&] {
            float along = 0;
            for (DWORD i = 1; i < count; ++i) {
                D3DXVECTOR4 a, b;
                D3DXVec3Transform(&a, points + i - 1, transform), D3DXVec3Transform(&b, points + i, transform);
                float from = 0, to = 1; /* only what lies between the near and the far plane */
                const float least = 1e-6f;
                if (!keep_above(a.w - least, b.w - least, from, to) || !keep_above(a.z, b.z, from, to) || !keep_above(a.w - a.z, b.w - b.z, from, to)) continue;
                add(on_screen(a, b, from), on_screen(a, b, to), color, along);
            }
        });
    }

    HRESULT STDMETHODCALLTYPE SetPattern(DWORD pattern) override { return pattern_ = pattern, D3D_OK; }
    DWORD STDMETHODCALLTYPE GetPattern() override { return pattern_; }
    HRESULT STDMETHODCALLTYPE SetPatternScale(FLOAT scale) override { return set_positive(scale_, scale); }
    FLOAT STDMETHODCALLTYPE GetPatternScale() override { return scale_; }
    HRESULT STDMETHODCALLTYPE SetWidth(FLOAT width) override { return set_positive(width_, width); }
    FLOAT STDMETHODCALLTYPE GetWidth() override { return width_; }
    HRESULT STDMETHODCALLTYPE SetAntialias(BOOL antialias) override { return antialias_ = antialias, D3D_OK; }
    BOOL STDMETHODCALLTYPE GetAntialias() override { return antialias_; }
    HRESULT STDMETHODCALLTYPE SetGLLines(BOOL gl_lines) override { return gl_lines_ = gl_lines, D3D_OK; }
    BOOL STDMETHODCALLTYPE GetGLLines() override { return gl_lines_; }
    HRESULT STDMETHODCALLTYPE OnLostDevice() override { return states_.drop(), begun_ = false, D3D_OK; }
    HRESULT STDMETHODCALLTYPE OnResetDevice() override { return D3D_OK; }

private:
    static HRESULT set_positive(float &place, float value)
    {
        if (!(value > 0) || !std::isfinite(value)) return D3DERR_INVALIDCALL;
        place = value;
        return D3D_OK;
    }

    template <class Add> HRESULT drawn(Add add_all)
    {
        const bool alone = !begun_;
        HRESULT hr = alone ? Begin() : D3D_OK;
        if (FAILED(hr)) return hr;
        device_->GetViewport(&view_);
        corners_.clear();
        try {
            add_all();
        } catch (const std::bad_alloc &) {
            corners_.clear(), hr = E_OUTOFMEMORY;
        }
        device_->SetFVF(Corner::FVF);
        for (size_t at = 0; at < corners_.size() && SUCCEEDED(hr); at += 24576) {
            hr = device_->DrawPrimitiveUP(D3DPT_TRIANGLELIST, UINT(std::min<size_t>(corners_.size() - at, 24576) / 3), corners_.data() + at, sizeof(Corner));
        }
        if (alone) End();
        return hr;
    }

    Point on_screen(const D3DXVECTOR4 &a, const D3DXVECTOR4 &b, float t) const
    {
        const float w = a.w + (b.w - a.w) * t;
        return {float(view_.X) + ((a.x + (b.x - a.x) * t) / w + 1) * float(view_.Width) / 2, float(view_.Y) + (1 - (a.y + (b.y - a.y) * t) / w) * float(view_.Height) / 2,
                view_.MinZ + (a.z + (b.z - a.z) * t) / w * (view_.MaxZ - view_.MinZ)};
    }

    /* One straight piece. `along` tells how far the pattern has come. */
    void add(const Point &a, const Point &b, D3DCOLOR color, float &along)
    {
        const float dx = b.x - a.x, dy = b.y - a.y, length = std::hypot(dx, dy), start = along;
        if (!(length > 0) || !std::isfinite(length)) return;
        along = std::fmod(along + length, 32 * scale_);
        const float room = width_ + 2, left = float(view_.X) - room, top = float(view_.Y) - room;
        const float right = float(view_.X + view_.Width) + room, bottom = float(view_.Y + view_.Height) + room;
        float from = 0, to = 1;
        if (!keep_above(a.x - left, b.x - left, from, to) || !keep_above(right - a.x, right - b.x, from, to) || !keep_above(a.y - top, b.y - top, from, to) ||
            !keep_above(bottom - a.y, bottom - b.y, from, to)) return;
        Point across = {-dy / length, dx / length, 0}; /* one pixel to the side */
        if (gl_lines_) across = std::fabs(dx) >= std::fabs(dy) ? Point{0, 1, 0} : Point{1, 0, 0};
        const float last = start + to * length;
        if (pattern_ == ~DWORD(0) || (last - start) / scale_ > 65536) return stripe(between(a, b, from), between(a, b, to), across, color);
        float at = start + from * length;
        for (float bit = std::floor(at / scale_), end; at < last; bit = end) { /* the lowest bit comes first */
            const bool drawn = on(bit);
            for (end = bit + 1; end * scale_ < last && on(end) == drawn;) ++end;
            const float until = std::min(end * scale_, last);
            if (drawn && until > at) stripe(between(a, b, (at - start) / length), between(a, b, (until - start) / length), across, color);
            at = std::max(at, until);
        }
    }
    bool on(float bit) const { return pattern_ >> (unsigned(std::fmod(bit, 32.0f)) & 31) & 1; }

    void stripe(const Point &a, const Point &b, const Point &across, D3DCOLOR color)
    {
        const float half = width_ / 2;
        if (!antialias_) return band(a, b, across, -half, half, color, color);
        /* From full to nothing within one pixel around each edge. */
        const float inner = std::max(half - .5f, 0.0f), outer = half + .5f, strength = std::min(width_, 1.0f);
        const D3DCOLOR middle = (color & 0xffffff) | D3DCOLOR(float(color >> 24) * strength + .5f) << 24, edge = color & 0xffffff;
        band(a, b, across, -outer, -inner, edge, middle);
        if (inner > 0) band(a, b, across, -inner, inner, middle, middle);
        band(a, b, across, inner, outer, middle, edge);
    }
    void band(const Point &a, const Point &b, const Point &across, float from, float to, D3DCOLOR first, D3DCOLOR second)
    {
        const Corner c[4] = {{a.x + across.x * from, a.y + across.y * from, a.z, 1, first}, {b.x + across.x * from, b.y + across.y * from, b.z, 1, first},
                             {a.x + across.x * to, a.y + across.y * to, a.z, 1, second}, {b.x + across.x * to, b.y + across.y * to, b.z, 1, second}};
        for (int i : {0, 1, 2, 2, 1, 3}) corners_.push_back(c[i]);
    }

    DWORD pattern_ = ~DWORD(0);
    float scale_ = 1, width_ = 1;
    BOOL antialias_ = FALSE, gl_lines_ = FALSE;
    bool begun_ = false;
    D3DVIEWPORT9 view_ = {};
    std::vector<Corner> corners_;
    KitD3dxStates states_;
};

} // namespace

HRESULT WINAPI D3DXCreateLine(LPDIRECT3DDEVICE9 device, LPD3DXLINE *line)
{
    if (line) *line = nullptr;
    if (!device || !line) return D3DERR_INVALIDCALL;
    *line = new (std::nothrow) Line(device);
    return *line ? D3D_OK : E_OUTOFMEMORY;
}
