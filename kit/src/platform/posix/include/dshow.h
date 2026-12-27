/* The DirectShow filter graph, as far as games ask it to play a file. See mmstream.h. */
#ifndef __DSHOW_INCLUDED__
#define __DSHOW_INCLUDED__

#include <objbase.h>

RR95_EXTERN_C_BEGIN

typedef struct IBaseFilter IBaseFilter;
typedef struct IEnumFilters IEnumFilters;
typedef struct IGraphBuilder IGraphBuilder;
typedef struct IBasicAudio IBasicAudio;
DEFINE_GUID(IID_IGraphBuilder, 0x56A868A9, 0x0AD4, 0x11CE, 0xB0, 0x3A, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70);
DEFINE_GUID(IID_IBasicAudio, 0x56A868B3, 0x0AD4, 0x11CE, 0xB0, 0x3A, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70);
DEFINE_GUID(CLSID_FilterGraph, 0xE436EBB3, 0x524F, 0x11CE, 0x9F, 0x53, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70);

#undef INTERFACE
#define INTERFACE IEnumFilters
DECLARE_INTERFACE_(IEnumFilters, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(Next)(THIS_ ULONG count, IBaseFilter **filters, ULONG *fetched) PURE;
    STDMETHOD(Skip)(THIS_ ULONG count) PURE;
    STDMETHOD(Reset)(THIS) PURE;
    STDMETHOD(Clone)(THIS_ IEnumFilters **copy) PURE;
};

#undef INTERFACE
#define INTERFACE IGraphBuilder
DECLARE_INTERFACE_(IGraphBuilder, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(AddFilter)(THIS_ IBaseFilter *filter, LPCWSTR name) PURE;
    STDMETHOD(RemoveFilter)(THIS_ IBaseFilter *filter) PURE;
    STDMETHOD(EnumFilters)(THIS_ IEnumFilters **filters) PURE;
    STDMETHOD(FindFilterByName)(THIS_ LPCWSTR name, IBaseFilter **filter) PURE;
    STDMETHOD(ConnectDirect)(THIS_ struct IPin *out, struct IPin *in, const void *type) PURE;
    STDMETHOD(Reconnect)(THIS_ struct IPin *pin) PURE;
    STDMETHOD(Disconnect)(THIS_ struct IPin *pin) PURE;
    STDMETHOD(SetDefaultSyncSource)(THIS) PURE;
    STDMETHOD(Connect)(THIS_ struct IPin *out, struct IPin *in) PURE;
    STDMETHOD(Render)(THIS_ struct IPin *pin) PURE;
    STDMETHOD(RenderFile)(THIS_ LPCWSTR file, LPCWSTR playlist) PURE;
    STDMETHOD(AddSourceFilter)(THIS_ LPCWSTR file, LPCWSTR name, IBaseFilter **filter) PURE;
    STDMETHOD(SetLogFile)(THIS_ DWORD_PTR file) PURE;
    STDMETHOD(Abort)(THIS) PURE;
    STDMETHOD(ShouldOperationContinue)(THIS) PURE;
};

#undef INTERFACE
#define INTERFACE IBasicAudio
DECLARE_INTERFACE_(IBasicAudio, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetTypeInfoCount)(THIS_ UINT *count) PURE;
    STDMETHOD(GetTypeInfo)(THIS_ UINT index, LCID locale, struct ITypeInfo **info) PURE;
    STDMETHOD(GetIDsOfNames)(THIS_ REFIID iid, LPWSTR *names, UINT count, LCID locale, LONG *ids) PURE;
    STDMETHOD(Invoke)(THIS_ LONG id, REFIID iid, LCID locale, WORD flags, void *parameters, void *result,
        void *exception, UINT *error) PURE;
    STDMETHOD(put_Volume)(THIS_ LONG volume) PURE;
    STDMETHOD(get_Volume)(THIS_ LONG *volume) PURE;
    STDMETHOD(put_Balance)(THIS_ LONG balance) PURE;
    STDMETHOD(get_Balance)(THIS_ LONG *balance) PURE;
};

RR95_EXTERN_C_END

#endif
