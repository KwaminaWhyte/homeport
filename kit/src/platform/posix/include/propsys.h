/* Properties of an object, from Microsoft's documentation: as much as the devices for sound and the attributes of films have. */
#ifndef KIT_PROPSYS_H
#define KIT_PROPSYS_H

#include <objbase.h>

#ifndef PROPERTYKEY_DEFINED
#define PROPERTYKEY_DEFINED
typedef struct _tagpropertykey {
    GUID fmtid;
    DWORD pid;
} PROPERTYKEY;
#endif
typedef struct tagPROPVARIANT { /* the kinds that are used here */
    WORD vt, wReserved1, wReserved2, wReserved3;
    union {
        ULONG ulVal;
        LARGE_INTEGER hVal;
        ULARGE_INTEGER uhVal;
        double dblVal;
        GUID *puuid;
        IUnknown *punkVal;
        LPWSTR pwszVal;
        struct { ULONG cbSize; BYTE *pBlobData; } blob;
    };
} PROPVARIANT;

DEFINE_GUID(IID_IPropertyStore, 0x886d8eeb, 0x8cf2, 0x4446, 0x8d, 0x02, 0xcd, 0xba, 0x1d, 0xbd, 0xcf, 0x99);

#ifdef __cplusplus
typedef const PROPERTYKEY &REFPROPERTYKEY;
typedef const PROPVARIANT &REFPROPVARIANT;

struct IPropertyStore : IUnknown {
    STDMETHOD(GetCount)(DWORD *count) PURE;
    STDMETHOD(GetAt)(DWORD index, PROPERTYKEY *key) PURE;
    STDMETHOD(GetValue)(REFPROPERTYKEY key, PROPVARIANT *value) PURE;
    STDMETHOD(SetValue)(REFPROPERTYKEY key, REFPROPVARIANT value) PURE;
    STDMETHOD(Commit)() PURE;
};
#endif
#endif
