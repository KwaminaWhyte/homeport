/* Shared by the Direct3D 3 to 7 tests: a full-screen DirectDraw nobody sees, and reading pictures back in both ways, with
 * Lock and as --shot saves what the window shows. */
#ifndef CHECK_H
#define CHECK_H

#include <windows.h>
#include <ddraw.h>
#include <d3d.h>

#include <functional>
#include <stdio.h>
#include <vector>

extern int failures;

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)
#define OK(x) do { HRESULT hr_ = (x); if (FAILED(hr_)) { fprintf(stderr, "%s:%d: %s = %08x\n", __FILE__, __LINE__, #x, (unsigned)hr_); ++failures; } } while (0)

enum : DWORD { BLACK = 0xff000000, WHITE = 0xffffffff, RED = 0xffff0000, GREEN = 0xff00ff00, BLUE = 0xff0000ff, GREY = 0xff808080, YELLOW = 0xffffff00 };
enum { WIDTH = 640, HEIGHT = 480 };

struct Shot { /* always 32 bits, whatever the surface has */
    UINT width = 0, height = 0;
    std::vector<DWORD> pixels;
    DWORD at(UINT x, UINT y) const { return x < width && y < height ? pixels[y * width + x] & 0xffffff : 0xdead0000; }
};

/* Colour within so many steps per channel; says what it found when not. */
bool close_to(DWORD found, DWORD wanted, int steps, const char *what, const char *file, int line);
#define PIXEL(shot, x, y, wanted, steps) do { if (!close_to((shot).at(x, y), wanted, steps, #x ", " #y, __FILE__, __LINE__)) ++failures; } while (0)

struct Screen { /* pre-transformed, D3DFVF_TLVERTEX */
    float x, y, z, w;
    DWORD colour, specular;
    float u, v;
};
struct Quad { /* a rectangle on the screen as a triangle strip */
    Screen corners[4];
    Quad(float left, float top, float right, float bottom, DWORD colour, float z = 0.5f, float u = 1, float v = 1);
};
struct Solid { /* for the transform and the lights, D3DFVF_VERTEX */
    float x, y, z, nx, ny, nz, u, v;
};
/* A square facing the viewer, from -size to size, clockwise. */
std::vector<Solid> square(float size, float z);
D3DMATRIX identity();

HWND make_window(int width, int height, DWORD style = WS_POPUP);
void pump();
/* What --shot saves. A Direct3D picture is saved as it is shown, so present shows it once more when asked. */
Shot shown(const std::function<void()> &present);

template <class S, class D> Shot read_surface(S *surface);
template <class S, class D> void fill_surface(S *surface, const std::function<DWORD(int, int)> &colour);

struct Rig { /* DirectDraw 7 in a full-screen mode with one back buffer and a depth buffer, and a device on it */
    HWND window = nullptr;
    IDirectDraw7 *draw = nullptr;
    IDirectDrawSurface7 *front = nullptr, *back = nullptr, *depth = nullptr;
    IDirect3D7 *d3d = nullptr;
    IDirect3DDevice7 *device = nullptr;
    int bits;

    explicit Rig(int bits = 32, bool with_device = true, const GUID &kind = IID_IDirect3DHALDevice);
    ~Rig();
    void make_device(const GUID &kind = IID_IDirect3DHALDevice);
    IDirectDrawSurface7 *surface(DWORD caps, DWORD width, DWORD height, const DDPIXELFORMAT *format = nullptr, DWORD caps2 = 0, DWORD levels = 0);
    void clear(DWORD colour, float z = 1);
    void quad(const Quad &quad);
    void plain(); /* no lights, no culling, no depth, stage 0 the vertex colour */
};
DDPIXELFORMAT rgb_format(int bits, DWORD red, DWORD green, DWORD blue, DWORD alpha = 0);
DDPIXELFORMAT palette_format();

struct Case {
    const char *name;
    void (*run)();
};
extern const Case drawing_cases[], texture_cases[], screen_cases[], older_cases[], frame_cases[]; /* end in a null name */

#endif
