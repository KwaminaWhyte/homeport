/* D3DX 9 quaternion, plane and colour functions for the kit. */
#include "d3dx_math_internal.h"

using namespace d3dxmath;

D3DXQUATERNION *WINAPI D3DXQuaternionIdentity(D3DXQUATERNION *out)
{
    if (out) *out = {0, 0, 0, 1};
    return out;
}

BOOL WINAPI D3DXQuaternionIsIdentity(const D3DXQUATERNION *q)
{
    return q && std::fabs(q->x) <= 1e-6f && std::fabs(q->y) <= 1e-6f && std::fabs(q->z) <= 1e-6f && std::fabs(q->w - 1) <= 1e-6f;
}

D3DXQUATERNION *WINAPI D3DXQuaternionConjugate(D3DXQUATERNION *out, const D3DXQUATERNION *q)
{
    if (out && q) *out = {-q->x, -q->y, -q->z, q->w};
    return out;
}

D3DXQUATERNION *WINAPI D3DXQuaternionInverse(D3DXQUATERNION *out, const D3DXQUATERNION *q)
{
    if (!out || !q) return out;
    double len2 = double(q->x) * q->x + double(q->y) * q->y + double(q->z) * q->z + double(q->w) * q->w;
    if (len2 > 0)
        *out = {FLOAT(-q->x / len2), FLOAT(-q->y / len2), FLOAT(-q->z / len2), FLOAT(q->w / len2)};
    else
        *out = {0, 0, 0, 0};
    return out;
}

D3DXQUATERNION *WINAPI D3DXQuaternionNormalize(D3DXQUATERNION *out, const D3DXQUATERNION *q)
{
    if (out && q) *out = normalized(*q);
    return out;
}

D3DXQUATERNION *WINAPI D3DXQuaternionMultiply(D3DXQUATERNION *out, const D3DXQUATERNION *q1, const D3DXQUATERNION *q2)
{
    if (!out || !q1 || !q2) return out;
    D3DXQUATERNION result = hamilton(*q2, *q1);
    *out = result;
    return out;
}

D3DXQUATERNION *WINAPI D3DXQuaternionRotationAxis(D3DXQUATERNION *out, const D3DXVECTOR3 *axis, FLOAT angle)
{
    D3DXVECTOR3 unit;
    if (out && axis) *out = quat_axis_angle(*D3DXVec3Normalize(&unit, axis), angle);
    return out;
}

D3DXQUATERNION *WINAPI D3DXQuaternionRotationMatrix(D3DXQUATERNION *out, const D3DXMATRIX *m)
{
    if (!out || !m) return out;
    double r00 = m->m[0][0], r01 = m->m[0][1], r02 = m->m[0][2];
    double r10 = m->m[1][0], r11 = m->m[1][1], r12 = m->m[1][2];
    double r20 = m->m[2][0], r21 = m->m[2][1], r22 = m->m[2][2];
    double trace = r00 + r11 + r22;
    D3DXQUATERNION q;
    if (trace > 0) {
        double s = std::sqrt(trace + 1) * 2;
        q.w = FLOAT(0.25 * s), q.x = FLOAT((r12 - r21) / s), q.y = FLOAT((r20 - r02) / s), q.z = FLOAT((r01 - r10) / s);
    } else if (r00 > r11 && r00 > r22) {
        double s = std::sqrt(1 + r00 - r11 - r22) * 2;
        q.x = FLOAT(0.25 * s), q.w = FLOAT((r12 - r21) / s), q.y = FLOAT((r10 + r01) / s), q.z = FLOAT((r20 + r02) / s);
    } else if (r11 > r22) {
        double s = std::sqrt(1 + r11 - r00 - r22) * 2;
        q.y = FLOAT(0.25 * s), q.w = FLOAT((r20 - r02) / s), q.x = FLOAT((r10 + r01) / s), q.z = FLOAT((r21 + r12) / s);
    } else {
        double s = std::sqrt(1 + r22 - r00 - r11) * 2;
        q.z = FLOAT(0.25 * s), q.w = FLOAT((r01 - r10) / s), q.x = FLOAT((r20 + r02) / s), q.y = FLOAT((r21 + r12) / s);
    }
    *out = normalized(q);
    return out;
}

D3DXQUATERNION *WINAPI D3DXQuaternionRotationYawPitchRoll(D3DXQUATERNION *out, FLOAT yaw, FLOAT pitch, FLOAT roll)
{
    if (!out) return out;
    D3DXVECTOR3 y_axis = {0, 1, 0}, x_axis = {1, 0, 0}, z_axis = {0, 0, 1};
    D3DXQUATERNION qy = quat_axis_angle(y_axis, yaw), qp = quat_axis_angle(x_axis, pitch),
                   qr = quat_axis_angle(z_axis, roll);
    *out = hamilton(hamilton(qy, qp), qr);
    return out;
}

D3DXQUATERNION *WINAPI D3DXQuaternionSlerp(D3DXQUATERNION *out, const D3DXQUATERNION *q1, const D3DXQUATERNION *q2,
                                           FLOAT s)
{
    if (out && q1 && q2) *out = slerp(*q1, *q2, s);
    return out;
}

D3DXQUATERNION *WINAPI D3DXQuaternionSquad(D3DXQUATERNION *out, const D3DXQUATERNION *q1, const D3DXQUATERNION *a,
                                           const D3DXQUATERNION *b, const D3DXQUATERNION *c, FLOAT s)
{
    if (!out || !q1 || !a || !b || !c) return out;
    D3DXQUATERNION first = slerp(*q1, *c, s), second = slerp(*a, *b, s);
    *out = slerp(first, second, 2 * s * (1 - s));
    return out;
}

void WINAPI D3DXQuaternionSquadSetup(D3DXQUATERNION *a_out, D3DXQUATERNION *b_out, D3DXQUATERNION *c_out,
                                     const D3DXQUATERNION *q0, const D3DXQUATERNION *q1, const D3DXQUATERNION *q2,
                                     const D3DXQUATERNION *q3)
{
    if (!a_out || !b_out || !c_out || !q0 || !q1 || !q2 || !q3) return;
    auto norm = [](const D3DXQUATERNION &q) {
        return std::sqrt(double(q.x) * q.x + double(q.y) * q.y + double(q.z) * q.z + double(q.w) * q.w);
    };
    D3DXQUATERNION p0 = *q0, p1 = *q1, p2 = *q2, p3 = *q3;
    D3DXQUATERNION plus = {q0->x + q1->x, q0->y + q1->y, q0->z + q1->z, q0->w + q1->w};
    D3DXQUATERNION minus = {q0->x - q1->x, q0->y - q1->y, q0->z - q1->z, q0->w - q1->w};
    if (norm(plus) < norm(minus)) p0.x = -p0.x, p0.y = -p0.y, p0.z = -p0.z, p0.w = -p0.w;
    plus = {q1->x + q2->x, q1->y + q2->y, q1->z + q2->z, q1->w + q2->w};
    minus = {q1->x - q2->x, q1->y - q2->y, q1->z - q2->z, q1->w - q2->w};
    if (norm(plus) < norm(minus)) p2.x = -p2.x, p2.y = -p2.y, p2.z = -p2.z, p2.w = -p2.w;
    plus = {q2->x + q3->x, q2->y + q3->y, q2->z + q3->z, q2->w + q3->w};
    minus = {q2->x - q3->x, q2->y - q3->y, q2->z - q3->z, q2->w - q3->w};
    if (norm(plus) < norm(minus)) p3.x = -p3.x, p3.y = -p3.y, p3.z = -p3.z, p3.w = -p3.w;
    auto control = [&](const D3DXQUATERNION &base, const D3DXQUATERNION &next, const D3DXQUATERNION &prev) {
        D3DXQUATERNION inverse;
        D3DXQuaternionInverse(&inverse, &base); /* Microsoft's page says Exp here, which gives no smooth way */
        D3DXQUATERNION l1 = quat_ln(hamilton(inverse, next));
        D3DXQUATERNION l2 = quat_ln(hamilton(inverse, prev));
        D3DXQUATERNION sum = {-0.25f * (l1.x + l2.x), -0.25f * (l1.y + l2.y), -0.25f * (l1.z + l2.z),
                              -0.25f * (l1.w + l2.w)};
        return hamilton(base, quat_exp(sum));
    };
    *a_out = control(p1, p2, p0);
    *b_out = control(p2, p3, p1);
    *c_out = p2;
}

D3DXQUATERNION *WINAPI D3DXQuaternionBaryCentric(D3DXQUATERNION *out, const D3DXQUATERNION *q1, const D3DXQUATERNION *q2,
                                                 const D3DXQUATERNION *q3, FLOAT f, FLOAT g)
{
    if (!out || !q1 || !q2 || !q3) return out;
    if (f + g == 0) {
        *out = *q1;
        return out;
    }
    D3DXQUATERNION a = slerp(*q1, *q2, f + g), b = slerp(*q1, *q3, f + g);
    *out = slerp(a, b, g / (f + g));
    return out;
}

D3DXQUATERNION *WINAPI D3DXQuaternionExp(D3DXQUATERNION *out, const D3DXQUATERNION *q)
{
    if (out && q) *out = quat_exp(*q);
    return out;
}

D3DXQUATERNION *WINAPI D3DXQuaternionLn(D3DXQUATERNION *out, const D3DXQUATERNION *q)
{
    if (out && q) *out = quat_ln(*q);
    return out;
}

void WINAPI D3DXQuaternionToAxisAngle(const D3DXQUATERNION *q, D3DXVECTOR3 *axis, FLOAT *angle_out)
{
    if (!q || !axis || !angle_out) return;
    double w = std::clamp(double(q->w), -1.0, 1.0);
    double theta = 2 * std::acos(w), s = std::sin(theta * 0.5);
    *angle_out = FLOAT(theta);
    if (std::fabs(s) < 1e-6) {
        *axis = {0, 0, 1};
    } else {
        *axis = vec3(q->x / s, q->y / s, q->z / s);
    }
}

FLOAT WINAPI D3DXQuaternionDot(const D3DXQUATERNION *q1, const D3DXQUATERNION *q2)
{
    return q1 && q2 ? q1->x * q2->x + q1->y * q2->y + q1->z * q2->z + q1->w * q2->w : 0;
}
FLOAT WINAPI D3DXQuaternionLength(const D3DXQUATERNION *q)
{
    return q ? FLOAT(std::sqrt(double(q->x) * q->x + double(q->y) * q->y + double(q->z) * q->z + double(q->w) * q->w)) : 0;
}
FLOAT WINAPI D3DXQuaternionLengthSq(const D3DXQUATERNION *q)
{
    return q ? q->x * q->x + q->y * q->y + q->z * q->z + q->w * q->w : 0;
}

D3DXPLANE *WINAPI D3DXPlaneFromPointNormal(D3DXPLANE *out, const D3DXVECTOR3 *point, const D3DXVECTOR3 *normal)
{
    if (!out || !point || !normal) return out;
    double a = normal->x, b = normal->y, c = normal->z;
    double d = -(a * point->x + b * point->y + c * point->z);
    *out = {FLOAT(a), FLOAT(b), FLOAT(c), FLOAT(d)};
    return out;
}

D3DXPLANE *WINAPI D3DXPlaneFromPoints(D3DXPLANE *out, const D3DXVECTOR3 *v1, const D3DXVECTOR3 *v2, const D3DXVECTOR3 *v3)
{
    if (!out || !v1 || !v2 || !v3) return out;
    double ax = v2->x - v1->x, ay = v2->y - v1->y, az = v2->z - v1->z;
    double bx = v3->x - v1->x, by = v3->y - v1->y, bz = v3->z - v1->z;
    double a = ay * bz - az * by, b = az * bx - ax * bz, c = ax * by - ay * bx;
    double length = length3(a, b, c);
    if (length > 0) a /= length, b /= length, c /= length;
    double d = -(a * v1->x + b * v1->y + c * v1->z);
    *out = {FLOAT(a), FLOAT(b), FLOAT(c), FLOAT(d)};
    return out;
}

D3DXPLANE *WINAPI D3DXPlaneNormalize(D3DXPLANE *out, const D3DXPLANE *p)
{
    if (!out || !p) return out;
    double len = length3(p->a, p->b, p->c);
    if (len > 0)
        *out = {FLOAT(p->a / len), FLOAT(p->b / len), FLOAT(p->c / len), FLOAT(p->d / len)};
    else
        *out = {0, 0, 0, 0};
    return out;
}

D3DXPLANE *WINAPI D3DXPlaneScale(D3DXPLANE *out, const D3DXPLANE *p, FLOAT s)
{
    if (out && p) *out = {p->a * s, p->b * s, p->c * s, p->d * s};
    return out;
}

FLOAT WINAPI D3DXPlaneDot(const D3DXPLANE *p, const D3DXVECTOR4 *v)
{
    return p && v ? p->a * v->x + p->b * v->y + p->c * v->z + p->d * v->w : 0;
}
FLOAT WINAPI D3DXPlaneDotCoord(const D3DXPLANE *p, const D3DXVECTOR3 *v)
{
    return p && v ? p->a * v->x + p->b * v->y + p->c * v->z + p->d : 0;
}
FLOAT WINAPI D3DXPlaneDotNormal(const D3DXPLANE *p, const D3DXVECTOR3 *v)
{
    return p && v ? p->a * v->x + p->b * v->y + p->c * v->z : 0;
}

D3DXVECTOR3 *WINAPI D3DXPlaneIntersectLine(D3DXVECTOR3 *out, const D3DXPLANE *p, const D3DXVECTOR3 *v1,
                                           const D3DXVECTOR3 *v2)
{
    if (!out || !p || !v1 || !v2) return out;
    double dx = v2->x - v1->x, dy = v2->y - v1->y, dz = v2->z - v1->z;
    double denom = p->a * dx + p->b * dy + p->c * dz;
    if (std::fabs(denom) < 1e-12) return nullptr;
    double t = -(p->a * v1->x + p->b * v1->y + p->c * v1->z + p->d) / denom;
    *out = vec3(v1->x + t * dx, v1->y + t * dy, v1->z + t * dz);
    return out;
}

D3DXPLANE *WINAPI D3DXPlaneTransform(D3DXPLANE *out, const D3DXPLANE *p, const D3DXMATRIX *m)
{
    if (!out || !p || !m) return out;
    double a = p->a, b = p->b, c = p->c, d = p->d;
    D3DXPLANE result;
    result.a = FLOAT(a * m->m[0][0] + b * m->m[1][0] + c * m->m[2][0] + d * m->m[3][0]);
    result.b = FLOAT(a * m->m[0][1] + b * m->m[1][1] + c * m->m[2][1] + d * m->m[3][1]);
    result.c = FLOAT(a * m->m[0][2] + b * m->m[1][2] + c * m->m[2][2] + d * m->m[3][2]);
    result.d = FLOAT(a * m->m[0][3] + b * m->m[1][3] + c * m->m[2][3] + d * m->m[3][3]);
    *out = result;
    return out;
}

D3DXPLANE *WINAPI D3DXPlaneTransformArray(D3DXPLANE *out, UINT out_stride, const D3DXPLANE *p, UINT in_stride,
                                          const D3DXMATRIX *m, UINT count)
{
    if (!out || !p || !m) return out;
    for (UINT n = 0; n < count; ++n)
        D3DXPlaneTransform(reinterpret_cast<D3DXPLANE *>(reinterpret_cast<BYTE *>(out) + size_t(n) * out_stride),
                           reinterpret_cast<const D3DXPLANE *>(reinterpret_cast<const BYTE *>(p) + size_t(n) * in_stride), m);
    return out;
}

D3DXCOLOR *WINAPI D3DXColorAdjustSaturation(D3DXCOLOR *out, const D3DXCOLOR *c, FLOAT s)
{
    if (!out || !c) return out;
    double grey = c->r * 0.2125 + c->g * 0.7154 + c->b * 0.0721;
    *out = {FLOAT(grey + s * (c->r - grey)), FLOAT(grey + s * (c->g - grey)), FLOAT(grey + s * (c->b - grey)), c->a};
    return out;
}

D3DXCOLOR *WINAPI D3DXColorAdjustContrast(D3DXCOLOR *out, const D3DXCOLOR *c, FLOAT c_contrast)
{
    if (!out || !c) return out;
    *out = {FLOAT((c->r - 0.5f) * c_contrast + 0.5f), FLOAT((c->g - 0.5f) * c_contrast + 0.5f),
            FLOAT((c->b - 0.5f) * c_contrast + 0.5f), c->a};
    return out;
}

D3DXCOLOR *WINAPI D3DXColorLerp(D3DXCOLOR *out, const D3DXCOLOR *a, const D3DXCOLOR *b, FLOAT s)
{
    if (!out || !a || !b) return out;
    *out = {FLOAT(a->r + s * (b->r - a->r)), FLOAT(a->g + s * (b->g - a->g)), FLOAT(a->b + s * (b->b - a->b)),
            FLOAT(a->a + s * (b->a - a->a))};
    return out;
}

D3DXCOLOR *WINAPI D3DXColorModulate(D3DXCOLOR *out, const D3DXCOLOR *a, const D3DXCOLOR *b)
{
    if (!out || !a || !b) return out;
    *out = {a->r * b->r, a->g * b->g, a->b * b->b, a->a * b->a};
    return out;
}

D3DXCOLOR *WINAPI D3DXColorNegative(D3DXCOLOR *out, const D3DXCOLOR *c)
{
    if (!out || !c) return out;
    *out = {1.0f - c->r, 1.0f - c->g, 1.0f - c->b, c->a};
    return out;
}

D3DXCOLOR *WINAPI D3DXColorAdd(D3DXCOLOR *out, const D3DXCOLOR *a, const D3DXCOLOR *b)
{
    if (out && a && b) *out = {a->r + b->r, a->g + b->g, a->b + b->b, a->a + b->a};
    return out;
}

D3DXCOLOR *WINAPI D3DXColorSubtract(D3DXCOLOR *out, const D3DXCOLOR *a, const D3DXCOLOR *b)
{
    if (out && a && b) *out = {a->r - b->r, a->g - b->g, a->b - b->b, a->a - b->a};
    return out;
}

D3DXCOLOR *WINAPI D3DXColorScale(D3DXCOLOR *out, const D3DXCOLOR *c, FLOAT s)
{
    if (out && c) *out = {c->r * s, c->g * s, c->b * s, c->a * s};
    return out;
}
