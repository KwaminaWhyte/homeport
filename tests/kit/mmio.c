/* Multimedia files: a wave file is written in chunks, partly straight into the buffer, and read again from the disk and from memory. */
#include <windows.h>
#include <mmsystem.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

const char kit_program_name[] = "mmio-test";
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)
enum { SAMPLES = 1001, BYTES = SAMPLES * 2 + 1 }; /* an odd size, which is filled up to an even one */

static unsigned char sound[BYTES], whole[8192];
static const WAVEFORMATEX format = {WAVE_FORMAT_PCM, 1, 22050, 44100, 2, 16, 0};

/* In the way of the wave writer in Microsoft's DirectX samples. */
static void write_file(char *name, LONG buffer)
{
    MMIOINFO info = {.cchBuffer = buffer};
    HMMIO file = mmioOpenA(name, buffer ? &info : NULL, MMIO_ALLOCBUF | MMIO_READWRITE | MMIO_CREATE);
    MMCKINFO riff = {.fccType = mmioFOURCC('W', 'A', 'V', 'E')}, chunk = {.ckid = mmioFOURCC('f', 'm', 't', ' '), .cksize = 16}, data = {.ckid = mmioFOURCC('d', 'a', 't', 'a')};
    CHECK(file && !mmioCreateChunk(file, &riff, MMIO_CREATERIFF) && riff.ckid == FOURCC_RIFF && riff.dwDataOffset == 8 && riff.dwFlags == MMIO_DIRTY);
    CHECK(!mmioCreateChunk(file, &chunk, 0) && chunk.dwDataOffset == 20 && mmioWrite(file, (const char *)&format, 16) == 16 && !mmioAscend(file, &chunk, 0) && chunk.cksize == 16);
    chunk = (MMCKINFO){.ckid = mmioFOURCC('f', 'a', 'c', 't')};
    DWORD count = 0xffffffffu;
    CHECK(!mmioCreateChunk(file, &chunk, 0) && mmioWrite(file, (const char *)&count, 4) == 4 && !mmioAscend(file, &chunk, 0) && chunk.cksize == 4);
    CHECK(!mmioCreateChunk(file, &data, 0) && data.dwDataOffset == 56);
    CHECK(mmioGetInfo(file, NULL, 0) && !mmioGetInfo(file, &info, 0) && info.pchBuffer && info.pchEndWrite == info.pchBuffer + (buffer ? buffer : MMIO_DEFAULTBUFFER));
    for (int i = 0; i < BYTES; ++i) {
        if (info.pchNext == info.pchEndWrite) {
            info.dwFlags |= MMIO_DIRTY;
            CHECK(!mmioAdvance(file, &info, MMIO_WRITE) && info.pchNext == info.pchBuffer);
        }
        *info.pchNext++ = (char)sound[i];
    }
    info.dwFlags |= MMIO_DIRTY;
    CHECK(!mmioSetInfo(file, &info, 0) && !mmioAscend(file, &data, 0) && data.cksize == BYTES && !mmioAscend(file, &riff, 0) && riff.cksize == 48 + BYTES + 1);
    count = SAMPLES, riff.fccType = mmioFOURCC('W', 'A', 'V', 'E'), chunk.ckid = mmioFOURCC('f', 'a', 'c', 't');
    CHECK(mmioSeek(file, 0, SEEK_SET) == 0 && !mmioDescend(file, &riff, NULL, MMIO_FINDRIFF) && riff.cksize == 48 + BYTES + 1);
    CHECK(!mmioDescend(file, &chunk, &riff, MMIO_FINDCHUNK) && mmioWrite(file, (const char *)&count, 4) == 4 && !mmioAscend(file, &chunk, 0) && !mmioFlush(file, 0));
    CHECK(!mmioClose(file, 0));
}

static void read_file(HMMIO file, bool straight)
{
    static char got[BYTES];
    MMCKINFO riff = {.fccType = mmioFOURCC('W', 'A', 'V', 'E')}, chunk = {.ckid = mmioFOURCC('f', 'm', 't', ' ')}, data = {.ckid = mmioFOURCC('d', 'a', 't', 'a')};
    WAVEFORMATEX read = {0};
    CHECK(file && !mmioDescend(file, &riff, NULL, MMIO_FINDRIFF) && !mmioDescend(file, &chunk, &riff, MMIO_FINDCHUNK) && chunk.cksize == 16);
    CHECK(mmioRead(file, (HPSTR)&read, 16) == 16 && !memcmp(&read, &format, 16) && !mmioAscend(file, &chunk, 0));
    CHECK(!mmioDescend(file, &data, &riff, MMIO_FINDCHUNK) && data.cksize == BYTES);
    if (!straight) CHECK(mmioRead(file, got, BYTES) == BYTES);
    else {
        MMIOINFO info;
        CHECK(!mmioGetInfo(file, &info, 0));
        for (int i = 0; i < BYTES; ++i) {
            if (info.pchNext == info.pchEndRead) CHECK(!mmioAdvance(file, &info, MMIO_READ) && info.pchNext < info.pchEndRead);
            got[i] = *info.pchNext++;
        }
        CHECK(!mmioSetInfo(file, &info, 0) && mmioSeek(file, 0, SEEK_CUR) == (LONG)data.dwDataOffset + BYTES);
    }
    CHECK(!memcmp(got, sound, BYTES) && !mmioClose(file, 0));
}

int main(void)
{
    char name[] = "mmio_test.wav";
    for (int i = 0; i < BYTES; ++i) sound[i] = (unsigned char)(i * 7 + (i >> 8));
    const LONG buffers[] = {0, 100, 4096};
    for (int i = 0; i < 3; ++i) {
        write_file(name, buffers[i]);
        FILE *plain = fopen(name, "rb");
        const size_t size = plain ? fread(whole, 1, sizeof whole, plain) : 0;
        if (plain) fclose(plain);
        CHECK(size == 56 + BYTES + 1 && *(DWORD *)(void *)(whole + 4) == size - 8 && *(DWORD *)(void *)(whole + 44) == SAMPLES && *(DWORD *)(void *)(whole + 52) == BYTES);
        CHECK(!memcmp(whole + 56, sound, BYTES) && !whole[56 + BYTES]);
        read_file(mmioOpenA(name, NULL, MMIO_ALLOCBUF | MMIO_READ), true);
        read_file(mmioOpenA(name, NULL, MMIO_READ), false);
        MMIOINFO memory = {.fccIOProc = FOURCC_MEM, .pchBuffer = (HPSTR)whole, .cchBuffer = (LONG)size};
        read_file(mmioOpenA(NULL, &memory, MMIO_READ), false);
    }
    char few[8] = "";
    MMIOINFO memory = {.fccIOProc = FOURCC_MEM, .pchBuffer = few, .cchBuffer = sizeof few};
    HMMIO file = mmioOpenA(NULL, &memory, MMIO_READWRITE);
    CHECK(file && mmioWrite(file, "sixsix", 6) == 6 && mmioWrite(file, "three", 3) == -1 && !memcmp(few, "sixsix\0", 8) && !mmioClose(file, 0));
    file = mmioOpenA(name, NULL, MMIO_ALLOCBUF | MMIO_READ);
    MMCKINFO chunk = {.ckid = 1};
    CHECK(file && mmioCreateChunk(file, &chunk, 0) == MMIOERR_CANNOTWRITE && !mmioClose(file, 0)); /* only for reading */
    remove(name);
    return failures ? 1 : 0;
}
