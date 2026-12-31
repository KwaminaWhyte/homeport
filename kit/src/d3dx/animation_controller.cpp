/* ID3DXAnimationController: written for the kit from Microsoft's D3DX reference. Tracks play animation sets, events change the tracks over
 * time, and the tracks' poses are mixed: first those of low priority, then those of high priority, then both with the priority blend. */
#include "counted.h"
#include "../d3d9/d3dx_math.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

extern "C" const GUID IID_ID3DXAnimationController = {0xac8948ec, 0xf86d, 0x43e2, {0x96, 0xde, 0x31, 0xfc, 0x35, 0xf9, 0x6d, 0x9e}};

namespace {

using Set = std::shared_ptr<ID3DXAnimationSet>;
Set keep(ID3DXAnimationSet *set) { return set ? (set->AddRef(), Set(set, [](ID3DXAnimationSet *one) { one->Release(); })) : nullptr; }

struct Output { std::string name; D3DXMATRIX *matrix; D3DXVECTOR3 *scale; D3DXQUATERNION *rotation; D3DXVECTOR3 *translation; };
struct Track { D3DXTRACK_DESC desc = {D3DXPRIORITY_LOW, 1, 1, 0, TRUE}; Set set; };
struct Event {
    D3DXEVENTHANDLE handle;
    D3DXEVENT_DESC desc;
    bool running = false;
    float from = 0;
    double end() const { return desc.StartTime + desc.Duration; }
    float at(double time) const
    {
        const double t = desc.Duration > 0 ? std::clamp((time - desc.StartTime) / desc.Duration, 0.0, 1.0) : 1;
        const double part = desc.Transition == D3DXTRANSITION_EASEINEASEOUT ? t * t * (3 - 2 * t) : t;
        return static_cast<float>(static_cast<double>(from) + (static_cast<double>(desc.Weight) - static_cast<double>(from)) * part);
    }
};
struct Pose {
    float weight = 0;
    D3DXVECTOR3 scale, translation;
    D3DXQUATERNION rotation;
    void mix(const Pose &with, float part)
    {
        D3DXVec3Lerp(&scale, &scale, &with.scale, part);
        D3DXVec3Lerp(&translation, &translation, &with.translation, part);
        D3DXQuaternionSlerp(&rotation, &rotation, &with.rotation, part);
    }
    void add(const Pose &one) /* each has its share of all weights in the end */
    {
        if (weight <= 0) return void(*this = one);
        const float all = weight + one.weight;
        mix(one, one.weight / all), weight = all;
    }
};

struct Controller final : kit_x::Counted<ID3DXAnimationController> {
    const UINT most_outputs, most_sets, most_events;
    std::vector<Output> outputs;
    std::vector<Set> sets;
    std::vector<Track> tracks;
    std::vector<Event> events; /* in the order in which they start */
    D3DXEVENTHANDLE last_handle = 0;
    double time = 0;
    float blend = 0;

    Controller(UINT outputs, UINT sets, UINT tracks, UINT events) : Counted(IID_ID3DXAnimationController), most_outputs(outputs), most_sets(sets), most_events(events), tracks(tracks) {}

    UINT STDMETHODCALLTYPE GetMaxNumAnimationOutputs() override { return most_outputs; }
    UINT STDMETHODCALLTYPE GetMaxNumAnimationSets() override { return most_sets; }
    UINT STDMETHODCALLTYPE GetMaxNumTracks() override { return static_cast<UINT>(tracks.size()); }
    UINT STDMETHODCALLTYPE GetMaxNumEvents() override { return most_events; }

    HRESULT STDMETHODCALLTYPE RegisterAnimationOutput(LPCSTR name, D3DXMATRIX *matrix, D3DXVECTOR3 *scale, D3DXQUATERNION *rotation, D3DXVECTOR3 *translation) override
    {
        if (!name) return D3DERR_INVALIDCALL;
        const Output made = {name, matrix, scale, rotation, translation};
        for (Output &one : outputs) if (one.name == name) return one = made, D3D_OK;
        if (outputs.size() >= most_outputs) return E_OUTOFMEMORY;
        return outputs.push_back(made), D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE RegisterAnimationSet(LPD3DXANIMATIONSET set) override
    {
        if (!set) return D3DERR_INVALIDCALL;
        for (const Set &one : sets) if (one.get() == set) return D3D_OK;
        if (sets.size() >= most_sets) return E_OUTOFMEMORY;
        return sets.push_back(keep(set)), D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE UnregisterAnimationSet(LPD3DXANIMATIONSET set) override
    {
        if (!set) return D3DERR_INVALIDCALL;
        const auto place = std::find_if(sets.begin(), sets.end(), [&](const Set &one) { return one.get() == set; });
        if (place == sets.end()) return D3DERR_NOTFOUND;
        for (Track &track : tracks) if (track.set.get() == set) track.set = nullptr;
        return sets.erase(place), D3D_OK;
    }
    UINT STDMETHODCALLTYPE GetNumAnimationSets() override { return static_cast<UINT>(sets.size()); }
    HRESULT STDMETHODCALLTYPE GetAnimationSet(UINT index, LPD3DXANIMATIONSET *out) override
    {
        if (!out) return D3DERR_INVALIDCALL;
        *out = nullptr;
        if (index >= sets.size()) return D3DERR_INVALIDCALL;
        return *out = sets[index].get(), (*out)->AddRef(), D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE GetAnimationSetByName(LPCSTR name, LPD3DXANIMATIONSET *out) override
    {
        if (!out || !name) return D3DERR_INVALIDCALL;
        *out = nullptr;
        for (const Set &one : sets) {
            const char *called = one->GetName();
            if (called && !std::strcmp(called, name)) return *out = one.get(), (*out)->AddRef(), D3D_OK;
        }
        return D3DERR_NOTFOUND;
    }

    /* -- Tracks -- */
    HRESULT STDMETHODCALLTYPE SetTrackAnimationSet(UINT track, LPD3DXANIMATIONSET set) override { return track < tracks.size() ? (tracks[track].set = keep(set), D3D_OK) : D3DERR_INVALIDCALL; }
    HRESULT STDMETHODCALLTYPE GetTrackAnimationSet(UINT track, LPD3DXANIMATIONSET *out) override
    {
        if (!out || track >= tracks.size()) return D3DERR_INVALIDCALL;
        if ((*out = tracks[track].set.get())) (*out)->AddRef();
        return D3D_OK;
    }
    template <class T> HRESULT change(UINT track, T D3DXTRACK_DESC::*which, T value) { return track < tracks.size() ? (tracks[track].desc.*which = value, D3D_OK) : D3DERR_INVALIDCALL; }
    HRESULT STDMETHODCALLTYPE SetTrackPriority(UINT track, D3DXPRIORITY_TYPE value) override { return change(track, &D3DXTRACK_DESC::Priority, value); }
    HRESULT STDMETHODCALLTYPE SetTrackSpeed(UINT track, FLOAT value) override { return change(track, &D3DXTRACK_DESC::Speed, value); }
    HRESULT STDMETHODCALLTYPE SetTrackWeight(UINT track, FLOAT value) override { return change(track, &D3DXTRACK_DESC::Weight, value); }
    HRESULT STDMETHODCALLTYPE SetTrackPosition(UINT track, double value) override { return change(track, &D3DXTRACK_DESC::Position, value); }
    HRESULT STDMETHODCALLTYPE SetTrackEnable(UINT track, BOOL value) override { return change(track, &D3DXTRACK_DESC::Enable, value); }
    HRESULT STDMETHODCALLTYPE SetTrackDesc(UINT track, LPD3DXTRACK_DESC desc) override { return desc && track < tracks.size() ? (tracks[track].desc = *desc, D3D_OK) : D3DERR_INVALIDCALL; }
    HRESULT STDMETHODCALLTYPE GetTrackDesc(UINT track, LPD3DXTRACK_DESC desc) override { return desc && track < tracks.size() ? (*desc = tracks[track].desc, D3D_OK) : D3DERR_INVALIDCALL; }
    HRESULT STDMETHODCALLTYPE SetPriorityBlend(FLOAT weight) override { return blend = weight, D3D_OK; }
    FLOAT STDMETHODCALLTYPE GetPriorityBlend() override { return blend; }

    /* -- Events -- */
    D3DXEVENTHANDLE key(D3DXEVENT_DESC desc)
    {
        const bool good = (desc.Type == D3DXEVENT_PRIORITYBLEND || desc.Track < tracks.size()) && std::isfinite(desc.StartTime) && desc.Duration >= 0 && std::isfinite(desc.Duration)
                          && (desc.Transition == D3DXTRANSITION_LINEAR || desc.Transition == D3DXTRANSITION_EASEINEASEOUT);
        if (!good || events.size() >= most_events) return 0;
        const auto after = std::upper_bound(events.begin(), events.end(), desc.StartTime, [](double start, const Event &one) { return start < one.desc.StartTime; });
        if (!++last_handle) ++last_handle;
        return events.insert(after, {last_handle, desc})->handle;
    }
    static D3DXEVENT_DESC desc_of(D3DXEVENT_TYPE type, UINT track, float value, double start, double duration, D3DXTRANSITION_TYPE transition)
    {
        D3DXEVENT_DESC desc = {type, track, start, duration, transition, {}};
        return desc.Weight = value, desc;
    }
    D3DXEVENTHANDLE STDMETHODCALLTYPE KeyTrackSpeed(UINT track, FLOAT speed, double start, double duration, D3DXTRANSITION_TYPE transition) override
    {
        return key(desc_of(D3DXEVENT_TRACKSPEED, track, speed, start, duration, transition));
    }
    D3DXEVENTHANDLE STDMETHODCALLTYPE KeyTrackWeight(UINT track, FLOAT weight, double start, double duration, D3DXTRANSITION_TYPE transition) override
    {
        return key(desc_of(D3DXEVENT_TRACKWEIGHT, track, weight, start, duration, transition));
    }
    D3DXEVENTHANDLE STDMETHODCALLTYPE KeyTrackPosition(UINT track, double position, double start) override
    {
        D3DXEVENT_DESC desc = desc_of(D3DXEVENT_TRACKPOSITION, track, 0, start, 0, D3DXTRANSITION_LINEAR);
        return desc.Position = position, key(desc);
    }
    D3DXEVENTHANDLE STDMETHODCALLTYPE KeyTrackEnable(UINT track, BOOL enable, double start) override
    {
        D3DXEVENT_DESC desc = desc_of(D3DXEVENT_TRACKENABLE, track, 0, start, 0, D3DXTRANSITION_LINEAR);
        return desc.Enable = enable, key(desc);
    }
    D3DXEVENTHANDLE STDMETHODCALLTYPE KeyPriorityBlend(FLOAT weight, double start, double duration, D3DXTRANSITION_TYPE transition) override
    {
        return key(desc_of(D3DXEVENT_PRIORITYBLEND, 0, weight, start, duration, transition));
    }
    std::vector<Event>::iterator find(D3DXEVENTHANDLE event) { return std::find_if(events.begin(), events.end(), [&](const Event &one) { return one.handle == event; }); }
    template <class Which> HRESULT drop(Which which) { return events.erase(std::remove_if(events.begin(), events.end(), which), events.end()), D3D_OK; }
    static bool blends(const Event &one) { return one.desc.Type == D3DXEVENT_PRIORITYBLEND; }
    static bool belongs(const Event &one, UINT track) { return !blends(one) && one.desc.Track == track; }
    HRESULT STDMETHODCALLTYPE UnkeyEvent(D3DXEVENTHANDLE event) override
    {
        const auto place = find(event);
        return place == events.end() ? D3DERR_INVALIDCALL : (events.erase(place), D3D_OK);
    }
    HRESULT STDMETHODCALLTYPE UnkeyAllTrackEvents(UINT track) override { return track < tracks.size() ? drop([&](const Event &one) { return belongs(one, track); }) : D3DERR_INVALIDCALL; }
    HRESULT STDMETHODCALLTYPE UnkeyAllPriorityBlends() override { return drop(blends); }
    D3DXEVENTHANDLE STDMETHODCALLTYPE GetCurrentTrackEvent(UINT track, D3DXEVENT_TYPE type) override
    {
        for (const Event &one : events) if (one.running && belongs(one, track) && one.desc.Type == type) return one.handle;
        return 0;
    }
    D3DXEVENTHANDLE STDMETHODCALLTYPE GetCurrentPriorityBlend() override
    {
        for (const Event &one : events) if (one.running && blends(one)) return one.handle;
        return 0;
    }
    template <class Which> D3DXEVENTHANDLE upcoming(D3DXEVENTHANDLE after, Which which)
    {
        auto place = events.begin();
        if (after && (place = find(after)) != events.end()) ++place;
        for (; place != events.end(); ++place) if (!place->running && which(*place)) return place->handle;
        return 0;
    }
    D3DXEVENTHANDLE STDMETHODCALLTYPE GetUpcomingTrackEvent(UINT track, D3DXEVENTHANDLE event) override { return upcoming(event, [&](const Event &one) { return belongs(one, track); }); }
    D3DXEVENTHANDLE STDMETHODCALLTYPE GetUpcomingPriorityBlend(D3DXEVENTHANDLE event) override { return upcoming(event, blends); }
    HRESULT STDMETHODCALLTYPE ValidateEvent(D3DXEVENTHANDLE event) override { return find(event) == events.end() ? E_FAIL : S_OK; }
    HRESULT STDMETHODCALLTYPE GetEventDesc(D3DXEVENTHANDLE event, LPD3DXEVENT_DESC desc) override
    {
        const auto place = find(event);
        return desc && place != events.end() ? (*desc = place->desc, D3D_OK) : D3DERR_INVALIDCALL;
    }

    /* -- Time -- */
    double STDMETHODCALLTYPE GetTime() override { return time; }
    HRESULT STDMETHODCALLTYPE ResetTime() override /* what is to come keeps its distance */
    {
        for (Event &one : events) one.desc.StartTime -= time;
        return time = 0, D3D_OK;
    }
    float *changed(const Event &one)
    {
        if (blends(one)) return &blend;
        D3DXTRACK_DESC &track = tracks[one.desc.Track].desc;
        return one.desc.Type == D3DXEVENT_TRACKSPEED ? &track.Speed : one.desc.Type == D3DXEVENT_TRACKWEIGHT ? &track.Weight : nullptr;
    }
    void start_events()
    {
        for (size_t i = 0; i < events.size() && events[i].desc.StartTime <= time;) {
            const Event one = events[i];
            if (one.running) { ++i; continue; }
            if (const float *value = changed(one)) {
                /* The later one takes over from one of its kind that is still running. */
                events[i].running = true, events[i].from = *value;
                const auto before = std::find_if(events.begin(), events.end(), [&](const Event &e) {
                    return e.running && e.handle != one.handle && e.desc.Type == one.desc.Type && (blends(e) || e.desc.Track == one.desc.Track);
                });
                if (before != events.end()) events.erase(before);
                else ++i;
                continue;
            }
            D3DXTRACK_DESC &track = tracks[one.desc.Track].desc;
            if (one.desc.Type == D3DXEVENT_TRACKPOSITION) track.Position = one.desc.Position;
            else track.Enable = one.desc.Enable;
            events.erase(events.begin() + static_cast<ptrdiff_t>(i));
        }
        for (size_t i = 0; i < events.size();) {
            const Event &one = events[i];
            if (one.running) *changed(one) = one.at(time);
            if (one.running && one.end() <= time) events.erase(events.begin() + static_cast<ptrdiff_t>(i));
            else ++i;
        }
    }
    void tell(UINT number, double from, double to, ID3DXAnimationCallbackHandler *handler)
    {
        const Set set = tracks[number].set; /* the program may change the track meanwhile */
        const DWORD way = to < from ? D3DXCALLBACK_SEARCH_BEHIND_INITIAL_POSITION : 0;
        DWORD first = 0;
        for (double at = from;; first = D3DXCALLBACK_SEARCH_EXCLUDING_INITIAL_POSITION) {
            void *data = nullptr;
            double next = 0;
            if (FAILED(set->GetCallback(at, way | first, &next, &data)) || (way ? next <= to : next >= to) || (first && (way ? next >= at : next <= at))) return;
            handler->HandleCallback(number, data), at = next;
        }
    }
    void play_until(double next, ID3DXAnimationCallbackHandler *handler)
    {
        for (UINT number = 0; number < tracks.size(); ++number) {
            D3DXTRACK_DESC &track = tracks[number].desc;
            if (!track.Enable || !tracks[number].set) continue;
            /* The mean speed: this rule is exact for both kinds of transitions. */
            double speed = static_cast<double>(track.Speed);
            for (const Event &one : events)
                if (one.running && one.desc.Type == D3DXEVENT_TRACKSPEED && one.desc.Track == number)
                    speed = (static_cast<double>(one.at(time)) + 4 * static_cast<double>(one.at((time + next) / 2)) + static_cast<double>(one.at(next))) / 6;
            const double from = track.Position, to = from + speed * (next - time);
            track.Position = to;
            if (handler && from != to) tell(number, from, to, handler);
        }
    }
    void pose()
    {
        std::unordered_map<std::string, size_t> places;
        for (size_t i = 0; i < outputs.size(); ++i) places[outputs[i].name] = i;
        std::vector<Pose> poses[2] = {std::vector<Pose>(outputs.size()), std::vector<Pose>(outputs.size())};
        for (const Track &track : tracks) {
            if (!track.desc.Enable || !track.set || !(track.desc.Weight > 0)) continue;
            const double position = track.set->GetPeriodicPosition(track.desc.Position);
            const UINT count = track.set->GetNumAnimations();
            for (UINT i = 0; i < count; ++i) {
                const char *name = nullptr;
                if (FAILED(track.set->GetAnimationNameByIndex(i, &name)) || !name) continue;
                const auto place = places.find(name);
                Pose one;
                if (place == places.end() || FAILED(track.set->GetSRT(position, i, &one.scale, &one.rotation, &one.translation))) continue;
                one.weight = track.desc.Weight;
                poses[track.desc.Priority == D3DXPRIORITY_HIGH][place->second].add(one);
            }
        }
        for (size_t i = 0; i < outputs.size(); ++i) {
            Pose &low = poses[0][i];
            const Pose &high = poses[1][i];
            if (low.weight > 0 && high.weight > 0) low.mix(high, blend);
            else if (high.weight > 0) low = high;
            else if (low.weight <= 0) continue; /* no track moves it */
            const Output &out = outputs[i];
            if (out.scale) *out.scale = low.scale;
            if (out.rotation) *out.rotation = low.rotation;
            if (out.translation) *out.translation = low.translation;
            if (!out.matrix) continue;
            D3DXMATRIX whole;
            D3DXMatrixRotationQuaternion(&whole, &low.rotation);
            const float scale[] = {low.scale.x, low.scale.y, low.scale.z};
            for (int row = 0; row < 3; ++row) for (int column = 0; column < 3; ++column) whole.m[row][column] *= scale[row];
            whole.m[3][0] = low.translation.x, whole.m[3][1] = low.translation.y, whole.m[3][2] = low.translation.z;
            *out.matrix = whole;
        }
    }
    HRESULT STDMETHODCALLTYPE AdvanceTime(double delta, LPD3DXANIMATIONCALLBACKHANDLER handler) override
    {
        if (!(delta >= 0) || !std::isfinite(delta)) return D3DERR_INVALIDCALL;
        const double end = time + delta;
        start_events();
        while (time < end) {
            double next = end;
            for (const Event &one : events) {
                const double at = one.running ? one.end() : one.desc.StartTime;
                if (at > time) next = std::min<double>(next, at);
            }
            play_until(next, handler);
            time = next, start_events();
        }
        return pose(), D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE CloneAnimationController(UINT new_outputs, UINT new_sets, UINT new_tracks, UINT new_events, struct ID3DXAnimationController **out) override
    {
        if (!out) return D3DERR_INVALIDCALL;
        *out = nullptr;
        if (new_outputs < outputs.size() || new_sets < sets.size() || !new_tracks) return D3DERR_INVALIDCALL;
        auto *made = new Controller(new_outputs, new_sets, new_tracks, new_events);
        made->outputs = outputs, made->sets = sets, made->last_handle = last_handle, made->time = time, made->blend = blend;
        for (size_t i = 0; i < std::min<size_t>(tracks.size(), made->tracks.size()); ++i) made->tracks[i] = tracks[i];
        for (const Event &one : events) if ((blends(one) || one.desc.Track < new_tracks) && made->events.size() < new_events) made->events.push_back(one);
        return *out = made, D3D_OK;
    }
};

} // namespace

extern "C" HRESULT WINAPI D3DXCreateAnimationController(UINT outputs, UINT sets, UINT tracks, UINT events, LPD3DXANIMATIONCONTROLLER *controller)
{
    if (!controller) return D3DERR_INVALIDCALL;
    *controller = nullptr;
    if (!outputs || !sets || !tracks || !events || tracks > 0xffffff) return D3DERR_INVALIDCALL;
    return *controller = new Controller(outputs, sets, tracks, events), D3D_OK;
}
