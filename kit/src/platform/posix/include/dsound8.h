/* DirectSound 8 and 3D sound, from Microsoft's documentation. Included at the end of dsound.h. */
#ifndef RR95_DSOUND8_H
#define RR95_DSOUND8_H

#include "d3dvector.h"

RR95_EXTERN_C_BEGIN

/* {3901CC3F-84B5-4FA4-BA35-AA8172B8A09B} */
DEFINE_GUID(CLSID_DirectSound8, 0x3901CC3F, 0x84B5, 0x4FA4, 0xBA, 0x35, 0xAA, 0x81, 0x72, 0xB8, 0xA0, 0x9B);
DEFINE_GUID(CLSID_DirectSound, 0x47D4D946, 0x62E8, 0x11CF, 0x93, 0xBC, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00);
DEFINE_GUID(IID_IDirectSound, 0x279AFA83, 0x4981, 0x11CE, 0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60);
DEFINE_GUID(IID_IDirectSoundBuffer, 0x279AFA85, 0x4981, 0x11CE, 0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60);
DEFINE_GUID(IID_IDirectSound8, 0xC50A7E93, 0xF395, 0x4834, 0x9E, 0xF6, 0x7F, 0xA9, 0x9D, 0xE5, 0x09, 0x66);
DEFINE_GUID(IID_IDirectSoundBuffer8, 0x6825A449, 0x7524, 0x4D82, 0x92, 0x0F, 0x50, 0xE3, 0x6A, 0xB3, 0xAB, 0x1E);
DEFINE_GUID(IID_IDirectSound3DListener, 0x279AFA84, 0x4981, 0x11CE, 0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60);
DEFINE_GUID(IID_IDirectSound3DBuffer, 0x279AFA86, 0x4981, 0x11CE, 0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60);
DEFINE_GUID(IID_IDirectSoundNotify, 0xB0210783, 0x89CD, 0x11D0, 0xAF, 0x08, 0x00, 0xA0, 0xC9, 0x25, 0xCD, 0x16);
DEFINE_GUID(DS3DALG_NO_VIRTUALIZATION, 0xC241333F, 0x1C1B, 0x11D2, 0x94, 0xF5, 0x00, 0xC0, 0x4F, 0xC2, 0x8A, 0xCA);
DEFINE_GUID(DS3DALG_HRTF_FULL, 0xC2413340, 0x1C1B, 0x11D2, 0x94, 0xF5, 0x00, 0xC0, 0x4F, 0xC2, 0x8A, 0xCA);
DEFINE_GUID(DS3DALG_HRTF_LIGHT, 0xC2413342, 0x1C1B, 0x11D2, 0x94, 0xF5, 0x00, 0xC0, 0x4F, 0xC2, 0x8A, 0xCA);
#define DS3DALG_DEFAULT GUID_NULL
extern const GUID GUID_NULL;

typedef struct IDirectSound8 IDirectSound8, *LPDIRECTSOUND8;
typedef struct IDirectSoundBuffer8 IDirectSoundBuffer8, *LPDIRECTSOUNDBUFFER8;
typedef struct IDirectSound3DListener IDirectSound3DListener, *LPDIRECTSOUND3DLISTENER;
typedef struct IDirectSound3DBuffer IDirectSound3DBuffer, *LPDIRECTSOUND3DBUFFER;
#define IDirectSound3DListener8 IDirectSound3DListener
#define IDirectSound3DBuffer8 IDirectSound3DBuffer
typedef struct IDirectSoundNotify IDirectSoundNotify, *LPDIRECTSOUNDNOTIFY;

typedef struct _DSEFFECTDESC {
    DWORD dwSize;
    DWORD dwFlags;
    GUID guidDSFXClass;
    DWORD_PTR dwReserved1;
    DWORD_PTR dwReserved2;
} DSEFFECTDESC, *LPDSEFFECTDESC;
typedef struct _DS3DBUFFER {
    DWORD dwSize;
    D3DVECTOR vPosition;
    D3DVECTOR vVelocity;
    DWORD dwInsideConeAngle;
    DWORD dwOutsideConeAngle;
    D3DVECTOR vConeOrientation;
    LONG lConeOutsideVolume;
    D3DVALUE flMinDistance;
    D3DVALUE flMaxDistance;
    DWORD dwMode;
} DS3DBUFFER, *LPDS3DBUFFER;
typedef const DS3DBUFFER *LPCDS3DBUFFER;
typedef struct _DS3DLISTENER {
    DWORD dwSize;
    D3DVECTOR vPosition;
    D3DVECTOR vVelocity;
    D3DVECTOR vOrientFront;
    D3DVECTOR vOrientTop;
    D3DVALUE flDistanceFactor;
    D3DVALUE flRolloffFactor;
    D3DVALUE flDopplerFactor;
} DS3DLISTENER, *LPDS3DLISTENER;
typedef const DS3DLISTENER *LPCDS3DLISTENER;
typedef struct _DSBPOSITIONNOTIFY {
    DWORD dwOffset;
    HANDLE hEventNotify;
} DSBPOSITIONNOTIFY, *LPDSBPOSITIONNOTIFY;
typedef const DSBPOSITIONNOTIFY *LPCDSBPOSITIONNOTIFY;
#define DSBPN_OFFSETSTOP 0xFFFFFFFF

#undef INTERFACE
#define INTERFACE IDirectSound8
DECLARE_INTERFACE_(IDirectSound8, IDirectSound)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(CreateSoundBuffer)(THIS_ LPCDSBUFFERDESC desc, LPDIRECTSOUNDBUFFER *buffer, LPUNKNOWN outer) PURE;
    STDMETHOD(GetCaps)(THIS_ LPDSCAPS caps) PURE;
    STDMETHOD(DuplicateSoundBuffer)(THIS_ LPDIRECTSOUNDBUFFER original, LPDIRECTSOUNDBUFFER *duplicate) PURE;
    STDMETHOD(SetCooperativeLevel)(THIS_ HWND hwnd, DWORD level) PURE;
    STDMETHOD(Compact)(THIS) PURE;
    STDMETHOD(GetSpeakerConfig)(THIS_ LPDWORD config) PURE;
    STDMETHOD(SetSpeakerConfig)(THIS_ DWORD config) PURE;
    STDMETHOD(Initialize)(THIS_ LPCGUID guid) PURE;
    STDMETHOD(VerifyCertification)(THIS_ LPDWORD certified) PURE;
};

#undef INTERFACE
#define INTERFACE IDirectSoundBuffer8
DECLARE_INTERFACE_(IDirectSoundBuffer8, IDirectSoundBuffer)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetCaps)(THIS_ LPDSBCAPS caps) PURE;
    STDMETHOD(GetCurrentPosition)(THIS_ LPDWORD play, LPDWORD write) PURE;
    STDMETHOD(GetFormat)(THIS_ LPWAVEFORMATEX format, DWORD size, LPDWORD written) PURE;
    STDMETHOD(GetVolume)(THIS_ LPLONG volume) PURE;
    STDMETHOD(GetPan)(THIS_ LPLONG pan) PURE;
    STDMETHOD(GetFrequency)(THIS_ LPDWORD frequency) PURE;
    STDMETHOD(GetStatus)(THIS_ LPDWORD status) PURE;
    STDMETHOD(Initialize)(THIS_ LPDIRECTSOUND sound, LPCDSBUFFERDESC desc) PURE;
    STDMETHOD(Lock)(THIS_ DWORD offset, DWORD bytes, LPVOID *first, LPDWORD first_bytes, LPVOID *second,
        LPDWORD second_bytes, DWORD flags) PURE;
    STDMETHOD(Play)(THIS_ DWORD reserved, DWORD priority, DWORD flags) PURE;
    STDMETHOD(SetCurrentPosition)(THIS_ DWORD position) PURE;
    STDMETHOD(SetFormat)(THIS_ LPCWAVEFORMATEX format) PURE;
    STDMETHOD(SetVolume)(THIS_ LONG volume) PURE;
    STDMETHOD(SetPan)(THIS_ LONG pan) PURE;
    STDMETHOD(SetFrequency)(THIS_ DWORD frequency) PURE;
    STDMETHOD(Stop)(THIS) PURE;
    STDMETHOD(Unlock)(THIS_ LPVOID first, DWORD first_bytes, LPVOID second, DWORD second_bytes) PURE;
    STDMETHOD(Restore)(THIS) PURE;
    STDMETHOD(SetFX)(THIS_ DWORD count, LPDSEFFECTDESC effects, LPDWORD results) PURE;
    STDMETHOD(AcquireResources)(THIS_ DWORD flags, DWORD count, LPDWORD results) PURE;
    STDMETHOD(GetObjectInPath)(THIS_ REFGUID guid, DWORD index, REFGUID interface_id, LPVOID *object) PURE;
};

#undef INTERFACE
#define INTERFACE IDirectSound3DBuffer
DECLARE_INTERFACE_(IDirectSound3DBuffer, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetAllParameters)(THIS_ LPDS3DBUFFER parameters) PURE;
    STDMETHOD(GetConeAngles)(THIS_ LPDWORD inside, LPDWORD outside) PURE;
    STDMETHOD(GetConeOrientation)(THIS_ D3DVECTOR *orientation) PURE;
    STDMETHOD(GetConeOutsideVolume)(THIS_ LPLONG volume) PURE;
    STDMETHOD(GetMaxDistance)(THIS_ D3DVALUE *distance) PURE;
    STDMETHOD(GetMinDistance)(THIS_ D3DVALUE *distance) PURE;
    STDMETHOD(GetMode)(THIS_ LPDWORD mode) PURE;
    STDMETHOD(GetPosition)(THIS_ D3DVECTOR *position) PURE;
    STDMETHOD(GetVelocity)(THIS_ D3DVECTOR *velocity) PURE;
    STDMETHOD(SetAllParameters)(THIS_ LPCDS3DBUFFER parameters, DWORD apply) PURE;
    STDMETHOD(SetConeAngles)(THIS_ DWORD inside, DWORD outside, DWORD apply) PURE;
    STDMETHOD(SetConeOrientation)(THIS_ D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD apply) PURE;
    STDMETHOD(SetConeOutsideVolume)(THIS_ LONG volume, DWORD apply) PURE;
    STDMETHOD(SetMaxDistance)(THIS_ D3DVALUE distance, DWORD apply) PURE;
    STDMETHOD(SetMinDistance)(THIS_ D3DVALUE distance, DWORD apply) PURE;
    STDMETHOD(SetMode)(THIS_ DWORD mode, DWORD apply) PURE;
    STDMETHOD(SetPosition)(THIS_ D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD apply) PURE;
    STDMETHOD(SetVelocity)(THIS_ D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD apply) PURE;
};

#undef INTERFACE
#define INTERFACE IDirectSound3DListener
DECLARE_INTERFACE_(IDirectSound3DListener, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetAllParameters)(THIS_ LPDS3DLISTENER parameters) PURE;
    STDMETHOD(GetDistanceFactor)(THIS_ D3DVALUE *factor) PURE;
    STDMETHOD(GetDopplerFactor)(THIS_ D3DVALUE *factor) PURE;
    STDMETHOD(GetOrientation)(THIS_ D3DVECTOR *front, D3DVECTOR *top) PURE;
    STDMETHOD(GetPosition)(THIS_ D3DVECTOR *position) PURE;
    STDMETHOD(GetRolloffFactor)(THIS_ D3DVALUE *factor) PURE;
    STDMETHOD(GetVelocity)(THIS_ D3DVECTOR *velocity) PURE;
    STDMETHOD(SetAllParameters)(THIS_ LPCDS3DLISTENER parameters, DWORD apply) PURE;
    STDMETHOD(SetDistanceFactor)(THIS_ D3DVALUE factor, DWORD apply) PURE;
    STDMETHOD(SetDopplerFactor)(THIS_ D3DVALUE factor, DWORD apply) PURE;
    STDMETHOD(SetOrientation)(THIS_ D3DVALUE front_x, D3DVALUE front_y, D3DVALUE front_z, D3DVALUE top_x,
        D3DVALUE top_y, D3DVALUE top_z, DWORD apply) PURE;
    STDMETHOD(SetPosition)(THIS_ D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD apply) PURE;
    STDMETHOD(SetRolloffFactor)(THIS_ D3DVALUE factor, DWORD apply) PURE;
    STDMETHOD(SetVelocity)(THIS_ D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD apply) PURE;
    STDMETHOD(CommitDeferredSettings)(THIS) PURE;
};

#undef INTERFACE
#define INTERFACE IDirectSoundNotify
DECLARE_INTERFACE_(IDirectSoundNotify, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(SetNotificationPositions)(THIS_ DWORD count, LPCDSBPOSITIONNOTIFY positions) PURE;
};

#define DS3D_IMMEDIATE 0x00000000
#define DS3D_DEFERRED 0x00000001
#define DS3DMODE_NORMAL 0x00000000
#define DS3DMODE_HEADRELATIVE 0x00000001
#define DS3DMODE_DISABLE 0x00000002
#define DS3D_MINDISTANCEFACTOR FLT_MIN
#define DS3D_MAXDISTANCEFACTOR FLT_MAX
#define DS3D_DEFAULTDISTANCEFACTOR 1.0f
#define DS3D_MINROLLOFFFACTOR 0.0f
#define DS3D_MAXROLLOFFFACTOR 10.0f
#define DS3D_DEFAULTROLLOFFFACTOR 1.0f
#define DS3D_MINDOPPLERFACTOR 0.0f
#define DS3D_MAXDOPPLERFACTOR 10.0f
#define DS3D_DEFAULTDOPPLERFACTOR 1.0f
#define DS3D_DEFAULTMINDISTANCE 1.0f
#define DS3D_DEFAULTMAXDISTANCE 1000000000.0f
#define DS3D_MINCONEANGLE 0
#define DS3D_MAXCONEANGLE 360
#define DS3D_DEFAULTCONEANGLE 360
#define DS3D_DEFAULTCONEOUTSIDEVOLUME DSBVOLUME_MAX
#define DSBCAPS_LOCDEFER 0x00040000
#define DSBCAPS_TRUEPLAYPOSITION 0x00080000
#define DSBSTATUS_LOCHARDWARE 0x00000008
#define DSBSTATUS_LOCSOFTWARE 0x00000010
#define DSBSTATUS_TERMINATED 0x00000020
#define DSBPLAY_LOCHARDWARE 0x00000002
#define DSBPLAY_LOCSOFTWARE 0x00000004
#define DSERR_ACCESSDENIED E_ACCESSDENIED
#define DSERR_BUFFERTOOSMALL MAKE_DSHRESULT(180)
#define DSERR_OBJECTNOTFOUND MAKE_DSHRESULT(4449)
#define DSSPEAKER_COMBINED(config, geometry) ((DWORD)(((BYTE)(config)) | ((DWORD)((BYTE)(geometry))) << 16))
#define DSSPEAKER_CONFIG(value) ((BYTE)(value))
#define DSSPEAKER_GEOMETRY(value) ((BYTE)(((DWORD)(value) >> 16) & 0x00FF))
#define DSSPEAKER_5POINT1 6
#define DSSPEAKER_7POINT1 7

HRESULT WINAPI DirectSoundCreate8(LPCGUID guid, LPDIRECTSOUND8 *out, LPUNKNOWN outer);

RR95_EXTERN_C_END

#include "dscapture.h"

#endif
