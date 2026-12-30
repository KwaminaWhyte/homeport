/* Shared by the Direct3D 8 tests: a device on a window nobody sees, and reading the picture back. */
#ifndef CHECK_H
#define CHECK_H

#include <windows.h>
#include <d3d8.h>

#include <stdio.h>
#include <vector>

extern int failures;

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)
#define OK(x) do { HRESULT hr_ = (x); if (FAILED(hr_)) { fprintf(stderr, "%s:%d: %s = %08x\n", __FILE__, __LINE__, #x, (unsigned)hr_); ++failures; } } while (0)

enum : DWORD { BLACK = 0xff000000, WHITE = 0xffffffff, RED = 0xffff0000, GREEN = 0xff00ff00, BLUE = 0xff0000ff, GREY = 0xff808080, YELLOW = 0xffffff00 };

struct Shot {
    UINT width = 0, height = 0;
    std::vector<DWORD> pixels;
    DWORD at(UINT x, UINT y) const { return x < width && y < height ? pixels[y * width + x] & 0xffffff : 0xdead0000; }
};

/* Colour within so many steps per channel; says what it found when not. */
bool close_to(DWORD found, DWORD wanted, int steps, const char *what, const char *file, int line);
#define PIXEL(shot, x, y, wanted, steps) do { if (!close_to((shot).at(x, y), wanted, steps, #x ", " #y, __FILE__, __LINE__)) ++failures; } while (0)

struct Screen { /* pre-transformed */
    float x, y, z, w;
    DWORD colour;
    float u, v;
    enum { FVF = D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1 };
};
struct Solid { /* for the fixed-function transform and lights */
    float x, y, z, nx, ny, nz;
    enum { FVF = D3DFVF_XYZ | D3DFVF_NORMAL };
};
struct Plain { /* for vertex shaders */
    float x, y, z;
    DWORD colour;
    float u, v;
};

struct Rig {
    HWND window = nullptr;
    IDirect3D8 *d3d = nullptr;
    IDirect3DDevice8 *device = nullptr;
    D3DPRESENT_PARAMETERS params = {};

    Rig();
    ~Rig();
    Shot read(IDirect3DSurface8 *target = nullptr); /* the back buffer when not told; 32-bit formats only */
    IDirect3DTexture8 *texture(UINT width, UINT height, const DWORD *bits);
    void quad(float left, float top, float right, float bottom, DWORD colour, float z = 0.5f);
    void plain(); /* no lights, no culling, no depth, stage 0 the vertex colour */
};

D3DMATRIX identity();

struct Case {
    const char *name;
    void (*run)();
};
extern const Case drawing_cases[], shader_cases[], resource_cases[]; /* end in a null name */

#endif
