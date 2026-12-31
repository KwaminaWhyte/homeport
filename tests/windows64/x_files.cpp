// A 64-bit Windows program that reads and writes DirectX's .x files with D3DXOF. ../windows/x_files.py made the ones that it reads. What reading
// refuses is checked in the 32-bit program: the reader is the same, but the texts in the data have wider pointers here.
#include "objects.h"
#include "x_files.h"
API int DirectXFileCreate(void **);
#include "../windows/x_saved.h"

#pragma pack(push, 1)
struct Beginning { u16 kind; saved::Point corner; const char *picture; u32 count; saved::Point points[2]; u8 grid[6]; };
#pragma pack(pop)
static const Guid REFERENCE = {0x3d82ab45, 0x62da, 0x11cf, {0xab, 0x39, 0x00, 0x20, 0xaf, 0x71, 0xe4, 0x33}};
struct Memory { const void *at; u32 size; };

extern "C" void start()
{
    void *reader = nullptr;
    say("the reader", !DirectXFileCreate(&reader) && reader);
    if (!reader) ExitProcess(1);
    say("templates", !call<5>(reader, templates_text, (u32)sizeof templates_text));
    const Memory files[] = {{file_text, sizeof file_text}, {file_binary_packed, sizeof file_binary_packed}};
    for (const Memory &file : files) {
        void *all = nullptr, *first = nullptr, *next = nullptr, *found = nullptr, *named = nullptr;
        const Beginning *box = nullptr;
        u32 size = 0;
        say("a file", !call<3>(reader, &file, 2u, &all) && all && !call<3>(all, &first) && first);
        if (!first) continue;
        say("its data", !call<5>(first, (const char *)nullptr, &size, &box) && size == sizeof *box && saved::equal(box->picture, "models\\wall.png") && box->points[1].z == 4 && box->grid[5] == 255);
        say("what is in it", !call<7>(first, &next) && saved::called(next, "01_inside") && !release(next) && !call<7>(first, &next) && !call<0>(next, &REFERENCE, &named) && !call<5>(named, &found) && saved::called(found, "second"));
        say("it outlives the reader", !release(found) && release(named) == 1 && !release(next) && !release(all) && saved::equal(box->picture, "models\\wall.png") && !release(first));
    }
    saved::check(reader);
    say("the reader is given back", !release(reader));
    ExitProcess(failures);
}
