// WinINet, as on a PC without a connection: an address can be taken apart, and nothing can be fetched.
#include "bridge_absent.h"

#include <wininet.h>

namespace {

const char *const OFFLINE = "there is no internet connection";

// The parts of an address. A part that the program gives no room for is pointed at in the address itself.
void bridge_InternetCrackUrlA(Cpu *c)
{
    enum : uint32_t { SIZE_ = 60 };
    uint32_t url = argument(c, 0), io = argument(c, 3);
    if (!url || !io || M32(io) != SIZE_) return SetLastError(ERROR_INVALID_PARAMETER), finish(c, 0, 4);
    URL_COMPONENTSA parts = {};
    parts.dwStructSize = sizeof parts;
    struct { uint32_t at; LPSTR *text; DWORD *size; } fields[] = {{4, &parts.lpszScheme, &parts.dwSchemeLength}, {16, &parts.lpszHostName, &parts.dwHostNameLength}, {28, &parts.lpszUserName, &parts.dwUserNameLength},
        {36, &parts.lpszPassword, &parts.dwPasswordLength}, {44, &parts.lpszUrlPath, &parts.dwUrlPathLength}, {52, &parts.lpszExtraInfo, &parts.dwExtraInfoLength}};
    for (auto &f : fields) *f.text = M32(io + f.at) ? pointer<char>(M32(io + f.at)) : nullptr, *f.size = M32(io + f.at + 4);
    BOOL good = InternetCrackUrlA(pointer<char>(url), argument(c, 1), argument(c, 2), &parts);
    for (auto &f : fields) M32(io + f.at) = *f.text ? guest_address(*f.text) : 0, M32(io + f.at + 4) = *f.size;
    if (good) M32(io + 12) = static_cast<uint32_t>(parts.nScheme), M16(io + 24) = parts.nPort;
    finish(c, static_cast<uint32_t>(good), 4);
}
DWORD *number_at(uint32_t address) { return address ? pointer<DWORD>(address) : nullptr; }
void bridge_InternetQueryDataAvailable(Cpu *c) { finish(c, static_cast<uint32_t>(InternetQueryDataAvailable(object_or_number(argument(c, 0)), number_at(argument(c, 1)), argument(c, 2), argument(c, 3))), 4); }
void bridge_InternetReadFile(Cpu *c) { finish(c, static_cast<uint32_t>(InternetReadFile(object_or_number(argument(c, 0)), pointer(argument(c, 1)), argument(c, 2), number_at(argument(c, 3)))), 4); }
void bridge_InternetGetLastResponseInfoA(Cpu *c) { finish(c, static_cast<uint32_t>(InternetGetLastResponseInfoA(number_at(argument(c, 0)), pointer<char>(argument(c, 1)), number_at(argument(c, 2)))), 3); }
void bridge_InternetCanonicalizeUrlA(Cpu *c)
{
    finish(c, static_cast<uint32_t>(InternetCanonicalizeUrlA(pointer<char>(argument(c, 0)), pointer<char>(argument(c, 1)), number_at(argument(c, 2)), argument(c, 3))), 4);
}
void bridge_InternetSetStatusCallback(Cpu *c) // there will be nothing to tell it
{
    static uint32_t now;
    uint32_t before = now;
    now = argument(c, 1);
    finish(c, before, 2);
}

} // namespace

BRIDGE_TABLE(guest_bridge_internet) {
    CALL(InternetOpenA), CALL(InternetConnectA), CALL(InternetOpenUrlA), CALL(InternetCloseHandle), OWN(InternetQueryDataAvailable), OWN(InternetReadFile), OWN(InternetGetLastResponseInfoA),
    CALL(FtpOpenFileA), CALL(FtpSetCurrentDirectoryA), CALL(FtpGetFileSize), CALL(InternetWriteFile), BUFFERS(InternetSetOptionA, 4), BUFFERS(InternetQueryOptionA, 4), OWN(InternetSetStatusCallback),
    CALL(InternetGetConnectedState), OWN(InternetCrackUrlA), OWN(InternetCanonicalizeUrlA), ABSENT(HttpOpenRequestA, 8, 0, ERROR_INTERNET_DISCONNECTED, OFFLINE), CALL(HttpAddRequestHeadersA), BUFFERS(HttpSendRequestA, 8),
    ABSENT(HttpSendRequestExA, 5, 0, ERROR_INTERNET_DISCONNECTED, OFFLINE), ABSENT(HttpEndRequestW, 4, 0, ERROR_INTERNET_DISCONNECTED, OFFLINE), ABSENT(HttpEndRequestA, 4, 0, ERROR_INTERNET_DISCONNECTED, OFFLINE), BUFFERS(HttpQueryInfoA, 4),
    ABSENT(InternetOpenW, 5, 0, ERROR_INTERNET_DISCONNECTED, OFFLINE), ABSENT(InternetOpenUrlW, 6, 0, ERROR_INTERNET_DISCONNECTED, OFFLINE), ABSENT(InternetConnectW, 8, 0, ERROR_INTERNET_DISCONNECTED, OFFLINE),
    ABSENT(HttpOpenRequestW, 8, 0, ERROR_INTERNET_DISCONNECTED, OFFLINE), ABSENT(HttpSendRequestW, 5, 0, ERROR_INTERNET_DISCONNECTED, OFFLINE), ABSENT(HttpQueryInfoW, 5, 0, ERROR_INTERNET_DISCONNECTED, OFFLINE),
    ABSENT(InternetCheckConnectionA, 3, 0, ERROR_INTERNET_DISCONNECTED, OFFLINE), ABSENT(InternetCheckConnectionW, 3, 0, ERROR_INTERNET_DISCONNECTED, OFFLINE),
    ABSENT(InternetAttemptConnect, 1, ERROR_INTERNET_DISCONNECTED, ERROR_INTERNET_DISCONNECTED, OFFLINE),
    {nullptr, nullptr},
};
