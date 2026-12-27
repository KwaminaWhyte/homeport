/* DirectPlay needs a network service that is not here. Programs are told so and can go on without it. */
#include <windows.h>

#define DPERR_UNAVAILABLE MAKE_HRESULT(1, 0x877, 250)

HRESULT WINAPI DirectPlayCreate(LPGUID provider, void **out, void *outer)
{
    (void)provider, (void)outer;
    if (!out) return E_INVALIDARG;
    *out = NULL;
    return DPERR_UNAVAILABLE;
}

/* Lists no service providers. */
HRESULT WINAPI DirectPlayEnumerateA(FARPROC callback, LPVOID context)
{
    (void)context;
    return callback ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI DirectPlayEnumerate(FARPROC callback, LPVOID context) { return DirectPlayEnumerateA(callback, context); }
HRESULT WINAPI DirectPlayLobbyCreateA(LPGUID provider, void **out, void *outer, LPVOID data, DWORD size)
{
    (void)data, (void)size;
    return DirectPlayCreate(provider, out, outer);
}
