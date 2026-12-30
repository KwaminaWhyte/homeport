/* D3DX 9 matrix functions. Formulas follow Microsoft's public D3DX documentation. */
#include "d3dx_math_internal.h"

using namespace d3dxmath;

D3DXMATRIX *WINAPI D3DXMatrixIdentity(D3DXMATRIX *out)
{
    if (out) *out = identity_matrix();
    return out;
}

BOOL WINAPI D3DXMatrixIsIdentity(const D3DXMATRIX *m)
{
    if (!m) return FALSE;
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) {
            float want = i == j ? 1.f : 0.f;
            if (std::fabs(m->m[i][j] - want) > 1e-6f) return FALSE;
        }
    return TRUE;
}

D3DXMATRIX *WINAPI D3DXMatrixTranslation(D3DXMATRIX *out, FLOAT x, FLOAT y, FLOAT z)
{
    if (out) *out = translation_matrix(x, y, z);
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixScaling(D3DXMATRIX *out, FLOAT x, FLOAT y, FLOAT z)
{
    if (out) *out = scaling_matrix(x, y, z);
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixRotationX(D3DXMATRIX *out, FLOAT angle)
{
    if (out) *out = rotation_x(angle);
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixRotationY(D3DXMATRIX *out, FLOAT angle)
{
    if (out) *out = rotation_y(angle);
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixRotationZ(D3DXMATRIX *out, FLOAT angle)
{
    if (out) *out = rotation_z(angle);
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixRotationAxis(D3DXMATRIX *out, const D3DXVECTOR3 *axis, FLOAT angle)
{
    if (!out || !axis) return out;
    double x = axis->x, y = axis->y, z = axis->z;
    double len = length3(x, y, z);
    if (len > 0) x /= len, y /= len, z /= len;
    double c = std::cos(angle), s = std::sin(angle), t = 1 - c;
    double m[4][4] = {
        {t * x * x + c, t * x * y + s * z, t * x * z - s * y, 0},
        {t * x * y - s * z, t * y * y + c, t * y * z + s * x, 0},
        {t * x * z + s * y, t * y * z - s * x, t * z * z + c, 0},
        {0, 0, 0, 1}};
    *out = as_matrix(m);
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixRotationQuaternion(D3DXMATRIX *out, const D3DXQUATERNION *q)
{
    if (out && q) *out = from_quaternion(*q);
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixRotationYawPitchRoll(D3DXMATRIX *out, FLOAT yaw, FLOAT pitch, FLOAT roll)
{
    if (!out) return out;
    D3DXVECTOR3 y_axis = {0, 1, 0}, x_axis = {1, 0, 0}, z_axis = {0, 0, 1};
    D3DXQUATERNION qy = quat_axis_angle(y_axis, yaw), qp = quat_axis_angle(x_axis, pitch),
                   qr = quat_axis_angle(z_axis, roll);
    *out = from_quaternion(hamilton(hamilton(qy, qp), qr));
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixLookAtLH(D3DXMATRIX *out, const D3DXVECTOR3 *eye, const D3DXVECTOR3 *at,
                                      const D3DXVECTOR3 *up)
{
    if (!out || !eye || !at || !up) return out;
    double zx = at->x - eye->x, zy = at->y - eye->y, zz = at->z - eye->z;
    double zl = length3(zx, zy, zz);
    if (zl > 0) zx /= zl, zy /= zl, zz /= zl;
    double xx = up->y * zz - up->z * zy, xy = up->z * zx - up->x * zz, xz = up->x * zy - up->y * zx;
    double xl = length3(xx, xy, xz);
    if (xl > 0) xx /= xl, xy /= xl, xz /= xl;
    double yx = zy * xz - zz * xy, yy = zz * xx - zx * xz, yz = zx * xy - zy * xx;
    double m[4][4] = {
        {xx, yx, zx, 0},
        {xy, yy, zy, 0},
        {xz, yz, zz, 0},
        {-(xx * eye->x + xy * eye->y + xz * eye->z), -(yx * eye->x + yy * eye->y + yz * eye->z),
         -(zx * eye->x + zy * eye->y + zz * eye->z), 1}};
    *out = as_matrix(m);
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixLookAtRH(D3DXMATRIX *out, const D3DXVECTOR3 *eye, const D3DXVECTOR3 *at,
                                      const D3DXVECTOR3 *up)
{
    if (!out || !eye || !at || !up) return out;
    double zx = eye->x - at->x, zy = eye->y - at->y, zz = eye->z - at->z;
    double zl = length3(zx, zy, zz);
    if (zl > 0) zx /= zl, zy /= zl, zz /= zl;
    double xx = up->y * zz - up->z * zy, xy = up->z * zx - up->x * zz, xz = up->x * zy - up->y * zx;
    double xl = length3(xx, xy, xz);
    if (xl > 0) xx /= xl, xy /= xl, xz /= xl;
    double yx = zy * xz - zz * xy, yy = zz * xx - zx * xz, yz = zx * xy - zy * xx;
    double m[4][4] = {
        {xx, yx, zx, 0},
        {xy, yy, zy, 0},
        {xz, yz, zz, 0},
        {-(xx * eye->x + xy * eye->y + xz * eye->z), -(yx * eye->x + yy * eye->y + yz * eye->z),
         -(zx * eye->x + zy * eye->y + zz * eye->z), 1}};
    *out = as_matrix(m);
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixPerspectiveLH(D3DXMATRIX *out, FLOAT width, FLOAT height, FLOAT zn, FLOAT zf)
{
    if (!out) return out;
    D3DXMATRIX m = zero_matrix();
    m.m[0][0] = 2 * zn / width, m.m[1][1] = 2 * zn / height, m.m[2][2] = zf / (zf - zn), m.m[2][3] = 1;
    m.m[3][2] = zn * zf / (zn - zf);
    *out = m;
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixPerspectiveRH(D3DXMATRIX *out, FLOAT width, FLOAT height, FLOAT zn, FLOAT zf)
{
    if (!out) return out;
    D3DXMATRIX m = zero_matrix();
    m.m[0][0] = 2 * zn / width, m.m[1][1] = 2 * zn / height, m.m[2][2] = zf / (zn - zf), m.m[2][3] = -1;
    m.m[3][2] = zn * zf / (zn - zf);
    *out = m;
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixPerspectiveFovLH(D3DXMATRIX *out, FLOAT fovy, FLOAT aspect, FLOAT zn, FLOAT zf)
{
    if (!out) return out;
    double ys = 1.0 / std::tan(fovy * 0.5), xs = ys / aspect;
    D3DXMATRIX m = zero_matrix();
    m.m[0][0] = FLOAT(xs), m.m[1][1] = FLOAT(ys), m.m[2][2] = zf / (zf - zn), m.m[2][3] = 1;
    m.m[3][2] = zn * zf / (zn - zf);
    *out = m;
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixPerspectiveFovRH(D3DXMATRIX *out, FLOAT fovy, FLOAT aspect, FLOAT zn, FLOAT zf)
{
    if (!out) return out;
    double ys = 1.0 / std::tan(fovy * 0.5), xs = ys / aspect;
    D3DXMATRIX m = zero_matrix();
    m.m[0][0] = FLOAT(xs), m.m[1][1] = FLOAT(ys), m.m[2][2] = zf / (zn - zf), m.m[2][3] = -1;
    m.m[3][2] = zn * zf / (zn - zf);
    *out = m;
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixPerspectiveOffCenterLH(D3DXMATRIX *out, FLOAT l, FLOAT r, FLOAT b, FLOAT t,
                                                    FLOAT zn, FLOAT zf)
{
    if (!out) return out;
    D3DXMATRIX m = zero_matrix();
    m.m[0][0] = 2 * zn / (r - l), m.m[1][1] = 2 * zn / (t - b);
    m.m[2][0] = (l + r) / (l - r), m.m[2][1] = (t + b) / (b - t);
    m.m[2][2] = zf / (zf - zn), m.m[2][3] = 1, m.m[3][2] = zn * zf / (zn - zf);
    *out = m;
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixPerspectiveOffCenterRH(D3DXMATRIX *out, FLOAT l, FLOAT r, FLOAT b, FLOAT t,
                                                    FLOAT zn, FLOAT zf)
{
    if (!out) return out;
    D3DXMATRIX m = zero_matrix();
    m.m[0][0] = 2 * zn / (r - l), m.m[1][1] = 2 * zn / (t - b);
    m.m[2][0] = (l + r) / (r - l), m.m[2][1] = (t + b) / (t - b);
    m.m[2][2] = zf / (zn - zf), m.m[2][3] = -1, m.m[3][2] = zn * zf / (zn - zf);
    *out = m;
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixOrthoLH(D3DXMATRIX *out, FLOAT width, FLOAT height, FLOAT zn, FLOAT zf)
{
    if (!out) return out;
    D3DXMATRIX m = identity_matrix();
    m.m[0][0] = 2 / width, m.m[1][1] = 2 / height, m.m[2][2] = 1 / (zf - zn), m.m[3][2] = zn / (zn - zf);
    *out = m;
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixOrthoRH(D3DXMATRIX *out, FLOAT width, FLOAT height, FLOAT zn, FLOAT zf)
{
    if (!out) return out;
    D3DXMATRIX m = identity_matrix();
    m.m[0][0] = 2 / width, m.m[1][1] = 2 / height, m.m[2][2] = 1 / (zn - zf), m.m[3][2] = zn / (zn - zf);
    *out = m;
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixOrthoOffCenterLH(D3DXMATRIX *out, FLOAT l, FLOAT r, FLOAT b, FLOAT t, FLOAT zn, FLOAT zf)
{
    if (!out) return out;
    D3DXMATRIX m = identity_matrix();
    m.m[0][0] = 2 / (r - l), m.m[1][1] = 2 / (t - b), m.m[3][0] = (l + r) / (l - r),
    m.m[3][1] = (t + b) / (b - t), m.m[2][2] = 1 / (zf - zn), m.m[3][2] = zn / (zn - zf);
    *out = m;
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixOrthoOffCenterRH(D3DXMATRIX *out, FLOAT l, FLOAT r, FLOAT b, FLOAT t, FLOAT zn, FLOAT zf)
{
    if (!out) return out;
    D3DXMATRIX m = identity_matrix();
    m.m[0][0] = 2 / (r - l), m.m[1][1] = 2 / (t - b), m.m[3][0] = (l + r) / (l - r),
    m.m[3][1] = (t + b) / (b - t), m.m[2][2] = 1 / (zn - zf), m.m[3][2] = zn / (zn - zf);
    *out = m;
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixMultiply(D3DXMATRIX *out, const D3DXMATRIX *a, const D3DXMATRIX *b)
{
    if (!out || !a || !b) return out;
    D3DXMATRIX result = multiply(*a, *b);
    *out = result;
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixMultiplyTranspose(D3DXMATRIX *out, const D3DXMATRIX *a, const D3DXMATRIX *b)
{
    if (!out || !a || !b) return out;
    D3DXMATRIX result = transpose(multiply(*a, *b));
    *out = result;
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixTranspose(D3DXMATRIX *out, const D3DXMATRIX *m)
{
    if (!out || !m) return out;
    D3DXMATRIX result = transpose(*m);
    *out = result;
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixInverse(D3DXMATRIX *out, FLOAT *determinant, const D3DXMATRIX *m)
{
    if (!m) return nullptr;
    D3DXMATRIX result;
    double det = 0;
    bool ok = matrix_inverse(*m, result, &det);
    if (determinant) *determinant = FLOAT(det);
    if (!ok) {
        if (out) *out = zero_matrix();
        return nullptr;
    }
    if (out) *out = result;
    return out;
}

FLOAT WINAPI D3DXMatrixDeterminant(const D3DXMATRIX *m)
{
    if (!m) return 0;
    double a[4][4], det = 1;
    to_double(*m, a);
    for (int col = 0; col < 4; ++col) {
        int pivot = col;
        for (int row = col + 1; row < 4; ++row)
            if (std::fabs(a[row][col]) > std::fabs(a[pivot][col])) pivot = row;
        if (std::fabs(a[pivot][col]) < 1e-12) return 0;
        if (pivot != col) {
            for (int j = 0; j < 4; ++j) std::swap(a[pivot][j], a[col][j]);
            det = -det;
        }
        det *= a[col][col];
        for (int row = col + 1; row < 4; ++row) {
            double f = a[row][col] / a[col][col];
            for (int j = col; j < 4; ++j) a[row][j] -= f * a[col][j];
        }
    }
    return FLOAT(det);
}

D3DXMATRIX *WINAPI D3DXMatrixAffineTransformation(D3DXMATRIX *out, FLOAT scaling, const D3DXVECTOR3 *rotation_center,
                                                   const D3DXQUATERNION *rotation, const D3DXVECTOR3 *translation_vec)
{
    if (!out) return out;
    D3DXMATRIX ms = scaling_matrix(scaling, scaling, scaling);
    D3DXMATRIX mr = rotation ? from_quaternion(*rotation) : identity_matrix();
    D3DXMATRIX mrc = translation(rotation_center), mrc_inv = negative_translation(rotation_center);
    *out = multiply(multiply(multiply(multiply(ms, mrc_inv), mr), mrc), translation(translation_vec));
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixAffineTransformation2D(D3DXMATRIX *out, FLOAT scaling, const D3DXVECTOR2 *rotation_center,
                                                     FLOAT rotation_angle, const D3DXVECTOR2 *translation_vec)
{
    if (!out) return out;
    FLOAT cx = rotation_center ? rotation_center->x : 0, cy = rotation_center ? rotation_center->y : 0;
    D3DXMATRIX ms = scaling_matrix(scaling, scaling, 1);
    D3DXMATRIX mr = rotation_z(rotation_angle);
    D3DXMATRIX mrc = translation_matrix(cx, cy, 0), mrc_inv = translation_matrix(-cx, -cy, 0);
    FLOAT tx = translation_vec ? translation_vec->x : 0, ty = translation_vec ? translation_vec->y : 0;
    *out = multiply(multiply(multiply(multiply(ms, mrc_inv), mr), mrc), translation_matrix(tx, ty, 0));
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixTransformation(D3DXMATRIX *out, const D3DXVECTOR3 *scaling_center,
                                             const D3DXQUATERNION *scaling_rotation, const D3DXVECTOR3 *scaling,
                                             const D3DXVECTOR3 *rotation_center, const D3DXQUATERNION *rotation,
                                             const D3DXVECTOR3 *translation_vec)
{
    if (!out) return out;
    D3DXMATRIX msc = translation(scaling_center), msc_inv = negative_translation(scaling_center);
    D3DXMATRIX msr = scaling_rotation ? from_quaternion(*scaling_rotation) : identity_matrix();
    D3DXMATRIX msr_inv = inverse_or_identity(msr);
    D3DXMATRIX ms = scaling ? scaling_matrix(scaling->x, scaling->y, scaling->z) : identity_matrix();
    D3DXMATRIX mrc = translation(rotation_center), mrc_inv = negative_translation(rotation_center);
    D3DXMATRIX mr = rotation ? from_quaternion(*rotation) : identity_matrix();
    D3DXMATRIX mt = translation(translation_vec);
    *out = multiply(multiply(multiply(multiply(multiply(multiply(multiply(multiply(msc_inv, msr_inv), ms), msr), msc),
                                           mrc_inv), mr), mrc), mt);
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixTransformation2D(D3DXMATRIX *out, const D3DXVECTOR2 *scaling_center,
                                               FLOAT scaling_rotation, const D3DXVECTOR2 *scaling,
                                               const D3DXVECTOR2 *rotation_center, FLOAT rotation_angle,
                                               const D3DXVECTOR2 *translation_vec)
{
    if (!out) return out;
    FLOAT scx = scaling_center ? scaling_center->x : 0, scy = scaling_center ? scaling_center->y : 0;
    FLOAT rcx = rotation_center ? rotation_center->x : 0, rcy = rotation_center ? rotation_center->y : 0;
    FLOAT tx = translation_vec ? translation_vec->x : 0, ty = translation_vec ? translation_vec->y : 0;
    D3DXMATRIX msc = translation_matrix(scx, scy, 0), msc_inv = translation_matrix(-scx, -scy, 0);
    D3DXMATRIX msr = rotation_z(scaling_rotation), msr_inv = rotation_z(-scaling_rotation);
    D3DXMATRIX ms = scaling ? scaling_matrix(scaling->x, scaling->y, 1) : identity_matrix();
    D3DXMATRIX mrc = translation_matrix(rcx, rcy, 0), mrc_inv = translation_matrix(-rcx, -rcy, 0);
    D3DXMATRIX mr = rotation_z(rotation_angle);
    D3DXMATRIX mt = translation_matrix(tx, ty, 0);
    *out = multiply(multiply(multiply(multiply(multiply(multiply(multiply(multiply(msc_inv, msr_inv), ms), msr), msc),
                                           mrc_inv), mr), mrc), mt);
    return out;
}

HRESULT WINAPI D3DXMatrixDecompose(D3DXVECTOR3 *scale, D3DXQUATERNION *rotation, D3DXVECTOR3 *translation_out,
                                   const D3DXMATRIX *m)
{
    if (!scale || !rotation || !translation_out || !m) return D3DERR_INVALIDCALL;
    double r00 = m->m[0][0], r01 = m->m[0][1], r02 = m->m[0][2];
    double r10 = m->m[1][0], r11 = m->m[1][1], r12 = m->m[1][2];
    double r20 = m->m[2][0], r21 = m->m[2][1], r22 = m->m[2][2];
    double sx = length3(r00, r01, r02), sy = length3(r10, r11, r12), sz = length3(r20, r21, r22);
    if (sx < 1e-12 || sy < 1e-12 || sz < 1e-12) return D3DERR_INVALIDCALL;
    r00 /= sx, r01 /= sx, r02 /= sx;
    r10 /= sy, r11 /= sy, r12 /= sy;
    r20 /= sz, r21 /= sz, r22 /= sz;
    double det = r00 * (r11 * r22 - r12 * r21) - r01 * (r10 * r22 - r12 * r20) + r02 * (r10 * r21 - r11 * r20);
    if (det < 0) {
        sx = -sx;
        r00 = -r00, r01 = -r01, r02 = -r02;
    }
    scale->x = FLOAT(sx), scale->y = FLOAT(sy), scale->z = FLOAT(sz);
    translation_out->x = m->m[3][0], translation_out->y = m->m[3][1], translation_out->z = m->m[3][2];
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
    *rotation = normalized(q);
    return D3D_OK;
}

D3DXMATRIX *WINAPI D3DXMatrixReflect(D3DXMATRIX *out, const D3DXPLANE *plane)
{
    if (!out || !plane) return out;
    D3DXPLANE p;
    D3DXPlaneNormalize(&p, plane);
    double a = p.a, b = p.b, c = p.c, d = p.d;
    double m[4][4] = {{-2 * a * a + 1, -2 * b * a, -2 * c * a, 0},
                      {-2 * a * b, -2 * b * b + 1, -2 * c * b, 0},
                      {-2 * a * c, -2 * b * c, -2 * c * c + 1, 0},
                      {-2 * a * d, -2 * b * d, -2 * c * d, 1}};
    *out = as_matrix(m);
    return out;
}

D3DXMATRIX *WINAPI D3DXMatrixShadow(D3DXMATRIX *out, const D3DXVECTOR4 *light, const D3DXPLANE *plane)
{
    if (!out || !light || !plane) return out;
    D3DXPLANE p;
    D3DXPlaneNormalize(&p, plane);
    double a = p.a, b = p.b, c = p.c, d = p.d;
    double lx = light->x, ly = light->y, lz = light->z, lw = light->w;
    double dot = -(a * lx + b * ly + c * lz + d * lw);
    double m[4][4] = {{a * lx + dot, a * ly, a * lz, a * lw},
                      {b * lx, b * ly + dot, b * lz, b * lw},
                      {c * lx, c * ly, c * lz + dot, c * lw},
                      {d * lx, d * ly, d * lz, d * lw + dot}};
    *out = as_matrix(m);
    return out;
}
