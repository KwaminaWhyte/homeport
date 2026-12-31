/* The objects of Media Foundation, from Microsoft's documentation: as much as readers of films use. */
#ifndef KIT_MFOBJECTS_H
#define KIT_MFOBJECTS_H

#include <objbase.h>
#include <propsys.h>

typedef ULONGLONG QWORD;
typedef enum { MF_ATTRIBUTE_UINT32 = 19, MF_ATTRIBUTE_UINT64 = 21, MF_ATTRIBUTE_DOUBLE = 5, MF_ATTRIBUTE_GUID = 72, MF_ATTRIBUTE_STRING = 31, MF_ATTRIBUTE_BLOB = 0x1011,
    MF_ATTRIBUTE_IUNKNOWN = 13 } MF_ATTRIBUTE_TYPE; /* the kinds of a PROPVARIANT */
typedef enum { MF_ATTRIBUTES_MATCH_OUR_ITEMS, MF_ATTRIBUTES_MATCH_THEIR_ITEMS, MF_ATTRIBUTES_MATCH_ALL_ITEMS, MF_ATTRIBUTES_MATCH_INTERSECTION, MF_ATTRIBUTES_MATCH_SMALLER } MF_ATTRIBUTES_MATCH_TYPE;
typedef enum { msoBegin, msoCurrent } MFBYTESTREAM_SEEK_ORIGIN;
typedef DWORD MediaEventType;
#define MFBYTESTREAM_IS_READABLE 0x1
#define MFBYTESTREAM_IS_WRITABLE 0x2
#define MFBYTESTREAM_IS_SEEKABLE 0x4
#define MF_MEDIATYPE_EQUAL_MAJOR_TYPES 0x1
#define MF_MEDIATYPE_EQUAL_FORMAT_TYPES 0x2
#define MF_MEDIATYPE_EQUAL_FORMAT_DATA 0x4
#define MF_MEDIATYPE_EQUAL_FORMAT_USER_DATA 0x8

DEFINE_GUID(IID_IMFAttributes, 0x2cd2d921, 0xc447, 0x44a7, 0xa1, 0x3c, 0x4a, 0xda, 0xbf, 0xc2, 0x47, 0xe3);
DEFINE_GUID(IID_IMFMediaBuffer, 0x045fa593, 0x8799, 0x42b8, 0xbc, 0x8d, 0x89, 0x68, 0xc6, 0x45, 0x35, 0x07);
DEFINE_GUID(IID_IMF2DBuffer, 0x7dc9d5f9, 0x9ed9, 0x44ec, 0x9b, 0xbf, 0x06, 0x00, 0xbb, 0x58, 0x9f, 0xbb);
DEFINE_GUID(IID_IMFSample, 0xc40a00f2, 0xb93a, 0x4d80, 0xae, 0x8c, 0x5a, 0x1c, 0x63, 0x4f, 0x58, 0xe4);
DEFINE_GUID(IID_IMFMediaType, 0x44ae0fa8, 0xea31, 0x4109, 0x8d, 0x2e, 0x4c, 0xae, 0x49, 0x97, 0xc5, 0x55);
DEFINE_GUID(IID_IMFByteStream, 0xad4c1b00, 0x4bf7, 0x422f, 0x91, 0x75, 0x75, 0x66, 0x93, 0xd9, 0x13, 0x0d);
DEFINE_GUID(IID_IMFAsyncResult, 0xac6b7889, 0x0740, 0x4d51, 0x86, 0x19, 0x90, 0x59, 0x94, 0xa5, 0x5c, 0xc6);
DEFINE_GUID(IID_IMFAsyncCallback, 0xa27003cf, 0x2354, 0x4f2a, 0x8d, 0x6a, 0xab, 0x7c, 0xff, 0x15, 0x43, 0x7e);
DEFINE_GUID(IID_IMFMediaEvent, 0xdf598932, 0xf10c, 0x4e39, 0xbb, 0xa2, 0xc3, 0x08, 0xf1, 0x01, 0xda, 0xa3);
DEFINE_GUID(IID_IMFMediaEventGenerator, 0x2cd0bd52, 0xbcd5, 0x4b89, 0xb6, 0x2c, 0xea, 0xdc, 0x0c, 0x03, 0x1e, 0x7d);

#ifdef __cplusplus
struct IMFAttributes : IUnknown {
    STDMETHOD(GetItem)(REFGUID key, PROPVARIANT *value) PURE;
    STDMETHOD(GetItemType)(REFGUID key, MF_ATTRIBUTE_TYPE *type) PURE;
    STDMETHOD(CompareItem)(REFGUID key, REFPROPVARIANT value, BOOL *same) PURE;
    STDMETHOD(Compare)(IMFAttributes *theirs, MF_ATTRIBUTES_MATCH_TYPE how, BOOL *same) PURE;
    STDMETHOD(GetUINT32)(REFGUID key, UINT32 *value) PURE;
    STDMETHOD(GetUINT64)(REFGUID key, UINT64 *value) PURE;
    STDMETHOD(GetDouble)(REFGUID key, double *value) PURE;
    STDMETHOD(GetGUID)(REFGUID key, GUID *value) PURE;
    STDMETHOD(GetStringLength)(REFGUID key, UINT32 *length) PURE;
    STDMETHOD(GetString)(REFGUID key, LPWSTR value, UINT32 size, UINT32 *length) PURE;
    STDMETHOD(GetAllocatedString)(REFGUID key, LPWSTR *value, UINT32 *length) PURE;
    STDMETHOD(GetBlobSize)(REFGUID key, UINT32 *size) PURE;
    STDMETHOD(GetBlob)(REFGUID key, UINT8 *value, UINT32 room, UINT32 *size) PURE;
    STDMETHOD(GetAllocatedBlob)(REFGUID key, UINT8 **value, UINT32 *size) PURE;
    STDMETHOD(GetUnknown)(REFGUID key, REFIID iid, void **out) PURE;
    STDMETHOD(SetItem)(REFGUID key, REFPROPVARIANT value) PURE;
    STDMETHOD(DeleteItem)(REFGUID key) PURE;
    STDMETHOD(DeleteAllItems)() PURE;
    STDMETHOD(SetUINT32)(REFGUID key, UINT32 value) PURE;
    STDMETHOD(SetUINT64)(REFGUID key, UINT64 value) PURE;
    STDMETHOD(SetDouble)(REFGUID key, double value) PURE;
    STDMETHOD(SetGUID)(REFGUID key, REFGUID value) PURE;
    STDMETHOD(SetString)(REFGUID key, LPCWSTR value) PURE;
    STDMETHOD(SetBlob)(REFGUID key, const UINT8 *value, UINT32 size) PURE;
    STDMETHOD(SetUnknown)(REFGUID key, IUnknown *value) PURE;
    STDMETHOD(LockStore)() PURE;
    STDMETHOD(UnlockStore)() PURE;
    STDMETHOD(GetCount)(UINT32 *count) PURE;
    STDMETHOD(GetItemByIndex)(UINT32 index, GUID *key, PROPVARIANT *value) PURE;
    STDMETHOD(CopyAllItems)(IMFAttributes *to) PURE;
};
struct IMFMediaBuffer : IUnknown {
    STDMETHOD(Lock)(BYTE **data, DWORD *room, DWORD *length) PURE;
    STDMETHOD(Unlock)() PURE;
    STDMETHOD(GetCurrentLength)(DWORD *length) PURE;
    STDMETHOD(SetCurrentLength)(DWORD length) PURE;
    STDMETHOD(GetMaxLength)(DWORD *room) PURE;
};
struct IMF2DBuffer : IUnknown {
    STDMETHOD(Lock2D)(BYTE **first_line, LONG *pitch) PURE;
    STDMETHOD(Unlock2D)() PURE;
    STDMETHOD(GetScanline0AndPitch)(BYTE **first_line, LONG *pitch) PURE;
    STDMETHOD(IsContiguousFormat)(BOOL *contiguous) PURE;
    STDMETHOD(GetContiguousLength)(DWORD *length) PURE;
    STDMETHOD(ContiguousCopyTo)(BYTE *to, DWORD room) PURE;
    STDMETHOD(ContiguousCopyFrom)(const BYTE *from, DWORD size) PURE;
};
struct IMFSample : IMFAttributes {
    STDMETHOD(GetSampleFlags)(DWORD *flags) PURE;
    STDMETHOD(SetSampleFlags)(DWORD flags) PURE;
    STDMETHOD(GetSampleTime)(LONGLONG *time) PURE;
    STDMETHOD(SetSampleTime)(LONGLONG time) PURE;
    STDMETHOD(GetSampleDuration)(LONGLONG *duration) PURE;
    STDMETHOD(SetSampleDuration)(LONGLONG duration) PURE;
    STDMETHOD(GetBufferCount)(DWORD *count) PURE;
    STDMETHOD(GetBufferByIndex)(DWORD index, IMFMediaBuffer **buffer) PURE;
    STDMETHOD(ConvertToContiguousBuffer)(IMFMediaBuffer **buffer) PURE;
    STDMETHOD(AddBuffer)(IMFMediaBuffer *buffer) PURE;
    STDMETHOD(RemoveBufferByIndex)(DWORD index) PURE;
    STDMETHOD(RemoveAllBuffers)() PURE;
    STDMETHOD(GetTotalLength)(DWORD *length) PURE;
    STDMETHOD(CopyToBuffer)(IMFMediaBuffer *buffer) PURE;
};
struct IMFMediaType : IMFAttributes {
    STDMETHOD(GetMajorType)(GUID *major) PURE;
    STDMETHOD(IsCompressedFormat)(BOOL *compressed) PURE;
    STDMETHOD(IsEqual)(IMFMediaType *other, DWORD *flags) PURE;
    STDMETHOD(GetRepresentation)(GUID kind, void **out) PURE;
    STDMETHOD(FreeRepresentation)(GUID kind, void *representation) PURE;
};
struct IMFAsyncResult : IUnknown {
    STDMETHOD(GetState)(IUnknown **state) PURE;
    STDMETHOD(GetStatus)() PURE;
    STDMETHOD(SetStatus)(HRESULT status) PURE;
    STDMETHOD(GetObject)(IUnknown **object) PURE;
    STDMETHOD_(IUnknown *, GetStateNoAddRef)() PURE;
};
struct IMFAsyncCallback : IUnknown {
    STDMETHOD(GetParameters)(DWORD *flags, DWORD *queue) PURE;
    STDMETHOD(Invoke)(IMFAsyncResult *result) PURE;
};
struct IMFByteStream : IUnknown {
    STDMETHOD(GetCapabilities)(DWORD *capabilities) PURE;
    STDMETHOD(GetLength)(QWORD *length) PURE;
    STDMETHOD(SetLength)(QWORD length) PURE;
    STDMETHOD(GetCurrentPosition)(QWORD *position) PURE;
    STDMETHOD(SetCurrentPosition)(QWORD position) PURE;
    STDMETHOD(IsEndOfStream)(BOOL *end) PURE;
    STDMETHOD(Read)(BYTE *to, ULONG size, ULONG *got) PURE;
    STDMETHOD(BeginRead)(BYTE *to, ULONG size, IMFAsyncCallback *callback, IUnknown *state) PURE;
    STDMETHOD(EndRead)(IMFAsyncResult *result, ULONG *got) PURE;
    STDMETHOD(Write)(const BYTE *from, ULONG size, ULONG *put) PURE;
    STDMETHOD(BeginWrite)(const BYTE *from, ULONG size, IMFAsyncCallback *callback, IUnknown *state) PURE;
    STDMETHOD(EndWrite)(IMFAsyncResult *result, ULONG *put) PURE;
    STDMETHOD(Seek)(MFBYTESTREAM_SEEK_ORIGIN origin, LONGLONG offset, DWORD flags, QWORD *position) PURE;
    STDMETHOD(Flush)() PURE;
    STDMETHOD(Close)() PURE;
};
struct IMFMediaEvent : IMFAttributes {
    STDMETHOD(GetType)(MediaEventType *type) PURE;
    STDMETHOD(GetExtendedType)(GUID *type) PURE;
    STDMETHOD(GetStatus)(HRESULT *status) PURE;
    STDMETHOD(GetValue)(PROPVARIANT *value) PURE;
};
struct IMFMediaEventGenerator : IUnknown {
    STDMETHOD(GetEvent)(DWORD flags, IMFMediaEvent **event) PURE;
    STDMETHOD(BeginGetEvent)(IMFAsyncCallback *callback, IUnknown *state) PURE;
    STDMETHOD(EndGetEvent)(IMFAsyncResult *result, IMFMediaEvent **event) PURE;
    STDMETHOD(QueueEvent)(MediaEventType type, REFGUID extended, HRESULT status, const PROPVARIANT *value) PURE;
};
#else
typedef struct IMFAttributes IMFAttributes;
typedef struct IMFMediaBuffer IMFMediaBuffer;
typedef struct IMFSample IMFSample;
typedef struct IMFMediaType IMFMediaType;
typedef struct IMFByteStream IMFByteStream;
typedef struct IMFAsyncResult IMFAsyncResult;
typedef struct IMFAsyncCallback IMFAsyncCallback;
#endif
#endif
