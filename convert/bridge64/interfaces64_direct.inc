// Written by interfaces64.py.
namespace {
template <> const Interface64 *interface64<ISequentialStream>();
template <> const Interface64 *interface64<IStream>();
template <> const Interface64 *interface64<IAudioClient>();
template <> const Interface64 *interface64<IAudioClient2>();
template <> const Interface64 *interface64<IAudioClient3>();
template <> const Interface64 *interface64<IAudioRenderClient>();
template <> const Interface64 *interface64<IAudioClock>();
template <> const Interface64 *interface64<ISimpleAudioVolume>();
template <> const Interface64 *interface64<IDirectDraw>();
template <> const Interface64 *interface64<IDirectDrawSurface>();
template <> const Interface64 *interface64<IDirectDrawPalette>();
template <> const Interface64 *interface64<IDirectDrawClipper>();
template <> const Interface64 *interface64<IDirectDraw7>();
template <> const Interface64 *interface64<IDirectDrawSurface7>();
template <> const Interface64 *interface64<IDirectDraw2>();
template <> const Interface64 *interface64<IDirectDraw4>();
template <> const Interface64 *interface64<IDirectDrawSurface2>();
template <> const Interface64 *interface64<IDirectDrawSurface3>();
template <> const Interface64 *interface64<IDirectDrawSurface4>();
template <> const Interface64 *interface64<IDirectDrawGammaControl>();
template <> const Interface64 *interface64<IDirectDrawColorControl>();
template <> const Interface64 *interface64<IDirectInputEffect>();
template <> const Interface64 *interface64<IDirectInputDeviceA>();
template <> const Interface64 *interface64<IDirectInputDevice2A>();
template <> const Interface64 *interface64<IDirectInputDevice7A>();
template <> const Interface64 *interface64<IDirectInputDevice8A>();
template <> const Interface64 *interface64<IDirectInputA>();
template <> const Interface64 *interface64<IDirectInput7A>();
template <> const Interface64 *interface64<IDirectInput8A>();
template <> const Interface64 *interface64<IDirectSound>();
template <> const Interface64 *interface64<IDirectSoundBuffer>();
template <> const Interface64 *interface64<IDirectSound8>();
template <> const Interface64 *interface64<IDirectSoundBuffer8>();
template <> const Interface64 *interface64<IDirectSound3DBuffer>();
template <> const Interface64 *interface64<IDirectSound3DListener>();
template <> const Interface64 *interface64<IDirectSoundNotify>();
template <> const Interface64 *interface64<IDirectXFile>();
template <> const Interface64 *interface64<IDirectXFileEnumObject>();
template <> const Interface64 *interface64<IDirectXFileSaveObject>();
template <> const Interface64 *interface64<IDirectXFileObject>();
template <> const Interface64 *interface64<IDirectXFileData>();
template <> const Interface64 *interface64<IDirectXFileDataReference>();
template <> const Interface64 *interface64<IDirectXFileBinary>();
template <> const Interface64 *interface64<IPropertyStore>();
template <> const Interface64 *interface64<IMFAttributes>();
template <> const Interface64 *interface64<IMFMediaBuffer>();
template <> const Interface64 *interface64<IMF2DBuffer>();
template <> const Interface64 *interface64<IMFSample>();
template <> const Interface64 *interface64<IMFMediaType>();
template <> const Interface64 *interface64<IMFAsyncResult>();
template <> const Interface64 *interface64<IMFAsyncCallback>();
template <> const Interface64 *interface64<IMFByteStream>();
template <> const Interface64 *interface64<IMFMediaEvent>();
template <> const Interface64 *interface64<IMFMediaEventGenerator>();
template <> const Interface64 *interface64<IMFMediaTypeHandler>();
template <> const Interface64 *interface64<IMFStreamDescriptor>();
template <> const Interface64 *interface64<IMFPresentationDescriptor>();
template <> const Interface64 *interface64<IMFMediaSource>();
template <> const Interface64 *interface64<IMFSourceResolver>();
template <> const Interface64 *interface64<IMFGetService>();
template <> const Interface64 *interface64<IMFSourceReader>();
template <> const Interface64 *interface64<IMFSourceReaderCallback>();
template <> const Interface64 *interface64<IMMDevice>();
template <> const Interface64 *interface64<IMMDeviceCollection>();
template <> const Interface64 *interface64<IMMEndpoint>();
template <> const Interface64 *interface64<IMMDeviceEnumerator>();
template <> const Interface64 *interface64<IWICBitmapSource>();
template <> const Interface64 *interface64<IWICBitmapFrameDecode>();
template <> const Interface64 *interface64<IWICFormatConverter>();
template <> const Interface64 *interface64<IWICBitmapScaler>();
template <> const Interface64 *interface64<IWICStream>();
template <> const Interface64 *interface64<IWICBitmapDecoder>();
template <> const Interface64 *interface64<IPropertyBag2>();
template <> const Interface64 *interface64<IWICBitmapFrameEncode>();
template <> const Interface64 *interface64<IWICBitmapEncoder>();
template <> const Interface64 *interface64<IWICImagingFactory>();
INTERFACE64(ISequentialStream, nullptr,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ISequentialStream, QueryInterface),
    METHOD64(ISequentialStream, AddRef), METHOD64(ISequentialStream, Release), METHOD64(ISequentialStream, Read), METHOD64(ISequentialStream, Write))
INTERFACE64(IStream, nullptr,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ISequentialStream, QueryInterface),
    METHOD64(ISequentialStream, AddRef), METHOD64(ISequentialStream, Release), METHOD64(ISequentialStream, Read), METHOD64(ISequentialStream, Write),
    METHOD64(IStream, QueryInterface), METHOD64(IStream, AddRef), METHOD64(IStream, Release), METHOD64(IStream, Read), METHOD64(IStream, Write),
    METHOD64(IStream, Seek), METHOD64(IStream, SetSize), METHOD64(IStream, CopyTo), METHOD64(IStream, Commit), METHOD64(IStream, Revert),
    METHOD64(IStream, LockRegion), METHOD64(IStream, UnlockRegion), METHOD64(IStream, Stat), METHOD64(IStream, Clone))
const GUID id64_IAudioClient = {0x1cb9ad4c, 0xdbfa, 0x4c32, {0xb1, 0x78, 0xc2, 0xf5, 0x68, 0xa7, 0x03, 0xb2}};
INTERFACE64(IAudioClient, &id64_IAudioClient,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IAudioClient, Initialize),
    METHOD64(IAudioClient, GetBufferSize), METHOD64(IAudioClient, GetStreamLatency), METHOD64(IAudioClient, GetCurrentPadding),
    METHOD64(IAudioClient, IsFormatSupported), METHOD64(IAudioClient, GetMixFormat), METHOD64(IAudioClient, GetDevicePeriod), METHOD64(IAudioClient, Start),
    METHOD64(IAudioClient, Stop), METHOD64(IAudioClient, Reset), METHOD64(IAudioClient, SetEventHandle), METHOD64(IAudioClient, GetService))
const GUID id64_IAudioClient2 = {0x726778cd, 0xf60a, 0x4eda, {0x82, 0xde, 0xe4, 0x76, 0x10, 0xcd, 0x78, 0xaa}};
INTERFACE64(IAudioClient2, &id64_IAudioClient2,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IAudioClient, Initialize),
    METHOD64(IAudioClient, GetBufferSize), METHOD64(IAudioClient, GetStreamLatency), METHOD64(IAudioClient, GetCurrentPadding),
    METHOD64(IAudioClient, IsFormatSupported), METHOD64(IAudioClient, GetMixFormat), METHOD64(IAudioClient, GetDevicePeriod), METHOD64(IAudioClient, Start),
    METHOD64(IAudioClient, Stop), METHOD64(IAudioClient, Reset), METHOD64(IAudioClient, SetEventHandle), METHOD64(IAudioClient, GetService),
    METHOD64(IAudioClient2, IsOffloadCapable), METHOD64(IAudioClient2, SetClientProperties), METHOD64(IAudioClient2, GetBufferSizeLimits))
const GUID id64_IAudioClient3 = {0x7ed4ee07, 0x8e67, 0x4cd4, {0x8c, 0x1a, 0x2b, 0x7a, 0x59, 0x87, 0xad, 0x42}};
INTERFACE64(IAudioClient3, &id64_IAudioClient3,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IAudioClient, Initialize),
    METHOD64(IAudioClient, GetBufferSize), METHOD64(IAudioClient, GetStreamLatency), METHOD64(IAudioClient, GetCurrentPadding),
    METHOD64(IAudioClient, IsFormatSupported), METHOD64(IAudioClient, GetMixFormat), METHOD64(IAudioClient, GetDevicePeriod), METHOD64(IAudioClient, Start),
    METHOD64(IAudioClient, Stop), METHOD64(IAudioClient, Reset), METHOD64(IAudioClient, SetEventHandle), METHOD64(IAudioClient, GetService),
    METHOD64(IAudioClient2, IsOffloadCapable), METHOD64(IAudioClient2, SetClientProperties), METHOD64(IAudioClient2, GetBufferSizeLimits),
    METHOD64(IAudioClient3, GetSharedModeEnginePeriod), METHOD64(IAudioClient3, GetCurrentSharedModeEnginePeriod),
    METHOD64(IAudioClient3, InitializeSharedAudioStream))
const GUID id64_IAudioRenderClient = {0xf294acfc, 0x3146, 0x4483, {0xa7, 0xbf, 0xad, 0xdc, 0xa7, 0xc2, 0x60, 0xe2}};
INTERFACE64(IAudioRenderClient, &id64_IAudioRenderClient,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IAudioRenderClient, GetBuffer),
    METHOD64(IAudioRenderClient, ReleaseBuffer))
const GUID id64_IAudioClock = {0xcd63314f, 0x3fba, 0x4a1b, {0x81, 0x2c, 0xef, 0x96, 0x35, 0x87, 0x28, 0xe7}};
INTERFACE64(IAudioClock, &id64_IAudioClock,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IAudioClock, GetFrequency),
    METHOD64(IAudioClock, GetPosition), METHOD64(IAudioClock, GetCharacteristics))
const GUID id64_ISimpleAudioVolume = {0x87ce5498, 0x68d6, 0x44e5, {0x92, 0x15, 0x6d, 0xa4, 0x7e, 0xf8, 0x83, 0xd8}};
INTERFACE64(ISimpleAudioVolume, &id64_ISimpleAudioVolume,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ISimpleAudioVolume, SetMasterVolume),
    METHOD64(ISimpleAudioVolume, GetMasterVolume), METHOD64(ISimpleAudioVolume, SetMute), METHOD64(ISimpleAudioVolume, GetMute))
const GUID id64_IDirectDraw = {0x6c14db80, 0xa733, 0x11ce, {0xa5, 0x21, 0x00, 0x20, 0xaf, 0x0b, 0xe5, 0x60}};
INTERFACE64(IDirectDraw, &id64_IDirectDraw,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectDraw, Compact),
    METHOD64(IDirectDraw, CreateClipper), METHOD64(IDirectDraw, CreatePalette), METHOD64(IDirectDraw, CreateSurface), METHOD64(IDirectDraw, DuplicateSurface),
    METHOD64(IDirectDraw, EnumDisplayModes), METHOD64(IDirectDraw, EnumSurfaces), METHOD64(IDirectDraw, FlipToGDISurface), METHOD64(IDirectDraw, GetCaps),
    METHOD64(IDirectDraw, GetDisplayMode), METHOD64(IDirectDraw, GetFourCCCodes), METHOD64(IDirectDraw, GetGDISurface),
    METHOD64(IDirectDraw, GetMonitorFrequency), METHOD64(IDirectDraw, GetScanLine), METHOD64(IDirectDraw, GetVerticalBlankStatus),
    METHOD64(IDirectDraw, Initialize), METHOD64(IDirectDraw, RestoreDisplayMode), METHOD64(IDirectDraw, SetCooperativeLevel),
    METHOD64(IDirectDraw, SetDisplayMode), METHOD64(IDirectDraw, WaitForVerticalBlank))
const GUID id64_IDirectDrawSurface = {0x6c14db81, 0xa733, 0x11ce, {0xa5, 0x21, 0x00, 0x20, 0xaf, 0x0b, 0xe5, 0x60}};
INTERFACE64(IDirectDrawSurface, &id64_IDirectDrawSurface,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectDrawSurface, AddAttachedSurface),
    METHOD64(IDirectDrawSurface, AddOverlayDirtyRect), METHOD64(IDirectDrawSurface, Blt), METHOD64(IDirectDrawSurface, BltBatch),
    METHOD64(IDirectDrawSurface, BltFast), METHOD64(IDirectDrawSurface, DeleteAttachedSurface), METHOD64(IDirectDrawSurface, EnumAttachedSurfaces),
    METHOD64(IDirectDrawSurface, EnumOverlayZOrders), METHOD64(IDirectDrawSurface, Flip), METHOD64(IDirectDrawSurface, GetAttachedSurface),
    METHOD64(IDirectDrawSurface, GetBltStatus), METHOD64(IDirectDrawSurface, GetCaps), METHOD64(IDirectDrawSurface, GetClipper),
    METHOD64(IDirectDrawSurface, GetColorKey), METHOD64(IDirectDrawSurface, GetDC), METHOD64(IDirectDrawSurface, GetFlipStatus),
    METHOD64(IDirectDrawSurface, GetOverlayPosition), METHOD64(IDirectDrawSurface, GetPalette), METHOD64(IDirectDrawSurface, GetPixelFormat),
    METHOD64(IDirectDrawSurface, GetSurfaceDesc), METHOD64(IDirectDrawSurface, Initialize), METHOD64(IDirectDrawSurface, IsLost),
    METHOD64(IDirectDrawSurface, Lock), METHOD64(IDirectDrawSurface, ReleaseDC), METHOD64(IDirectDrawSurface, Restore),
    METHOD64(IDirectDrawSurface, SetClipper), METHOD64(IDirectDrawSurface, SetColorKey), METHOD64(IDirectDrawSurface, SetOverlayPosition),
    METHOD64(IDirectDrawSurface, SetPalette), METHOD64(IDirectDrawSurface, Unlock), METHOD64(IDirectDrawSurface, UpdateOverlay),
    METHOD64(IDirectDrawSurface, UpdateOverlayDisplay), METHOD64(IDirectDrawSurface, UpdateOverlayZOrder))
const GUID id64_IDirectDrawPalette = {0x6c14db84, 0xa733, 0x11ce, {0xa5, 0x21, 0x00, 0x20, 0xaf, 0x0b, 0xe5, 0x60}};
INTERFACE64(IDirectDrawPalette, &id64_IDirectDrawPalette,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectDrawPalette, GetCaps),
    METHOD64(IDirectDrawPalette, GetEntries), METHOD64(IDirectDrawPalette, Initialize), METHOD64(IDirectDrawPalette, SetEntries))
const GUID id64_IDirectDrawClipper = {0x6c14db85, 0xa733, 0x11ce, {0xa5, 0x21, 0x00, 0x20, 0xaf, 0x0b, 0xe5, 0x60}};
INTERFACE64(IDirectDrawClipper, &id64_IDirectDrawClipper,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectDrawClipper, GetClipList),
    METHOD64(IDirectDrawClipper, GetHWnd), METHOD64(IDirectDrawClipper, Initialize), METHOD64(IDirectDrawClipper, IsClipListChanged),
    METHOD64(IDirectDrawClipper, SetClipList), METHOD64(IDirectDrawClipper, SetHWnd))
const GUID id64_IDirectDraw7 = {0x15e65ec0, 0x3b9c, 0x11d2, {0xb9, 0x2f, 0x00, 0x60, 0x97, 0x97, 0xea, 0x5b}};
INTERFACE64(IDirectDraw7, &id64_IDirectDraw7,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectDraw7, QueryInterface),
    METHOD64(IDirectDraw7, AddRef), METHOD64(IDirectDraw7, Release), METHOD64(IDirectDraw7, Compact), METHOD64(IDirectDraw7, CreateClipper),
    METHOD64(IDirectDraw7, CreatePalette), METHOD64(IDirectDraw7, CreateSurface), METHOD64(IDirectDraw7, DuplicateSurface),
    METHOD64(IDirectDraw7, EnumDisplayModes), METHOD64(IDirectDraw7, EnumSurfaces), METHOD64(IDirectDraw7, FlipToGDISurface), METHOD64(IDirectDraw7, GetCaps),
    METHOD64(IDirectDraw7, GetDisplayMode), METHOD64(IDirectDraw7, GetFourCCCodes), METHOD64(IDirectDraw7, GetGDISurface),
    METHOD64(IDirectDraw7, GetMonitorFrequency), METHOD64(IDirectDraw7, GetScanLine), METHOD64(IDirectDraw7, GetVerticalBlankStatus),
    METHOD64(IDirectDraw7, Initialize), METHOD64(IDirectDraw7, RestoreDisplayMode), METHOD64(IDirectDraw7, SetCooperativeLevel),
    METHOD64(IDirectDraw7, SetDisplayMode), METHOD64(IDirectDraw7, WaitForVerticalBlank), METHOD64(IDirectDraw7, GetAvailableVidMem),
    METHOD64(IDirectDraw7, GetSurfaceFromDC), METHOD64(IDirectDraw7, RestoreAllSurfaces), METHOD64(IDirectDraw7, TestCooperativeLevel),
    METHOD64(IDirectDraw7, GetDeviceIdentifier), METHOD64(IDirectDraw7, StartModeTest), METHOD64(IDirectDraw7, EvaluateMode))
const GUID id64_IDirectDrawSurface7 = {0x06675a80, 0x3b9b, 0x11d2, {0xb9, 0x2f, 0x00, 0x60, 0x97, 0x97, 0xea, 0x5b}};
INTERFACE64(IDirectDrawSurface7, &id64_IDirectDrawSurface7,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectDrawSurface7, QueryInterface),
    METHOD64(IDirectDrawSurface7, AddRef), METHOD64(IDirectDrawSurface7, Release), METHOD64(IDirectDrawSurface7, AddAttachedSurface),
    METHOD64(IDirectDrawSurface7, AddOverlayDirtyRect), METHOD64(IDirectDrawSurface7, Blt), METHOD64(IDirectDrawSurface7, BltBatch),
    METHOD64(IDirectDrawSurface7, BltFast), METHOD64(IDirectDrawSurface7, DeleteAttachedSurface), METHOD64(IDirectDrawSurface7, EnumAttachedSurfaces),
    METHOD64(IDirectDrawSurface7, EnumOverlayZOrders), METHOD64(IDirectDrawSurface7, Flip), METHOD64(IDirectDrawSurface7, GetAttachedSurface),
    METHOD64(IDirectDrawSurface7, GetBltStatus), METHOD64(IDirectDrawSurface7, GetCaps), METHOD64(IDirectDrawSurface7, GetClipper),
    METHOD64(IDirectDrawSurface7, GetColorKey), METHOD64(IDirectDrawSurface7, GetDC), METHOD64(IDirectDrawSurface7, GetFlipStatus),
    METHOD64(IDirectDrawSurface7, GetOverlayPosition), METHOD64(IDirectDrawSurface7, GetPalette), METHOD64(IDirectDrawSurface7, GetPixelFormat),
    METHOD64(IDirectDrawSurface7, GetSurfaceDesc), METHOD64(IDirectDrawSurface7, Initialize), METHOD64(IDirectDrawSurface7, IsLost),
    METHOD64(IDirectDrawSurface7, Lock), METHOD64(IDirectDrawSurface7, ReleaseDC), METHOD64(IDirectDrawSurface7, Restore),
    METHOD64(IDirectDrawSurface7, SetClipper), METHOD64(IDirectDrawSurface7, SetColorKey), METHOD64(IDirectDrawSurface7, SetOverlayPosition),
    METHOD64(IDirectDrawSurface7, SetPalette), METHOD64(IDirectDrawSurface7, Unlock), METHOD64(IDirectDrawSurface7, UpdateOverlay),
    METHOD64(IDirectDrawSurface7, UpdateOverlayDisplay), METHOD64(IDirectDrawSurface7, UpdateOverlayZOrder), METHOD64(IDirectDrawSurface7, GetDDInterface),
    METHOD64(IDirectDrawSurface7, PageLock), METHOD64(IDirectDrawSurface7, PageUnlock), METHOD64(IDirectDrawSurface7, SetSurfaceDesc),
    METHOD64(IDirectDrawSurface7, SetPrivateData), METHOD64(IDirectDrawSurface7, GetPrivateData), METHOD64(IDirectDrawSurface7, FreePrivateData),
    METHOD64(IDirectDrawSurface7, GetUniquenessValue), METHOD64(IDirectDrawSurface7, ChangeUniquenessValue), METHOD64(IDirectDrawSurface7, SetPriority),
    METHOD64(IDirectDrawSurface7, GetPriority), METHOD64(IDirectDrawSurface7, SetLOD), METHOD64(IDirectDrawSurface7, GetLOD))
const GUID id64_IDirectDraw2 = {0xb3a6f3e0, 0x2b43, 0x11cf, {0xa2, 0xde, 0x00, 0xaa, 0x00, 0xb9, 0x33, 0x56}};
INTERFACE64(IDirectDraw2, &id64_IDirectDraw2,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectDraw2, QueryInterface),
    METHOD64(IDirectDraw2, AddRef), METHOD64(IDirectDraw2, Release), METHOD64(IDirectDraw2, Compact), METHOD64(IDirectDraw2, CreateClipper),
    METHOD64(IDirectDraw2, CreatePalette), METHOD64(IDirectDraw2, CreateSurface), METHOD64(IDirectDraw2, DuplicateSurface),
    METHOD64(IDirectDraw2, EnumDisplayModes), METHOD64(IDirectDraw2, EnumSurfaces), METHOD64(IDirectDraw2, FlipToGDISurface), METHOD64(IDirectDraw2, GetCaps),
    METHOD64(IDirectDraw2, GetDisplayMode), METHOD64(IDirectDraw2, GetFourCCCodes), METHOD64(IDirectDraw2, GetGDISurface),
    METHOD64(IDirectDraw2, GetMonitorFrequency), METHOD64(IDirectDraw2, GetScanLine), METHOD64(IDirectDraw2, GetVerticalBlankStatus),
    METHOD64(IDirectDraw2, Initialize), METHOD64(IDirectDraw2, RestoreDisplayMode), METHOD64(IDirectDraw2, SetCooperativeLevel),
    METHOD64(IDirectDraw2, SetDisplayMode), METHOD64(IDirectDraw2, WaitForVerticalBlank), METHOD64(IDirectDraw2, GetAvailableVidMem))
const GUID id64_IDirectDraw4 = {0x9c59509a, 0x39bd, 0x11d1, {0x8c, 0x4a, 0x00, 0xc0, 0x4f, 0xd9, 0x30, 0xc5}};
INTERFACE64(IDirectDraw4, &id64_IDirectDraw4,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectDraw4, QueryInterface),
    METHOD64(IDirectDraw4, AddRef), METHOD64(IDirectDraw4, Release), METHOD64(IDirectDraw4, Compact), METHOD64(IDirectDraw4, CreateClipper),
    METHOD64(IDirectDraw4, CreatePalette), METHOD64(IDirectDraw4, CreateSurface), METHOD64(IDirectDraw4, DuplicateSurface),
    METHOD64(IDirectDraw4, EnumDisplayModes), METHOD64(IDirectDraw4, EnumSurfaces), METHOD64(IDirectDraw4, FlipToGDISurface), METHOD64(IDirectDraw4, GetCaps),
    METHOD64(IDirectDraw4, GetDisplayMode), METHOD64(IDirectDraw4, GetFourCCCodes), METHOD64(IDirectDraw4, GetGDISurface),
    METHOD64(IDirectDraw4, GetMonitorFrequency), METHOD64(IDirectDraw4, GetScanLine), METHOD64(IDirectDraw4, GetVerticalBlankStatus),
    METHOD64(IDirectDraw4, Initialize), METHOD64(IDirectDraw4, RestoreDisplayMode), METHOD64(IDirectDraw4, SetCooperativeLevel),
    METHOD64(IDirectDraw4, SetDisplayMode), METHOD64(IDirectDraw4, WaitForVerticalBlank), METHOD64(IDirectDraw4, GetAvailableVidMem),
    METHOD64(IDirectDraw4, GetSurfaceFromDC), METHOD64(IDirectDraw4, RestoreAllSurfaces), METHOD64(IDirectDraw4, TestCooperativeLevel),
    METHOD64(IDirectDraw4, GetDeviceIdentifier))
const GUID id64_IDirectDrawSurface2 = {0x57805885, 0x6eec, 0x11cf, {0x94, 0x41, 0xa8, 0x23, 0x03, 0xc1, 0x0e, 0x27}};
INTERFACE64(IDirectDrawSurface2, &id64_IDirectDrawSurface2,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectDrawSurface2, QueryInterface),
    METHOD64(IDirectDrawSurface2, AddRef), METHOD64(IDirectDrawSurface2, Release), METHOD64(IDirectDrawSurface2, AddAttachedSurface),
    METHOD64(IDirectDrawSurface2, AddOverlayDirtyRect), METHOD64(IDirectDrawSurface2, Blt), METHOD64(IDirectDrawSurface2, BltBatch),
    METHOD64(IDirectDrawSurface2, BltFast), METHOD64(IDirectDrawSurface2, DeleteAttachedSurface), METHOD64(IDirectDrawSurface2, EnumAttachedSurfaces),
    METHOD64(IDirectDrawSurface2, EnumOverlayZOrders), METHOD64(IDirectDrawSurface2, Flip), METHOD64(IDirectDrawSurface2, GetAttachedSurface),
    METHOD64(IDirectDrawSurface2, GetBltStatus), METHOD64(IDirectDrawSurface2, GetCaps), METHOD64(IDirectDrawSurface2, GetClipper),
    METHOD64(IDirectDrawSurface2, GetColorKey), METHOD64(IDirectDrawSurface2, GetDC), METHOD64(IDirectDrawSurface2, GetFlipStatus),
    METHOD64(IDirectDrawSurface2, GetOverlayPosition), METHOD64(IDirectDrawSurface2, GetPalette), METHOD64(IDirectDrawSurface2, GetPixelFormat),
    METHOD64(IDirectDrawSurface2, GetSurfaceDesc), METHOD64(IDirectDrawSurface2, Initialize), METHOD64(IDirectDrawSurface2, IsLost),
    METHOD64(IDirectDrawSurface2, Lock), METHOD64(IDirectDrawSurface2, ReleaseDC), METHOD64(IDirectDrawSurface2, Restore),
    METHOD64(IDirectDrawSurface2, SetClipper), METHOD64(IDirectDrawSurface2, SetColorKey), METHOD64(IDirectDrawSurface2, SetOverlayPosition),
    METHOD64(IDirectDrawSurface2, SetPalette), METHOD64(IDirectDrawSurface2, Unlock), METHOD64(IDirectDrawSurface2, UpdateOverlay),
    METHOD64(IDirectDrawSurface2, UpdateOverlayDisplay), METHOD64(IDirectDrawSurface2, UpdateOverlayZOrder), METHOD64(IDirectDrawSurface2, GetDDInterface),
    METHOD64(IDirectDrawSurface2, PageLock), METHOD64(IDirectDrawSurface2, PageUnlock))
const GUID id64_IDirectDrawSurface3 = {0xda044e00, 0x69b2, 0x11d0, {0xa1, 0xd5, 0x00, 0xaa, 0x00, 0xb8, 0xdf, 0xbb}};
INTERFACE64(IDirectDrawSurface3, &id64_IDirectDrawSurface3,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectDrawSurface3, QueryInterface),
    METHOD64(IDirectDrawSurface3, AddRef), METHOD64(IDirectDrawSurface3, Release), METHOD64(IDirectDrawSurface3, AddAttachedSurface),
    METHOD64(IDirectDrawSurface3, AddOverlayDirtyRect), METHOD64(IDirectDrawSurface3, Blt), METHOD64(IDirectDrawSurface3, BltBatch),
    METHOD64(IDirectDrawSurface3, BltFast), METHOD64(IDirectDrawSurface3, DeleteAttachedSurface), METHOD64(IDirectDrawSurface3, EnumAttachedSurfaces),
    METHOD64(IDirectDrawSurface3, EnumOverlayZOrders), METHOD64(IDirectDrawSurface3, Flip), METHOD64(IDirectDrawSurface3, GetAttachedSurface),
    METHOD64(IDirectDrawSurface3, GetBltStatus), METHOD64(IDirectDrawSurface3, GetCaps), METHOD64(IDirectDrawSurface3, GetClipper),
    METHOD64(IDirectDrawSurface3, GetColorKey), METHOD64(IDirectDrawSurface3, GetDC), METHOD64(IDirectDrawSurface3, GetFlipStatus),
    METHOD64(IDirectDrawSurface3, GetOverlayPosition), METHOD64(IDirectDrawSurface3, GetPalette), METHOD64(IDirectDrawSurface3, GetPixelFormat),
    METHOD64(IDirectDrawSurface3, GetSurfaceDesc), METHOD64(IDirectDrawSurface3, Initialize), METHOD64(IDirectDrawSurface3, IsLost),
    METHOD64(IDirectDrawSurface3, Lock), METHOD64(IDirectDrawSurface3, ReleaseDC), METHOD64(IDirectDrawSurface3, Restore),
    METHOD64(IDirectDrawSurface3, SetClipper), METHOD64(IDirectDrawSurface3, SetColorKey), METHOD64(IDirectDrawSurface3, SetOverlayPosition),
    METHOD64(IDirectDrawSurface3, SetPalette), METHOD64(IDirectDrawSurface3, Unlock), METHOD64(IDirectDrawSurface3, UpdateOverlay),
    METHOD64(IDirectDrawSurface3, UpdateOverlayDisplay), METHOD64(IDirectDrawSurface3, UpdateOverlayZOrder), METHOD64(IDirectDrawSurface3, GetDDInterface),
    METHOD64(IDirectDrawSurface3, PageLock), METHOD64(IDirectDrawSurface3, PageUnlock), METHOD64(IDirectDrawSurface3, SetSurfaceDesc))
const GUID id64_IDirectDrawSurface4 = {0x0b2b8630, 0xad35, 0x11d0, {0x8e, 0xa6, 0x00, 0x60, 0x97, 0x97, 0xea, 0x5b}};
INTERFACE64(IDirectDrawSurface4, &id64_IDirectDrawSurface4,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectDrawSurface4, QueryInterface),
    METHOD64(IDirectDrawSurface4, AddRef), METHOD64(IDirectDrawSurface4, Release), METHOD64(IDirectDrawSurface4, AddAttachedSurface),
    METHOD64(IDirectDrawSurface4, AddOverlayDirtyRect), METHOD64(IDirectDrawSurface4, Blt), METHOD64(IDirectDrawSurface4, BltBatch),
    METHOD64(IDirectDrawSurface4, BltFast), METHOD64(IDirectDrawSurface4, DeleteAttachedSurface), METHOD64(IDirectDrawSurface4, EnumAttachedSurfaces),
    METHOD64(IDirectDrawSurface4, EnumOverlayZOrders), METHOD64(IDirectDrawSurface4, Flip), METHOD64(IDirectDrawSurface4, GetAttachedSurface),
    METHOD64(IDirectDrawSurface4, GetBltStatus), METHOD64(IDirectDrawSurface4, GetCaps), METHOD64(IDirectDrawSurface4, GetClipper),
    METHOD64(IDirectDrawSurface4, GetColorKey), METHOD64(IDirectDrawSurface4, GetDC), METHOD64(IDirectDrawSurface4, GetFlipStatus),
    METHOD64(IDirectDrawSurface4, GetOverlayPosition), METHOD64(IDirectDrawSurface4, GetPalette), METHOD64(IDirectDrawSurface4, GetPixelFormat),
    METHOD64(IDirectDrawSurface4, GetSurfaceDesc), METHOD64(IDirectDrawSurface4, Initialize), METHOD64(IDirectDrawSurface4, IsLost),
    METHOD64(IDirectDrawSurface4, Lock), METHOD64(IDirectDrawSurface4, ReleaseDC), METHOD64(IDirectDrawSurface4, Restore),
    METHOD64(IDirectDrawSurface4, SetClipper), METHOD64(IDirectDrawSurface4, SetColorKey), METHOD64(IDirectDrawSurface4, SetOverlayPosition),
    METHOD64(IDirectDrawSurface4, SetPalette), METHOD64(IDirectDrawSurface4, Unlock), METHOD64(IDirectDrawSurface4, UpdateOverlay),
    METHOD64(IDirectDrawSurface4, UpdateOverlayDisplay), METHOD64(IDirectDrawSurface4, UpdateOverlayZOrder), METHOD64(IDirectDrawSurface4, GetDDInterface),
    METHOD64(IDirectDrawSurface4, PageLock), METHOD64(IDirectDrawSurface4, PageUnlock), METHOD64(IDirectDrawSurface4, SetSurfaceDesc),
    METHOD64(IDirectDrawSurface4, SetPrivateData), METHOD64(IDirectDrawSurface4, GetPrivateData), METHOD64(IDirectDrawSurface4, FreePrivateData),
    METHOD64(IDirectDrawSurface4, GetUniquenessValue), METHOD64(IDirectDrawSurface4, ChangeUniquenessValue))
const GUID id64_IDirectDrawGammaControl = {0x69c11c3e, 0xb46b, 0x11d1, {0xad, 0x7a, 0x00, 0xc0, 0x4f, 0xc2, 0x9b, 0x4e}};
INTERFACE64(IDirectDrawGammaControl, &id64_IDirectDrawGammaControl,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectDrawGammaControl, QueryInterface),
    METHOD64(IDirectDrawGammaControl, AddRef), METHOD64(IDirectDrawGammaControl, Release), METHOD64(IDirectDrawGammaControl, GetGammaRamp),
    METHOD64(IDirectDrawGammaControl, SetGammaRamp))
const GUID id64_IDirectDrawColorControl = {0x4b9f0ee0, 0x0d7e, 0x11d0, {0x9b, 0x06, 0x00, 0xa0, 0xc9, 0x03, 0xa3, 0xb8}};
INTERFACE64(IDirectDrawColorControl, &id64_IDirectDrawColorControl,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectDrawColorControl, QueryInterface),
    METHOD64(IDirectDrawColorControl, AddRef), METHOD64(IDirectDrawColorControl, Release), METHOD64(IDirectDrawColorControl, GetColorControls),
    METHOD64(IDirectDrawColorControl, SetColorControls))
const GUID id64_IDirectInputEffect = {0xe7e1f7c0, 0x88d2, 0x11d0, {0x9a, 0xd0, 0x00, 0xa0, 0xc9, 0xa0, 0x6e, 0x35}};
INTERFACE64(IDirectInputEffect, &id64_IDirectInputEffect,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectInputEffect, QueryInterface),
    METHOD64(IDirectInputEffect, AddRef), METHOD64(IDirectInputEffect, Release), METHOD64(IDirectInputEffect, Initialize),
    METHOD64(IDirectInputEffect, GetEffectGuid), METHOD64(IDirectInputEffect, GetParameters), METHOD64(IDirectInputEffect, SetParameters),
    METHOD64(IDirectInputEffect, Start), METHOD64(IDirectInputEffect, Stop), METHOD64(IDirectInputEffect, GetEffectStatus),
    METHOD64(IDirectInputEffect, Download), METHOD64(IDirectInputEffect, Unload), METHOD64(IDirectInputEffect, Escape))
const GUID id64_IDirectInputDeviceA = {0x5944e680, 0xc92e, 0x11cf, {0xbf, 0xc7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
INTERFACE64(IDirectInputDeviceA, &id64_IDirectInputDeviceA,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectInputDeviceA, QueryInterface),
    METHOD64(IDirectInputDeviceA, AddRef), METHOD64(IDirectInputDeviceA, Release), METHOD64(IDirectInputDeviceA, GetCapabilities),
    METHOD64(IDirectInputDeviceA, EnumObjects), METHOD64(IDirectInputDeviceA, GetProperty), METHOD64(IDirectInputDeviceA, SetProperty),
    METHOD64(IDirectInputDeviceA, Acquire), METHOD64(IDirectInputDeviceA, Unacquire), METHOD64(IDirectInputDeviceA, GetDeviceState),
    METHOD64(IDirectInputDeviceA, GetDeviceData), METHOD64(IDirectInputDeviceA, SetDataFormat), METHOD64(IDirectInputDeviceA, SetEventNotification),
    METHOD64(IDirectInputDeviceA, SetCooperativeLevel), METHOD64(IDirectInputDeviceA, GetObjectInfo), METHOD64(IDirectInputDeviceA, GetDeviceInfo),
    METHOD64(IDirectInputDeviceA, RunControlPanel), METHOD64(IDirectInputDeviceA, Initialize))
const GUID id64_IDirectInputDevice2A = {0x5944e682, 0xc92e, 0x11cf, {0xbf, 0xc7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
INTERFACE64(IDirectInputDevice2A, &id64_IDirectInputDevice2A,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectInputDevice2A, QueryInterface),
    METHOD64(IDirectInputDevice2A, AddRef), METHOD64(IDirectInputDevice2A, Release), METHOD64(IDirectInputDevice2A, GetCapabilities),
    METHOD64(IDirectInputDevice2A, EnumObjects), METHOD64(IDirectInputDevice2A, GetProperty), METHOD64(IDirectInputDevice2A, SetProperty),
    METHOD64(IDirectInputDevice2A, Acquire), METHOD64(IDirectInputDevice2A, Unacquire), METHOD64(IDirectInputDevice2A, GetDeviceState),
    METHOD64(IDirectInputDevice2A, GetDeviceData), METHOD64(IDirectInputDevice2A, SetDataFormat), METHOD64(IDirectInputDevice2A, SetEventNotification),
    METHOD64(IDirectInputDevice2A, SetCooperativeLevel), METHOD64(IDirectInputDevice2A, GetObjectInfo), METHOD64(IDirectInputDevice2A, GetDeviceInfo),
    METHOD64(IDirectInputDevice2A, RunControlPanel), METHOD64(IDirectInputDevice2A, Initialize), METHOD64(IDirectInputDevice2A, CreateEffect),
    METHOD64(IDirectInputDevice2A, EnumEffects), METHOD64(IDirectInputDevice2A, GetEffectInfo), METHOD64(IDirectInputDevice2A, GetForceFeedbackState),
    METHOD64(IDirectInputDevice2A, SendForceFeedbackCommand), METHOD64(IDirectInputDevice2A, EnumCreatedEffectObjects), METHOD64(IDirectInputDevice2A, Escape),
    METHOD64(IDirectInputDevice2A, Poll), METHOD64(IDirectInputDevice2A, SendDeviceData))
const GUID id64_IDirectInputDevice7A = {0x57d7c6bc, 0x2356, 0x11d3, {0x8e, 0x9d, 0x00, 0xc0, 0x4f, 0x68, 0x44, 0xae}};
INTERFACE64(IDirectInputDevice7A, &id64_IDirectInputDevice7A,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectInputDevice7A, QueryInterface),
    METHOD64(IDirectInputDevice7A, AddRef), METHOD64(IDirectInputDevice7A, Release), METHOD64(IDirectInputDevice7A, GetCapabilities),
    METHOD64(IDirectInputDevice7A, EnumObjects), METHOD64(IDirectInputDevice7A, GetProperty), METHOD64(IDirectInputDevice7A, SetProperty),
    METHOD64(IDirectInputDevice7A, Acquire), METHOD64(IDirectInputDevice7A, Unacquire), METHOD64(IDirectInputDevice7A, GetDeviceState),
    METHOD64(IDirectInputDevice7A, GetDeviceData), METHOD64(IDirectInputDevice7A, SetDataFormat), METHOD64(IDirectInputDevice7A, SetEventNotification),
    METHOD64(IDirectInputDevice7A, SetCooperativeLevel), METHOD64(IDirectInputDevice7A, GetObjectInfo), METHOD64(IDirectInputDevice7A, GetDeviceInfo),
    METHOD64(IDirectInputDevice7A, RunControlPanel), METHOD64(IDirectInputDevice7A, Initialize), METHOD64(IDirectInputDevice7A, CreateEffect),
    METHOD64(IDirectInputDevice7A, EnumEffects), METHOD64(IDirectInputDevice7A, GetEffectInfo), METHOD64(IDirectInputDevice7A, GetForceFeedbackState),
    METHOD64(IDirectInputDevice7A, SendForceFeedbackCommand), METHOD64(IDirectInputDevice7A, EnumCreatedEffectObjects), METHOD64(IDirectInputDevice7A, Escape),
    METHOD64(IDirectInputDevice7A, Poll), METHOD64(IDirectInputDevice7A, SendDeviceData), METHOD64(IDirectInputDevice7A, EnumEffectsInFile),
    METHOD64(IDirectInputDevice7A, WriteEffectToFile))
const GUID id64_IDirectInputDevice8A = {0x54d41080, 0xdc15, 0x4833, {0xa4, 0x1b, 0x74, 0x8f, 0x73, 0xa3, 0x81, 0x79}};
INTERFACE64(IDirectInputDevice8A, &id64_IDirectInputDevice8A,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectInputDevice8A, QueryInterface),
    METHOD64(IDirectInputDevice8A, AddRef), METHOD64(IDirectInputDevice8A, Release), METHOD64(IDirectInputDevice8A, GetCapabilities),
    METHOD64(IDirectInputDevice8A, EnumObjects), METHOD64(IDirectInputDevice8A, GetProperty), METHOD64(IDirectInputDevice8A, SetProperty),
    METHOD64(IDirectInputDevice8A, Acquire), METHOD64(IDirectInputDevice8A, Unacquire), METHOD64(IDirectInputDevice8A, GetDeviceState),
    METHOD64(IDirectInputDevice8A, GetDeviceData), METHOD64(IDirectInputDevice8A, SetDataFormat), METHOD64(IDirectInputDevice8A, SetEventNotification),
    METHOD64(IDirectInputDevice8A, SetCooperativeLevel), METHOD64(IDirectInputDevice8A, GetObjectInfo), METHOD64(IDirectInputDevice8A, GetDeviceInfo),
    METHOD64(IDirectInputDevice8A, RunControlPanel), METHOD64(IDirectInputDevice8A, Initialize), METHOD64(IDirectInputDevice8A, CreateEffect),
    METHOD64(IDirectInputDevice8A, EnumEffects), METHOD64(IDirectInputDevice8A, GetEffectInfo), METHOD64(IDirectInputDevice8A, GetForceFeedbackState),
    METHOD64(IDirectInputDevice8A, SendForceFeedbackCommand), METHOD64(IDirectInputDevice8A, EnumCreatedEffectObjects), METHOD64(IDirectInputDevice8A, Escape),
    METHOD64(IDirectInputDevice8A, Poll), METHOD64(IDirectInputDevice8A, SendDeviceData), METHOD64(IDirectInputDevice8A, EnumEffectsInFile),
    METHOD64(IDirectInputDevice8A, WriteEffectToFile), METHOD64(IDirectInputDevice8A, BuildActionMap), METHOD64(IDirectInputDevice8A, SetActionMap),
    METHOD64(IDirectInputDevice8A, GetImageInfo))
const GUID id64_IDirectInputA = {0x89521360, 0xaa8a, 0x11cf, {0xbf, 0xc7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
INTERFACE64(IDirectInputA, &id64_IDirectInputA,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectInputA, QueryInterface),
    METHOD64(IDirectInputA, AddRef), METHOD64(IDirectInputA, Release), METHOD64(IDirectInputA, CreateDevice), METHOD64(IDirectInputA, EnumDevices),
    METHOD64(IDirectInputA, GetDeviceStatus), METHOD64(IDirectInputA, RunControlPanel), METHOD64(IDirectInputA, Initialize))
const GUID id64_IDirectInput7A = {0x9a4cb684, 0x236d, 0x11d3, {0x8e, 0x9d, 0x00, 0xc0, 0x4f, 0x68, 0x44, 0xae}};
INTERFACE64(IDirectInput7A, &id64_IDirectInput7A,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectInput7A, QueryInterface),
    METHOD64(IDirectInput7A, AddRef), METHOD64(IDirectInput7A, Release), METHOD64(IDirectInput7A, CreateDevice), METHOD64(IDirectInput7A, EnumDevices),
    METHOD64(IDirectInput7A, GetDeviceStatus), METHOD64(IDirectInput7A, RunControlPanel), METHOD64(IDirectInput7A, Initialize),
    METHOD64(IDirectInput7A, FindDevice), METHOD64(IDirectInput7A, CreateDeviceEx))
const GUID id64_IDirectInput8A = {0xbf798030, 0x483a, 0x4da2, {0xaa, 0x99, 0x5d, 0x64, 0xed, 0x36, 0x97, 0x00}};
INTERFACE64(IDirectInput8A, &id64_IDirectInput8A,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectInput8A, QueryInterface),
    METHOD64(IDirectInput8A, AddRef), METHOD64(IDirectInput8A, Release), METHOD64(IDirectInput8A, CreateDevice), METHOD64(IDirectInput8A, EnumDevices),
    METHOD64(IDirectInput8A, GetDeviceStatus), METHOD64(IDirectInput8A, RunControlPanel), METHOD64(IDirectInput8A, Initialize),
    METHOD64(IDirectInput8A, FindDevice), METHOD64(IDirectInput8A, EnumDevicesBySemantics), METHOD64(IDirectInput8A, ConfigureDevices))
const GUID id64_IDirectSound = {0x279afa83, 0x4981, 0x11ce, {0xa5, 0x21, 0x00, 0x20, 0xaf, 0x0b, 0xe5, 0x60}};
INTERFACE64(IDirectSound, &id64_IDirectSound,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectSound, CreateSoundBuffer),
    METHOD64(IDirectSound, GetCaps), METHOD64(IDirectSound, DuplicateSoundBuffer), METHOD64(IDirectSound, SetCooperativeLevel), METHOD64(IDirectSound, Compact),
    METHOD64(IDirectSound, GetSpeakerConfig), METHOD64(IDirectSound, SetSpeakerConfig), METHOD64(IDirectSound, Initialize))
const GUID id64_IDirectSoundBuffer = {0x279afa85, 0x4981, 0x11ce, {0xa5, 0x21, 0x00, 0x20, 0xaf, 0x0b, 0xe5, 0x60}};
INTERFACE64(IDirectSoundBuffer, &id64_IDirectSoundBuffer,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectSoundBuffer, GetCaps),
    METHOD64(IDirectSoundBuffer, GetCurrentPosition), METHOD64(IDirectSoundBuffer, GetFormat), METHOD64(IDirectSoundBuffer, GetVolume),
    METHOD64(IDirectSoundBuffer, GetPan), METHOD64(IDirectSoundBuffer, GetFrequency), METHOD64(IDirectSoundBuffer, GetStatus),
    METHOD64(IDirectSoundBuffer, Initialize), METHOD64(IDirectSoundBuffer, Lock), METHOD64(IDirectSoundBuffer, Play),
    METHOD64(IDirectSoundBuffer, SetCurrentPosition), METHOD64(IDirectSoundBuffer, SetFormat), METHOD64(IDirectSoundBuffer, SetVolume),
    METHOD64(IDirectSoundBuffer, SetPan), METHOD64(IDirectSoundBuffer, SetFrequency), METHOD64(IDirectSoundBuffer, Stop), METHOD64(IDirectSoundBuffer, Unlock),
    METHOD64(IDirectSoundBuffer, Restore))
const GUID id64_IDirectSound8 = {0xc50a7e93, 0xf395, 0x4834, {0x9e, 0xf6, 0x7f, 0xa9, 0x9d, 0xe5, 0x09, 0x66}};
INTERFACE64(IDirectSound8, &id64_IDirectSound8,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectSound, CreateSoundBuffer),
    METHOD64(IDirectSound, GetCaps), METHOD64(IDirectSound, DuplicateSoundBuffer), METHOD64(IDirectSound, SetCooperativeLevel), METHOD64(IDirectSound, Compact),
    METHOD64(IDirectSound, GetSpeakerConfig), METHOD64(IDirectSound, SetSpeakerConfig), METHOD64(IDirectSound, Initialize),
    METHOD64(IDirectSound8, QueryInterface), METHOD64(IDirectSound8, AddRef), METHOD64(IDirectSound8, Release), METHOD64(IDirectSound8, CreateSoundBuffer),
    METHOD64(IDirectSound8, GetCaps), METHOD64(IDirectSound8, DuplicateSoundBuffer), METHOD64(IDirectSound8, SetCooperativeLevel),
    METHOD64(IDirectSound8, Compact), METHOD64(IDirectSound8, GetSpeakerConfig), METHOD64(IDirectSound8, SetSpeakerConfig), METHOD64(IDirectSound8, Initialize),
    METHOD64(IDirectSound8, VerifyCertification))
const GUID id64_IDirectSoundBuffer8 = {0x6825a449, 0x7524, 0x4d82, {0x92, 0x0f, 0x50, 0xe3, 0x6a, 0xb3, 0xab, 0x1e}};
INTERFACE64(IDirectSoundBuffer8, &id64_IDirectSoundBuffer8,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectSoundBuffer, GetCaps),
    METHOD64(IDirectSoundBuffer, GetCurrentPosition), METHOD64(IDirectSoundBuffer, GetFormat), METHOD64(IDirectSoundBuffer, GetVolume),
    METHOD64(IDirectSoundBuffer, GetPan), METHOD64(IDirectSoundBuffer, GetFrequency), METHOD64(IDirectSoundBuffer, GetStatus),
    METHOD64(IDirectSoundBuffer, Initialize), METHOD64(IDirectSoundBuffer, Lock), METHOD64(IDirectSoundBuffer, Play),
    METHOD64(IDirectSoundBuffer, SetCurrentPosition), METHOD64(IDirectSoundBuffer, SetFormat), METHOD64(IDirectSoundBuffer, SetVolume),
    METHOD64(IDirectSoundBuffer, SetPan), METHOD64(IDirectSoundBuffer, SetFrequency), METHOD64(IDirectSoundBuffer, Stop), METHOD64(IDirectSoundBuffer, Unlock),
    METHOD64(IDirectSoundBuffer, Restore), METHOD64(IDirectSoundBuffer8, QueryInterface), METHOD64(IDirectSoundBuffer8, AddRef),
    METHOD64(IDirectSoundBuffer8, Release), METHOD64(IDirectSoundBuffer8, GetCaps), METHOD64(IDirectSoundBuffer8, GetCurrentPosition),
    METHOD64(IDirectSoundBuffer8, GetFormat), METHOD64(IDirectSoundBuffer8, GetVolume), METHOD64(IDirectSoundBuffer8, GetPan),
    METHOD64(IDirectSoundBuffer8, GetFrequency), METHOD64(IDirectSoundBuffer8, GetStatus), METHOD64(IDirectSoundBuffer8, Initialize),
    METHOD64(IDirectSoundBuffer8, Lock), METHOD64(IDirectSoundBuffer8, Play), METHOD64(IDirectSoundBuffer8, SetCurrentPosition),
    METHOD64(IDirectSoundBuffer8, SetFormat), METHOD64(IDirectSoundBuffer8, SetVolume), METHOD64(IDirectSoundBuffer8, SetPan),
    METHOD64(IDirectSoundBuffer8, SetFrequency), METHOD64(IDirectSoundBuffer8, Stop), METHOD64(IDirectSoundBuffer8, Unlock),
    METHOD64(IDirectSoundBuffer8, Restore), METHOD64(IDirectSoundBuffer8, SetFX), METHOD64(IDirectSoundBuffer8, AcquireResources),
    METHOD64(IDirectSoundBuffer8, GetObjectInPath))
const GUID id64_IDirectSound3DBuffer = {0x279afa86, 0x4981, 0x11ce, {0xa5, 0x21, 0x00, 0x20, 0xaf, 0x0b, 0xe5, 0x60}};
INTERFACE64(IDirectSound3DBuffer, &id64_IDirectSound3DBuffer,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectSound3DBuffer, QueryInterface),
    METHOD64(IDirectSound3DBuffer, AddRef), METHOD64(IDirectSound3DBuffer, Release), METHOD64(IDirectSound3DBuffer, GetAllParameters),
    METHOD64(IDirectSound3DBuffer, GetConeAngles), METHOD64(IDirectSound3DBuffer, GetConeOrientation), METHOD64(IDirectSound3DBuffer, GetConeOutsideVolume),
    METHOD64(IDirectSound3DBuffer, GetMaxDistance), METHOD64(IDirectSound3DBuffer, GetMinDistance), METHOD64(IDirectSound3DBuffer, GetMode),
    METHOD64(IDirectSound3DBuffer, GetPosition), METHOD64(IDirectSound3DBuffer, GetVelocity), METHOD64(IDirectSound3DBuffer, SetAllParameters),
    METHOD64(IDirectSound3DBuffer, SetConeAngles), METHOD64(IDirectSound3DBuffer, SetConeOrientation), METHOD64(IDirectSound3DBuffer, SetConeOutsideVolume),
    METHOD64(IDirectSound3DBuffer, SetMaxDistance), METHOD64(IDirectSound3DBuffer, SetMinDistance), METHOD64(IDirectSound3DBuffer, SetMode),
    METHOD64(IDirectSound3DBuffer, SetPosition), METHOD64(IDirectSound3DBuffer, SetVelocity))
const GUID id64_IDirectSound3DListener = {0x279afa84, 0x4981, 0x11ce, {0xa5, 0x21, 0x00, 0x20, 0xaf, 0x0b, 0xe5, 0x60}};
INTERFACE64(IDirectSound3DListener, &id64_IDirectSound3DListener,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectSound3DListener, QueryInterface),
    METHOD64(IDirectSound3DListener, AddRef), METHOD64(IDirectSound3DListener, Release), METHOD64(IDirectSound3DListener, GetAllParameters),
    METHOD64(IDirectSound3DListener, GetDistanceFactor), METHOD64(IDirectSound3DListener, GetDopplerFactor), METHOD64(IDirectSound3DListener, GetOrientation),
    METHOD64(IDirectSound3DListener, GetPosition), METHOD64(IDirectSound3DListener, GetRolloffFactor), METHOD64(IDirectSound3DListener, GetVelocity),
    METHOD64(IDirectSound3DListener, SetAllParameters), METHOD64(IDirectSound3DListener, SetDistanceFactor), METHOD64(IDirectSound3DListener, SetDopplerFactor),
    METHOD64(IDirectSound3DListener, SetOrientation), METHOD64(IDirectSound3DListener, SetPosition), METHOD64(IDirectSound3DListener, SetRolloffFactor),
    METHOD64(IDirectSound3DListener, SetVelocity), METHOD64(IDirectSound3DListener, CommitDeferredSettings))
const GUID id64_IDirectSoundNotify = {0xb0210783, 0x89cd, 0x11d0, {0xaf, 0x08, 0x00, 0xa0, 0xc9, 0x25, 0xcd, 0x16}};
INTERFACE64(IDirectSoundNotify, &id64_IDirectSoundNotify,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectSoundNotify, QueryInterface),
    METHOD64(IDirectSoundNotify, AddRef), METHOD64(IDirectSoundNotify, Release), METHOD64(IDirectSoundNotify, SetNotificationPositions))
const GUID id64_IDirectXFile = {0x3d82ab40, 0x62da, 0x11cf, {0xab, 0x39, 0x00, 0x20, 0xaf, 0x71, 0xe4, 0x33}};
INTERFACE64(IDirectXFile, &id64_IDirectXFile,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectXFile, QueryInterface),
    METHOD64(IDirectXFile, AddRef), METHOD64(IDirectXFile, Release), METHOD64(IDirectXFile, CreateEnumObject), METHOD64(IDirectXFile, CreateSaveObject),
    METHOD64(IDirectXFile, RegisterTemplates))
const GUID id64_IDirectXFileEnumObject = {0x3d82ab41, 0x62da, 0x11cf, {0xab, 0x39, 0x00, 0x20, 0xaf, 0x71, 0xe4, 0x33}};
INTERFACE64(IDirectXFileEnumObject, &id64_IDirectXFileEnumObject,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectXFileEnumObject, QueryInterface),
    METHOD64(IDirectXFileEnumObject, AddRef), METHOD64(IDirectXFileEnumObject, Release), METHOD64(IDirectXFileEnumObject, GetNextDataObject),
    METHOD64(IDirectXFileEnumObject, GetDataObjectById), METHOD64(IDirectXFileEnumObject, GetDataObjectByName))
const GUID id64_IDirectXFileSaveObject = {0x3d82ab42, 0x62da, 0x11cf, {0xab, 0x39, 0x00, 0x20, 0xaf, 0x71, 0xe4, 0x33}};
INTERFACE64(IDirectXFileSaveObject, &id64_IDirectXFileSaveObject,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectXFileSaveObject, QueryInterface),
    METHOD64(IDirectXFileSaveObject, AddRef), METHOD64(IDirectXFileSaveObject, Release), METHOD64(IDirectXFileSaveObject, SaveTemplates),
    METHOD64(IDirectXFileSaveObject, CreateDataObject), METHOD64(IDirectXFileSaveObject, SaveData))
const GUID id64_IDirectXFileObject = {0x3d82ab43, 0x62da, 0x11cf, {0xab, 0x39, 0x00, 0x20, 0xaf, 0x71, 0xe4, 0x33}};
INTERFACE64(IDirectXFileObject, &id64_IDirectXFileObject,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectXFileObject, QueryInterface),
    METHOD64(IDirectXFileObject, AddRef), METHOD64(IDirectXFileObject, Release), METHOD64(IDirectXFileObject, GetName), METHOD64(IDirectXFileObject, GetId))
const GUID id64_IDirectXFileData = {0x3d82ab44, 0x62da, 0x11cf, {0xab, 0x39, 0x00, 0x20, 0xaf, 0x71, 0xe4, 0x33}};
INTERFACE64(IDirectXFileData, &id64_IDirectXFileData,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectXFileObject, QueryInterface),
    METHOD64(IDirectXFileObject, AddRef), METHOD64(IDirectXFileObject, Release), METHOD64(IDirectXFileObject, GetName), METHOD64(IDirectXFileObject, GetId),
    METHOD64(IDirectXFileData, QueryInterface), METHOD64(IDirectXFileData, AddRef), METHOD64(IDirectXFileData, Release), METHOD64(IDirectXFileData, GetName),
    METHOD64(IDirectXFileData, GetId), METHOD64(IDirectXFileData, GetData), METHOD64(IDirectXFileData, GetType), METHOD64(IDirectXFileData, GetNextObject),
    METHOD64(IDirectXFileData, AddDataObject), METHOD64(IDirectXFileData, AddDataReference), METHOD64(IDirectXFileData, AddBinaryObject))
const GUID id64_IDirectXFileDataReference = {0x3d82ab45, 0x62da, 0x11cf, {0xab, 0x39, 0x00, 0x20, 0xaf, 0x71, 0xe4, 0x33}};
INTERFACE64(IDirectXFileDataReference, &id64_IDirectXFileDataReference,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectXFileObject, QueryInterface),
    METHOD64(IDirectXFileObject, AddRef), METHOD64(IDirectXFileObject, Release), METHOD64(IDirectXFileObject, GetName), METHOD64(IDirectXFileObject, GetId),
    METHOD64(IDirectXFileDataReference, QueryInterface), METHOD64(IDirectXFileDataReference, AddRef), METHOD64(IDirectXFileDataReference, Release),
    METHOD64(IDirectXFileDataReference, GetName), METHOD64(IDirectXFileDataReference, GetId), METHOD64(IDirectXFileDataReference, Resolve))
const GUID id64_IDirectXFileBinary = {0x3d82ab46, 0x62da, 0x11cf, {0xab, 0x39, 0x00, 0x20, 0xaf, 0x71, 0xe4, 0x33}};
INTERFACE64(IDirectXFileBinary, &id64_IDirectXFileBinary,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirectXFileObject, QueryInterface),
    METHOD64(IDirectXFileObject, AddRef), METHOD64(IDirectXFileObject, Release), METHOD64(IDirectXFileObject, GetName), METHOD64(IDirectXFileObject, GetId),
    METHOD64(IDirectXFileBinary, QueryInterface), METHOD64(IDirectXFileBinary, AddRef), METHOD64(IDirectXFileBinary, Release),
    METHOD64(IDirectXFileBinary, GetName), METHOD64(IDirectXFileBinary, GetId), METHOD64(IDirectXFileBinary, GetSize),
    METHOD64(IDirectXFileBinary, GetMimeType), METHOD64(IDirectXFileBinary, Read))
const GUID id64_IPropertyStore = {0x886d8eeb, 0x8cf2, 0x4446, {0x8d, 0x02, 0xcd, 0xba, 0x1d, 0xbd, 0xcf, 0x99}};
INTERFACE64(IPropertyStore, &id64_IPropertyStore,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IPropertyStore, GetCount),
    METHOD64(IPropertyStore, GetAt), METHOD64(IPropertyStore, GetValue), METHOD64(IPropertyStore, SetValue), METHOD64(IPropertyStore, Commit))
const GUID id64_IMFAttributes = {0x2cd2d921, 0xc447, 0x44a7, {0xa1, 0x3c, 0x4a, 0xda, 0xbf, 0xc2, 0x47, 0xe3}};
INTERFACE64(IMFAttributes, &id64_IMFAttributes,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IMFAttributes, GetItem),
    METHOD64(IMFAttributes, GetItemType), METHOD64(IMFAttributes, CompareItem), METHOD64(IMFAttributes, Compare), METHOD64(IMFAttributes, GetUINT32),
    METHOD64(IMFAttributes, GetUINT64), METHOD64(IMFAttributes, GetDouble), METHOD64(IMFAttributes, GetGUID), METHOD64(IMFAttributes, GetStringLength),
    METHOD64(IMFAttributes, GetString), METHOD64(IMFAttributes, GetAllocatedString), METHOD64(IMFAttributes, GetBlobSize), METHOD64(IMFAttributes, GetBlob),
    METHOD64(IMFAttributes, GetAllocatedBlob), METHOD64(IMFAttributes, GetUnknown), METHOD64(IMFAttributes, SetItem), METHOD64(IMFAttributes, DeleteItem),
    METHOD64(IMFAttributes, DeleteAllItems), METHOD64(IMFAttributes, SetUINT32), METHOD64(IMFAttributes, SetUINT64), METHOD64(IMFAttributes, SetDouble),
    METHOD64(IMFAttributes, SetGUID), METHOD64(IMFAttributes, SetString), METHOD64(IMFAttributes, SetBlob), METHOD64(IMFAttributes, SetUnknown),
    METHOD64(IMFAttributes, LockStore), METHOD64(IMFAttributes, UnlockStore), METHOD64(IMFAttributes, GetCount), METHOD64(IMFAttributes, GetItemByIndex),
    METHOD64(IMFAttributes, CopyAllItems))
const GUID id64_IMFMediaBuffer = {0x045fa593, 0x8799, 0x42b8, {0xbc, 0x8d, 0x89, 0x68, 0xc6, 0x45, 0x35, 0x07}};
INTERFACE64(IMFMediaBuffer, &id64_IMFMediaBuffer,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IMFMediaBuffer, Lock),
    METHOD64(IMFMediaBuffer, Unlock), METHOD64(IMFMediaBuffer, GetCurrentLength), METHOD64(IMFMediaBuffer, SetCurrentLength),
    METHOD64(IMFMediaBuffer, GetMaxLength))
const GUID id64_IMF2DBuffer = {0x7dc9d5f9, 0x9ed9, 0x44ec, {0x9b, 0xbf, 0x06, 0x00, 0xbb, 0x58, 0x9f, 0xbb}};
INTERFACE64(IMF2DBuffer, &id64_IMF2DBuffer,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IMF2DBuffer, Lock2D), METHOD64(IMF2DBuffer, Unlock2D),
    METHOD64(IMF2DBuffer, GetScanline0AndPitch), METHOD64(IMF2DBuffer, IsContiguousFormat), METHOD64(IMF2DBuffer, GetContiguousLength),
    METHOD64(IMF2DBuffer, ContiguousCopyTo), METHOD64(IMF2DBuffer, ContiguousCopyFrom))
const GUID id64_IMFSample = {0xc40a00f2, 0xb93a, 0x4d80, {0xae, 0x8c, 0x5a, 0x1c, 0x63, 0x4f, 0x58, 0xe4}};
INTERFACE64(IMFSample, &id64_IMFSample,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IMFAttributes, GetItem),
    METHOD64(IMFAttributes, GetItemType), METHOD64(IMFAttributes, CompareItem), METHOD64(IMFAttributes, Compare), METHOD64(IMFAttributes, GetUINT32),
    METHOD64(IMFAttributes, GetUINT64), METHOD64(IMFAttributes, GetDouble), METHOD64(IMFAttributes, GetGUID), METHOD64(IMFAttributes, GetStringLength),
    METHOD64(IMFAttributes, GetString), METHOD64(IMFAttributes, GetAllocatedString), METHOD64(IMFAttributes, GetBlobSize), METHOD64(IMFAttributes, GetBlob),
    METHOD64(IMFAttributes, GetAllocatedBlob), METHOD64(IMFAttributes, GetUnknown), METHOD64(IMFAttributes, SetItem), METHOD64(IMFAttributes, DeleteItem),
    METHOD64(IMFAttributes, DeleteAllItems), METHOD64(IMFAttributes, SetUINT32), METHOD64(IMFAttributes, SetUINT64), METHOD64(IMFAttributes, SetDouble),
    METHOD64(IMFAttributes, SetGUID), METHOD64(IMFAttributes, SetString), METHOD64(IMFAttributes, SetBlob), METHOD64(IMFAttributes, SetUnknown),
    METHOD64(IMFAttributes, LockStore), METHOD64(IMFAttributes, UnlockStore), METHOD64(IMFAttributes, GetCount), METHOD64(IMFAttributes, GetItemByIndex),
    METHOD64(IMFAttributes, CopyAllItems), METHOD64(IMFSample, GetSampleFlags), METHOD64(IMFSample, SetSampleFlags), METHOD64(IMFSample, GetSampleTime),
    METHOD64(IMFSample, SetSampleTime), METHOD64(IMFSample, GetSampleDuration), METHOD64(IMFSample, SetSampleDuration), METHOD64(IMFSample, GetBufferCount),
    METHOD64(IMFSample, GetBufferByIndex), METHOD64(IMFSample, ConvertToContiguousBuffer), METHOD64(IMFSample, AddBuffer),
    METHOD64(IMFSample, RemoveBufferByIndex), METHOD64(IMFSample, RemoveAllBuffers), METHOD64(IMFSample, GetTotalLength), METHOD64(IMFSample, CopyToBuffer))
const GUID id64_IMFMediaType = {0x44ae0fa8, 0xea31, 0x4109, {0x8d, 0x2e, 0x4c, 0xae, 0x49, 0x97, 0xc5, 0x55}};
INTERFACE64(IMFMediaType, &id64_IMFMediaType,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IMFAttributes, GetItem),
    METHOD64(IMFAttributes, GetItemType), METHOD64(IMFAttributes, CompareItem), METHOD64(IMFAttributes, Compare), METHOD64(IMFAttributes, GetUINT32),
    METHOD64(IMFAttributes, GetUINT64), METHOD64(IMFAttributes, GetDouble), METHOD64(IMFAttributes, GetGUID), METHOD64(IMFAttributes, GetStringLength),
    METHOD64(IMFAttributes, GetString), METHOD64(IMFAttributes, GetAllocatedString), METHOD64(IMFAttributes, GetBlobSize), METHOD64(IMFAttributes, GetBlob),
    METHOD64(IMFAttributes, GetAllocatedBlob), METHOD64(IMFAttributes, GetUnknown), METHOD64(IMFAttributes, SetItem), METHOD64(IMFAttributes, DeleteItem),
    METHOD64(IMFAttributes, DeleteAllItems), METHOD64(IMFAttributes, SetUINT32), METHOD64(IMFAttributes, SetUINT64), METHOD64(IMFAttributes, SetDouble),
    METHOD64(IMFAttributes, SetGUID), METHOD64(IMFAttributes, SetString), METHOD64(IMFAttributes, SetBlob), METHOD64(IMFAttributes, SetUnknown),
    METHOD64(IMFAttributes, LockStore), METHOD64(IMFAttributes, UnlockStore), METHOD64(IMFAttributes, GetCount), METHOD64(IMFAttributes, GetItemByIndex),
    METHOD64(IMFAttributes, CopyAllItems), METHOD64(IMFMediaType, GetMajorType), METHOD64(IMFMediaType, IsCompressedFormat), METHOD64(IMFMediaType, IsEqual),
    METHOD64(IMFMediaType, GetRepresentation), METHOD64(IMFMediaType, FreeRepresentation))
const GUID id64_IMFAsyncResult = {0xac6b7889, 0x0740, 0x4d51, {0x86, 0x19, 0x90, 0x59, 0x94, 0xa5, 0x5c, 0xc6}};
INTERFACE64(IMFAsyncResult, &id64_IMFAsyncResult,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IMFAsyncResult, GetState),
    METHOD64(IMFAsyncResult, GetStatus), METHOD64(IMFAsyncResult, SetStatus), METHOD64(IMFAsyncResult, GetObjectA), METHOD64(IMFAsyncResult, GetStateNoAddRef))
const GUID id64_IMFAsyncCallback = {0xa27003cf, 0x2354, 0x4f2a, {0x8d, 0x6a, 0xab, 0x7c, 0xff, 0x15, 0x43, 0x7e}};
INTERFACE64(IMFAsyncCallback, &id64_IMFAsyncCallback,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IMFAsyncCallback, GetParameters),
    METHOD64(IMFAsyncCallback, Invoke))
const GUID id64_IMFByteStream = {0xad4c1b00, 0x4bf7, 0x422f, {0x91, 0x75, 0x75, 0x66, 0x93, 0xd9, 0x13, 0x0d}};
INTERFACE64(IMFByteStream, &id64_IMFByteStream,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IMFByteStream, GetCapabilities),
    METHOD64(IMFByteStream, GetLength), METHOD64(IMFByteStream, SetLength), METHOD64(IMFByteStream, GetCurrentPosition),
    METHOD64(IMFByteStream, SetCurrentPosition), METHOD64(IMFByteStream, IsEndOfStream), METHOD64(IMFByteStream, Read), METHOD64(IMFByteStream, BeginRead),
    METHOD64(IMFByteStream, EndRead), METHOD64(IMFByteStream, Write), METHOD64(IMFByteStream, BeginWrite), METHOD64(IMFByteStream, EndWrite),
    METHOD64(IMFByteStream, Seek), METHOD64(IMFByteStream, Flush), METHOD64(IMFByteStream, Close))
const GUID id64_IMFMediaEvent = {0xdf598932, 0xf10c, 0x4e39, {0xbb, 0xa2, 0xc3, 0x08, 0xf1, 0x01, 0xda, 0xa3}};
INTERFACE64(IMFMediaEvent, &id64_IMFMediaEvent,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IMFAttributes, GetItem),
    METHOD64(IMFAttributes, GetItemType), METHOD64(IMFAttributes, CompareItem), METHOD64(IMFAttributes, Compare), METHOD64(IMFAttributes, GetUINT32),
    METHOD64(IMFAttributes, GetUINT64), METHOD64(IMFAttributes, GetDouble), METHOD64(IMFAttributes, GetGUID), METHOD64(IMFAttributes, GetStringLength),
    METHOD64(IMFAttributes, GetString), METHOD64(IMFAttributes, GetAllocatedString), METHOD64(IMFAttributes, GetBlobSize), METHOD64(IMFAttributes, GetBlob),
    METHOD64(IMFAttributes, GetAllocatedBlob), METHOD64(IMFAttributes, GetUnknown), METHOD64(IMFAttributes, SetItem), METHOD64(IMFAttributes, DeleteItem),
    METHOD64(IMFAttributes, DeleteAllItems), METHOD64(IMFAttributes, SetUINT32), METHOD64(IMFAttributes, SetUINT64), METHOD64(IMFAttributes, SetDouble),
    METHOD64(IMFAttributes, SetGUID), METHOD64(IMFAttributes, SetString), METHOD64(IMFAttributes, SetBlob), METHOD64(IMFAttributes, SetUnknown),
    METHOD64(IMFAttributes, LockStore), METHOD64(IMFAttributes, UnlockStore), METHOD64(IMFAttributes, GetCount), METHOD64(IMFAttributes, GetItemByIndex),
    METHOD64(IMFAttributes, CopyAllItems), METHOD64(IMFMediaEvent, GetType), METHOD64(IMFMediaEvent, GetExtendedType), METHOD64(IMFMediaEvent, GetStatus),
    METHOD64(IMFMediaEvent, GetValue))
const GUID id64_IMFMediaEventGenerator = {0x2cd0bd52, 0xbcd5, 0x4b89, {0xb6, 0x2c, 0xea, 0xdc, 0x0c, 0x03, 0x1e, 0x7d}};
INTERFACE64(IMFMediaEventGenerator, &id64_IMFMediaEventGenerator,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IMFMediaEventGenerator, GetEvent),
    METHOD64(IMFMediaEventGenerator, BeginGetEvent), METHOD64(IMFMediaEventGenerator, EndGetEvent), METHOD64(IMFMediaEventGenerator, QueueEvent))
const GUID id64_IMFMediaTypeHandler = {0xe93dcf6c, 0x4b07, 0x4e1e, {0x81, 0x23, 0xaa, 0x16, 0xed, 0x6e, 0xad, 0xf5}};
INTERFACE64(IMFMediaTypeHandler, &id64_IMFMediaTypeHandler,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IMFMediaTypeHandler, IsMediaTypeSupported),
    METHOD64(IMFMediaTypeHandler, GetMediaTypeCount), METHOD64(IMFMediaTypeHandler, GetMediaTypeByIndex), METHOD64(IMFMediaTypeHandler, SetCurrentMediaType),
    METHOD64(IMFMediaTypeHandler, GetCurrentMediaType), METHOD64(IMFMediaTypeHandler, GetMajorType))
const GUID id64_IMFStreamDescriptor = {0x56c03d9c, 0x9dbb, 0x45f5, {0xab, 0x4b, 0xd8, 0x0f, 0x47, 0xc0, 0x59, 0x38}};
INTERFACE64(IMFStreamDescriptor, &id64_IMFStreamDescriptor,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IMFAttributes, GetItem),
    METHOD64(IMFAttributes, GetItemType), METHOD64(IMFAttributes, CompareItem), METHOD64(IMFAttributes, Compare), METHOD64(IMFAttributes, GetUINT32),
    METHOD64(IMFAttributes, GetUINT64), METHOD64(IMFAttributes, GetDouble), METHOD64(IMFAttributes, GetGUID), METHOD64(IMFAttributes, GetStringLength),
    METHOD64(IMFAttributes, GetString), METHOD64(IMFAttributes, GetAllocatedString), METHOD64(IMFAttributes, GetBlobSize), METHOD64(IMFAttributes, GetBlob),
    METHOD64(IMFAttributes, GetAllocatedBlob), METHOD64(IMFAttributes, GetUnknown), METHOD64(IMFAttributes, SetItem), METHOD64(IMFAttributes, DeleteItem),
    METHOD64(IMFAttributes, DeleteAllItems), METHOD64(IMFAttributes, SetUINT32), METHOD64(IMFAttributes, SetUINT64), METHOD64(IMFAttributes, SetDouble),
    METHOD64(IMFAttributes, SetGUID), METHOD64(IMFAttributes, SetString), METHOD64(IMFAttributes, SetBlob), METHOD64(IMFAttributes, SetUnknown),
    METHOD64(IMFAttributes, LockStore), METHOD64(IMFAttributes, UnlockStore), METHOD64(IMFAttributes, GetCount), METHOD64(IMFAttributes, GetItemByIndex),
    METHOD64(IMFAttributes, CopyAllItems), METHOD64(IMFStreamDescriptor, GetStreamIdentifier), METHOD64(IMFStreamDescriptor, GetMediaTypeHandler))
const GUID id64_IMFPresentationDescriptor = {0x03cb2711, 0x24d7, 0x4db6, {0xa1, 0x7f, 0xf3, 0xa7, 0xa4, 0x79, 0xa5, 0x36}};
INTERFACE64(IMFPresentationDescriptor, &id64_IMFPresentationDescriptor,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IMFAttributes, GetItem),
    METHOD64(IMFAttributes, GetItemType), METHOD64(IMFAttributes, CompareItem), METHOD64(IMFAttributes, Compare), METHOD64(IMFAttributes, GetUINT32),
    METHOD64(IMFAttributes, GetUINT64), METHOD64(IMFAttributes, GetDouble), METHOD64(IMFAttributes, GetGUID), METHOD64(IMFAttributes, GetStringLength),
    METHOD64(IMFAttributes, GetString), METHOD64(IMFAttributes, GetAllocatedString), METHOD64(IMFAttributes, GetBlobSize), METHOD64(IMFAttributes, GetBlob),
    METHOD64(IMFAttributes, GetAllocatedBlob), METHOD64(IMFAttributes, GetUnknown), METHOD64(IMFAttributes, SetItem), METHOD64(IMFAttributes, DeleteItem),
    METHOD64(IMFAttributes, DeleteAllItems), METHOD64(IMFAttributes, SetUINT32), METHOD64(IMFAttributes, SetUINT64), METHOD64(IMFAttributes, SetDouble),
    METHOD64(IMFAttributes, SetGUID), METHOD64(IMFAttributes, SetString), METHOD64(IMFAttributes, SetBlob), METHOD64(IMFAttributes, SetUnknown),
    METHOD64(IMFAttributes, LockStore), METHOD64(IMFAttributes, UnlockStore), METHOD64(IMFAttributes, GetCount), METHOD64(IMFAttributes, GetItemByIndex),
    METHOD64(IMFAttributes, CopyAllItems), METHOD64(IMFPresentationDescriptor, GetStreamDescriptorCount),
    METHOD64(IMFPresentationDescriptor, GetStreamDescriptorByIndex), METHOD64(IMFPresentationDescriptor, SelectStream),
    METHOD64(IMFPresentationDescriptor, DeselectStream), METHOD64(IMFPresentationDescriptor, Clone))
const GUID id64_IMFMediaSource = {0x279a808d, 0xaec7, 0x40c8, {0x9c, 0x6b, 0xa6, 0xb4, 0x92, 0xc7, 0x8a, 0x66}};
INTERFACE64(IMFMediaSource, &id64_IMFMediaSource,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IMFMediaEventGenerator, GetEvent),
    METHOD64(IMFMediaEventGenerator, BeginGetEvent), METHOD64(IMFMediaEventGenerator, EndGetEvent), METHOD64(IMFMediaEventGenerator, QueueEvent),
    METHOD64(IMFMediaSource, GetCharacteristics), METHOD64(IMFMediaSource, CreatePresentationDescriptor), METHOD64(IMFMediaSource, Start),
    METHOD64(IMFMediaSource, Stop), METHOD64(IMFMediaSource, Pause), METHOD64(IMFMediaSource, Shutdown))
const GUID id64_IMFSourceResolver = {0xfbe5a32d, 0xa497, 0x4b61, {0xbb, 0x85, 0x97, 0xb1, 0xa8, 0x48, 0xa6, 0xe3}};
INTERFACE64(IMFSourceResolver, &id64_IMFSourceResolver,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IMFSourceResolver, CreateObjectFromURL),
    METHOD64(IMFSourceResolver, CreateObjectFromByteStream), METHOD64(IMFSourceResolver, BeginCreateObjectFromURL),
    METHOD64(IMFSourceResolver, EndCreateObjectFromURL), METHOD64(IMFSourceResolver, BeginCreateObjectFromByteStream),
    METHOD64(IMFSourceResolver, EndCreateObjectFromByteStream), METHOD64(IMFSourceResolver, CancelObjectCreation))
const GUID id64_IMFGetService = {0xfa993888, 0x4383, 0x415a, {0xa9, 0x30, 0xdd, 0x47, 0x2a, 0x8c, 0xf6, 0xf7}};
INTERFACE64(IMFGetService, &id64_IMFGetService,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IMFGetService, GetService))
const GUID id64_IMFSourceReader = {0x70ae66f2, 0xc809, 0x4e4f, {0x89, 0x15, 0xbd, 0xcb, 0x40, 0x6b, 0x79, 0x93}};
INTERFACE64(IMFSourceReader, &id64_IMFSourceReader,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IMFSourceReader, GetStreamSelection),
    METHOD64(IMFSourceReader, SetStreamSelection), METHOD64(IMFSourceReader, GetNativeMediaType), METHOD64(IMFSourceReader, GetCurrentMediaType),
    METHOD64(IMFSourceReader, SetCurrentMediaType), METHOD64(IMFSourceReader, SetCurrentPosition), METHOD64(IMFSourceReader, ReadSample),
    METHOD64(IMFSourceReader, Flush), METHOD64(IMFSourceReader, GetServiceForStream), METHOD64(IMFSourceReader, GetPresentationAttribute))
const GUID id64_IMFSourceReaderCallback = {0xdeec8d99, 0xfa1d, 0x4d82, {0x84, 0xc2, 0x2c, 0x89, 0x69, 0x94, 0x48, 0x67}};
INTERFACE64(IMFSourceReaderCallback, &id64_IMFSourceReaderCallback,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IMFSourceReaderCallback, OnReadSample),
    METHOD64(IMFSourceReaderCallback, OnFlush), METHOD64(IMFSourceReaderCallback, OnEvent))
const GUID id64_IMMDevice = {0xd666063f, 0x1587, 0x4e43, {0x81, 0xf1, 0xb9, 0x48, 0xe8, 0x07, 0x36, 0x3f}};
INTERFACE64(IMMDevice, &id64_IMMDevice,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IMMDevice, Activate),
    METHOD64(IMMDevice, OpenPropertyStore), METHOD64(IMMDevice, GetId), METHOD64(IMMDevice, GetState))
const GUID id64_IMMDeviceCollection = {0x0bd7a1be, 0x7a1a, 0x44db, {0x83, 0x97, 0xcc, 0x53, 0x92, 0x38, 0x7b, 0x5e}};
INTERFACE64(IMMDeviceCollection, &id64_IMMDeviceCollection,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IMMDeviceCollection, GetCount),
    METHOD64(IMMDeviceCollection, Item))
const GUID id64_IMMEndpoint = {0x1be09788, 0x6894, 0x4089, {0x85, 0x86, 0x9a, 0x2a, 0x6c, 0x26, 0x5a, 0xc5}};
INTERFACE64(IMMEndpoint, &id64_IMMEndpoint,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IMMEndpoint, GetDataFlow))
const GUID id64_IMMDeviceEnumerator = {0xa95664d2, 0x9614, 0x4f35, {0xa7, 0x46, 0xde, 0x8d, 0xb6, 0x36, 0x17, 0xe6}};
INTERFACE64(IMMDeviceEnumerator, &id64_IMMDeviceEnumerator,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IMMDeviceEnumerator, EnumAudioEndpoints),
    METHOD64(IMMDeviceEnumerator, GetDefaultAudioEndpoint), METHOD64(IMMDeviceEnumerator, GetDevice),
    METHOD64(IMMDeviceEnumerator, RegisterEndpointNotificationCallback), METHOD64(IMMDeviceEnumerator, UnregisterEndpointNotificationCallback))
const GUID id64_IWICBitmapSource = {0x00000120, 0xa8f2, 0x4877, {0xba, 0x0a, 0xfd, 0x2b, 0x66, 0x45, 0xfb, 0x94}};
INTERFACE64(IWICBitmapSource, &id64_IWICBitmapSource,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IWICBitmapSource, GetSize),
    METHOD64(IWICBitmapSource, GetPixelFormat), METHOD64(IWICBitmapSource, GetResolution), METHOD64(IWICBitmapSource, CopyPalette),
    METHOD64(IWICBitmapSource, CopyPixels))
const GUID id64_IWICBitmapFrameDecode = {0x3b16811b, 0x6a43, 0x4ec9, {0xa8, 0x13, 0x3d, 0x93, 0x0c, 0x13, 0xb9, 0x40}};
INTERFACE64(IWICBitmapFrameDecode, &id64_IWICBitmapFrameDecode,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IWICBitmapSource, GetSize),
    METHOD64(IWICBitmapSource, GetPixelFormat), METHOD64(IWICBitmapSource, GetResolution), METHOD64(IWICBitmapSource, CopyPalette),
    METHOD64(IWICBitmapSource, CopyPixels), METHOD64(IWICBitmapFrameDecode, GetMetadataQueryReader), METHOD64(IWICBitmapFrameDecode, GetColorContexts),
    METHOD64(IWICBitmapFrameDecode, GetThumbnail))
const GUID id64_IWICFormatConverter = {0x00000301, 0xa8f2, 0x4877, {0xba, 0x0a, 0xfd, 0x2b, 0x66, 0x45, 0xfb, 0x94}};
INTERFACE64(IWICFormatConverter, &id64_IWICFormatConverter,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IWICBitmapSource, GetSize),
    METHOD64(IWICBitmapSource, GetPixelFormat), METHOD64(IWICBitmapSource, GetResolution), METHOD64(IWICBitmapSource, CopyPalette),
    METHOD64(IWICBitmapSource, CopyPixels), METHOD64(IWICFormatConverter, Initialize), METHOD64(IWICFormatConverter, CanConvert))
const GUID id64_IWICBitmapScaler = {0x00000302, 0xa8f2, 0x4877, {0xba, 0x0a, 0xfd, 0x2b, 0x66, 0x45, 0xfb, 0x94}};
INTERFACE64(IWICBitmapScaler, &id64_IWICBitmapScaler,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IWICBitmapSource, GetSize),
    METHOD64(IWICBitmapSource, GetPixelFormat), METHOD64(IWICBitmapSource, GetResolution), METHOD64(IWICBitmapSource, CopyPalette),
    METHOD64(IWICBitmapSource, CopyPixels), METHOD64(IWICBitmapScaler, Initialize))
const GUID id64_IWICStream = {0x135ff860, 0x22b7, 0x4ddf, {0xb0, 0xf6, 0x21, 0x8f, 0x4f, 0x29, 0x9a, 0x43}};
INTERFACE64(IWICStream, &id64_IWICStream,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ISequentialStream, QueryInterface),
    METHOD64(ISequentialStream, AddRef), METHOD64(ISequentialStream, Release), METHOD64(ISequentialStream, Read), METHOD64(ISequentialStream, Write),
    METHOD64(IStream, QueryInterface), METHOD64(IStream, AddRef), METHOD64(IStream, Release), METHOD64(IStream, Read), METHOD64(IStream, Write),
    METHOD64(IStream, Seek), METHOD64(IStream, SetSize), METHOD64(IStream, CopyTo), METHOD64(IStream, Commit), METHOD64(IStream, Revert),
    METHOD64(IStream, LockRegion), METHOD64(IStream, UnlockRegion), METHOD64(IStream, Stat), METHOD64(IStream, Clone),
    METHOD64(IWICStream, InitializeFromIStream), METHOD64(IWICStream, InitializeFromFilename), METHOD64(IWICStream, InitializeFromMemory),
    METHOD64(IWICStream, InitializeFromIStreamRegion))
const GUID id64_IWICBitmapDecoder = {0x9edde9e7, 0x8dee, 0x47ea, {0x99, 0xdf, 0xe6, 0xfa, 0xf2, 0xed, 0x44, 0xbf}};
INTERFACE64(IWICBitmapDecoder, &id64_IWICBitmapDecoder,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IWICBitmapDecoder, QueryCapability),
    METHOD64(IWICBitmapDecoder, Initialize), METHOD64(IWICBitmapDecoder, GetContainerFormat), METHOD64(IWICBitmapDecoder, GetDecoderInfo),
    METHOD64(IWICBitmapDecoder, CopyPalette), METHOD64(IWICBitmapDecoder, GetMetadataQueryReader), METHOD64(IWICBitmapDecoder, GetPreview),
    METHOD64(IWICBitmapDecoder, GetColorContexts), METHOD64(IWICBitmapDecoder, GetThumbnail), METHOD64(IWICBitmapDecoder, GetFrameCount),
    METHOD64(IWICBitmapDecoder, GetFrame))
const GUID id64_IPropertyBag2 = {0x22f55882, 0x280b, 0x11d0, {0xa8, 0xa9, 0x00, 0xa0, 0xc9, 0x0c, 0x20, 0x04}};
INTERFACE64(IPropertyBag2, &id64_IPropertyBag2,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IPropertyBag2, Read), METHOD64(IPropertyBag2, Write),
    METHOD64(IPropertyBag2, CountProperties), METHOD64(IPropertyBag2, GetPropertyInfo), METHOD64(IPropertyBag2, LoadObject))
const GUID id64_IWICBitmapFrameEncode = {0x00000105, 0xa8f2, 0x4877, {0xba, 0x0a, 0xfd, 0x2b, 0x66, 0x45, 0xfb, 0x94}};
INTERFACE64(IWICBitmapFrameEncode, &id64_IWICBitmapFrameEncode,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IWICBitmapFrameEncode, Initialize),
    METHOD64(IWICBitmapFrameEncode, SetSize), METHOD64(IWICBitmapFrameEncode, SetResolution), METHOD64(IWICBitmapFrameEncode, SetPixelFormat),
    METHOD64(IWICBitmapFrameEncode, SetColorContexts), METHOD64(IWICBitmapFrameEncode, SetPalette), METHOD64(IWICBitmapFrameEncode, SetThumbnail),
    METHOD64(IWICBitmapFrameEncode, WritePixels), METHOD64(IWICBitmapFrameEncode, WriteSource), METHOD64(IWICBitmapFrameEncode, Commit),
    METHOD64(IWICBitmapFrameEncode, GetMetadataQueryWriter))
const GUID id64_IWICBitmapEncoder = {0x00000103, 0xa8f2, 0x4877, {0xba, 0x0a, 0xfd, 0x2b, 0x66, 0x45, 0xfb, 0x94}};
INTERFACE64(IWICBitmapEncoder, &id64_IWICBitmapEncoder,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IWICBitmapEncoder, Initialize),
    METHOD64(IWICBitmapEncoder, GetContainerFormat), METHOD64(IWICBitmapEncoder, GetEncoderInfo), METHOD64(IWICBitmapEncoder, SetColorContexts),
    METHOD64(IWICBitmapEncoder, SetPalette), METHOD64(IWICBitmapEncoder, SetThumbnail), METHOD64(IWICBitmapEncoder, SetPreview),
    METHOD64(IWICBitmapEncoder, CreateNewFrame), METHOD64(IWICBitmapEncoder, Commit), METHOD64(IWICBitmapEncoder, GetMetadataQueryWriter))
const GUID id64_IWICImagingFactory = {0xec5ec8a9, 0xc395, 0x4314, {0x9c, 0x77, 0x54, 0xd7, 0xa9, 0x35, 0xff, 0x70}};
INTERFACE64(IWICImagingFactory, &id64_IWICImagingFactory,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IWICImagingFactory, CreateDecoderFromFilename),
    METHOD64(IWICImagingFactory, CreateDecoderFromStream), METHOD64(IWICImagingFactory, CreateDecoderFromFileHandle),
    METHOD64(IWICImagingFactory, CreateComponentInfo), METHOD64(IWICImagingFactory, CreateDecoder), METHOD64(IWICImagingFactory, CreateEncoder),
    METHOD64(IWICImagingFactory, CreatePalette), METHOD64(IWICImagingFactory, CreateFormatConverter), METHOD64(IWICImagingFactory, CreateBitmapScaler),
    METHOD64(IWICImagingFactory, CreateBitmapClipper), METHOD64(IWICImagingFactory, CreateBitmapFlipRotator), METHOD64(IWICImagingFactory, CreateStream),
    METHOD64(IWICImagingFactory, CreateColorContext), METHOD64(IWICImagingFactory, CreateColorTransformer), METHOD64(IWICImagingFactory, CreateBitmap),
    METHOD64(IWICImagingFactory, CreateBitmapFromSource), METHOD64(IWICImagingFactory, CreateBitmapFromSourceRect),
    METHOD64(IWICImagingFactory, CreateBitmapFromMemory), METHOD64(IWICImagingFactory, CreateBitmapFromHBITMAP),
    METHOD64(IWICImagingFactory, CreateBitmapFromHICON), METHOD64(IWICImagingFactory, CreateComponentEnumerator),
    METHOD64(IWICImagingFactory, CreateFastMetadataEncoderFromDecoder), METHOD64(IWICImagingFactory, CreateFastMetadataEncoderFromFrameDecode),
    METHOD64(IWICImagingFactory, CreateQueryWriter), METHOD64(IWICImagingFactory, CreateQueryWriterFromReader))
void know_interfaces64_direct()
{
    static const Interface64 *const all[] = {
        interface64<IAudioClient>(),
        interface64<IAudioClient2>(),
        interface64<IAudioClient3>(),
        interface64<IAudioRenderClient>(),
        interface64<IAudioClock>(),
        interface64<ISimpleAudioVolume>(),
        interface64<IDirectDraw>(),
        interface64<IDirectDrawSurface>(),
        interface64<IDirectDrawPalette>(),
        interface64<IDirectDrawClipper>(),
        interface64<IDirectDraw7>(),
        interface64<IDirectDrawSurface7>(),
        interface64<IDirectDraw2>(),
        interface64<IDirectDraw4>(),
        interface64<IDirectDrawSurface2>(),
        interface64<IDirectDrawSurface3>(),
        interface64<IDirectDrawSurface4>(),
        interface64<IDirectDrawGammaControl>(),
        interface64<IDirectDrawColorControl>(),
        interface64<IDirectInputEffect>(),
        interface64<IDirectInputDeviceA>(),
        interface64<IDirectInputDevice2A>(),
        interface64<IDirectInputDevice7A>(),
        interface64<IDirectInputDevice8A>(),
        interface64<IDirectInputA>(),
        interface64<IDirectInput7A>(),
        interface64<IDirectInput8A>(),
        interface64<IDirectSound>(),
        interface64<IDirectSoundBuffer>(),
        interface64<IDirectSound8>(),
        interface64<IDirectSoundBuffer8>(),
        interface64<IDirectSound3DBuffer>(),
        interface64<IDirectSound3DListener>(),
        interface64<IDirectSoundNotify>(),
        interface64<IDirectXFile>(),
        interface64<IDirectXFileEnumObject>(),
        interface64<IDirectXFileSaveObject>(),
        interface64<IDirectXFileObject>(),
        interface64<IDirectXFileData>(),
        interface64<IDirectXFileDataReference>(),
        interface64<IDirectXFileBinary>(),
        interface64<IPropertyStore>(),
        interface64<IMFAttributes>(),
        interface64<IMFMediaBuffer>(),
        interface64<IMF2DBuffer>(),
        interface64<IMFSample>(),
        interface64<IMFMediaType>(),
        interface64<IMFAsyncResult>(),
        interface64<IMFAsyncCallback>(),
        interface64<IMFByteStream>(),
        interface64<IMFMediaEvent>(),
        interface64<IMFMediaEventGenerator>(),
        interface64<IMFMediaTypeHandler>(),
        interface64<IMFStreamDescriptor>(),
        interface64<IMFPresentationDescriptor>(),
        interface64<IMFMediaSource>(),
        interface64<IMFSourceResolver>(),
        interface64<IMFGetService>(),
        interface64<IMFSourceReader>(),
        interface64<IMFSourceReaderCallback>(),
        interface64<IMMDevice>(),
        interface64<IMMDeviceCollection>(),
        interface64<IMMEndpoint>(),
        interface64<IMMDeviceEnumerator>(),
        interface64<IWICBitmapSource>(),
        interface64<IWICBitmapFrameDecode>(),
        interface64<IWICFormatConverter>(),
        interface64<IWICBitmapScaler>(),
        interface64<IWICStream>(),
        interface64<IWICBitmapDecoder>(),
        interface64<IPropertyBag2>(),
        interface64<IWICBitmapFrameEncode>(),
        interface64<IWICBitmapEncoder>(),
        interface64<IWICImagingFactory>(),
    };
    com_interfaces64(all, static_cast<int>(sizeof all / sizeof *all));
}
}
