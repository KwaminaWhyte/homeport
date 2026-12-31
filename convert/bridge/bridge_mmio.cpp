// Multimedia files. Programs read and write the buffer of an open file themselves, so it lies in their memory, and their description of
// a file has numbers where the kit has pointers.
#include "bridge.h"

#include <map>
#include <mmsystem.h>
#include <mutex>

namespace {

enum : uint32_t { FLAGS_AT = 0, KIND = 4, PROCEDURE = 8, WRONG = 12, TASK = 16, SIZE_AT = 20, BUFFER = 24, NEXT = 28, END_READ = 32, END_WRITE = 36, BUFFER_AT = 40, FILE_AT = 44, OWN = 48, FILE_HANDLE = 68 };

std::mutex &buffers_lock = *new std::mutex; // never destroyed: threads may still close files while the program ends
std::map<HMMIO, uint32_t> &buffers = *new std::map<HMMIO, uint32_t>; // those made here
void keep_buffer(HMMIO file, uint32_t made)
{
    uint32_t before = 0;
    {
        std::lock_guard<std::mutex> hold(buffers_lock);
        if (auto at = buffers.find(file); at != buffers.end()) before = at->second, buffers.erase(at);
        if (made) buffers[file] = made;
    }
    if (before) guest_free(before);
}

HMMIO file_of(Cpu *c) { return static_cast<HMMIO>(object_of(argument(c, 0))); }
char *text(uint32_t at) { return at ? pointer<char>(at) : nullptr; }
uint32_t place(const char *at) { return at ? guest_address(at) : 0; }

MMIOINFO read_info(uint32_t at)
{
    MMIOINFO info = {};
    info.dwFlags = M32(at + FLAGS_AT), info.fccIOProc = M32(at + KIND), info.cchBuffer = static_cast<LONG>(M32(at + SIZE_AT));
    info.pchBuffer = text(M32(at + BUFFER)), info.pchNext = text(M32(at + NEXT)), info.pchEndRead = text(M32(at + END_READ)), info.pchEndWrite = text(M32(at + END_WRITE));
    for (uint32_t i = 0; i < 3; ++i) info.adwInfo[i] = M32(at + OWN + 4 * i);
    return info;
}
void write_info(uint32_t at, const MMIOINFO &info)
{
    M32(at + FLAGS_AT) = info.dwFlags, M32(at + KIND) = info.fccIOProc, M32(at + PROCEDURE) = 0, M32(at + WRONG) = info.wErrorRet, M32(at + TASK) = 0;
    M32(at + SIZE_AT) = static_cast<uint32_t>(info.cchBuffer), M32(at + BUFFER) = place(info.pchBuffer), M32(at + NEXT) = place(info.pchNext);
    M32(at + END_READ) = place(info.pchEndRead), M32(at + END_WRITE) = place(info.pchEndWrite);
    M32(at + BUFFER_AT) = static_cast<uint32_t>(info.lBufOffset), M32(at + FILE_AT) = static_cast<uint32_t>(info.lDiskOffset);
    for (uint32_t i = 0; i < 3; ++i) M32(at + OWN + 4 * i) = info.adwInfo[i];
    M32(at + OWN + 12) = M32(at + OWN + 16) = 0, M32(at + FILE_HANDLE) = info.hmmio ? number_of(info.hmmio) : 0;
}

void open(Cpu *c)
{
    const uint32_t at = argument(c, 1), flags = argument(c, 2);
    if (at && M32(at + PROCEDURE)) guest_stop("mmioOpen with a function of the program's own for the file");
    MMIOINFO info = at ? read_info(at) : MMIOINFO();
    const bool memory = info.fccIOProc == FOURCC_MEM;
    const LONG wanted = !memory && info.cchBuffer > 0 ? info.cchBuffer : flags & MMIO_ALLOCBUF ? MMIO_DEFAULTBUFFER : 0;
    char *const given = memory || flags & MMIO_ALLOCBUF ? nullptr : info.pchBuffer;
    if (!memory) info.cchBuffer = 0, info.pchBuffer = nullptr;
    HMMIO file = mmioOpenA(text(argument(c, 0)), &info, flags & ~static_cast<DWORD>(MMIO_ALLOCBUF));
    if (at) M32(at + WRONG) = info.wErrorRet;
    if (file && !(flags & MMIO_EXIST) && wanted) {
        const uint32_t made = given ? 0 : guest_alloc(static_cast<uint32_t>(wanted));
        mmioSetBuffer(file, given ? given : text(made), given || made ? wanted : 0, 0);
        keep_buffer(file, made);
    }
    finish(c, flags & MMIO_EXIST ? file != nullptr : file ? number_of(file) : 0, 3);
}
void close(Cpu *c)
{
    const HMMIO file = file_of(c);
    const MMRESULT result = mmioClose(file, argument(c, 1));
    if (result != MMSYSERR_INVALHANDLE) keep_buffer(file, 0);
    finish(c, result, 2);
}
void set_buffer(Cpu *c)
{
    const HMMIO file = file_of(c);
    const LONG size = static_cast<LONG>(argument(c, 2));
    const uint32_t made = !argument(c, 1) && size > 0 ? guest_alloc(static_cast<uint32_t>(size)) : 0;
    const MMRESULT result = mmioSetBuffer(file, text(made ? made : argument(c, 1)), size, argument(c, 3));
    if (result) guest_free(made);
    else keep_buffer(file, made);
    finish(c, result, 4);
}
void get_info(Cpu *c)
{
    MMIOINFO info = {};
    const MMRESULT result = argument(c, 1) ? mmioGetInfo(file_of(c), &info, argument(c, 2)) : static_cast<MMRESULT>(MMSYSERR_INVALPARAM);
    if (!result) write_info(argument(c, 1), info);
    finish(c, result, 3);
}
void set_info(Cpu *c)
{
    if (!argument(c, 1)) return finish(c, MMSYSERR_INVALPARAM, 3);
    const MMIOINFO info = read_info(argument(c, 1));
    finish(c, mmioSetInfo(file_of(c), &info, argument(c, 2)), 3);
}
void advance(Cpu *c)
{
    const uint32_t at = argument(c, 1);
    MMIOINFO info = at ? read_info(at) : MMIOINFO();
    const MMRESULT result = mmioAdvance(file_of(c), at ? &info : nullptr, argument(c, 2));
    if (at && result != MMIOERR_UNBUFFERED) write_info(at, info);
    finish(c, result, 3);
}

} // namespace

BRIDGE_TABLE(guest_bridge_mmio) {
    {"mmioOpenA", open}, {"mmioClose", close}, {"mmioSetBuffer", set_buffer}, {"mmioGetInfo", get_info}, {"mmioSetInfo", set_info}, {"mmioAdvance", advance},
    CALL(mmioWrite), CALL(mmioSeek), CALL(mmioFlush), CALL(mmioCreateChunk),
    {nullptr, nullptr}};
