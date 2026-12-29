/* X3DAudio: from places and directions to volumes, filters, delays and pitch. The rules follow Microsoft's documentation, which
 * does not say how a sound between two speakers is shared: here the two keep the same power together. */
#include <x3daudio.h>
#include <xaudio2.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace {

using Vector = X3DAUDIO_VECTOR;
const float PI = X3DAUDIO_PI;

Vector operator-(const Vector &a, const Vector &b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vector operator+(const Vector &a, const Vector &b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vector operator*(const Vector &a, float by) { return {a.x * by, a.y * by, a.z * by}; }
float dot(const Vector &a, const Vector &b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
float length(const Vector &a) { return std::sqrt(dot(a, a)); }
Vector right_of(const Vector &front, const Vector &top) /* left-handed */
{
    return {top.y * front.z - top.z * front.y, top.z * front.x - top.x * front.z, top.x * front.y - top.y * front.x};
}
float between(const Vector &a, const Vector &b) /* the angle */
{
    const float size = length(a) * length(b);
    return size > 0 ? std::acos(std::clamp(dot(a, b) / size, -1.0f, 1.0f)) : 0;
}

struct Instance { UINT32 mask, channels; float speed; UINT32 unused[2]; };
static_assert(sizeof(Instance) == X3DAUDIO_HANDLE_BYTESIZE, "it must fit the program's handle");

float azimuth_of(uint32_t speaker, bool only_two) /* clockwise from the front */
{
    switch (speaker) {
    case SPEAKER_FRONT_LEFT: return only_two ? PI * 3 / 2 : PI * 7 / 4;
    case SPEAKER_FRONT_RIGHT: return only_two ? PI / 2 : PI / 4;
    case SPEAKER_FRONT_LEFT_OF_CENTER: return PI * 15 / 8;
    case SPEAKER_FRONT_RIGHT_OF_CENTER: return PI / 8;
    case SPEAKER_BACK_LEFT: return PI * 5 / 4;
    case SPEAKER_BACK_RIGHT: return PI * 3 / 4;
    case SPEAKER_BACK_CENTER: return PI;
    case SPEAKER_SIDE_LEFT: return PI * 3 / 2;
    case SPEAKER_SIDE_RIGHT: return PI / 2;
    default: return 0;
    }
}

/* distance is a part of CurveDistanceScaler. */
float on_curve(const X3DAUDIO_DISTANCE_CURVE *curve, float distance, float (*usual)(float))
{
    if (!curve || !curve->pPoints || !curve->PointCount) return usual(distance);
    const X3DAUDIO_DISTANCE_CURVE_POINT *points = curve->pPoints;
    if (distance <= points[0].Distance) return points[0].DSPSetting;
    for (UINT32 i = 1; i < curve->PointCount; ++i) {
        if (distance > points[i].Distance) continue;
        const float span = points[i].Distance - points[i - 1].Distance, part = span > 0 ? (distance - points[i - 1].Distance) / span : 1;
        return points[i - 1].DSPSetting + (points[i].DSPSetting - points[i - 1].DSPSetting) * part;
    }
    return points[curve->PointCount - 1].DSPSetting;
}
float fades(float distance) { return distance <= 1 ? 1 : 1 / distance; }
float dulls(float distance) { return 1 - 0.25f * std::min(distance, 1.0f); }
float dull(float) { return 0.75f; }
float falls(float distance) { return 1 - std::min(distance, 1.0f); }

float in_cone(const X3DAUDIO_CONE *cone, float angle, float inner, float outer) /* the cone's angles are those of the whole cone */
{
    const float from = cone->InnerAngle / 2, to = cone->OuterAngle / 2;
    if (angle <= from) return inner;
    return angle >= to ? outer : inner + (outer - inner) * (angle - from) / (to - from);
}

struct Speakers {
    float azimuths[32];
    int rows[32], count = 0, all = 0, bass = -1; /* rows: their places among the output channels */
    Speakers(const Instance &out, bool no_center)
    {
        for (uint32_t bit = 1; bit; bit <<= 1) {
            if (!(out.mask & bit)) continue;
            const int row = all++;
            if (bit == SPEAKER_LOW_FREQUENCY) bass = row;
            else if (!(no_center && bit == SPEAKER_FRONT_CENTER && out.channels > 1)) azimuths[count] = azimuth_of(bit, out.channels == 2), rows[count++] = row;
        }
    }
    /* How loud each of them is for a sound from there. spread: from 0, the two nearest, to 1, all of them alike. */
    void share(float azimuth, float spread, float *out) const
    {
        for (int i = 0; i < count; ++i) out[i] = 0;
        if (!count) return;
        if (count == 1) return void(out[0] = 1);
        int before = 0, after = 0;
        float back = 10, on = 10;
        for (int i = 0; i < count; ++i) {
            const float away = std::fmod(azimuths[i] - azimuth + 4 * PI, 2 * PI), behind = away > 0 ? 2 * PI - away : 0;
            if (away < on) on = away, after = i;
            if (behind < back) back = behind, before = i;
        }
        const float whole = 1 / std::sqrt((float)count);
        if (before == after || on + back <= 0) out[after] = 1;
        else {
            const float part = back / (back + on) * PI / 2;
            out[before] = std::cos(part), out[after] = std::sin(part);
        }
        for (int i = 0; i < count && spread > 0; ++i) out[i] += (whole - out[i]) * spread;
    }
};

} // namespace

extern "C" HRESULT __cdecl X3DAudioInitialize(UINT32 mask, FLOAT32 speed, X3DAUDIO_HANDLE handle)
{
    if (!mask || !(speed >= FLT_MIN) || !handle) return E_INVALIDARG;
    const Instance made = {mask, (UINT32)__builtin_popcount(mask), speed, {}};
    std::memcpy(handle, &made, sizeof made);
    return S_OK;
}

extern "C" void __cdecl X3DAudioCalculate(const X3DAUDIO_HANDLE handle, const X3DAUDIO_LISTENER *listener, const X3DAUDIO_EMITTER *emitter, UINT32 flags, X3DAUDIO_DSP_SETTINGS *out)
{
    if (!handle || !listener || !emitter || !out) return;
    Instance instance;
    std::memcpy(&instance, handle, sizeof instance);
    const Vector to_listener = listener->Position - emitter->Position, right = right_of(listener->OrientFront, listener->OrientTop);
    const float distance = length(to_listener), scaler = emitter->CurveDistanceScaler > 0 ? emitter->CurveDistanceScaler : 1, normal = distance / scaler;
    out->EmitterToListenerDistance = distance;
    const float seen = between(emitter->OrientFront, to_listener); /* how far the emitter looks away from the listener */
    if (flags & X3DAUDIO_CALCULATE_EMITTER_ANGLE) out->EmitterToListenerAngle = seen;

    const X3DAUDIO_CONE *own = emitter->ChannelCount == 1 ? emitter->pCone : nullptr, *ears = listener->pCone;
    const float heard = ears ? between(listener->OrientFront, to_listener * -1) : 0;
    const auto cones = [&](float X3DAUDIO_CONE::*inner, float X3DAUDIO_CONE::*outer) {
        return (own ? in_cone(own, seen, own->*inner, own->*outer) : 1) * (ears ? in_cone(ears, heard, ears->*inner, ears->*outer) : 1);
    };

    if (flags & X3DAUDIO_CALCULATE_MATRIX && out->pMatrixCoefficients) {
        const Speakers speakers(instance, (flags & X3DAUDIO_CALCULATE_ZEROCENTER) != 0);
        const UINT32 sources = out->SrcChannelCount, targets = out->DstChannelCount;
        const float volume = cones(&X3DAUDIO_CONE::InnerVolume, &X3DAUDIO_CONE::OuterVolume);
        const Vector aside = right_of(emitter->OrientFront, emitter->OrientTop);
        std::fill_n(out->pMatrixCoefficients, (size_t)sources * targets, 0.0f);
        const auto put = [&](UINT32 source, int row, float value) { if (row >= 0 && (UINT32)row < targets) out->pMatrixCoefficients[source + (size_t)row * sources] = value; };
        bool has_bass = false;
        for (UINT32 s = 0; s < sources && s < emitter->ChannelCount; ++s) {
            const bool many = emitter->ChannelCount > 1 && emitter->pChannelAzimuths;
            const float azimuth = many ? emitter->pChannelAzimuths[s] : 0;
            if (many && azimuth >= X3DAUDIO_2PI) {
                has_bass = true;
                put(s, speakers.bass, on_curve(emitter->pLFECurve, normal, fades));
                continue;
            }
            Vector place = to_listener * -1;
            if (many) place = place + emitter->OrientFront * (std::cos(azimuth) * emitter->ChannelRadius) + aside * (std::sin(azimuth) * emitter->ChannelRadius);
            const float ahead = dot(place, listener->OrientFront), across = dot(place, right), up = dot(place, listener->OrientTop), flat = std::hypot(ahead, across);
            float spread = 0;
            if (emitter->InnerRadius > 0) spread = std::max(spread, 1 - flat / emitter->InnerRadius);
            if (emitter->InnerRadiusAngle > 0 && flat + std::fabs(up) > 0) spread = std::max(spread, 1 - std::atan2(flat, std::fabs(up)) / emitter->InnerRadiusAngle);
            const float size = length(place);
            float loud[32];
            speakers.share(flat > 1e-6f ? std::atan2(across, ahead) : 0, flat > 1e-6f ? spread : 1, loud);
            const float level = on_curve(emitter->pVolumeCurve, size / scaler, fades) * volume;
            for (int i = 0; i < speakers.count; ++i) put(s, speakers.rows[i], loud[i] * level);
        }
        if (flags & X3DAUDIO_CALCULATE_REDIRECT_TO_LFE && !has_bass && speakers.bass >= 0) {
            const float level = on_curve(emitter->pLFECurve, normal, fades) / (float)std::max<UINT32>(sources, 1);
            for (UINT32 s = 0; s < sources; ++s) put(s, speakers.bass, level);
        }
    }
    if (flags & X3DAUDIO_CALCULATE_DELAY && out->pDelayTimes && instance.channels == 2 && out->DstChannelCount == 2) {
        const Vector place = to_listener * -1; /* the ear on the far side hears it up to 0.65 milliseconds later */
        const float side = distance > 0 ? dot(place, right) / distance : 0;
        out->pDelayTimes[0] = 0.65f * std::max(side, 0.0f), out->pDelayTimes[1] = 0.65f * std::max(-side, 0.0f);
    }
    const auto filter = [&](const X3DAUDIO_DISTANCE_CURVE *curve, float (*usual)(float)) {
        return std::clamp(on_curve(curve, normal, usual) * cones(&X3DAUDIO_CONE::InnerLPF, &X3DAUDIO_CONE::OuterLPF), 0.0f, 1.0f);
    };
    if (flags & X3DAUDIO_CALCULATE_LPF_DIRECT) out->LPFDirectCoefficient = filter(emitter->pLPFDirectCurve, dulls);
    if (flags & X3DAUDIO_CALCULATE_LPF_REVERB) out->LPFReverbCoefficient = filter(emitter->pLPFReverbCurve, dull);
    if (flags & X3DAUDIO_CALCULATE_REVERB) out->ReverbLevel = on_curve(emitter->pReverbCurve, normal, falls) * cones(&X3DAUDIO_CONE::InnerReverb, &X3DAUDIO_CONE::OuterReverb);
    if (flags & X3DAUDIO_CALCULATE_DOPPLER) {
        const float nearing = distance > 0 ? dot(emitter->Velocity, to_listener) / distance : 0, fleeing = distance > 0 ? dot(listener->Velocity, to_listener) / distance : 0;
        out->EmitterVelocityComponent = nearing, out->ListenerVelocityComponent = fleeing;
        const float speed = instance.speed, below = std::max(speed - nearing * emitter->DopplerScaler, speed / 4);
        out->DopplerFactor = std::clamp((speed - fleeing * emitter->DopplerScaler) / below, 0.5f, 4.0f);
    }
}
