// The common dialogs for colors, fonts and folders, whole operations on files, and the common controls that a call makes.
#include "bridge_controls.h"
#include "bridge_windows.h"

#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>

#include <algorithm>
#include <cstring>
#include <vector>

extern "C" bool kit_choose_folder(HWND owner, const char *title, const char *start, char *out, size_t size);

namespace {

int at(uint32_t block, uint32_t offset) { return static_cast<int>(M32(block + offset)); }
std::string text_of(uint32_t address, bool wide) { return !address ? std::string() : wide ? ansi_text(address) : std::string(pointer<char>(address)); }

// CHOOSECOLOR has 36 bytes; the narrow and the wide one differ only in the name of a template.
void choose_color(Cpu *c)
{
    const uint32_t io = argument(c, 0);
    CHOOSECOLORA about = {};
    about.lStructSize = io && M32(io) >= 36 ? sizeof about : 0;
    if (io) about.hwndOwner = take<HWND>(M32(io + 4)), about.rgbResult = M32(io + 12), about.lpCustColors = pointer<COLORREF>(M32(io + 16)), about.Flags = M32(io + 20);
    const BOOL good = ChooseColorA(&about);
    if (good) M32(io + 12) = about.rgbResult;
    finish(c, static_cast<uint32_t>(good), 1);
}

// CHOOSEFONT has 60 bytes.
template <bool Wide> void choose_font(Cpu *c)
{
    const uint32_t io = argument(c, 0);
    CHOOSEFONTA about = {};
    LOGFONTA font = {};
    char style[64] = "";
    about.lStructSize = io && M32(io) >= 60 ? sizeof about : 0;
    const uint32_t log = io ? M32(io + 12) : 0, name = io ? M32(io + 44) : 0;
    if (io) {
        about.hwndOwner = take<HWND>(M32(io + 4)), about.lpLogFont = log ? &font : nullptr, about.Flags = M32(io + 20), about.rgbColors = M32(io + 24);
        about.lpszStyle = name ? style : nullptr, about.nSizeMin = at(io, 52), about.nSizeMax = at(io, 56);
        if (name && about.Flags & CF_USESTYLE) strlcpy(style, text_of(name, Wide).c_str(), sizeof style);
    }
    if (log) std::memcpy(&font, &M8(log), offsetof(LOGFONTA, lfFaceName)), strlcpy(font.lfFaceName, text_of(log + offsetof(LOGFONTA, lfFaceName), Wide).c_str(), sizeof font.lfFaceName);
    const BOOL good = ChooseFontA(&about);
    if (good) {
        const uint32_t face = log + offsetof(LOGFONTA, lfFaceName);
        std::memcpy(&M8(log), &font, offsetof(LOGFONTA, lfFaceName));
        if (Wide) put_wide(font.lfFaceName, face, LF_FACESIZE);
        else std::memcpy(&M8(face), font.lfFaceName, LF_FACESIZE);
        if (name && about.Flags & CF_USESTYLE) {
            if (Wide) put_wide(style, name, LF_FACESIZE);
            else strlcpy(pointer<char>(name), style, LF_FACESIZE);
        }
        M32(io + 16) = static_cast<uint32_t>(about.iPointSize), M32(io + 24) = about.rgbColors, M16(io + 48) = about.nFontType;
    }
    finish(c, static_cast<uint32_t>(good), 1);
}

// BROWSEINFO: the owner, a place to begin, room for a name, a title, flags, a function of the program with a value, a picture's number.
template <bool Wide> void browse_for_folder(Cpu *c)
{
    const uint32_t io = argument(c, 0);
    char path[MAX_PATH] = "";
    if (!io || !kit_choose_folder(take<HWND>(M32(io)), text_of(M32(io + 12), Wide).c_str(), nullptr, path, sizeof path)) return finish(c, 0, 1);
    if (const uint32_t out = M32(io + 8)) {
        const char *last = std::strrchr(path, '\\');
        if (Wide) put_wide(last && last[1] ? last + 1 : path, out, MAX_PATH);
        else strlcpy(pointer<char>(out), last && last[1] ? last + 1 : path, MAX_PATH);
    }
    M32(io + 28) = 0;
    finish(c, path_as_list(path), 1);
}

// SHFILEOPSTRUCT is packed on 32-bit Windows: what follows the 16 bits of flags is not at a multiple of 4.
template <class Structure, auto Call, class Letter> void file_operation(Cpu *c)
{
    const uint32_t io = argument(c, 0);
    if (!io) return finish(c, ERROR_INVALID_PARAMETER, 1);
    Structure about = {};
    about.hwnd = take<HWND>(M32(io)), about.wFunc = M32(io + 4), about.pFrom = pointer<Letter>(M32(io + 8)), about.pTo = pointer<Letter>(M32(io + 12)), about.fFlags = M16(io + 16);
    const int result = Call(&about);
    const uint32_t aborted = static_cast<uint32_t>(about.fAnyOperationsAborted), none = 0;
    std::memcpy(&M8(io + 18), &aborted, 4), std::memcpy(&M8(io + 22), &none, 4);
    finish(c, static_cast<uint32_t>(result), 1);
}

template <bool Wide> void status_window(Cpu *c)
{
    const uint32_t text = argument(c, 1);
    finish(c, number_of(CreateStatusWindowA(static_cast<LONG>(argument(c, 0)), text ? text_of(text, Wide).c_str() : nullptr, take<HWND>(argument(c, 2)), argument(c, 3))), 4);
}

void up_down_control(Cpu *c)
{
    const auto number = [&](int i) { return static_cast<int>(argument(c, i)); };
    finish(c, number_of(CreateUpDownControl(argument(c, 0), number(1), number(2), number(3), number(4), take<HWND>(argument(c, 5)), number(6), take<HINSTANCE>(argument(c, 7)), take<HWND>(argument(c, 8)),
                                            number(9), number(10), number(11))), 12);
}

void tool_bar(Cpu *c)
{
    const auto number = [&](int i) { return static_cast<int>(argument(c, i)); };
    const uint32_t instance = argument(c, 4), bitmap = argument(c, 5), from = argument(c, 6);
    std::vector<TBBUTTON> buttons;
    for (int i = 0; from && i < number(7); ++i) buttons.push_back(tool_button_at(from + static_cast<uint32_t>(i) * std::max(argument(c, 12), 20u)));
    const HWND made = CreateToolbarEx(take<HWND>(argument(c, 0)), argument(c, 1), argument(c, 2), number(3), instance == 0xffffffffu ? HINST_COMMCTRL : take<HINSTANCE>(instance),
                                      instance ? bitmap : reinterpret_cast<UINT_PTR>(object_or_number(bitmap)), buttons.data(), static_cast<int>(buttons.size()), number(8), number(9), number(10), number(11), sizeof(TBBUTTON));
    finish(c, number_of(made), 13);
}

} // namespace

BRIDGE_TABLE(guest_bridge_choose) {
    {"ChooseColorA", choose_color}, {"ChooseColorW", choose_color}, {"ChooseFontA", choose_font<false>}, {"ChooseFontW", choose_font<true>},
    {"SHBrowseForFolderA", browse_for_folder<false>}, {"SHBrowseForFolderW", browse_for_folder<true>},
    {"SHFileOperationA", file_operation<SHFILEOPSTRUCTA, SHFileOperationA, char>}, {"SHFileOperationW", file_operation<SHFILEOPSTRUCTW, SHFileOperationW, WCHAR>},
    {"CreateStatusWindowA", status_window<false>}, {"COMCTL32#6", status_window<false>}, {"CreateStatusWindowW", status_window<true>},
    {"CreateUpDownControl", up_down_control}, {"COMCTL32#16", up_down_control}, {"CreateToolbarEx", tool_bar},
    {nullptr, nullptr},
};
