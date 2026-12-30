// DirectShow's film player: the methods of the graph in kit/src/dshow, in the order Windows has them.
// Filters can only be ones that the program wrote itself (bridge_film_filters.cpp). What else deals in filters and pins says E_NOTIMPL here
// as it does there.
#include "bridge.h"
#include "bridge_film_filters.h"

#include <dshow.h>

namespace {

template <int Slots> void film_refuse(Cpu *c) { finish(c, static_cast<uint32_t>(E_NOTIMPL), 1 + Slots); }

// A double by value takes two places on the stack.
template <class T, HRESULT (WINAPI T::*Method)(double)> void film_number(Cpu *c)
{
    const uint32_t halves[] = {argument(c, 1), argument(c, 2)};
    double value;
    std::memcpy(&value, halves, sizeof value);
    finish(c, static_cast<uint32_t>((static_cast<T *>(com_object(argument(c, 0)))->*Method)(value)), 3);
}

// These write numbers that are as wide as a pointer.
template <HRESULT (WINAPI IVideoWindow::*Method)(OAHWND *)> void film_window(Cpu *c)
{
    OAHWND window = 0;
    HRESULT result = (static_cast<IVideoWindow *>(com_object(argument(c, 0)))->*Method)(&window);
    M32(argument(c, 1)) = number_of(reinterpret_cast<void *>(window));
    finish(c, static_cast<uint32_t>(result), 2);
}
void film_event_handle(Cpu *c)
{
    OAEVENT event = 0;
    HRESULT result = static_cast<IMediaEventEx *>(com_object(argument(c, 0)))->GetEventHandle(&event);
    M32(argument(c, 1)) = number_of(reinterpret_cast<void *>(event));
    finish(c, static_cast<uint32_t>(result), 2);
}
void film_event(Cpu *c)
{
    LONG code = 0;
    LONG_PTR one = 0, two = 0;
    HRESULT result = static_cast<IMediaEventEx *>(com_object(argument(c, 0)))->GetEvent(&code, &one, &two, static_cast<LONG>(argument(c, 4)));
    M32(argument(c, 1)) = static_cast<uint32_t>(code), M32(argument(c, 2)) = static_cast<uint32_t>(one), M32(argument(c, 3)) = static_cast<uint32_t>(two);
    finish(c, static_cast<uint32_t>(result), 5);
}

void film_add_filter(Cpu *c)
{
    IBaseFilter *filter = film_own_filter(argument(c, 1));
    HRESULT result = !argument(c, 1) ? E_POINTER : !filter ? E_NOTIMPL
        : static_cast<IGraphBuilder *>(com_object(argument(c, 0)))->AddFilter(filter, argument(c, 2) ? pointer<const WCHAR>(argument(c, 2)) : nullptr);
    finish(c, static_cast<uint32_t>(result), 3);
}
void film_remove_filter(Cpu *c)
{
    IBaseFilter *filter = film_own_filter(argument(c, 1));
    finish(c, static_cast<uint32_t>(filter ? static_cast<IGraphBuilder *>(com_object(argument(c, 0)))->RemoveFilter(filter) : E_POINTER), 2);
}
void film_find_filter(Cpu *c)
{
    IBaseFilter *filter = nullptr;
    const uint32_t name = argument(c, 1), out = argument(c, 2);
    HRESULT result = name && out ? static_cast<IGraphBuilder *>(com_object(argument(c, 0)))->FindFilterByName(pointer<const WCHAR>(name), &filter) : E_POINTER;
    if (out) M32(out) = film_own_filter_address(filter);
    finish(c, static_cast<uint32_t>(result), 3);
}

} // namespace

#define UNKNOWN(I) {#I "::QueryInterface", com_query}, {#I "::AddRef", com_addref}, {#I "::Release", com_release}

BRIDGE_TABLE(guest_bridge_film) {
    UNKNOWN(IGraphBuilder),
    {"IGraphBuilder::AddFilter", film_add_filter}, {"IGraphBuilder::RemoveFilter", film_remove_filter}, {"IGraphBuilder::EnumFilters", film_refuse<1>},
    {"IGraphBuilder::FindFilterByName", film_find_filter}, {"IGraphBuilder::ConnectDirect", film_refuse<3>}, {"IGraphBuilder::Reconnect", film_refuse<1>},
    {"IGraphBuilder::Disconnect", film_refuse<1>}, METHOD(IGraphBuilder, SetDefaultSyncSource), {"IGraphBuilder::Connect", film_refuse<2>},
    {"IGraphBuilder::Render", film_refuse<1>}, METHOD(IGraphBuilder, RenderFile), {"IGraphBuilder::AddSourceFilter", film_refuse<3>}, METHOD(IGraphBuilder, SetLogFile),
    METHOD(IGraphBuilder, Abort), METHOD(IGraphBuilder, ShouldOperationContinue),
    UNKNOWN(IMediaControl),
    METHOD(IMediaControl, GetTypeInfoCount), {"IMediaControl::GetTypeInfo", film_refuse<3>}, {"IMediaControl::GetIDsOfNames", film_refuse<5>},
    {"IMediaControl::Invoke", film_refuse<8>}, METHOD(IMediaControl, Run), METHOD(IMediaControl, Pause), METHOD(IMediaControl, Stop), METHOD(IMediaControl, GetState),
    {"IMediaControl::RenderFile", automatic_method<IMediaControl, static_cast<HRESULT (WINAPI IMediaControl::*)(BSTR)>(&IMediaControl::RenderFile)>},
    {"IMediaControl::AddSourceFilter", film_refuse<2>}, {"IMediaControl::get_FilterCollection", film_refuse<1>},
    {"IMediaControl::get_RegFilterCollection", film_refuse<1>}, METHOD(IMediaControl, StopWhenReady),
    UNKNOWN(IMediaEventEx),
    METHOD(IMediaEventEx, GetTypeInfoCount), {"IMediaEventEx::GetTypeInfo", film_refuse<3>}, {"IMediaEventEx::GetIDsOfNames", film_refuse<5>},
    {"IMediaEventEx::Invoke", film_refuse<8>}, {"IMediaEventEx::GetEventHandle", film_event_handle}, {"IMediaEventEx::GetEvent", film_event},
    METHOD(IMediaEventEx, WaitForCompletion), METHOD(IMediaEventEx, CancelDefaultHandling), METHOD(IMediaEventEx, RestoreDefaultHandling),
    METHOD(IMediaEventEx, FreeEventParams), METHOD(IMediaEventEx, SetNotifyWindow), METHOD(IMediaEventEx, SetNotifyFlags), METHOD(IMediaEventEx, GetNotifyFlags),
    UNKNOWN(IVideoWindow),
    METHOD(IVideoWindow, GetTypeInfoCount), {"IVideoWindow::GetTypeInfo", film_refuse<3>}, {"IVideoWindow::GetIDsOfNames", film_refuse<5>},
    {"IVideoWindow::Invoke", film_refuse<8>}, METHOD(IVideoWindow, put_Caption), {"IVideoWindow::get_Caption", film_refuse<1>}, METHOD(IVideoWindow, put_WindowStyle),
    METHOD(IVideoWindow, get_WindowStyle), METHOD(IVideoWindow, put_WindowStyleEx), METHOD(IVideoWindow, get_WindowStyleEx), METHOD(IVideoWindow, put_AutoShow),
    METHOD(IVideoWindow, get_AutoShow), METHOD(IVideoWindow, put_WindowState), METHOD(IVideoWindow, get_WindowState), METHOD(IVideoWindow, put_BackgroundPalette),
    METHOD(IVideoWindow, get_BackgroundPalette), METHOD(IVideoWindow, put_Visible), METHOD(IVideoWindow, get_Visible), METHOD(IVideoWindow, put_Left),
    METHOD(IVideoWindow, get_Left), METHOD(IVideoWindow, put_Width), METHOD(IVideoWindow, get_Width), METHOD(IVideoWindow, put_Top), METHOD(IVideoWindow, get_Top),
    METHOD(IVideoWindow, put_Height), METHOD(IVideoWindow, get_Height), METHOD(IVideoWindow, put_Owner),
    {"IVideoWindow::get_Owner", film_window<&IVideoWindow::get_Owner>}, METHOD(IVideoWindow, put_MessageDrain),
    {"IVideoWindow::get_MessageDrain", film_window<&IVideoWindow::get_MessageDrain>}, METHOD(IVideoWindow, get_BorderColor), METHOD(IVideoWindow, put_BorderColor),
    METHOD(IVideoWindow, get_FullScreenMode), METHOD(IVideoWindow, put_FullScreenMode), METHOD(IVideoWindow, SetWindowForeground),
    METHOD(IVideoWindow, NotifyOwnerMessage), METHOD(IVideoWindow, SetWindowPosition), METHOD(IVideoWindow, GetWindowPosition),
    METHOD(IVideoWindow, GetMinIdealImageSize), METHOD(IVideoWindow, GetMaxIdealImageSize), METHOD(IVideoWindow, GetRestorePosition), METHOD(IVideoWindow, HideCursor),
    METHOD(IVideoWindow, IsCursorHidden),
    UNKNOWN(IBasicVideo),
    METHOD(IBasicVideo, GetTypeInfoCount), {"IBasicVideo::GetTypeInfo", film_refuse<3>}, {"IBasicVideo::GetIDsOfNames", film_refuse<5>},
    {"IBasicVideo::Invoke", film_refuse<8>}, METHOD(IBasicVideo, get_AvgTimePerFrame), METHOD(IBasicVideo, get_BitRate), METHOD(IBasicVideo, get_BitErrorRate),
    METHOD(IBasicVideo, get_VideoWidth), METHOD(IBasicVideo, get_VideoHeight), METHOD(IBasicVideo, put_SourceLeft), METHOD(IBasicVideo, get_SourceLeft),
    METHOD(IBasicVideo, put_SourceWidth), METHOD(IBasicVideo, get_SourceWidth), METHOD(IBasicVideo, put_SourceTop), METHOD(IBasicVideo, get_SourceTop),
    METHOD(IBasicVideo, put_SourceHeight), METHOD(IBasicVideo, get_SourceHeight), METHOD(IBasicVideo, put_DestinationLeft), METHOD(IBasicVideo, get_DestinationLeft),
    METHOD(IBasicVideo, put_DestinationWidth), METHOD(IBasicVideo, get_DestinationWidth), METHOD(IBasicVideo, put_DestinationTop),
    METHOD(IBasicVideo, get_DestinationTop), METHOD(IBasicVideo, put_DestinationHeight), METHOD(IBasicVideo, get_DestinationHeight),
    METHOD(IBasicVideo, SetSourcePosition), METHOD(IBasicVideo, GetSourcePosition), METHOD(IBasicVideo, SetDefaultSourcePosition),
    METHOD(IBasicVideo, SetDestinationPosition), METHOD(IBasicVideo, GetDestinationPosition), METHOD(IBasicVideo, SetDefaultDestinationPosition),
    METHOD(IBasicVideo, GetVideoSize), METHOD(IBasicVideo, GetVideoPaletteEntries), METHOD(IBasicVideo, GetCurrentImage), METHOD(IBasicVideo, IsUsingDefaultSource),
    METHOD(IBasicVideo, IsUsingDefaultDestination),
    UNKNOWN(IBasicAudio),
    METHOD(IBasicAudio, GetTypeInfoCount), {"IBasicAudio::GetTypeInfo", film_refuse<3>}, {"IBasicAudio::GetIDsOfNames", film_refuse<5>},
    {"IBasicAudio::Invoke", film_refuse<8>}, METHOD(IBasicAudio, put_Volume), METHOD(IBasicAudio, get_Volume), METHOD(IBasicAudio, put_Balance),
    METHOD(IBasicAudio, get_Balance),
    UNKNOWN(IMediaPosition),
    METHOD(IMediaPosition, GetTypeInfoCount), {"IMediaPosition::GetTypeInfo", film_refuse<3>}, {"IMediaPosition::GetIDsOfNames", film_refuse<5>},
    {"IMediaPosition::Invoke", film_refuse<8>}, METHOD(IMediaPosition, get_Duration),
    {"IMediaPosition::put_CurrentPosition", film_number<IMediaPosition, &IMediaPosition::put_CurrentPosition>}, METHOD(IMediaPosition, get_CurrentPosition),
    METHOD(IMediaPosition, get_StopTime), {"IMediaPosition::put_StopTime", film_number<IMediaPosition, &IMediaPosition::put_StopTime>},
    METHOD(IMediaPosition, get_PrerollTime), {"IMediaPosition::put_PrerollTime", film_number<IMediaPosition, &IMediaPosition::put_PrerollTime>},
    {"IMediaPosition::put_Rate", film_number<IMediaPosition, &IMediaPosition::put_Rate>}, METHOD(IMediaPosition, get_Rate), METHOD(IMediaPosition, CanSeekForward),
    METHOD(IMediaPosition, CanSeekBackward),
    UNKNOWN(IMediaSeeking),
    METHOD(IMediaSeeking, GetCapabilities), METHOD(IMediaSeeking, CheckCapabilities), METHOD(IMediaSeeking, IsFormatSupported),
    METHOD(IMediaSeeking, QueryPreferredFormat), METHOD(IMediaSeeking, GetTimeFormat), METHOD(IMediaSeeking, IsUsingTimeFormat), METHOD(IMediaSeeking, SetTimeFormat),
    METHOD(IMediaSeeking, GetDuration), METHOD(IMediaSeeking, GetStopPosition), METHOD(IMediaSeeking, GetCurrentPosition),
    {"IMediaSeeking::ConvertTimeFormat", film_refuse<5>}, METHOD(IMediaSeeking, SetPositions), METHOD(IMediaSeeking, GetPositions), METHOD(IMediaSeeking, GetAvailable),
    {"IMediaSeeking::SetRate", film_number<IMediaSeeking, &IMediaSeeking::SetRate>}, METHOD(IMediaSeeking, GetRate), METHOD(IMediaSeeking, GetPreroll),
    {nullptr, nullptr}};
