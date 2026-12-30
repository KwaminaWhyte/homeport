// D3DX's boxes and spheres around points, and rays: the same checks for the kit's own code, a 32-bit and a 64-bit program.
#pragma once
#ifdef CONSTANTS_API
extern "C" {
CONSTANTS_API(int) D3DXComputeBoundingBox(const float *, u32, u32, float *, float *);
CONSTANTS_API(int) D3DXComputeBoundingSphere(const float *, u32, u32, float *, float *);
CONSTANTS_API(int) D3DXSphereBoundProbe(const float *, float, const float *, const float *);
CONSTANTS_API(int) D3DXBoxBoundProbe(const float *, const float *, const float *, const float *);
CONSTANTS_API(int) D3DXIntersectTri(const float *, const float *, const float *, const float *, const float *, float *, float *, float *);
}
#endif
static void check_bounds()
{
    static const float points[] = {-1, 0, 0, 99,  3, 0, 0, 99,  1, 2, 0, 99,  1, 0, -1, 99}; // each with one number more
    float low[3] = {}, high[3] = {}, middle[3] = {}, radius = 0;
    say("a box around points", D3DXComputeBoundingBox(points, 4, 16, low, high) == 0 && low[0] == -1 && low[1] == 0 && low[2] == -1 && high[0] == 3 && high[1] == 2 && high[2] == 0);
    bool holds = D3DXComputeBoundingSphere(points, 4, 16, middle, &radius) == 0 && radius >= 2 && radius < 2.5f;
    for (int i = 0; i < 4; ++i) {
        float sum = 0;
        for (int k = 0; k < 3; ++k) sum += (points[i * 4 + k] - middle[k]) * (points[i * 4 + k] - middle[k]);
        holds = holds && sum <= radius * radius * 1.00001f;
    }
    say("a sphere around them", holds);
    say("and none around nothing", D3DXComputeBoundingSphere(points, 0, 16, middle, &radius) < 0 && D3DXComputeBoundingBox(nullptr, 4, 16, low, high) < 0);

    static const float zero[] = {0, 0, 0}, from[] = {0, 0, -5}, on[] = {0, 0, 2}, back[] = {0, 0, -1}, beside[] = {1, 0, 0}, one[] = {1, 1, 1}, minus[] = {-1, -1, -1}, away[] = {3, 0, -5};
    say("a ray and a sphere", D3DXSphereBoundProbe(zero, 1, from, on) && !D3DXSphereBoundProbe(zero, 1, from, back) && !D3DXSphereBoundProbe(zero, 1, from, beside) && D3DXSphereBoundProbe(zero, 1, zero, back)
        && !D3DXSphereBoundProbe(zero, 1, away, on));
    say("a ray and a box", D3DXBoxBoundProbe(minus, one, from, on) && !D3DXBoxBoundProbe(minus, one, from, back) && !D3DXBoxBoundProbe(minus, one, from, beside) && D3DXBoxBoundProbe(minus, one, zero, back)
        && !D3DXBoxBoundProbe(minus, one, away, on));

    static const float a[] = {-1, -1, 1}, b[] = {3, -1, 1}, c[] = {-1, 1, 1};
    float u = 9, v = 9, distance = 9;
    say("a ray and a triangle", D3DXIntersectTri(a, b, c, from, on, &u, &v, &distance) && u == 0.25f && v == 0.5f && distance == 3);
    u = v = distance = 9;
    say("from its other side", D3DXIntersectTri(a, c, b, from, on, &u, &v, &distance) && u == 0.5f && v == 0.25f && distance == 3);
    u = v = distance = 9;
    say("one that it does not meet", !D3DXIntersectTri(a, b, c, from, back, &u, &v, &distance) && !D3DXIntersectTri(a, b, c, away, on, &u, &v, &distance) && !D3DXIntersectTri(a, b, c, from, beside, &u, &v, &distance)
        && u == 9 && v == 9 && distance == 9);
    say("and without asking where", D3DXIntersectTri(a, b, c, from, on, nullptr, nullptr, nullptr) != 0);
}
