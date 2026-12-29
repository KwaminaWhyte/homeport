// DirectShow's multimedia streaming: kit/src/dshow/film_stream.cpp, in the order Windows has its methods.
#include "bridge_ddraw.h"

#include <amstream.h>
#include <ddstream.h>

COM_INTERFACE(IGraphBuilder)
COM_INTERFACE(IMultiMediaStream)
COM_INTERFACE(IMediaStream)
COM_INTERFACE(IStreamSample)
COM_INTERFACE(IDirectDrawStreamSample)
SAME_LAYOUT(STREAM_TYPE, 4);
SAME_LAYOUT(STREAM_STATE, 4);

namespace {

template <int Slots> void stream_refuse(Cpu *c) { finish(c, static_cast<uint32_t>(E_NOTIMPL), 1 + Slots); }
template <class T> T *stream_object(Cpu *c) { return static_cast<T *>(com_object(argument(c, 0))); }

template <class I> void stream_seek(Cpu *c) // a STREAM_TIME by value takes two places on the stack
{
    uint64_t to = argument(c, 1) | static_cast<uint64_t>(argument(c, 2)) << 32;
    finish(c, static_cast<uint32_t>(stream_object<I>(c)->Seek(static_cast<STREAM_TIME>(to))), 3);
}
void stream_set_format(Cpu *c)
{
    DDSURFACEDESC desc = {};
    const uint32_t at = argument(c, 1);
    if (at) GuestDesc<DDSURFACEDESC>::read(at, desc);
    HRESULT result = stream_object<IDirectDrawMediaStream>(c)->SetFormat(at ? &desc : nullptr, static_cast<IDirectDrawPalette *>(com_object(argument(c, 2))));
    finish(c, static_cast<uint32_t>(result), 3);
}
template <class I> void stream_update(Cpu *c)
{
    HANDLE event = argument(c, 2) ? object_of(argument(c, 2)) : nullptr;
    HRESULT result = argument(c, 3) ? E_NOTIMPL : stream_object<I>(c)->Update(argument(c, 1), event, nullptr, 0); // no calls back
    finish(c, static_cast<uint32_t>(result), 5);
}

} // namespace

#define MULTI_MEDIA(I) \
    UNKNOWN(I), METHOD(I, GetInformation), METHOD(I, GetMediaStream), METHOD(I, EnumMediaStreams), METHOD(I, GetState), METHOD(I, SetState), \
    METHOD(I, GetTime), METHOD(I, GetDuration), {#I "::Seek", stream_seek<I>}, METHOD(I, GetEndOfStreamEventHandle)
#define MEDIA(I) \
    UNKNOWN(I), METHOD(I, GetMultiMediaStream), METHOD(I, GetInformation), METHOD(I, SetSameFormat), METHOD(I, AllocateSample), METHOD(I, CreateSharedSample), \
    METHOD(I, SendEndOfStream)
#define SAMPLE(I) \
    UNKNOWN(I), METHOD(I, GetMediaStream), METHOD(I, GetSampleTimes), METHOD(I, SetSampleTimes), {#I "::Update", stream_update<I>}, METHOD(I, CompletionStatus)

BRIDGE_TABLE(guest_bridge_film_stream) {
    MULTI_MEDIA(IMultiMediaStream), MULTI_MEDIA(IAMMultiMediaStream),
    METHOD(IAMMultiMediaStream, Initialize), METHOD(IAMMultiMediaStream, GetFilterGraph), {"IAMMultiMediaStream::GetFilter", stream_refuse<1>},
    METHOD(IAMMultiMediaStream, AddMediaStream), METHOD(IAMMultiMediaStream, OpenFile), {"IAMMultiMediaStream::OpenMoniker", stream_refuse<3>},
    METHOD(IAMMultiMediaStream, Render),
    MEDIA(IMediaStream), MEDIA(IDirectDrawMediaStream),
    METHOD(IDirectDrawMediaStream, GetFormat), {"IDirectDrawMediaStream::SetFormat", stream_set_format}, METHOD(IDirectDrawMediaStream, GetDirectDraw),
    METHOD(IDirectDrawMediaStream, SetDirectDraw), METHOD(IDirectDrawMediaStream, CreateSample), METHOD(IDirectDrawMediaStream, GetTimePerFrame),
    SAMPLE(IStreamSample), SAMPLE(IDirectDrawStreamSample), METHOD(IDirectDrawStreamSample, GetSurface), METHOD(IDirectDrawStreamSample, SetRect),
    {nullptr, nullptr}};
