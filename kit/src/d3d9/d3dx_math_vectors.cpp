/* D3DX 9 vector functions for the kit. */
#include "d3dx_math_internal.h"

#include <cstring>

using namespace d3dxmath;

namespace {

template <class V> V catmull(const V &v0, const V &v1, const V &v2, const V &v3, float s, int comps)
{
    V out = {};
    double s2 = s * s, s3 = s2 * s;
    auto at = [&](float a0, float a1, float a2, float a3) {
        return FLOAT(0.5 * (2 * a1 + (-a0 + a2) * s + (2 * a0 - 5 * a1 + 4 * a2 - a3) * s2 + (-a0 + 3 * a1 - 3 * a2 + a3) * s3));
    };
    float *o = reinterpret_cast<float *>(&out);
    const float *f0 = reinterpret_cast<const float *>(&v0), *f1 = reinterpret_cast<const float *>(&v1);
    const float *f2 = reinterpret_cast<const float *>(&v2), *f3 = reinterpret_cast<const float *>(&v3);
    for (int i = 0; i < comps; ++i) o[i] = at(f0[i], f1[i], f2[i], f3[i]);
    return out;
}

template <class V> V hermite(const V &v1, const V &t1, const V &v2, const V &t2, float s, int comps)
{
    V out = {};
    double s2 = s * s, s3 = s2 * s;
    double h1 = 2 * s3 - 3 * s2 + 1, h2 = s3 - 2 * s2 + s, h3 = -2 * s3 + 3 * s2, h4 = s3 - s2;
    float *o = reinterpret_cast<float *>(&out);
    const float *a = reinterpret_cast<const float *>(&v1), *b = reinterpret_cast<const float *>(&t1);
    const float *c = reinterpret_cast<const float *>(&v2), *d = reinterpret_cast<const float *>(&t2);
    for (int i = 0; i < comps; ++i) o[i] = FLOAT(h1 * a[i] + h2 * b[i] + h3 * c[i] + h4 * d[i]);
    return out;
}

} // namespace

D3DXVECTOR2 *WINAPI D3DXVec2Add(D3DXVECTOR2 *out, const D3DXVECTOR2 *a, const D3DXVECTOR2 *b)
{
    if (out && a && b) *out = {a->x + b->x, a->y + b->y};
    return out;
}
D3DXVECTOR2 *WINAPI D3DXVec2Subtract(D3DXVECTOR2 *out, const D3DXVECTOR2 *a, const D3DXVECTOR2 *b)
{
    if (out && a && b) *out = {a->x - b->x, a->y - b->y};
    return out;
}
D3DXVECTOR2 *WINAPI D3DXVec2Scale(D3DXVECTOR2 *out, const D3DXVECTOR2 *v, FLOAT s)
{
    if (out && v) *out = {v->x * s, v->y * s};
    return out;
}
D3DXVECTOR2 *WINAPI D3DXVec2Lerp(D3DXVECTOR2 *out, const D3DXVECTOR2 *a, const D3DXVECTOR2 *b, FLOAT s)
{
    if (out && a && b) *out = {a->x + s * (b->x - a->x), a->y + s * (b->y - a->y)};
    return out;
}
D3DXVECTOR2 *WINAPI D3DXVec2Minimize(D3DXVECTOR2 *out, const D3DXVECTOR2 *a, const D3DXVECTOR2 *b)
{
    if (out && a && b) *out = {std::min(a->x, b->x), std::min(a->y, b->y)};
    return out;
}
D3DXVECTOR2 *WINAPI D3DXVec2Maximize(D3DXVECTOR2 *out, const D3DXVECTOR2 *a, const D3DXVECTOR2 *b)
{
    if (out && a && b) *out = {std::max(a->x, b->x), std::max(a->y, b->y)};
    return out;
}
D3DXVECTOR2 *WINAPI D3DXVec2Normalize(D3DXVECTOR2 *out, const D3DXVECTOR2 *v)
{
    if (!out || !v) return out;
    double len = std::sqrt(double(v->x) * v->x + double(v->y) * v->y);
    *out = len > 0 ? D3DXVECTOR2{FLOAT(v->x / len), FLOAT(v->y / len)} : D3DXVECTOR2{0, 0};
    return out;
}
D3DXVECTOR2 *WINAPI D3DXVec2CatmullRom(D3DXVECTOR2 *out, const D3DXVECTOR2 *v0, const D3DXVECTOR2 *v1,
                                       const D3DXVECTOR2 *v2, const D3DXVECTOR2 *v3, FLOAT s)
{
    if (out && v0 && v1 && v2 && v3) *out = catmull<D3DXVECTOR2>(*v0, *v1, *v2, *v3, s, 2);
    return out;
}
D3DXVECTOR2 *WINAPI D3DXVec2Hermite(D3DXVECTOR2 *out, const D3DXVECTOR2 *v1, const D3DXVECTOR2 *t1,
                                    const D3DXVECTOR2 *v2, const D3DXVECTOR2 *t2, FLOAT s)
{
    if (out && v1 && t1 && v2 && t2) *out = hermite<D3DXVECTOR2>(*v1, *t1, *v2, *t2, s, 2);
    return out;
}
D3DXVECTOR2 *WINAPI D3DXVec2BaryCentric(D3DXVECTOR2 *out, const D3DXVECTOR2 *v1, const D3DXVECTOR2 *v2,
                                        const D3DXVECTOR2 *v3, FLOAT f, FLOAT g)
{
    if (out && v1 && v2 && v3)
        *out = {FLOAT(v1->x + f * (v2->x - v1->x) + g * (v3->x - v1->x)),
                FLOAT(v1->y + f * (v2->y - v1->y) + g * (v3->y - v1->y))};
    return out;
}
FLOAT WINAPI D3DXVec2Dot(const D3DXVECTOR2 *a, const D3DXVECTOR2 *b) { return a && b ? a->x * b->x + a->y * b->y : 0; }
FLOAT WINAPI D3DXVec2Length(const D3DXVECTOR2 *v)
{
    return v ? FLOAT(std::sqrt(double(v->x) * v->x + double(v->y) * v->y)) : 0;
}
FLOAT WINAPI D3DXVec2LengthSq(const D3DXVECTOR2 *v) { return v ? v->x * v->x + v->y * v->y : 0; }

D3DXVECTOR4 *WINAPI D3DXVec2Transform(D3DXVECTOR4 *out, const D3DXVECTOR2 *v, const D3DXMATRIX *m)
{
    if (!out || !v || !m) return out;
    double r[4];
    transform4(*m, v->x, v->y, 0, 1, r);
    *out = {FLOAT(r[0]), FLOAT(r[1]), FLOAT(r[2]), FLOAT(r[3])};
    return out;
}
D3DXVECTOR2 *WINAPI D3DXVec2TransformCoord(D3DXVECTOR2 *out, const D3DXVECTOR2 *v, const D3DXMATRIX *m)
{
    if (!out || !v || !m) return out;
    double r[4];
    transform4(*m, v->x, v->y, 0, 1, r);
    double w = r[3] != 0 ? r[3] : 1;
    *out = {FLOAT(r[0] / w), FLOAT(r[1] / w)};
    return out;
}
D3DXVECTOR2 *WINAPI D3DXVec2TransformNormal(D3DXVECTOR2 *out, const D3DXVECTOR2 *v, const D3DXMATRIX *m)
{
    if (!out || !v || !m) return out;
    double r[4];
    transform4(*m, v->x, v->y, 0, 0, r);
    *out = {FLOAT(r[0]), FLOAT(r[1])};
    return out;
}
D3DXVECTOR4 *WINAPI D3DXVec2TransformArray(D3DXVECTOR4 *out, UINT out_stride, const D3DXVECTOR2 *v, UINT in_stride,
                                           const D3DXMATRIX *m, UINT count)
{
    if (!out || !v || !m) return out;
    for (UINT n = 0; n < count; ++n)
        D3DXVec2Transform(reinterpret_cast<D3DXVECTOR4 *>(reinterpret_cast<BYTE *>(out) + size_t(n) * out_stride),
                          reinterpret_cast<const D3DXVECTOR2 *>(reinterpret_cast<const BYTE *>(v) + size_t(n) * in_stride), m);
    return out;
}
D3DXVECTOR2 *WINAPI D3DXVec2TransformCoordArray(D3DXVECTOR2 *out, UINT out_stride, const D3DXVECTOR2 *v, UINT in_stride,
                                                const D3DXMATRIX *m, UINT count)
{
    if (!out || !v || !m) return out;
    for (UINT n = 0; n < count; ++n)
        D3DXVec2TransformCoord(reinterpret_cast<D3DXVECTOR2 *>(reinterpret_cast<BYTE *>(out) + size_t(n) * out_stride),
                               reinterpret_cast<const D3DXVECTOR2 *>(reinterpret_cast<const BYTE *>(v) + size_t(n) * in_stride), m);
    return out;
}
D3DXVECTOR2 *WINAPI D3DXVec2TransformNormalArray(D3DXVECTOR2 *out, UINT out_stride, const D3DXVECTOR2 *v, UINT in_stride,
                                                 const D3DXMATRIX *m, UINT count)
{
    if (!out || !v || !m) return out;
    for (UINT n = 0; n < count; ++n)
        D3DXVec2TransformNormal(reinterpret_cast<D3DXVECTOR2 *>(reinterpret_cast<BYTE *>(out) + size_t(n) * out_stride),
                                reinterpret_cast<const D3DXVECTOR2 *>(reinterpret_cast<const BYTE *>(v) + size_t(n) * in_stride), m);
    return out;
}

D3DXVECTOR3 *WINAPI D3DXVec3Add(D3DXVECTOR3 *out, const D3DXVECTOR3 *a, const D3DXVECTOR3 *b)
{
    if (out && a && b) *out = {a->x + b->x, a->y + b->y, a->z + b->z};
    return out;
}
D3DXVECTOR3 *WINAPI D3DXVec3Subtract(D3DXVECTOR3 *out, const D3DXVECTOR3 *a, const D3DXVECTOR3 *b)
{
    if (out && a && b) *out = {a->x - b->x, a->y - b->y, a->z - b->z};
    return out;
}
D3DXVECTOR3 *WINAPI D3DXVec3Scale(D3DXVECTOR3 *out, const D3DXVECTOR3 *v, FLOAT s)
{
    if (out && v) *out = {v->x * s, v->y * s, v->z * s};
    return out;
}
D3DXVECTOR3 *WINAPI D3DXVec3Lerp(D3DXVECTOR3 *out, const D3DXVECTOR3 *a, const D3DXVECTOR3 *b, FLOAT s)
{
    if (out && a && b) *out = {a->x + s * (b->x - a->x), a->y + s * (b->y - a->y), a->z + s * (b->z - a->z)};
    return out;
}
D3DXVECTOR3 *WINAPI D3DXVec3Minimize(D3DXVECTOR3 *out, const D3DXVECTOR3 *a, const D3DXVECTOR3 *b)
{
    if (out && a && b) *out = {std::min(a->x, b->x), std::min(a->y, b->y), std::min(a->z, b->z)};
    return out;
}
D3DXVECTOR3 *WINAPI D3DXVec3Maximize(D3DXVECTOR3 *out, const D3DXVECTOR3 *a, const D3DXVECTOR3 *b)
{
    if (out && a && b) *out = {std::max(a->x, b->x), std::max(a->y, b->y), std::max(a->z, b->z)};
    return out;
}
D3DXVECTOR3 *WINAPI D3DXVec3Normalize(D3DXVECTOR3 *out, const D3DXVECTOR3 *v)
{
    if (!out || !v) return out;
    double len = length3(v->x, v->y, v->z);
    *out = len > 0 ? vec3(v->x / len, v->y / len, v->z / len) : vec3(0, 0, 0);
    return out;
}
D3DXVECTOR3 *WINAPI D3DXVec3Cross(D3DXVECTOR3 *out, const D3DXVECTOR3 *a, const D3DXVECTOR3 *b)
{
    if (!out || !a || !b) return out;
    D3DXVECTOR3 result = {a->y * b->z - a->z * b->y, a->z * b->x - a->x * b->z, a->x * b->y - a->y * b->x};
    *out = result;
    return out;
}
D3DXVECTOR3 *WINAPI D3DXVec3CatmullRom(D3DXVECTOR3 *out, const D3DXVECTOR3 *v0, const D3DXVECTOR3 *v1,
                                       const D3DXVECTOR3 *v2, const D3DXVECTOR3 *v3, FLOAT s)
{
    if (out && v0 && v1 && v2 && v3) *out = catmull<D3DXVECTOR3>(*v0, *v1, *v2, *v3, s, 3);
    return out;
}
D3DXVECTOR3 *WINAPI D3DXVec3Hermite(D3DXVECTOR3 *out, const D3DXVECTOR3 *v1, const D3DXVECTOR3 *t1,
                                    const D3DXVECTOR3 *v2, const D3DXVECTOR3 *t2, FLOAT s)
{
    if (out && v1 && t1 && v2 && t2) *out = hermite<D3DXVECTOR3>(*v1, *t1, *v2, *t2, s, 3);
    return out;
}
D3DXVECTOR3 *WINAPI D3DXVec3BaryCentric(D3DXVECTOR3 *out, const D3DXVECTOR3 *v1, const D3DXVECTOR3 *v2,
                                        const D3DXVECTOR3 *v3, FLOAT f, FLOAT g)
{
    if (out && v1 && v2 && v3)
        *out = {FLOAT(v1->x + f * (v2->x - v1->x) + g * (v3->x - v1->x)),
                FLOAT(v1->y + f * (v2->y - v1->y) + g * (v3->y - v1->y)),
                FLOAT(v1->z + f * (v2->z - v1->z) + g * (v3->z - v1->z))};
    return out;
}
FLOAT WINAPI D3DXVec3Dot(const D3DXVECTOR3 *a, const D3DXVECTOR3 *b)
{
    return a && b ? a->x * b->x + a->y * b->y + a->z * b->z : 0;
}
FLOAT WINAPI D3DXVec3Length(const D3DXVECTOR3 *v) { return v ? FLOAT(length3(v->x, v->y, v->z)) : 0; }
FLOAT WINAPI D3DXVec3LengthSq(const D3DXVECTOR3 *v) { return v ? v->x * v->x + v->y * v->y + v->z * v->z : 0; }

D3DXVECTOR4 *WINAPI D3DXVec3Transform(D3DXVECTOR4 *out, const D3DXVECTOR3 *v, const D3DXMATRIX *m)
{
    if (!out || !v || !m) return out;
    double r[4];
    transform4(*m, v->x, v->y, v->z, 1, r);
    *out = {FLOAT(r[0]), FLOAT(r[1]), FLOAT(r[2]), FLOAT(r[3])};
    return out;
}
D3DXVECTOR3 *WINAPI D3DXVec3TransformCoord(D3DXVECTOR3 *out, const D3DXVECTOR3 *v, const D3DXMATRIX *m)
{
    if (!out || !v || !m) return out;
    double r[4];
    transform4(*m, v->x, v->y, v->z, 1, r);
    double w = r[3] != 0 ? r[3] : 1;
    *out = vec3(r[0] / w, r[1] / w, r[2] / w);
    return out;
}
D3DXVECTOR3 *WINAPI D3DXVec3TransformNormal(D3DXVECTOR3 *out, const D3DXVECTOR3 *v, const D3DXMATRIX *m)
{
    if (!out || !v || !m) return out;
    double r[4];
    transform4(*m, v->x, v->y, v->z, 0, r);
    *out = vec3(r[0], r[1], r[2]);
    return out;
}
D3DXVECTOR4 *WINAPI D3DXVec3TransformArray(D3DXVECTOR4 *out, UINT out_stride, const D3DXVECTOR3 *v, UINT in_stride,
                                           const D3DXMATRIX *m, UINT count)
{
    if (!out || !v || !m) return out;
    for (UINT n = 0; n < count; ++n)
        D3DXVec3Transform(reinterpret_cast<D3DXVECTOR4 *>(reinterpret_cast<BYTE *>(out) + size_t(n) * out_stride),
                          reinterpret_cast<const D3DXVECTOR3 *>(reinterpret_cast<const BYTE *>(v) + size_t(n) * in_stride), m);
    return out;
}
D3DXVECTOR3 *WINAPI D3DXVec3TransformCoordArray(D3DXVECTOR3 *out, UINT out_stride, const D3DXVECTOR3 *v, UINT in_stride,
                                                const D3DXMATRIX *m, UINT count)
{
    if (!out || !v || !m) return out;
    for (UINT n = 0; n < count; ++n)
        D3DXVec3TransformCoord(reinterpret_cast<D3DXVECTOR3 *>(reinterpret_cast<BYTE *>(out) + size_t(n) * out_stride),
                               reinterpret_cast<const D3DXVECTOR3 *>(reinterpret_cast<const BYTE *>(v) + size_t(n) * in_stride), m);
    return out;
}
D3DXVECTOR3 *WINAPI D3DXVec3TransformNormalArray(D3DXVECTOR3 *out, UINT out_stride, const D3DXVECTOR3 *v, UINT in_stride,
                                                 const D3DXMATRIX *m, UINT count)
{
    if (!out || !v || !m) return out;
    for (UINT n = 0; n < count; ++n)
        D3DXVec3TransformNormal(reinterpret_cast<D3DXVECTOR3 *>(reinterpret_cast<BYTE *>(out) + size_t(n) * out_stride),
                                reinterpret_cast<const D3DXVECTOR3 *>(reinterpret_cast<const BYTE *>(v) + size_t(n) * in_stride), m);
    return out;
}

D3DXVECTOR3 *WINAPI D3DXVec3Project(D3DXVECTOR3 *out, const D3DXVECTOR3 *v, const D3DVIEWPORT9 *viewport,
                                    const D3DXMATRIX *projection, const D3DXMATRIX *view, const D3DXMATRIX *world)
{
    if (!out || !v || !viewport) return out;
    D3DXMATRIX m = world ? *world : identity_matrix();
    if (view) m = multiply(m, *view);
    if (projection) m = multiply(m, *projection);
    double r[4];
    transform4(m, v->x, v->y, v->z, 1, r);
    double w = r[3] != 0 ? r[3] : 1;
    double x = r[0] / w, y = r[1] / w, z = r[2] / w;
    *out = {FLOAT((x + 1) * 0.5 * viewport->Width + viewport->X),
            FLOAT((1 - y) * 0.5 * viewport->Height + viewport->Y),
            FLOAT(z * (viewport->MaxZ - viewport->MinZ) + viewport->MinZ)};
    return out;
}

D3DXVECTOR3 *WINAPI D3DXVec3Unproject(D3DXVECTOR3 *out, const D3DXVECTOR3 *v, const D3DVIEWPORT9 *viewport,
                                      const D3DXMATRIX *projection, const D3DXMATRIX *view, const D3DXMATRIX *world)
{
    if (!out || !v || !viewport) return out;
    double x = (v->x - viewport->X) / viewport->Width * 2 - 1;
    double y = 1 - (v->y - viewport->Y) / viewport->Height * 2;
    double range = viewport->MaxZ - viewport->MinZ;
    double z = range != 0 ? (v->z - viewport->MinZ) / range : 0;
    D3DXMATRIX inv_p = projection ? inverse_or_identity(*projection) : identity_matrix();
    D3DXMATRIX inv_v = view ? inverse_or_identity(*view) : identity_matrix();
    D3DXMATRIX inv_w = world ? inverse_or_identity(*world) : identity_matrix();
    D3DXMATRIX total = multiply(multiply(inv_p, inv_v), inv_w);
    double r[4];
    transform4(total, x, y, z, 1, r);
    double w = r[3] != 0 ? r[3] : 1;
    *out = vec3(r[0] / w, r[1] / w, r[2] / w);
    return out;
}

D3DXVECTOR4 *WINAPI D3DXVec4Add(D3DXVECTOR4 *out, const D3DXVECTOR4 *a, const D3DXVECTOR4 *b)
{
    if (out && a && b) *out = {a->x + b->x, a->y + b->y, a->z + b->z, a->w + b->w};
    return out;
}
D3DXVECTOR4 *WINAPI D3DXVec4Subtract(D3DXVECTOR4 *out, const D3DXVECTOR4 *a, const D3DXVECTOR4 *b)
{
    if (out && a && b) *out = {a->x - b->x, a->y - b->y, a->z - b->z, a->w - b->w};
    return out;
}
D3DXVECTOR4 *WINAPI D3DXVec4Scale(D3DXVECTOR4 *out, const D3DXVECTOR4 *v, FLOAT s)
{
    if (out && v) *out = {v->x * s, v->y * s, v->z * s, v->w * s};
    return out;
}
D3DXVECTOR4 *WINAPI D3DXVec4Lerp(D3DXVECTOR4 *out, const D3DXVECTOR4 *a, const D3DXVECTOR4 *b, FLOAT s)
{
    if (out && a && b)
        *out = {a->x + s * (b->x - a->x), a->y + s * (b->y - a->y), a->z + s * (b->z - a->z), a->w + s * (b->w - a->w)};
    return out;
}
D3DXVECTOR4 *WINAPI D3DXVec4Minimize(D3DXVECTOR4 *out, const D3DXVECTOR4 *a, const D3DXVECTOR4 *b)
{
    if (out && a && b) *out = {std::min(a->x, b->x), std::min(a->y, b->y), std::min(a->z, b->z), std::min(a->w, b->w)};
    return out;
}
D3DXVECTOR4 *WINAPI D3DXVec4Maximize(D3DXVECTOR4 *out, const D3DXVECTOR4 *a, const D3DXVECTOR4 *b)
{
    if (out && a && b) *out = {std::max(a->x, b->x), std::max(a->y, b->y), std::max(a->z, b->z), std::max(a->w, b->w)};
    return out;
}
D3DXVECTOR4 *WINAPI D3DXVec4Normalize(D3DXVECTOR4 *out, const D3DXVECTOR4 *v)
{
    if (!out || !v) return out;
    double len = std::sqrt(double(v->x) * v->x + double(v->y) * v->y + double(v->z) * v->z + double(v->w) * v->w);
    *out = len > 0 ? D3DXVECTOR4{FLOAT(v->x / len), FLOAT(v->y / len), FLOAT(v->z / len), FLOAT(v->w / len)}
                   : D3DXVECTOR4{0, 0, 0, 0};
    return out;
}
D3DXVECTOR4 *WINAPI D3DXVec4Cross(D3DXVECTOR4 *out, const D3DXVECTOR4 *v1, const D3DXVECTOR4 *v2,
                                  const D3DXVECTOR4 *v3)
{
    if (!out || !v1 || !v2 || !v3) return out;
    double rows[3][4] = {{v1->x, v1->y, v1->z, v1->w}, {v2->x, v2->y, v2->z, v2->w}, {v3->x, v3->y, v3->z, v3->w}};
    auto det3 = [](double p1, double p2, double p3, double q1, double q2, double q3, double r1, double r2, double r3) {
        return p1 * (q2 * r3 - q3 * r2) - p2 * (q1 * r3 - q3 * r1) + p3 * (q1 * r2 - q2 * r1);
    };
    double result[4];
    for (int col = 0; col < 4; ++col) {
        double minor[3][3];
        for (int row = 0; row < 3; ++row) {
            int k = 0;
            for (int j = 0; j < 4; ++j)
                if (j != col) minor[row][k++] = rows[row][j];
        }
        double value = det3(minor[0][0], minor[0][1], minor[0][2], minor[1][0], minor[1][1], minor[1][2],
                            minor[2][0], minor[2][1], minor[2][2]);
        result[col] = (col & 1) ? -value : value;
    }
    *out = {FLOAT(result[0]), FLOAT(result[1]), FLOAT(result[2]), FLOAT(result[3])};
    return out;
}
D3DXVECTOR4 *WINAPI D3DXVec4CatmullRom(D3DXVECTOR4 *out, const D3DXVECTOR4 *v0, const D3DXVECTOR4 *v1,
                                       const D3DXVECTOR4 *v2, const D3DXVECTOR4 *v3, FLOAT s)
{
    if (out && v0 && v1 && v2 && v3) *out = catmull<D3DXVECTOR4>(*v0, *v1, *v2, *v3, s, 4);
    return out;
}
D3DXVECTOR4 *WINAPI D3DXVec4Hermite(D3DXVECTOR4 *out, const D3DXVECTOR4 *v1, const D3DXVECTOR4 *t1,
                                    const D3DXVECTOR4 *v2, const D3DXVECTOR4 *t2, FLOAT s)
{
    if (out && v1 && t1 && v2 && t2) *out = hermite<D3DXVECTOR4>(*v1, *t1, *v2, *t2, s, 4);
    return out;
}
D3DXVECTOR4 *WINAPI D3DXVec4BaryCentric(D3DXVECTOR4 *out, const D3DXVECTOR4 *v1, const D3DXVECTOR4 *v2,
                                        const D3DXVECTOR4 *v3, FLOAT f, FLOAT g)
{
    if (out && v1 && v2 && v3)
        *out = {FLOAT(v1->x + f * (v2->x - v1->x) + g * (v3->x - v1->x)),
                FLOAT(v1->y + f * (v2->y - v1->y) + g * (v3->y - v1->y)),
                FLOAT(v1->z + f * (v2->z - v1->z) + g * (v3->z - v1->z)),
                FLOAT(v1->w + f * (v2->w - v1->w) + g * (v3->w - v1->w))};
    return out;
}
FLOAT WINAPI D3DXVec4Dot(const D3DXVECTOR4 *a, const D3DXVECTOR4 *b)
{
    return a && b ? a->x * b->x + a->y * b->y + a->z * b->z + a->w * b->w : 0;
}
FLOAT WINAPI D3DXVec4Length(const D3DXVECTOR4 *v)
{
    return v ? FLOAT(std::sqrt(double(v->x) * v->x + double(v->y) * v->y + double(v->z) * v->z + double(v->w) * v->w)) : 0;
}
FLOAT WINAPI D3DXVec4LengthSq(const D3DXVECTOR4 *v)
{
    return v ? v->x * v->x + v->y * v->y + v->z * v->z + v->w * v->w : 0;
}
D3DXVECTOR4 *WINAPI D3DXVec4Transform(D3DXVECTOR4 *out, const D3DXVECTOR4 *v, const D3DXMATRIX *m)
{
    if (!out || !v || !m) return out;
    double r[4];
    transform4(*m, v->x, v->y, v->z, v->w, r);
    *out = {FLOAT(r[0]), FLOAT(r[1]), FLOAT(r[2]), FLOAT(r[3])};
    return out;
}
D3DXVECTOR4 *WINAPI D3DXVec4TransformArray(D3DXVECTOR4 *out, UINT out_stride, const D3DXVECTOR4 *v, UINT in_stride,
                                           const D3DXMATRIX *m, UINT count)
{
    if (!out || !v || !m) return out;
    for (UINT n = 0; n < count; ++n)
        D3DXVec4Transform(reinterpret_cast<D3DXVECTOR4 *>(reinterpret_cast<BYTE *>(out) + size_t(n) * out_stride),
                          reinterpret_cast<const D3DXVECTOR4 *>(reinterpret_cast<const BYTE *>(v) + size_t(n) * in_stride), m);
    return out;
}
D3DXFLOAT16 *WINAPI D3DXFloat32To16Array(D3DXFLOAT16 *out, const FLOAT *in, UINT count)
{
    for (UINT i = 0; out && in && i < count; ++i) {
        const __fp16 half = static_cast<__fp16>(in[i]);
        std::memcpy(&out[i], &half, 2);
    }
    return out;
}
FLOAT *WINAPI D3DXFloat16To32Array(FLOAT *out, const D3DXFLOAT16 *in, UINT count)
{
    for (UINT i = 0; out && in && i < count; ++i) {
        __fp16 half;
        std::memcpy(&half, &in[i], 2);
        out[i] = half;
    }
    return out;
}
