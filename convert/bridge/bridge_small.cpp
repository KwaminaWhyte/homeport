// Small calls that a few games make, most of them the wide ones beside calls that are elsewhere.
#include "bridge_absent.h"
#include "bridge_windows.h"

#include <winver.h>

#include <algorithm>
#include <cwctype>
#include <map>
#include <xlocale.h>

namespace {

uint32_t windows(const char *name, std::initializer_list<uint32_t> arguments) { return guest_callback(bridge_address(name), arguments.begin(), static_cast<int>(arguments.size())); }
template <size_t Arguments> void same_as(Cpu *c, const char *name) // the other version of a call does not differ
{
    uint32_t all[Arguments];
    for (size_t i = 0; i < Arguments; ++i) all[i] = argument(c, i);
    finish(c, guest_callback(bridge_address(name), all, Arguments), Arguments);
}

// Letters
locale_t letters()
{
    static locale_t all = newlocale(LC_CTYPE_MASK, "en_US.UTF-8", nullptr);
    return all;
}
// The Mac's header looks ASCII up in a table of 32-bit letters by itself, and gets that wrong with the 16-bit wchar_t of these files.
template <bool Upper> uint16_t changed(uint16_t letter)
{
    if (letter > 0x7f) return static_cast<uint16_t>(Upper ? towupper_l(letter, letters()) : towlower_l(letter, letters()));
    return letter >= (Upper ? 'a' : 'A') && letter <= (Upper ? 'z' : 'Z') ? letter ^ 0x20 : letter;
}
template <bool Upper> void change_letters(Cpu *c) // of a text, or one letter in place of the address
{
    uint32_t text = argument(c, 0);
    if (text < 0x10000) return finish(c, changed<Upper>(static_cast<uint16_t>(text)), 1);
    for (uint32_t at = text; M16(at); at += 2) M16(at) = changed<Upper>(M16(at));
    finish(c, text, 1);
}
template <bool Upper> void change_letters_buffer(Cpu *c)
{
    for (uint32_t i = 0; i < argument(c, 1); ++i) {
        uint16_t &letter = M16(argument(c, 0) + i * 2);
        letter = changed<Upper>(letter);
    }
    finish(c, argument(c, 1), 2);
}
void bridge_CharNextW(Cpu *c) // at the end of the text it stays there
{
    const uint32_t text = argument(c, 0);
    finish(c, text && M16(text) ? text + 2 : text, 1);
}
void bridge_CharPrevW(Cpu *c)
{
    const uint32_t start = argument(c, 0), now = argument(c, 1);
    finish(c, now > start ? now - 2 : start, 2);
}
void bridge_LoadStringW(Cpu *c)
{
    static std::map<const WCHAR *, uint32_t> outside; // texts of the program's own file, which the kit has elsewhere
    const uint32_t out = argument(c, 2), room = argument(c, 3);
    if (!out || room) return finish(c, static_cast<uint32_t>(LoadStringW(take<HINSTANCE>(argument(c, 0)), argument(c, 1), out ? pointer<WCHAR>(out) : nullptr, static_cast<int>(room))), 4);
    const WCHAR *text = nullptr; // with no room it is asked where the text itself is, which has no zero at its end
    const int length = LoadStringW(take<HINSTANCE>(argument(c, 0)), argument(c, 1), reinterpret_cast<WCHAR *>(&text), 0);
    uint32_t &place = outside[text];
    if (!place && text) place = in_guest(text) ? guest_address(text) : guest_copy(text, static_cast<size_t>(length) * 2);
    M32(out) = place;
    finish(c, static_cast<uint32_t>(length), 4);
}
template <int (*Is)(wint_t, locale_t)> void letter_is(Cpu *c) { finish(c, Is(argument(c, 0) & 0xffff, letters()) != 0, 1); }
void bridge_VkKeyScanW(Cpu *c)
{
    WCHAR letter = static_cast<WCHAR>(argument(c, 0));
    char plain = 0;
    BOOL lost = FALSE;
    WideCharToMultiByte(CP_ACP, 0, &letter, 1, &plain, 1, nullptr, &lost);
    finish(c, static_cast<uint32_t>(lost ? -1 : VkKeyScanA(plain)), 1);
}
void bridge_ToUnicodeEx(Cpu *c)
{
    finish(c, static_cast<uint32_t>(ToUnicode(argument(c, 0), argument(c, 1), argument(c, 2) ? pointer<BYTE>(argument(c, 2)) : nullptr, pointer<WCHAR>(argument(c, 3)), static_cast<int>(argument(c, 4)), argument(c, 5))), 7);
}
void bridge_FoldStringW(Cpu *c)
{
    enum : uint32_t { COMPATIBLE = 0x10, DIGITS = 0x80, FULL_FIRST = 0xff01, FULL_LAST = 0xff5e, FULL_ZERO = 0xff10, ARABIC_ZERO = 0x660, SPACE = 0x3000 };
    uint32_t flags = argument(c, 0), from = argument(c, 1), length = argument(c, 2), to = argument(c, 3), room = argument(c, 4);
    if (length == UINT32_MAX) for (length = 0; M16(from + length++ * 2);) {}
    if (!room) return finish(c, length, 5);
    if (room < length) return SetLastError(ERROR_INSUFFICIENT_BUFFER), finish(c, 0, 5);
    for (uint32_t i = 0; i < length; ++i) {
        uint32_t letter = M16(from + i * 2);
        if (flags & COMPATIBLE && letter >= FULL_FIRST && letter <= FULL_LAST) letter -= FULL_FIRST - '!';
        else if (flags & COMPATIBLE && letter == SPACE) letter = ' ';
        else if (flags & DIGITS && letter - FULL_ZERO < 10) letter -= FULL_ZERO - '0';
        else if (flags & DIGITS && letter - ARABIC_ZERO < 10) letter -= ARABIC_ZERO - '0';
        M16(to + i * 2) = static_cast<uint16_t>(letter);
    }
    finish(c, length, 5);
}

// Windows
void bridge_AnimateWindow(Cpu *c) // at once
{
    enum : uint32_t { HIDE = 0x10000, ACTIVATE = 0x20000 };
    HWND hwnd = take<HWND>(argument(c, 0));
    uint32_t how = argument(c, 2);
    if (!IsWindow(hwnd) || IsWindowVisible(hwnd) == !(how & HIDE)) return finish(c, 0, 3);
    ShowWindow(hwnd, how & HIDE ? SW_HIDE : how & ACTIVATE ? SW_SHOW : SW_SHOWNA);
    finish(c, 1, 3);
}
void bridge_FlashWindowEx(Cpu *c)
{
    uint32_t in = argument(c, 0);
    finish(c, static_cast<uint32_t>(FlashWindow(take<HWND>(M32(in + 4)), M32(in + 8) != 0)), 1);
}
void bridge_GetQueueStatus(Cpu *c) // the kit does not tell the kinds of messages apart
{
    MSG message;
    uint32_t waits = PeekMessageA(&message, nullptr, 0, 0, PM_NOREMOVE) ? argument(c, 0) & 0xffff : 0;
    finish(c, waits | waits << 16, 1);
}
void bridge_GetWindowInfo(Cpu *c)
{
    enum : uint32_t { SIZE_ = 60 };
    HWND hwnd = take<HWND>(argument(c, 0));
    uint32_t out = argument(c, 1);
    RECT outer, inner;
    if (!out || !GetWindowRect(hwnd, &outer) || !GetClientRect(hwnd, &inner)) return finish(c, 0, 2);
    POINT corner = {0, 0};
    ClientToScreen(hwnd, &corner);
    OffsetRect(&inner, corner.x, corner.y);
    M32(out) = SIZE_, *pointer<RECT>(out + 4) = outer, *pointer<RECT>(out + 20) = inner;
    M32(out + 36) = static_cast<uint32_t>(GetWindowLongA(hwnd, GWL_STYLE)), M32(out + 40) = static_cast<uint32_t>(GetWindowLongA(hwnd, GWL_EXSTYLE)), M32(out + 44) = GetForegroundWindow() == hwnd;
    M32(out + 48) = M32(out + 52) = static_cast<uint32_t>(inner.left - outer.left);
    M16(out + 56) = static_cast<uint16_t>(GetClassLongPtrA(hwnd, GCW_ATOM)), M16(out + 58) = 0x0a00; // made for Windows 10
    finish(c, 1, 2);
}
template <decltype(&SetViewportExtEx) Set, decltype(&GetViewportExtEx) Get> void scale_extent(Cpu *c)
{
    HDC dc = take<HDC>(argument(c, 0));
    SIZE size;
    auto number = [&](size_t i) { return static_cast<int>(argument(c, i)); };
    if (!number(2) || !number(4) || !Get(dc, &size)) return finish(c, 0, 6);
    if (argument(c, 5)) *pointer<SIZE>(argument(c, 5)) = size;
    finish(c, static_cast<uint32_t>(Set(dc, size.cx * number(1) / number(2), size.cy * number(3) / number(4), nullptr)), 6);
}

// MIDI messages of any length: the 32-bit header is 64 bytes, with the address and the size first and the flags at 16.
MIDIHDR midi_header(uint32_t at)
{
    MIDIHDR header = {};
    header.lpData = M32(at) ? pointer<char>(M32(at)) : nullptr, header.dwBufferLength = M32(at + 4), header.dwBytesRecorded = M32(at + 8), header.dwFlags = M32(at + 16);
    return header;
}
template <auto F> void with_midi_header(Cpu *c)
{
    enum : uint32_t { SIZE_ = 52 }; // Windows takes the shorter one of 3.1 too
    uint32_t at = argument(c, 1);
    if (!at || argument(c, 2) < SIZE_) return finish(c, MMSYSERR_INVALPARAM, 3);
    MIDIHDR header = midi_header(at);
    MMRESULT result = F(take<HMIDIOUT>(argument(c, 0)), &header, sizeof header);
    M32(at + 16) = header.dwFlags;
    finish(c, result, 3);
}

void bridge_UuidToStringW(Cpu *c)
{
    uint32_t place = guest_alloc(4);
    windows("UuidToStringA", {argument(c, 0), place});
    M32(argument(c, 1)) = guest_wide(pointer<char>(M32(place)));
    guest_free(M32(place)), guest_free(place);
    finish(c, 0, 2);
}
void bridge_UuidFromStringW(Cpu *c)
{
    uint32_t text = argument(c, 0) ? guest_copy(ansi_text(argument(c, 0)).c_str(), ansi_text(argument(c, 0)).size() + 1) : 0, result = windows("UuidFromStringA", {text, argument(c, 1)});
    guest_free(text);
    finish(c, result, 2);
}
void bridge_StringFromGUID2(Cpu *c)
{
    enum : uint32_t { LETTERS = 39 };
    if (argument(c, 2) < LETTERS) return finish(c, 0, 3);
    uint32_t place = guest_alloc(4);
    windows("StringFromCLSID", {argument(c, 0), place});
    std::memcpy(&M8(argument(c, 1)), &M8(M32(place)), LETTERS * 2);
    guest_task_free(M32(place)), guest_free(place);
    finish(c, LETTERS, 3);
}
template <size_t Out, size_t Arguments> void no_document(Cpu *c)
{
    kit_absent("an OLE document", "programs do not embed each other's documents here");
    if (Out < Arguments && argument(c, Out)) M32(argument(c, Out)) = 0;
    finish(c, static_cast<uint32_t>(E_NOTIMPL), Arguments);
}

// A thread for sound asks to go before others. Threads take turns here, so it is told yes and nothing changes.
void sound_thread(Cpu *c)
{
    if (argument(c, 1)) M32(argument(c, 1)) = 1;
    finish(c, argument(c, 1) ? 0x4176 : 0, 2);
}

} // namespace

BRIDGE_TABLE(guest_bridge_small) {
    {"CharUpperW", change_letters<true>}, {"CharLowerW", change_letters<false>}, {"CharUpperBuffW", change_letters_buffer<true>}, {"CharLowerBuffW", change_letters_buffer<false>},
    {"IsCharAlphaW", letter_is<iswalpha_l>}, {"IsCharAlphaNumericW", letter_is<iswalnum_l>}, {"IsCharUpperW", letter_is<iswupper_l>}, {"IsCharLowerW", letter_is<iswlower_l>},
    OWN(CharNextW), OWN(CharPrevW), OWN(LoadStringW), OWN(VkKeyScanW), OWN(ToUnicodeEx), OWN(FoldStringW), CALL(VerQueryValueW),
    {"PostThreadMessageW", [](Cpu *c) { same_as<4>(c, "PostThreadMessageA"); }}, {"CreateAcceleratorTableW", [](Cpu *c) { same_as<2>(c, "CreateAcceleratorTableA"); }},
    {"SHBrowseForFolder", [](Cpu *c) { same_as<1>(c, "SHBrowseForFolderA"); }}, {"SHGetPathFromIDList", [](Cpu *c) { same_as<2>(c, "SHGetPathFromIDListA"); }},
    OWN(AnimateWindow), OWN(FlashWindowEx), OWN(GetQueueStatus), OWN(GetWindowInfo), CALL(InvalidateRgn), CALL(ExcludeUpdateRgn), {"SetMessageQueue", [](Cpu *c) { finish(c, 1, 1); }},
    CALL(TabbedTextOutA), CALL(GetTabbedTextExtentA), ABSENT(WinHelpW, 4, 0, ERROR_NOT_SUPPORTED, "help files are not shown"),
    {"ScaleViewportExtEx", scale_extent<SetViewportExtEx, GetViewportExtEx>}, {"ScaleWindowExtEx", scale_extent<SetWindowExtEx, GetWindowExtEx>},
    {"midiOutLongMsg", with_midi_header<midiOutLongMsg>}, {"midiOutPrepareHeader", with_midi_header<midiOutPrepareHeader>}, {"midiOutUnprepareHeader", with_midi_header<midiOutUnprepareHeader>},
    OWN(UuidToStringW), {"RpcStringFreeW", [](Cpu *c) { same_as<1>(c, "RpcStringFreeA"); }}, OWN(UuidFromStringW), OWN(StringFromGUID2),
    ABSENT(DelayLoadFailureHook, 2, 0, ERROR_PROC_NOT_FOUND, "a library that Windows itself loads late is not here"),
    {"StgCreateDocfileOnILockBytes", no_document<3, 4>}, {"CreateILockBytesOnHGlobal", no_document<2, 3>}, {"CreateBindCtx", no_document<1, 2>}, {"OleCreate", no_document<6, 7>}, {"OleDraw", no_document<4, 4>},
    {"OleSetContainedObject", no_document<2, 2>}, ABSENT(OleGetIconOfClass, 3, 0, NO_ERROR, "programs do not embed each other's documents here"), {"CoFreeUnusedLibraries", [](Cpu *c) { finish(c, 0, 0); }},
    ABSENT(OleUIObjectPropertiesA, 1, 0, NO_ERROR, "programs do not embed each other's documents here"), ABSENT(OleUIObjectPropertiesW, 1, 0, NO_ERROR, "programs do not embed each other's documents here"),
    {"AvSetMmThreadCharacteristicsA", sound_thread}, {"AvSetMmThreadCharacteristicsW", sound_thread}, {"AvRevertMmThreadCharacteristics", [](Cpu *c) { finish(c, 1, 1); }},
    {nullptr, nullptr},
};
