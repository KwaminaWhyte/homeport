// D3DXCreateText, for a 32-bit and a 64-bit program, after meshes.h: the letter I of a font without serifs is a plain bar.
#pragma once
namespace text_meshes {
using namespace meshes;
struct Size { float width, height, left, top, step_x, step_y; };

static APART float volume(void *mesh)
{
    const Solid *v = open_vertices<Solid>(mesh, READ_ONLY);
    const u16 *i = open_indices<u16>(mesh, READ_ONLY);
    float all = 0;
    for (u32 f = 0; v && i && f < faces_of(mesh); ++f) all += dot(v[i[f * 3]].at, cross(v[i[f * 3 + 1]].at, v[i[f * 3 + 2]].at)) / 6;
    close_indices(mesh), close_vertices(mesh);
    return all;
}
static APART void check(void *device)
{
    void *gdi = LoadLibraryA("gdi32.dll"), *mesh = nullptr, *near = nullptr;
    HANDLE dc = ((HANDLE(OWN_CALL *)(HANDLE))GetProcAddress(gdi, "CreateCompatibleDC"))(nullptr);
    HANDLE font = ((HANDLE(OWN_CALL *)(int, int, int, int, int, u32, u32, u32, u32, u32, u32, u32, u32, const char *))GetProcAddress(gdi, "CreateFontA"))(-20, 0, 0, 0, 400, 0, 0, 0, 0, 4, 0, 0, 0, "Arial");
    ((HANDLE(OWN_CALL *)(HANDLE, HANDLE))GetProcAddress(gdi, "SelectObject"))(dc, font);
    Size sizes[4] = {};
    say("text: a letter", ask("D3DXCreateTextA", device, dc, "I", 0.0f, 0.5f, &mesh, &near, sizes) == FINE && faces_of(mesh) == 12 && vertices_of(mesh) == 24 && fvf_of(mesh) == (XYZ | NORMAL)
        && outward(mesh) && touches(mesh, words(near), true) && about(volume(mesh), sizes[0].width * sizes[0].height * 0.5f) && sizes[0].height > 0.6f && sizes[0].height < 0.8f);
    if (mesh) {
        const Solid *v = open_vertices<Solid>(mesh, READ_ONLY);
        bool inside = v != nullptr;
        for (u32 i = 0; inside && i < 24; ++i) inside = (v[i].at.z == 0 || v[i].at.z == -0.5f) && v[i].at.x > sizes[0].left - 0.001f && v[i].at.x < sizes[0].left + sizes[0].width + 0.001f && v[i].at.y > -0.001f;
        close_vertices(mesh);
        say("text: its depth goes to negative z", inside);
    }
    const float one = mesh ? volume(mesh) : 0;
    drop(mesh), drop(near);
    say("text: two of them and a space", ask("D3DXCreateTextW", device, dc, L"I I", 0.0f, 0.5f, &mesh, (void *)nullptr, sizes) == FINE && faces_of(mesh) == 24 && about(volume(mesh), one * 2)
        && sizes[1].step_x > 0 && about(sizes[2].left, sizes[0].left));
    drop(mesh);
    void *coarse = nullptr;
    say("text: round ones, with holes", ask("D3DXCreateTextA", device, dc, "B8&", 0.0f, 0.1f, &mesh, &near, (void *)nullptr) == FINE && outward(mesh) && touches(mesh, words(near), true) && volume(mesh) > 0.04f
        && ask("D3DXCreateTextA", device, dc, "B8&", 0.02f, 0.1f, &coarse, (void *)nullptr, (void *)nullptr) == FINE && faces_of(coarse) * 2 < faces_of(mesh) && about(volume(coarse), volume(mesh), 0.01f));
    drop(mesh), drop(near), drop(coarse);
    say("text: flat", ask("D3DXCreateTextA", device, dc, "I", 0.0f, 0.0f, &mesh, (void *)nullptr, (void *)nullptr) == FINE && faces_of(mesh) == 2 && outward(mesh));
    drop(mesh);
    say("text: nothing", ask("D3DXCreateTextA", device, dc, "", 0.0f, 0.5f, &mesh, (void *)nullptr, (void *)nullptr) == BAD_CALL && !mesh
        && ask("D3DXCreateTextA", device, (void *)nullptr, "I", 0.0f, 0.5f, &mesh, (void *)nullptr, (void *)nullptr) == BAD_CALL);
    ((int(OWN_CALL *)(HANDLE))GetProcAddress(gdi, "DeleteDC"))(dc), ((int(OWN_CALL *)(HANDLE))GetProcAddress(gdi, "DeleteObject"))(font);
}
} // namespace text_meshes
