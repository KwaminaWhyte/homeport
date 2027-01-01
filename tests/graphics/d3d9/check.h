/* Shared by the Direct3D 9 tests: a device on a window nobody sees, and reading the picture back. */
#ifndef CHECK_H
#define CHECK_H

#include <windows.h>
#include <d3dx9.h>

#include <stdio.h>
#include <vector>

extern int failures;
extern const char *case_name;

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)
#define OK(x) do { HRESULT hr_ = (x); if (FAILED(hr_)) { fprintf(stderr, "%s:%d: %s = %08x\n", __FILE__, __LINE__, #x, (unsigned)hr_); ++failures; } } while (0)

enum : DWORD { BLACK = 0xff000000, WHITE = 0xffffffff, RED = 0xffff0000, GREEN = 0xff00ff00, BLUE = 0xff0000ff, GREY = 0xff808080 };

struct Shot {
    UINT width = 0, height = 0;
    std::vector<DWORD> pixels;
    DWORD at(UINT x, UINT y) const { return x < width && y < height ? pixels[y * width + x] & 0xffffff : 0xdead0000; }
    UINT count(DWORD colour) const;
    void save(const char *suffix = "") const; /* <case><suffix>.png in the folder PICTURES names */
};

/* Colour within so many steps per channel; says what it found when not. */
bool close_to(DWORD found, DWORD wanted, int steps, const char *what, int line);
#define PIXEL(shot, x, y, wanted, steps) do { if (!close_to((shot).at(x, y), wanted, steps, #x ", " #y, __LINE__)) ++failures; } while (0)

struct Screen { /* pre-transformed */
    float x, y, z, w;
    DWORD colour;
    float u, v;
    enum { FVF = D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1 };
};

struct Solid { /* for the fixed-function transform and lights */
    float x, y, z, nx, ny, nz;
    float u, v;
    enum { FVF = D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_TEX1 };
};

struct Rig {
    HWND window = nullptr;
    IDirect3D9 *d3d = nullptr;
    IDirect3DDevice9 *device = nullptr;
    D3DPRESENT_PARAMETERS params = {};

    explicit Rig(UINT width = 64, UINT height = 64);
    ~Rig();
    Shot read(IDirect3DSurface9 *target = nullptr); /* the back buffer when not told */
    IDirect3DTexture9 *texture(UINT width, UINT height, D3DFORMAT format, const void *bits, UINT row_bytes);
    void quad(float left, float top, float right, float bottom, DWORD colour, float z = 0.5f,
              float u0 = 0, float v0 = 0, float u1 = 1, float v1 = 1);
    void plain(); /* no lights, no culling, no depth, stage 0 the vertex colour */
};

D3DMATRIX identity();
D3DMATRIX times(const D3DMATRIX &a, const D3DMATRIX &b);
D3DMATRIX perspective(float width, float height, float nearest, float furthest); /* left-handed, w by h at nearest */

struct Case {
    const char *name;
    void (*run)();
};
extern const Case drawing_cases[], fixed_function_cases[], resource_cases[], image_cases[], image_more_cases[], d3dx_object_cases[], pipeline_cases[]; /* end in a null name */

#endif
