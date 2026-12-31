// The console of 32-bit programs: the kit's (kit/src/platform/posix/console.c), whose structures are the same for both sizes.
#include "bridge.h"
#include "threads.h"
#include "last_words.h"
#include "pipe_waits.h"
#include "../../kit/src/platform/posix/console.h"

SAME_LAYOUT(SMALL_RECT, 8);
SAME_LAYOUT(CONSOLE_SCREEN_BUFFER_INFO, 22);
SAME_LAYOUT(CONSOLE_CURSOR_INFO, 8);
SAME_LAYOUT(CHAR_INFO, 4);
SAME_LAYOUT(INPUT_RECORD, 20);

void guest_standard_console(int which, HANDLE handle); // bridge_kernel.cpp

static void bridge_AllocConsole(Cpu *c)
{
    const BOOL made = AllocConsole();
    for (int i = 0; made && i < 3; ++i) guest_standard_console(i, kit_console_handle(i ? 2 : 1));
    finish(c, made, 0);
}
// What a console is told is kept for the report too: nobody may read it where it goes.
template <bool Wide> static void write_console(Cpu *c)
{
    const void *text = argument(c, 1) ? pointer(argument(c, 1)) : nullptr;
    Wide ? last_words_lost_wide(text, argument(c, 2)) : last_words_lost(text, argument(c, 2));
    automatic<Wide ? WriteConsoleW : WriteConsoleA>(c);
}
template <bool Wide> static void read_console(Cpu *c)
{
    if (const int typed = kit_console_typed(take<HANDLE>(argument(c, 0))); typed >= 0) pipes::wait(typed, false);
    automatic<Wide ? ReadConsoleW : ReadConsoleA, 1 << 1>(c);
}

BRIDGE_TABLE(guest_bridge_console) {
    OWN(AllocConsole), CALL(FreeConsole), CALL(AttachConsole), CALL(GetConsoleWindow), CALL(GetConsoleProcessList), CALL(GetConsoleMode), CALL(SetConsoleMode),
    CALL(GetConsoleCP), CALL(GetConsoleOutputCP), CALL(SetConsoleCP), CALL(SetConsoleOutputCP), CALL(GetConsoleTitleA), CALL(GetConsoleTitleW), CALL(SetConsoleTitleA), CALL(SetConsoleTitleW),
    {"WriteConsoleA", write_console<false>}, {"WriteConsoleW", write_console<true>}, {"ReadConsoleA", read_console<false>}, {"ReadConsoleW", read_console<true>},
    CALL(GetConsoleScreenBufferInfo), CALL(SetConsoleScreenBufferSize), CALL(SetConsoleWindowInfo), CALL(GetLargestConsoleWindowSize), CALL(SetConsoleTextAttribute),
    CALL(SetConsoleCursorPosition), CALL(GetConsoleCursorInfo), CALL(SetConsoleCursorInfo), CALL(FillConsoleOutputCharacterA), CALL(FillConsoleOutputCharacterW),
    CALL(FillConsoleOutputAttribute), CALL(WriteConsoleOutputCharacterA), CALL(WriteConsoleOutputCharacterW), CALL(WriteConsoleOutputAttribute), CALL(ReadConsoleOutputCharacterA),
    CALL(ReadConsoleOutputCharacterW), CALL(ReadConsoleOutputAttribute), CALL(WriteConsoleOutputA), CALL(WriteConsoleOutputW), CALL(ReadConsoleOutputA), CALL(ReadConsoleOutputW),
    CALL(ScrollConsoleScreenBufferA), CALL(ScrollConsoleScreenBufferW), CALL(GetNumberOfConsoleInputEvents), CALL(PeekConsoleInputA), CALL(PeekConsoleInputW),
    CALL(ReadConsoleInputA), CALL(ReadConsoleInputW), CALL(WriteConsoleInputA), CALL(WriteConsoleInputW), CALL(FlushConsoleInputBuffer),
    {nullptr, nullptr},
};
