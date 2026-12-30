// The C libraries of Visual C++ 2005 to 2013, for 64-bit programs. And swprintf, which takes no room in all of them.
#include "report.h"
#include "../windows/library_versions.h"

API int swprintf(wchar_t *, const wchar_t *, ...);

extern "C" void start()
{
    versions();
    wchar_t wide[20];
    say("swprintf", swprintf(wide, L"%d/%s", 6, L"7") == 3 && same(wide, L"6/7"));
    ExitProcess(failures);
}
