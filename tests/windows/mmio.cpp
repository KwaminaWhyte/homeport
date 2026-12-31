// Multimedia files through the bridge: the program writes and reads the file's buffer itself, as the wave reader and writer in Microsoft's
// DirectX samples do, and opens a file that lies in memory. For 32 and 64 bits.
#include "report.h"
#include "between_pictures.h"

struct Chunk { u32 id, size, type, data, flags; };
#pragma pack(push, 1) // as all of Windows' mmsystem.h
struct Info { u32 flags, kind; void *procedure; u32 wrong; void *task; int size; char *buffer, *next, *end_read, *end_write; int buffer_at, file_at; u32 own[3], more[2]; HANDLE file; };
#pragma pack(pop)
static_assert(sizeof(Info) == (sizeof(void *) == 4 ? 72 : 100), "as on Windows");
enum : u32 { READ = 0, WRITE = 1, BOTH = 2, CREATE = 0x1000, BUFFERED = 0x10000, DIRTY = 0x10000000, FIND = 0x10, FIND_RIFF = 0x20, CREATE_RIFF = 0x20, COUNT = 20000 };
template <class F> static F mm(const char *name) { return find<F>("winmm.dll", name); }

static char got[COUNT], whole[COUNT + 64];
static char sample(u32 i) { return (char)(i * 7 + (i >> 8)); }

extern "C" void __stdcall start()
{
    auto open = mm<HANDLE(__stdcall *)(const char *, Info *, u32)>("mmioOpenA");
    auto close = mm<u32(__stdcall *)(HANDLE, u32)>("mmioClose");
    auto begin = mm<u32(__stdcall *)(HANDLE, Chunk *, u32)>("mmioCreateChunk"), end = mm<u32(__stdcall *)(HANDLE, Chunk *, u32)>("mmioAscend");
    auto into = mm<u32(__stdcall *)(HANDLE, Chunk *, const Chunk *, u32)>("mmioDescend");
    auto get = mm<u32(__stdcall *)(HANDLE, Info *, u32)>("mmioGetInfo"), set = mm<u32(__stdcall *)(HANDLE, Info *, u32)>("mmioSetInfo"), advance = mm<u32(__stdcall *)(HANDLE, Info *, u32)>("mmioAdvance");
    auto seek = mm<int(__stdcall *)(HANDLE, int, int)>("mmioSeek");
    auto read = mm<int(__stdcall *)(HANDLE, char *, int)>("mmioRead");
    auto write = mm<int(__stdcall *)(HANDLE, const char *, int)>("mmioWrite");
    auto buffer = mm<u32(__stdcall *)(HANDLE, char *, int, u32)>("mmioSetBuffer");
    say("the calls are there", open && close && begin && end && into && get && set && advance && seek && read && write && buffer);
    if (failures) ExitProcess(1);

    Info info = {};
    Chunk riff = {0, 0, 0x45564157, 0, 0}, data = {0x61746164, 0, 0, 0, 0};
    HANDLE file = open("chunks.wav", nullptr, BOTH | CREATE | BUFFERED);
    say("a file is begun", file && !begin(file, &riff, CREATE_RIFF) && !begin(file, &data, 0) && riff.id == 0x46464952 && data.data == 20);
    say("its buffer", !get(file, &info, 0) && info.buffer && info.end_write == info.buffer + 8192 && info.file == file);
    bool right = true;
    for (u32 i = 0; i < COUNT; ++i) {
        if (info.next == info.end_write) info.flags |= DIRTY, right &= !advance(file, &info, WRITE) && info.next == info.buffer;
        *info.next++ = sample(i);
    }
    info.flags |= DIRTY;
    say("written into it", right && !set(file, &info, 0));
    say("the sizes are filled in", !end(file, &data, 0) && data.size == COUNT && !end(file, &riff, 0) && riff.size == COUNT + 12 && !close(file, 0));

    file = open("chunks.wav", nullptr, READ | BUFFERED);
    riff = {0, 0, 0x45564157, 0, 0}, data = {0x61746164, 0, 0, 0, 0};
    say("read again", file && !into(file, &riff, nullptr, FIND_RIFF) && !into(file, &data, &riff, FIND) && data.size == COUNT && !get(file, &info, 0));
    right = true;
    for (u32 i = 0; i < COUNT; ++i) {
        if (info.next == info.end_read) right &= !advance(file, &info, READ) && info.next < info.end_read;
        right &= *info.next++ == sample(i);
    }
    say("out of the buffer", right && !set(file, &info, 0) && seek(file, 0, 1) == COUNT + 20);
    static char own[100];
    say("a buffer of the program's", !buffer(file, own, sizeof own, 0) && seek(file, 20, 0) == 20 && read(file, got, 10) == 10 && got[9] == sample(9) && own[9] == sample(9) && !buffer(file, nullptr, 0, 0));
    say("the whole file", seek(file, 0, 0) == 0 && read(file, whole, sizeof whole) == COUNT + 20 && !close(file, 0));

    info = {}, info.kind = 0x204d454d, info.buffer = whole, info.size = COUNT + 20;
    file = open(nullptr, &info, READ);
    riff = {0, 0, 0x45564157, 0, 0}, data = {0x61746164, 0, 0, 0, 0};
    say("a file in memory", file && !into(file, &riff, nullptr, FIND_RIFF) && !into(file, &data, &riff, FIND) && read(file, got, COUNT) == COUNT && got[COUNT - 1] == sample(COUNT - 1) && !close(file, 0));
    info = {};
    say("one that is not there", !open("nothing.wav", &info, READ) && info.wrong == 257);
    find<int(__stdcall *)(const char *)>("kernel32.dll", "DeleteFileA")("chunks.wav");
    ExitProcess(failures);
}
