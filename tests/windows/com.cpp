// A 32-bit Windows program that checks COM variants, safe arrays and CoCreateInstance. Its exit code is the number of failures.
#include "report.h"

typedef unsigned char u8;
typedef unsigned short u16;
typedef long HRESULT;
typedef u16 VARTYPE;
typedef u16 *BSTR;

struct Guid { u32 a; u16 b, c; u8 d[8]; };
static_assert(sizeof(Guid) == 16, "a GUID is 16 bytes");
static bool same_guid(const Guid &a, const Guid &b)
{
    const u8 *x = (const u8 *)&a, *y = (const u8 *)&b;
    for (int i = 0; i < 16; ++i) if (x[i] != y[i]) return false;
    return true;
}

static const Guid IID_IUnknown = {0, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}};
static const Guid IID_IDirectSound8 = {0xc50a7e93, 0xf395, 0x4834, {0x9e, 0xf6, 0x7f, 0xa9, 0x9d, 0xe5, 0x09, 0x66}};
static const Guid CLSID_DirectSound8 = {0x3901cc3f, 0x84b5, 0x4fa4, {0xba, 0x35, 0xaa, 0x81, 0x72, 0xb8, 0xa0, 0x9b}};
static const Guid CLSID_DirectSound = {0x47d4d946, 0x62e8, 0x11cf, {0x93, 0xbc, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
static const Guid CLSID_DirectSoundCapture = {0xb0210780, 0x89cd, 0x11d0, {0xaf, 0x08, 0x00, 0xa0, 0xc9, 0x25, 0xcd, 0x16}};
static const Guid CLSID_Unknown = {0x12345678, 0x9abc, 0xdef0, {1, 2, 3, 4, 5, 6, 7, 8}};
static const Guid CLSID_DirectInput8 = {0x25e609e4, 0xb259, 0x11cf, {0xbf, 0xc7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
static const Guid CLSID_DirectInputDevice = {0x25e609e1, 0xb259, 0x11cf, {0xbf, 0xc7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
static const Guid IID_IDirectSound = {0x279afa83, 0x4981, 0x11ce, {0xa5, 0x21, 0x00, 0x20, 0xaf, 0x0b, 0xe5, 0x60}};
static const Guid IID_IDirectInput8A = {0xbf798030, 0x483a, 0x4da2, {0xaa, 0x99, 0x5d, 0x64, 0xed, 0x36, 0x97, 0x00}};

static const HRESULT S_OK_ = 0, S_FALSE_ = 1;
static const HRESULT E_POINTER_ = (HRESULT)0x80004003u, E_NOINTERFACE_ = (HRESULT)0x80004002u;
static const HRESULT E_NOTIMPL_ = (HRESULT)0x80004001u, E_FAIL_ = (HRESULT)0x80004005u;
static const HRESULT E_INVALIDARG_ = (HRESULT)0x80070057u, E_UNEXPECTED_ = (HRESULT)0x8000FFFFu;
static const HRESULT CLASS_E_NOAGGREGATION_ = (HRESULT)0x80040110u;
static const HRESULT REGDB_E_CLASSNOTREG_ = (HRESULT)0x80040154u, CO_E_NOTINITIALIZED_ = (HRESULT)0x800401F0u;
static const HRESULT DISP_E_MEMBERNOTFOUND_ = (HRESULT)0x80020003u;
static const HRESULT DISP_E_TYPEMISMATCH_ = (HRESULT)0x80020005u, DISP_E_BADVARTYPE_ = (HRESULT)0x80020008u;
static const HRESULT DISP_E_OVERFLOW_ = (HRESULT)0x8002000Au, DISP_E_BADINDEX_ = (HRESULT)0x8002000Bu;
static const HRESULT DISP_E_ARRAYISLOCKED_ = (HRESULT)0x8002000Du;

enum {
    VT_EMPTY = 0, VT_NULL = 1, VT_I2 = 2, VT_I4 = 3, VT_R4 = 4, VT_R8 = 5, VT_CY = 6, VT_DATE = 7,
    VT_BSTR = 8, VT_DISPATCH = 9, VT_ERROR = 10, VT_BOOL = 11, VT_VARIANT = 12, VT_UNKNOWN = 13,
    VT_DECIMAL = 14, VT_I1 = 16, VT_UI1 = 17, VT_UI2 = 18, VT_UI4 = 19, VT_I8 = 20, VT_UI8 = 21,
    VT_INT = 22, VT_UINT = 23, VT_RECORD = 36,
    VT_VECTOR = 0x1000, VT_ARRAY = 0x2000, VT_BYREF = 0x4000,
};
enum {
    FADF_FIXEDSIZE = 0x0010, FADF_RECORD = 0x0020, FADF_HAVEVARTYPE = 0x0080, FADF_BSTR = 0x0100,
    FADF_DISPATCH = 0x0400, FADF_VARIANT = 0x0800,
};
enum { VARIANT_NOVALUEPROP = 0x01, VARIANT_ALPHABOOL = 0x02 };
enum { CLSCTX_INPROC_SERVER = 1, CLSCTX_LOCAL_SERVER = 4 };

struct Bound { unsigned long cElements; long lLbound; };
static_assert(sizeof(Bound) == 8, "SAFEARRAYBOUND is 8 bytes");

struct Array {
    u16 cDims, fFeatures;
    unsigned long cbElements, cLocks;
    void *pvData;
    Bound rgsabound[1];
};
static_assert(sizeof(Array) == 24, "SAFEARRAY header is 24 bytes");
static_assert(__builtin_offsetof(Array, pvData) == 12 && __builtin_offsetof(Array, rgsabound) == 16, "SAFEARRAY layout");

struct Variant {
    VARTYPE vt;
    u16 r1, r2, r3;
    union {
        long long llVal;
        long lVal;
        short iVal;
        u8 bVal;
        float fltVal;
        double dblVal;
        short boolVal;
        long scode;
        long long cyVal;
        double date;
        BSTR bstrVal;
        void *punkVal;
        void *pdispVal;
        void *parray;
        void *byref;
        u16 uiVal;
        unsigned long ulVal;
        short *piVal;
        long *plVal;
        BSTR *pbstrVal;
        Variant *pvarVal;
    };
};
static_assert(sizeof(Variant) == 16, "a 32-bit VARIANT is 16 bytes");

API Array *__stdcall SafeArrayCreate(VARTYPE vt, u32 dims, Bound *bounds);
API Array *__stdcall SafeArrayCreateEx(VARTYPE vt, u32 dims, Bound *bounds, void *extra);
API Array *__stdcall SafeArrayCreateVector(VARTYPE vt, long lbound, unsigned long elements);
API Array *__stdcall SafeArrayCreateVectorEx(VARTYPE vt, long lbound, unsigned long elements, void *extra);
API HRESULT __stdcall SafeArrayDestroy(Array *array);
API HRESULT __stdcall SafeArrayDestroyData(Array *array);
API HRESULT __stdcall SafeArrayDestroyDescriptor(Array *array);
API u32 __stdcall SafeArrayGetDim(Array *array);
API u32 __stdcall SafeArrayGetElemsize(Array *array);
API HRESULT __stdcall SafeArrayGetLBound(Array *array, u32 dim, long *out);
API HRESULT __stdcall SafeArrayGetUBound(Array *array, u32 dim, long *out);
API HRESULT __stdcall SafeArrayGetVartype(Array *array, VARTYPE *out);
API HRESULT __stdcall SafeArrayLock(Array *array);
API HRESULT __stdcall SafeArrayUnlock(Array *array);
API HRESULT __stdcall SafeArrayAccessData(Array *array, void **out);
API HRESULT __stdcall SafeArrayUnaccessData(Array *array);
API HRESULT __stdcall SafeArrayGetElement(Array *array, long *indices, void *out);
API HRESULT __stdcall SafeArrayPutElement(Array *array, long *indices, void *value);
API HRESULT __stdcall SafeArrayPtrOfIndex(Array *array, long *indices, void **out);
API HRESULT __stdcall SafeArrayCopy(Array *array, Array **out);
API HRESULT __stdcall SafeArrayCopyData(Array *source, Array *target);
API HRESULT __stdcall SafeArrayRedim(Array *array, Bound *bound);
API HRESULT __stdcall SafeArrayAllocDescriptor(u32 dims, Array **out);
API HRESULT __stdcall SafeArrayAllocDescriptorEx(VARTYPE vt, u32 dims, Array **out);
API HRESULT __stdcall SafeArrayAllocData(Array *array);
API HRESULT __stdcall SafeArrayGetIID(Array *array, Guid *out);
API HRESULT __stdcall SafeArraySetIID(Array *array, const Guid *iid);
API HRESULT __stdcall SafeArrayGetRecordInfo(Array *array, void **out);
API HRESULT __stdcall SafeArraySetRecordInfo(Array *array, void *info);
API HRESULT __stdcall BstrFromVector(Array *array, BSTR *out);
API HRESULT __stdcall VectorFromBstr(BSTR text, Array **out);

API BSTR __stdcall SysAllocString(const u16 *text);
API BSTR __stdcall SysAllocStringLen(const u16 *text, u32 length);
API void __stdcall SysFreeString(BSTR text);
API u32 __stdcall SysStringLen(BSTR text);

API void __stdcall VariantInit(Variant *value);
API HRESULT __stdcall VariantClear(Variant *value);
API HRESULT __stdcall VariantCopy(Variant *dest, const Variant *source);
API HRESULT __stdcall VariantCopyInd(Variant *dest, const Variant *source);
API HRESULT __stdcall VariantChangeType(Variant *dest, const Variant *source, u16 flags, VARTYPE vt);
API HRESULT __stdcall VariantChangeTypeEx(Variant *dest, const Variant *source, u32 lcid, u16 flags, VARTYPE vt);

API HRESULT __stdcall CoInitialize(void *reserved);
API HRESULT __stdcall CoInitializeEx(void *reserved, u32 model);
API void __stdcall CoUninitialize(void);
API HRESULT __stdcall CoCreateInstance(const Guid *clsid, void *outer, u32 context, const Guid *iid, void **out);

static bool is_empty(const Variant &v)
{
    const u8 *bytes = (const u8 *)&v;
    for (int i = 0; i < 16; ++i) if (bytes[i]) return false;
    return true;
}
static u32 strlen_ascii(const char *text)
{
    u32 n = 0;
    while (text[n]) ++n;
    return n;
}
static bool bstr_is(BSTR text, const char *ascii)
{
    if (!text) return false;
    u32 length = strlen_ascii(ascii);
    if (SysStringLen(text) != length || text[length] != 0) return false;
    for (u32 i = 0; i < length; ++i) if (text[i] != (u16)(unsigned char)ascii[i]) return false;
    return true;
}
static Variant make_int(long value)
{
    Variant v;
    VariantInit(&v);
    v.vt = VT_I4;
    v.lVal = value;
    return v;
}
static Variant make_bstr(const char *ascii)
{
    u16 text[64];
    u32 n = strlen_ascii(ascii);
    for (u32 i = 0; i < n; ++i) text[i] = (u16)(unsigned char)ascii[i];
    text[n] = 0;
    Variant v;
    VariantInit(&v);
    v.vt = VT_BSTR;
    v.bstrVal = SysAllocString(text);
    return v;
}
static void variants()
{
    Variant v;
    memset(&v, 0xaa, sizeof v);
    VariantInit(&v);
    say("VariantInit clears the variant", is_empty(v));

    say("VariantClear empty", VariantClear(&v) == S_OK_ && is_empty(v));
    say("VariantClear null", VariantClear(nullptr) == E_INVALIDARG_);
    v.vt = 15;
    say("VariantClear bad type", VariantClear(&v) == DISP_E_BADVARTYPE_);

    u16 text[] = {'h', 'i', 0};
    BSTR word = SysAllocString(text);
    say("SysAllocString", word && SysStringLen(word) == 2 && word[0] == 'h' && word[1] == 'i');
    Variant b = {};
    b.vt = VT_BSTR;
    b.bstrVal = word;
    say("VariantClear BSTR", VariantClear(&b) == S_OK_ && b.vt == VT_EMPTY && b.bstrVal == nullptr);

    Variant n = make_int(12345), s = {};
    say("I4 to BSTR", VariantChangeType(&s, &n, 0, VT_BSTR) == S_OK_ && s.vt == VT_BSTR && bstr_is(s.bstrVal, "12345"));
    Variant back = {};
    say("BSTR to I4", VariantChangeType(&back, &s, 0, VT_I4) == S_OK_ && back.vt == VT_I4 && back.lVal == 12345);
    Variant real = {};
    say("BSTR to R8", VariantChangeType(&real, &s, 0, VT_R8) == S_OK_ && real.vt == VT_R8 && real.dblVal == 12345.0);
    VariantClear(&s);
    VariantClear(&back);
    VariantClear(&real);

    Variant empty = {};
    Variant out = make_int(7);
    say("EMPTY to I4", VariantChangeType(&out, &empty, 0, VT_I4) == S_OK_ && out.vt == VT_I4 && out.lVal == 0);
    out = make_int(7);
    say("EMPTY to BSTR", VariantChangeType(&out, &empty, 0, VT_BSTR) == S_OK_ && out.vt == VT_BSTR && out.bstrVal && SysStringLen(out.bstrVal) == 0);
    VariantClear(&out);
    Variant nothing = {};
    nothing.vt = VT_NULL;
    out = make_int(7);
    say("NULL to I4 fails and keeps dest", VariantChangeType(&out, &nothing, 0, VT_I4) == DISP_E_TYPEMISMATCH_ && out.vt == VT_I4 && out.lVal == 7);
    Variant from_num = make_int(5);
    say("I4 to EMPTY", VariantChangeType(&out, &from_num, 0, VT_EMPTY) == S_OK_ && out.vt == VT_EMPTY);
    say("I4 to NULL", VariantChangeType(&out, &from_num, 0, VT_NULL) == S_OK_ && out.vt == VT_NULL);

    Variant r = {};
    r.vt = VT_R8;
    r.dblVal = 2.5;
    say("R8 2.5 to I4 rounds to even", VariantChangeType(&out, &r, 0, VT_I4) == S_OK_ && out.lVal == 2);
    r.dblVal = 3.5;
    say("R8 3.5 to I4 rounds to even", VariantChangeType(&out, &r, 0, VT_I4) == S_OK_ && out.lVal == 4);
    r.dblVal = 42.0;
    say("R8 to I8", VariantChangeType(&out, &r, 0, VT_I8) == S_OK_ && out.vt == VT_I8 && out.llVal == 42);
    Variant small = make_int(300);
    say("I4 300 to UI1 overflows", VariantChangeType(&out, &small, 0, VT_UI1) == DISP_E_OVERFLOW_);
    Variant negative = make_int(-1);
    say("I4 -1 to UI4 overflows", VariantChangeType(&out, &negative, 0, VT_UI4) == DISP_E_OVERFLOW_);
    say("I4 -1 to UI4 keeps dest", out.vt == VT_I8 && out.llVal == 42);
    say("I4 300 to UI2", VariantChangeType(&out, &small, 0, VT_UI2) == S_OK_ && out.vt == VT_UI2 && out.uiVal == 300);
    Variant truth = make_int(5);
    say("I4 to BOOL", VariantChangeType(&out, &truth, 0, VT_BOOL) == S_OK_ && out.vt == VT_BOOL && out.boolVal == -1);
    say("BOOL to I4", VariantChangeType(&out, &out, 0, VT_I4) == S_OK_ && out.vt == VT_I4 && out.lVal == -1);
    truth.vt = VT_BOOL;
    truth.boolVal = -1;
    say("BOOL to BSTR numeric", VariantChangeType(&out, &truth, 0, VT_BSTR) == S_OK_ && bstr_is(out.bstrVal, "-1"));
    VariantClear(&out);
    say("BOOL to BSTR alphabool", VariantChangeType(&out, &truth, VARIANT_ALPHABOOL, VT_BSTR) == S_OK_ && bstr_is(out.bstrVal, "True"));
    Variant back_bool = {};
    say("BSTR True to BOOL", VariantChangeType(&back_bool, &out, 0, VT_BOOL) == S_OK_ && back_bool.vt == VT_BOOL && back_bool.boolVal == -1);
    VariantClear(&out);
    Variant bad_text = make_bstr("abc");
    say("bad BSTR to I4 is type mismatch", VariantChangeType(&out, &bad_text, 0, VT_I4) == DISP_E_TYPEMISMATCH_);
    say("bad BSTR to BOOL is type mismatch", VariantChangeType(&out, &bad_text, 0, VT_BOOL) == DISP_E_TYPEMISMATCH_);
    VariantClear(&bad_text);
    Variant big_text = make_bstr("99999999999999999999");
    say("big BSTR to I4 overflows", VariantChangeType(&out, &big_text, 0, VT_I4) == DISP_E_OVERFLOW_);
    VariantClear(&big_text);

    Variant copy_src = make_int(77), copy_dst = make_int(1);
    say("VariantCopy", VariantCopy(&copy_dst, &copy_src) == S_OK_ && copy_dst.vt == VT_I4 && copy_dst.lVal == 77);
    Variant string_src = make_bstr("hello"), string_dst = {};
    say("VariantCopy BSTR", VariantCopy(&string_dst, &string_src) == S_OK_ && string_dst.vt == VT_BSTR &&
        string_dst.bstrVal && string_dst.bstrVal != string_src.bstrVal && bstr_is(string_dst.bstrVal, "hello"));
    VariantClear(&string_src);
    VariantClear(&string_dst);

    long number = 42;
    Variant ref = {};
    ref.vt = VT_I4 | VT_BYREF;
    ref.byref = &number;
    Variant deref = {};
    say("VariantCopyInd byref I4", VariantCopyInd(&deref, &ref) == S_OK_ && deref.vt == VT_I4 && deref.lVal == 42);
    say("VariantChangeType byref", VariantChangeType(&out, &ref, 0, VT_BSTR) == S_OK_ && bstr_is(out.bstrVal, "42"));
    VariantClear(&out);
    VariantClear(&deref);

    Variant inplace = make_int(7);
    say("VariantChangeType in place", VariantChangeType(&inplace, &inplace, 0, VT_BSTR) == S_OK_ &&
        inplace.vt == VT_BSTR && bstr_is(inplace.bstrVal, "7"));
    VariantClear(&inplace);
    say("VariantChangeTypeEx", VariantChangeTypeEx(&out, &truth, 0, VARIANT_ALPHABOOL, VT_BSTR) == S_OK_ && bstr_is(out.bstrVal, "True"));
    VariantClear(&out);
    Variant cls = make_int(1);
    say("VT_CLSID destination is bad type", VariantChangeType(&out, &cls, 0, 72) == DISP_E_BADVARTYPE_);

    Variant cy_src = make_int(5), cy_out = {};
    say("I4 to CY", VariantChangeType(&cy_out, &cy_src, 0, VT_CY) == S_OK_ && cy_out.vt == VT_CY && cy_out.cyVal == 50000);
    Variant cy_real = {}, cy_back = {};
    say("CY to R8", VariantChangeType(&cy_real, &cy_out, 0, VT_R8) == S_OK_ && cy_real.dblVal == 5.0);
    say("CY to I4", VariantChangeType(&cy_back, &cy_out, 0, VT_I4) == S_OK_ && cy_back.lVal == 5);
    Variant date_src = {}, date_out = {}, date_int = {};
    date_src.vt = VT_R8;
    date_src.dblVal = 2.5;
    say("R8 to DATE", VariantChangeType(&date_out, &date_src, 0, VT_DATE) == S_OK_ &&
        date_out.vt == VT_DATE && date_out.date == 2.5);
    say("DATE to I4", VariantChangeType(&date_int, &date_out, 0, VT_I4) == S_OK_ && date_int.lVal == 2);
}

static u32 fake_addrefs, fake_releases;
static long __stdcall fake_query(void *, const Guid *, void **) { return E_NOINTERFACE_; }
static unsigned long __stdcall fake_addref(void *) { ++fake_addrefs; return 1; }
static unsigned long __stdcall fake_release(void *) { ++fake_releases; return 0; }
struct FakeUnknown { void **vtable; };

static void safe_array_one_dim()
{
    Bound bound = {5, -2};
    Array *sa = SafeArrayCreate(VT_I4, 1, &bound);
    say("SafeArrayCreate", sa && sa->cDims == 1 && sa->cbElements == 4 && (sa->fFeatures & FADF_HAVEVARTYPE) &&
        SafeArrayGetDim(sa) == 1 && SafeArrayGetElemsize(sa) == 4);
    if (!sa) return;
    long lb = 0, ub = 0;
    VARTYPE vt = 0;
    say("SafeArray bounds", SafeArrayGetLBound(sa, 1, &lb) == S_OK_ && lb == -2 &&
        SafeArrayGetUBound(sa, 1, &ub) == S_OK_ && ub == 2);
    say("SafeArrayGetVartype", SafeArrayGetVartype(sa, &vt) == S_OK_ && vt == VT_I4);
    bool put = true, got = true;
    for (long i = -2; i <= 2; ++i) {
        long value = i * 10 + 7;
        if (SafeArrayPutElement(sa, &i, &value) != S_OK_) put = false;
    }
    for (long i = -2; i <= 2; ++i) {
        long value = 0;
        if (SafeArrayGetElement(sa, &i, &value) != S_OK_ || value != i * 10 + 7) got = false;
    }
    say("SafeArrayPutElement and GetElement", put && got);
    void *data = nullptr;
    say("SafeArrayAccessData", SafeArrayAccessData(sa, &data) == S_OK_ && data && sa->cLocks == 1);
    long *values = (long *)data;
    say("data pointer matches elements", values[0] == -13 && values[4] == 27);
    long index = 0;
    void *element = nullptr;
    say("SafeArrayPtrOfIndex", SafeArrayPtrOfIndex(sa, &index, &element) == S_OK_ && element == (void *)(values + 2));
    values[4] = 99;
    say("SafeArrayUnaccessData", SafeArrayUnaccessData(sa) == S_OK_ && sa->cLocks == 0);
    index = 2;
    long last = 0;
    say("direct write is kept", SafeArrayGetElement(sa, &index, &last) == S_OK_ && last == 99);
    say("SafeArrayLock", SafeArrayLock(sa) == S_OK_ && sa->cLocks == 1 && SafeArrayLock(sa) == S_OK_ && sa->cLocks == 2);
    say("SafeArrayUnlock", SafeArrayUnlock(sa) == S_OK_ && SafeArrayUnlock(sa) == S_OK_ && SafeArrayUnlock(sa) == E_UNEXPECTED_);
    say("SafeArrayLock then destroy fails", SafeArrayLock(sa) == S_OK_ && SafeArrayDestroy(sa) == DISP_E_ARRAYISLOCKED_ &&
        SafeArrayDestroyData(sa) == DISP_E_ARRAYISLOCKED_ && SafeArrayDestroyDescriptor(sa) == DISP_E_ARRAYISLOCKED_);
    say("SafeArrayUnlock then destroy", SafeArrayUnlock(sa) == S_OK_ && SafeArrayDestroy(sa) == S_OK_);
}

static void safe_array_errors()
{
    Bound bound = {3, 0};
    Array *sa = SafeArrayCreate(VT_I4, 1, &bound);
    long value = 0, bad = 3;
    long lb = 0;
    say("null array bounds are invalid", SafeArrayGetLBound(nullptr, 1, &lb) == E_INVALIDARG_ &&
        SafeArrayGetUBound(nullptr, 1, &lb) == E_INVALIDARG_ && SafeArrayGetLBound(sa, 1, nullptr) == E_INVALIDARG_);
    say("bad dimension is bad index", SafeArrayGetLBound(sa, 0, &lb) == DISP_E_BADINDEX_ &&
        SafeArrayGetLBound(sa, 2, &lb) == DISP_E_BADINDEX_ && SafeArrayGetUBound(sa, 0, &lb) == DISP_E_BADINDEX_);
    say("bad element index", SafeArrayPutElement(sa, &bad, &value) == DISP_E_BADINDEX_ &&
        SafeArrayGetElement(sa, &bad, &value) == DISP_E_BADINDEX_);
    void *ptr = nullptr;
    say("PtrOfIndex bad index", SafeArrayPtrOfIndex(sa, &bad, &ptr) == DISP_E_BADINDEX_);
    long good = 0;
    say("null value pointers", SafeArrayGetElement(sa, &good, nullptr) == E_INVALIDARG_ &&
        SafeArrayAccessData(sa, nullptr) == E_INVALIDARG_);
    say("null array calls", SafeArrayDestroy(nullptr) == E_INVALIDARG_ && SafeArrayDestroyData(nullptr) == E_INVALIDARG_ &&
        SafeArrayDestroyDescriptor(nullptr) == E_INVALIDARG_ && SafeArrayLock(nullptr) == E_INVALIDARG_ &&
        SafeArrayUnlock(nullptr) == E_INVALIDARG_ && SafeArrayGetDim(nullptr) == 0 && SafeArrayGetElemsize(nullptr) == 0);
    say("create bad arguments", SafeArrayCreate(VT_I4, 1, nullptr) == nullptr && SafeArrayCreate(VT_I4, 0, &bound) == nullptr &&
        SafeArrayCreate(VT_EMPTY, 1, &bound) == nullptr && SafeArrayCreate(VT_I4 | 0x2000, 1, &bound) == nullptr);
    Array *fake = nullptr;
    say("AllocDescriptor checks", SafeArrayAllocDescriptor(0, &fake) == E_INVALIDARG_ &&
        SafeArrayAllocDescriptor(65536, &fake) == E_INVALIDARG_ && SafeArrayAllocDescriptor(1, nullptr) == E_POINTER_);
    SafeArrayDestroy(sa);
}

static void safe_array_multi()
{
    Bound bounds[2] = {{3, 10}, {4, 20}};
    Array *sa = SafeArrayCreate(VT_I4, 2, bounds);
    say("2D SafeArrayCreate", sa && SafeArrayGetDim(sa) == 2 && SafeArrayGetElemsize(sa) == 4);
    if (!sa) return;
    long lb = 0, ub = 0;
    say("2D bounds", SafeArrayGetLBound(sa, 1, &lb) == S_OK_ && lb == 10 &&
        SafeArrayGetUBound(sa, 1, &ub) == S_OK_ && ub == 12 &&
        SafeArrayGetLBound(sa, 2, &lb) == S_OK_ && lb == 20 &&
        SafeArrayGetUBound(sa, 2, &ub) == S_OK_ && ub == 23);
    bool put = true, got = true;
    for (long j = 20; j <= 23; ++j) {
        for (long i = 10; i <= 12; ++i) {
            long indices[2] = {i, j};
            long value = j * 100 + i;
            if (SafeArrayPutElement(sa, indices, &value) != S_OK_) put = false;
        }
    }
    for (long j = 20; j <= 23; ++j) {
        for (long i = 10; i <= 12; ++i) {
            long indices[2] = {i, j};
            long value = 0;
            if (SafeArrayGetElement(sa, indices, &value) != S_OK_ || value != j * 100 + i) got = false;
        }
    }
    say("2D put and get", put && got);
    void *data = nullptr, *ptr = nullptr;
    long at0[2] = {10, 20}, at1[2] = {11, 20}, at2[2] = {10, 21};
    SafeArrayAccessData(sa, &data);
    bool offsets = SafeArrayPtrOfIndex(sa, at0, &ptr) == S_OK_ && ptr == data;
    SafeArrayPtrOfIndex(sa, at1, &ptr);
    offsets = offsets && (long)((char *)ptr - (char *)data) == 4;
    SafeArrayPtrOfIndex(sa, at2, &ptr);
    offsets = offsets && (long)((char *)ptr - (char *)data) == 12;
    say("2D index offsets", offsets);
    SafeArrayUnaccessData(sa);

    Array *copy = nullptr;
    say("SafeArrayCopy", SafeArrayCopy(sa, &copy) == S_OK_ && copy && copy != sa && copy->cDims == 2 &&
        copy->cbElements == 4 && SafeArrayGetDim(copy) == 2);
    if (copy) {
        long lb2 = 0, ub2 = 0;
        say("copy bounds", SafeArrayGetLBound(copy, 1, &lb2) == S_OK_ && lb2 == 10 &&
            SafeArrayGetUBound(copy, 1, &ub2) == S_OK_ && ub2 == 12 &&
            SafeArrayGetLBound(copy, 2, &lb2) == S_OK_ && lb2 == 20 && SafeArrayGetUBound(copy, 2, &ub2) == S_OK_ && ub2 == 23);
        long indices[2] = {10, 20}, value = 0;
        SafeArrayGetElement(copy, indices, &value);
        say("copy has data", value == 2010);
        value = -5;
        SafeArrayPutElement(copy, indices, &value);
        long original = 0;
        SafeArrayGetElement(sa, indices, &original);
        say("copy is separate", original == 2010);
        SafeArrayDestroy(copy);
    }
    Array *target = SafeArrayCreate(VT_I4, 2, bounds);
    if (target) {
        long indices[2] = {11, 21}, value = 0;
        SafeArrayPutElement(target, indices, &value);
        say("SafeArrayCopyData", SafeArrayCopyData(sa, target) == S_OK_);
        SafeArrayGetElement(target, indices, &value);
        say("SafeArrayCopyData copied values", value == 2111);
        Bound other_bounds[2] = {{2, 10}, {4, 20}};
        Array *other = SafeArrayCreate(VT_I4, 2, other_bounds);
        say("SafeArrayCopyData rejects different shape", SafeArrayCopyData(sa, other) == E_INVALIDARG_);
        SafeArrayDestroy(other);
        SafeArrayDestroy(target);
    }
    say("SafeArrayCopy rejects null output", SafeArrayCopy(sa, nullptr) == E_INVALIDARG_);
    Array *null_copy = (Array *)1;
    say("SafeArrayCopy null source", SafeArrayCopy(nullptr, &null_copy) == S_OK_ && null_copy == nullptr);
    SafeArrayDestroy(sa);
}

static void safe_array_redim_and_vectors()
{
    Bound bound = {3, 1};
    Array *sa = SafeArrayCreate(VT_I4, 1, &bound);
    if (sa) {
        for (long i = 0; i < 3; ++i) {
            long index = i + 1, value = (i + 1) * 11;
            SafeArrayPutElement(sa, &index, &value);
        }
        Bound bigger = {5, 1};
        long ub = 0;
        say("SafeArrayRedim grows", SafeArrayRedim(sa, &bigger) == S_OK_ && SafeArrayGetUBound(sa, 1, &ub) == S_OK_ && ub == 5);
        bool values = true;
        for (long i = 1; i <= 5; ++i) {
            long value = -1;
            SafeArrayGetElement(sa, &i, &value);
            if (value != (i <= 3 ? i * 11 : 0)) values = false;
        }
        say("SafeArrayRedim keeps old elements and zeroes new", values);
        Bound smaller = {2, 1};
        say("SafeArrayRedim shrinks", SafeArrayRedim(sa, &smaller) == S_OK_);
        SafeArrayDestroy(sa);
    }
    Bound sides[2] = {{3, 1}, {2, 0}};
    sa = SafeArrayCreate(VT_I4, 2, sides);
    if (sa) {
        for (long y = 0; y < 2; ++y) for (long x = 1; x < 4; ++x) {
            long at[2] = {x, y}, value = 10 * y + x;
            SafeArrayPutElement(sa, at, &value);
        }
        // The right-most side changes: the last bound in the descriptor and the first index, by Microsoft's pages of both.
        static const long lasts[] = {5, 2};
        for (long last : lasts) {
            Bound side = {(unsigned long)last, 1};
            long first_ub = 0, second_ub = 0, value = 0;
            bool right = SafeArrayRedim(sa, &side) == S_OK_ && SafeArrayGetUBound(sa, 1, &first_ub) == S_OK_ && first_ub == last &&
                         SafeArrayGetUBound(sa, 2, &second_ub) == S_OK_ && second_ub == 1 && sa->rgsabound[1].cElements == side.cElements;
            for (long y = 0; y < 2; ++y) for (long x = 1; x <= last; ++x) {
                long at[2] = {x, y};
                right &= SafeArrayGetElement(sa, at, &value) == S_OK_ && value == (x < 4 ? 10 * y + x : 0);
            }
            say(last == 5 ? "SafeArrayRedim of two sides grows" : "SafeArrayRedim of two sides shrinks", right);
        }
        SafeArrayDestroy(sa);
    }
    Array *vector = SafeArrayCreateVector(VT_I4, -2, 3);
    say("SafeArrayCreateVector", vector && SafeArrayGetDim(vector) == 1 && SafeArrayGetElemsize(vector) == 4 &&
        (vector->fFeatures & FADF_FIXEDSIZE));
    if (vector) {
        long lb = 0, ub = 0;
        say("vector bounds", SafeArrayGetLBound(vector, 1, &lb) == S_OK_ && lb == -2 &&
            SafeArrayGetUBound(vector, 1, &ub) == S_OK_ && ub == 0);
        Bound change = {4, -2};
        say("vector is fixed size", SafeArrayRedim(vector, &change) == DISP_E_ARRAYISLOCKED_);
        long index = -1, value = 77, got = 0;
        SafeArrayPutElement(vector, &index, &value);
        SafeArrayGetElement(vector, &index, &got);
        say("vector put and get", got == 77);
        SafeArrayDestroy(vector);
    }
    Array *allocated = nullptr;
    say("SafeArrayAllocDescriptor", SafeArrayAllocDescriptor(1, &allocated) == S_OK_ && allocated &&
        allocated->cDims == 1 && allocated->fFeatures == 0);
    if (allocated) {
        allocated->cbElements = 4;
        allocated->rgsabound[0].cElements = 2;
        allocated->rgsabound[0].lLbound = 0;
        say("SafeArrayAllocData", SafeArrayAllocData(allocated) == S_OK_ && allocated->pvData != nullptr);
        long index = 1, value = 55, got = 0;
        SafeArrayPutElement(allocated, &index, &value);
        SafeArrayGetElement(allocated, &index, &got);
        say("AllocDescriptor array works", got == 55);
        say("SafeArrayDestroyData", SafeArrayDestroyData(allocated) == S_OK_ && allocated->pvData == nullptr);
        say("SafeArrayDestroyDescriptor", SafeArrayDestroyDescriptor(allocated) == S_OK_);
    }
    Bound one = {2, 0};
    Guid wanted = IID_IDirectSound8;
    Array *with_iid = SafeArrayCreateEx(VT_DISPATCH, 1, &one, &wanted);
    VARTYPE dispatch_vt = 0;
    say("SafeArrayCreateEx DISPATCH", with_iid && SafeArrayGetVartype(with_iid, &dispatch_vt) == S_OK_ && dispatch_vt == VT_DISPATCH);
    if (with_iid) {
        Guid got = {};
        say("SafeArrayGetIID", SafeArrayGetIID(with_iid, &got) == S_OK_ && same_guid(got, wanted));
        say("SafeArraySetIID", SafeArraySetIID(with_iid, &IID_IUnknown) == S_OK_ && SafeArrayGetIID(with_iid, &got) == S_OK_ &&
            same_guid(got, IID_IUnknown));
        SafeArrayDestroy(with_iid);
    }
    Bound two = {2, 0};
    Array *strings = SafeArrayCreate(VT_BSTR, 1, &two);
    if (strings) {
        u16 hi[] = {'h', 'i', 0};
        BSTR first = SysAllocString(hi), got = nullptr;
        long index = 0;
        say("BSTR array put", SafeArrayPutElement(strings, &index, first) == S_OK_);
        say("BSTR array get", SafeArrayGetElement(strings, &index, &got) == S_OK_ && bstr_is(got, "hi") && got != first);
        SysFreeString(first);
        SysFreeString(got);
        SafeArrayDestroy(strings);
    }
    Array *variants = SafeArrayCreate(VT_VARIANT, 1, &two);
    if (variants) {
        Variant value = make_int(77), got = {};
        long index = 1;
        say("VARIANT array put", SafeArrayPutElement(variants, &index, &value) == S_OK_);
        say("VARIANT array get", SafeArrayGetElement(variants, &index, &got) == S_OK_ && got.vt == VT_I4 && got.lVal == 77);
        VariantClear(&got);
        SafeArrayDestroy(variants);
    }
    void *fake_table[3] = {(void *)fake_query, (void *)fake_addref, (void *)fake_release};
    FakeUnknown fake = {fake_table};
    Bound one_element = {1, 0};
    Array *unknowns = SafeArrayCreate(VT_UNKNOWN, 1, &one_element);
    if (unknowns) {
        long index = 0;
        void *got_object = nullptr;
        fake_addrefs = fake_releases = 0;
        say("UNKNOWN array put", SafeArrayPutElement(unknowns, &index, &fake) == S_OK_ && fake_addrefs == 1 && fake_releases == 0);
        say("UNKNOWN array get", SafeArrayGetElement(unknowns, &index, &got_object) == S_OK_ &&
            got_object == (void *)&fake && fake_addrefs == 2 && fake_releases == 0);
        say("UNKNOWN array destroy releases", SafeArrayDestroy(unknowns) == S_OK_ && fake_addrefs == 2 && fake_releases == 1);
    }
}

static unsigned long release_com(void *object)
{
    typedef unsigned long (__stdcall *ReleaseFn)(void *);
    void **table = *(void ***)object;
    return ((ReleaseFn)table[2])(object);
}

template <class... A> static long call_com(void *object, int slot, A... a);
static void com_classes()
{
    void *object = nullptr;
    say("CoCreateInstance before CoInitialize", CoCreateInstance(&CLSID_DirectSound8, nullptr, CLSCTX_INPROC_SERVER, &IID_IUnknown, &object) == CO_E_NOTINITIALIZED_ && !object);
    say("CoInitialize", CoInitialize(nullptr) == S_OK_);
    say("CoInitialize again", CoInitialize(nullptr) == S_FALSE_);
    object = (void *)0x1234;
    say("unknown class", CoCreateInstance(&CLSID_Unknown, nullptr, CLSCTX_INPROC_SERVER, &IID_IUnknown, &object) == REGDB_E_CLASSNOTREG_ && !object);
    object = (void *)0x1234;
    say("DirectSoundCapture class", CoCreateInstance(&CLSID_DirectSoundCapture, nullptr, CLSCTX_INPROC_SERVER, &IID_IUnknown, &object) == S_OK_ && object);
    say("which finds nothing to record with", call_com(object, 5, (const Guid *)nullptr) == (long)0x88780078 && call_com(object, 2) == 0);
    object = (void *)0x1234;
    say("DirectInputDevice class is not registered", CoCreateInstance(&CLSID_DirectInputDevice, nullptr, CLSCTX_INPROC_SERVER, &IID_IUnknown, &object) == REGDB_E_CLASSNOTREG_ && !object);
    object = nullptr;
    say("DirectSound version 7 class", CoCreateInstance(&CLSID_DirectSound, nullptr, CLSCTX_INPROC_SERVER, &IID_IDirectSound, &object) == S_OK_ && object);
    if (object) say("release DirectSound version 7 object", release_com(object) == 0);
    say("null out pointer", CoCreateInstance(&CLSID_DirectSound8, nullptr, CLSCTX_INPROC_SERVER, &IID_IUnknown, nullptr) == E_POINTER_);
    object = nullptr;
    say("wrong interface", CoCreateInstance(&CLSID_DirectSound8, nullptr, CLSCTX_INPROC_SERVER, &CLSID_Unknown, &object) == E_NOINTERFACE_ && !object);
    object = nullptr;
    say("registered class", CoCreateInstance(&CLSID_DirectSound8, nullptr, CLSCTX_INPROC_SERVER, &IID_IDirectSound8, &object) == S_OK_ && object);
    if (object) {
        typedef long (__stdcall *speaker_fn)(void *, u32 *);
        typedef long (__stdcall *certify_fn)(void *, u32 *);
        void **table = *(void ***)object;
        u32 speaker = 0, certified = 9;
        say("DirectSound8 vtable row 8 is GetSpeakerConfig", ((speaker_fn)table[8])(object, &speaker) == 0 && speaker == 4);
        say("DirectSound8 vtable row 11 is VerifyCertification", ((certify_fn)table[11])(object, &certified) == 0 && certified == 1);
        void *inner = nullptr;
        say("aggregation is refused", CoCreateInstance(&CLSID_DirectSound8, object, CLSCTX_INPROC_SERVER, &IID_IDirectSound8, &inner) == CLASS_E_NOAGGREGATION_ && !inner);
        say("release object", release_com(object) == 0);
    }
    object = nullptr;
    say("registered DirectInput class", CoCreateInstance(&CLSID_DirectInput8, nullptr, CLSCTX_INPROC_SERVER, &IID_IDirectInput8A, &object) == S_OK_ && object);
    if (object) say("release DirectInput object", release_com(object) == 0);
    object = nullptr;
    say("local server context is not registered", CoCreateInstance(&CLSID_DirectSound8, nullptr, CLSCTX_LOCAL_SERVER, &IID_IDirectSound8, &object) == REGDB_E_CLASSNOTREG_ && !object);
    CoUninitialize();
    say("still initialized once", CoCreateInstance(&CLSID_Unknown, nullptr, CLSCTX_INPROC_SERVER, &IID_IUnknown, &object) == REGDB_E_CLASSNOTREG_);
    CoUninitialize();
    object = nullptr;
    say("after CoUninitialize", CoCreateInstance(&CLSID_DirectSound8, nullptr, CLSCTX_INPROC_SERVER, &IID_IUnknown, &object) == CO_E_NOTINITIALIZED_ && !object);
    say("CoInitializeEx", CoInitializeEx(nullptr, 0) == S_OK_);
    CoUninitialize();
}

// Guest-implemented COM objects, unknown IID identity and ID3DXInclude callbacks.
API long __stdcall DirectDrawCreate(const Guid *, void **, void *);
API u32 __stdcall D3DXCompileShader(const char *src, u32 size, const void *defines, void *include, const char *entry,
                                    const char *profile, u32 flags, void **shader, void **errors, void **constants);
static const Guid IID_IDirectDrawClipper = {0x6c14db85, 0xa733, 0x11ce, {0xa5, 0x21, 0x00, 0x20, 0xaf, 0x0b, 0xe5, 0x60}};
static const u32 D3DERR_INVALIDCALL_ = 0x8876086cu;

template <class... A> static long call_com(void *object, int slot, A... a)
{
    return (*(long(__stdcall ***)(void *, A...))object)[slot](object, a...);
}

struct FakeClipper { void **vtable; int refs, addrefs, releases; };
static unsigned long __stdcall fc_addref(FakeClipper *self) { ++self->addrefs; return (unsigned long)++self->refs; }
static unsigned long __stdcall fc_release(FakeClipper *self) { ++self->releases; return (unsigned long)--self->refs; }
static long __stdcall fc_query(FakeClipper *self, const Guid *iid, void **out)
{
    bool known = iid && (same_guid(*iid, IID_IUnknown) || same_guid(*iid, IID_IDirectDrawClipper));
    if (out) *out = known ? (void *)self : nullptr;
    if (known) fc_addref(self);
    return known ? S_OK_ : E_NOINTERFACE_;
}
static long __stdcall fc_unimpl() { return E_NOTIMPL_; }
static void *fake_clipper_vtable[9] = {
    (void *)fc_query, (void *)fc_addref, (void *)fc_release, (void *)fc_unimpl, (void *)fc_unimpl,
    (void *)fc_unimpl, (void *)fc_unimpl, (void *)fc_unimpl, (void *)fc_unimpl,
};

static void guest_com_objects()
{
    void *draw = nullptr, *out = (void *)1;
    say("DirectDrawCreate", DirectDrawCreate(nullptr, &draw, nullptr) == 0 && draw);
    if (!draw) return;
    FakeClipper fake = {fake_clipper_vtable, 1, 0, 0};
    out = (void *)1;
    say("guest IUnknown accepted as outer", DirectDrawCreate(nullptr, &out, &fake) == CLASS_E_NOAGGREGATION_ && !out);

    void *clipper = nullptr, *same = nullptr, *none = (void *)1;
    say("CreateClipper for unknown IID", call_com(draw, 4, 0u, &clipper, nullptr) == 0 && clipper);
    Guid unknown_clipper = IID_IDirectDrawClipper;
    say("unknown IID QueryInterface keeps identity", clipper && call_com(clipper, 0, &unknown_clipper, &same) == 0 && same == clipper);
    Guid bad = {0x12345678, 0x9abc, 0xdef0, {1, 2, 3, 4, 5, 6, 7, 8}};
    say("unsupported IID QueryInterface", clipper && call_com(clipper, 0, &bad, &none) == E_NOINTERFACE_ && !none);
    out = (void *)1;
    say("unknown IID pointer passes back to bridge",
        clipper && DirectDrawCreate(nullptr, &out, same) == CLASS_E_NOAGGREGATION_ && !out);

    if (clipper) {
        call_com(clipper, 2); // QueryInterface's reference
        call_com(clipper, 2); // CreateClipper's reference
    }
    call_com(draw, 2);
}

struct GuestIncludeVtable { // the two methods, and whatever the linker puts behind them
    u32(__stdcall *open)(void *, u32, const char *, const void *, const void **, u32 *);
    u32(__stdcall *close)(void *, const void *);
    void(__stdcall *behind[3])();
};
struct GuestIncludeObject { GuestIncludeVtable *table; };
static u32 include_opens, include_closes, include_parent_seen, include_type_seen;
static const char com_include_text[] = "float4 tint : register(c1);\n";
static const char com_shader_source[] =
    "#include \"com_inc.inc\"\n"
    "struct VS_IN { float3 pos : POSITION; };\n"
    "struct VS_OUT { float4 pos : POSITION; };\n"
    "float4 color : register(c0);\n"
    "VS_OUT main(VS_IN In) {\n"
    "    VS_OUT o;\n"
    "    o.pos = float4(In.pos.x, In.pos.y, In.pos.z, 1.0) + color + tint;\n"
    "    return o;\n"
    "}\n";
static void __stdcall include_behind() { say("nothing behind the two methods is called", false), ExitProcess(1); }
static u32 __stdcall include_open(void *, u32 type, const char *name, const void *parent, const void **data, u32 *bytes)
{
    ++include_opens;
    include_type_seen = type;
    if (parent) ++include_parent_seen;
    if (type != 0 || !name) return E_FAIL_;
    const char *want = "com_inc.inc";
    u32 i = 0;
    while (want[i] && name[i] == want[i]) ++i;
    if (want[i] || name[i]) return E_FAIL_;
    *data = com_include_text;
    *bytes = (u32)sizeof com_include_text - 1;
    return 0;
}
static u32 __stdcall include_close(void *, const void *)
{
    ++include_closes;
    return 0;
}

static void guest_include()
{
    GuestIncludeVtable table = {include_open, include_close, {include_behind, include_behind, include_behind}};
    GuestIncludeObject object = {&table};
    include_opens = include_closes = include_parent_seen = include_type_seen = 0;
    void *shader = nullptr, *errors = nullptr, *constants = nullptr;
    u32 hr = D3DXCompileShader(com_shader_source, (u32)sizeof com_shader_source - 1, nullptr, &object, "main", "vs_3_0", 0,
                               &shader, &errors, &constants);
    say("bridge calls guest ID3DXInclude Open/Close", hr == 0 && shader && !errors && constants && include_opens == 1 &&
        include_closes == 1 && include_type_seen == 0);
    if (shader) release_com(shader);
    if (errors) release_com(errors);
    if (constants) release_com(constants);

    GuestIncludeObject unreadable = {(GuestIncludeVtable *)0x1234};
    shader = errors = constants = nullptr;
    hr = D3DXCompileShader(com_shader_source, (u32)sizeof com_shader_source - 1, nullptr, &unreadable, "main", "vs_3_0", 0,
                           &shader, &errors, &constants);
    say("forged ID3DXInclude vtable rejected", hr == D3DERR_INVALIDCALL_ && !shader && !constants && errors);
    if (errors) release_com(errors);

    void *bad_slots[5] = {(void *)0x1234, (void *)0x5678, (void *)include_behind, (void *)include_behind, (void *)include_behind};
    struct RawInclude { void **table; };
    RawInclude forged = {bad_slots};
    shader = errors = constants = nullptr;
    include_opens = include_closes = 0;
    hr = D3DXCompileShader(com_shader_source, (u32)sizeof com_shader_source - 1, nullptr, &forged, "main", "vs_3_0", 0,
                           &shader, &errors, &constants);
    say("forged ID3DXInclude function slots rejected", hr == D3DERR_INVALIDCALL_ && !shader && errors && include_opens == 0);
    if (errors) release_com(errors);
}

#include "com_automation.h"

extern "C" void __stdcall start()
{
    variants();
    variant_decimal();
    variant_date();
    variant_arrays();
    safe_array_one_dim();
    safe_array_errors();
    safe_array_multi();
    safe_array_redim_and_vectors();
    safe_array_record();
    variant_dispatch();
    com_classes();
    guest_com_objects();
    guest_include();
    forged_vtables();
    ExitProcess(failures);
}
