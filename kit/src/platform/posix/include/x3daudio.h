/* X3DAudio, from Microsoft's documentation: where a sound is, turned into volumes, delays and pitch. */
#ifndef __X3DAUDIO_INCLUDED__
#define __X3DAUDIO_INCLUDED__

#include <windows.h>
#include <float.h>
#define X3DAUDIO_PI 3.141592654f
#define X3DAUDIO_2PI 6.283185307f
#define X3DAUDIO_SPEED_OF_SOUND 343.5f

#include <d3dvector.h>

#define X3DAUDIO_HANDLE_BYTESIZE 20
#define X3DAUDIO_CALCULATE_MATRIX 0x00000001
#define X3DAUDIO_CALCULATE_DELAY 0x00000002
#define X3DAUDIO_CALCULATE_LPF_DIRECT 0x00000004
#define X3DAUDIO_CALCULATE_LPF_REVERB 0x00000008
#define X3DAUDIO_CALCULATE_REVERB 0x00000010
#define X3DAUDIO_CALCULATE_DOPPLER 0x00000020
#define X3DAUDIO_CALCULATE_EMITTER_ANGLE 0x00000040
#define X3DAUDIO_CALCULATE_ZEROCENTER 0x00010000
#define X3DAUDIO_CALCULATE_REDIRECT_TO_LFE 0x00020000

typedef float FLOAT32;
typedef D3DVECTOR X3DAUDIO_VECTOR;
typedef BYTE X3DAUDIO_HANDLE[X3DAUDIO_HANDLE_BYTESIZE];

#pragma pack(push, 1)
typedef struct X3DAUDIO_DISTANCE_CURVE_POINT { FLOAT32 Distance, DSPSetting; } X3DAUDIO_DISTANCE_CURVE_POINT, *LPX3DAUDIO_DISTANCE_CURVE_POINT;
typedef struct X3DAUDIO_DISTANCE_CURVE {
    X3DAUDIO_DISTANCE_CURVE_POINT *pPoints;
    UINT32 PointCount;
} X3DAUDIO_DISTANCE_CURVE, *LPX3DAUDIO_DISTANCE_CURVE;
typedef struct X3DAUDIO_CONE {
    FLOAT32 InnerAngle, OuterAngle, InnerVolume, OuterVolume, InnerLPF, OuterLPF, InnerReverb, OuterReverb;
} X3DAUDIO_CONE, *LPX3DAUDIO_CONE;
typedef struct X3DAUDIO_LISTENER {
    X3DAUDIO_VECTOR OrientFront, OrientTop, Position, Velocity;
    X3DAUDIO_CONE *pCone;
} X3DAUDIO_LISTENER, *LPX3DAUDIO_LISTENER;
typedef struct X3DAUDIO_EMITTER {
    X3DAUDIO_CONE *pCone;
    X3DAUDIO_VECTOR OrientFront, OrientTop, Position, Velocity;
    FLOAT32 InnerRadius, InnerRadiusAngle;
    UINT32 ChannelCount;
    FLOAT32 ChannelRadius;
    FLOAT32 *pChannelAzimuths;
    X3DAUDIO_DISTANCE_CURVE *pVolumeCurve, *pLFECurve, *pLPFDirectCurve, *pLPFReverbCurve, *pReverbCurve;
    FLOAT32 CurveDistanceScaler, DopplerScaler;
} X3DAUDIO_EMITTER, *LPX3DAUDIO_EMITTER;
typedef struct X3DAUDIO_DSP_SETTINGS {
    FLOAT32 *pMatrixCoefficients, *pDelayTimes;
    UINT32 SrcChannelCount, DstChannelCount;
    FLOAT32 LPFDirectCoefficient, LPFReverbCoefficient, ReverbLevel, DopplerFactor;
    FLOAT32 EmitterToListenerAngle, EmitterToListenerDistance, EmitterVelocityComponent, ListenerVelocityComponent;
} X3DAUDIO_DSP_SETTINGS, *LPX3DAUDIO_DSP_SETTINGS;
#pragma pack(pop)

RR95_EXTERN_C_BEGIN
HRESULT __cdecl X3DAudioInitialize(UINT32 SpeakerChannelMask, FLOAT32 SpeedOfSound, X3DAUDIO_HANDLE Instance);
void __cdecl X3DAudioCalculate(const X3DAUDIO_HANDLE Instance, const X3DAUDIO_LISTENER *pListener, const X3DAUDIO_EMITTER *pEmitter,
    UINT32 Flags, X3DAUDIO_DSP_SETTINGS *pDSPSettings);
RR95_EXTERN_C_END

#endif
