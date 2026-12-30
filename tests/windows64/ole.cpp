// OLE Automation: variants, safe arrays and their texts, with records as long as 64-bit Windows has them.
#include "report.h"

typedef long long i64;
typedef wchar_t *Text;
struct Variant { u16 type, none[3]; union { i64 whole; int number; short yes; double real; Text text; void *object; struct Array *array; Variant *other; }; void *more; };
struct Bound { u32 count; int first; };
struct Array { u16 sides, flags; u32 each, locks; void *data; Bound bounds[1]; };
static_assert(sizeof(Variant) == 24 && sizeof(Array) == 32);
struct Guid { u32 a; u16 b, c; u8 d[8]; };

API Text SysAllocString(const wchar_t *);
API Text SysAllocStringByteLen(const char *, u32);
API u32 SysStringLen(Text);
API u32 SysStringByteLen(Text);
API int SysReAllocString(Text *, const wchar_t *);
API void SysFreeString(Text);
API void VariantInit(Variant *);
API int VariantClear(Variant *);
API int VariantCopy(Variant *, const Variant *);
API int VariantCopyInd(Variant *, const Variant *);
API int VariantChangeType(Variant *, const Variant *, u16, u16);
API Array *SafeArrayCreate(u16, u32, const Bound *);
API Array *SafeArrayCreateVector(u16, int, u32);
API int SafeArrayDestroy(Array *);
API int SafeArrayAccessData(Array *, void *);
API int SafeArrayUnaccessData(Array *);
API int SafeArrayGetElement(Array *, const int *, void *);
API int SafeArrayPutElement(Array *, const int *, const void *);
API int SafeArrayGetLBound(Array *, u32, int *);
API int SafeArrayGetUBound(Array *, u32, int *);
API int SafeArrayGetVartype(Array *, u16 *);
API u32 SafeArrayGetDim(Array *);
API int SafeArrayCopy(Array *, Array **);
API int SafeArrayRedim(Array *, const Bound *);

static const int BAD_INDEX = (int)0x8002000b, TOO_LARGE = (int)0x8002000a, IS_LOCKED = (int)0x8002000d, WRONG_TYPE = (int)0x80020005;
static bool same(const wchar_t *a, const wchar_t *b) { while (*a && *a == *b) ++a, ++b; return *a == *b; }

struct Object { const void *const *table; int count; };
static int query(Object *, const Guid *, void **out) { return *out = nullptr, (int)0x80004002; }
static u32 keep(Object *self) { return (u32)++self->count; }
static u32 let_go(Object *self) { return (u32)--self->count; }
static const void *const table[] = {(const void *)query, (const void *)keep, (const void *)let_go};

static void texts()
{
    Text text = SysAllocString(L"words"), bytes = SysAllocStringByteLen("abc", 3);
    say("texts and their lengths", SysStringLen(text) == 5 && SysStringByteLen(text) == 10 && SysStringByteLen(bytes) == 3 && ((char *)bytes)[2] == 'c');
    say("a text that changes", SysReAllocString(&text, L"other words") && same(text, L"other words") && SysStringLen(text) == 11);
    SysFreeString(text), SysFreeString(bytes), SysFreeString(nullptr);
}
static void variants()
{
    Variant a = {}, b = {};
    VariantInit(&a), VariantInit(&b);
    a.type = 8, a.text = SysAllocString(L" -42 ");
    say("a text to a number", VariantChangeType(&b, &a, 0, 3) == 0 && b.type == 3 && b.number == -42);
    say("a number to a real", VariantChangeType(&b, &b, 0, 5) == 0 && b.type == 5 && b.real == -42.0);
    b.real = 2.5;
    say("halves go to the even one", VariantChangeType(&b, &b, 0, 2) == 0 && b.type == 2 && (short)b.number == 2);
    b.type = 3, b.number = 70000;
    say("a number that is too large", VariantChangeType(&b, &b, 0, 2) == TOO_LARGE && b.type == 3 && b.number == 70000);
    b.type = 11, b.yes = -1;
    say("yes to a text", VariantChangeType(&b, &b, 2, 8) == 0 && b.type == 8 && same(b.text, L"True"));
    say("what is no number", VariantChangeType(&a, &b, 0, 3) == WRONG_TYPE);
    say("a copy has its own text", VariantCopy(&b, &a) == 0 && b.text != a.text && same(b.text, L" -42 "));
    Variant other = {};
    other.type = 0x400c, other.other = &a;
    say("what an address leads to", VariantCopyInd(&b, &other) == 0 && b.type == 8 && b.text != a.text && same(b.text, L" -42 "));
    VariantClear(&a), VariantClear(&b);
    say("nothing is left", !a.type && !b.type && !a.whole);

    Object object = {table, 1};
    a.type = 13, a.object = &object;
    const bool kept = VariantCopy(&b, &a) == 0 && object.count == 2;
    say("the program's own object", kept && VariantClear(&b) == 0 && VariantClear(&a) == 0 && object.count == 0);
}
static void arrays()
{
    const Bound bounds[2] = {{3, 1}, {2, 0}};
    Array *a = SafeArrayCreate(3, 2, bounds);
    int low = 0, high = 0;
    u16 type = 0;
    say("an array of two sides", a && SafeArrayGetDim(a) == 2 && a->each == 4 && SafeArrayGetLBound(a, 1, &low) == 0 && low == 1 && SafeArrayGetUBound(a, 1, &high) == 0 && high == 3
        && SafeArrayGetUBound(a, 2, &high) == 0 && high == 1 && SafeArrayGetVartype(a, &type) == 0 && type == 3);
    for (int y = 0; y < 2; ++y) for (int x = 1; x < 4; ++x) {
        const int at[2] = {x, y}, value = 10 * y + x;
        SafeArrayPutElement(a, at, &value);
    }
    int *data = nullptr, one = 0;
    const int place[2] = {2, 1}, outside[2] = {4, 1};
    say("its elements", SafeArrayGetElement(a, place, &one) == 0 && one == 12 && SafeArrayGetElement(a, outside, &one) == BAD_INDEX);
    say("the right-most side lies together", SafeArrayAccessData(a, &data) == 0 && data[0] == 1 && data[1] == 2 && data[3] == 11);
    say("not while it is in use", SafeArrayDestroy(a) == IS_LOCKED && SafeArrayUnaccessData(a) == 0);
    const auto keeps = [&](int last) { // every element that was there before, and zeros in the new ones
        bool right = SafeArrayGetUBound(a, 1, &high) == 0 && high == last && SafeArrayGetUBound(a, 2, &high) == 0 && high == 1;
        for (int y = 0; y < 2; ++y) for (int x = 1; x <= last; ++x) {
            const int at[2] = {x, y};
            right &= SafeArrayGetElement(a, at, &one) == 0 && one == (x < 4 ? 10 * y + x : 0);
        }
        return right;
    };
    const Bound longer = {5, 1}, shorter = {2, 1};
    say("a longer right-most side keeps every element", SafeArrayRedim(a, &longer) == 0 && keeps(5));
    say("a shorter one too", SafeArrayRedim(a, &shorter) == 0 && keeps(2));
    say("and its end", SafeArrayDestroy(a) == 0);

    Array *texts = SafeArrayCreateVector(8, 0, 2), *copy = nullptr;
    Text word = SysAllocString(L"word"), got = nullptr;
    const int first = 0;
    SafeArrayPutElement(texts, &first, word);
    say("an array of texts", texts->each == 8 && SafeArrayCopy(texts, &copy) == 0 && SafeArrayDestroy(texts) == 0 && SafeArrayGetElement(copy, &first, &got) == 0 && got != word && same(got, L"word"));
    SysFreeString(word), SysFreeString(got);
    Variant v = {}, w = {};
    v.type = 0x2008, v.array = copy;
    say("an array in a variant", VariantCopy(&w, &v) == 0 && w.array != copy && w.array->bounds[0].count == 2 && VariantClear(&v) == 0 && VariantClear(&w) == 0);

    Object object = {table, 1};
    Array *objects = SafeArrayCreateVector(13, 0, 3);
    SafeArrayPutElement(objects, &first, &object);
    const bool held = object.count == 2;
    say("an array of objects", held && SafeArrayDestroy(objects) == 0 && object.count == 1);
}

extern "C" void start()
{
    texts();
    variants();
    arrays();
    ExitProcess(failures);
}
