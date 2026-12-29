// What Microsoft's C++ library, msvcp140.dll, asks of the C library and of Windows. It comes with a game and is converted with
// it. Some of its calls read the C library's own records, which look different here.
#include "crt64.h"
#include "threads64.h"

#include <cmath>
#include <map>

static BOOL fails(DWORD error) { return SetLastError(error), FALSE; }

static void own__lock_locales() {} // one thread at a time
static unsigned own____lc_collate_cp_func() { return 0; }
static size_t own___strncnt(const char *text, size_t room) { return strnlen(text, room); }
static double own_lgammal(double x) { return std::lgamma(x); }
static void own__invoke_watson(const WCHAR *what, const WCHAR *where, const WCHAR *, unsigned, uint64_t)
    { guest_stop64("the C library found a wrong argument%s%s", where ? " in " : "", where ? narrow64(where).c_str() : (void(what), "")); }

// A stream of C++ on top of a FILE reads and writes the FILE's buffer by itself, by these three. Here the buffer always looks
// empty, so that it asks for each character. It keeps places of its own there too, so every FILE needs its three.
struct Buffer { char *base, *at; int left; };
static std::map<FILE *, Buffer *> &buffers = *new std::map<FILE *, Buffer *>;
static int own__get_stream_buffer_pointers(FILE *file, char ***base, char ***at, int **left)
{
    Buffer *&own = buffers[file];
    if (!own) own = new Buffer{};
    if (base) *base = &own->base;
    if (at) *at = &own->at;
    if (left) *left = &own->left;
    return 0;
}
void crt_closed64(FILE *file)
{
    auto found = buffers.find(file);
    if (found != buffers.end()) delete found->second, buffers.erase(found);
}

// The names of days and months, each short and long with a colon before it, for the caller to free.
template <class T> static T *names_of(const char *text)
{
    auto out = static_cast<T *>(std::malloc((std::strlen(text) + 1) * sizeof(T)));
    size_t i = 0;
    do out[i] = static_cast<T>(text[i]); while (text[i++]);
    return out;
}
template <class T> static T *days() { return names_of<T>(":Sun:Sunday:Mon:Monday:Tue:Tuesday:Wed:Wednesday:Thu:Thursday:Fri:Friday:Sat:Saturday"); }
template <class T> static T *months()
{
    return names_of<T>(":Jan:January:Feb:February:Mar:March:Apr:April:May:May:Jun:June:Jul:July:Aug:August:Sep:September:Oct:October:Nov:November:Dec:December");
}
static void *own__Gettnames() { return std::calloc(1, 16); } // English is all there is, so the record says nothing

static BOOL own_AreFileApisANSI() { return TRUE; }
static BOOL own_CreateSymbolicLinkW(const WCHAR *, const WCHAR *, DWORD) { return fails(ERROR_NOT_SUPPORTED); }
static BOOL own_CreateHardLinkW(const WCHAR *, const WCHAR *, void *) { return fails(ERROR_NOT_SUPPORTED); }
static HRESULT own_CopyFile2(const WCHAR *from, const WCHAR *to, const DWORD *more) // size, flags
{
    if (CopyFileW(from, to, more && more[1] & 1)) return S_OK;
    return static_cast<HRESULT>(0x80070000u | (GetLastError() & 0xffff));
}
static void own_FreeLibraryWhenCallbackReturns(void *, void *) {}

// A timer of the thread pool. Its thread ends with it.
struct PoolTimer { uint64_t function, context, due; DWORD period; bool set, running, closed; };
static PoolTimer *own_CreateThreadpoolTimer(uint64_t function, uint64_t context, void *)
{
    auto timer = new PoolTimer{function, context, 0, 0, false, false, false};
    guest_helper([timer] {
        while (guest_wait([timer] { return timer->set || timer->closed; }, INFINITE, {"a timer of the thread pool"}), !timer->closed) {
            const uint64_t now = GetTickCount64(), due = timer->due;
            if (due > now) {
                guest_wait([=] { return !timer->set || timer->closed || timer->due != due; }, static_cast<uint32_t>(std::min<uint64_t>(due - now, 0x7fffffff)), {"a timer of the thread pool"});
                continue;
            }
            if (timer->period) timer->due = now + timer->period; else timer->set = false;
            const uint64_t arguments[] = {0, timer->context, reinterpret_cast<uint64_t>(timer)};
            timer->running = true;
            guest_callback64(timer->function, arguments, 3);
            timer->running = false;
        }
        return delete timer, 0u;
    });
    return timer;
}
static void own_SetThreadpoolTimer(PoolTimer *timer, const int64_t *due, DWORD period, DWORD)
{
    timer->set = due != nullptr, timer->period = period;
    if (!due) return;
    int64_t wait = -*due; // below zero it counts from now, in 100 nanoseconds
    if (*due > 0) {
        FILETIME now;
        GetSystemTimeAsFileTime(&now);
        wait = *due - static_cast<int64_t>(static_cast<uint64_t>(now.dwHighDateTime) << 32 | now.dwLowDateTime);
    }
    timer->due = GetTickCount64() + static_cast<uint64_t>(std::max<int64_t>(wait + 9999, 0) / 10000);
}
static void own_WaitForThreadpoolTimerCallbacks(PoolTimer *timer, BOOL) { guest_wait([timer] { return !timer->running; }, INFINITE, {"a timer of the thread pool"}); }
static void own_CloseThreadpoolTimer(PoolTimer *timer) { timer->closed = true; }

#define SAME64(name, ...) {name, automatic64<&__VA_ARGS__>, reinterpret_cast<const void *>(&__VA_ARGS__)}
BRIDGE_TABLE64(guest_msvcp64) {
    OWN64(_lock_locales), SAME64("_unlock_locales", own__lock_locales), OWN64(___lc_collate_cp_func), OWN64(__strncnt), OWN64(lgammal), OWN64(_invoke_watson),
    OWN64(_get_stream_buffer_pointers), SAME64("_Getdays", days<char>), SAME64("_W_Getdays", days<WCHAR>), SAME64("_Getmonths", months<char>),
    SAME64("_W_Getmonths", months<WCHAR>), OWN64(_Gettnames), SAME64("_W_Gettnames", own__Gettnames), OWN64(AreFileApisANSI), OWN64(CreateSymbolicLinkW),
    OWN64(CreateHardLinkW), OWN64(CopyFile2), OWN64(FreeLibraryWhenCallbackReturns), OWN64(CreateThreadpoolTimer), OWN64(SetThreadpoolTimer),
    OWN64(WaitForThreadpoolTimerCallbacks), OWN64(CloseThreadpoolTimer), {nullptr, nullptr, nullptr},
};
