// What happens to a window is told to the thread that made it, also while another thread waits in GetMessage, as the sound
// thread of OpenAL Soft does. Include report.h first. Runs with --focus, --size and --press, see CMakeLists.txt.
#pragma once
#include "sent.h"

namespace window_thread {

using namespace sent;
extern "C" {
#ifdef _WIN64
API int __stdcall PostThreadMessageA(u32, u32, Word, Long);
#endif
}
enum : u32 { SIZE = 5, ACTIVATE = 6, KEY_DOWN = 0x100, RESIZABLE = 0x10cf0000, ENOUGH = 20 };

static u32 elsewhere, sized, activated, keys, sounds;
static bool watching;
static Long __stdcall look(HANDLE window, u32 message, Word w, Long l)
{
    if (watching) elsewhere += GetCurrentThreadId() != main_thread, sized += message == SIZE, activated += message == ACTIVATE, keys += message == KEY_DOWN;
    return DefWindowProcA(window, message, w, l);
}
static u32 __stdcall sound(void *)
{
    Message message;
    while (GetMessageA(&message, nullptr, 0, 0) > 0 && message.message != LEAVE) sounds += message.message == PLAIN && !message.window;
    return 0;
}
static u32 run()
{
    const Class kind = {0, look, 0, 0, nullptr, nullptr, nullptr, nullptr, nullptr, "KitWindowThread"};
    RegisterClassA(&kind);
    main_thread = GetCurrentThreadId();
    HANDLE window = CreateWindowExA(0, "KitWindowThread", "", RESIZABLE, 0, 0, 320, 240, nullptr, nullptr, nullptr, nullptr);
    Message message;
    while (PeekMessageA(&message, nullptr, 0, 0, 1)) DispatchMessageA(&message);
    watching = true;
    u32 other = 0;
    HANDLE thread = CreateThread(nullptr, 0, sound, nullptr, 0, &other);
    for (u32 i = 0; i < ENOUGH; ++i) {
        Sleep(50); // the other thread waits for a message of its own in the meantime
        PostThreadMessageA(other, PLAIN, 0, 0);
        while (PeekMessageA(&message, nullptr, 0, 0, 1)) DispatchMessageA(&message);
    }
    PostThreadMessageA(other, LEAVE, 0, 0);
    WaitForSingleObject(thread, sent::FOREVER), CloseHandle(thread);
    watching = false;
    say("the window heard of its size, its place in front and a key", sized && activated && keys);
    say("always on the thread that made it", !elsewhere);
    say("and the other thread got its own messages", sounds == ENOUGH);
    DestroyWindow(window);
    return failures;
}
}
