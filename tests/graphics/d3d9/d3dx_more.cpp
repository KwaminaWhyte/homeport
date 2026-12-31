/* D3DX maths, more file formats, cube and volume textures, palettes, saving and normal maps. */
#include "check.h"
#include "../../../kit/src/d3d9/d3dx_math.h"
#include "../../../kit/src/d3d9/d3dx_extra.h"
#include "../../../kit/src/d3d9/d3dx_pictures.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef std::vector<BYTE> Bytes;

static void put(Bytes &to, unsigned long long value, int size)
{
    for (int i = 0; i < size; ++i) to.push_back(BYTE(value >> (8 * i)));
}

static bool about(float a, float b, float steps = 1e-4f) { return fabsf(a - b) <= steps; }

/* Where a point lands, and whether that is so. */
static bool lands(const D3DXMATRIX &m, D3DXVECTOR3 from, float x, float y, float z)
{
    D3DXVECTOR3 to;
    D3DXVec3TransformCoord(&to, &from, &m);
    return about(to.x, x) && about(to.y, y) && about(to.z, z);
}
/* The corners of what a projection shows go to the corners of the screen, and a shadow lies on its plane. */
static void projections()
{
    D3DXMATRIX m;
    D3DXMatrixOrthoLH(&m, 8, 6, 1, 11);
    CHECK(lands(m, {-4, -3, 1}, -1, -1, 0) && lands(m, {4, 3, 11}, 1, 1, 1));
    D3DXMatrixOrthoRH(&m, 8, 6, 1, 11);
    CHECK(lands(m, {-4, -3, -1}, -1, -1, 0) && lands(m, {4, 3, -11}, 1, 1, 1));
    D3DXMatrixOrthoOffCenterLH(&m, 2, 10, 7, 3, 1, 11);
    CHECK(lands(m, {2, 7, 1}, -1, -1, 0) && lands(m, {10, 3, 11}, 1, 1, 1));
    D3DXMatrixOrthoOffCenterRH(&m, 2, 10, 7, 3, 1, 11);
    CHECK(lands(m, {2, 7, -1}, -1, -1, 0) && lands(m, {10, 3, -11}, 1, 1, 1));
    D3DXMatrixPerspectiveLH(&m, 8, 6, 2, 10);
    CHECK(lands(m, {-4, -3, 2}, -1, -1, 0) && lands(m, {20, 15, 10}, 1, 1, 1));
    D3DXMatrixPerspectiveRH(&m, 8, 6, 2, 10);
    CHECK(lands(m, {-4, -3, -2}, -1, -1, 0) && lands(m, {20, 15, -10}, 1, 1, 1));
    D3DXMatrixPerspectiveOffCenterLH(&m, 2, 10, 3, 7, 2, 10);
    CHECK(lands(m, {2, 3, 2}, -1, -1, 0) && lands(m, {50, 35, 10}, 1, 1, 1));
    D3DXMatrixPerspectiveOffCenterRH(&m, 2, 10, 3, 7, 2, 10);
    CHECK(lands(m, {2, 3, -2}, -1, -1, 0) && lands(m, {50, 35, -10}, 1, 1, 1));

    const D3DXPLANE floor_plane = {0, 2, 0, -2}; /* y = 1 */
    const D3DXVECTOR4 lamp = {0, 5, 0, 1}, sun = {1, 1, 0, 0};
    D3DXMatrixShadow(&m, &lamp, &floor_plane);
    CHECK(lands(m, {1, 3, 2}, 2, 1, 4) && lands(m, {7, 1, 8}, 7, 1, 8));
    D3DXMatrixShadow(&m, &sun, &floor_plane);
    CHECK(lands(m, {5, 3, 2}, 3, 1, 2));
    D3DXMatrixReflect(&m, &floor_plane);
    CHECK(lands(m, {5, 3, 2}, 5, -1, 2));

    const D3DXVECTOR3 long_axis = {0, 0, 5}, a = {0, 0, 1}, b = {4, 0, 1}, c = {0, 4, 1};
    D3DXQUATERNION q[4], in, out, last;
    for (int i = 0; i < 4; ++i) D3DXQuaternionRotationAxis(&q[i], &long_axis, 0.7f * float(i));
    CHECK(about(D3DXQuaternionLength(&q[1]), 1) && about(q[1].w, cosf(0.35f)));
    D3DXQuaternionSquadSetup(&in, &out, &last, &q[0], &q[1], &q[2], &q[3]); /* an even turn stays one */
    CHECK(about(in.z, q[1].z) && about(in.w, q[1].w) && about(out.z, q[2].z) && about(out.w, q[2].w) && about(last.z, q[2].z));
    D3DXPLANE plane;
    D3DXPlaneFromPoints(&plane, &a, &b, &c);
    CHECK(about(plane.c, 1) && about(plane.d, -1));
}

static void d3dx_math_kit()
{
    projections();
    D3DXMATRIX m, a, b;
    CHECK(D3DXMatrixIdentity(&m) == &m && D3DXMatrixIsIdentity(&m) && about(m.m[0][0], 1) && about(m.m[3][3], 1));
    D3DXMatrixTranslation(&m, 1, 2, 3);
    CHECK(about(m.m[3][0], 1) && about(m.m[3][1], 2) && about(m.m[3][2], 3) && about(m.m[0][0], 1));
    D3DXMatrixScaling(&m, 2, 3, 4);
    CHECK(about(m.m[0][0], 2) && about(m.m[1][1], 3) && about(m.m[2][2], 4));
    const float half_pi = 1.57079632679f;
    D3DXMatrixRotationX(&m, half_pi);
    CHECK(about(m.m[0][0], 1) && about(m.m[1][1], 0) && about(m.m[1][2], 1) && about(m.m[2][1], -1));
    D3DXMatrixRotationY(&m, half_pi);
    CHECK(about(m.m[0][0], 0) && about(m.m[0][2], -1) && about(m.m[2][0], 1) && about(m.m[2][2], 0));
    D3DXMatrixRotationZ(&m, half_pi);
    CHECK(about(m.m[0][0], 0) && about(m.m[0][1], 1) && about(m.m[1][0], -1) && about(m.m[1][1], 0));
    D3DXMatrixRotationYawPitchRoll(&a, 0, 0, half_pi);
    D3DXMatrixRotationZ(&b, half_pi);
    bool same = true;
    for (int i = 0; i < 4; ++i) for (int j = 0; j < 4; ++j) same &= about(a.m[i][j], b.m[i][j]);
    CHECK(same);

    D3DXVECTOR3 eye = {0, 0, -5}, at = {0, 0, 0}, up = {0, 1, 0};
    D3DXMatrixLookAtLH(&m, &eye, &at, &up);
    CHECK(about(m.m[0][0], 1) && about(m.m[1][1], 1) && about(m.m[2][2], 1) && about(m.m[3][2], 5));
    D3DXMatrixLookAtRH(&m, &eye, &at, &up);
    CHECK(about(m.m[2][2], -1) && about(m.m[3][2], -5));

    D3DXMatrixPerspectiveFovLH(&m, half_pi, 1, 1, 11);
    CHECK(about(m.m[0][0], 1) && about(m.m[1][1], 1) && about(m.m[2][2], 1.1f) && about(m.m[2][3], 1) &&
          about(m.m[3][2], -1.1f) && about(m.m[3][3], 0));
    D3DXMatrixPerspectiveFovRH(&m, half_pi, 1, 1, 11);
    CHECK(about(m.m[2][3], -1) && about(m.m[2][2], 11.f / -10.f));
    D3DXMatrixOrthoLH(&m, 2, 4, 1, 11);
    CHECK(about(m.m[0][0], 1) && about(m.m[1][1], 0.5f) && about(m.m[2][2], 0.1f) && about(m.m[3][2], -0.1f));

    D3DXVECTOR3 p = {1, 2, 3}, out3;
    D3DXMatrixScaling(&a, 2, 2, 2);
    D3DXMatrixTranslation(&b, 10, 0, 0);
    D3DXMatrixMultiply(&m, &a, &b);
    D3DXVec3TransformCoord(&out3, &p, &m);
    CHECK(about(out3.x, 12) && about(out3.y, 4) && about(out3.z, 6));
    D3DXMatrixInverse(&m, nullptr, &m);
    D3DXVec3TransformCoord(&out3, &out3, &m);
    CHECK(about(out3.x, 1) && about(out3.y, 2) && about(out3.z, 3));
    D3DXMatrixScaling(&m, 2, 3, 4);
    FLOAT det = 0;
    CHECK(about(D3DXMatrixDeterminant(&m), 24));
    CHECK(D3DXMatrixInverse(&a, &det, &m) == &a && about(det, 24) && about(a.m[0][0], 0.5f) && about(a.m[1][1], 1.f / 3) &&
          about(a.m[2][2], 0.25f));
    D3DXMatrixScaling(&m, 0, 1, 1);
    CHECK(D3DXMatrixInverse(&a, &det, &m) == nullptr && about(det, 0));

    D3DXMATRIX r;
    D3DXMatrixRotationZ(&r, half_pi);
    D3DXMatrixScaling(&a, 2, 3, 4);
    D3DXMatrixMultiply(&a, &a, &r);
    D3DXMatrixTranslation(&b, 1, 2, 3);
    D3DXMatrixMultiply(&m, &a, &b);
    D3DXVECTOR3 scale, translation;
    D3DXQUATERNION rotation, qz;
    CHECK(D3DXMatrixDecompose(&scale, &rotation, &translation, &m) == D3D_OK);
    CHECK(about(scale.x, 2) && about(scale.y, 3) && about(scale.z, 4) && about(translation.x, 1) && about(translation.y, 2) &&
          about(translation.z, 3));
    D3DXVECTOR3 z_axis = {0, 0, 1};
    D3DXQuaternionRotationAxis(&qz, &z_axis, half_pi);
    CHECK(about(fabs(rotation.w), fabs(qz.w)) && about(fabs(rotation.z), fabs(qz.z)) && about(rotation.x, 0) && about(rotation.y, 0));

    D3DXVECTOR3 x = {1, 0, 0}, y = {0, 1, 0}, cross, norm;
    D3DXVec3Cross(&cross, &x, &y);
    CHECK(about(cross.z, 1) && about(D3DXVec3Dot(&x, &y), 0));
    D3DXVECTOR3 three = {3, 4, 0};
    D3DXVec3Normalize(&norm, &three);
    CHECK(about(norm.x, 0.6f) && about(norm.y, 0.8f) && about(D3DXVec3Length(&three), 5));
    D3DXVec3Lerp(&norm, &x, &y, 0.25f);
    CHECK(about(norm.x, 0.75f) && about(norm.y, 0.25f));
    D3DXVECTOR2 v2 = {5, 0};
    CHECK(about(D3DXVec2Length(&v2), 5));

    D3DVIEWPORT9 viewport = {0, 0, 800, 600, 0, 1};
    D3DXMATRIX identity;
    D3DXMatrixIdentity(&identity);
    D3DXVECTOR3 ndc = {0, 0, 0.5f}, screen, back;
    D3DXVec3Project(&screen, &ndc, &viewport, &identity, &identity, &identity);
    CHECK(about(screen.x, 400) && about(screen.y, 300) && about(screen.z, 0.5f));
    D3DXVec3Unproject(&back, &screen, &viewport, &identity, &identity, &identity);
    CHECK(about(back.x, 0) && about(back.y, 0) && about(back.z, 0.5f));

    D3DXQUATERNION qa, qb, qc;
    D3DXQuaternionIdentity(&qa);
    CHECK(about(qa.w, 1) && D3DXQuaternionIsIdentity(&qa));
    D3DXQuaternionRotationAxis(&qz, &z_axis, half_pi);
    CHECK(about(qz.z, 0.70710678f) && about(qz.w, 0.70710678f));
    D3DXMatrixRotationQuaternion(&m, &qz);
    D3DXQuaternionRotationMatrix(&qc, &m);
    CHECK(about(fabs(qc.z), fabs(qz.z)) && about(fabs(qc.w), fabs(qz.w)));
    D3DXQUATERNION identity_q = {0, 0, 0, 1};
    D3DXQuaternionSlerp(&qa, &identity_q, &qz, 0.5f);
    CHECK(about(qa.z, 0.3826834f) && about(qa.w, 0.9238795f));
    D3DXVECTOR3 y_axis = {0, 1, 0};
    D3DXQuaternionRotationAxis(&qb, &y_axis, half_pi);
    D3DXQuaternionMultiply(&qc, &qz, &qb);
    D3DXMatrixRotationQuaternion(&a, &qz);
    D3DXMatrixRotationQuaternion(&b, &qb);
    D3DXMatrixMultiply(&m, &a, &b);
    D3DXMatrixRotationQuaternion(&r, &qc);
    same = true;
    for (int i = 0; i < 4; ++i) for (int j = 0; j < 4; ++j) same &= about(m.m[i][j], r.m[i][j]);
    CHECK(same);
    D3DXVECTOR3 axis = {};
    FLOAT angle = 0;
    D3DXQuaternionRotationAxis(&qz, &z_axis, half_pi);
    D3DXQuaternionToAxisAngle(&qz, &axis, &angle);
    CHECK(about(angle, half_pi) && about(axis.x, 0) && about(axis.y, 0) && about(axis.z, 1));
    D3DXQuaternionLn(&qa, &qz);
    CHECK(about(qa.w, 0) && about(qa.z, 0.785398f));
    D3DXQuaternionExp(&qb, &qa);
    CHECK(about(qb.z, qz.z) && about(qb.w, qz.w));

    D3DXPLANE plane;
    D3DXVECTOR3 point = {0, 0, 2}, normal = {0, 0, 1};
    D3DXPlaneFromPointNormal(&plane, &point, &normal);
    CHECK(about(plane.a, 0) && about(plane.c, 1) && about(plane.d, -2));
    D3DXVECTOR3 probe = {0, 0, 5};
    CHECK(about(D3DXPlaneDotCoord(&plane, &probe), 3));
    D3DXVECTOR3 p1 = {0, 0, 0}, p2 = {1, 0, 0}, p3 = {0, 1, 0};
    D3DXPlaneFromPoints(&plane, &p1, &p2, &p3);
    CHECK(about(plane.a, 0) && about(plane.b, 0) && about(plane.c, 1) && about(plane.d, 0));
    D3DXPLANE two = {0, 0, 2, -4};
    D3DXPlaneNormalize(&plane, &two);
    CHECK(about(plane.c, 1) && about(plane.d, -2));
    D3DXVECTOR3 l1 = {0, 0, 0}, l2 = {0, 0, 4}, hit;
    CHECK(D3DXPlaneIntersectLine(&hit, &plane, &l1, &l2) == &hit && about(hit.z, 2));
    D3DXVECTOR3 parallel = {4, 0, 0};
    CHECK(D3DXPlaneIntersectLine(&hit, &plane, &l1, &parallel) == nullptr);
    D3DXMATRIX diag;
    D3DXMatrixScaling(&diag, 1, 0.5f, 1.f / 3);
    D3DXPLANE in_plane = {0, 0.70710678f, 0.70710678f, 0}, moved;
    D3DXPlaneTransform(&moved, &in_plane, &diag);
    CHECK(about(moved.b, 0.35355f, 1e-3f) && about(moved.c, 0.23570f, 1e-3f));

    D3DXCOLOR c1 = {1, 0, 0, 0.5f}, c2 = {0, 1, 0, 0.5f}, c;
    D3DXColorLerp(&c, &c1, &c2, 0.25f);
    CHECK(about(c.r, 0.75f) && about(c.g, 0.25f) && about(c.a, 0.5f));
    D3DXColorModulate(&c, &c1, &c2);
    CHECK(about(c.r, 0) && about(c.g, 0));
    D3DXColorNegative(&c, &c1);
    CHECK(about(c.r, 0) && about(c.g, 1) && about(c.b, 1) && about(c.a, 0.5f));
    D3DXCOLOR mixed = {0.5f, 0.25f, 0.25f, 1};
    D3DXColorAdjustSaturation(&c, &mixed, 0);
    CHECK(about(c.r, c.g, 1e-3f) && about(c.a, 1));
    D3DXColorAdjustContrast(&c, &mixed, 2);
    CHECK(about(c.r, 0.5f) && about(c.g, 0) && about(c.b, 0) && about(c.a, 1));
    D3DXPlaneTransformArray(&moved, sizeof moved, &in_plane, sizeof in_plane, &diag, 1);
}

static Bytes dds_header(UINT width, UINT height, UINT depth, UINT levels, UINT flags, UINT caps2, D3DFORMAT format)
{
    Bytes out;
    put(out, 0x20534444, 4), put(out, 124, 4), put(out, flags, 4);
    put(out, height, 4), put(out, width, 4), put(out, 0, 4), put(out, depth, 4), put(out, levels, 4);
    out.resize(76);
    if (format == D3DFMT_A8R8G8B8) {
        put(out, 32, 4), put(out, 0x41, 4), put(out, 0, 4), put(out, 32, 4);
        put(out, 0xff0000, 4), put(out, 0xff00, 4), put(out, 0xff, 4), put(out, 0xff000000, 4);
    } else {
        put(out, 32, 4), put(out, 4, 4), put(out, format, 4);
    }
    out.resize(108);
    put(out, 0x1000, 4);
    put(out, caps2, 4);
    out.resize(128);
    return out;
}

static Bytes dds_dx10(UINT width, UINT height, UINT depth, UINT dxgi, UINT dimension, UINT misc, const Bytes &data)
{
    Bytes out;
    put(out, 0x20534444, 4), put(out, 124, 4), put(out, 0x21007, 4);
    put(out, height, 4), put(out, width, 4), put(out, 0, 4), put(out, depth, 4), put(out, 1, 4);
    out.resize(76);
    put(out, 32, 4), put(out, 4, 4), put(out, 0x30315844u, 4); /* DX10 */
    out.resize(108);
    put(out, 0x1000, 4), put(out, 0, 4);
    out.resize(128);
    put(out, dxgi, 4), put(out, dimension, 4), put(out, misc, 4), put(out, 1, 4), put(out, 0, 4);
    out.insert(out.end(), data.begin(), data.end());
    return out;
}

static Bytes rle_bmp(int depth)
{
    Bytes out;
    int entries = 1 << depth;
    size_t offset = 14 + 40 + size_t(entries) * 4;
    Bytes pixels;
    if (depth == 8) {
        pixels.insert(pixels.end(), {4, 1, 0, 0});
        pixels.insert(pixels.end(), {0, 4, 0, 1, 2, 3, 0, 0});
        pixels.insert(pixels.end(), {0, 1});
    } else {
        pixels.insert(pixels.end(), {4, 0x12, 0, 0});
        pixels.insert(pixels.end(), {0, 4, 0x01, 0x23, 0, 0});
        pixels.insert(pixels.end(), {0, 1});
    }
    put(out, 0x4d42, 2);
    put(out, offset + pixels.size(), 4), put(out, 0, 4), put(out, offset, 4);
    put(out, 40, 4), put(out, 4, 4), put(out, 2, 4), put(out, 1, 2), put(out, depth, 2);
    put(out, depth == 8 ? 1 : 2, 4), put(out, 0, 4), put(out, 0, 4), put(out, 0, 4), put(out, 0, 4), put(out, 0, 4);
    for (int i = 0; i < entries; ++i) put(out, ((i * 16) << 16) | 0, 4); /* red channel in the palette */
    out.insert(out.end(), pixels.begin(), pixels.end());
    return out;
}

static Bytes ppm_binary()
{
    Bytes out;
    const char header[] = "P6\n2 2\n255\n";
    out.insert(out.end(), header, header + sizeof header - 1);
    const BYTE pixels[] = {255, 0, 0, 0, 255, 0, 0, 0, 255, 255, 255, 255};
    out.insert(out.end(), pixels, pixels + sizeof pixels);
    return out;
}

static Bytes pfm_file()
{
    Bytes out;
    const char header[] = "PF\n2 1\n-1.0\n";
    out.insert(out.end(), header, header + sizeof header - 1);
    const float values[] = {0.25f, 0.5f, 0.75f, 1.0f, 2.0f, 3.0f};
    BYTE raw[sizeof values];
    memcpy(raw, values, sizeof values);
    out.insert(out.end(), raw, raw + sizeof raw);
    return out;
}

static Bytes hdr_file()
{
    Bytes out;
    const char header[] = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 1 +X 2\n";
    out.insert(out.end(), header, header + sizeof header - 1);
    const BYTE pixels[] = {128, 128, 128, 129, 0, 0, 0, 0};
    out.insert(out.end(), pixels, pixels + sizeof pixels);
    return out;
}

static std::vector<DWORD> read_surface(IDirect3DSurface9 *surface, UINT &width, UINT &height)
{
    D3DSURFACE_DESC desc = {};
    D3DLOCKED_RECT locked = {};
    std::vector<DWORD> out;
    if (FAILED(surface->GetDesc(&desc)) || FAILED(surface->LockRect(&locked, nullptr, D3DLOCK_READONLY))) return out;
    width = desc.Width, height = desc.Height;
    out.resize(size_t(width) * height);
    for (UINT y = 0; y < height; ++y)
        memcpy(&out[size_t(y) * width], static_cast<BYTE *>(locked.pBits) + int(y) * locked.Pitch, width * 4);
    surface->UnlockRect();
    return out;
}

static std::vector<DWORD> texture_level(IDirect3DTexture9 *texture, UINT index)
{
    D3DSURFACE_DESC desc = {};
    D3DLOCKED_RECT locked = {};
    std::vector<DWORD> out;
    if (FAILED(texture->GetLevelDesc(index, &desc)) || FAILED(texture->LockRect(index, &locked, nullptr, D3DLOCK_READONLY))) return out;
    out.resize(size_t(desc.Width) * desc.Height);
    for (UINT y = 0; y < desc.Height; ++y)
        memcpy(&out[size_t(y) * desc.Width], static_cast<BYTE *>(locked.pBits) + int(y) * locked.Pitch, desc.Width * 4);
    texture->UnlockRect(index);
    return out;
}

static std::vector<DWORD> volume_pixels(IDirect3DVolume9 *volume, UINT &width, UINT &height, UINT &depth)
{
    D3DVOLUME_DESC desc = {};
    D3DLOCKED_BOX locked = {};
    std::vector<DWORD> out;
    if (FAILED(volume->GetDesc(&desc)) || FAILED(volume->LockBox(&locked, nullptr, D3DLOCK_READONLY))) return out;
    width = desc.Width, height = desc.Height, depth = desc.Depth;
    out.resize(size_t(width) * height * depth);
    for (UINT z = 0; z < depth; ++z)
        for (UINT y = 0; y < height; ++y)
            memcpy(&out[(size_t(z) * height + y) * width],
                   static_cast<BYTE *>(locked.pBits) + ptrdiff_t(z) * locked.SlicePitch + int(y) * locked.RowPitch, width * 4);
    volume->UnlockBox();
    return out;
}

static void d3dx_extra_formats()
{
    Rig rig;
    D3DXIMAGE_INFO info = {};

    /* Run-length BMPs at 8 and 4 bits per pixel. */
    for (int depth : {8, 4}) {
        Bytes file = rle_bmp(depth);
        OK(D3DXGetImageInfoFromFileInMemory(file.data(), UINT(file.size()), &info));
        CHECK(info.Width == 4 && info.Height == 2 && info.MipLevels == 1 && info.Format == D3DFMT_P8 && info.ImageFileFormat == D3DXIFF_BMP);
        IDirect3DTexture9 *texture = nullptr;
        OK(D3DXCreateTextureFromFileInMemoryEx(rig.device, file.data(), UINT(file.size()), 4, 2, 1, 0, D3DFMT_A8R8G8B8,
                                               D3DPOOL_MANAGED, D3DX_FILTER_POINT, D3DX_FILTER_NONE, 0, nullptr, nullptr, &texture));
        if (!texture) continue;
        std::vector<DWORD> pixels = texture_level(texture, 0);
        /* top row is indices 0,1,2,3 in the palette; bottom row is 1s (8 bit) or 1,2,1,2 (4 bit). */
        CHECK((pixels[0] & 0xffffff) == 0 && (pixels[1] & 0xffffff) == 0x100000 && (pixels[2] & 0xffffff) == 0x200000 &&
              (pixels[3] & 0xffffff) == 0x300000);
        if (depth == 8) {
            CHECK((pixels[4] & 0xffffff) == 0x100000 && (pixels[5] & 0xffffff) == 0x100000);
        } else {
            CHECK((pixels[4] & 0xffffff) == 0x100000 && (pixels[5] & 0xffffff) == 0x200000 &&
                  (pixels[6] & 0xffffff) == 0x100000 && (pixels[7] & 0xffffff) == 0x200000);
        }
        texture->Release();
    }

    /* PPM, PFM and HDR. */
    Bytes ppm = ppm_binary();
    OK(D3DXGetImageInfoFromFileInMemory(ppm.data(), UINT(ppm.size()), &info));
    CHECK(info.Width == 2 && info.Height == 2 && info.Format == D3DFMT_R8G8B8 && info.ImageFileFormat == D3DXIFF_PPM);
    IDirect3DTexture9 *texture = nullptr;
    OK(D3DXCreateTextureFromFileInMemory(rig.device, ppm.data(), UINT(ppm.size()), &texture));
    if (texture) {
        std::vector<DWORD> pixels = texture_level(texture, 0);
        CHECK(pixels[0] == 0xffff0000 && pixels[1] == 0xff00ff00 && pixels[2] == 0xff0000ff && pixels[3] == 0xffffffff);
        texture->Release();
    }
    Bytes pfm = pfm_file();
    OK(D3DXGetImageInfoFromFileInMemory(pfm.data(), UINT(pfm.size()), &info));
    CHECK(info.Width == 2 && info.Height == 1 && info.Format == D3DFMT_A32B32G32R32F && info.ImageFileFormat == D3DXIFF_PFM);
    IDirect3DSurface9 *surface = nullptr;
    OK(rig.device->CreateOffscreenPlainSurface(2, 1, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &surface, nullptr));
    OK(D3DXLoadSurfaceFromFileInMemory(surface, nullptr, nullptr, pfm.data(), UINT(pfm.size()), nullptr, D3DX_FILTER_POINT, 0, &info));
    UINT width = 0, height = 0;
    std::vector<DWORD> pixels = read_surface(surface, width, height);
    CHECK(width == 2 && height == 1 && close_to(pixels[0], 0xff4080bf, 2, "pfm 0", __LINE__) &&
          close_to(pixels[1], 0xffffffff, 1, "pfm 1", __LINE__));
    surface->Release();
    Bytes hdr = hdr_file();
    OK(D3DXGetImageInfoFromFileInMemory(hdr.data(), UINT(hdr.size()), &info));
    CHECK(info.Width == 2 && info.Height == 1 && info.Format == D3DFMT_A32B32G32R32F && info.ImageFileFormat == D3DXIFF_HDR);
    surface = nullptr;
    OK(rig.device->CreateOffscreenPlainSurface(2, 1, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &surface, nullptr));
    OK(D3DXLoadSurfaceFromFileInMemory(surface, nullptr, nullptr, hdr.data(), UINT(hdr.size()), nullptr, D3DX_FILTER_POINT, 0, nullptr));
    pixels = read_surface(surface, width, height);
    CHECK(width == 2 && close_to(pixels[0], 0xffffffff, 2, "hdr 0", __LINE__) && close_to(pixels[1], 0xff000000, 0, "hdr 1", __LINE__));
    /* A packed line of eight dots: 2, 2 and the length, then runs (above 128) and plain bytes for each of the four parts. */
    static const char packed_head[] = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 1 +X 8\n";
    static const BYTE packed_line[] = {2, 2, 0, 8, 136, 128, 8, 0, 0, 0, 0, 0, 0, 0, 128, 136, 0, 136, 128};
    Bytes packed_hdr(packed_head, packed_head + sizeof packed_head - 1);
    packed_hdr.insert(packed_hdr.end(), packed_line, packed_line + sizeof packed_line);
    IDirect3DSurface9 *eight = nullptr;
    OK(rig.device->CreateOffscreenPlainSurface(8, 1, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &eight, nullptr));
    OK(D3DXLoadSurfaceFromFileInMemory(eight, nullptr, nullptr, packed_hdr.data(), UINT(packed_hdr.size()), nullptr, D3DX_FILTER_POINT, 0, nullptr));
    pixels = read_surface(eight, width, height);
    CHECK(width == 8 && close_to(pixels[0], 0xff800000, 1, "packed hdr 0", __LINE__) && close_to(pixels[7], 0xff808000, 1, "packed hdr 7", __LINE__));
    eight->Release();
    /* The lines of a .pfm file stand from the bottom up. */
    const float two[] = {1, 0, 0, 0, 1, 0};
    static const char pfm_head[] = "PF\n1 2\n-1.0\n";
    Bytes tall(pfm_head, pfm_head + sizeof pfm_head - 1);
    tall.insert(tall.end(), reinterpret_cast<const BYTE *>(two), reinterpret_cast<const BYTE *>(two) + sizeof two);
    OK(rig.device->CreateOffscreenPlainSurface(1, 2, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &eight, nullptr));
    OK(D3DXLoadSurfaceFromFileInMemory(eight, nullptr, nullptr, tall.data(), UINT(tall.size()), nullptr, D3DX_FILTER_POINT, 0, nullptr));
    pixels = read_surface(eight, width, height);
    CHECK(height == 2 && pixels[0] == 0xff00ff00 && pixels[1] == 0xffff0000);
    eight->Release();
    surface->Release();

    /* DX10 two-dimensional DDS with R8G8B8A8 (mapped to A8B8G8R8). */
    Bytes rgba;
    rgba.insert(rgba.end(), {0x10, 0x20, 0x30, 0x40, 0xff, 0, 0, 0xff});
    Bytes dx10 = dds_dx10(2, 1, 0, 28, 3, 0, rgba);
    OK(D3DXGetImageInfoFromFileInMemory(dx10.data(), UINT(dx10.size()), &info));
    CHECK(info.Width == 2 && info.Height == 1 && info.Format == D3DFMT_A8B8G8R8 && info.ResourceType == D3DRTYPE_TEXTURE);
    texture = nullptr;
    OK(D3DXCreateTextureFromFileInMemory(rig.device, dx10.data(), UINT(dx10.size()), &texture));
    if (texture) {
        pixels = texture_level(texture, 0);
        CHECK(pixels[0] == 0x40302010 && pixels[1] == 0xff0000ff);
        texture->Release();
    }

    /* Short RLE files must fail cleanly. */
    Bytes whole = rle_bmp(8);
    for (size_t cut = 1; cut < 20; cut += 3) {
        IDirect3DTexture9 *bad = nullptr;
        HRESULT hr = D3DXCreateTextureFromFileInMemory(rig.device, whole.data(), UINT(whole.size() - cut), &bad);
        if (SUCCEEDED(hr) && bad) bad->Release();
    }
}

static void d3dx_cube_volume()
{
    Rig rig;
    /* Cube DDS by file: one colour per face. */
    const DWORD face_colors[6] = {0xff0000ff, 0xff00ff00, 0xffff0000, 0xffffffff, 0xff404040, 0xff80c0ff};
    Bytes data;
    for (int face = 0; face < 6; ++face)
        for (int i = 0; i < 4; ++i) put(data, face_colors[face], 4);
    Bytes legacy = dds_header(2, 2, 0, 1, 0x21007, 0x200 | 0xfc00, D3DFMT_A8R8G8B8);
    legacy.insert(legacy.end(), data.begin(), data.end());
    D3DXIMAGE_INFO info = {};
    OK(D3DXGetImageInfoFromFileInMemory(legacy.data(), UINT(legacy.size()), &info));
    CHECK(info.Width == 2 && info.Height == 2 && info.Depth == 1 && info.ResourceType == D3DRTYPE_CUBETEXTURE && info.Format == D3DFMT_A8R8G8B8);
    IDirect3DCubeTexture9 *cube = nullptr;
    OK(D3DXCreateCubeTextureFromFileInMemory(rig.device, legacy.data(), UINT(legacy.size()), &cube));
    if (cube) {
        CHECK(cube->GetLevelCount() == 2);
        for (int face = 0; face < 6; ++face) {
            IDirect3DSurface9 *surface = nullptr;
            OK(cube->GetCubeMapSurface(static_cast<D3DCUBEMAP_FACES>(face), 0, &surface));
            UINT w = 0, h = 0;
            std::vector<DWORD> pixels = read_surface(surface, w, h);
            CHECK(w == 2 && h == 2 && pixels[0] == face_colors[face] && pixels[3] == face_colors[face]);
            if (surface) surface->Release();
        }
        cube->Release();
    }
    /* DX10 cube header. */
    Bytes bytes;
    for (int face = 0; face < 6; ++face)
        for (int i = 0; i < 4; ++i) bytes.insert(bytes.end(), {BYTE(face + 1), 0x20, 0x30, 0xff}); /* BGRA */
    Bytes dx10 = dds_dx10(2, 2, 0, 87, 3, 4, bytes);
    OK(D3DXGetImageInfoFromFileInMemory(dx10.data(), UINT(dx10.size()), &info));
    CHECK(info.ResourceType == D3DRTYPE_CUBETEXTURE && info.Format == D3DFMT_A8R8G8B8);
    cube = nullptr;
    OK(D3DXCreateCubeTextureFromFileInMemory(rig.device, dx10.data(), UINT(dx10.size()), &cube));
    if (cube) {
        IDirect3DSurface9 *surface = nullptr;
        OK(cube->GetCubeMapSurface(D3DCUBEMAP_FACE_POSITIVE_Z, 0, &surface));
        UINT w = 0, h = 0;
        std::vector<DWORD> pixels = read_surface(surface, w, h);
        CHECK(w == 2 && pixels[0] == 0xff302005);
        if (surface) surface->Release();
        cube->Release();
    }

    /* Volume DDS by file, with a filtered mip level. */
    Bytes vol_data;
    for (int z = 0; z < 2; ++z)
        for (int i = 0; i < 4; ++i) put(vol_data, z == 0 ? 0xff0000ff : 0xffff0000, 4);
    Bytes volume_file = dds_header(2, 2, 2, 1, 0x21007, 0x200000, D3DFMT_A8R8G8B8);
    volume_file.insert(volume_file.end(), vol_data.begin(), vol_data.end());
    OK(D3DXGetImageInfoFromFileInMemory(volume_file.data(), UINT(volume_file.size()), &info));
    CHECK(info.Width == 2 && info.Height == 2 && info.Depth == 2 && info.MipLevels == 1 &&
          info.ResourceType == D3DRTYPE_VOLUMETEXTURE && info.Format == D3DFMT_A8R8G8B8);
    IDirect3DVolumeTexture9 *volume = nullptr;
    OK(D3DXCreateVolumeTextureFromFileInMemory(rig.device, volume_file.data(), UINT(volume_file.size()), &volume));
    if (volume) {
        CHECK(volume->GetLevelCount() == 2);
        IDirect3DVolume9 *level1 = nullptr;
        OK(volume->GetVolumeLevel(0, &level1));
        UINT w = 0, h = 0, d = 0;
        std::vector<DWORD> pixels = volume_pixels(level1, w, h, d);
        CHECK(w == 2 && h == 2 && d == 2 && pixels[0] == 0xff0000ff && pixels[4] == 0xffff0000);
        if (level1) level1->Release();
        IDirect3DVolume9 *small = nullptr;
        OK(volume->GetVolumeLevel(1, &small));
        pixels = volume_pixels(small, w, h, d);
        CHECK(w == 1 && h == 1 && d == 1 && close_to(pixels[0], 0xff800080, 2, "volume mip", __LINE__));
        if (small) small->Release();
        volume->Release();
    }
    /* DX10 volume header. */
    Bytes dxvol = dds_dx10(2, 2, 2, 87, 4, 0, vol_data);
    OK(D3DXGetImageInfoFromFileInMemory(dxvol.data(), UINT(dxvol.size()), &info));
    CHECK(info.ResourceType == D3DRTYPE_VOLUMETEXTURE && info.Depth == 2 && info.Format == D3DFMT_A8R8G8B8);

    /* Volume loads from memory, a file and another volume. */
    OK(rig.device->CreateVolumeTexture(2, 2, 2, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &volume, nullptr));
    if (volume) {
        IDirect3DVolume9 *level0 = nullptr;
        OK(volume->GetVolumeLevel(0, &level0));
        DWORD source[16];
        for (int i = 0; i < 8; ++i) source[i] = 0xff000000 | DWORD(i) << 16 | DWORD(i) << 8 | DWORD(i);
        for (int i = 8; i < 16; ++i) source[i] = 0x00000000;
        D3DBOX box = {0, 0, 2, 2, 0, 2};
        OK(D3DXLoadVolumeFromMemory(level0, nullptr, nullptr, source, D3DFMT_A8R8G8B8, 8, 16, nullptr, &box,
                                    D3DX_FILTER_POINT, 0));
        UINT w = 0, h = 0, d = 0;
        std::vector<DWORD> pixels = volume_pixels(level0, w, h, d);
        CHECK(w == 2 && h == 2 && d == 2 && pixels[0] == 0xff000000 && pixels[4] == 0xff040404);
        /* A one-cube box in the middle of a level gets the source pixel. */
        D3DBOX target_box = {1, 1, 2, 2, 1, 2};
        OK(D3DXLoadVolumeFromMemory(level0, nullptr, &target_box, source, D3DFMT_A8R8G8B8, 8, 16, nullptr, &box,
                                    D3DX_FILTER_POINT, 0));
        pixels = volume_pixels(level0, w, h, d);
        CHECK(pixels[7] == 0xff070707 && pixels[6] == 0xff060606 && pixels[0] == 0xff000000);
        if (level0) level0->Release();
        volume->Release();
    }
    /* A fresh volume: LoadVolumeFromFileInMemory and FromVolume box filter. */
    OK(rig.device->CreateVolumeTexture(2, 2, 2, 2, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &volume, nullptr));
    if (volume) {
        IDirect3DVolume9 *level0 = nullptr, *level1 = nullptr;
        OK(volume->GetVolumeLevel(0, &level0));
        OK(D3DXLoadVolumeFromFileInMemory(level0, nullptr, nullptr, volume_file.data(), UINT(volume_file.size()),
                                          nullptr, D3DX_FILTER_POINT, 0, nullptr));
        UINT w = 0, h = 0, d = 0;
        std::vector<DWORD> pixels = volume_pixels(level0, w, h, d);
        CHECK(pixels[0] == 0xff0000ff && pixels[4] == 0xffff0000);
        OK(volume->GetVolumeLevel(1, &level1));
        OK(D3DXLoadVolumeFromVolume(level1, nullptr, nullptr, level0, nullptr, nullptr, D3DX_FILTER_BOX, 0));
        pixels = volume_pixels(level1, w, h, d);
        CHECK(w == 1 && h == 1 && d == 1 && close_to(pixels[0], 0xff800080, 2, "volume from volume", __LINE__));
        if (level1) level1->Release();
        if (level0) level0->Release();
        OK(D3DXFilterTexture(volume, nullptr, D3DX_DEFAULT, D3DX_FILTER_BOX));
        volume->Release();
    }
}

static void d3dx_palette_save_normal()
{
    Rig rig(64, 64);
    static const DWORD columns[16] = {0xffff0000, 0xff00ff00, 0xff0000ff, 0xffffffff, 0xffff0000, 0xff00ff00, 0xff0000ff,
                                      0xffffffff, 0xffff0000, 0xff00ff00, 0xff0000ff, 0xffffffff, 0xffff0000, 0xff00ff00,
                                      0xff0000ff, 0xffffffff};
    PALETTEENTRY palette[256] = {};
    palette[0] = {0, 0, 0, 255};
    palette[1] = {0, 0, 255, 255};
    palette[2] = {0, 255, 0, 255};
    palette[3] = {255, 0, 0, 255};
    palette[4] = {255, 255, 255, 255};
    for (int i = 5; i < 256; ++i) palette[i] = {BYTE(i), BYTE(i), BYTE(i), 255};

    /* ARGB memory into a paletted P8 surface. */
    IDirect3DSurface9 *p8 = nullptr, *argb = nullptr;
    OK(rig.device->CreateOffscreenPlainSurface(4, 4, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &argb, nullptr));
    RECT whole = {0, 0, 4, 4};
    UINT w = 0, h = 0;
    HRESULT p8_created = rig.device->CreateOffscreenPlainSurface(4, 4, D3DFMT_P8, D3DPOOL_SYSTEMMEM, &p8, nullptr);
    if (SUCCEEDED(p8_created) && p8) {
        OK(D3DXLoadSurfaceFromMemory(p8, palette, nullptr, columns, D3DFMT_A8R8G8B8, 16, nullptr, &whole, D3DX_FILTER_NONE, 0));
        CHECK(D3DXLoadSurfaceFromMemory(p8, nullptr, nullptr, columns, D3DFMT_A8R8G8B8, 16, nullptr, &whole, D3DX_FILTER_NONE, 0) == D3DERR_INVALIDCALL);
        D3DSURFACE_DESC desc = {};
        D3DLOCKED_RECT locked = {};
        OK(p8->GetDesc(&desc));
        CHECK(desc.Format == D3DFMT_P8 && desc.Width == 4);
        OK(p8->LockRect(&locked, nullptr, D3DLOCK_READONLY));
        const BYTE *indices = static_cast<const BYTE *>(locked.pBits);
        CHECK(indices[0] == 3 && indices[1] == 2 && indices[2] == 1 && indices[3] == 4);
        CHECK(indices[4 * int(locked.Pitch) + 0] == 3);
        p8->UnlockRect();
        /* P8 surface back to ARGB through surface-to-surface and memory. */
        OK(D3DXLoadSurfaceFromSurface(argb, nullptr, nullptr, p8, palette, nullptr, D3DX_FILTER_NONE, 0));
        std::vector<DWORD> pixels = read_surface(argb, w, h);
        CHECK(pixels[0] == 0xffff0000 && pixels[1] == 0xff00ff00 && pixels[2] == 0xff0000ff && pixels[3] == 0xffffffff);
        OK(D3DXLoadSurfaceFromMemory(argb, nullptr, nullptr, indices, D3DFMT_P8, int(locked.Pitch), palette, &whole,
                                     D3DX_FILTER_NONE, 0));
        pixels = read_surface(argb, w, h);
        CHECK(pixels[1] == 0xff00ff00);
        p8->Release();
    } else {
        printf("P8 surfaces are not supported by this device; checking source palette conversion only\n");
    }
    /* The palette encoder and decoder themselves, for devices without paletted surfaces. */
    d3dx::Picture pal_picture(2, 1);
    pal_picture.pixels[0] = {1, 0, 0, 1};
    pal_picture.pixels[1] = {0.3f, 0.3f, 0.3f, 1};
    BYTE packed[2] = {};
    d3dx::encode_palette(pal_picture, palette, packed, 2);
    CHECK(packed[0] == 3 && packed[1] == 77);
    d3dx::Memory pal_memory = {D3DFMT_P8, 2, 1, 2, packed, palette};
    d3dx::Picture pal_back = d3dx::decode(pal_memory);
    CHECK(pal_back.pixels[0].r > 0.99f && pal_back.pixels[1].r > 0.29f && pal_back.pixels[1].r < 0.31f);
    /* P8 memory into ARGB through the source palette. */
    static const BYTE p8_memory[16] = {3, 2, 1, 4, 3, 2, 1, 4, 3, 2, 1, 4, 3, 2, 1, 4};
    OK(D3DXLoadSurfaceFromMemory(argb, nullptr, nullptr, p8_memory, D3DFMT_P8, 4, palette, &whole, D3DX_FILTER_NONE, 0));
    std::vector<DWORD> pixels = read_surface(argb, w, h);
    CHECK(pixels[0] == 0xffff0000 && pixels[1] == 0xff00ff00 && pixels[2] == 0xff0000ff && pixels[3] == 0xffffffff);

    /* Saving a surface as BMP, PNG and DDS, with alpha and a rectangle. */
    DWORD source[16];
    for (int i = 0; i < 16; ++i) source[i] = columns[i];
    source[0] = 0x40ff0000;
    OK(D3DXLoadSurfaceFromMemory(argb, nullptr, nullptr, source, D3DFMT_A8R8G8B8, 16, nullptr, &whole, D3DX_FILTER_NONE, 0));
    for (D3DXIMAGE_FILEFORMAT format : {D3DXIFF_BMP, D3DXIFF_PNG, D3DXIFF_DDS}) {
        ID3DXBuffer *buffer = nullptr;
        OK(D3DXSaveSurfaceToFileInMemory(&buffer, format, argb, nullptr, nullptr));
        CHECK(buffer != nullptr);
        if (!buffer) continue;
        D3DXIMAGE_INFO info = {};
        OK(D3DXGetImageInfoFromFileInMemory(buffer->GetBufferPointer(), buffer->GetBufferSize(), &info));
        CHECK(info.Width == 4 && info.Height == 4 && info.ImageFileFormat == format);
        IDirect3DSurface9 *back = nullptr;
        OK(rig.device->CreateOffscreenPlainSurface(4, 4, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &back, nullptr));
        OK(D3DXLoadSurfaceFromFileInMemory(back, nullptr, nullptr, buffer->GetBufferPointer(), buffer->GetBufferSize(),
                                           nullptr, D3DX_FILTER_POINT, 0, nullptr));
        std::vector<DWORD> check = read_surface(back, w, h);
        CHECK(check[0] == 0x40ff0000 && check[1] == 0xff00ff00 && check[15] == 0xffffffff);
        back->Release();
        buffer->Release();
    }
    /* A rectangle and a texture save. */
    ID3DXBuffer *buffer = nullptr;
    RECT middle = {1, 0, 3, 2};
    OK(D3DXSaveSurfaceToFileInMemory(&buffer, D3DXIFF_PNG, argb, nullptr, &middle));
    if (buffer) {
        D3DXIMAGE_INFO info = {};
        OK(D3DXGetImageInfoFromFileInMemory(buffer->GetBufferPointer(), buffer->GetBufferSize(), &info));
        CHECK(info.Width == 2 && info.Height == 2);
        buffer->Release();
    }
    IDirect3DTexture9 *texture = rig.texture(4, 4, D3DFMT_A8R8G8B8, source, 16);
    OK(D3DXSaveTextureToFileInMemory(&buffer, D3DXIFF_DDS, texture, nullptr));
    if (buffer) {
        D3DXIMAGE_INFO info = {};
        OK(D3DXGetImageInfoFromFileInMemory(buffer->GetBufferPointer(), buffer->GetBufferSize(), &info));
        CHECK(info.Width == 4 && info.Height == 4 && info.Format == D3DFMT_A8R8G8B8);
        buffer->Release();
    }
    buffer = nullptr;
    CHECK(D3DXSaveTextureToFileInMemory(&buffer, D3DXIFF_TGA, texture, nullptr) == D3DERR_INVALIDCALL && buffer == nullptr);
    texture->Release();

    /* Saving to a file by name (ANSI and wide). */
    static const char file_name[] = "d3dx_save_test.bmp";
    static const WCHAR wide_name[] = {'d', '3', 'd', 'x', '_', 's', 'a', 'v', 'e', '_', 't', 'e', 's', 't', '.', 'b', 'm', 'p', 0};
    OK(D3DXSaveSurfaceToFileA(file_name, D3DXIFF_BMP, argb, nullptr, nullptr));
    size_t file_size = 0;
    void *file_bytes = SDL_LoadFile(file_name, &file_size);
    CHECK(file_bytes != nullptr && file_size > 122);
    if (file_bytes) {
        D3DXIMAGE_INFO info = {};
        OK(D3DXGetImageInfoFromFileInMemory(file_bytes, UINT(file_size), &info));
        CHECK(info.Width == 4 && info.Height == 4 && info.ImageFileFormat == D3DXIFF_BMP);
    }
    SDL_free(file_bytes);
    remove(file_name);
    OK(D3DXSaveSurfaceToFileW(wide_name, D3DXIFF_PNG, argb, nullptr, nullptr));
    file_bytes = SDL_LoadFile(file_name, &file_size);
    CHECK(file_bytes != nullptr && file_size > 8);
    if (file_bytes) {
        D3DXIMAGE_INFO info = {};
        OK(D3DXGetImageInfoFromFileInMemory(file_bytes, UINT(file_size), &info));
        CHECK(info.Width == 4 && info.Height == 4 && info.ImageFileFormat == D3DXIFF_PNG);
    }
    SDL_free(file_bytes);
    remove(file_name);
    argb->Release();

    /* Normal maps from a height field. */
    IDirect3DTexture9 *height = nullptr, *normal = nullptr;
    OK(rig.device->CreateTexture(4, 4, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &height, nullptr));
    OK(rig.device->CreateTexture(4, 4, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &normal, nullptr));
    IDirect3DSurface9 *hs = nullptr, *ns = nullptr;
    OK(height->GetSurfaceLevel(0, &hs));
    OK(normal->GetSurfaceLevel(0, &ns));
    DWORD flat[16];
    for (int i = 0; i < 16; ++i) flat[i] = 0xff808080;
    OK(D3DXLoadSurfaceFromMemory(hs, nullptr, nullptr, flat, D3DFMT_A8R8G8B8, 16, nullptr, &whole, D3DX_FILTER_NONE, 0));
    OK(D3DXComputeNormalMap(normal, height, nullptr, 0, D3DX_CHANNEL_RED, 1.0f));
    D3DLOCKED_RECT locked_rect = {};
    OK(normal->LockRect(0, &locked_rect, nullptr, D3DLOCK_READONLY));
    const DWORD *np = static_cast<const DWORD *>(locked_rect.pBits);
    CHECK(close_to(np[0], 0xff8080ff, 1, "flat normal", __LINE__));
    normal->UnlockRect(0);
    DWORD ramp[16];
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 4; ++x) {
            BYTE v = BYTE(x * 85);
            ramp[y * 4 + x] = 0xff000000 | DWORD(v) << 16 | DWORD(v) << 8 | v;
        }
    OK(D3DXLoadSurfaceFromMemory(hs, nullptr, nullptr, ramp, D3DFMT_A8R8G8B8, 16, nullptr, &whole, D3DX_FILTER_NONE, 0));
    OK(D3DXComputeNormalMap(normal, height, nullptr, 0, D3DX_CHANNEL_RED, 1.0f));
    OK(normal->LockRect(0, &locked_rect, nullptr, D3DLOCK_READONLY));
    np = static_cast<const DWORD *>(locked_rect.pBits);
    CHECK((np[1] >> 16 & 255) < 128 && (np[1] >> 8 & 255) == 128 && (np[1] & 255) > 128);
    normal->UnlockRect(0);
    OK(D3DXComputeNormalMap(normal, height, nullptr, D3DX_NORMALMAP_INVERTSIGN, D3DX_CHANNEL_RED, 1.0f));
    OK(normal->LockRect(0, &locked_rect, nullptr, D3DLOCK_READONLY));
    np = static_cast<const DWORD *>(locked_rect.pBits);
    CHECK((np[1] >> 16 & 255) > 128);
    normal->UnlockRect(0);
    OK(D3DXComputeNormalMap(normal, height, nullptr, D3DX_NORMALMAP_COMPUTE_OCCLUSION, D3DX_CHANNEL_RED, 1.0f));
    OK(normal->LockRect(0, &locked_rect, nullptr, D3DLOCK_READONLY));
    np = static_cast<const DWORD *>(locked_rect.pBits);
    CHECK((np[0] >> 24) < (np[2] >> 24) && np[3] >> 24 == 255); /* the lowest dots see less of the sky, the highest all of it */
    normal->UnlockRect(0);
    if (hs) hs->Release();
    if (ns) ns->Release();
    height->Release();
    normal->Release();
}

const Case image_more_cases[] = {{"d3dx_math_kit", d3dx_math_kit}, {"d3dx_extra_formats", d3dx_extra_formats},
                                 {"d3dx_cube_volume", d3dx_cube_volume},
                                 {"d3dx_palette_save_normal", d3dx_palette_save_normal}, {nullptr, nullptr}};
