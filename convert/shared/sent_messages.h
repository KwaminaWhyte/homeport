// Messages that one thread of the program sends to a window of another. As on Windows, the window's thread handles them the next
// time it looks for messages, or while it waits for an answer to one of its own, and the sender waits until then. Only what the
// program sends itself: the kit's own messages about input come from whichever thread asks for messages first, and go straight on.
#ifndef CONVERT_SENT_MESSAGES_H
#define CONVERT_SENT_MESSAGES_H

#include <windows.h>

#include <functional>

enum : uint32_t { SMTO_BLOCKS = 1 };

// False when the thread is gone or the time is over. `blocks`: this thread handles nothing itself meanwhile. turns.h
bool thread_handles(DWORD thread, std::function<LRESULT()> handle, LRESULT *result, uint32_t milliseconds, bool blocks);
void thread_handles_later(DWORD thread, std::function<LRESULT()> handle); // nobody waits for it
bool thread_replies(LRESULT result); // ReplyMessage: false when it handles no message of another thread
bool thread_was_sent(bool *replied); // InSendMessageEx

inline DWORD other_thread_of(HWND hwnd) // 0: the window is this thread's own, or no window
{
    const DWORD thread = GetWindowThreadProcessId(hwnd, nullptr);
    return thread == GetCurrentThreadId() ? 0 : thread;
}
// `call` must hold copies of what it needs, as the sender may have given up by then.
template <class Call> std::function<LRESULT()> while_there(HWND hwnd, Call call)
{
    return [=]() -> LRESULT { return IsWindow(hwnd) ? static_cast<LRESULT>(call()) : 0; };
}
template <class Call> LRESULT at_its_thread(HWND hwnd, Call call)
{
    const DWORD thread = other_thread_of(hwnd);
    if (!thread) return static_cast<LRESULT>(call());
    LRESULT result = 0;
    thread_handles(thread, while_there(hwnd, call), &result, INFINITE, false);
    return result;
}
template <class Call> BOOL in_time_at_its_thread(HWND hwnd, uint32_t flags, uint32_t milliseconds, LRESULT *result, Call call)
{
    const DWORD thread = other_thread_of(hwnd);
    if (!thread) return *result = static_cast<LRESULT>(call()), TRUE;
    if (thread_handles(thread, while_there(hwnd, call), result, milliseconds, flags & SMTO_BLOCKS)) return TRUE;
    return SetLastError(ERROR_TIMEOUT), FALSE;
}
template <class Call> void later_at_its_thread(HWND hwnd, Call call)
{
    if (const DWORD thread = other_thread_of(hwnd)) thread_handles_later(thread, while_there(hwnd, call));
    else call();
}

#endif
