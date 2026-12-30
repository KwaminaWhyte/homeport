// The language that a program finds, without a code page of its own: the one of who uses the Mac. The test starts it for two users.
// pages.cpp has the other half: a program with its own page finds the language of that page, whoever uses it.
#include "report.h"
API unsigned short __stdcall GetSystemDefaultLangID();
API unsigned short __stdcall GetUserDefaultLangID();
API u32 __stdcall GetUserDefaultLCID();
API u32 __stdcall GetThreadLocale();
API u32 __stdcall GetACP();
API int __stdcall GetSystemMetrics(int);

extern "C" void start()
{
    const u32 language = GetUserDefaultLangID();
    say("one language everywhere", GetThreadLocale() == language && GetUserDefaultLCID() == language && GetSystemDefaultLangID() == language);
    say("letters of one byte, in page 1252", GetACP() == 1252 && !GetSystemMetrics(42));
    say_number("the user's language: ", language);
    ExitProcess(failures);
}
