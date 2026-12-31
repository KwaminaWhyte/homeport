// Windows' thread pool, for both sizes of program: work, timers, waits and files whose callbacks run on threads that the program never
// made, and the older timer queues and RegisterWaitForSingleObject beside them. thread_pool.cpp and thread_pool64.cpp each say what a
// Word is, and give these, before they include this:
//   call(function, {arguments})    runs a function of the program's
//   object(number)                 the kit's handle for the program's number
//   word_at(address)               a word in the program's memory
//   leave_lock(address), free_library(module)
#ifndef CONVERT_THREAD_POOL_H
#define CONVERT_THREAD_POOL_H

#include <algorithm>
#include <map>
#include <memory>

namespace pool {

enum : uint32_t { WORKER_IDLES = 10000, IO_PENDING = 997 };

// -- The threads. One that has nothing to do goes after a while; there are as many as there are callbacks at work, as those may wait for each other.
static std::deque<std::function<void()>> &jobs = *new std::deque<std::function<void()>>;
static unsigned idle;
static uint32_t worker()
{
    guest_thread_begins();
    for (;;) {
        while (!jobs.empty()) {
            const std::function<void()> job = std::move(jobs.front());
            jobs.pop_front();
            job();
        }
        ++idle;
        const bool more = guest_wait([] { return !jobs.empty(); }, WORKER_IDLES, {"work for the thread pool"});
        --idle;
        if (!more) return 0;
    }
}
static void run_soon(std::function<void()> job)
{
    jobs.push_back(std::move(job));
    if (idle < jobs.size()) guest_helper(worker);
}

// What a callback has asked for when it returns. The program knows it by a number, its "instance".
struct Instance { std::vector<std::function<void()>> after; };
static std::map<Word, Instance *> instances;
static Word next_number() { static Word number = 0x5c000000; return number += 16; } // it is no address, but a program only hands it back
static void call_with_instance(Word function, std::vector<Word> arguments)
{
    Instance own;
    const Word number = arguments[0] = next_number();
    instances[number] = &own;
    call(function, arguments);
    instances.erase(number);
    for (const std::function<void()> &one : own.after) one();
}

// -- Objects: work, timers, waits, files -------------------------------------------------------------------------------------

struct Object {
    enum Kind { WORK, TIMER, WAIT, FILES, QUEUE_TIMER, REGISTERED_WAIT, CALLING_TIMER } kind;
    Word number, function, context, group = 0, queue = 0;
    Word cleanup_cancel = 0; // the group's callback for those that never ran
    unsigned waiting = 0, running = 0; // callbacks
    bool closed = false;
    // timers and waits
    bool set = false, limited = false, periodic = false, once = false;
    uint64_t due = 0;
    uint32_t period = 0;
    uint32_t thread = 0; // that a waitable timer calls
    HANDLE handle = nullptr;
    HANDLE done = nullptr; // set when it is gone
    unsigned pending = 0; // files: calls that were announced and have not ended
    ~Object() { if (handle) CloseHandle(handle); }
};
using Ref = std::shared_ptr<Object>;
static std::map<Word, Ref> objects;
static Ref find(Word number, Object::Kind kind)
{
    auto found = objects.find(number);
    if (found != objects.end() && found->second->kind == kind) return found->second;
    return SetLastError(ERROR_INVALID_HANDLE), nullptr;
}
struct Group { std::vector<std::weak_ptr<Object>> members; };
static std::map<Word, Group> groups;

// A callback environment is a record in the program's memory, which its own code fills in: version, pool, group, the group's callback, ...
static Ref make(Object::Kind kind, Word function, Word context, Word environment = 0)
{
    if (!function) return SetLastError(ERROR_INVALID_PARAMETER), nullptr;
    auto made = std::make_shared<Object>();
    made->kind = kind, made->number = next_number(), made->function = function, made->context = context;
    objects[made->number] = made;
    if (environment) {
        const Word group = word_at(environment + 2 * sizeof(Word));
        if (auto found = groups.find(group); group && found != groups.end()) {
            made->group = group, made->cleanup_cancel = word_at(environment + 3 * sizeof(Word));
            found->second.members.push_back(made);
        }
    }
    return made;
}
static bool rests(const Object &o) { return !o.waiting && !o.running; }
static void when_it_rests(const Ref &o)
{
    if (o->closed && rests(*o) && o->done) SetEvent(std::exchange(o->done, nullptr));
}
static void look_again();
static void queue_callback(const Ref &o, std::vector<Word> arguments)
{
    ++o->waiting;
    run_soon([o, arguments = std::move(arguments)] {
        if (!o->waiting) return; // cancelled
        --o->waiting, ++o->running;
        if (o->kind == Object::QUEUE_TIMER || o->kind == Object::REGISTERED_WAIT) call(o->function, arguments);
        else call_with_instance(o->function, arguments);
        --o->running;
        when_it_rests(o);
        if (o->set) look_again(); // its next turn waited for this one
    });
}
static void wait_for_callbacks(const Ref &o, bool cancel)
{
    if (cancel) o->waiting = 0;
    guest_wait([&] { return rests(*o); }, INFINITE, {"the thread pool's callbacks"});
}
static void close(Ref o) // no reference: the one in the map goes here
{
    o->closed = true, o->set = false;
    objects.erase(o->number);
    when_it_rests(o);
}

// -- The one that looks at the clock and at what others wait for ----------------------------------------------------------------

static bool changed, watches;
static bool busy(const Object &o) { return o.waiting || o.running; }
static void fire(const Ref &o, bool time_is_up)
{
    const Word number = o->number;
    switch (o->kind) {
    case Object::TIMER: queue_callback(o, {0, o->context, number}); break;
    case Object::WAIT: queue_callback(o, {0, o->context, number, time_is_up ? static_cast<Word>(WAIT_TIMEOUT) : static_cast<Word>(WAIT_OBJECT_0)}); break;
    case Object::REGISTERED_WAIT: queue_callback(o, {o->context, time_is_up}); break;
    case Object::CALLING_TIMER: {
        FILETIME now;
        GetSystemTimeAsFileTime(&now);
        ++o->waiting; // the thread may be long in coming; one call waits for it, however often the timer went off
        thread_call_later(o->thread, o->function, {o->context, static_cast<Word>(now.dwLowDateTime), static_cast<Word>(now.dwHighDateTime)}, [o](bool begins) {
            const bool still = !o->closed && o->waiting;
            if (still && begins) {
                o->waiting = 0;
                if (o->set) look_again();
            }
            return still;
        });
        break;
    }
    default: queue_callback(o, {o->context, 1}); break; // a queue's timer
    }
}
static bool can_fire(const Object &o) { return o.set && !o.closed && !(busy(o) && (o.periodic || o.kind == Object::REGISTERED_WAIT)); }
static void came(const Ref &o, bool time_is_up)
{
    const uint64_t now = GetTickCount64();
    if (o->kind == Object::REGISTERED_WAIT) {
        if (o->once) o->set = false;
        else o->due = now + o->period;
    } else if (o->periodic && time_is_up) o->due = std::max(o->due + o->period, now); // it is late: skip what it missed
    else o->set = false;
    fire(o, time_is_up);
}
static uint32_t watcher()
{
    for (;;) {
        changed = false;
        uint64_t first = UINT64_MAX;
        for (auto &[number, o] : objects) if (can_fire(*o) && o->limited) first = std::min(first, o->due);
        const uint64_t now = GetTickCount64();
        Ref ready;
        guest_wait([&] {
            if (changed) return true;
            for (auto &[number, o] : objects) {
                if (!o->handle || !can_fire(*o) || (o->kind != Object::WAIT && o->kind != Object::REGISTERED_WAIT)) continue;
                if (WaitForSingleObject(o->handle, 0) != WAIT_TIMEOUT) return ready = o, true;
            }
            return false;
        }, first == UINT64_MAX ? INFINITE : first <= now ? 0 : static_cast<uint32_t>(std::min<uint64_t>(first - now, 0x7fffffff)), {"a timer or an object of the thread pool"});
        if (ready) came(ready, false);
        std::vector<Ref> late;
        for (auto &[number, o] : objects) if (can_fire(*o) && o->limited && o->due <= GetTickCount64()) late.push_back(o);
        for (const Ref &o : late) came(o, true);
    }
}
static void look_again()
{
    changed = true;
    if (!std::exchange(watches, true)) guest_helper(watcher);
}
static uint64_t tick_of(int64_t due) // a FILETIME, or below zero from now on, in 100 nanoseconds
{
    int64_t wait = -due;
    if (due > 0) {
        FILETIME now;
        GetSystemTimeAsFileTime(&now);
        wait = due - static_cast<int64_t>(static_cast<uint64_t>(now.dwHighDateTime) << 32 | now.dwLowDateTime);
    }
    return GetTickCount64() + static_cast<uint64_t>(std::max<int64_t>(wait + 9999, 0) / 10000);
}

static HANDLE kept(Word number) // the program may close its own
{
    HANDLE copy = nullptr;
    return number && DuplicateHandle(GetCurrentProcess(), object(number), GetCurrentProcess(), &copy, 0, FALSE, DUPLICATE_SAME_ACCESS) ? copy : nullptr;
}

// -- Work ----------------------------------------------------------------------------------------------------------------------

static uint32_t QueueUserWorkItem(Word function, Word context, uint32_t)
{
    if (!function) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    return run_soon([=] { call(function, {context}); }), TRUE;
}
static uint32_t TrySubmitThreadpoolCallback(Word function, Word context, Word)
{
    if (!function) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    return run_soon([=] { call_with_instance(function, {0, context}); }), TRUE;
}
static Word number_or_none(const Ref &o) { return o ? o->number : 0; }
static Word CreateThreadpoolWork(Word function, Word context, Word environment) { return number_or_none(make(Object::WORK, function, context, environment)); }
static void SubmitThreadpoolWork(Word work) { if (const Ref o = find(work, Object::WORK)) queue_callback(o, {0, o->context, o->number}); }
template <Object::Kind K> static void wait_for(Word number, uint32_t cancel) { if (const Ref o = find(number, K)) wait_for_callbacks(o, cancel); }
template <Object::Kind K> static void close_one(Word number) { if (const Ref o = find(number, K)) close(o); }

// -- Timers and waits ------------------------------------------------------------------------------------------------------------

static Word CreateThreadpoolTimer(Word function, Word context, Word environment) { return number_or_none(make(Object::TIMER, function, context, environment)); }
static uint32_t SetThreadpoolTimerEx(Word timer, const int64_t *due, uint32_t period, uint32_t) // whether one that was set is not any more
{
    const Ref o = find(timer, Object::TIMER);
    if (!o) return FALSE;
    const bool before = o->set || o->waiting;
    if (!due) o->waiting = 0;
    o->set = o->limited = due != nullptr, o->period = period, o->periodic = period != 0;
    if (due) o->due = tick_of(*due);
    return look_again(), before;
}
static void SetThreadpoolTimer(Word timer, const int64_t *due, uint32_t period, uint32_t window) { SetThreadpoolTimerEx(timer, due, period, window); }
static uint32_t IsThreadpoolTimerSet(Word timer)
{
    const Ref o = find(timer, Object::TIMER);
    return o && o->set;
}
static Word CreateThreadpoolWait(Word function, Word context, Word environment) { return number_or_none(make(Object::WAIT, function, context, environment)); }
static uint32_t SetThreadpoolWaitEx(Word wait, Word handle, const int64_t *due, Word) // one call for each time that it is set
{
    const Ref o = find(wait, Object::WAIT);
    if (!o) return FALSE;
    const bool before = o->set;
    if (o->handle) CloseHandle(std::exchange(o->handle, nullptr));
    o->handle = kept(handle), o->set = o->handle != nullptr, o->limited = due != nullptr, o->due = due ? tick_of(*due) : 0;
    return look_again(), before;
}
static void SetThreadpoolWait(Word wait, Word handle, const int64_t *due) { SetThreadpoolWaitEx(wait, handle, due, 0); }

// -- The older ones ---------------------------------------------------------------------------------------------------------------

enum : uint32_t { ONLY_ONCE = 8 };      // WT_EXECUTEONLYONCE
static const Word AND_WAIT = ~Word(0);  // INVALID_HANDLE_VALUE as the event: come back when its callbacks have ended
static uint32_t leave(const Ref &o, Word done)
{
    o->waiting = 0;
    const bool runs = o->running;
    if (done && done != AND_WAIT) o->done = kept(done);
    close(o);
    look_again();
    if (done == AND_WAIT) return wait_for_callbacks(o, true), TRUE;
    return runs ? (SetLastError(IO_PENDING), FALSE) : TRUE;
}
static std::map<Word, bool> queues;
static Word CreateTimerQueue()
{
    const Word number = next_number();
    return queues[number] = true, number;
}
static uint32_t CreateTimerQueueTimer(Word *out, Word queue, Word function, Word context, uint32_t due, uint32_t period, uint32_t flags)
{
    if (!out || (queue && !queues.count(queue))) return SetLastError(out ? ERROR_INVALID_HANDLE : ERROR_INVALID_PARAMETER), FALSE;
    const Ref o = make(Object::QUEUE_TIMER, function, context);
    if (!o) return FALSE;
    o->queue = queue, o->due = GetTickCount64() + due, o->period = flags & ONLY_ONCE ? 0 : period, o->periodic = o->period != 0;
    o->set = due != INFINITE, o->limited = true, *out = o->number;
    return look_again(), TRUE;
}
static uint32_t ChangeTimerQueueTimer(Word, Word timer, uint32_t due, uint32_t period) // one that had its only turn stays as it is
{
    const Ref o = find(timer, Object::QUEUE_TIMER);
    if (!o) return FALSE;
    if (!o->set && !o->periodic && o->due <= GetTickCount64()) return TRUE;
    o->due = GetTickCount64() + due, o->period = period, o->periodic = period != 0, o->set = due != INFINITE;
    return look_again(), TRUE;
}
static uint32_t DeleteTimerQueueTimer(Word, Word timer, Word done)
{
    const Ref o = find(timer, Object::QUEUE_TIMER);
    return o ? leave(o, done) : FALSE;
}
static uint32_t DeleteTimerQueueEx(Word queue, Word done)
{
    if (!queues.erase(queue)) return SetLastError(ERROR_INVALID_HANDLE), FALSE;
    std::vector<Ref> all;
    for (auto &[number, o] : objects) if (o->kind == Object::QUEUE_TIMER && o->queue == queue) all.push_back(o);
    bool good = true;
    for (const Ref &o : all) good &= leave(o, done == AND_WAIT ? done : 0) != 0;
    if (done && done != AND_WAIT) SetEvent(object(done));
    return good ? TRUE : (SetLastError(IO_PENDING), FALSE);
}
static uint32_t DeleteTimerQueue(Word queue) { return DeleteTimerQueueEx(queue, 0); }

static uint32_t RegisterWaitForSingleObject(Word *out, Word handle, Word function, Word context, uint32_t limit, uint32_t flags)
{
    HANDLE own = kept(handle);
    if (!out || !own) return own && CloseHandle(own), SetLastError(out ? ERROR_INVALID_HANDLE : ERROR_INVALID_PARAMETER), FALSE;
    const Ref o = make(Object::REGISTERED_WAIT, function, context);
    if (!o) return CloseHandle(own), FALSE;
    o->handle = own, o->once = flags & ONLY_ONCE, o->limited = limit != INFINITE, o->period = limit, o->due = GetTickCount64() + limit;
    o->set = true, *out = o->number;
    return look_again(), TRUE;
}
static uint32_t UnregisterWaitEx(Word wait, Word done)
{
    const Ref o = find(wait, Object::REGISTERED_WAIT);
    return o ? leave(o, done) : FALSE;
}
static uint32_t UnregisterWait(Word wait) { return UnregisterWaitEx(wait, 0); }

// -- Files: a callback for each call with an OVERLAPPED that has ended --------------------------------------------------------------

struct Told { Word function; Ref o; }; // BindIoCompletionCallback has a function, CreateThreadpoolIo an object
static std::map<Word, Told> files;
static uint32_t BindIoCompletionCallback(Word file, Word function, uint32_t)
{
    if (!file || !function || files.count(file)) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    return files[file] = {function, nullptr}, TRUE;
}
static Word CreateThreadpoolIo(Word file, Word function, Word context, Word environment)
{
    if (!file || files.count(file)) return SetLastError(ERROR_INVALID_PARAMETER), 0;
    const Ref o = make(Object::FILES, function, context, environment);
    if (o) files[file] = {0, o};
    return number_or_none(o);
}
static void StartThreadpoolIo(Word io) { if (const Ref o = find(io, Object::FILES)) ++o->pending; }
static void CancelThreadpoolIo(Word io) { if (const Ref o = find(io, Object::FILES); o && o->pending) --o->pending; }
static void CloseThreadpoolIo(Word io)
{
    const Ref o = find(io, Object::FILES);
    if (!o) return;
    for (auto i = files.begin(); i != files.end();) i = i->second.o == o ? files.erase(i) : std::next(i);
    close(o);
}
// A call on a file has ended. False when the pool does not know the file.
static bool file_told(Word file, uint32_t error, uint32_t bytes, Word overlapped)
{
    auto found = files.find(file);
    if (found == files.end()) return false;
    const Told to = found->second;
    if (to.function) return run_soon([=] { call(to.function, {error, bytes, overlapped}); }), true;
    if (to.o->pending) --to.o->pending;
    return queue_callback(to.o, {0, to.o->context, overlapped, error, bytes, to.o->number}), true;
}

// -- What a callback may ask for as it returns ----------------------------------------------------------------------------------------

static void when_it_returns(Word instance, std::function<void()> what)
{
    if (auto found = instances.find(instance); found != instances.end()) found->second->after.push_back(std::move(what));
}
static void SetEventWhenCallbackReturns(Word instance, Word handle) { when_it_returns(instance, [=] { SetEvent(object(handle)); }); }
static void ReleaseSemaphoreWhenCallbackReturns(Word instance, Word handle, uint32_t count) { when_it_returns(instance, [=] { ReleaseSemaphore(object(handle), static_cast<LONG>(count), nullptr); }); }
static void ReleaseMutexWhenCallbackReturns(Word instance, Word handle) { when_it_returns(instance, [=] { ReleaseMutex(object(handle)); }); }
static void LeaveCriticalSectionWhenCallbackReturns(Word instance, Word lock) { when_it_returns(instance, [=] { leave_lock(lock); }); }
static void FreeLibraryWhenCallbackReturns(Word instance, Word module) { when_it_returns(instance, [=] { free_library(module); }); }
static uint32_t CallbackMayRunLong(Word) { return TRUE; } // there is always another thread
static void DisassociateCurrentThreadFromCallback(Word) {}

// -- Pools and groups --------------------------------------------------------------------------------------------------------------------

static Word CreateThreadpool(Word) { return next_number(); } // they all have the same threads
static uint32_t SetThreadpoolThreadMinimum(Word, uint32_t) { return TRUE; }
static void SetThreadpoolThreadMaximum(Word, uint32_t) {}
static void CloseThreadpool(Word) {}
static Word CreateThreadpoolCleanupGroup()
{
    const Word number = next_number();
    return groups[number] = {}, number;
}
static void CloseThreadpoolCleanupGroupMembers(Word group, uint32_t cancel, Word context)
{
    auto found = groups.find(group);
    if (found == groups.end()) return;
    for (const std::weak_ptr<Object> &one : std::exchange(found->second.members, {})) {
        const Ref o = one.lock();
        if (!o || o->closed) continue;
        const bool never_ran = cancel && (o->waiting || o->set || o->pending);
        if (cancel) o->set = false;
        wait_for_callbacks(o, cancel);
        for (auto i = files.begin(); i != files.end();) i = i->second.o == o ? files.erase(i) : std::next(i);
        close(o);
        if (never_ran && o->cleanup_cancel) call(o->cleanup_cancel, {o->context, context});
    }
    look_again();
}
static void CloseThreadpoolCleanupGroup(Word group) { groups.erase(group); }

// Each call with its name, for the tables of both sizes.
#define POOL_CALLS(X) X(QueueUserWorkItem) X(TrySubmitThreadpoolCallback) X(CreateThreadpoolWork) X(SubmitThreadpoolWork) X(CreateThreadpoolTimer) \
    X(SetThreadpoolTimer) X(SetThreadpoolTimerEx) X(IsThreadpoolTimerSet) X(CreateThreadpoolWait) X(SetThreadpoolWait) X(SetThreadpoolWaitEx) X(CreateTimerQueue) \
    X(CreateTimerQueueTimer) X(ChangeTimerQueueTimer) X(DeleteTimerQueueTimer) X(DeleteTimerQueueEx) X(DeleteTimerQueue) X(RegisterWaitForSingleObject) \
    X(UnregisterWaitEx) X(UnregisterWait) X(BindIoCompletionCallback) X(CreateThreadpoolIo) X(StartThreadpoolIo) X(CancelThreadpoolIo) X(CloseThreadpoolIo) \
    X(SetEventWhenCallbackReturns) X(ReleaseSemaphoreWhenCallbackReturns) X(ReleaseMutexWhenCallbackReturns) X(LeaveCriticalSectionWhenCallbackReturns) \
    X(FreeLibraryWhenCallbackReturns) X(CallbackMayRunLong) X(DisassociateCurrentThreadFromCallback) X(CreateThreadpool) X(SetThreadpoolThreadMinimum) \
    X(SetThreadpoolThreadMaximum) X(CloseThreadpool) X(CreateThreadpoolCleanupGroup) X(CloseThreadpoolCleanupGroupMembers) X(CloseThreadpoolCleanupGroup)
#define POOL_CALLS_BY_KIND(X) X("WaitForThreadpoolWorkCallbacks", wait_for<pool::Object::WORK>) X("WaitForThreadpoolTimerCallbacks", wait_for<pool::Object::TIMER>) \
    X("WaitForThreadpoolWaitCallbacks", wait_for<pool::Object::WAIT>) X("WaitForThreadpoolIoCallbacks", wait_for<pool::Object::FILES>) X("CloseThreadpoolWork", close_one<pool::Object::WORK>) \
    X("CloseThreadpoolTimer", close_one<pool::Object::TIMER>) X("CloseThreadpoolWait", close_one<pool::Object::WAIT>)

} // namespace pool
#endif
