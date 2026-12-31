/* DirectSound's recording side, from Microsoft's documentation. Included at the end of dsound8.h. */
#ifndef RR95_DSCAPTURE_H
#define RR95_DSCAPTURE_H

RR95_EXTERN_C_BEGIN

DEFINE_GUID(CLSID_DirectSoundCapture, 0xB0210780, 0x89CD, 0x11D0, 0xAF, 0x08, 0x00, 0xA0, 0xC9, 0x25, 0xCD, 0x16);
DEFINE_GUID(CLSID_DirectSoundCapture8, 0xE4BCAC13, 0x7F99, 0x4908, 0x9A, 0x8E, 0x74, 0xE3, 0xBF, 0x24, 0xB6, 0xE1);
DEFINE_GUID(IID_IDirectSoundCapture, 0xB0210781, 0x89CD, 0x11D0, 0xAF, 0x08, 0x00, 0xA0, 0xC9, 0x25, 0xCD, 0x16);
DEFINE_GUID(IID_IDirectSoundCaptureBuffer, 0xB0210782, 0x89CD, 0x11D0, 0xAF, 0x08, 0x00, 0xA0, 0xC9, 0x25, 0xCD, 0x16);
DEFINE_GUID(IID_IDirectSoundCaptureBuffer8, 0x00990DF4, 0x0DBB, 0x4872, 0x83, 0x3E, 0x6D, 0x30, 0x3E, 0x80, 0xAE, 0xB6);
#define IID_IDirectSoundCapture8 IID_IDirectSoundCapture

typedef struct IDirectSoundCapture IDirectSoundCapture, *LPDIRECTSOUNDCAPTURE;
typedef struct IDirectSoundCaptureBuffer IDirectSoundCaptureBuffer, *LPDIRECTSOUNDCAPTUREBUFFER;
typedef struct IDirectSoundCaptureBuffer8 IDirectSoundCaptureBuffer8, *LPDIRECTSOUNDCAPTUREBUFFER8;
#define IDirectSoundCapture8 IDirectSoundCapture
#define LPDIRECTSOUNDCAPTURE8 LPDIRECTSOUNDCAPTURE

typedef struct _DSCEFFECTDESC {
    DWORD dwSize;
    DWORD dwFlags;
    GUID guidDSCFXClass;
    GUID guidDSCFXInstance;
    DWORD dwReserved1;
    DWORD dwReserved2;
} DSCEFFECTDESC, *LPDSCEFFECTDESC;
typedef struct _DSCBUFFERDESC1 {
    DWORD dwSize;
    DWORD dwFlags;
    DWORD dwBufferBytes;
    DWORD dwReserved;
    LPWAVEFORMATEX lpwfxFormat;
} DSCBUFFERDESC1, *LPDSCBUFFERDESC1;
typedef struct _DSCBUFFERDESC {
    DWORD dwSize;
    DWORD dwFlags;
    DWORD dwBufferBytes;
    DWORD dwReserved;
    LPWAVEFORMATEX lpwfxFormat;
    DWORD dwFXCount; /* since DirectX 8 */
    LPDSCEFFECTDESC lpDSCFXDesc;
} DSCBUFFERDESC, *LPDSCBUFFERDESC;
typedef const DSCBUFFERDESC *LPCDSCBUFFERDESC;
typedef struct _DSCCAPS {
    DWORD dwSize;
    DWORD dwFlags;
    DWORD dwFormats;
    DWORD dwChannels;
} DSCCAPS, *LPDSCCAPS;
typedef struct _DSCBCAPS {
    DWORD dwSize;
    DWORD dwFlags;
    DWORD dwBufferBytes;
    DWORD dwReserved;
} DSCBCAPS, *LPDSCBCAPS;

#define DSCCAPS_EMULDRIVER 0x00000020
#define DSCCAPS_CERTIFIED 0x00000040
#define DSCCAPS_MULTIPLECAPTURE 0x00000001
#define DSCBCAPS_WAVEMAPPED 0x80000000
#define DSCBCAPS_CTRLFX 0x00000200
#define DSCBLOCK_ENTIREBUFFER 0x00000001
#define DSCBSTATUS_CAPTURING 0x00000001
#define DSCBSTATUS_LOOPING 0x00000002
#define DSCBSTART_LOOPING 0x00000001

#undef INTERFACE
#define INTERFACE IDirectSoundCapture
DECLARE_INTERFACE_(IDirectSoundCapture, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(CreateCaptureBuffer)(THIS_ LPCDSCBUFFERDESC desc, LPDIRECTSOUNDCAPTUREBUFFER *out, LPUNKNOWN outer) PURE;
    STDMETHOD(GetCaps)(THIS_ LPDSCCAPS caps) PURE;
    STDMETHOD(Initialize)(THIS_ LPCGUID device) PURE;
};

#undef INTERFACE
#define INTERFACE IDirectSoundCaptureBuffer
DECLARE_INTERFACE_(IDirectSoundCaptureBuffer, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetCaps)(THIS_ LPDSCBCAPS caps) PURE;
    STDMETHOD(GetCurrentPosition)(THIS_ LPDWORD capture, LPDWORD read) PURE;
    STDMETHOD(GetFormat)(THIS_ LPWAVEFORMATEX format, DWORD room, LPDWORD written) PURE;
    STDMETHOD(GetStatus)(THIS_ LPDWORD status) PURE;
    STDMETHOD(Initialize)(THIS_ LPDIRECTSOUNDCAPTURE capture, LPCDSCBUFFERDESC desc) PURE;
    STDMETHOD(Lock)(THIS_ DWORD offset, DWORD bytes, LPVOID *first, LPDWORD first_bytes, LPVOID *second, LPDWORD second_bytes, DWORD flags) PURE;
    STDMETHOD(Start)(THIS_ DWORD flags) PURE;
    STDMETHOD(Stop)(THIS) PURE;
    STDMETHOD(Unlock)(THIS_ LPVOID first, DWORD first_bytes, LPVOID second, DWORD second_bytes) PURE;
};

#undef INTERFACE
#define INTERFACE IDirectSoundCaptureBuffer8
DECLARE_INTERFACE_(IDirectSoundCaptureBuffer8, IDirectSoundCaptureBuffer)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetCaps)(THIS_ LPDSCBCAPS caps) PURE;
    STDMETHOD(GetCurrentPosition)(THIS_ LPDWORD capture, LPDWORD read) PURE;
    STDMETHOD(GetFormat)(THIS_ LPWAVEFORMATEX format, DWORD room, LPDWORD written) PURE;
    STDMETHOD(GetStatus)(THIS_ LPDWORD status) PURE;
    STDMETHOD(Initialize)(THIS_ LPDIRECTSOUNDCAPTURE capture, LPCDSCBUFFERDESC desc) PURE;
    STDMETHOD(Lock)(THIS_ DWORD offset, DWORD bytes, LPVOID *first, LPDWORD first_bytes, LPVOID *second, LPDWORD second_bytes, DWORD flags) PURE;
    STDMETHOD(Start)(THIS_ DWORD flags) PURE;
    STDMETHOD(Stop)(THIS) PURE;
    STDMETHOD(Unlock)(THIS_ LPVOID first, DWORD first_bytes, LPVOID second, DWORD second_bytes) PURE;
    STDMETHOD(GetObjectInPath)(THIS_ REFGUID object, DWORD index, REFGUID iid, LPVOID *out) PURE;
    STDMETHOD(GetFXStatus)(THIS_ DWORD count, LPDWORD status) PURE;
};

typedef BOOL(CALLBACK *KitSoundDeviceA)(LPGUID device, LPCSTR name, LPCSTR module, LPVOID context);
typedef BOOL(CALLBACK *KitSoundDeviceW)(LPGUID device, LPCWSTR name, LPCWSTR module, LPVOID context);
HRESULT WINAPI DirectSoundCaptureCreate(LPCGUID device, LPDIRECTSOUNDCAPTURE *out, LPUNKNOWN outer);
HRESULT WINAPI DirectSoundCaptureCreate8(LPCGUID device, LPDIRECTSOUNDCAPTURE *out, LPUNKNOWN outer);
HRESULT WINAPI DirectSoundCaptureEnumerateA(KitSoundDeviceA each, LPVOID context);
HRESULT WINAPI DirectSoundCaptureEnumerateW(KitSoundDeviceW each, LPVOID context);

RR95_EXTERN_C_END

#endif
