/* The parts of COM a game uses without a server: apartments, memory, identifiers as text, BSTR,
 * and the small set of kit-implemented classes CoCreateInstance can make. */
#include "internal.h"

#include <dinput.h>
#include <dmusici.h>
#include <dshow.h>
#include <dsound.h>
#include <dxfile.h>
#include <ole2.h>
#include <oleauto.h>
#include <wincodec.h>
#include <stdio.h>
#include <stdlib.h>

const GUID GUID_NULL = {0};
RR95_WEAK const IID IID_IUnknown = {0, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};

static _Thread_local int apartments;

HRESULT WINAPI CoInitializeEx(LPVOID reserved, DWORD model)
{
    (void)reserved, (void)model;
    return apartments++ ? S_FALSE : S_OK;
}
HRESULT WINAPI CoInitialize(LPVOID reserved) { return CoInitializeEx(reserved, COINIT_APARTMENTTHREADED); }
void WINAPI CoUninitialize(void) { if (apartments) --apartments; }
HRESULT WINAPI OleInitialize(LPVOID reserved) { return CoInitialize(reserved); }
void WINAPI OleUninitialize(void) { CoUninitialize(); }

static int same_guid(const GUID *one, const GUID *two) { return memcmp(one, two, sizeof(GUID)) == 0; }

static void release_interface(void *object)
{
    IUnknown *unknown = object;
    if (unknown && unknown->lpVtbl && unknown->lpVtbl->Release) unknown->lpVtbl->Release(unknown);
}

static HRESULT create_direct_sound(const GUID *iid, IUnknown *outer, LPVOID *out, const char **type, int modern)
{
    LPDIRECTSOUND8 sound = NULL;
    HRESULT result = DirectSoundCreate8(NULL, &sound, outer);
    if (FAILED(result)) return result;
    if (same_guid(iid, &IID_IDirectSound8)) {
        *out = sound;
        if (type) *type = "IDirectSound8";
        return S_OK;
    }
    if (same_guid(iid, &IID_IDirectSound)) {
        *out = sound;
        if (type) *type = "IDirectSound";
        return S_OK;
    }
    if (same_guid(iid, &IID_IUnknown)) {
        *out = sound;
        if (type) *type = modern ? "IDirectSound8" : "IDirectSound";
        return S_OK;
    }
    release_interface(sound);
    return E_NOINTERFACE;
}
static HRESULT create_direct_sound8(const GUID *iid, IUnknown *outer, LPVOID *out, const char **type)
{
    return create_direct_sound(iid, outer, out, type, 1);
}
static HRESULT create_direct_sound7(const GUID *iid, IUnknown *outer, LPVOID *out, const char **type)
{
    return create_direct_sound(iid, outer, out, type, 0);
}

static HRESULT create_direct_input8(const GUID *iid, IUnknown *outer, LPVOID *out, const char **type)
{
    HRESULT result = DirectInput8Create(NULL, 0x0800, iid, out, outer);
    if (SUCCEEDED(result) && type) *type = same_guid(iid, &IID_IDirectInput8W) ? "IDirectInput8W" : "IDirectInput8A";
    return result;
}
static HRESULT create_direct_input7(const GUID *iid, IUnknown *outer, LPVOID *out, const char **type)
{
    HRESULT result = DirectInputCreateEx(NULL, 0x0700, iid, out, outer);
    if (SUCCEEDED(result) && type) {
        if (same_guid(iid, &IID_IDirectInput7A) || same_guid(iid, &IID_IDirectInput2A)) *type = "IDirectInput7A";
        else *type = "IDirectInputA";
    }
    return result;
}

HRESULT kit_make_xaudio2(const GUID *clsid, const GUID *iid, IUnknown *outer, LPVOID *out, const char **type); /* xaudio2/create.cpp */
HRESULT kit_make_film_graph(const GUID *iid, IUnknown *outer, LPVOID *out, const char **type); /* dshow/film_graph.cpp */
HRESULT kit_make_film_stream(const GUID *iid, IUnknown *outer, LPVOID *out, const char **type); /* dshow/film_stream.cpp */
HRESULT kit_make_x_files(const GUID *iid, IUnknown *outer, LPVOID *out, const char **type); /* d3dxof/x_objects.cpp */
HRESULT kit_make_sound_devices(const GUID *iid, IUnknown *outer, LPVOID *out, const char **type); /* wasapi/devices.cpp */
HRESULT kit_make_wic_factory(const GUID *iid, IUnknown *outer, LPVOID *out, const char **type); /* gdiplus/wic.cpp */
HRESULT kit_make_music_performance(const GUID *iid, IUnknown *outer, LPVOID *out, const char **type); /* dmusic/ */
HRESULT kit_make_music_loader(const GUID *iid, IUnknown *outer, LPVOID *out, const char **type);
HRESULT kit_make_music_segment(const GUID *iid, IUnknown *outer, LPVOID *out, const char **type);
HRESULT kit_make_sound_capture(const GUID *iid, IUnknown *outer, LPVOID *out, const char **type);
static const GUID SOUND_DEVICES = {0xBCDE0395, 0xE52F, 0x467C, {0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E}}; /* CLSID_MMDeviceEnumerator */
static const GUID MULTIMEDIA_STREAM = {0x49C47CE5, 0x9BA4, 0x11D0, {0x82, 0x12, 0x00, 0xC0, 0x4F, 0xC3, 0x2C, 0x45}}; /* CLSID_AMMultiMediaStream */

/* The roots of DirectSound, DirectInput, DirectMusic and DirectShow. DirectPlayCreate reports DPERR_UNAVAILABLE, so its classes stay out. */
typedef HRESULT (*create_class)(const GUID *iid, IUnknown *outer, LPVOID *out, const char **type);
static const struct {
    const GUID *clsid;
    create_class create;
} CLASSES[] = {
    {&CLSID_DirectSound8, create_direct_sound8},
    {&CLSID_DirectSound, create_direct_sound7},
    {&CLSID_DirectSoundCapture, kit_make_sound_capture},
    {&CLSID_DirectSoundCapture8, kit_make_sound_capture},
    {&CLSID_DirectInput8, create_direct_input8},
    {&CLSID_DirectInput, create_direct_input7},
    {&CLSID_DirectMusicPerformance, kit_make_music_performance},
    {&CLSID_DirectMusicLoader, kit_make_music_loader},
    {&CLSID_DirectMusicSegment, kit_make_music_segment},
    {&CLSID_FilterGraph, kit_make_film_graph},
    {&MULTIMEDIA_STREAM, kit_make_film_stream},
    {&CLSID_CDirectXFile, kit_make_x_files},
    {&SOUND_DEVICES, kit_make_sound_devices},
    {&CLSID_WICImagingFactory1, kit_make_wic_factory},
    {&CLSID_WICImagingFactory2, kit_make_wic_factory},
};

/* Both built code and the converted bridge use this function, so classes behave the same either way. */
HRESULT rr95_com_create_instance(const GUID *clsid, IUnknown *outer, DWORD context, const GUID *iid, void **out, const char **type)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (type) *type = NULL;
    if (!clsid || !iid) return E_POINTER;
    if (!apartments) return CO_E_NOTINITIALIZED;
    for (size_t i = 0; i < sizeof CLASSES / sizeof *CLASSES; ++i) {
        if (!same_guid(clsid, CLASSES[i].clsid)) continue;
        if (!(context & (CLSCTX_INPROC_SERVER | CLSCTX_INPROC_HANDLER))) return REGDB_E_CLASSNOTREG;
        return CLASSES[i].create(iid, outer, out, type);
    }
    return context & (CLSCTX_INPROC_SERVER | CLSCTX_INPROC_HANDLER) ? kit_make_xaudio2(clsid, iid, outer, out, type) : REGDB_E_CLASSNOTREG;
}

HRESULT WINAPI CoCreateInstance(REFCLSID clsid, LPUNKNOWN outer, DWORD context, REFIID iid, LPVOID *out)
{
    return rr95_com_create_instance(clsid, outer, context, iid, out, NULL);
}

HRESULT WINAPI CoCreateGuid(GUID *guid)
{
    if (!guid) return E_POINTER;
    arc4random_buf(guid, sizeof *guid);
    guid->Data3 = (WORD)((guid->Data3 & 0x0FFF) | 0x4000);
    guid->Data4[0] = (BYTE)((guid->Data4[0] & 0x3F) | 0x80);
    return S_OK;
}

int WINAPI StringFromGUID2(REFGUID guid, LPWSTR text, int size)
{
    char narrow[40];
    if (!guid || !text || size < 39) return 0;
    const BYTE *b = guid->Data4;
    snprintf(narrow, sizeof narrow, "{%08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}", (unsigned)guid->Data1, guid->Data2,
             guid->Data3, b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7]);
    for (int i = 0; i < 39; ++i) text[i] = (WCHAR)narrow[i];
    return 39;
}

HRESULT WINAPI StringFromCLSID(REFCLSID clsid, LPWSTR *text)
{
    if (!text || !(*text = CoTaskMemAlloc(39 * sizeof(WCHAR)))) return E_OUTOFMEMORY;
    return StringFromGUID2(clsid, *text, 39) ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI IIDFromString(const WCHAR *text, IID *iid)
{
    char narrow[40] = "";
    unsigned a, b, c, d[8];
    int end = 0;
    if (!iid) return E_INVALIDARG;
    *iid = GUID_NULL;
    if (!text) return S_OK;
    for (int i = 0; i < 39 && text[i]; ++i) narrow[i] = text[i] < 0x80 ? (char)text[i] : '?';
    int fields = sscanf(narrow, "{%8x-%4x-%4x-%2x%2x-%2x%2x%2x%2x%2x%2x}%n", &a, &b, &c, &d[0], &d[1], &d[2], &d[3], &d[4],
                        &d[5], &d[6], &d[7], &end);
    if (fields != 11 || end != 38) return E_INVALIDARG;
    iid->Data1 = a, iid->Data2 = (WORD)b, iid->Data3 = (WORD)c;
    for (int i = 0; i < 8; ++i) iid->Data4[i] = (BYTE)d[i];
    return S_OK;
}

HRESULT WINAPI CLSIDFromString(const WCHAR *text, CLSID *clsid)
{
    HRESULT result = IIDFromString(text, clsid);
    return result == E_INVALIDARG ? _HRESULT_TYPEDEF_(0x800401F3) /* CO_E_CLASSSTRING */ : result;
}

LPVOID WINAPI CoTaskMemAlloc(SIZE_T bytes) { return malloc(bytes ? bytes : 1); }
LPVOID WINAPI CoTaskMemRealloc(LPVOID memory, SIZE_T bytes) { return realloc(memory, bytes); }
void WINAPI CoTaskMemFree(LPVOID memory) { free(memory); }

/* A BSTR points past a count of its bytes, and ends with a zero character. */
typedef struct { uint64_t bytes; WCHAR text[]; } Text;

BSTR WINAPI SysAllocStringLen(const OLECHAR *text, UINT length)
{
    Text *copy = calloc(1, sizeof *copy + ((size_t)length + 1) * sizeof(WCHAR));
    if (!copy) return NULL;
    ((DWORD *)copy)[1] = length * (DWORD)sizeof(WCHAR);
    if (text) memcpy(copy->text, text, length * sizeof(WCHAR));
    return copy->text;
}

BSTR WINAPI SysAllocString(const OLECHAR *text)
{
    UINT length = 0;
    while (text && text[length]) ++length;
    return text ? SysAllocStringLen(text, length) : NULL;
}

void WINAPI SysFreeString(BSTR text) { if (text) free((char *)text - offsetof(Text, text)); }
UINT WINAPI SysStringLen(BSTR text) { return text ? ((DWORD *)(void *)text)[-1] / (UINT)sizeof(WCHAR) : 0; }
