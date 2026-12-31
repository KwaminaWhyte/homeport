/* The DirectShow filter graph, as far as games ask it to play a file. See mmstream.h, and strmif.h for filters. */
#ifndef __DSHOW_INCLUDED__
#define __DSHOW_INCLUDED__

#include <objbase.h>
#include <strmif.h>

RR95_EXTERN_C_BEGIN

typedef struct IEnumFilters IEnumFilters;
typedef struct IGraphBuilder IGraphBuilder;
typedef struct IBasicAudio IBasicAudio;
typedef LONG_PTR OAHWND, OAEVENT;
typedef LONG OAFilterState;
typedef double REFTIME; /* seconds */
enum { State_Stopped, State_Paused, State_Running };
enum { EC_COMPLETE = 1, EC_USERABORT = 2, EC_ERRORABORT = 3, EC_USER = 0x8000 };
enum { OAFALSE = 0, OATRUE = -1 };
enum { AM_SEEKING_NoPositioning = 0, AM_SEEKING_AbsolutePositioning = 1, AM_SEEKING_RelativePositioning = 2, AM_SEEKING_IncrementalPositioning = 3, AM_SEEKING_PositioningBitsMask = 3,
       AM_SEEKING_CanSeekAbsolute = 1, AM_SEEKING_CanSeekForwards = 2, AM_SEEKING_CanSeekBackwards = 4, AM_SEEKING_CanGetCurrentPos = 8,
       AM_SEEKING_CanGetStopPos = 0x10, AM_SEEKING_CanGetDuration = 0x20 };
#define VFW_E_NOT_CONNECTED ((HRESULT)0x80040209)
#define VFW_E_NOT_FOUND ((HRESULT)0x80040216)
#define VFW_E_CANNOT_RENDER ((HRESULT)0x80040218)
#define VFW_E_DUPLICATE_NAME ((HRESULT)0x8004022D)
#define VFW_E_WRONG_STATE ((HRESULT)0x80040227)
DEFINE_GUID(IID_IGraphBuilder, 0x56A868A9, 0x0AD4, 0x11CE, 0xB0, 0x3A, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70);
DEFINE_GUID(IID_IBasicAudio, 0x56A868B3, 0x0AD4, 0x11CE, 0xB0, 0x3A, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70);
DEFINE_GUID(IID_IFilterGraph, 0x56A8689F, 0x0AD4, 0x11CE, 0xB0, 0x3A, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70);
DEFINE_GUID(IID_IMediaControl, 0x56A868B1, 0x0AD4, 0x11CE, 0xB0, 0x3A, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70);
DEFINE_GUID(IID_IMediaPosition, 0x56A868B2, 0x0AD4, 0x11CE, 0xB0, 0x3A, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70);
DEFINE_GUID(IID_IVideoWindow, 0x56A868B4, 0x0AD4, 0x11CE, 0xB0, 0x3A, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70);
DEFINE_GUID(IID_IBasicVideo, 0x56A868B5, 0x0AD4, 0x11CE, 0xB0, 0x3A, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70);
DEFINE_GUID(IID_IMediaEvent, 0x56A868B6, 0x0AD4, 0x11CE, 0xB0, 0x3A, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70);
DEFINE_GUID(IID_IMediaEventEx, 0x56A868C0, 0x0AD4, 0x11CE, 0xB0, 0x3A, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70);
DEFINE_GUID(IID_IMediaSeeking, 0x36B73880, 0xC2C8, 0x11CF, 0x8B, 0x46, 0x00, 0x80, 0x5F, 0x6C, 0xEF, 0x60);
DEFINE_GUID(TIME_FORMAT_MEDIA_TIME, 0x7B785574, 0x8C82, 0x11CF, 0xBC, 0x0C, 0x00, 0xAA, 0x00, 0xAC, 0x74, 0xF6);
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

typedef struct IMediaControl IMediaControl;
#undef INTERFACE
#define INTERFACE IMediaControl
DECLARE_INTERFACE_(IMediaControl, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetTypeInfoCount)(THIS_ UINT *count) PURE;
    STDMETHOD(GetTypeInfo)(THIS_ UINT index, LCID locale, struct ITypeInfo **info) PURE;
    STDMETHOD(GetIDsOfNames)(THIS_ REFIID iid, LPWSTR *names, UINT count, LCID locale, LONG *ids) PURE;
    STDMETHOD(Invoke)(THIS_ LONG id, REFIID iid, LCID locale, WORD flags, void *parameters, void *result,
        void *exception, UINT *error) PURE;
    STDMETHOD(Run)(THIS) PURE;
    STDMETHOD(Pause)(THIS) PURE;
    STDMETHOD(Stop)(THIS) PURE;
    STDMETHOD(GetState)(THIS_ LONG wait, OAFilterState *state) PURE;
    STDMETHOD(RenderFile)(THIS_ BSTR file) PURE;
    STDMETHOD(AddSourceFilter)(THIS_ BSTR file, IUnknown **filter) PURE;
    STDMETHOD(get_FilterCollection)(THIS_ IUnknown **filters) PURE;
    STDMETHOD(get_RegFilterCollection)(THIS_ IUnknown **filters) PURE;
    STDMETHOD(StopWhenReady)(THIS) PURE;
};

typedef struct IMediaEvent IMediaEvent;
#undef INTERFACE
#define INTERFACE IMediaEvent
DECLARE_INTERFACE_(IMediaEvent, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetTypeInfoCount)(THIS_ UINT *count) PURE;
    STDMETHOD(GetTypeInfo)(THIS_ UINT index, LCID locale, struct ITypeInfo **info) PURE;
    STDMETHOD(GetIDsOfNames)(THIS_ REFIID iid, LPWSTR *names, UINT count, LCID locale, LONG *ids) PURE;
    STDMETHOD(Invoke)(THIS_ LONG id, REFIID iid, LCID locale, WORD flags, void *parameters, void *result,
        void *exception, UINT *error) PURE;
    STDMETHOD(GetEventHandle)(THIS_ OAEVENT *event) PURE;
    STDMETHOD(GetEvent)(THIS_ LONG *code, LONG_PTR *one, LONG_PTR *two, LONG wait) PURE;
    STDMETHOD(WaitForCompletion)(THIS_ LONG wait, LONG *code) PURE;
    STDMETHOD(CancelDefaultHandling)(THIS_ LONG code) PURE;
    STDMETHOD(RestoreDefaultHandling)(THIS_ LONG code) PURE;
    STDMETHOD(FreeEventParams)(THIS_ LONG code, LONG_PTR one, LONG_PTR two) PURE;
};

typedef struct IMediaEventEx IMediaEventEx;
#undef INTERFACE
#define INTERFACE IMediaEventEx
DECLARE_INTERFACE_(IMediaEventEx, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetTypeInfoCount)(THIS_ UINT *count) PURE;
    STDMETHOD(GetTypeInfo)(THIS_ UINT index, LCID locale, struct ITypeInfo **info) PURE;
    STDMETHOD(GetIDsOfNames)(THIS_ REFIID iid, LPWSTR *names, UINT count, LCID locale, LONG *ids) PURE;
    STDMETHOD(Invoke)(THIS_ LONG id, REFIID iid, LCID locale, WORD flags, void *parameters, void *result,
        void *exception, UINT *error) PURE;
    STDMETHOD(GetEventHandle)(THIS_ OAEVENT *event) PURE;
    STDMETHOD(GetEvent)(THIS_ LONG *code, LONG_PTR *one, LONG_PTR *two, LONG wait) PURE;
    STDMETHOD(WaitForCompletion)(THIS_ LONG wait, LONG *code) PURE;
    STDMETHOD(CancelDefaultHandling)(THIS_ LONG code) PURE;
    STDMETHOD(RestoreDefaultHandling)(THIS_ LONG code) PURE;
    STDMETHOD(FreeEventParams)(THIS_ LONG code, LONG_PTR one, LONG_PTR two) PURE;
    STDMETHOD(SetNotifyWindow)(THIS_ OAHWND window, LONG message, LONG_PTR data) PURE;
    STDMETHOD(SetNotifyFlags)(THIS_ LONG flags) PURE;
    STDMETHOD(GetNotifyFlags)(THIS_ LONG *flags) PURE;
};

typedef struct IVideoWindow IVideoWindow;
#undef INTERFACE
#define INTERFACE IVideoWindow
DECLARE_INTERFACE_(IVideoWindow, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetTypeInfoCount)(THIS_ UINT *count) PURE;
    STDMETHOD(GetTypeInfo)(THIS_ UINT index, LCID locale, struct ITypeInfo **info) PURE;
    STDMETHOD(GetIDsOfNames)(THIS_ REFIID iid, LPWSTR *names, UINT count, LCID locale, LONG *ids) PURE;
    STDMETHOD(Invoke)(THIS_ LONG id, REFIID iid, LCID locale, WORD flags, void *parameters, void *result,
        void *exception, UINT *error) PURE;
    STDMETHOD(put_Caption)(THIS_ BSTR text) PURE;
    STDMETHOD(get_Caption)(THIS_ BSTR *text) PURE;
    STDMETHOD(put_WindowStyle)(THIS_ LONG value) PURE;
    STDMETHOD(get_WindowStyle)(THIS_ LONG *value) PURE;
    STDMETHOD(put_WindowStyleEx)(THIS_ LONG value) PURE;
    STDMETHOD(get_WindowStyleEx)(THIS_ LONG *value) PURE;
    STDMETHOD(put_AutoShow)(THIS_ LONG value) PURE;
    STDMETHOD(get_AutoShow)(THIS_ LONG *value) PURE;
    STDMETHOD(put_WindowState)(THIS_ LONG value) PURE;
    STDMETHOD(get_WindowState)(THIS_ LONG *value) PURE;
    STDMETHOD(put_BackgroundPalette)(THIS_ LONG value) PURE;
    STDMETHOD(get_BackgroundPalette)(THIS_ LONG *value) PURE;
    STDMETHOD(put_Visible)(THIS_ LONG value) PURE;
    STDMETHOD(get_Visible)(THIS_ LONG *value) PURE;
    STDMETHOD(put_Left)(THIS_ LONG value) PURE;
    STDMETHOD(get_Left)(THIS_ LONG *value) PURE;
    STDMETHOD(put_Width)(THIS_ LONG value) PURE;
    STDMETHOD(get_Width)(THIS_ LONG *value) PURE;
    STDMETHOD(put_Top)(THIS_ LONG value) PURE;
    STDMETHOD(get_Top)(THIS_ LONG *value) PURE;
    STDMETHOD(put_Height)(THIS_ LONG value) PURE;
    STDMETHOD(get_Height)(THIS_ LONG *value) PURE;
    STDMETHOD(put_Owner)(THIS_ OAHWND value) PURE;
    STDMETHOD(get_Owner)(THIS_ OAHWND *value) PURE;
    STDMETHOD(put_MessageDrain)(THIS_ OAHWND value) PURE;
    STDMETHOD(get_MessageDrain)(THIS_ OAHWND *value) PURE;
    STDMETHOD(get_BorderColor)(THIS_ LONG *value) PURE;
    STDMETHOD(put_BorderColor)(THIS_ LONG value) PURE;
    STDMETHOD(get_FullScreenMode)(THIS_ LONG *value) PURE;
    STDMETHOD(put_FullScreenMode)(THIS_ LONG value) PURE;
    STDMETHOD(SetWindowForeground)(THIS_ LONG focus) PURE;
    STDMETHOD(NotifyOwnerMessage)(THIS_ OAHWND window, LONG message, LONG_PTR wparam, LONG_PTR lparam) PURE;
    STDMETHOD(SetWindowPosition)(THIS_ LONG left, LONG top, LONG width, LONG height) PURE;
    STDMETHOD(GetWindowPosition)(THIS_ LONG *left, LONG *top, LONG *width, LONG *height) PURE;
    STDMETHOD(GetMinIdealImageSize)(THIS_ LONG *width, LONG *height) PURE;
    STDMETHOD(GetMaxIdealImageSize)(THIS_ LONG *width, LONG *height) PURE;
    STDMETHOD(GetRestorePosition)(THIS_ LONG *left, LONG *top, LONG *width, LONG *height) PURE;
    STDMETHOD(HideCursor)(THIS_ LONG hide) PURE;
    STDMETHOD(IsCursorHidden)(THIS_ LONG *hidden) PURE;
};

typedef struct IBasicVideo IBasicVideo;
#undef INTERFACE
#define INTERFACE IBasicVideo
DECLARE_INTERFACE_(IBasicVideo, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetTypeInfoCount)(THIS_ UINT *count) PURE;
    STDMETHOD(GetTypeInfo)(THIS_ UINT index, LCID locale, struct ITypeInfo **info) PURE;
    STDMETHOD(GetIDsOfNames)(THIS_ REFIID iid, LPWSTR *names, UINT count, LCID locale, LONG *ids) PURE;
    STDMETHOD(Invoke)(THIS_ LONG id, REFIID iid, LCID locale, WORD flags, void *parameters, void *result,
        void *exception, UINT *error) PURE;
    STDMETHOD(get_AvgTimePerFrame)(THIS_ REFTIME *seconds) PURE;
    STDMETHOD(get_BitRate)(THIS_ LONG *rate) PURE;
    STDMETHOD(get_BitErrorRate)(THIS_ LONG *rate) PURE;
    STDMETHOD(get_VideoWidth)(THIS_ LONG *width) PURE;
    STDMETHOD(get_VideoHeight)(THIS_ LONG *height) PURE;
    STDMETHOD(put_SourceLeft)(THIS_ LONG value) PURE;
    STDMETHOD(get_SourceLeft)(THIS_ LONG *value) PURE;
    STDMETHOD(put_SourceWidth)(THIS_ LONG value) PURE;
    STDMETHOD(get_SourceWidth)(THIS_ LONG *value) PURE;
    STDMETHOD(put_SourceTop)(THIS_ LONG value) PURE;
    STDMETHOD(get_SourceTop)(THIS_ LONG *value) PURE;
    STDMETHOD(put_SourceHeight)(THIS_ LONG value) PURE;
    STDMETHOD(get_SourceHeight)(THIS_ LONG *value) PURE;
    STDMETHOD(put_DestinationLeft)(THIS_ LONG value) PURE;
    STDMETHOD(get_DestinationLeft)(THIS_ LONG *value) PURE;
    STDMETHOD(put_DestinationWidth)(THIS_ LONG value) PURE;
    STDMETHOD(get_DestinationWidth)(THIS_ LONG *value) PURE;
    STDMETHOD(put_DestinationTop)(THIS_ LONG value) PURE;
    STDMETHOD(get_DestinationTop)(THIS_ LONG *value) PURE;
    STDMETHOD(put_DestinationHeight)(THIS_ LONG value) PURE;
    STDMETHOD(get_DestinationHeight)(THIS_ LONG *value) PURE;
    STDMETHOD(SetSourcePosition)(THIS_ LONG left, LONG top, LONG width, LONG height) PURE;
    STDMETHOD(GetSourcePosition)(THIS_ LONG *left, LONG *top, LONG *width, LONG *height) PURE;
    STDMETHOD(SetDefaultSourcePosition)(THIS) PURE;
    STDMETHOD(SetDestinationPosition)(THIS_ LONG left, LONG top, LONG width, LONG height) PURE;
    STDMETHOD(GetDestinationPosition)(THIS_ LONG *left, LONG *top, LONG *width, LONG *height) PURE;
    STDMETHOD(SetDefaultDestinationPosition)(THIS) PURE;
    STDMETHOD(GetVideoSize)(THIS_ LONG *width, LONG *height) PURE;
    STDMETHOD(GetVideoPaletteEntries)(THIS_ LONG start, LONG count, LONG *got, LONG *palette) PURE;
    STDMETHOD(GetCurrentImage)(THIS_ LONG *size, LONG *image) PURE;
    STDMETHOD(IsUsingDefaultSource)(THIS) PURE;
    STDMETHOD(IsUsingDefaultDestination)(THIS) PURE;
};

typedef struct IMediaPosition IMediaPosition;
#undef INTERFACE
#define INTERFACE IMediaPosition
DECLARE_INTERFACE_(IMediaPosition, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetTypeInfoCount)(THIS_ UINT *count) PURE;
    STDMETHOD(GetTypeInfo)(THIS_ UINT index, LCID locale, struct ITypeInfo **info) PURE;
    STDMETHOD(GetIDsOfNames)(THIS_ REFIID iid, LPWSTR *names, UINT count, LCID locale, LONG *ids) PURE;
    STDMETHOD(Invoke)(THIS_ LONG id, REFIID iid, LCID locale, WORD flags, void *parameters, void *result,
        void *exception, UINT *error) PURE;
    STDMETHOD(get_Duration)(THIS_ REFTIME *seconds) PURE;
    STDMETHOD(put_CurrentPosition)(THIS_ REFTIME value) PURE;
    STDMETHOD(get_CurrentPosition)(THIS_ REFTIME *value) PURE;
    STDMETHOD(get_StopTime)(THIS_ REFTIME *value) PURE;
    STDMETHOD(put_StopTime)(THIS_ REFTIME value) PURE;
    STDMETHOD(get_PrerollTime)(THIS_ REFTIME *value) PURE;
    STDMETHOD(put_PrerollTime)(THIS_ REFTIME value) PURE;
    STDMETHOD(put_Rate)(THIS_ double value) PURE;
    STDMETHOD(get_Rate)(THIS_ double *value) PURE;
    STDMETHOD(CanSeekForward)(THIS_ LONG *can) PURE;
    STDMETHOD(CanSeekBackward)(THIS_ LONG *can) PURE;
};

typedef struct IMediaSeeking IMediaSeeking;
#undef INTERFACE
#define INTERFACE IMediaSeeking
DECLARE_INTERFACE_(IMediaSeeking, IUnknown)
{
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetCapabilities)(THIS_ DWORD *can) PURE;
    STDMETHOD(CheckCapabilities)(THIS_ DWORD *can) PURE;
    STDMETHOD(IsFormatSupported)(THIS_ const GUID *format) PURE;
    STDMETHOD(QueryPreferredFormat)(THIS_ GUID *format) PURE;
    STDMETHOD(GetTimeFormat)(THIS_ GUID *format) PURE;
    STDMETHOD(IsUsingTimeFormat)(THIS_ const GUID *format) PURE;
    STDMETHOD(SetTimeFormat)(THIS_ const GUID *format) PURE;
    STDMETHOD(GetDuration)(THIS_ LONGLONG *at) PURE;
    STDMETHOD(GetStopPosition)(THIS_ LONGLONG *at) PURE;
    STDMETHOD(GetCurrentPosition)(THIS_ LONGLONG *at) PURE;
    STDMETHOD(ConvertTimeFormat)(THIS_ LONGLONG *to, const GUID *to_format, LONGLONG from, const GUID *from_format) PURE;
    STDMETHOD(SetPositions)(THIS_ LONGLONG *at, DWORD how, LONGLONG *stop, DWORD stop_how) PURE;
    STDMETHOD(GetPositions)(THIS_ LONGLONG *at, LONGLONG *stop) PURE;
    STDMETHOD(GetAvailable)(THIS_ LONGLONG *first, LONGLONG *last) PURE;
    STDMETHOD(SetRate)(THIS_ double rate) PURE;
    STDMETHOD(GetRate)(THIS_ double *rate) PURE;
    STDMETHOD(GetPreroll)(THIS_ LONGLONG *preroll) PURE;
};

RR95_EXTERN_C_END

#endif
