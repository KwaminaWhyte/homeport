/* The devices for sound of Windows Vista and later, from Microsoft's documentation. */
#ifndef KIT_MMDEVICEAPI_H
#define KIT_MMDEVICEAPI_H

#include <propsys.h>

#define DEVICE_STATE_ACTIVE 0x00000001
#define DEVICE_STATEMASK_ALL 0x0000000f
typedef enum { eRender, eCapture, eAll } EDataFlow;
typedef enum { eConsole, eMultimedia, eCommunications } ERole;

DEFINE_GUID(CLSID_MMDeviceEnumerator, 0xbcde0395, 0xe52f, 0x467c, 0x8e, 0x3d, 0xc4, 0x57, 0x92, 0x91, 0x69, 0x2e);
DEFINE_GUID(IID_IMMDevice, 0xd666063f, 0x1587, 0x4e43, 0x81, 0xf1, 0xb9, 0x48, 0xe8, 0x07, 0x36, 0x3f);
DEFINE_GUID(IID_IMMDeviceCollection, 0x0bd7a1be, 0x7a1a, 0x44db, 0x83, 0x97, 0xcc, 0x53, 0x92, 0x38, 0x7b, 0x5e);
DEFINE_GUID(IID_IMMEndpoint, 0x1be09788, 0x6894, 0x4089, 0x85, 0x86, 0x9a, 0x2a, 0x6c, 0x26, 0x5a, 0xc5);
DEFINE_GUID(IID_IMMDeviceEnumerator, 0xa95664d2, 0x9614, 0x4f35, 0xa7, 0x46, 0xde, 0x8d, 0xb6, 0x36, 0x17, 0xe6);

#ifdef __cplusplus
struct IMMDevice : IUnknown {
    STDMETHOD(Activate)(REFIID iid, DWORD context, PROPVARIANT *parameters, void **out) PURE;
    STDMETHOD(OpenPropertyStore)(DWORD access, IPropertyStore **out) PURE;
    STDMETHOD(GetId)(LPWSTR *id) PURE;
    STDMETHOD(GetState)(DWORD *state) PURE;
};
struct IMMDeviceCollection : IUnknown {
    STDMETHOD(GetCount)(UINT *count) PURE;
    STDMETHOD(Item)(UINT index, IMMDevice **out) PURE;
};
struct IMMEndpoint : IUnknown {
    STDMETHOD(GetDataFlow)(EDataFlow *flow) PURE;
};
struct IMMDeviceEnumerator : IUnknown {
    STDMETHOD(EnumAudioEndpoints)(EDataFlow flow, DWORD states, IMMDeviceCollection **out) PURE;
    STDMETHOD(GetDefaultAudioEndpoint)(EDataFlow flow, ERole role, IMMDevice **out) PURE;
    STDMETHOD(GetDevice)(LPCWSTR id, IMMDevice **out) PURE;
    STDMETHOD(RegisterEndpointNotificationCallback)(void *client) PURE; /* an IMMNotificationClient */
    STDMETHOD(UnregisterEndpointNotificationCallback)(void *client) PURE;
};
#endif
#endif
