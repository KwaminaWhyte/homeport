/* D3DXSaveMeshHierarchyToFile: written for the kit from Microsoft's D3DX reference. */
#include "frames.h"
#include "x_data.h"
#include "../window/kit.h"

#include <algorithm>
#include <cmath>
#include <deque>

using kit_frames::Container;
using kit_frames::Frame;
using kit_frames::pointer_at;
using kit_frames::width;

namespace {

using One = std::shared_ptr<xfile::Object>;

/* A container's materials and effects with pointers of the kit's own width. */
struct Looks {
    std::vector<D3DXMATERIAL> materials;
    std::vector<D3DXEFFECTINSTANCE> effects;
    std::deque<std::vector<D3DXEFFECTDEFAULT>> defaults;
    explicit Looks(Container from)
    {
        const size_t w = width(), material = (sizeof(D3DMATERIAL9) + w - 1) / w * w; /* where the name is */
        for (DWORD i = 0; from.materials() && i < from.count(); ++i) {
            const BYTE *at = from.materials() + i * (material + w);
            D3DXMATERIAL one = {};
            std::memcpy(&one.MatD3D, at, sizeof one.MatD3D), one.pTextureFilename = static_cast<char *>(pointer_at(at + material));
            materials.push_back(one);
        }
        for (DWORD i = 0; from.effects() && i < from.count(); ++i) {
            const BYTE *at = from.effects() + i * 3 * w, *inner = static_cast<const BYTE *>(pointer_at(at + 2 * w));
            std::vector<D3DXEFFECTDEFAULT> &values = defaults.emplace_back();
            for (DWORD d = 0; inner && d < *reinterpret_cast<const DWORD *>(at + w); ++d) {
                const BYTE *value = inner + d * (2 * w + 8);
                const auto *words = reinterpret_cast<const DWORD *>(value + w);
                values.push_back({static_cast<char *>(pointer_at(value)), static_cast<D3DXEFFECTDEFAULTTYPE>(words[0]), words[1], pointer_at(value + w + 8)});
            }
            effects.push_back({static_cast<char *>(pointer_at(at)), static_cast<DWORD>(values.size()), values.data()});
        }
    }
};

struct Saving {
    ID3DXFileSaveObject *file;
    ID3DXSaveUserData *user;

    HRESULT mesh(Container from, const One &frame)
    {
        ID3DXMesh *mesh = from.mesh();
        if (!mesh) return D3D_OK;
        const Looks looks(from);
        One object;
        DWORD *numbers = nullptr;
        HRESULT hr = mesh->LockAttributeBuffer(D3DLOCK_READONLY, &numbers);
        if (FAILED(hr)) return hr;
        hr = kit_x::object_of(mesh, numbers, from.adjacency(), looks.materials.empty() ? nullptr : looks.materials.data(), looks.effects.empty() ? nullptr : looks.effects.data(), from.count(),
                              from.skin(), from.name() ? from.name() : "", object);
        mesh->UnlockAttributeBuffer();
        if (FAILED(hr)) return hr;
        frame->children.emplace_back(object);
        if (!user) return hr;
        ID3DXFileSaveData *data = kit_x::save_data(file, object);
        hr = user->AddMeshChildData(from.place(), file, data);
        return data->Release(), hr;
    }
    HRESULT frame(Frame from, One &object)
    {
        object = kit_x::make("Frame", from.name() ? from.name() : "");
        const One matrix = kit_x::make("FrameTransformMatrix");
        xfile::put(*matrix, from.matrix(), sizeof(D3DXMATRIX)), object->children.emplace_back(matrix);
        for (Container one = from.container(); one; one = one.next()) if (HRESULT hr = mesh(one, object); FAILED(hr)) return hr;
        for (Frame child = from.child(); child; child = child.sibling()) {
            One inner;
            if (HRESULT hr = frame(child, inner); FAILED(hr)) return hr;
            object->children.emplace_back(inner);
        }
        if (!user) return D3D_OK;
        ID3DXFileSaveData *data = kit_x::save_data(file, object);
        const HRESULT hr = user->AddFrameChildData(from.place(), file, data);
        return data->Release(), hr;
    }

    template <class Key, size_t N> static void keys(const One &animation, DWORD type, const std::vector<Key> &all, double scale, const float (&order)[N])
    {
        if (all.empty()) return;
        const One to = kit_x::make("AnimationKey");
        xfile::put(*to, type), xfile::put(*to, static_cast<uint32_t>(all.size()));
        for (const Key &key : all) {
            xfile::put(*to, static_cast<uint32_t>(std::max<double>(0, std::round(static_cast<double>(key.Time) * scale)))), xfile::put(*to, static_cast<uint32_t>(N));
            const auto *values = reinterpret_cast<const float *>(&key.Value);
            for (float place : order) xfile::put(*to, values[static_cast<int>(place)]);
        }
        animation->children.emplace_back(to);
    }
    static void moves(ID3DXKeyframedAnimationSet *set, double ticks, const One &object)
    {
        const double scale = ticks / set->GetSourceTicksPerSecond();
        for (UINT i = 0; i < set->GetNumAnimations(); ++i) {
            const char *name = nullptr;
            if (FAILED(set->GetAnimationNameByIndex(i, &name)) || !name) continue;
            const One one = kit_x::make("Animation");
            one->children.emplace_back(xfile::Reference{name, xfile::NO_ID});
            std::vector<D3DXKEY_VECTOR3> scales(set->GetNumScaleKeys(i)), translations(set->GetNumTranslationKeys(i));
            std::vector<D3DXKEY_QUATERNION> rotations(set->GetNumRotationKeys(i));
            if (!scales.empty()) set->GetScaleKeys(i, scales.data());
            if (!rotations.empty()) set->GetRotationKeys(i, rotations.data());
            if (!translations.empty()) set->GetTranslationKeys(i, translations.data());
            keys(one, 0, rotations, scale, {3, 0, 1, 2}), keys(one, 1, scales, scale, {0, 1, 2}), keys(one, 2, translations, scale, {0, 1, 2});
            object->children.emplace_back(one);
        }
    }
    void controller(ID3DXAnimationController *from)
    {
        double ticks = 0;
        for (UINT i = 0; i < from->GetNumAnimationSets(); ++i) {
            ID3DXAnimationSet *set = nullptr;
            ID3DXKeyframedAnimationSet *keyed = nullptr;
            if (FAILED(from->GetAnimationSet(i, &set))) continue;
            if (SUCCEEDED(set->QueryInterface(IID_ID3DXKeyframedAnimationSet, reinterpret_cast<void **>(&keyed)))) {
                if (ticks <= 0) { /* the file has one number for all its sets, and it is a whole one */
                    ticks = std::max<double>(1, std::round(keyed->GetSourceTicksPerSecond()));
                    const One rate = kit_x::make("AnimTicksPerSecond");
                    xfile::put(*rate, static_cast<uint32_t>(ticks)), kit_x::put_on_top(file, rate);
                }
                const One object = kit_x::make("AnimationSet", set->GetName() ? set->GetName() : "");
                moves(keyed, ticks, object), kit_x::put_on_top(file, object), keyed->Release();
            } else kit_trace("d3dx", "an animation set without keys that can be asked for is not saved");
            set->Release();
        }
    }
    HRESULT all(Frame root, ID3DXAnimationController *from)
    {
        HRESULT hr = D3D_OK;
        if (user && (FAILED(hr = user->SaveTemplates(file)) || FAILED(hr = user->AddTopLevelDataObjectsPre(file)))) return hr;
        for (; root; root = root.sibling()) {
            One object;
            if (FAILED(hr = frame(root, object))) return hr;
            kit_x::put_on_top(file, object);
        }
        if (from) controller(from);
        if (user && FAILED(hr = user->AddTopLevelDataObjectsPost(file))) return hr;
        return file->Save();
    }
};

HRESULT save(const void *name, D3DXF_FILESAVEOPTIONS kind, DWORD format, const D3DXFRAME *root, ID3DXAnimationController *controller, ID3DXSaveUserData *user)
{
    if (!name || !root || format > (D3DXF_FILEFORMAT_TEXT | D3DXF_FILEFORMAT_COMPRESSED)) return D3DERR_INVALIDCALL;
    ID3DXFile *api = kit_x::file_api();
    ID3DXFileSaveObject *file = nullptr;
    HRESULT hr = user ? user->RegisterTemplates(api) : D3D_OK;
    if (SUCCEEDED(hr)) hr = api->CreateSaveObject(name, kind, format, &file);
    if (SUCCEEDED(hr)) hr = Saving{file, user}.all(Frame(root), controller), file->Release();
    return api->Release(), hr;
}

} // namespace

extern "C" HRESULT WINAPI D3DXSaveMeshHierarchyToFileA(LPCSTR file, DWORD format, const D3DXFRAME *root, LPD3DXANIMATIONCONTROLLER controller, LPD3DXSAVEUSERDATA saver)
{
    return save(file, D3DXF_FILESAVE_TOFILE, format, root, controller, saver);
}
extern "C" HRESULT WINAPI D3DXSaveMeshHierarchyToFileW(LPCWSTR file, DWORD format, const D3DXFRAME *root, LPD3DXANIMATIONCONTROLLER controller, LPD3DXSAVEUSERDATA saver)
{
    return save(file, D3DXF_FILESAVE_TOWFILE, format, root, controller, saver);
}
