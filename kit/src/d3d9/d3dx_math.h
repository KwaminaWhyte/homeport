/* D3DX 9 math types and functions, the subset games commonly import. Layouts are the 32-bit Windows ones:
 * every structure holds plain floats, so they are the same on the host. Written for the kit from Microsoft's
 * public D3DX math reference. */
#ifndef KIT_D3DX_MATH_H
#define KIT_D3DX_MATH_H

#include "../../include_d3d9/d3dx9.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct D3DXVECTOR2 { FLOAT x, y; } D3DXVECTOR2;
typedef struct D3DXVECTOR3 { FLOAT x, y, z; } D3DXVECTOR3;
typedef struct D3DXVECTOR4 { FLOAT x, y, z, w; } D3DXVECTOR4;
typedef struct D3DXMATRIX { FLOAT m[4][4]; } D3DXMATRIX;
typedef struct D3DXQUATERNION { FLOAT x, y, z, w; } D3DXQUATERNION;
typedef struct D3DXPLANE { FLOAT a, b, c, d; } D3DXPLANE;
typedef struct D3DXCOLOR { FLOAT r, g, b, a; } D3DXCOLOR;

/* Matrices. */
D3DXMATRIX *WINAPI D3DXMatrixIdentity(D3DXMATRIX *out);
BOOL WINAPI D3DXMatrixIsIdentity(const D3DXMATRIX *m);
D3DXMATRIX *WINAPI D3DXMatrixTranslation(D3DXMATRIX *out, FLOAT x, FLOAT y, FLOAT z);
D3DXMATRIX *WINAPI D3DXMatrixScaling(D3DXMATRIX *out, FLOAT x, FLOAT y, FLOAT z);
D3DXMATRIX *WINAPI D3DXMatrixRotationX(D3DXMATRIX *out, FLOAT angle);
D3DXMATRIX *WINAPI D3DXMatrixRotationY(D3DXMATRIX *out, FLOAT angle);
D3DXMATRIX *WINAPI D3DXMatrixRotationZ(D3DXMATRIX *out, FLOAT angle);
D3DXMATRIX *WINAPI D3DXMatrixRotationAxis(D3DXMATRIX *out, const D3DXVECTOR3 *axis, FLOAT angle);
D3DXMATRIX *WINAPI D3DXMatrixRotationQuaternion(D3DXMATRIX *out, const D3DXQUATERNION *q);
D3DXMATRIX *WINAPI D3DXMatrixRotationYawPitchRoll(D3DXMATRIX *out, FLOAT yaw, FLOAT pitch, FLOAT roll);
D3DXMATRIX *WINAPI D3DXMatrixLookAtLH(D3DXMATRIX *out, const D3DXVECTOR3 *eye, const D3DXVECTOR3 *at, const D3DXVECTOR3 *up);
D3DXMATRIX *WINAPI D3DXMatrixLookAtRH(D3DXMATRIX *out, const D3DXVECTOR3 *eye, const D3DXVECTOR3 *at, const D3DXVECTOR3 *up);
D3DXMATRIX *WINAPI D3DXMatrixPerspectiveLH(D3DXMATRIX *out, FLOAT width, FLOAT height, FLOAT zn, FLOAT zf);
D3DXMATRIX *WINAPI D3DXMatrixPerspectiveRH(D3DXMATRIX *out, FLOAT width, FLOAT height, FLOAT zn, FLOAT zf);
D3DXMATRIX *WINAPI D3DXMatrixPerspectiveFovLH(D3DXMATRIX *out, FLOAT fovy, FLOAT aspect, FLOAT zn, FLOAT zf);
D3DXMATRIX *WINAPI D3DXMatrixPerspectiveFovRH(D3DXMATRIX *out, FLOAT fovy, FLOAT aspect, FLOAT zn, FLOAT zf);
D3DXMATRIX *WINAPI D3DXMatrixPerspectiveOffCenterLH(D3DXMATRIX *out, FLOAT l, FLOAT r, FLOAT b, FLOAT t, FLOAT zn, FLOAT zf);
D3DXMATRIX *WINAPI D3DXMatrixPerspectiveOffCenterRH(D3DXMATRIX *out, FLOAT l, FLOAT r, FLOAT b, FLOAT t, FLOAT zn, FLOAT zf);
D3DXMATRIX *WINAPI D3DXMatrixOrthoLH(D3DXMATRIX *out, FLOAT width, FLOAT height, FLOAT zn, FLOAT zf);
D3DXMATRIX *WINAPI D3DXMatrixOrthoRH(D3DXMATRIX *out, FLOAT width, FLOAT height, FLOAT zn, FLOAT zf);
D3DXMATRIX *WINAPI D3DXMatrixOrthoOffCenterLH(D3DXMATRIX *out, FLOAT l, FLOAT r, FLOAT b, FLOAT t, FLOAT zn, FLOAT zf);
D3DXMATRIX *WINAPI D3DXMatrixOrthoOffCenterRH(D3DXMATRIX *out, FLOAT l, FLOAT r, FLOAT b, FLOAT t, FLOAT zn, FLOAT zf);
D3DXMATRIX *WINAPI D3DXMatrixMultiply(D3DXMATRIX *out, const D3DXMATRIX *a, const D3DXMATRIX *b);
D3DXMATRIX *WINAPI D3DXMatrixMultiplyTranspose(D3DXMATRIX *out, const D3DXMATRIX *a, const D3DXMATRIX *b);
D3DXMATRIX *WINAPI D3DXMatrixTranspose(D3DXMATRIX *out, const D3DXMATRIX *m);
D3DXMATRIX *WINAPI D3DXMatrixInverse(D3DXMATRIX *out, FLOAT *determinant, const D3DXMATRIX *m);
FLOAT WINAPI D3DXMatrixDeterminant(const D3DXMATRIX *m);
D3DXMATRIX *WINAPI D3DXMatrixAffineTransformation(D3DXMATRIX *out, FLOAT scaling, const D3DXVECTOR3 *rotation_center,
                                                   const D3DXQUATERNION *rotation, const D3DXVECTOR3 *translation);
D3DXMATRIX *WINAPI D3DXMatrixAffineTransformation2D(D3DXMATRIX *out, FLOAT scaling, const D3DXVECTOR2 *rotation_center,
                                                     FLOAT rotation, const D3DXVECTOR2 *translation);
D3DXMATRIX *WINAPI D3DXMatrixTransformation(D3DXMATRIX *out, const D3DXVECTOR3 *scaling_center,
                                             const D3DXQUATERNION *scaling_rotation, const D3DXVECTOR3 *scaling,
                                             const D3DXVECTOR3 *rotation_center, const D3DXQUATERNION *rotation,
                                             const D3DXVECTOR3 *translation);
D3DXMATRIX *WINAPI D3DXMatrixTransformation2D(D3DXMATRIX *out, const D3DXVECTOR2 *scaling_center, FLOAT scaling_rotation,
                                               const D3DXVECTOR2 *scaling, const D3DXVECTOR2 *rotation_center, FLOAT rotation,
                                               const D3DXVECTOR2 *translation);
HRESULT WINAPI D3DXMatrixDecompose(D3DXVECTOR3 *scale, D3DXQUATERNION *rotation, D3DXVECTOR3 *translation,
                                   const D3DXMATRIX *m);
D3DXMATRIX *WINAPI D3DXMatrixReflect(D3DXMATRIX *out, const D3DXPLANE *plane);
D3DXMATRIX *WINAPI D3DXMatrixShadow(D3DXMATRIX *out, const D3DXVECTOR4 *light, const D3DXPLANE *plane);

/* Vectors. */
D3DXVECTOR2 *WINAPI D3DXVec2Add(D3DXVECTOR2 *out, const D3DXVECTOR2 *a, const D3DXVECTOR2 *b);
D3DXVECTOR2 *WINAPI D3DXVec2Subtract(D3DXVECTOR2 *out, const D3DXVECTOR2 *a, const D3DXVECTOR2 *b);
D3DXVECTOR2 *WINAPI D3DXVec2Scale(D3DXVECTOR2 *out, const D3DXVECTOR2 *v, FLOAT s);
D3DXVECTOR2 *WINAPI D3DXVec2Lerp(D3DXVECTOR2 *out, const D3DXVECTOR2 *a, const D3DXVECTOR2 *b, FLOAT s);
D3DXVECTOR2 *WINAPI D3DXVec2Minimize(D3DXVECTOR2 *out, const D3DXVECTOR2 *a, const D3DXVECTOR2 *b);
D3DXVECTOR2 *WINAPI D3DXVec2Maximize(D3DXVECTOR2 *out, const D3DXVECTOR2 *a, const D3DXVECTOR2 *b);
D3DXVECTOR2 *WINAPI D3DXVec2Normalize(D3DXVECTOR2 *out, const D3DXVECTOR2 *v);
D3DXVECTOR2 *WINAPI D3DXVec2CatmullRom(D3DXVECTOR2 *out, const D3DXVECTOR2 *v0, const D3DXVECTOR2 *v1,
                                       const D3DXVECTOR2 *v2, const D3DXVECTOR2 *v3, FLOAT s);
D3DXVECTOR2 *WINAPI D3DXVec2Hermite(D3DXVECTOR2 *out, const D3DXVECTOR2 *v1, const D3DXVECTOR2 *t1,
                                    const D3DXVECTOR2 *v2, const D3DXVECTOR2 *t2, FLOAT s);
D3DXVECTOR2 *WINAPI D3DXVec2BaryCentric(D3DXVECTOR2 *out, const D3DXVECTOR2 *v1, const D3DXVECTOR2 *v2,
                                        const D3DXVECTOR2 *v3, FLOAT f, FLOAT g);
FLOAT WINAPI D3DXVec2Dot(const D3DXVECTOR2 *a, const D3DXVECTOR2 *b);
FLOAT WINAPI D3DXVec2Length(const D3DXVECTOR2 *v);
FLOAT WINAPI D3DXVec2LengthSq(const D3DXVECTOR2 *v);
D3DXVECTOR4 *WINAPI D3DXVec2Transform(D3DXVECTOR4 *out, const D3DXVECTOR2 *v, const D3DXMATRIX *m);
D3DXVECTOR2 *WINAPI D3DXVec2TransformCoord(D3DXVECTOR2 *out, const D3DXVECTOR2 *v, const D3DXMATRIX *m);
D3DXVECTOR2 *WINAPI D3DXVec2TransformNormal(D3DXVECTOR2 *out, const D3DXVECTOR2 *v, const D3DXMATRIX *m);
D3DXVECTOR4 *WINAPI D3DXVec2TransformArray(D3DXVECTOR4 *out, UINT out_stride, const D3DXVECTOR2 *v, UINT in_stride,
                                           const D3DXMATRIX *m, UINT count);
D3DXVECTOR2 *WINAPI D3DXVec2TransformCoordArray(D3DXVECTOR2 *out, UINT out_stride, const D3DXVECTOR2 *v, UINT in_stride,
                                                const D3DXMATRIX *m, UINT count);
D3DXVECTOR2 *WINAPI D3DXVec2TransformNormalArray(D3DXVECTOR2 *out, UINT out_stride, const D3DXVECTOR2 *v, UINT in_stride,
                                                 const D3DXMATRIX *m, UINT count);

D3DXVECTOR3 *WINAPI D3DXVec3Add(D3DXVECTOR3 *out, const D3DXVECTOR3 *a, const D3DXVECTOR3 *b);
D3DXVECTOR3 *WINAPI D3DXVec3Subtract(D3DXVECTOR3 *out, const D3DXVECTOR3 *a, const D3DXVECTOR3 *b);
D3DXVECTOR3 *WINAPI D3DXVec3Scale(D3DXVECTOR3 *out, const D3DXVECTOR3 *v, FLOAT s);
D3DXVECTOR3 *WINAPI D3DXVec3Lerp(D3DXVECTOR3 *out, const D3DXVECTOR3 *a, const D3DXVECTOR3 *b, FLOAT s);
D3DXVECTOR3 *WINAPI D3DXVec3Minimize(D3DXVECTOR3 *out, const D3DXVECTOR3 *a, const D3DXVECTOR3 *b);
D3DXVECTOR3 *WINAPI D3DXVec3Maximize(D3DXVECTOR3 *out, const D3DXVECTOR3 *a, const D3DXVECTOR3 *b);
D3DXVECTOR3 *WINAPI D3DXVec3Normalize(D3DXVECTOR3 *out, const D3DXVECTOR3 *v);
D3DXVECTOR3 *WINAPI D3DXVec3Cross(D3DXVECTOR3 *out, const D3DXVECTOR3 *a, const D3DXVECTOR3 *b);
D3DXVECTOR3 *WINAPI D3DXVec3CatmullRom(D3DXVECTOR3 *out, const D3DXVECTOR3 *v0, const D3DXVECTOR3 *v1,
                                       const D3DXVECTOR3 *v2, const D3DXVECTOR3 *v3, FLOAT s);
D3DXVECTOR3 *WINAPI D3DXVec3Hermite(D3DXVECTOR3 *out, const D3DXVECTOR3 *v1, const D3DXVECTOR3 *t1,
                                    const D3DXVECTOR3 *v2, const D3DXVECTOR3 *t2, FLOAT s);
D3DXVECTOR3 *WINAPI D3DXVec3BaryCentric(D3DXVECTOR3 *out, const D3DXVECTOR3 *v1, const D3DXVECTOR3 *v2,
                                        const D3DXVECTOR3 *v3, FLOAT f, FLOAT g);
FLOAT WINAPI D3DXVec3Dot(const D3DXVECTOR3 *a, const D3DXVECTOR3 *b);
FLOAT WINAPI D3DXVec3Length(const D3DXVECTOR3 *v);
FLOAT WINAPI D3DXVec3LengthSq(const D3DXVECTOR3 *v);
D3DXVECTOR4 *WINAPI D3DXVec3Transform(D3DXVECTOR4 *out, const D3DXVECTOR3 *v, const D3DXMATRIX *m);
D3DXVECTOR3 *WINAPI D3DXVec3TransformCoord(D3DXVECTOR3 *out, const D3DXVECTOR3 *v, const D3DXMATRIX *m);
D3DXVECTOR3 *WINAPI D3DXVec3TransformNormal(D3DXVECTOR3 *out, const D3DXVECTOR3 *v, const D3DXMATRIX *m);
D3DXVECTOR4 *WINAPI D3DXVec3TransformArray(D3DXVECTOR4 *out, UINT out_stride, const D3DXVECTOR3 *v, UINT in_stride,
                                           const D3DXMATRIX *m, UINT count);
D3DXVECTOR3 *WINAPI D3DXVec3TransformCoordArray(D3DXVECTOR3 *out, UINT out_stride, const D3DXVECTOR3 *v, UINT in_stride,
                                                const D3DXMATRIX *m, UINT count);
D3DXVECTOR3 *WINAPI D3DXVec3TransformNormalArray(D3DXVECTOR3 *out, UINT out_stride, const D3DXVECTOR3 *v, UINT in_stride,
                                                 const D3DXMATRIX *m, UINT count);
D3DXVECTOR3 *WINAPI D3DXVec3Project(D3DXVECTOR3 *out, const D3DXVECTOR3 *v, const D3DVIEWPORT9 *viewport,
                                    const D3DXMATRIX *projection, const D3DXMATRIX *view, const D3DXMATRIX *world);
D3DXVECTOR3 *WINAPI D3DXVec3Unproject(D3DXVECTOR3 *out, const D3DXVECTOR3 *v, const D3DVIEWPORT9 *viewport,
                                      const D3DXMATRIX *projection, const D3DXMATRIX *view, const D3DXMATRIX *world);

D3DXVECTOR4 *WINAPI D3DXVec4Add(D3DXVECTOR4 *out, const D3DXVECTOR4 *a, const D3DXVECTOR4 *b);
D3DXVECTOR4 *WINAPI D3DXVec4Subtract(D3DXVECTOR4 *out, const D3DXVECTOR4 *a, const D3DXVECTOR4 *b);
D3DXVECTOR4 *WINAPI D3DXVec4Scale(D3DXVECTOR4 *out, const D3DXVECTOR4 *v, FLOAT s);
D3DXVECTOR4 *WINAPI D3DXVec4Lerp(D3DXVECTOR4 *out, const D3DXVECTOR4 *a, const D3DXVECTOR4 *b, FLOAT s);
D3DXVECTOR4 *WINAPI D3DXVec4Minimize(D3DXVECTOR4 *out, const D3DXVECTOR4 *a, const D3DXVECTOR4 *b);
D3DXVECTOR4 *WINAPI D3DXVec4Maximize(D3DXVECTOR4 *out, const D3DXVECTOR4 *a, const D3DXVECTOR4 *b);
/* Numbers of 16 bits: a sign, 5 bits of exponent and 10 of the number. */
typedef struct D3DXFLOAT16 { WORD value; } D3DXFLOAT16;
D3DXFLOAT16 *WINAPI D3DXFloat32To16Array(D3DXFLOAT16 *out, const FLOAT *in, UINT count);
FLOAT *WINAPI D3DXFloat16To32Array(FLOAT *out, const D3DXFLOAT16 *in, UINT count);
D3DXVECTOR4 *WINAPI D3DXVec4Normalize(D3DXVECTOR4 *out, const D3DXVECTOR4 *v);
D3DXVECTOR4 *WINAPI D3DXVec4Cross(D3DXVECTOR4 *out, const D3DXVECTOR4 *v1, const D3DXVECTOR4 *v2, const D3DXVECTOR4 *v3);
D3DXVECTOR4 *WINAPI D3DXVec4CatmullRom(D3DXVECTOR4 *out, const D3DXVECTOR4 *v0, const D3DXVECTOR4 *v1,
                                       const D3DXVECTOR4 *v2, const D3DXVECTOR4 *v3, FLOAT s);
D3DXVECTOR4 *WINAPI D3DXVec4Hermite(D3DXVECTOR4 *out, const D3DXVECTOR4 *v1, const D3DXVECTOR4 *t1,
                                    const D3DXVECTOR4 *v2, const D3DXVECTOR4 *t2, FLOAT s);
D3DXVECTOR4 *WINAPI D3DXVec4BaryCentric(D3DXVECTOR4 *out, const D3DXVECTOR4 *v1, const D3DXVECTOR4 *v2,
                                        const D3DXVECTOR4 *v3, FLOAT f, FLOAT g);
FLOAT WINAPI D3DXVec4Dot(const D3DXVECTOR4 *a, const D3DXVECTOR4 *b);
FLOAT WINAPI D3DXVec4Length(const D3DXVECTOR4 *v);
FLOAT WINAPI D3DXVec4LengthSq(const D3DXVECTOR4 *v);
D3DXVECTOR4 *WINAPI D3DXVec4Transform(D3DXVECTOR4 *out, const D3DXVECTOR4 *v, const D3DXMATRIX *m);
D3DXVECTOR4 *WINAPI D3DXVec4TransformArray(D3DXVECTOR4 *out, UINT out_stride, const D3DXVECTOR4 *v, UINT in_stride,
                                           const D3DXMATRIX *m, UINT count);

/* Quaternions. */
D3DXQUATERNION *WINAPI D3DXQuaternionIdentity(D3DXQUATERNION *out);
BOOL WINAPI D3DXQuaternionIsIdentity(const D3DXQUATERNION *q);
D3DXQUATERNION *WINAPI D3DXQuaternionConjugate(D3DXQUATERNION *out, const D3DXQUATERNION *q);
D3DXQUATERNION *WINAPI D3DXQuaternionInverse(D3DXQUATERNION *out, const D3DXQUATERNION *q);
D3DXQUATERNION *WINAPI D3DXQuaternionNormalize(D3DXQUATERNION *out, const D3DXQUATERNION *q);
D3DXQUATERNION *WINAPI D3DXQuaternionMultiply(D3DXQUATERNION *out, const D3DXQUATERNION *q1, const D3DXQUATERNION *q2);
D3DXQUATERNION *WINAPI D3DXQuaternionRotationAxis(D3DXQUATERNION *out, const D3DXVECTOR3 *axis, FLOAT angle);
D3DXQUATERNION *WINAPI D3DXQuaternionRotationMatrix(D3DXQUATERNION *out, const D3DXMATRIX *m);
D3DXQUATERNION *WINAPI D3DXQuaternionRotationYawPitchRoll(D3DXQUATERNION *out, FLOAT yaw, FLOAT pitch, FLOAT roll);
D3DXQUATERNION *WINAPI D3DXQuaternionSlerp(D3DXQUATERNION *out, const D3DXQUATERNION *q1, const D3DXQUATERNION *q2, FLOAT s);
D3DXQUATERNION *WINAPI D3DXQuaternionSquad(D3DXQUATERNION *out, const D3DXQUATERNION *q1, const D3DXQUATERNION *a,
                                           const D3DXQUATERNION *b, const D3DXQUATERNION *c, FLOAT s);
void WINAPI D3DXQuaternionSquadSetup(D3DXQUATERNION *a_out, D3DXQUATERNION *b_out, D3DXQUATERNION *c_out,
                                     const D3DXQUATERNION *q0, const D3DXQUATERNION *q1, const D3DXQUATERNION *q2,
                                     const D3DXQUATERNION *q3);
D3DXQUATERNION *WINAPI D3DXQuaternionBaryCentric(D3DXQUATERNION *out, const D3DXQUATERNION *q1, const D3DXQUATERNION *q2,
                                                 const D3DXQUATERNION *q3, FLOAT f, FLOAT g);
D3DXQUATERNION *WINAPI D3DXQuaternionExp(D3DXQUATERNION *out, const D3DXQUATERNION *q);
D3DXQUATERNION *WINAPI D3DXQuaternionLn(D3DXQUATERNION *out, const D3DXQUATERNION *q);
void WINAPI D3DXQuaternionToAxisAngle(const D3DXQUATERNION *q, D3DXVECTOR3 *axis, FLOAT *angle);
FLOAT WINAPI D3DXQuaternionDot(const D3DXQUATERNION *q1, const D3DXQUATERNION *q2);
FLOAT WINAPI D3DXQuaternionLength(const D3DXQUATERNION *q);
FLOAT WINAPI D3DXQuaternionLengthSq(const D3DXQUATERNION *q);

/* Planes. */
D3DXPLANE *WINAPI D3DXPlaneFromPointNormal(D3DXPLANE *out, const D3DXVECTOR3 *point, const D3DXVECTOR3 *normal);
D3DXPLANE *WINAPI D3DXPlaneFromPoints(D3DXPLANE *out, const D3DXVECTOR3 *v1, const D3DXVECTOR3 *v2, const D3DXVECTOR3 *v3);
D3DXPLANE *WINAPI D3DXPlaneNormalize(D3DXPLANE *out, const D3DXPLANE *p);
D3DXPLANE *WINAPI D3DXPlaneScale(D3DXPLANE *out, const D3DXPLANE *p, FLOAT s);
FLOAT WINAPI D3DXPlaneDot(const D3DXPLANE *p, const D3DXVECTOR4 *v);
FLOAT WINAPI D3DXPlaneDotCoord(const D3DXPLANE *p, const D3DXVECTOR3 *v);
FLOAT WINAPI D3DXPlaneDotNormal(const D3DXPLANE *p, const D3DXVECTOR3 *v);
D3DXVECTOR3 *WINAPI D3DXPlaneIntersectLine(D3DXVECTOR3 *out, const D3DXPLANE *p, const D3DXVECTOR3 *v1,
                                           const D3DXVECTOR3 *v2);
D3DXPLANE *WINAPI D3DXPlaneTransform(D3DXPLANE *out, const D3DXPLANE *p, const D3DXMATRIX *m);
D3DXPLANE *WINAPI D3DXPlaneTransformArray(D3DXPLANE *out, UINT out_stride, const D3DXPLANE *p, UINT in_stride,
                                          const D3DXMATRIX *m, UINT count);

/* Colours. */
D3DXCOLOR *WINAPI D3DXColorAdjustSaturation(D3DXCOLOR *out, const D3DXCOLOR *c, FLOAT s);
D3DXCOLOR *WINAPI D3DXColorAdjustContrast(D3DXCOLOR *out, const D3DXCOLOR *c, FLOAT c_contrast);
D3DXCOLOR *WINAPI D3DXColorLerp(D3DXCOLOR *out, const D3DXCOLOR *a, const D3DXCOLOR *b, FLOAT s);
D3DXCOLOR *WINAPI D3DXColorModulate(D3DXCOLOR *out, const D3DXCOLOR *a, const D3DXCOLOR *b);
D3DXCOLOR *WINAPI D3DXColorNegative(D3DXCOLOR *out, const D3DXCOLOR *c);
D3DXCOLOR *WINAPI D3DXColorAdd(D3DXCOLOR *out, const D3DXCOLOR *a, const D3DXCOLOR *b);
D3DXCOLOR *WINAPI D3DXColorSubtract(D3DXCOLOR *out, const D3DXCOLOR *a, const D3DXCOLOR *b);
D3DXCOLOR *WINAPI D3DXColorScale(D3DXCOLOR *out, const D3DXCOLOR *c, FLOAT s);

/* Boxes and spheres around points, and rays. */
HRESULT WINAPI D3DXComputeBoundingBox(const D3DXVECTOR3 *first, DWORD count, DWORD stride, D3DXVECTOR3 *low, D3DXVECTOR3 *high);
HRESULT WINAPI D3DXComputeBoundingSphere(const D3DXVECTOR3 *first, DWORD count, DWORD stride, D3DXVECTOR3 *center, FLOAT *radius);
BOOL WINAPI D3DXSphereBoundProbe(const D3DXVECTOR3 *center, FLOAT radius, const D3DXVECTOR3 *position, const D3DXVECTOR3 *direction);
BOOL WINAPI D3DXBoxBoundProbe(const D3DXVECTOR3 *low, const D3DXVECTOR3 *high, const D3DXVECTOR3 *position, const D3DXVECTOR3 *direction);
BOOL WINAPI D3DXIntersectTri(const D3DXVECTOR3 *v0, const D3DXVECTOR3 *v1, const D3DXVECTOR3 *v2, const D3DXVECTOR3 *position, const D3DXVECTOR3 *direction,
                             FLOAT *u, FLOAT *v, FLOAT *distance);

#ifdef __cplusplus
}
#endif

#endif
