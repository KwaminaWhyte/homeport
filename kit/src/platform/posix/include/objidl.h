#include <windows.h> /* before the guard: windows.h brings this file itself */
/* Streams, from Microsoft's documentation. */
#ifndef __objidl_h__
#define __objidl_h__

#include <objbase.h>

RR95_EXTERN_C_BEGIN

typedef struct IStream IStream, *LPSTREAM;
typedef struct tagSTATSTG {
    LPWSTR pwcsName;
    DWORD type;
    ULARGE_INTEGER cbSize;
    FILETIME mtime;
    FILETIME ctime;
    FILETIME atime;
    DWORD grfMode;
    DWORD grfLocksSupported;
    CLSID clsid;
    DWORD grfStateBits;
    DWORD reserved;
} STATSTG;
typedef enum tagSTREAM_SEEK { STREAM_SEEK_SET = 0, STREAM_SEEK_CUR = 1, STREAM_SEEK_END = 2 } STREAM_SEEK;

#undef INTERFACE
#define INTERFACE ISequentialStream
DECLARE_INTERFACE_(ISequentialStream, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(Read)(THIS_ void *data, ULONG bytes, ULONG *read) PURE;
    STDMETHOD(Write)(THIS_ const void *data, ULONG bytes, ULONG *written) PURE;
};
#undef INTERFACE
#define INTERFACE IStream
DECLARE_INTERFACE_(IStream, ISequentialStream)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(Read)(THIS_ void *data, ULONG bytes, ULONG *read) PURE;
    STDMETHOD(Write)(THIS_ const void *data, ULONG bytes, ULONG *written) PURE;
    STDMETHOD(Seek)(THIS_ LARGE_INTEGER move, DWORD origin, ULARGE_INTEGER *position) PURE;
    STDMETHOD(SetSize)(THIS_ ULARGE_INTEGER size) PURE;
    STDMETHOD(CopyTo)(THIS_ IStream *to, ULARGE_INTEGER bytes, ULARGE_INTEGER *read, ULARGE_INTEGER *written) PURE;
    STDMETHOD(Commit)(THIS_ DWORD flags) PURE;
    STDMETHOD(Revert)(THIS) PURE;
    STDMETHOD(LockRegion)(THIS_ ULARGE_INTEGER offset, ULARGE_INTEGER bytes, DWORD type) PURE;
    STDMETHOD(UnlockRegion)(THIS_ ULARGE_INTEGER offset, ULARGE_INTEGER bytes, DWORD type) PURE;
    STDMETHOD(Stat)(THIS_ STATSTG *stat, DWORD flags) PURE;
    STDMETHOD(Clone)(THIS_ IStream **copy) PURE;
};

HRESULT WINAPI CreateStreamOnHGlobal(HGLOBAL memory, BOOL delete_on_release, LPSTREAM *stream);
HRESULT WINAPI GetHGlobalFromStream(LPSTREAM stream, HGLOBAL *memory);

RR95_EXTERN_C_END

#endif
