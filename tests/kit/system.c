/* ProcessIdToSessionId, thread error mode and random bytes, as DXVK and Unity's managed code ask the kit. */
#include <windows.h>

#include <stdio.h>

static int failures;
static void check(const char *what, int ok)
{
    printf("%-7s %s\n", ok ? "ok" : "FAILED", what);
    failures += !ok;
}

int main(void)
{
    DWORD session = 0;
    check("ProcessIdToSessionId gives the interactive session", ProcessIdToSessionId(GetCurrentProcessId(), &session) && session == 1);
    check("ProcessIdToSessionId needs a place for the answer", !ProcessIdToSessionId(GetCurrentProcessId(), NULL));
    DWORD before = 0x1234;
    check("SetThreadErrorMode takes the old mode", SetThreadErrorMode(SEM_FAILCRITICALERRORS, &before) && before == 0);
    check("GetThreadErrorMode is plain", GetThreadErrorMode() == 0);
    unsigned char bytes[16] = {0};
    check("BCryptGenRandom succeeds", BCryptGenRandom(NULL, bytes, (ULONG)sizeof bytes, 0) == 0);
    int any = 0;
    for (size_t i = 0; i < sizeof bytes; ++i) any |= bytes[i] != 0;
    check("BCryptGenRandom fills its buffer", any);
    return failures;
}
