// The clipboard of 32-bit programs: its blocks are in their own memory, bitmaps and palettes are handles.
#include "bridge_windows.h"
#include "../../kit/src/window/clipboard.h"

static const bool blocks_are_the_programs = [] {
    kit_clipboard_memory = {[](size_t bytes) -> HANDLE { const uint32_t block = guest_alloc(static_cast<uint32_t>(bytes)); return block ? pointer(block) : nullptr; },
                            [](HANDLE block) { guest_free(guest_address(block)); }, [](HANDLE block) -> size_t { return guest_size(guest_address(block)); }};
    return true;
}();

static HANDLE own_number(uint32_t number) { return reinterpret_cast<HANDLE>(static_cast<uintptr_t>(number)); }
static bool is_drawing(UINT format) { return format == CF_BITMAP || format == CF_PALETTE; } // others of the kind are the program's own numbers

static void bridge_SetClipboardData(Cpu *c)
{
    const uint32_t format = argument(c, 0), data = argument(c, 1);
    HANDLE block = !data ? nullptr : is_drawing(format) ? object_or_number(data) : kit_clipboard_is_object(format) ? own_number(data) : pointer(data);
    finish(c, SetClipboardData(format, block) ? data : 0, 2);
}
static void bridge_GetClipboardData(Cpu *c)
{
    const uint32_t format = argument(c, 0);
    HANDLE data = GetClipboardData(format);
    finish(c, !data ? 0 : is_drawing(format) ? number_of(data) : kit_clipboard_is_object(format) ? static_cast<uint32_t>(reinterpret_cast<uintptr_t>(data)) : guest_address(data), 1);
}

BRIDGE_TABLE(guest_bridge_clipboard) {
    CALL(OpenClipboard), CALL(CloseClipboard), CALL(EmptyClipboard), OWN(SetClipboardData), OWN(GetClipboardData), CALL(IsClipboardFormatAvailable), CALL(EnumClipboardFormats), CALL(CountClipboardFormats),
    {"GetPriorityClipboardFormat", [](Cpu *c) { finish(c, static_cast<uint32_t>(GetPriorityClipboardFormat(pointer<UINT>(argument(c, 0)), static_cast<int>(argument(c, 1)))), 2); }},
    CALL(GetClipboardSequenceNumber), CALL(GetClipboardOwner), CALL(GetOpenClipboardWindow), CALL(GetClipboardViewer), CALL(SetClipboardViewer), CALL(ChangeClipboardChain),
    CALL(AddClipboardFormatListener), CALL(RemoveClipboardFormatListener), CALL(RegisterClipboardFormatA), CALL(RegisterClipboardFormatW), CALL(GetClipboardFormatNameA), CALL(GetClipboardFormatNameW),
    {nullptr, nullptr},
};
