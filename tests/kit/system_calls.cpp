/* Checked C calls, COM's own functions, version information, SHA-1, compressed files and C++ streams. */
#include <windows.h>
#include <lzexpand.h>
#include <objbase.h>
#include <oleauto.h>
#include <wincrypt.h>
#include <winver.h>
#include <dsound.h>
#include <fstream>
#include <stdio.h>
#include <string>
#include <string.h>

extern "C" const char kit_program_name[] = "system_calls_test";

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "line %d: %s\n", __LINE__, #condition); return 1; } } while (0)

static void CALLBACK old_timer(HWND, UINT, UINT, DWORD) {}
static void CALLBACK new_timer(HWND, UINT, UINT_PTR, DWORD) {}

/* A timer takes no procedure, today's, or one from when ids had 32 bits. */
static int timers(void)
{
    UINT_PTR first = SetTimer(NULL, 0, 1000, NULL), second = SetTimer(NULL, 0, 1000, old_timer), third = SetTimer(NULL, 0, 1000, new_timer);
    CHECK(first && second && third && first != second && second != third); /* with no window, Windows picks the id */
    CHECK(SetTimer(NULL, first, 500, NULL) == first && KillTimer(NULL, first) && !KillTimer(NULL, first));
    return 0;
}

static int waitable_timers(void)
{
    HANDLE timer = CreateWaitableTimerExW(NULL, L"kit timer", CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS), same = CreateWaitableTimerA(NULL, FALSE, "kit timer");
    CHECK(timer && same == timer && GetLastError() == ERROR_ALREADY_EXISTS);
    LARGE_INTEGER due;
    due.QuadPart = -200000;
    DWORD start = GetTickCount();
    CHECK(WaitForSingleObject(timer, 1) == WAIT_TIMEOUT && SetWaitableTimer(timer, &due, 10, NULL, NULL, FALSE));
    CHECK(WaitForSingleObject(timer, 5) == WAIT_TIMEOUT);
    for (int i = 0; i < 3; ++i) CHECK(WaitForSingleObject(timer, INFINITE) == WAIT_OBJECT_0);
    CHECK(GetTickCount() - start >= 38 && GetTickCount() - start < 1000);
    CHECK(CancelWaitableTimer(timer) && WaitForSingleObject(timer, 20) == WAIT_TIMEOUT);
    CHECK(!SetWaitableTimer(timer, NULL, 0, NULL, NULL, FALSE) && GetLastError() == ERROR_INVALID_PARAMETER);
    CHECK(CloseHandle(timer) && CloseHandle(same) && !CancelWaitableTimer(timer));
    return 0;
}

static int checked_text(void)
{
    char small[5];
    CHECK(strcpy_s(small, sizeof small, "four") == 0 && !strcmp(small, "four"));
    CHECK(strcpy_s(small, sizeof small, "fives") != 0 && !small[0]);
    CHECK(strncpy_s(small, sizeof small, "longer text", _TRUNCATE) == STRUNCATE && !strcmp(small, "long"));
    CHECK(strcpy_s(small, sizeof small, "ab") == 0 && strcat_s(small, sizeof small, "cd") == 0 && !strcmp(small, "abcd"));
    CHECK(_snprintf_s(small, sizeof small, _TRUNCATE, "%d", 123456) == -1 && !strcmp(small, "1234"));
    return 0;
}

static int com(void)
{
    WCHAR text[64];
    GUID guid = {0x12345678, 0x9abc, 0xdef0, {1, 2, 3, 4, 5, 6, 7, 8}}, back;
    CHECK(StringFromGUID2(guid, text, 64) == 39 && text[0] == '{' && text[37] == '}' && !text[38]);
    CHECK(StringFromGUID2(guid, text, 38) == 0);
    CHECK(CLSIDFromString(text, &back) == S_OK && back == guid);
    void *object = &guid;
    CHECK(CoCreateInstance(guid, NULL, CLSCTX_INPROC_SERVER, IID_IUnknown, &object) == CO_E_NOTINITIALIZED);
    CHECK(CoInitialize(NULL) == S_OK && CoInitialize(NULL) == S_FALSE);
    object = &guid;
    CHECK(CoCreateInstance(guid, NULL, CLSCTX_INPROC_SERVER, IID_IUnknown, &object) == REGDB_E_CLASSNOTREG && !object);
    BSTR words = SysAllocString(text);
    CHECK(SysStringLen(words) == 38);
    SysFreeString(words);
    return 0;
}

/* A program may ask how new DirectX is by the version of its library. */
static int versions(void)
{
    char path[MAX_PATH];
    HMODULE sound = GetModuleHandleA("dsound");
    CHECK(sound && GetModuleFileNameA(sound, path, sizeof path) && GetProcAddress(sound, "DirectSoundCreate"));
    DWORD handle, size = GetFileVersionInfoSizeA(path, &handle);
    CHECK(size >= sizeof(VS_FIXEDFILEINFO));
    std::string block(size, 0);
    VS_FIXEDFILEINFO *numbers = NULL;
    UINT length = 0;
    CHECK(GetFileVersionInfoA(path, 0, size, &block[0]) && VerQueryValueA(&block[0], "\\", (LPVOID *)&numbers, &length));
    CHECK(length == sizeof *numbers && numbers->dwSignature == 0xFEEF04BD && HIWORD(numbers->dwFileVersionMS) >= 5);
    CHECK(!GetFileVersionInfoSizeA("nothing.dll", &handle));
    return 0;
}

static int sha1(void)
{
    HCRYPTPROV provider;
    HCRYPTHASH hash;
    CHECK(CryptAcquireContextA(&provider, NULL, NULL, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT) && CryptCreateHash(provider, CALG_SHA1, 0, 0, &hash));
    CHECK(CryptHashData(hash, (const BYTE *)"a", 1, 0) && CryptHashData(hash, (const BYTE *)"bc", 2, 0));
    BYTE value[20];
    DWORD size = sizeof value;
    static const BYTE known[20] = {0xa9, 0x99, 0x3e, 0x36, 0x47, 0x06, 0x81, 0x6a, 0xba, 0x3e, 0x25, 0x71, 0x78, 0x50, 0xc2, 0x6c, 0x9c, 0xd0, 0xd8, 0x9d};
    CHECK(CryptGetHashParam(hash, HP_HASHVAL, value, &size, 0) && size == 20 && !memcmp(value, known, 20));
    CryptDestroyHash(hash);
    CryptReleaseContext(provider, 0);
    return 0;
}

static int files(void)
{
    /* "abcabcabc" as COMPRESS.EXE writes it: three plain letters, then 6 more copied from the first (window place 0xff0). */
    static const BYTE packed[] = {'S', 'Z', 'D', 'D', 0x88, 0xf0, 0x27, 0x33, 'A', 0, 9, 0, 0, 0, 0x07, 'a', 'b', 'c', 0xf0, 0xf3};
    CHECK(CreateDirectoryA("Kit Test", NULL) || GetLastError() == ERROR_ALREADY_EXISTS);
    FILE *file = NULL;
    CHECK(fopen_s(&file, "Kit Test\\Packed.tx_", "wb") == 0);
    fwrite(packed, 1, sizeof packed, file);
    fclose(file);
    OFSTRUCT info;
    char text[16] = {0};
    INT handle = LZOpenFileA((LPSTR)".\\kit test\\PACKED.TX_", &info, OF_READ);
    CHECK(handle >= 0 && LZRead(handle, text, 15) == 9 && !strcmp(text, "abcabcabc"));
    LZClose(handle);

    std::ofstream("Kit Test\\stream.txt") << "streams too";
    std::ifstream in("KIT TEST\\Stream.txt");
    std::string word;
    CHECK(in >> word && word == "streams");
    in.close();
    CHECK(DeleteFileA("Kit Test\\stream.txt") && DeleteFileA("Kit Test\\Packed.tx_"));
    return 0;
}

int main(void) { return timers() || waitable_timers() || checked_text() || com() || versions() || sha1() || files(); }
