// For sockets.cpp and the 64-bit net.cpp, which define Bytes, a size and a place, and CALLED, how Windows calls a routine.
// Routines that the network calls when it is done with something, while their thread waits and lets itself be interrupted.
static struct { u32 error, bytes; Overlapped *which; int calls; } told;
static void CALLED routine(u32 error, u32 bytes, Overlapped *which, u32) { told = {error, bytes, which, told.calls + 1}; }
static void routines()
{
    enum : u32 { INTERRUPTED = 0xc0 };
    Sock one, two;
    pair(one, two);
    char text[16] = {};
    Bytes in = {sizeof text, text}, out = {3, (char *)"abc"};
    Overlapped o = {};
    o.event = (HANDLE)0x1234; // with a routine it is the program's own
    u32 moved = 0, flags = 0;
    say("a receive with a routine", WSARecv(two, &in, 1, &moved, &flags, &o, routine) == -1 && WSAGetLastError() == 997);
    send(one, "called", 6, 0);
    Sleep(50);
    say("which is not called before the thread waits for it", !told.calls);
    say("and then is", SleepEx(5000, 1) == INTERRUPTED && told.calls == 1 && !told.error && told.bytes == 6 && told.which == &o && o.event == (HANDLE)0x1234 && same(text, "called", 6));
    HANDLE event = WSACreateEvent();
    say("a send has one too", WSASend(one, &out, 1, &moved, 0, &o, routine) == 0 && moved == 3 && told.calls == 1);
    say("other waits hear nothing of it", WaitForSingleObject(event, 20) == 0x102 && WSAWaitForMultipleEvents(1, &event, 0, 20, 0) == 0x102 && told.calls == 1);
    say("a wait for the network does", WSAWaitForMultipleEvents(1, &event, 0, 5000, 1) == INTERRUPTED && told.calls == 2 && told.bytes == 3);
    recv(two, text, 1, 2); // MSG_PEEK: it has arrived
    say("a receive that ends at once", WSARecv(two, &in, 1, &moved, &flags, &o, routine) == 0 && moved == 3 && WaitForSingleObjectEx(event, 5000, 1) == INTERRUPTED && told.calls == 3);
    WSARecv(two, &in, 1, &moved, &flags, &o, routine);
    send(one, "again", 5, 0);
    say("a wait for several things", WaitForMultipleObjectsEx(1, &event, 1, 5000, 1) == INTERRUPTED && told.calls == 4 && told.bytes == 5);
    say("nothing is left", SleepEx(0, 1) == 0 && WaitForSingleObjectEx(event, 0, 1) == 0x102 && told.calls == 4);
    WSARecv(two, &in, 1, &moved, &flags, &o, routine);
    closesocket(two);
    say("a socket that is closed says so", SleepEx(5000, 1) == INTERRUPTED && told.calls == 5 && told.error == 995 && !told.bytes);
    closesocket(one), WSACloseEvent(event);
}
