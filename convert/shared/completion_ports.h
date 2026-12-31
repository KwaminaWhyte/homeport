// How a program hears that a call on a file or a socket has ended, for both sizes: by a completion port, where its threads wait for what
// files, sockets and other threads have finished; by the thread pool; or by a call to the thread that asked, when that waits and lets
// itself be interrupted. That is how a waitable timer calls too. Include thread_pool.h first; besides what that needs, this one takes:
//   number(handle)                                          what the program knows a handle by
//   move_file(file, data, size, writes, at, &moved)         ReadFile and WriteFile from the place that the OVERLAPPED `at` names
#ifndef CONVERT_COMPLETION_PORTS_H
#define CONVERT_COMPLETION_PORTS_H

namespace pool {

struct Finished { Word key, overlapped; uint32_t bytes, error; };
struct Entry { Word key, overlapped, status; uint32_t bytes; }; // OVERLAPPED_ENTRY
static_assert(sizeof(Entry) == (sizeof(Word) == 8 ? 32 : 16), "OVERLAPPED_ENTRY");
struct Port { std::deque<Finished> done; bool closed = false; };
struct Joined { std::shared_ptr<Port> port; Word key; };
static std::map<Word, std::shared_ptr<Port>> ports;
static std::map<Word, Joined> joined; // files and sockets

static std::shared_ptr<Port> port_of(Word handle)
{
    auto found = ports.find(handle);
    return found == ports.end() ? SetLastError(ERROR_INVALID_HANDLE), nullptr : found->second;
}
static Word CreateIoCompletionPort(Word file, Word port, Word key, uint32_t)
{
    if (!port) port = number(CreateEventA(nullptr, TRUE, FALSE, nullptr)), ports[port] = std::make_shared<Port>(); // the kit's object lends its handle
    auto found = port_of(port);
    if (!found) return 0;
    if (file != AND_WAIT) { // INVALID_HANDLE_VALUE: only a new port
        if (joined.count(file) || files.count(file)) return SetLastError(ERROR_INVALID_PARAMETER), 0;
        joined[file] = {found, key};
    }
    return port;
}
static uint32_t PostQueuedCompletionStatus(Word handle, uint32_t bytes, Word key, Word overlapped)
{
    auto port = port_of(handle);
    if (port) port->done.push_back({key, overlapped, bytes, 0});
    return port != nullptr;
}
static bool wait_at(const std::shared_ptr<Port> &port, uint32_t milliseconds, bool alertable = false)
{
    if (alertable && thread_calls_run()) return SetLastError(WAIT_IO_COMPLETION), false;
    bool called = false;
    guest_wait([&, asks = thread_is_called()] { return port->closed || !port->done.empty() || (alertable && (called = asks())); }, milliseconds, {"a completion port"});
    if (!port->done.empty()) return true;
    if (called) return thread_calls_run(), SetLastError(WAIT_IO_COMPLETION), false;
    return SetLastError(port->closed ? 735 /* ERROR_ABANDONED_WAIT_0 */ : WAIT_TIMEOUT), false;
}
static uint32_t GetQueuedCompletionStatus(Word handle, uint32_t *bytes, Word *key, Word *overlapped, uint32_t milliseconds)
{
    auto port = port_of(handle);
    if (overlapped) *overlapped = 0;
    if (!port || !wait_at(port, milliseconds)) return FALSE;
    const Finished one = port->done.front();
    port->done.pop_front();
    if (bytes) *bytes = one.bytes;
    if (key) *key = one.key;
    if (overlapped) *overlapped = one.overlapped;
    if (one.error) SetLastError(one.error);
    return !one.error;
}
static uint32_t GetQueuedCompletionStatusEx(Word handle, Entry *out, uint32_t room, uint32_t *count, uint32_t milliseconds, uint32_t alertable)
{
    auto port = port_of(handle);
    if (!out || !room || !count) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    *count = 0;
    if (!port || !wait_at(port, milliseconds, alertable)) return FALSE;
    while (*count < room && !port->done.empty()) {
        const Finished one = port->done.front();
        port->done.pop_front();
        out[(*count)++] = {one.key, one.overlapped, 0, one.bytes}; // an error stands in the OVERLAPPED
    }
    return TRUE;
}
static uint32_t SetFileCompletionNotificationModes(Word file, uint32_t) { return joined.count(file) ? (SetLastError(ERROR_NOT_SUPPORTED), FALSE) : TRUE; }

// A call with an OVERLAPPED has ended, and whoever waits for calls on this file or socket hears of it.
static void io_told(Word file, uint32_t error, uint32_t bytes, Word overlapped)
{
    if (auto found = joined.find(file); found != joined.end()) found->second.port->done.push_back({found->second.key, overlapped, bytes, error});
    else file_told(file, error, bytes, overlapped);
}
static std::map<HANDLE, Word> timer_calls; // the pool's objects that belong to a timer
static void forget_timer_call(HANDLE timer)
{
    auto found = timer_calls.find(timer);
    if (found == timer_calls.end()) return;
    if (auto o = objects.find(found->second); o != objects.end()) close(o->second);
    timer_calls.erase(found);
}
static void io_closed(Word handle)
{
    if (!timer_calls.empty()) forget_timer_call(object(handle));
    if (ports.empty() && joined.empty() && files.empty()) return;
    if (auto found = ports.find(handle); found != ports.end()) found->second->closed = true, ports.erase(found);
    joined.erase(handle), files.erase(handle);
}

// The routine hears of the end in its own thread. The event in the OVERLAPPED is the program's own here, and nobody sets it.
template <bool Writes> static uint32_t move_and_call(Word file, Word data, uint32_t size, Word overlapped, Word routine)
{
    if (!overlapped || !routine) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    DWORD moved = 0;
    if (!move_file(file, data, size, Writes, overlapped, &moved)) return FALSE;
    return thread_call_later(GetCurrentThreadId(), routine, {0, moved, overlapped}), SetLastError(0), TRUE;
}

// -- Waitable timers with a routine: it runs in the thread that set the timer -----------------------------------------------------------

static uint32_t SetWaitableTimer(Word handle, const int64_t *due, int32_t period, Word routine, Word context, uint32_t)
{
    HANDLE timer = object(handle);
    LARGE_INTEGER when = {};
    if (due) when.QuadPart = *due;
    if (!::SetWaitableTimer(timer, due ? &when : nullptr, period, nullptr, nullptr, FALSE)) return FALSE;
    forget_timer_call(timer);
    if (!routine) return TRUE;
    const Ref o = make(Object::CALLING_TIMER, routine, context);
    o->thread = GetCurrentThreadId(), o->due = tick_of(*due), o->period = static_cast<uint32_t>(period), o->periodic = period > 0, o->set = o->limited = true;
    timer_calls[timer] = o->number;
    return look_again(), TRUE;
}
static uint32_t SetWaitableTimerEx(Word handle, const int64_t *due, int32_t period, Word routine, Word context, Word, uint32_t)
    { return SetWaitableTimer(handle, due, period, routine, context, FALSE); }
static uint32_t CancelWaitableTimer(Word handle)
{
    if (!::CancelWaitableTimer(object(handle))) return FALSE;
    return forget_timer_call(object(handle)), TRUE;
}

#define COMPLETION_CALLS(X) X(CreateIoCompletionPort) X(PostQueuedCompletionStatus) X(GetQueuedCompletionStatus) X(GetQueuedCompletionStatusEx) \
    X(SetFileCompletionNotificationModes) X(SetWaitableTimer) X(SetWaitableTimerEx) X(CancelWaitableTimer)
#define COMPLETION_CALLS_BY_KIND(X) X("ReadFileEx", move_and_call<false>) X("WriteFileEx", move_and_call<true>)

} // namespace pool
#endif
