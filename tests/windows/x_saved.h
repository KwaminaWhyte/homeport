// D3DXOF writes .x files: the same checks for a 32-bit and a 64-bit program. `call` takes an object and the place of its method;
// x_files.h has the templates.
#pragma once
namespace saved {
#pragma pack(push, 1)
struct Point { float x, y; double z; };
struct Box { u16 kind; Point corner; const char *picture; u32 count; Point points[1]; unsigned char grid[6]; };
#pragma pack(pop)
struct Id { u32 a; u16 b, c; unsigned char d[8]; };
static const Id POINT = {0x0f1e2d3c, 0x4b5a, 0x6978, {0x87, 0x96, 0xa5, 0xb4, 0xc3, 0xd2, 0xe1, 0xf0}}, BOX = {0x0f1e2d3c, 0x4b5a, 0x6978, {0x87, 0x96, 0xa5, 0xb4, 0xc3, 0xd2, 0xe1, 0xf1}};
static const Id NAMED = {0x11223344, 1, 2, {3, 4, 5, 6, 7, 8, 9, 10}};
static int problem(u32 code) { return (int)(0x88760000u | code); }
static bool equal(const char *a, const char *b)
{
    while (*a && *a == *b) ++a, ++b;
    return *a == *b;
}
static bool called(void *object, const char *name)
{
    char text[40] = {};
    u32 size = sizeof text;
    return !call<3>(object, text, &size) && equal(text, name);
}

static void check(void *reader) // which knows the templates
{
    for (u32 format = 0; format < 4; ++format) {
        void *saver = nullptr, *box = nullptr, *point = nullptr, *none = reader;
        const Box data = {7, {0.1f, -2.5f, 0.5}, "a\\picture.bmp", 1, {{1, 2, 3}}, {1, 2, 3, 4, 5, 255}};
        const Point place = {9, 8, 7};
        const Id *const types[] = {&POINT, &BOX}, *const wrong[] = {&NAMED};
        say("saving: a file", !call<4>(reader, "saved.x", format, &saver) && saver);
        if (!saver) return;
        say("saving: its templates", !call<3>(saver, 2u, types) && call<3>(saver, 1u, wrong) == problem(867));
        say("saving: objects", !call<4>(saver, &BOX, "first", &NAMED, (u32)sizeof data, &data, &box) && box && !call<4>(saver, &POINT, "inside", (Id *)nullptr, (u32)sizeof place, &place, &point) && point && called(box, "first"));
        say("saving: too little data", call<4>(saver, &BOX, "x", (Id *)nullptr, (u32)sizeof data - 1, &data, &none) == problem(851) && !none);
        say("saving: one in the other", box && point && !call<8>(box, point) && !call<9>(box, "last", (Id *)nullptr) && call<8>(box, (void *)nullptr) == problem(850));
        say("saving: written", !call<5>(saver, box) && !call<2, u32>(box));
        void *last = nullptr;
        say("saving: a second", !call<4>(saver, &POINT, "last", (Id *)nullptr, (u32)sizeof place, &place, &last) && !call<5>(saver, last) && !call<2, u32>(last) && !call<2, u32>(point) && !call<2, u32>(saver));

        void *plain = nullptr, *all = nullptr, *first = nullptr, *next = nullptr, *found = nullptr;
        const Box *back = nullptr;
        u32 size = 0;
        Id id = {};
        DirectXFileCreate(&plain); // the templates are in the file
        say("saving: it can be read", !call<3>(plain, "saved.x", 0u, &all) && all && !call<3>(all, &first) && first && called(first, "first") && !call<4>(first, &id) && id.a == NAMED.a && id.d[7] == 10);
        if (first) {
            say("saving: with its data", !call<5>(first, (const char *)nullptr, &size, &back) && size == sizeof data && back->kind == 7 && back->corner.x == 0.1f && back->corner.z == 0.5 && equal(back->picture, data.picture)
                && back->points[0].y == 2 && back->grid[5] == 255);
            say("saving: and what is in it", !call<7>(first, &next) && called(next, "inside") && !call<2, u32>(next) && !call<7>(first, &next) && called(next, "last"));
            call<2, u32>(next), call<2, u32>(first);
            say("saving: and behind it", !call<5>(all, "last", &found) && !call<5>(found, (const char *)nullptr, &size, &back) && size == sizeof place);
            call<2, u32>(found), call<2, u32>(all);
        }
        call<2, u32>(plain);
    }
    void *saver = reader;
    say("saving: no name", call<4>(reader, (const char *)nullptr, 0u, &saver) == problem(851) && !saver);
}
} // namespace saved
