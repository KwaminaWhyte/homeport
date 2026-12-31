// What a program that writes a report of its own crash asks for, and what one sees of its own process: dbghelp, Toolhelp and psapi, for both
// sizes of program. reports.cpp of each size includes this, with `size_type` for a number as wide as an address.
typedef unsigned long long wide;
typedef unsigned short half;
API HANDLE __stdcall GetCurrentProcess(); API u32 __stdcall GetCurrentProcessId(); API u32 __stdcall GetCurrentThreadId(); API HANDLE __stdcall GetCurrentThread();
API void *__stdcall GetModuleHandleA(const char *); API u32 __stdcall GetModuleFileNameA(HANDLE, char *, u32); API HANDLE __stdcall OpenProcess(u32, int, u32); API u32 __stdcall GetProcessId(HANDLE);
API HANDLE __stdcall CreateEventA(void *, int, int, const char *); API HANDLE __stdcall CreateThread(void *, u32, u32(__stdcall *)(void *), void *, u32, u32 *); API u32 __stdcall WaitForSingleObject(HANDLE, u32); API int __stdcall SetEvent(HANDLE);
API void __stdcall RtlCaptureContext(void *); API half __stdcall RtlCaptureStackBackTrace(u32, u32, void **, u32 *);
API HANDLE __stdcall CreateToolhelp32Snapshot(u32, u32); API int __stdcall Process32First(HANDLE, void *); API int __stdcall Process32NextW(HANDLE, void *); API int __stdcall Process32Next(HANDLE, void *);
API int __stdcall Thread32First(HANDLE, void *); API int __stdcall Thread32Next(HANDLE, void *); API int __stdcall Module32First(HANDLE, void *); API int __stdcall Module32Next(HANDLE, void *);
API int __stdcall QueryFullProcessImageNameA(HANDLE, u32, char *, u32 *);
API int __stdcall SymInitialize(HANDLE, const char *, int); API int __stdcall SymCleanup(HANDLE); API u32 __stdcall SymSetOptions(u32); API u32 __stdcall SymGetOptions();
API int __stdcall SymFromAddr(HANDLE, wide, wide *, void *); API int __stdcall SymFromName(HANDLE, const char *, void *); API int __stdcall SymGetSymFromAddr64(HANDLE, wide, wide *, void *);
API int __stdcall SymGetLineFromAddr64(HANDLE, wide, u32 *, void *); API wide __stdcall SymGetModuleBase64(HANDLE, wide); API int __stdcall SymGetModuleInfo64(HANDLE, wide, void *);
API wide __stdcall SymLoadModule64(HANDLE, HANDLE, const char *, const char *, wide, u32); API void *__stdcall SymFunctionTableAccess64(HANDLE, wide);
API int __stdcall EnumerateLoadedModules64(HANDLE, int (__stdcall *)(const char *, wide, u32, void *), void *);
API int __stdcall StackWalk64(u32, HANDLE, HANDLE, void *, void *, void *, void *, void *, void *); API u32 __stdcall UnDecorateSymbolName(const char *, char *, u32, u32);
API int __stdcall MiniDumpWriteDump(HANDLE, u32, HANDLE, u32, void *, void *, void *);
API int __stdcall EnumProcesses(u32 *, u32, u32 *); API int __stdcall EnumProcessModules(HANDLE, void **, u32, u32 *); API u32 __stdcall GetModuleBaseNameA(HANDLE, void *, char *, u32);
API u32 __stdcall GetModuleFileNameExW(HANDLE, void *, wchar_t *, u32); API int __stdcall GetModuleInformation(HANDLE, void *, void *, u32);

#define SEEN extern "C" __declspec(dllexport, noinline)
static const u32 NOT_THERE = 487, NOT_SUPPORTED = 50, NO_MORE = 18, BAD_LENGTH = 24, WRONG = 87, INFO = 88, ALWAYS = 0xffffffff;
static bool same(const char *one, const char *other) { while (*one && *one == *other) ++one, ++other; return *one == *other; }
static bool holds(const char *text, const char *part)
{
    for (; *text; ++text) { u32 i = 0; while (part[i] && text[i] == part[i]) ++i; if (!part[i]) return true; }
    return false;
}
static u32 length(const char *text) { u32 n = 0; while (text[n]) ++n; return n; }
static const char *file_name(const char *path) { const char *at = path; for (; *path; ++path) if (*path == '\\') at = path + 1; return at; }

struct alignas(8) Symbol { u32 size, type; wide unused[2]; u32 index, bytes; wide base; u32 flags, pad; wide value, address; u32 reg, scope, tag, name_length, room; char name[204]; };
struct alignas(8) Frame { wide words[33]; };
struct alignas(8) ModuleInfo { u32 size, pad; wide base; u32 image, stamp, sum, count, kind; char name[32], image_name[256], loaded_name[256], more[1200]; };

static char own[300];
static HANDLE process;
static Symbol symbol;
static const char *name_at(wide address, wide *away)
{
    symbol.size = INFO, symbol.room = 200;
    return SymFromAddr(process, address, away, &symbol) ? symbol.name : "?";
}

// -- Who called whom
static char stack[1000]; // the names of those that were found, innermost first
static void put(const char *text) { u32 n = length(stack); for (u32 i = 0; text[i] && n < sizeof stack - 2; ++i) stack[n++] = text[i]; stack[n++] = ' ', stack[n] = 0; }
static u32 traced, trace_named;
SEEN void report_inner()
{
    alignas(16) static unsigned char context[1300];
    static Frame frame;
    void *places[8] = {};
    RtlCaptureContext(context);
    begin_walk(frame.words, context);
    for (u32 i = 0; i < 12 && StackWalk64(MACHINE, process, GetCurrentThread(), &frame, context, nullptr, (void *)SymFunctionTableAccess64, (void *)SymGetModuleBase64, nullptr); ++i) {
        wide away = 0;
        put(name_at(frame.words[0], &away));
    }
    traced = RtlCaptureStackBackTrace(0, 8, places, nullptr);
    trace_named = traced > 1 && holds(name_at((size_type)places[0], nullptr), "report_inner") && holds(name_at((size_type)places[1], nullptr), "report_middle");
    keep_frame();
}
SEEN void report_middle() { report_inner(); keep_frame(); }
SEEN void report_outer() { report_middle(); keep_frame(); }

static u32 modules_told, own_told;
static int __stdcall tells_module(const char *name, wide base, u32 size, void *context)
{
    ++modules_told;
    own_told += base == (size_type)GetModuleHandleA(nullptr) && size > 0x1000 && same(file_name(name), file_name(own)) && context == &modules_told;
    return 1;
}
static void symbols()
{
    wide away = 99;
    say("nothing is known before SymInitialize", !SymFromAddr(process, (size_type)&report_outer, &away, &(symbol.size = INFO, symbol)));
    say("SymInitialize", SymInitialize(process, nullptr, 1) && !SymInitialize(process, nullptr, 1) && GetLastError() == WRONG);
    say("its options", SymSetOptions(0x12) == 0x12 && SymGetOptions() == 0x12);
    const wide place = (size_type)&report_outer;
    say("the name of a function", holds(name_at(place, &away), "report_outer") && !away && symbol.address == place && symbol.base == (size_type)GetModuleHandleA(nullptr) && symbol.name_length == length(symbol.name));
    say("and how far into it", holds(name_at(place + 1, &away), "report_outer") && away == 1);
    symbol.room = 4;
    say("a name that has too little room", SymFromAddr(process, place, nullptr, &symbol) && length(symbol.name) == 3 && symbol.name_length > 3);
    symbol.room = 200;
    say("a function by its name", SymFromName(process, "report_outer", &symbol) && symbol.address == place && !SymFromName(process, "nobody_has_this", &symbol));
    static struct alignas(8) { u32 size, pad; wide address; u32 bytes, flags, room; char name[100]; } old = {24, 0, 0, 0, 0, 100, ""};
    say("the older call", SymGetSymFromAddr64(process, place + 1, &away, &old) && holds(old.name, "report_outer") && old.address == place && away == 1);
    say("an address of nobody", !SymFromAddr(process, 16, &away, &symbol) && !SymGetModuleBase64(process, 16));
    u32 column = 0;
    say("no lines, and it says so", !SymGetLineFromAddr64(process, place, &column, stack) && GetLastError() == NOT_THERE);
    static ModuleInfo module;
    module.size = 36 + 32 + 256 + 256 + 4; // what the first versions had
    say("the module of an address", SymGetModuleBase64(process, place) == symbol.base && SymGetModuleInfo64(process, place, &module) && module.base == symbol.base && module.image > 0x1000 && same(file_name(module.image_name), file_name(own)));
    say("a module that is known already", SymLoadModule64(process, nullptr, own, nullptr, symbol.base, 0) == symbol.base);
    say("the modules one by one", EnumerateLoadedModules64(process, tells_module, &modules_told) && modules_told && own_told == 1);
    report_outer();
    say("the calls that led there", holds(stack, "report_inner") && holds(stack, "report_middle") && holds(stack, "report_outer"));
    if (failures) put("\n"), OutputDebugStringA(stack);
    say("the same without dbghelp", trace_named);
    char plain[100];
    say("a decorated name, plain", UnDecorateSymbolName("?draw@Ship@@QAEXXZ", plain, sizeof plain, 0x1000) == 10 && same(plain, "Ship::draw"));
    say("no picture of the memory, and it says so", !MiniDumpWriteDump(process, GetCurrentProcessId(), nullptr, 0, nullptr, nullptr, nullptr) && GetLastError() == NOT_SUPPORTED);
    say("SymCleanup", SymCleanup(process) && !SymCleanup(process));
}

// -- Processes, threads and modules
static u32 __stdcall waits(void *event) { return WaitForSingleObject(event, ALWAYS); }
struct ProcessEntry { u32 size, usage, id; size_type heap; u32 module, threads, parent; int priority; u32 flags; char file[260]; };
struct ThreadEntry { u32 size, usage, id, owner; int priority, delta; u32 flags; };
struct ModuleEntry { u32 size, id, owner, usage, own_usage; void *base; u32 bytes; void *module; char name[256], path[260]; };
static void lists()
{
    static ProcessEntry one;
    static ModuleEntry module;
    ThreadEntry thread = {sizeof thread};
    HANDLE event = CreateEventA(nullptr, 1, 0, nullptr);
    u32 other = 0, threads = 0, seen = 0, count = 0;
    HANDLE runs = CreateThread(nullptr, 0, waits, event, 0, &other), all = CreateToolhelp32Snapshot(2 | 4 | 8, 0);
    say("a snapshot", all && all != (HANDLE)~(size_type)0);
    one.size = 100;
    say("with room for nothing", !Process32First(all, &one) && GetLastError() == BAD_LENGTH);
    one.size = sizeof one;
    for (int more = Process32First(all, &one); more; more = Process32Next(all, &one)) if (++count, one.id == GetCurrentProcessId()) seen += same(one.file, file_name(own));
    say("has this program once, and none of the Mac's", seen == 1 && count == 1 && GetLastError() == NO_MORE);
    seen = 0;
    for (int more = Thread32First(all, &thread); more; more = Thread32Next(all, &thread)) ++threads, seen += thread.owner == GetCurrentProcessId() && (thread.id == other || thread.id == GetCurrentThreadId());
    say("and its threads", threads == 2 && seen == 2);
    module.size = sizeof module;
    say("and its modules, itself first", Module32First(all, &module) && module.base == GetModuleHandleA(nullptr) && same(module.name, file_name(own)) && same(module.path, own));
    while (Module32Next(all, &module)) {}
    say("until there are no more", GetLastError() == NO_MORE);
    say("and it is closed", CloseHandle(all) && !Process32First(all, &one));
    SetEvent(event), WaitForSingleObject(runs, ALWAYS), CloseHandle(runs), CloseHandle(event);

    u32 ids[8] = {}, bytes = 0;
    say("EnumProcesses", EnumProcesses(ids, sizeof ids, &bytes) && bytes == 4 && ids[0] == GetCurrentProcessId());
    void *bases[8] = {};
    say("EnumProcessModules", EnumProcessModules(process, bases, sizeof bases, &bytes) && bytes >= sizeof(void *) && bases[0] == GetModuleHandleA(nullptr));
    char name[300];
    wchar_t wide_name[300];
    say("the name of a module", GetModuleBaseNameA(process, bases[0], name, sizeof name) == length(file_name(own)) && same(name, file_name(own)));
    say("and its path", GetModuleFileNameExW(process, nullptr, wide_name, 300) == length(own) && wide_name[0] == (wchar_t)own[0]);
    struct { void *base; u32 size; void *entry; } info = {};
    say("and its size", GetModuleInformation(process, bases[0], &info, sizeof info) && info.base == bases[0] && info.size > 0x1000 && info.entry > info.base);
    HANDLE itself = OpenProcess(0x410, 0, GetCurrentProcessId());
    u32 room = sizeof name, little = 3;
    say("OpenProcess of itself", itself && GetProcessId(itself) == GetCurrentProcessId() && QueryFullProcessImageNameA(itself, 0, name, &room) && same(name, own) && room == length(own));
    say("with too little room", !QueryFullProcessImageNameA(itself, 0, name, &little) && GetLastError() == 122);
    CloseHandle(itself);
    say("a process that is none of the game's", !OpenProcess(0x410, 0, 1) && GetLastError() == WRONG);
}

extern "C" void __stdcall start()
{
    process = GetCurrentProcess();
    GetModuleFileNameA(nullptr, own, sizeof own);
    symbols(), lists();
    ExitProcess(failures);
}
