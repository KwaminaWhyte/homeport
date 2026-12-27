/* The parts of COM a game uses without a server: apartments, memory, identifiers as text, BSTR. */
#include "internal.h"

#include <ole2.h>
#include <oleauto.h>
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

/* No classes are registered. The kit's own objects come from their creation functions, such as DirectSoundCreate. */
HRESULT WINAPI CoCreateInstance(REFCLSID clsid, LPUNKNOWN outer, DWORD context, REFIID iid, LPVOID *out)
{
    (void)clsid, (void)outer, (void)context, (void)iid;
    if (!out) return E_POINTER;
    *out = NULL;
    return apartments ? REGDB_E_CLASSNOTREG : CO_E_NOTINITIALIZED;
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
