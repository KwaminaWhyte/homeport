// A runtime beside the program, such as Mono in a Unity game, stops its own threads wherever they are while the program looks at
// their objects. The program can still wait for one of its other threads then. frozen_host.cpp is that runtime.
#include "../windows/report.h"

static const auto begin = (void (*)(void (*)()))0x7ff500000000;  // calls the function again and again, from a thread of its own
static const auto stop = (void (*)())0x7ff500000010;
static const auto go_on = (void (*)())0x7ff500000020;

static HANDLE work, done;
static volatile u32 calls, ends;
static void called() { ++calls; }
static u32 __stdcall works(void *)
{
    while (WaitForSingleObject(work, FOREVER) == 0 && !ends) Sleep(0), SetEvent(done);
    return 0;
}

extern "C" void __stdcall start()
{
    work = CreateEventA(0, 0, 0, 0), done = CreateEventA(0, 0, 0, 0);
    HANDLE worker = CreateThread(0, 0, works, 0, 0, 0);
    begin(called);
    while (!calls) Sleep(1);
    say("a thread of the other runtime calls the program", true);
    bool all = true, quiet = true;
    for (int i = 0; i < 300; ++i) {
        stop();
        const u32 before = calls;
        SetEvent(work);
        all &= WaitForSingleObject(done, 5000) == 0;
        if (i % 10 == 0) Sleep(1);
        quiet &= calls == before;
        go_on();
    }
    say("while it is stopped, the program's own threads still wait for each other", all);
    say("and it calls nothing meanwhile", quiet);
    const u32 before = calls;
    for (int i = 0; i < 2000 && calls == before; ++i) Sleep(1);
    say("it goes on afterwards", calls != before);
    ends = 1, SetEvent(work);
    say("the worker ends", WaitForSingleObject(worker, 5000) == 0);
    ExitProcess(failures);
}
