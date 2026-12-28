/* Shared helpers for the D3DX math files. Row vectors, row-major matrices, translation in row 4. */
#ifndef KIT_D3DX_MATH_INTERNAL_H
#define KIT_D3DX_MATH_INTERNAL_H

#include "d3dx_math.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace d3dxmath {

inline D3DXMATRIX zero_matrix()
{
    D3DXMATRIX m;
    std::memset(&m, 0, sizeof m);
    return m;
}

inline D3DXMATRIX as_matrix(const double m[4][4])
{
    D3DXMATRIX out;
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) out.m[i][j] = static_cast<FLOAT>(m[i][j]);
    return out;
}

inline void to_double(const D3DXMATRIX &in, double m[4][4])
{
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) m[i][j] = in.m[i][j];
}

inline D3DXMATRIX identity_matrix()
{
    double m[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};
    return as_matrix(m);
}

inline D3DXMATRIX multiply(const D3DXMATRIX &a, const D3DXMATRIX &b)
{
    double x[4][4], y[4][4], r[4][4] = {};
    to_double(a, x), to_double(b, y);
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            for (int k = 0; k < 4; ++k) r[i][j] += x[i][k] * y[k][j];
    return as_matrix(r);
}

inline D3DXMATRIX transpose(const D3DXMATRIX &m)
{
    D3DXMATRIX out;
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) out.m[i][j] = m.m[j][i];
    return out;
}

inline D3DXMATRIX translation_matrix(FLOAT x, FLOAT y, FLOAT z)
{
    D3DXMATRIX out = identity_matrix();
    out.m[3][0] = x, out.m[3][1] = y, out.m[3][2] = z;
    return out;
}

inline D3DXMATRIX translation(const D3DXVECTOR3 *v)
{
    return v ? translation_matrix(v->x, v->y, v->z) : identity_matrix();
}

inline D3DXMATRIX negative_translation(const D3DXVECTOR3 *v)
{
    return v ? translation_matrix(-v->x, -v->y, -v->z) : identity_matrix();
}

inline D3DXMATRIX scaling_matrix(FLOAT x, FLOAT y, FLOAT z)
{
    D3DXMATRIX out = identity_matrix();
    out.m[0][0] = x, out.m[1][1] = y, out.m[2][2] = z;
    return out;
}

inline D3DXMATRIX rotation_x(double angle)
{
    double c = std::cos(angle), s = std::sin(angle);
    double m[4][4] = {{1, 0, 0, 0}, {0, c, s, 0}, {0, -s, c, 0}, {0, 0, 0, 1}};
    return as_matrix(m);
}

inline D3DXMATRIX rotation_y(double angle)
{
    double c = std::cos(angle), s = std::sin(angle);
    double m[4][4] = {{c, 0, -s, 0}, {0, 1, 0, 0}, {s, 0, c, 0}, {0, 0, 0, 1}};
    return as_matrix(m);
}

inline D3DXMATRIX rotation_z(double angle)
{
    double c = std::cos(angle), s = std::sin(angle);
    double m[4][4] = {{c, s, 0, 0}, {-s, c, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};
    return as_matrix(m);
}

inline D3DXMATRIX from_quaternion(const D3DXQUATERNION &q)
{
    double x = q.x, y = q.y, z = q.z, w = q.w;
    double m[4][4] = {
        {1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w), 0},
        {2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w), 0},
        {2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y), 0},
        {0, 0, 0, 1}};
    return as_matrix(m);
}

inline bool matrix_inverse(const D3DXMATRIX &m, D3DXMATRIX &out, double *determinant = nullptr)
{
    double a[4][4], inv[4][4] = {};
    to_double(m, a);
    for (int i = 0; i < 4; ++i) inv[i][i] = 1;
    double det = 1;
    for (int col = 0; col < 4; ++col) {
        int pivot = col;
        for (int row = col + 1; row < 4; ++row)
            if (std::fabs(a[row][col]) > std::fabs(a[pivot][col])) pivot = row;
        if (std::fabs(a[pivot][col]) < 1e-12) {
            if (determinant) *determinant = 0;
            out = zero_matrix();
            return false;
        }
        if (pivot != col) {
            for (int j = 0; j < 4; ++j) std::swap(a[pivot][j], a[col][j]), std::swap(inv[pivot][j], inv[col][j]);
            det = -det;
        }
        double p = a[col][col];
        det *= p;
        for (int j = 0; j < 4; ++j) a[col][j] /= p, inv[col][j] /= p;
        for (int row = 0; row < 4; ++row) {
            if (row == col) continue;
            double f = a[row][col];
            if (f == 0) continue;
            for (int j = 0; j < 4; ++j) a[row][j] -= f * a[col][j], inv[row][j] -= f * inv[col][j];
        }
    }
    if (determinant) *determinant = det;
    out = as_matrix(inv);
    return true;
}

inline D3DXMATRIX inverse_or_identity(const D3DXMATRIX &m)
{
    D3DXMATRIX out;
    return matrix_inverse(m, out) ? out : identity_matrix();
}

/* Out = Q2 * Q1, as documented for D3DXQuaternionMultiply (same order as D3DXMatrixMultiply). */
inline D3DXQUATERNION hamilton(const D3DXQUATERNION &a, const D3DXQUATERNION &b)
{
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
            a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
            a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}

inline D3DXQUATERNION quat_axis_angle(const D3DXVECTOR3 &axis, double angle)
{
    double half = angle * 0.5, s = std::sin(half);
    return {FLOAT(axis.x * s), FLOAT(axis.y * s), FLOAT(axis.z * s), FLOAT(std::cos(half))};
}

inline double length3(double x, double y, double z) { return std::sqrt(x * x + y * y + z * z); }
inline D3DXVECTOR3 vec3(double x, double y, double z) { return {FLOAT(x), FLOAT(y), FLOAT(z)}; }

inline D3DXQUATERNION normalized(D3DXQUATERNION q)
{
    double len = std::sqrt(double(q.x) * q.x + double(q.y) * q.y + double(q.z) * q.z + double(q.w) * q.w);
    if (len > 0)
        q.x = FLOAT(q.x / len), q.y = FLOAT(q.y / len), q.z = FLOAT(q.z / len), q.w = FLOAT(q.w / len);
    return q;
}

inline D3DXQUATERNION slerp(const D3DXQUATERNION &q1, D3DXQUATERNION q2, double t)
{
    double dot = double(q1.x) * q2.x + double(q1.y) * q2.y + double(q1.z) * q2.z + double(q1.w) * q2.w;
    if (dot < 0) {
        q2.x = -q2.x, q2.y = -q2.y, q2.z = -q2.z, q2.w = -q2.w;
        dot = -dot;
    }
    if (dot > 0.9995) {
        D3DXQUATERNION out = {FLOAT(q1.x + (q2.x - q1.x) * t), FLOAT(q1.y + (q2.y - q1.y) * t),
                              FLOAT(q1.z + (q2.z - q1.z) * t), FLOAT(q1.w + (q2.w - q1.w) * t)};
        return normalized(out);
    }
    double theta = std::acos(std::min(1.0, dot)), sin_theta = std::sin(theta);
    double a = std::sin((1 - t) * theta) / sin_theta, b = std::sin(t * theta) / sin_theta;
    return {FLOAT(q1.x * a + q2.x * b), FLOAT(q1.y * a + q2.y * b), FLOAT(q1.z * a + q2.z * b),
            FLOAT(q1.w * a + q2.w * b)};
}

inline D3DXQUATERNION quat_exp(const D3DXQUATERNION &q)
{
    double theta = length3(q.x, q.y, q.z);
    if (theta < 1e-9) return {0, 0, 0, 1};
    double s = std::sin(theta) / theta;
    return {FLOAT(q.x * s), FLOAT(q.y * s), FLOAT(q.z * s), FLOAT(std::cos(theta))};
}

inline D3DXQUATERNION quat_ln(const D3DXQUATERNION &q)
{
    double w = std::clamp(double(q.w), -1.0, 1.0), theta = std::acos(w);
    double s = std::sin(theta);
    if (std::fabs(s) < 1e-9) return {0, 0, 0, 0};
    return {FLOAT(q.x * theta / s), FLOAT(q.y * theta / s), FLOAT(q.z * theta / s), 0};
}

inline void transform4(const D3DXMATRIX &m, double x, double y, double z, double w, double out[4])
{
    out[0] = x * m.m[0][0] + y * m.m[1][0] + z * m.m[2][0] + w * m.m[3][0];
    out[1] = x * m.m[0][1] + y * m.m[1][1] + z * m.m[2][1] + w * m.m[3][1];
    out[2] = x * m.m[0][2] + y * m.m[1][2] + z * m.m[2][2] + w * m.m[3][2];
    out[3] = x * m.m[0][3] + y * m.m[1][3] + z * m.m[2][3] + w * m.m[3][3];
}

} // namespace d3dxmath

#endif
