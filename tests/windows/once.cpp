// Starts that happen once, texts by the name of a language, the exact time and the cores: what the C++ library asks of Windows.
#include "report.h"

typedef int(__stdcall *Start)(void **once, void *parameter, void **context);
API int __stdcall InitOnceBeginInitialize(void **, u32, int *, void **);
API int __stdcall InitOnceComplete(void **, u32, void *);
API int __stdcall InitOnceExecuteOnce(void **, Start, void *, void **);
API int __stdcall CompareStringEx(const wchar_t *, u32, const wchar_t *, int, const wchar_t *, int, void *, void *, void *);
API int __stdcall LCMapStringEx(const wchar_t *, u32, const wchar_t *, int, wchar_t *, int, void *, void *, void *);
API int __stdcall GetLocaleInfoEx(const wchar_t *, u32, wchar_t *, int);
API void __stdcall GetSystemTimePreciseAsFileTime(long long *);
API void __stdcall GetSystemTimeAsFileTime(long long *);
API int __stdcall GetLogicalProcessorInformationEx(u32, void *, u32 *);

static volatile u32 starts, late;
static int __stdcall slow_start(void **, void *parameter, void **context)
{
    ++starts;
    Sleep(20);
    if (!parameter) return 0;
    *context = (void *)0x1230;
    return 1;
}
static void *shared;
static u32 __stdcall other(void *)
{
    void *context = nullptr;
    late = InitOnceExecuteOnce(&shared, slow_start, (void *)1, &context) && context == (void *)0x1230;
    return 0;
}
static void once()
{
    void *start = nullptr, *context = nullptr;
    int pending = 5;
    say("nothing has started yet", !InitOnceBeginInitialize(&start, 1, &pending, &context));
    say("the first one starts", InitOnceBeginInitialize(&start, 0, &pending, &context) && pending == 1);
    say("it fails", InitOnceComplete(&start, 4, nullptr) && InitOnceBeginInitialize(&start, 0, &pending, &context) && pending == 1);
    say("and then not", InitOnceComplete(&start, 0, (void *)0x40) && InitOnceBeginInitialize(&start, 0, &pending, &context) && !pending && context == (void *)0x40);
    say("which one can ask", InitOnceBeginInitialize(&start, 1, &pending, &context) && !pending);

    say("a start that fails", !InitOnceExecuteOnce(&shared, slow_start, nullptr, &context) && starts == 1);
    HANDLE thread = CreateThread(nullptr, 0, other, nullptr, 0, nullptr);
    context = nullptr;
    say("two threads at one start", InitOnceExecuteOnce(&shared, slow_start, (void *)1, &context) && context == (void *)0x1230);
    WaitForSingleObject(thread, 0xffffffff);
    say("only one of them did it", starts == 2 && late);
}
static void texts()
{
    const auto compare = [](u32 flags, const wchar_t *a, int na, const wchar_t *b, int nb) { return CompareStringEx(L"en-US", flags, a, na, b, nb, nullptr, nullptr, nullptr); };
    say("texts in their order", compare(0, L"abc", -1, L"abd", -1) == 1 && compare(0, L"abc", -1, L"abc", -1) == 2 && compare(0, L"abd", -1, L"abc", -1) == 3);
    say("texts of a length", compare(0, L"abcdef", 3, L"abcxyz", 3) == 2 && compare(0, L"abc", 2, L"abc", 3) == 1 && compare(0, L"abc", 3, L"abc", -1) == 2);
    say("large and small letters", compare(0, L"ABC", -1, L"abc", -1) != 2 && compare(1, L"ABC", -1, L"abc", -1) == 2);
    wchar_t out[16] = L"";
    say("into large letters", LCMapStringEx(L"en-US", 0x200, L"Mixed 1", 8, out, 16, nullptr, nullptr, nullptr) == 8 && out[0] == 'M' && out[1] == 'I' && out[4] == 'D' && out[6] == '1' && !out[7]);
    say("the decimal point", GetLocaleInfoEx(L"en-US", 0xe, out, 16) == 2 && out[0] == '.' && !out[1]);
}
static void machine()
{
    long long precise = 0, plain = 0;
    GetSystemTimeAsFileTime(&plain);
    GetSystemTimePreciseAsFileTime(&precise);
    say("the exact time", precise >= plain && precise - plain < 10000000);
    u32 size = 0;
    static u32 found[32 * 11];
    say("the cores want room", !GetLogicalProcessorInformationEx(0, nullptr, &size) && GetLastError() == 122 && size && size % 44 == 0 && size <= sizeof found);
    say("the cores", GetLogicalProcessorInformationEx(0, found, &size) && found[0] == 0 && found[1] == 44 && found[8] == 1);
    size = sizeof found;
    say("one package", GetLogicalProcessorInformationEx(3, found, &size) && size == 44 && found[0] == 3 && found[8] & 1);
}

extern "C" void __stdcall start()
{
    once(), texts(), machine();
    ExitProcess(failures);
}
