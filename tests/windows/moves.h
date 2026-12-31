// D3DX's frames and animations: the same checks for a 32-bit and a 64-bit program. After x_meshes.h, whose helpers this uses.
#pragma once
namespace moves {
using namespace meshes;
using x_meshes::Guid;
using x_meshes::same;
using x_meshes::Size;

struct Container { const char *name; u32 kind; void *mesh; const x_meshes::Material *materials; const x_meshes::Effect *effects; u32 count; u32 *near; void *skin; Container *next; };
struct Frame { const char *name; Matrix place; Container *mesh; Frame *beside, *below; int own; }; // `own`: more than D3DX knows
struct Spin { float x, y, z, w; };
struct VectorKey { float time; Vector value; };
struct SpinKey { float time; Spin value; };
struct CallKey { float time; const void *data; };
struct TrackDesc { u32 priority; float weight, speed; double position; int on; };
struct EventDesc { u32 type, track; double start, length; u32 transition; union { float number; double position; int on; }; };

// What a program writes itself: no IUnknown, and the table begins with the first of these.
static char names[600];
static u32 names_used, frames_made, frames_gone, meshes_made, meshes_gone;
static const char *kept(const char *name)
{
    if (!name) return nullptr;
    char *at = names + names_used;
    while ((names[names_used++] = *name++)) {}
    return at;
}
static void take(void *object) { if (object) call<1, u32>(object); }
static Frame frames[16];
static Container containers[8];
struct Memory {
    int refuse = 0; // the number of the frame that is not made
    virtual int __stdcall create_frame(const char *name, Frame **out)
    {
        if (refuse && frames_made + 1 == (u32)refuse) return (int)0x8007000e;
        Frame &made = frames[frames_made++];
        made.name = kept(name), made.own = 77, made.mesh = (Container *)1, made.beside = made.below = (Frame *)1; // the loader fills them in
        return *out = &made, 0;
    }
    virtual int __stdcall create_mesh(const char *name, const struct Data *data, const x_meshes::Material *materials, const x_meshes::Effect *effects, u32 count, const u32 *near, void *skin, Container **out);
    virtual int __stdcall destroy_frame(Frame *frame) { return ++frames_gone, frame->own = 0; }
    virtual int __stdcall destroy_mesh(Container *mesh) { return ++meshes_gone, drop(mesh->mesh), drop(mesh->skin), 0; }
};
struct Data { u32 kind; void *mesh; };
static u32 corners_near[12];
static x_meshes::Material looks[2];
int __stdcall Memory::create_mesh(const char *name, const Data *data, const x_meshes::Material *materials, const x_meshes::Effect *, u32 count, const u32 *near, void *skin, Container **out)
{
    Container &made = containers[meshes_made++];
    made = {kept(name), data->kind, data->mesh, nullptr, nullptr, count, nullptr, skin, (Container *)1};
    take(made.mesh), take(skin);
    for (u32 i = 0; i < count && i < 2; ++i) looks[i] = materials[i], looks[i].texture = kept(materials[i].texture), made.materials = looks;
    if (count) for (u32 i = 0; i < faces_of(made.mesh) * 3 && i < 12; ++i) corners_near[i] = near[i], made.near = corners_near;
    return *out = &made, 0;
}
static u32 heard; // a digit for each piece of the program's own data: 1 at the top, 2 in a frame, 3 in a mesh
static bool data_is(void *object, const char *text)
{
    Size size = 0;
    const void *data = nullptr;
    return object && !call<6>(object, &size, &data) && same(*(const char *const *)data, text);
}
struct Loader {
    virtual int __stdcall top(void *object) { return data_is(object, "top") ? heard = heard * 10 + 1 : 0, 0; }
    virtual int __stdcall frame(Frame *frame, void *object) { return data_is(object, "of the frame") && same(frame->name, "body") ? heard = heard * 10 + 2 : 0, 0; }
    virtual int __stdcall mesh(Container *mesh, void *object) { return data_is(object, "of the mesh") && same(mesh->name, "chest") ? heard = heard * 10 + 3 : 0, 0; }
};
static u32 saved;
struct Saver {
    static int add(void *to, const char *text) // ID3DXFileSaveObject's AddDataObject stands in the same place as ID3DXFileSaveData's does not
    {
        struct { const char *text; } data = {text};
        void *made = nullptr;
        const int hr = call<7>(to, &x_meshes::NOTES, (const char *)nullptr, (const Guid *)nullptr, (Size)sizeof data, &data, &made);
        return drop(made), ++saved, hr;
    }
    virtual int __stdcall frame(const Frame *frame, void *, void *object) { return same(frame->name, "body") ? add(object, "of the frame") : 0; }
    virtual int __stdcall mesh(const Container *mesh, void *, void *object) { return same(mesh->name, "chest") ? add(object, "of the mesh") : 0; }
    virtual int __stdcall before(void *file) { return ++saved, file ? 0 : 1; }
    virtual int __stdcall after(void *file)
    {
        struct { const char *text; } data = {"top"};
        void *made = nullptr;
        const int hr = call<4>(file, &x_meshes::NOTES, (const char *)nullptr, (const Guid *)nullptr, (Size)sizeof data, &data, &made);
        return drop(made), ++saved, hr;
    }
    virtual int __stdcall templates(void *api) // of an ID3DXFile
    {
        static const char OWN[] = "xof 0303txt 0032 template Notes { <0f1e2d3c-4b5a-6978-8796-a5b4c3d2e1f0> STRING text; }";
        return ++saved, call<5>(api, OWN, (Size)(sizeof OWN - 1));
    }
    virtual int __stdcall save_templates(void *file) { return ++saved, file ? 0 : 1; }
};
static u32 told;
struct Handler {
    virtual int __stdcall callback(u32 track, void *data) { return told = told * 10 + (u32)(Size)data, track == 0 ? 0 : 1; }
};

static const char MODEL[] = R"(xof 0303txt 0032
template Notes { <0f1e2d3c-4b5a-6978-8796-a5b4c3d2e1f0> STRING text; }
AnimTicksPerSecond { 100; }
Notes { "top"; }
Frame body {
 FrameTransformMatrix { 1.0,0.0,0.0,0.0, 0.0,1.0,0.0,0.0, 0.0,0.0,1.0,0.0, 10.0,0.0,0.0,1.0;; }
 Notes { "of the frame"; }
 Mesh chest {
  4; 0.0;0.0;0.0;, 0.0;2.0;0.0;, 2.0;2.0;0.0;, 2.0;0.0;0.0;; 2; 3;0,1,2;, 3;0,2,3;;
  MeshMaterialList { 1; 2; 0,0; Material { 1.0;0.5;0.25;1.0;; 8.0; 0.5;0.5;0.5;; 0.0;0.0;0.25;; TextureFilename { "wall.bmp"; } } }
  Notes { "of the mesh"; }
 }
 Frame arm {
  FrameTransformMatrix { 2.0,0.0,0.0,0.0, 0.0,2.0,0.0,0.0, 0.0,0.0,2.0,0.0, 1.0,1.0,1.0,1.0;; }
  Mesh { 3; 0.0;0.0;0.0;, 0.0;1.0;0.0;, 1.0;0.0;0.0;; 1; 3;0,1,2;; }
 }
 Frame leg { }
}
AnimationSet walk {
 Animation { { arm }
  AnimationKey { 2; 2; 0; 3; 0.0,0.0,0.0;;, 100; 3; 10.0,0.0,0.0;;; }
  AnimationKey { 0; 2; 0; 4; 1.0,0.0,0.0,0.0;;, 100; 4; 0.70710678,0.0,0.0,0.70710678;;; } } }
AnimationSet wave {
 Animation { AnimationKey { 4; 1; 0; 16; 0.0,3.0,0.0,0.0, -3.0,0.0,0.0,0.0, 0.0,0.0,3.0,0.0, 0.0,20.0,0.0,1.0;;; } { arm } }
 Animation { { leg } AnimationKey { 2; 2; 0; 3; 0.0,0.0,0.0;;, 200; 3; 0.0,0.0,4.0;;; } } }
)";
static float number(const Matrix &m, int row, int column) { return ((const float *)&m)[row * 4 + column]; }
static bool at(const Frame &frame, float x, float y, float z) { return about(number(frame.place, 3, 0), x) && about(number(frame.place, 3, 1), y) && about(number(frame.place, 3, 2), z); }

static APART int load(void *device, void *memory, void *loader, const void *file, u32 size, Frame **root, void **controller)
{
    names_used = frames_made = frames_gone = meshes_made = meshes_gone = heard = 0;
    return file ? ask("D3DXLoadMeshHierarchyFromXInMemory", file, size, MANAGED, device, memory, loader, root, controller) : ask("D3DXLoadMeshHierarchyFromXA", "moves.x", MANAGED, device, memory, loader, root, controller);
}
static APART bool model_is_there(const Frame *root)
{
    if (!root || root != frames || !same(root->name, "body") || root->own != 77 || root->beside || !about(number(root->place, 3, 0), 10) || !root->mesh || !root->below) return false;
    const Frame *arm = root->below, *leg = arm->beside;
    const Container *chest = root->mesh;
    return same(arm->name, "arm") && about(number(arm->place, 0, 0), 2) && at(*arm, 1, 1, 1) && arm->mesh && !arm->mesh->name && !arm->mesh->next && !arm->below && leg && same(leg->name, "leg") && !leg->mesh && !leg->beside
        && about(number(leg->place, 1, 1), 1) && same(chest->name, "chest") && chest->kind == 1 && faces_of(chest->mesh) == 2 && chest->count == 1 && same(chest->materials->texture, "wall.bmp")
        && chest->materials->colours.power == 8 && chest->near && chest->near[2] == 1 && !chest->skin && !chest->next;
}

static APART void played(void *controller, Frame *root)
{
    Frame &arm = *root->below, &leg = *arm.beside;
    void *walk = nullptr, *wave = nullptr, *track = nullptr;
    TrackDesc desc = {};
    say("moves: two sets, and the first plays", call<10, u32>(controller) == 2 && call<11>(controller, 0u, &walk) == FINE && walk && same(call<3, const char *>(walk), "walk") && call<17>(controller, 0u, &track) == FINE
        && track == walk && call<24>(controller, 0u, &desc) == FINE && desc.weight == 1 && desc.speed == 1 && desc.position == 0 && desc.on);
    drop(track);
    say("moves: a set by its name", call<12>(controller, "wave", &wave) == FINE && wave && call<11>(controller, 2u, &track) == BAD_CALL && !track && call<12>(controller, "none", &track) == (int)0x88760866);
    if (!walk || !wave) return;
    const char *name = nullptr;
    say("moves: what a set tells", call<4, double>(walk) == 1 && call<4, double>(wave) == 2 && call<5, double>(walk, 2.25) == 0.25 && call<6, u32>(wave) == 2 && call<7>(wave, 1u, &name) == FINE && same(name, "leg") && call<12, double>(walk) == 100
        && call<8>(wave, "arm", &(desc.priority = 9)) == FINE && desc.priority == 0);
    say("moves: half of the way", call<13>(controller, 0.5, (void *)nullptr) == FINE && call<15, double>(controller) == 0.5 && at(arm, 5, 0, 0) && about(number(arm.place, 0, 0), 1.41421f) && about(number(arm.place, 0, 1), 1.41421f)
        && about(number(arm.place, 1, 0), -1.41421f) && about(number(arm.place, 2, 2), 2) && at(leg, 0, 0, 0) && at(*root, 10, 0, 0));
    say("moves: around again", call<13>(controller, 0.75, (void *)nullptr) == FINE && at(arm, 2.5f, 0, 0) && call<13>(controller, -1.0, (void *)nullptr) == BAD_CALL);
    say("moves: two tracks", call<16>(controller, 1u, wave) == FINE && call<13>(controller, 0.0, (void *)nullptr) == FINE && at(arm, 1.25f, 10, 0) && about(number(arm.place, 2, 2), 2.5f) && at(leg, 0, 0, 0));
    say("moves: by their weights", call<20>(controller, 1u, 3.f) == FINE && call<13>(controller, 0.0, (void *)nullptr) == FINE && at(arm, 0.625f, 15, 0));
    say("moves: one above the other", call<18>(controller, 1u, 1u) == FINE && call<25>(controller, 0.25f) == FINE && call<26, float>(controller) == 0.25f && call<13>(controller, 0.0, (void *)nullptr) == FINE && at(arm, 1.875f, 5, 0));
    say("moves: one alone", call<22>(controller, 0u, 0) == FINE && call<13>(controller, 1.0, (void *)nullptr) == FINE && at(arm, 0, 20, 0) && about(number(arm.place, 0, 1), 3) && at(leg, 0, 0, 2) && call<24>(controller, 1u, &desc) == FINE
        && desc.position == 1 && desc.priority == 1 && desc.weight == 3 && call<24>(controller, 0u, &desc) == FINE && !desc.on && desc.position == 1.25);

    // Events. The time is 2.25.
    call<22>(controller, 0u, 1), call<22>(controller, 1u, 0), call<21>(controller, 0u, 0.0);
    const u32 speed = call<27, u32>(controller, 0u, 0.f, 2.75, 0.5, 0u), jump = call<29, u32>(controller, 0u, 0.75, 4.0), off = call<30, u32>(controller, 0u, 0, 5.0);
    EventDesc event = {};
    say("moves: events to come", speed && jump && off && call<37, u32>(controller, 0u, 0u) == speed && call<37, u32>(controller, 0u, speed) == jump && call<37, u32>(controller, 0u, off) == 0 && !call<35, u32>(controller, 0u, 0u)
        && call<40>(controller, jump, &event) == FINE && event.type == 2 && event.position == 0.75 && event.start == 4 && call<39>(controller, off) == 0);
    call<13>(controller, 0.75, (void *)nullptr); // half a second at full speed, and a quarter while it falls to a half
    say("moves: a speed that changes", call<24>(controller, 0u, &desc) == FINE && about(desc.speed, 0.5f) && about((float)desc.position, 0.6875f) && call<35, u32>(controller, 0u, 0u) == speed && at(arm, 6.875f, 0, 0));
    call<13>(controller, 0.5, (void *)nullptr);
    say("moves: until it has changed", call<24>(controller, 0u, &desc) == FINE && desc.speed == 0 && about((float)desc.position, 0.75f) && call<39>(controller, speed) == (int)0x80004005);
    say("moves: a new count of time", call<14>(controller) == FINE && call<15, double>(controller) == 0 && call<40>(controller, off, &event) == FINE && event.start == 1.5);
    call<21>(controller, 0u, 0.0), call<13>(controller, 1.0, (void *)nullptr);
    say("moves: a jump", call<24>(controller, 0u, &desc) == FINE && desc.position == 0.75 && call<32>(controller, off) == FINE && call<32>(controller, off) == BAD_CALL);
    const u32 heavy = call<28, u32>(controller, 0u, 5.f, 1.0, 1.0, 1u), blend = call<31, u32>(controller, 1.f, 1.0, 1.0, 0u);
    call<13>(controller, 0.25, (void *)nullptr);
    say("moves: a soft change, and of the blend", heavy && blend && call<24>(controller, 0u, &desc) == FINE && about(desc.weight, 1 + 4 * (3 * 0.0625f - 2 * 0.015625f)) && about(call<26, float>(controller), 0.4375f)
        && call<36, u32>(controller) == blend && call<34>(controller) == FINE && !call<36, u32>(controller) && call<33>(controller, 0u) == FINE && call<39>(controller, heavy) == (int)0x80004005);
    say("moves: what cannot be an event", !call<27, u32>(controller, 9u, 1.f, 1.0, 1.0, 0u) && !call<28, u32>(controller, 0u, 1.f, 1.0, -1.0, 0u));

    void *copy = nullptr;
    say("moves: a second controller", call<41>(controller, 8u, 4u, 3u, 5u, &copy) == FINE && copy && call<3, u32>(copy) == 8 && call<4, u32>(copy) == 4 && call<5, u32>(copy) == 3 && call<6, u32>(copy) == 5 && call<10, u32>(copy) == 2
        && call<41>(controller, 1u, 1u, 1u, 1u, &track) == BAD_CALL && !track);
    say("moves: a set that goes", call<9>(controller, wave) == FINE && call<10, u32>(controller) == 1 && call<9>(controller, wave) == (int)0x88760866 && call<17>(controller, 1u, &track) == FINE && !track);
    drop(copy), drop(walk), drop(wave);
}

static APART void keys()
{
    static const VectorKey SCALE[] = {{0, {1, 1, 1}}}, WAY[] = {{0, {0, 0, 0}}, {10, {1, 2, 3}}, {40, {4, 2, 0}}};
    static const SpinKey TURN[] = {{0, {0, 0, 0, 1}}, {20, {1, 0, 0, 0}}};
    static const CallKey CALLS[] = {{0, (const void *)1}, {10, (const void *)2}, {30, (const void *)3}};
    static const Guid SET = {0x698cfb3f, 0x9289, 0x4d95, {0x9a, 0x57, 0x33, 0xa9, 0x4b, 0x5a, 0x65, 0xf9}}, PACKED = {0x6cc2480d, 0x3808, 0x4739, {0x9f, 0x88, 0xde, 0x49, 0xfa, 0xcd, 0x8d, 0x4c}};
    void *set = nullptr, *other = nullptr, *data = nullptr, *packed = nullptr, *controller = nullptr, *none = &set;
    u32 index = 9;
    say("moves: a set of the program's own", ask("D3DXCreateKeyframedAnimationSet", "dance", 10.0, 2u, 2u, 3u, CALLS, &set) == FINE && set && call<0>(set, &SET, &other) == FINE && other == set && call<0>(set, &PACKED, &none) && !none);
    if (!set) return;
    drop(other);
    say("moves: keys for it", call<32>(set, "hand", 1u, 2u, 3u, SCALE, TURN, WAY, &index) == FINE && index == 0 && call<32>(set, "hand", 0u, 0u, 0u, nullptr, nullptr, nullptr, &index) == BAD_CALL
        && call<13, u32>(set, 0u) == 1 && call<17, u32>(set, 0u) == 2 && call<21, u32>(set, 0u) == 3 && call<11, u32>(set) == 2 && call<12, double>(set) == 10);
    VectorKey way[3] = {};
    SpinKey turn = {};
    CallKey calls[3] = {};
    say("moves: and back", call<22>(set, 0u, way) == FINE && way[2].time == 40 && way[2].value.x == 4 && call<19>(set, 0u, 1u, &turn) == FINE && turn.time == 20 && turn.value.x == 1 && call<19>(set, 0u, 2u, &turn) == BAD_CALL
        && call<25, u32>(set) == 3 && call<26>(set, calls) == FINE && calls[2].time == 30 && calls[2].data == (const void *)3 && call<27>(set, 1u, calls) == FINE && calls[0].data == (const void *)2);
    Vector scale = {}, where = {};
    Spin spin = {};
    say("moves: between keys", call<9>(set, 2.5, 0u, &scale, &spin, &where) == FINE && about(where, 2.5f, 2, 1.5f) && about(scale, 1, 1, 1) && about(spin.x, 1) && call<9>(set, 0.5, 0u, nullptr, &spin, &where) == FINE
        && about(where, 0.5f, 1, 1.5f) && about(spin.x, 0.38268f) && about(spin.w, 0.92388f) && call<9>(set, 0.5, 1u, &scale, &spin, &where) == BAD_CALL);
    double when = 0;
    const void *what = nullptr;
    say("moves: forth and back", call<4, double>(set) == 4 && call<5, double>(set, 5.0) == 3 && call<5, double>(set, 9.0) == 1);
    say("moves: the next callback", call<10>(set, 1.0, 0u, &when, &what) == FINE && when == 1 && what == (const void *)2 && call<10>(set, 1.0, 1u, &when, &what) == FINE && when == 3 && call<10>(set, 3.5, 1u, &when, &what) == FINE && when == 5
        && what == (const void *)3 && call<10>(set, 0.5, 2u, &when, &what) == FINE && when == 0 && what == (const void *)1);
    say("moves: a key that changes", (way[1].value.x = 9, call<24>(set, 0u, 1u, &way[1])) == FINE && call<9>(set, 1.0, 0u, nullptr, nullptr, &where) == FINE && about(where, 9, 2, 3) && call<31>(set, 0u, 1u) == FINE
        && call<21, u32>(set, 0u) == 2);

    say("moves: packed", call<33>(set, 0u, 0.5f, (void *)nullptr, &data) == FINE && data && ask("D3DXCreateCompressedAnimationSet", "dance", 10.0, 0u, data, 1u, CALLS, &packed) == FINE && packed);
    if (packed)
        say("moves: and played", call<4, double>(packed) == 4 && call<9>(packed, 2.0, 0u, nullptr, &spin, &where) == FINE && about(where, 2, 1, 0) && about(spin.x, 1) && call<11, u32>(packed) == 0 && call<13>(packed, &other) == FINE && other == data
            && call<14, u32>(packed) == 1);
    drop(other), drop(packed), drop(data);

    Handler handler;
    float result[16];
    say("moves: a controller of the program's own", ask("D3DXCreateAnimationController", 1u, 1u, 1u, 1u, &controller) == FINE && controller && call<7>(controller, "hand", result, nullptr, nullptr, &where) == FINE
        && call<7>(controller, "foot", result, nullptr, nullptr, nullptr) == (int)0x8007000e && call<8>(controller, set) == FINE && call<16>(controller, 0u, set) == FINE);
    told = 0;
    call<13>(controller, 2.0, &handler), call<13>(controller, 3.5, &handler);
    say("moves: callbacks on the way", told == 1233 && about(where, 2.5f, 1.25f, 0) && result[12] == where.x);
    say("moves: no such controller", ask("D3DXCreateAnimationController", 0u, 1u, 1u, 1u, &none) == BAD_CALL && !none);
    drop(controller), drop(set);
}

static APART void check(void *device)
{
    Memory memory;
    Loader loader;
    Saver saver;
    Frame *root = nullptr, extra = {"tail"};
    void *controller = nullptr;
    const u32 size = sizeof MODEL - 1;
    say("moves: a file with frames", load(device, &memory, &loader, MODEL, size, &root, &controller) == FINE && controller && frames_made == 3 && meshes_made == 2 && model_is_there(root));
    if (!root || !controller) return;
    say("moves: with the program's own data", heard == 231);
    say("moves: frames by name", ask<Frame *>("D3DXFrameFind", root, "leg") == root->below->beside && !ask<Frame *>("D3DXFrameFind", root, "head") && ask<u32>("D3DXFrameNumNamedMatrices", root) == 3);
    Vector centre = {};
    float radius = 0;
    say("moves: a ball around all", ask("D3DXFrameCalculateBoundingSphere", root, &centre, &radius) == FINE && about(centre.x, 11.5f, 0.3f) && about(centre.y, 1.5f, 0.3f) && radius > 1.9f && radius < 2.6f);

    saved = 0;
    say("moves: into a file", ask("D3DXSaveMeshHierarchyToFileA", "moves.x", 1u, root, controller, &saver) == FINE && saved == 6);
    played(controller, root);
    drop(controller), controller = nullptr;
    extra.own = 77;
    say("moves: one more frame", ask("D3DXFrameAppendChild", root, &extra) == FINE && root->below->beside->beside == &extra && !extra.beside);
    say("moves: all of it goes", ask("D3DXFrameDestroy", root, &memory) == FINE && frames_gone == 4 && meshes_gone == 2);

    say("moves: back from the file", load(device, &memory, &loader, nullptr, 0, &root, &controller) == FINE && controller && model_is_there(root) && heard == 321);
    if (controller) {
        call<13>(controller, 0.5, (void *)nullptr);
        say("moves: and it moves as before", call<10, u32>(controller) == 2 && at(*root->below, 5, 0, 0) && about(number(root->below->place, 0, 1), 1.41421f));
        drop(controller), ask("D3DXFrameDestroy", root, &memory);
    }
    memory.refuse = 3, root = &extra, controller = device;
    say("moves: a program that has no more room", load(device, &memory, nullptr, MODEL, size, &root, &controller) == (int)0x8007000e && !root && !controller && frames_gone == 2 && meshes_gone == 2);
    memory.refuse = 0;
    static const char PLAIN[] = "xof 0302txt 0032 Mesh { 3; 0;0;0;, 0;1;0;, 1;0;0;; 1; 3;0,1,2;; }";
    say("moves: a mesh without a frame gets one", load(device, &memory, nullptr, PLAIN, sizeof PLAIN - 1, &root, &controller) == FINE && root && !root->name && root->mesh && !root->below && !controller);
    ask("D3DXFrameDestroy", root, &memory);
    keys();
}
} // namespace moves
