/* D3DXLoadMeshHierarchyFromX and what D3DX does with frames: written for the kit from Microsoft's D3DX reference. */
#include "frames.h"
#include "x_data.h"
#include "../window/kit.h"

#include <algorithm>
#include <map>

using kit_frames::Container;
using kit_frames::Frame;
using xfile::Object;

namespace {

HRESULT destroy(Frame frame, ID3DXAllocateHierarchy *memory)
{
    HRESULT worst = D3D_OK;
    const auto keep = [&](HRESULT hr) { if (FAILED(hr) && SUCCEEDED(worst)) worst = hr; };
    for (Frame child = frame.child(); child;) {
        const Frame next = child.sibling();
        keep(destroy(child, memory)), child = next;
    }
    for (Container one = frame.container(); one;) {
        const Container next = one.next();
        keep(memory->DestroyMeshContainer(const_cast<D3DXMESHCONTAINER *>(one.place()))), one = next;
    }
    keep(memory->DestroyFrame(frame.place()));
    return worst;
}

/* What a file says of one frame's movement. */
struct Movement {
    std::vector<D3DXKEY_VECTOR3> scale, translation;
    std::vector<D3DXKEY_QUATERNION> rotation;
};

struct Loader {
    std::shared_ptr<kit_x::Source> source;
    DWORD options;
    IDirect3DDevice9 *device;
    ID3DXAllocateHierarchy *memory;
    ID3DXLoadUserData *user;
    std::vector<const Object *> sets;
    DWORD ticks = 4800; /* what Microsoft's reference gives a file that does not say it */

    template <class Tell> HRESULT tell(const Object &object, const Tell &call)
    {
        if (!user) return D3D_OK;
        ID3DXFileData *data = kit_x::data_of(source, &object);
        const HRESULT hr = call(data);
        return data->Release(), hr;
    }
    static const char *name_of(const Object &object) { return object.name.empty() ? nullptr : object.name.c_str(); }

    HRESULT container(const Object &object, void *&out)
    {
        kit_x::Mesh mesh;
        HRESULT hr = kit_x::mesh_from(source->file, object, mesh);
        if (FAILED(hr) || !mesh.data.faces()) return hr;
        ID3DXBuffer *adjacency = nullptr, *materials = nullptr, *effects = nullptr;
        DWORD count = 0;
        ID3DXSkinInfo *skin = nullptr;
        D3DXMESHDATA data = {D3DXMESHTYPE_MESH, {nullptr}};
        if (FAILED(hr = kit_x::give(mesh, options, device, &adjacency, &materials, &effects, &count, &skin, &data.pMesh))) return hr;
        const auto start = [](ID3DXBuffer *buffer) { return buffer ? buffer->GetBufferPointer() : nullptr; };
        D3DXMESHCONTAINER *made = nullptr;
        hr = memory->CreateMeshContainer(name_of(object), &data, static_cast<D3DXMATERIAL *>(start(materials)), static_cast<D3DXEFFECTINSTANCE *>(start(effects)), count,
                                         static_cast<DWORD *>(start(adjacency)), skin, &made);
        IUnknown *const all[] = {adjacency, materials, effects, skin, data.pMesh};
        for (IUnknown *one : all) if (one) one->Release();
        if (FAILED(hr) || !made) return hr;
        out = made;
        for (const xfile::Child &child : object.children) {
            const Object *one = kit_x::target(source->file, child);
            if (!one || known(*one)) continue;
            if (FAILED(hr = tell(*one, [&](ID3DXFileData *at) { return user->LoadMeshChildData(made, at); }))) return hr;
        }
        return D3D_OK;
    }
    static bool known(const Object &object)
    {
        static const auto &ids = *new std::vector<xfile::Id>([] {
            std::vector<xfile::Id> all;
            for (const auto &[name, type] : kit_x::known_templates()) all.push_back(type->id);
            return all;
        }());
        return std::find(ids.begin(), ids.end(), object.type->id) != ids.end();
    }

    /* What was made stays in `out` after a failure too, for whoever destroys it. */
    HRESULT frame(const Object *object, const std::vector<const Object *> &meshes, int depth, void *&out)
    {
        if (depth > 1000) return D3DXERR_INVALIDDATA; /* one that is in itself */
        D3DXFRAME *made = nullptr;
        HRESULT hr = memory->CreateFrame(object ? name_of(*object) : nullptr, &made);
        if (FAILED(hr)) return hr;
        if (!made) return E_OUTOFMEMORY;
        out = made;
        Frame frame(made);
        D3DXMatrixIdentity(frame.matrix());
        frame.set_container(nullptr), frame.set_sibling(nullptr), frame.set_child(nullptr);
        Container last_mesh(nullptr);
        Frame last_child(nullptr);
        const auto add_mesh = [&](const Object &mesh) {
            void *one = nullptr;
            const HRESULT result = container(mesh, one);
            if (!one) return result;
            if (last_mesh) last_mesh.set_next(one);
            else frame.set_container(one);
            last_mesh = Container(one), last_mesh.set_next(nullptr);
            return result;
        };
        for (const Object *mesh : meshes) if (FAILED(hr = add_mesh(*mesh))) return hr;
        if (!object) return D3D_OK;
        for (const xfile::Child &child : object->children) {
            const Object *one = kit_x::target(source->file, child);
            if (!one) continue;
            if (kit_x::is(*one, "FrameTransformMatrix")) *frame.matrix() = kit_x::Data(*one).next<D3DXMATRIX>();
            else if (kit_x::is(*one, "Mesh")) hr = add_mesh(*one);
            else if (kit_x::is(*one, "Frame")) {
                void *inner = nullptr;
                hr = this->frame(one, {}, depth + 1, inner);
                if (inner && last_child) last_child.set_sibling(inner);
                else if (inner) frame.set_child(inner);
                if (inner) last_child = Frame(inner);
            } else hr = tell(*one, [&](ID3DXFileData *at) { return user->LoadFrameChildData(made, at); });
            if (FAILED(hr)) return hr;
        }
        return D3D_OK;
    }

    bool read_keys(const Object &object, Movement &to)
    {
        kit_x::Data data(object);
        const DWORD type = data.next<DWORD>(), count = data.next<DWORD>();
        if (!data.has(count, 8)) return false;
        for (DWORD i = 0; i < count; ++i) {
            const auto time = static_cast<float>(data.next<DWORD>());
            const DWORD n = data.next<DWORD>();
            if (!data.has(n, 4)) return false;
            std::vector<float> v(n);
            for (float &value : v) value = data.next<float>();
            if (type == 0 && n == 4) to.rotation.push_back({time, {v[1], v[2], v[3], v[0]}}); /* w comes first in the file */
            else if (type == 1 && n == 3) to.scale.push_back({time, D3DXVECTOR3{v[0], v[1], v[2]}});
            else if (type == 2 && n == 3) to.translation.push_back({time, D3DXVECTOR3{v[0], v[1], v[2]}});
            else if ((type == 3 || type == 4) && n == 16) { /* the reference says 3, and exporters write 4 */
                D3DXMATRIX whole;
                std::copy(v.begin(), v.end(), &whole.m[0][0]);
                D3DXKEY_VECTOR3 scale = {time, {}}, translation = {time, {}};
                D3DXKEY_QUATERNION rotation = {time, {}};
                if (FAILED(D3DXMatrixDecompose(&scale.Value, &rotation.Value, &translation.Value, &whole))) return false;
                to.scale.push_back(scale), to.rotation.push_back(rotation), to.translation.push_back(translation);
            } else return false;
        }
        return data.good;
    }
    /* Parts of a movement for which the file has no keys stay as the frame has them. */
    void complete(Movement &movement, const std::string &name, const D3DXFRAME *root)
    {
        D3DXMATRIX place;
        D3DXVECTOR3 scale, translation;
        D3DXQUATERNION rotation;
        if (const D3DXFRAME *frame = D3DXFrameFind(root, name.c_str())) place = *Frame(frame).matrix();
        else return;
        if (FAILED(D3DXMatrixDecompose(&scale, &rotation, &translation, &place))) return;
        if (movement.scale.empty()) movement.scale.push_back({0, scale});
        if (movement.rotation.empty()) movement.rotation.push_back({0, rotation});
        if (movement.translation.empty()) movement.translation.push_back({0, translation});
    }
    HRESULT animations(const Object &object, const D3DXFRAME *root, ID3DXAnimationController *to)
    {
        std::vector<std::pair<std::string, Movement>> all;
        for (const xfile::Child &child : object.children) {
            const Object *one = kit_x::target(source->file, child);
            if (!one || !kit_x::is(*one, "Animation")) continue;
            std::string name;
            Movement movement;
            for (const xfile::Child &inner : one->children) {
                const auto *reference = std::get_if<xfile::Reference>(&inner);
                const Object *part = kit_x::target(source->file, inner);
                if (part && kit_x::is(*part, "AnimationKey")) {
                    if (!read_keys(*part, movement)) return D3DXERR_INVALIDDATA;
                } else if (part && kit_x::is(*part, "Frame")) name = part->name;
                else if (!part && reference) name = reference->name;
            }
            if (name.empty()) continue;
            complete(movement, name, root), all.push_back({name, std::move(movement)});
        }
        ID3DXKeyframedAnimationSet *set = nullptr;
        HRESULT hr = D3DXCreateKeyframedAnimationSet(object.name.c_str(), ticks, D3DXPLAY_LOOP, std::max<UINT>(1, static_cast<UINT>(all.size())), 0, nullptr, &set);
        if (FAILED(hr)) return hr;
        for (const auto &[name, m] : all) {
            const auto size = [](const auto &keys) { return static_cast<UINT>(keys.size()); };
            if (FAILED(set->RegisterAnimationSRTKeys(name.c_str(), size(m.scale), size(m.rotation), size(m.translation), m.scale.data(), m.rotation.data(), m.translation.data(), nullptr)))
                kit_trace("d3dx", "%s is moved twice by one animation set: the first counts", name.c_str());
        }
        hr = to->RegisterAnimationSet(set);
        return set->Release(), hr;
    }

    HRESULT load(D3DXFRAME **root, ID3DXAnimationController **controller)
    {
        Object *object = nullptr;
        xfile::Problem problem = xfile::FINE;
        const Object *first = nullptr;
        std::vector<const Object *> meshes, others;
        for (size_t i = 0; !(problem = source->file.at(i, &object)); ++i) {
            if (kit_x::is(*object, "Frame")) {
                if (first) kit_trace("d3dx", "only the first hierarchy of frames in a .x file is loaded, not %s", object->name.c_str());
                else first = object;
            } else if (kit_x::is(*object, "Mesh")) meshes.push_back(object);
            else if (kit_x::is(*object, "AnimationSet")) sets.push_back(object);
            else if (kit_x::is(*object, "AnimTicksPerSecond")) ticks = std::max<DWORD>(1, kit_x::Data(*object).next<DWORD>());
            else if (kit_x::is(*object, "CompressedAnimationSet")) kit_trace("d3dx", "a compressed animation set in a .x file is left out: its form is Microsoft's own");
            else others.push_back(object);
        }
        if (problem != xfile::NO_MORE_OBJECTS) return code(problem);
        if (!first && meshes.empty()) return D3DXERR_LOADEDMESHASNODATA;
        void *made = nullptr;
        ID3DXAnimationController *moves = nullptr;
        /* Meshes that are in no frame get one, or go into the first. */
        HRESULT hr = frame(first, meshes, 0, made);
        for (size_t i = 0; SUCCEEDED(hr) && i < others.size(); ++i) hr = tell(*others[i], [&](ID3DXFileData *at) { return user->LoadTopLevelData(at); });
        auto *top = static_cast<D3DXFRAME *>(made);
        if (SUCCEEDED(hr) && controller && !sets.empty()) hr = control(top, &moves);
        if (SUCCEEDED(hr)) {
            *root = top;
            if (controller) *controller = moves;
            return D3D_OK;
        }
        if (moves) moves->Release();
        if (top) D3DXFrameDestroy(top, memory);
        return hr;
    }
    HRESULT control(D3DXFRAME *root, ID3DXAnimationController **out)
    {
        /* The reference speaks of "default tracks and events" and gives no numbers. */
        HRESULT hr = D3DXCreateAnimationController(std::max<UINT>(1, D3DXFrameNumNamedMatrices(root)), static_cast<UINT>(sets.size()), 2, 30, out);
        if (SUCCEEDED(hr)) hr = D3DXFrameRegisterNamedMatrices(root, *out);
        for (size_t i = 0; SUCCEEDED(hr) && i < sets.size(); ++i) hr = animations(*sets[i], root, *out);
        ID3DXAnimationSet *first = nullptr;
        if (FAILED(hr) || FAILED(hr = (*out)->GetAnimationSet(0, &first))) return hr;
        hr = (*out)->SetTrackAnimationSet(0, first);
        return first->Release(), hr;
    }

private:
    static HRESULT code(xfile::Problem problem) { return kit_x::code(problem); }
};

HRESULT load(std::vector<uint8_t> bytes, DWORD options, IDirect3DDevice9 *device, ID3DXAllocateHierarchy *memory, ID3DXLoadUserData *user, D3DXFRAME **root, ID3DXAnimationController **controller)
{
    std::shared_ptr<kit_x::Source> source;
    const HRESULT hr = kit_x::open(kit_x::known_templates(), std::move(bytes), source);
    return FAILED(hr) ? hr : Loader{source, options, device, memory, user, {}}.load(root, controller);
}
bool ready(const void *from, IDirect3DDevice9 *device, ID3DXAllocateHierarchy *memory, D3DXFRAME **root, ID3DXAnimationController **controller)
{
    if (root) *root = nullptr;
    if (controller) *controller = nullptr;
    return from && device && memory && root;
}
template <class C> HRESULT load_file(const C *file, DWORD options, IDirect3DDevice9 *device, ID3DXAllocateHierarchy *memory, ID3DXLoadUserData *user, D3DXFRAME **root,
                                     ID3DXAnimationController **controller)
{
    if (!ready(file, device, memory, root, controller)) return D3DERR_INVALIDCALL;
    std::vector<uint8_t> bytes;
    const HRESULT hr = kit_x::read_file(file, bytes);
    return FAILED(hr) ? hr : load(std::move(bytes), options, device, memory, user, root, controller);
}

} // namespace

extern "C" {

HRESULT WINAPI D3DXLoadMeshHierarchyFromXA(LPCSTR file, DWORD options, LPDIRECT3DDEVICE9 device, LPD3DXALLOCATEHIERARCHY memory, LPD3DXLOADUSERDATA loader, LPD3DXFRAME *root,
                                           LPD3DXANIMATIONCONTROLLER *controller)
{
    return load_file(file, options, device, memory, loader, root, controller);
}
HRESULT WINAPI D3DXLoadMeshHierarchyFromXW(LPCWSTR file, DWORD options, LPDIRECT3DDEVICE9 device, LPD3DXALLOCATEHIERARCHY memory, LPD3DXLOADUSERDATA loader, LPD3DXFRAME *root,
                                           LPD3DXANIMATIONCONTROLLER *controller)
{
    return load_file(file, options, device, memory, loader, root, controller);
}
HRESULT WINAPI D3DXLoadMeshHierarchyFromXInMemory(LPCVOID data, DWORD size, DWORD options, LPDIRECT3DDEVICE9 device, LPD3DXALLOCATEHIERARCHY memory, LPD3DXLOADUSERDATA loader,
                                                  LPD3DXFRAME *root, LPD3DXANIMATIONCONTROLLER *controller)
{
    const auto *bytes = static_cast<const uint8_t *>(data);
    if (!ready(data, device, memory, root, controller) || !size) return D3DERR_INVALIDCALL;
    return load({bytes, bytes + size}, options, device, memory, loader, root, controller);
}

HRESULT WINAPI D3DXFrameDestroy(LPD3DXFRAME root, LPD3DXALLOCATEHIERARCHY memory) { return root && memory ? destroy(Frame(root), memory) : D3DERR_INVALIDCALL; }
HRESULT WINAPI D3DXFrameAppendChild(LPD3DXFRAME parent, const D3DXFRAME *child)
{
    if (!parent || !child) return D3DERR_INVALIDCALL;
    Frame last = Frame(parent).child();
    if (!last) return Frame(parent).set_child(child), D3D_OK;
    while (last.sibling()) last = last.sibling();
    return last.set_sibling(child), D3D_OK;
}
LPD3DXFRAME WINAPI D3DXFrameFind(const D3DXFRAME *root, LPCSTR name)
{
    D3DXFRAME *found = nullptr;
    kit_frames::each(root, [&](Frame frame, const D3DXMATRIX &) {
        const char *own = frame.name();
        if (own && name ? !std::strcmp(own, name) : own == name) found = frame.place();
        return !found;
    });
    return found;
}
HRESULT WINAPI D3DXFrameRegisterNamedMatrices(LPD3DXFRAME root, LPD3DXANIMATIONCONTROLLER controller)
{
    if (!root || !controller) return D3DERR_INVALIDCALL;
    HRESULT hr = D3D_OK;
    kit_frames::each(root, [&](Frame frame, const D3DXMATRIX &) {
        return !frame.name() || SUCCEEDED(hr = controller->RegisterAnimationOutput(frame.name(), frame.matrix(), nullptr, nullptr, nullptr));
    });
    return hr;
}
UINT WINAPI D3DXFrameNumNamedMatrices(const D3DXFRAME *root)
{
    UINT count = 0;
    kit_frames::each(root, [&](Frame frame, const D3DXMATRIX &) { return count += frame.name() != nullptr, true; });
    return count;
}
HRESULT WINAPI D3DXFrameCalculateBoundingSphere(const D3DXFRAME *root, D3DXVECTOR3 *centre, FLOAT *radius)
{
    if (!root || !centre || !radius) return D3DERR_INVALIDCALL;
    HRESULT hr = D3D_OK;
    std::vector<D3DXVECTOR3> all;
    kit_frames::each(root, [&](Frame frame, const D3DXMATRIX &whole) {
        for (Container one = frame.container(); one; one = one.next()) {
            ID3DXMesh *mesh = one.mesh();
            if (!mesh) continue;
            kit_mesh::Data data;
            if (FAILED(hr = kit_mesh::read(mesh, data))) return false;
            const D3DVERTEXELEMENT9 *position = kit_mesh::find_position(data.layout);
            for (size_t i = 0; position && i < data.count(); ++i) {
                const kit_mesh::Four at = kit_mesh::read_element(data.vertex(i), *position);
                D3DXVECTOR3 v = {at.v[0], at.v[1], at.v[2]};
                all.push_back(*D3DXVec3TransformCoord(&v, &v, &whole));
            }
        }
        return true;
    });
    if (FAILED(hr)) return hr;
    if (all.empty()) return *centre = D3DXVECTOR3{0, 0, 0}, *radius = 0, D3D_OK;
    return D3DXComputeBoundingSphere(all.data(), static_cast<DWORD>(all.size()), sizeof all[0], centre, radius);
}

} // extern "C"
