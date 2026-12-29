// How the test programs tell what they found. Their exit code is the number of failures.
#pragma once
#include "tiny_windows.h"

static u32 failures;
static void say(const char *what, bool ok)
{
    OutputDebugStringA(ok ? "ok      " : "FAILED  ");
    OutputDebugStringA(what);
    OutputDebugStringA("\n");
    failures += !ok;
}
static void say_number(const char *what, u64 value)
{
    char text[20] = "0x0000000000000000\n";
    for (int i = 0; i < 16; ++i) text[17 - i] = "0123456789abcdef"[value >> 4 * i & 15];
    OutputDebugStringA(what);
    OutputDebugStringA(text);
}
