// Messages that one thread sends to a window of another. That window's thread handles them, when it looks for messages.
// Include report.h first.
#pragma once

namespace sent {

using Word = decltype(sizeof 0);
#ifdef _WIN64
using Long = long long;
struct Message { HANDLE window; u32 message; Word w; Long l; u32 time; int x, y; };
#else
using Long = long;
using ::Message;
#endif
typedef Long(__stdcall *Procedure)(HANDLE, u32, Word, Long);
struct Class { u32 style; Procedure procedure; int class_extra, window_extra; HANDLE module, icon, cursor, brush; const char *menu, *name; };
enum : u32 { FOREVER = ~0u, ADD = 0x400, WHO, REPLY, ASK_BACK, PLAIN, LEAVE, TEXT = 0x000c, TOO_LATE = 1460 };

extern "C" {
API HANDLE __stdcall CreateThread(void *, Word, u32(__stdcall *)(void *), void *, u32, u32 *);
API u32 __stdcall WaitForSingleObject(HANDLE, u32);
API u32 __stdcall GetCurrentThreadId();
API unsigned short __stdcall RegisterClassA(const Class *);
API HANDLE __stdcall CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API int __stdcall DestroyWindow(HANDLE);
API Long __stdcall DefWindowProcA(HANDLE, u32, Word, Long);
API int __stdcall GetMessageA(Message *, HANDLE, u32, u32);
API int __stdcall PeekMessageA(Message *, HANDLE, u32, u32, u32);
API Long __stdcall DispatchMessageA(const void *);
API int __stdcall PostMessageA(HANDLE, u32, Word, Long);
API Long __stdcall SendMessageA(HANDLE, u32, Word, Long);
API Long __stdcall SendMessageW(HANDLE, u32, Word, Long);
API int __stdcall SendNotifyMessageA(HANDLE, u32, Word, Long);
API Long __stdcall SendMessageTimeoutA(HANDLE, u32, Word, Long, u32, u32, Word *);
API int __stdcall SetWindowTextA(HANDLE, const char *);
API int __stdcall ReplyMessage(Long);
API int __stdcall InSendMessage();
API u32 __stdcall InSendMessageEx(void *);
}

static HANDLE mine, theirs;
static u32 main_thread, handled_by, handled, in_send, replied_send;
static bool sender_went_on, reply_first;
static char title[32];
static Long __stdcall procedure(HANDLE window, u32 message, Word w, Long l)
{
    switch (message) {
        case ADD: return handled_by = GetCurrentThreadId(), in_send = InSendMessage(), ++handled, *(int *)l += (int)w, 77;
        case WHO: return (Long)GetCurrentThreadId();
        case PLAIN: return handled_by = GetCurrentThreadId(), ++handled, 5;
        case REPLY:
            ReplyMessage(9), replied_send = InSendMessageEx(nullptr);
            for (int i = 0; i < 200 && !sender_went_on; ++i) Sleep(1);
            return reply_first = sender_went_on, 10;
        case ASK_BACK: return SendMessageA(theirs, WHO, 0, 0);
        case TEXT: {
            const char *text = (const char *)l;
            u32 size = 0;
            for (; text[size] && size < 31; ++size) title[size] = text[size];
            return title[size] = 0, handled_by = GetCurrentThreadId(), 1;
        }
        case LEAVE: return PostMessageA(mine, LEAVE, 0, 0), 0;
        default: return DefWindowProcA(window, message, w, l);
    }
}
static bool same(const char *a, const char *b)
{
    while (*a && *a == *b) ++a, ++b;
    return *a == *b;
}

static u32 __stdcall sender(void *)
{
    int number = 4;
    say("the window's thread handles what another one sends", SendMessageA(mine, ADD, 3, (Long)&number) == 77 && number == 7 && handled == 1 && handled_by == main_thread && in_send == 1);
    say("a wide text", SendMessageW(mine, TEXT, 0, (Long)L"wide text") == 1 && same(title, "wide text") && handled_by == main_thread);
    handled_by = 0;
    say("SetWindowText too", SetWindowTextA(mine, "a title") && same(title, "a title") && handled_by == main_thread);
    const Long answer = SendMessageA(mine, REPLY, 0, 0);
    sender_went_on = true;
    say("ReplyMessage lets the sender go on", answer == 9 && replied_send == 9);
    theirs = CreateWindowExA(0, "KitSent", "", 0, 0, 0, 40, 30, nullptr, nullptr, nullptr, nullptr);
    say("the sender handles messages while it waits", SendMessageA(mine, ASK_BACK, 0, 0) == (Long)GetCurrentThreadId());
    DestroyWindow(theirs);
    SendMessageA(mine, LEAVE, 0, 0);
    return 0;
}
static u32 __stdcall late_sender(void *) // the main thread sleeps
{
    Word result = 3;
    SetLastError(0);
    say("SendMessageTimeout gives up", !SendMessageTimeoutA(mine, PLAIN, 0, 0, 0, 30, &result) && GetLastError() == TOO_LATE && result == 3 && !handled);
    say("SendNotifyMessage does not wait", SendNotifyMessageA(mine, PLAIN, 0, 0) && !handled);
    return 0;
}
static u32 __stdcall short_owner(void *)
{
    theirs = CreateWindowExA(0, "KitSent", "", 0, 0, 0, 40, 30, nullptr, nullptr, nullptr, nullptr);
    while (!in_send) Sleep(1);
    Sleep(20);
    return 0; // without a look at its messages
}

static u32 __stdcall never_looks(void *)
{
    theirs = CreateWindowExA(0, "KitSent", "", 0, 0, 0, 40, 30, nullptr, nullptr, nullptr, nullptr);
    while (!in_send) Sleep(1);
    return 0;
}
static void queues()
{
    Message message;
    theirs = nullptr, in_send = 0;
    HANDLE thread = CreateThread(nullptr, 0, never_looks, nullptr, 0, nullptr);
    while (!theirs) Sleep(1);
    int there = 0;
    for (int i = 0; i < 10005; ++i) there += PostMessageA(theirs, PLAIN, 0, 0) != 0;
    say("a queue takes 10,000 messages", there == 10000 && GetLastError() == 1816 /* ERROR_NOT_ENOUGH_QUOTA */);
    say("and leaves the other threads theirs", PostMessageA(mine, PLAIN, 6, 0) && PeekMessageA(&message, mine, PLAIN, PLAIN, 1) && message.window == mine && !PeekMessageA(&message, nullptr, PLAIN, PLAIN, 0));
    in_send = 1;
    WaitForSingleObject(thread, FOREVER), CloseHandle(thread);
    HANDLE short_one = CreateWindowExA(0, "KitSent", "", 0, 0, 0, 40, 30, nullptr, nullptr, nullptr, nullptr);
    PostMessageA(short_one, PLAIN, 1, 0), PostMessageA(mine, PLAIN, 2, 0);
    DestroyWindow(short_one);
    say("what waits for a window goes with it", PeekMessageA(&message, nullptr, PLAIN, PLAIN, 1) && message.window == mine && !PeekMessageA(&message, nullptr, PLAIN, PLAIN, 0));
}

static u32 all()
{
    const Class kind = {0, procedure, 0, 0, nullptr, nullptr, nullptr, nullptr, nullptr, "KitSent"};
    RegisterClassA(&kind);
    main_thread = GetCurrentThreadId();
    mine = CreateWindowExA(0, "KitSent", "", 0, 0, 0, 60, 40, nullptr, nullptr, nullptr, nullptr);
    HANDLE thread = CreateThread(nullptr, 0, sender, nullptr, 0, nullptr);
    Message message;
    while (GetMessageA(&message, nullptr, 0, 0) > 0 && message.message != LEAVE) DispatchMessageA(&message);
    WaitForSingleObject(thread, FOREVER), CloseHandle(thread);
    say("and goes on before the handling is over", reply_first);

    int number = 1;
    say("to a window of its own", SendMessageA(mine, ADD, 1, (Long)&number) == 77 && number == 2 && !in_send && !InSendMessage() && !ReplyMessage(1));
    handled = 0;
    thread = CreateThread(nullptr, 0, late_sender, nullptr, 0, nullptr);
    WaitForSingleObject(thread, FOREVER), CloseHandle(thread);
    const bool not_yet = !handled;
    PeekMessageA(&message, mine, LEAVE, LEAVE, 0); // whatever kind it asks for
    say("PeekMessage handles what was sent, and not what was given up", not_yet && handled == 1 && handled_by == main_thread);

    theirs = nullptr, in_send = 0;
    thread = CreateThread(nullptr, 0, short_owner, nullptr, 0, nullptr);
    while (!theirs) Sleep(1);
    in_send = 1, handled = 0;
    say("to a thread that ends", SendMessageA(theirs, PLAIN, 0, 0) == 0 && !handled);
    WaitForSingleObject(thread, FOREVER), CloseHandle(thread);
    queues();
    DestroyWindow(mine);
    return failures;
}

} // namespace sent
