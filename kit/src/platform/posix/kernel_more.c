/* OpenFile and its handles, COMPRESS.EXE files, WIN.INI, and calls that only a debugger could answer. */
#include "internal.h"

#include <dbghelp.h>
#include <fcntl.h>
#include <lzexpand.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

HFILE WINAPI OpenFile(LPCSTR path, LPOFSTRUCT info, UINT style)
{
    char native[4096];
    static const int modes[] = {O_RDONLY, O_WRONLY, O_RDWR, O_RDONLY};
    if (!path || !info) return HFILE_ERROR;
    memset(info, 0, sizeof *info);
    info->cBytes = sizeof *info, info->fFixedDisk = 1;
    if (!GetFullPathNameA(path, sizeof info->szPathName, info->szPathName, NULL)) return HFILE_ERROR;
    if (style & OF_PARSE) return 0;
    if (!(style & OF_CREATE ? rr95_native_path_for_create : rr95_native_path)(path, native, sizeof native)) {
        info->nErrCode = ERROR_FILE_NOT_FOUND;
        return HFILE_ERROR;
    }
    if (style & OF_DELETE) return unlink(native) ? HFILE_ERROR : 1;
    int file = open(native, style & OF_CREATE ? O_RDWR | O_CREAT | O_TRUNC : modes[style & 3], 0666);
    if (file < 0) info->nErrCode = (WORD)rr95_error_from_errno(errno);
    if (file >= 0 && style & OF_EXIST) close(file), file = 1;
    return file < 0 ? HFILE_ERROR : file;
}

/* "SZDD", the one method COMPRESS.EXE used: LZSS over a 4096-byte window that starts as spaces. */
typedef struct { BYTE *data; size_t size, at; } Expanded;
enum { LZ_FIRST = 0x400, LZ_FILES = 16 };
static Expanded expanded[LZ_FILES];

static bool expand(int file, Expanded *out)
{
    struct stat info;
    BYTE window[4096], header[14], *packed = NULL;
    if (fstat(file, &info) || info.st_size < 14 || pread(file, header, 14, 0) != 14 || memcmp(header, "SZDD\x88\xf0\x27\x33", 8)) return false;
    size_t packed_size = (size_t)info.st_size - 14, at = 0, place = 4096 - 16;
    out->size = header[10] | (size_t)header[11] << 8 | (size_t)header[12] << 16 | (size_t)header[13] << 24;
    packed = malloc(packed_size + 1);
    out->data = calloc(1, out->size + 1);
    if (!packed || !out->data || pread(file, packed, packed_size, 14) != (ssize_t)packed_size) return free(packed), free(out->data), false;
    memset(window, ' ', sizeof window);
    size_t made = 0;
    while (at < packed_size && made < out->size) {
        BYTE flags = packed[at++];
        for (int bit = 0; bit < 8 && at < packed_size && made < out->size; ++bit) {
            if (flags >> bit & 1) {
                window[place] = out->data[made++] = packed[at++];
                place = (place + 1) % 4096;
                continue;
            }
            if (at + 2 > packed_size) break;
            size_t from = packed[at] | (size_t)(packed[at + 1] & 0xf0) << 4, count = (packed[at + 1] & 15u) + 3;
            for (at += 2; count-- && made < out->size; from = (from + 1) % 4096, place = (place + 1) % 4096)
                window[place] = out->data[made++] = window[from];
        }
    }
    free(packed);
    out->at = 0;
    return true;
}

INT WINAPI LZOpenFileA(LPSTR path, LPOFSTRUCT info, WORD style)
{
    int file = OpenFile(path, info, style);
    if (file < 0 || (style & 0xff00)) return file < 0 ? LZERROR_BADINHANDLE : file;
    for (int i = 0; i < LZ_FILES; ++i) {
        if (expanded[i].data || !expand(file, &expanded[i])) continue;
        close(file);
        return LZ_FIRST + i;
    }
    return file;
}

INT WINAPI LZRead(INT file, LPSTR buffer, INT size)
{
    if (file < LZ_FIRST) {
        ssize_t count = read(file, buffer, (size_t)size);
        return count < 0 ? LZERROR_READ : (INT)count;
    }
    Expanded *from = file < LZ_FIRST + LZ_FILES ? &expanded[file - LZ_FIRST] : NULL;
    if (!from || !from->data || size < 0) return LZERROR_BADINHANDLE;
    size_t count = from->size - from->at < (size_t)size ? from->size - from->at : (size_t)size;
    memcpy(buffer, from->data + from->at, count);
    from->at += count;
    return (INT)count;
}

void WINAPI LZClose(INT file)
{
    if (file < LZ_FIRST) close(file);
    else if (file < LZ_FIRST + LZ_FILES) free(expanded[file - LZ_FIRST].data), expanded[file - LZ_FIRST].data = NULL;
}

BOOL WINAPI GetExitCodeProcess(HANDLE process, LPDWORD code)
{
    if (process != GetCurrentProcess() || !code) return SetLastError(ERROR_INVALID_HANDLE), FALSE;
    *code = STILL_ACTIVE;
    return TRUE;
}

BOOL WINAPI GlobalMemoryStatusEx(LPMEMORYSTATUSEX status)
{
    MEMORYSTATUS old = {.dwLength = sizeof old};
    if (!status || status->dwLength != sizeof *status) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    GlobalMemoryStatus(&old);
    *status = (MEMORYSTATUSEX){.dwLength = sizeof *status, .ullTotalPhys = old.dwTotalPhys, .ullAvailPhys = old.dwAvailPhys,
        .ullTotalPageFile = old.dwTotalPhys, .ullAvailPageFile = old.dwAvailPhys, .ullTotalVirtual = old.dwTotalVirtual,
        .ullAvailVirtual = old.dwAvailVirtual};
    if (old.dwTotalPhys) status->dwMemoryLoad = (DWORD)(100 - old.dwAvailPhys * 100 / old.dwTotalPhys);
    return TRUE;
}

/* WIN.INI: the user's own copy, in Application Support/<program>. */
UINT WINAPI GetPrivateProfileIntA(LPCSTR section, LPCSTR key, INT fallback, LPCSTR file)
{
    char text[64];
    return GetPrivateProfileStringA(section, key, "", text, sizeof text, file) ? (UINT)strtol(text, NULL, 0) : (UINT)fallback;
}
UINT WINAPI GetProfileIntA(LPCSTR section, LPCSTR key, INT fallback) { return GetPrivateProfileIntA(section, key, fallback, "win.ini"); }
DWORD WINAPI GetProfileStringA(LPCSTR section, LPCSTR key, LPCSTR fallback, LPSTR out, DWORD size)
{
    return GetPrivateProfileStringA(section, key, fallback, out, size, "win.ini");
}
BOOL WINAPI WriteProfileStringA(LPCSTR section, LPCSTR key, LPCSTR value) { return WritePrivateProfileStringA(section, key, value, "win.ini"); }

/* Without a debugger, a breakpoint ends a Windows program with an error box. */
void WINAPI DebugBreak(void)
{
    if (IsDebuggerPresent()) raise(SIGTRAP);
    fprintf(stderr, "DebugBreak without a debugger\n");
    abort();
}

/* The system's own crash report has the stacks, so there is no dump to write and nothing to look up. */
static BOOL no_symbols(void)
{
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}
BOOL WINAPI MiniDumpWriteDump(HANDLE process, DWORD process_id, HANDLE file, MINIDUMP_TYPE type,
                              PMINIDUMP_EXCEPTION_INFORMATION exception, PMINIDUMP_USER_STREAM_INFORMATION user,
                              PMINIDUMP_CALLBACK_INFORMATION callback)
{
    (void)process, (void)process_id, (void)file, (void)type, (void)exception, (void)user, (void)callback;
    return no_symbols();
}
BOOL WINAPI SymInitialize(HANDLE process, PCSTR path, BOOL invade) { (void)process, (void)path, (void)invade; return no_symbols(); }
BOOL WINAPI SymCleanup(HANDLE process) { (void)process; return no_symbols(); }
BOOL WINAPI SymFromAddr(HANDLE process, DWORD64 address, DWORD64 *displacement, PSYMBOL_INFO symbol)
{
    (void)process, (void)address, (void)displacement, (void)symbol;
    return no_symbols();
}
BOOL WINAPI SymGetLineFromAddr64(HANDLE process, DWORD64 address, PDWORD displacement, PIMAGEHLP_LINE64 line)
{
    (void)process, (void)address, (void)displacement, (void)line;
    return no_symbols();
}
PVOID WINAPI SymFunctionTableAccess64(HANDLE process, DWORD64 address) { (void)process, (void)address; return NULL; }
DWORD64 WINAPI SymGetModuleBase64(HANDLE process, DWORD64 address) { (void)process, (void)address; return 0; }
BOOL WINAPI StackWalk64(DWORD machine, HANDLE process, HANDLE thread, LPSTACKFRAME64 frame, PVOID context,
                        PREAD_PROCESS_MEMORY_ROUTINE64 read, PFUNCTION_TABLE_ACCESS_ROUTINE64 table,
                        PGET_MODULE_BASE_ROUTINE64 base, PTRANSLATE_ADDRESS_ROUTINE64 translate)
{
    (void)machine, (void)process, (void)thread, (void)frame, (void)context, (void)read, (void)table, (void)base, (void)translate;
    return no_symbols();
}

LONG WINAPI RegEnumKeyA(HKEY key, DWORD index, LPSTR name, DWORD size) { return RegEnumKeyExA(key, index, name, &size, NULL, NULL, NULL, NULL); }
