/* D3DX 9's boxes and spheres around points, and what a ray meets. From Microsoft's reference: the ray begins at its position
 * and goes one way, and a distance counts in lengths of its direction. */
#include "d3dx_math.h"
#include <algorithm>
#include <cmath>

static D3DXVECTOR3 less(const D3DXVECTOR3 &a, const D3DXVECTOR3 &b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
static float dot(const D3DXVECTOR3 &a, const D3DXVECTOR3 &b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static D3DXVECTOR3 cross(const D3DXVECTOR3 &a, const D3DXVECTOR3 &b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static const D3DXVECTOR3 &point(const D3DXVECTOR3 *first, DWORD number, DWORD stride)
{
    return *reinterpret_cast<const D3DXVECTOR3 *>(reinterpret_cast<const char *>(first) + size_t(number) * stride);
}

HRESULT WINAPI D3DXComputeBoundingBox(const D3DXVECTOR3 *first, DWORD count, DWORD stride, D3DXVECTOR3 *low, D3DXVECTOR3 *high)
{
    if (!first || !count || !low || !high) return D3DERR_INVALIDCALL;
    D3DXVECTOR3 a = *first, b = *first;
    for (DWORD i = 1; i < count; ++i) {
        const D3DXVECTOR3 &p = point(first, i, stride);
        a = {std::min(a.x, p.x), std::min(a.y, p.y), std::min(a.z, p.z)};
        b = {std::max(b.x, p.x), std::max(b.y, p.y), std::max(b.z, p.z)};
    }
    return *low = a, *high = b, S_OK;
}

/* Around the middle of the box. Microsoft does not say which sphere it is, only that it holds the points. */
HRESULT WINAPI D3DXComputeBoundingSphere(const D3DXVECTOR3 *first, DWORD count, DWORD stride, D3DXVECTOR3 *center, FLOAT *radius)
{
    D3DXVECTOR3 low, high;
    if (!center || !radius || FAILED(D3DXComputeBoundingBox(first, count, stride, &low, &high))) return D3DERR_INVALIDCALL;
    const D3DXVECTOR3 middle = {low.x + (high.x - low.x) / 2, low.y + (high.y - low.y) / 2, low.z + (high.z - low.z) / 2};
    float most = 0;
    for (DWORD i = 0; i < count; ++i) {
        const D3DXVECTOR3 way = less(point(first, i, stride), middle);
        most = std::max(most, dot(way, way));
    }
    return *center = middle, *radius = std::sqrt(most), S_OK;
}

BOOL WINAPI D3DXSphereBoundProbe(const D3DXVECTOR3 *center, FLOAT radius, const D3DXVECTOR3 *position, const D3DXVECTOR3 *direction)
{
    if (!center || !position || !direction) return FALSE;
    const D3DXVECTOR3 way = less(*center, *position);
    const float outside = dot(way, way) - radius * radius, along = dot(way, *direction), length = dot(*direction, *direction);
    return outside <= 0 || (along > 0 && along * along >= outside * length);
}

BOOL WINAPI D3DXBoxBoundProbe(const D3DXVECTOR3 *low, const D3DXVECTOR3 *high, const D3DXVECTOR3 *position, const D3DXVECTOR3 *direction)
{
    if (!low || !high || !position || !direction) return FALSE;
    const float a[] = {low->x, low->y, low->z}, b[] = {high->x, high->y, high->z}, from[] = {position->x, position->y, position->z}, way[] = {direction->x, direction->y, direction->z};
    float enter = 0, leave = INFINITY;
    for (int i = 0; i < 3; ++i) {
        if (way[i] == 0) {
            if (from[i] < a[i] || from[i] > b[i]) return FALSE;
            continue;
        }
        const float one = (a[i] - from[i]) / way[i], other = (b[i] - from[i]) / way[i];
        enter = std::max(enter, std::min(one, other)), leave = std::min(leave, std::max(one, other));
    }
    return enter <= leave;
}

/* The place is v0 + u (v1 - v0) + v (v2 - v0). Both sides of the triangle count: the reference excludes none. */
BOOL WINAPI D3DXIntersectTri(const D3DXVECTOR3 *v0, const D3DXVECTOR3 *v1, const D3DXVECTOR3 *v2, const D3DXVECTOR3 *position, const D3DXVECTOR3 *direction,
                             FLOAT *u, FLOAT *v, FLOAT *distance)
{
    if (!v0 || !v1 || !v2 || !position || !direction) return FALSE;
    const D3DXVECTOR3 one = less(*v1, *v0), two = less(*v2, *v0), from = less(*position, *v0), side = cross(*direction, two), up = cross(from, one);
    const float size = dot(one, side);
    if (size == 0 || size != size) return FALSE; /* the ray goes along it */
    const float a = dot(from, side) / size, b = dot(*direction, up) / size, far_away = dot(two, up) / size;
    if (!(a >= 0 && b >= 0 && a + b <= 1 && far_away >= 0)) return FALSE;
    if (u) *u = a;
    if (v) *v = b;
    if (distance) *distance = far_away;
    return TRUE;
}
