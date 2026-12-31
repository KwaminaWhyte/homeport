/* ID3DXKeyframedAnimationSet and ID3DXCompressedAnimationSet: written for the kit from Microsoft's D3DX reference. The times of keys are in ticks,
 * positions in seconds. How Microsoft packs a compressed set is not told: what Compress gives here is the kit's own, with all keys whole. */
#include "counted.h"
#include "memory.h"
#include "../d3d9/d3dx_math.h"
#include "../window/kit.h"

#include <algorithm>
#include <cmath>
#include <memory>

extern "C" {
extern const GUID IID_ID3DXAnimationSet = {0x698cfb3f, 0x9289, 0x4d95, {0x9a, 0x57, 0x33, 0xa9, 0x4b, 0x5a, 0x65, 0xf9}};
extern const GUID IID_ID3DXKeyframedAnimationSet = {0xfa4e8e3a, 0x9786, 0x407d, {0x8b, 0x4c, 0x59, 0x95, 0x89, 0x37, 0x64, 0xaf}};
extern const GUID IID_ID3DXCompressedAnimationSet = {0x6cc2480d, 0x3808, 0x4739, {0x9f, 0x88, 0xde, 0x49, 0xfa, 0xcd, 0x8d, 0x4c}};
}

namespace {

using kit_x::Counted;

/* A text that the program may look at. */
class Shown {
public:
    explicit Shown(const char *text) : block_(text ? std::make_shared<KitD3dxBlock>(std::strlen(text) + 1) : nullptr)
    {
        if (block_ && block_->data()) std::strcpy(reinterpret_cast<char *>(block_->data()), text);
    }
    const char *get() const { return block_ ? reinterpret_cast<const char *>(block_->data()) : nullptr; }

private:
    std::shared_ptr<KitD3dxBlock> block_;
};
using Vectors = std::vector<D3DXKEY_VECTOR3>;
using Turns = std::vector<D3DXKEY_QUATERNION>;
struct Animation {
    Shown name = Shown(nullptr);
    bool there = false;
    Vectors scale, translation;
    Turns rotation;
};

/* The keys around a time, and how far it is from the first to the second. */
template <class Key> bool around(const std::vector<Key> &keys, double tick, const Key *&a, const Key *&b, float &part)
{
    if (keys.empty()) return false;
    const auto after = std::upper_bound(keys.begin(), keys.end(), tick, [](double t, const Key &key) { return t < static_cast<double>(key.Time); });
    b = after == keys.end() ? &keys.back() : &*after;
    a = after == keys.begin() ? b : &*(after - 1);
    const double length = static_cast<double>(b->Time) - static_cast<double>(a->Time);
    part = length > 0 ? static_cast<float>((tick - static_cast<double>(a->Time)) / length) : 0;
    return true;
}
D3DXVECTOR3 vector_at(const Vectors &keys, double tick, D3DXVECTOR3 value)
{
    const D3DXKEY_VECTOR3 *a = nullptr, *b = nullptr;
    float part = 0;
    if (around(keys, tick, a, b, part)) D3DXVec3Lerp(&value, &a->Value, &b->Value, part);
    return value;
}

/* What both kinds of sets do. */
template <class I> struct Set : Counted<I> {
    const Shown name;
    const double ticks;
    const D3DXPLAYBACK_TYPE playback;
    std::vector<Animation> animations;
    std::vector<D3DXKEY_CALLBACK> callbacks;

    Set(const GUID &iid, const char *name, double ticks, D3DXPLAYBACK_TYPE playback, UINT count, const D3DXKEY_CALLBACK *keys)
        : Counted<I>(iid), name(name), ticks(ticks), playback(playback)
    {
        if (count) callbacks.assign(keys, keys + count);
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID wanted, void **out) override
    {
        return Counted<I>::QueryInterface(std::memcmp(&wanted, &IID_ID3DXAnimationSet, sizeof wanted) ? wanted : IID_IUnknown, out);
    }
    LPCSTR STDMETHODCALLTYPE GetName() override { return name.get(); }
    double STDMETHODCALLTYPE GetPeriod() override
    {
        float last = 0;
        const auto look = [&](const auto &keys) { if (!keys.empty()) last = std::max<float>(last, keys.back().Time); };
        for (const Animation &one : animations) look(one.scale), look(one.rotation), look(one.translation);
        return static_cast<double>(last) / ticks;
    }
    double STDMETHODCALLTYPE GetPeriodicPosition(double position) override
    {
        const double period = GetPeriod();
        if (period <= 0) return 0;
        if (playback == D3DXPLAY_ONCE) return std::clamp(position, 0.0, period);
        const double whole = playback == D3DXPLAY_PINGPONG ? 2 * period : period;
        double in = std::fmod(position, whole);
        if (in < 0) in += whole;
        return in > period ? whole - in : in;
    }
    UINT STDMETHODCALLTYPE GetNumAnimations() override { return static_cast<UINT>(animations.size()); }
    HRESULT STDMETHODCALLTYPE GetAnimationNameByIndex(UINT index, LPCSTR *out) override
    {
        if (!out || index >= animations.size()) return D3DERR_INVALIDCALL;
        return *out = animations[index].name.get(), animations[index].there ? D3D_OK : D3DERR_NOTFOUND;
    }
    HRESULT STDMETHODCALLTYPE GetAnimationIndexByName(LPCSTR wanted, UINT *out) override
    {
        if (!wanted || !out) return D3DERR_INVALIDCALL;
        for (size_t i = 0; i < animations.size(); ++i)
            if (animations[i].there && animations[i].name.get() && !std::strcmp(animations[i].name.get(), wanted)) return *out = static_cast<UINT>(i), D3D_OK;
        return D3DERR_NOTFOUND;
    }
    HRESULT STDMETHODCALLTYPE GetSRT(double position, UINT animation, D3DXVECTOR3 *scale, D3DXQUATERNION *rotation, D3DXVECTOR3 *translation) override
    {
        if (animation >= animations.size() || !animations[animation].there) return D3DERR_INVALIDCALL;
        const Animation &one = animations[animation];
        const double tick = position * ticks;
        if (scale) *scale = vector_at(one.scale, tick, D3DXVECTOR3{1, 1, 1});
        if (translation) *translation = vector_at(one.translation, tick, D3DXVECTOR3{0, 0, 0});
        const D3DXKEY_QUATERNION *a = nullptr, *b = nullptr;
        float part = 0;
        if (!rotation) return D3D_OK;
        if (around(one.rotation, tick, a, b, part)) D3DXQuaternionSlerp(rotation, &a->Value, &b->Value, part);
        else *rotation = D3DXQUATERNION{0, 0, 0, 1};
        return D3D_OK;
    }
    /* The next callback from a position that need not be within the period, as a track's position is not. */
    HRESULT STDMETHODCALLTYPE GetCallback(double position, DWORD flags, double *at, LPVOID *data) override
    {
        if (flags & ~static_cast<DWORD>(D3DXCALLBACK_SEARCH_EXCLUDING_INITIAL_POSITION | D3DXCALLBACK_SEARCH_BEHIND_INITIAL_POSITION)) return D3DERR_INVALIDCALL;
        const bool behind = flags & D3DXCALLBACK_SEARCH_BEHIND_INITIAL_POSITION, excluding = flags & D3DXCALLBACK_SEARCH_EXCLUDING_INITIAL_POSITION;
        const double period = GetPeriod(), whole = playback == D3DXPLAY_ONCE || period <= 0 ? 0 : playback == D3DXPLAY_PINGPONG ? 2 * period : period;
        const D3DXKEY_CALLBACK *best = nullptr;
        double best_at = 0;
        const auto look = [&](const D3DXKEY_CALLBACK &key, double place) {
            if (behind ? place > position || (excluding && place >= position) : place < position || (excluding && place <= position)) return;
            if (!best || (behind ? place > best_at : place < best_at)) best = &key, best_at = place;
        };
        const double round = whole > 0 ? std::floor(position / whole) : 0;
        for (const D3DXKEY_CALLBACK &key : callbacks) {
            const double time = static_cast<double>(key.Time) / ticks;
            for (double k = whole > 0 ? round - 1 : 0; k <= (whole > 0 ? round + 1 : 0); ++k) {
                look(key, k * whole + time);
                if (playback == D3DXPLAY_PINGPONG && whole > 0) look(key, (k + 1) * whole - time);
            }
        }
        if (!best) return D3DERR_NOTFOUND;
        if (at) *at = best_at;
        if (data) *data = best->pCallbackData;
        return D3D_OK;
    }
    D3DXPLAYBACK_TYPE STDMETHODCALLTYPE GetPlaybackType() override { return playback; }
    double STDMETHODCALLTYPE GetSourceTicksPerSecond() override { return ticks; }
    UINT STDMETHODCALLTYPE GetNumCallbackKeys() override { return static_cast<UINT>(callbacks.size()); }
    HRESULT STDMETHODCALLTYPE GetCallbackKeys(LPD3DXKEY_CALLBACK out) override { return out ? (std::copy(callbacks.begin(), callbacks.end(), out), D3D_OK) : D3DERR_INVALIDCALL; }
};

/* The kit's packed form: a sign, the number of animations, and for each of them its name and its keys. */
constexpr DWORD SIGN = MAKEFOURCC('K', 'I', 'T', 'A');
struct Reader {
    const BYTE *at, *end;
    bool good = true;
    bool take(void *out, size_t size)
    {
        if (!good || static_cast<size_t>(end - at) < size) return good = false;
        if (size) std::memcpy(out, at, size);
        return at += size, true;
    }
    template <class Key> void keys(std::vector<Key> &out)
    {
        DWORD count = 0;
        if (!take(&count, sizeof count) || count > static_cast<size_t>(end - at) / sizeof(Key)) return void(good = false);
        out.resize(count), take(out.data(), count * sizeof(Key));
    }
};
bool unpack(ID3DXBuffer *data, std::vector<Animation> &out)
{
    const auto *start = static_cast<const BYTE *>(data->GetBufferPointer());
    Reader in = {start, start + data->GetBufferSize()};
    DWORD sign = 0, count = 0;
    if (!in.take(&sign, 4) || sign != SIGN || !in.take(&count, 4)) return false;
    for (DWORD i = 0; i < count && in.good; ++i) {
        Animation one;
        DWORD there = 0, length = 0;
        if (!in.take(&there, 4) || !in.take(&length, 4) || length > static_cast<size_t>(in.end - in.at)) return false;
        std::string name(length, 0);
        in.take(name.data(), length), in.keys(one.scale), in.keys(one.rotation), in.keys(one.translation);
        one.there = there, one.name = Shown(there ? name.c_str() : nullptr);
        out.push_back(std::move(one));
    }
    return in.good;
}

struct Keyframed final : Set<ID3DXKeyframedAnimationSet> {
    Keyframed(const char *name, double ticks, D3DXPLAYBACK_TYPE playback, UINT count, UINT callbacks, const D3DXKEY_CALLBACK *keys)
        : Set(IID_ID3DXKeyframedAnimationSet, name, ticks, playback, callbacks, keys)
    {
        animations.resize(count);
    }
    template <class Key> using Keys = std::vector<Key> Animation::*;
    template <class Key> std::vector<Key> *of(UINT animation, Keys<Key> which) { return animation < animations.size() && animations[animation].there ? &(animations[animation].*which) : nullptr; }
    template <class Key> UINT count(UINT animation, Keys<Key> which)
    {
        const auto *keys = of(animation, which);
        return keys ? static_cast<UINT>(keys->size()) : 0;
    }
    template <class Key> HRESULT all(UINT animation, Keys<Key> which, Key *out)
    {
        const auto *keys = of(animation, which);
        return keys && out ? (std::copy(keys->begin(), keys->end(), out), D3D_OK) : D3DERR_INVALIDCALL;
    }
    template <class Key> HRESULT get(UINT animation, UINT key, Keys<Key> which, Key *out)
    {
        const auto *keys = of(animation, which);
        return keys && out && key < keys->size() ? (*out = (*keys)[key], D3D_OK) : D3DERR_INVALIDCALL;
    }
    template <class Key> HRESULT set(UINT animation, UINT key, Keys<Key> which, const Key *value)
    {
        auto *keys = of(animation, which);
        return keys && value && key < keys->size() ? ((*keys)[key] = *value, D3D_OK) : D3DERR_INVALIDCALL;
    }
    template <class Key> HRESULT drop(UINT animation, UINT key, Keys<Key> which)
    {
        auto *keys = of(animation, which);
        return keys && key < keys->size() ? (keys->erase(keys->begin() + key), D3D_OK) : D3DERR_INVALIDCALL;
    }
#define KEYS(Name, K, member) \
    UINT STDMETHODCALLTYPE GetNum##Name##Keys(UINT animation) override { return count(animation, &Animation::member); } \
    HRESULT STDMETHODCALLTYPE Get##Name##Keys(UINT animation, K *out) override { return all(animation, &Animation::member, out); } \
    HRESULT STDMETHODCALLTYPE Get##Name##Key(UINT animation, UINT key, K *out) override { return get(animation, key, &Animation::member, out); } \
    HRESULT STDMETHODCALLTYPE Set##Name##Key(UINT animation, UINT key, K *value) override { return set<K>(animation, key, &Animation::member, value); } \
    HRESULT STDMETHODCALLTYPE Unregister##Name##Key(UINT animation, UINT key) override { return drop(animation, key, &Animation::member); }
    KEYS(Scale, D3DXKEY_VECTOR3, scale)
    KEYS(Rotation, D3DXKEY_QUATERNION, rotation)
    KEYS(Translation, D3DXKEY_VECTOR3, translation)
#undef KEYS
    HRESULT STDMETHODCALLTYPE GetCallbackKey(UINT key, LPD3DXKEY_CALLBACK out) override { return out && key < callbacks.size() ? (*out = callbacks[key], D3D_OK) : D3DERR_INVALIDCALL; }
    HRESULT STDMETHODCALLTYPE SetCallbackKey(UINT key, LPD3DXKEY_CALLBACK value) override { return value && key < callbacks.size() ? (callbacks[key] = *value, D3D_OK) : D3DERR_INVALIDCALL; }
    HRESULT STDMETHODCALLTYPE RegisterAnimationSRTKeys(LPCSTR called, UINT scales, UINT rotations, UINT translations, const D3DXKEY_VECTOR3 *scale, const D3DXKEY_QUATERNION *rotation,
                                                       const D3DXKEY_VECTOR3 *translation, DWORD *index) override
    {
        if (!called || (scales && !scale) || (rotations && !rotation) || (translations && !translation)) return D3DERR_INVALIDCALL;
        UINT same = 0;
        if (GetAnimationIndexByName(called, &same) == D3D_OK) return D3DERR_INVALIDCALL;
        const auto free = std::find_if(animations.begin(), animations.end(), [](const Animation &one) { return !one.there; });
        if (free == animations.end()) return D3DERR_INVALIDCALL;
        free->name = Shown(called), free->there = true;
        if (scales) free->scale.assign(scale, scale + scales);
        if (rotations) free->rotation.assign(rotation, rotation + rotations);
        if (translations) free->translation.assign(translation, translation + translations);
        if (index) *index = static_cast<DWORD>(free - animations.begin());
        return D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE Compress(DWORD flags, FLOAT lossiness, LPD3DXFRAME, LPD3DXBUFFER *data) override
    {
        if (!data) return D3DERR_INVALIDCALL;
        *data = nullptr;
        if (flags != D3DXCOMPRESS_DEFAULT || !(lossiness >= 0 && lossiness <= 1)) return D3DERR_INVALIDCALL;
        KitD3dxPacked out;
        const auto keys = [&](const auto &list) { out.put(static_cast<DWORD>(list.size())), out.put(list.data(), list.size() * sizeof list[0]); };
        out.put(SIGN), out.put(static_cast<DWORD>(animations.size()));
        for (const Animation &one : animations) {
            const char *text = one.name.get() ? one.name.get() : "";
            const size_t length = std::strlen(text);
            out.put(static_cast<DWORD>(one.there)), out.put(static_cast<DWORD>(length)), out.put(text, length), keys(one.scale), keys(one.rotation), keys(one.translation);
        }
        return out.give(data);
    }
    HRESULT STDMETHODCALLTYPE UnregisterAnimation(UINT index) override
    {
        if (index >= animations.size() || !animations[index].there) return D3DERR_INVALIDCALL;
        return animations[index] = Animation(), D3D_OK;
    }
};

struct Compressed final : Set<ID3DXCompressedAnimationSet> {
    kit_x::Kept<ID3DXBuffer> data;
    Compressed(const char *name, double ticks, D3DXPLAYBACK_TYPE playback, UINT callbacks, const D3DXKEY_CALLBACK *keys, ID3DXBuffer *data)
        : Set(IID_ID3DXCompressedAnimationSet, name, ticks, playback, callbacks, keys), data(data) {}
    HRESULT STDMETHODCALLTYPE GetCompressedData(LPD3DXBUFFER *out) override { return out ? data.give(out) : D3DERR_INVALIDCALL; }
};

bool fits(double ticks, D3DXPLAYBACK_TYPE playback, UINT callbacks, const D3DXKEY_CALLBACK *keys) { return ticks > 0 && std::isfinite(ticks) && playback >= D3DXPLAY_LOOP && playback <= D3DXPLAY_PINGPONG && (!callbacks || keys); }

} // namespace

extern "C" HRESULT WINAPI D3DXCreateKeyframedAnimationSet(LPCSTR name, double ticks, D3DXPLAYBACK_TYPE playback, UINT animations, UINT callbacks, const D3DXKEY_CALLBACK *keys,
                                                          LPD3DXKEYFRAMEDANIMATIONSET *set)
{
    if (!set) return D3DERR_INVALIDCALL;
    *set = nullptr;
    if (!animations || animations > 0xffffff || !fits(ticks, playback, callbacks, keys)) return D3DERR_INVALIDCALL;
    return *set = new Keyframed(name, ticks, playback, animations, callbacks, keys), D3D_OK;
}
extern "C" HRESULT WINAPI D3DXCreateCompressedAnimationSet(LPCSTR name, double ticks, D3DXPLAYBACK_TYPE playback, LPD3DXBUFFER data, UINT callbacks, const D3DXKEY_CALLBACK *keys,
                                                           LPD3DXCOMPRESSEDANIMATIONSET *set)
{
    if (!set) return D3DERR_INVALIDCALL;
    *set = nullptr;
    if (!data || !fits(ticks, playback, callbacks, keys)) return D3DERR_INVALIDCALL;
    auto *made = new Compressed(name, ticks, playback, callbacks, keys, data);
    if (unpack(data, made->animations)) return *set = made, D3D_OK;
    kit_trace("d3dx", "a compressed animation set that the kit did not pack itself cannot be read: its form is Microsoft's own");
    return made->Release(), D3DERR_INVALIDCALL;
}
