/* DirectDraw from C, where every version is called through a table of its own. */
#include <ddraw.h>
#include <stdio.h>

const char kit_program_name[] = "ddraw_c_test";

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "line %d: %s\n", __LINE__, #condition); return 1; } } while (0)

static HRESULT CALLBACK count_level(LPDIRECTDRAWSURFACE7 surface, LPDDSURFACEDESC2 desc, LPVOID context)
{
    *(DWORD *)context += desc->dwWidth;
    surface->lpVtbl->EnumAttachedSurfaces(surface, context, count_level);
    surface->lpVtbl->Release(surface);
    return DDENUMRET_OK;
}

int main(void)
{
    IDirectDraw7 *draw = NULL;
    IDirectDraw4 *draw4 = NULL;
    IDirectDraw *draw1 = NULL;
    IDirectDrawSurface7 *texture = NULL;
    IDirectDrawSurface4 *surface4 = NULL;
    IDirectDrawSurface3 *surface3 = NULL;
    IDirectDrawSurface2 *surface2 = NULL;
    HWND hwnd = CreateWindowExA(0, "STATIC", "test", WS_POPUP, 0, 0, 64, 64, NULL, NULL, NULL, NULL);
    CHECK(DirectDrawCreateEx(NULL, (void **)&draw, &IID_IDirectDraw7, NULL) == DD_OK);
    CHECK(draw->lpVtbl->QueryInterface(draw, &IID_IDirectDraw4, (void **)&draw4) == DD_OK);
    CHECK(draw4->lpVtbl->QueryInterface(draw4, &IID_IDirectDraw, (void **)&draw1) == DD_OK);
    CHECK(draw1->lpVtbl->SetCooperativeLevel(draw1, hwnd, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN) == DD_OK);
    CHECK(draw4->lpVtbl->SetDisplayMode(draw4, 640, 480, 16, 0, 0) == DD_OK);
    CHECK(draw1->lpVtbl->SetDisplayMode(draw1, 800, 600, 16) == DD_OK);

    DDSURFACEDESC2 desc = {.dwSize = sizeof desc, .dwFlags = DDSD_WIDTH};
    CHECK(draw->lpVtbl->GetDisplayMode(draw, &desc) == DD_OK && desc.dwWidth == 800 && desc.dwHeight == 600);
    DDSURFACEDESC2 wanted = {.dwSize = sizeof wanted, .dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT, .dwWidth = 16, .dwHeight = 16};
    wanted.ddsCaps.dwCaps = DDSCAPS_TEXTURE | DDSCAPS_MIPMAP | DDSCAPS_COMPLEX;
    CHECK(draw->lpVtbl->CreateSurface(draw, &wanted, &texture, NULL) == DD_OK);
    DWORD widths = 0;
    CHECK(texture->lpVtbl->EnumAttachedSurfaces(texture, &widths, count_level) == DD_OK && widths == 8 + 4 + 2 + 1);

    CHECK(texture->lpVtbl->QueryInterface(texture, &IID_IDirectDrawSurface4, (void **)&surface4) == DD_OK);
    CHECK(surface4->lpVtbl->QueryInterface(surface4, &IID_IDirectDrawSurface3, (void **)&surface3) == DD_OK);
    CHECK(surface3->lpVtbl->QueryInterface(surface3, &IID_IDirectDrawSurface2, (void **)&surface2) == DD_OK);
    DDBLTFX fx = {.dwSize = sizeof fx, .dwFillColor = 0x1234};
    CHECK(surface2->lpVtbl->Blt(surface2, NULL, NULL, NULL, DDBLT_COLORFILL, &fx) == DD_OK);
    DDSURFACEDESC old = {.dwSize = sizeof old};
    CHECK(surface3->lpVtbl->Lock(surface3, NULL, &old, 0, NULL) == DD_OK && *(WORD *)old.lpSurface == 0x1234);
    CHECK(surface4->lpVtbl->Unlock(surface4, NULL) == DD_OK);
    DWORD changes = 0;
    CHECK(surface4->lpVtbl->GetUniquenessValue(surface4, &changes) == DD_OK && changes);
    CHECK(surface2->lpVtbl->Release(surface2) == 3 && surface3->lpVtbl->Release(surface3) == 2 && surface4->lpVtbl->Release(surface4) == 1);
    CHECK(texture->lpVtbl->GetLOD(texture, &changes) == DDERR_INVALIDOBJECT && texture->lpVtbl->Release(texture) == 0);
    CHECK(draw1->lpVtbl->Release(draw1) == 2 && draw4->lpVtbl->Release(draw4) == 1 && draw->lpVtbl->Release(draw) == 0);
    DestroyWindow(hwnd);
    return 0;
}
