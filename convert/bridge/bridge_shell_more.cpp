// Windows' own dialogs, the places that the shell knows, and small calls of OLE, RPC, input methods and sound.
#include "bridge_absent.h"
#include "bridge_windows.h"
#include "ole_places.h"

#include <commdlg.h>
#include <imm.h>
#include <shellapi.h>
#include <shlobj.h>
#include <wincrypt.h>
#include <winver.h>

#include <algorithm>

extern "C" DWORD kit_dialog_error;
SAME_LAYOUT(COMPOSITIONFORM, 28);
SAME_LAYOUT(CANDIDATEFORM, 32);
SAME_LAYOUT(LOGFONTW, 92);

namespace {

uint32_t windows(const char *name, std::initializer_list<uint32_t> arguments) { return guest_callback(bridge_address(name), arguments.begin(), static_cast<int>(arguments.size())); }

// Choosing a file. The 32-bit OPENFILENAME is 76 bytes, or 88 with the fields of Windows 2000.

std::string joined(uint32_t list, bool wide) // the filters: texts with a 0 after each, and one more after the last
{
    std::string out;
    if (!list) return out;
    for (uint32_t at = list; wide ? M16(at) : M8(at);) {
        std::string one = wide ? ansi_text(at) : pointer<char>(at);
        out += one, out += '\0';
        at += wide ? 2 * (static_cast<uint32_t>(MultiByteToWideChar(CP_ACP, 0, one.c_str(), -1, nullptr, 0))) : static_cast<uint32_t>(one.size()) + 1;
    }
    return out + '\0';
}
template <auto F, bool Wide> void choose_file(Cpu *c)
{
    uint32_t io = argument(c, 0);
    auto text = [&](uint32_t offset) { uint32_t at = M32(io + offset); return !at ? std::string() : Wide ? ansi_text(at) : std::string(pointer<char>(at)); };
    std::string filter = joined(M32(io + 12), Wide), folder = text(44), title = text(48), extension = text(60), file = text(28), name;
    uint32_t room = M32(io + 32), name_room = M32(io + 40);
    file.resize(std::max<size_t>(room, file.size() + 1)), name.resize(std::max(name_room, 1u));
    OPENFILENAMEA dialog = {};
    dialog.lStructSize = sizeof dialog, dialog.hwndOwner = take<HWND>(M32(io + 4)), dialog.lpstrFilter = M32(io + 12) ? filter.c_str() : nullptr, dialog.nFilterIndex = M32(io + 24);
    dialog.lpstrFile = file.data(), dialog.nMaxFile = static_cast<DWORD>(file.size()), dialog.lpstrFileTitle = name_room ? name.data() : nullptr, dialog.nMaxFileTitle = name_room;
    dialog.lpstrInitialDir = M32(io + 44) ? folder.c_str() : nullptr, dialog.lpstrTitle = M32(io + 48) ? title.c_str() : nullptr, dialog.lpstrDefExt = M32(io + 60) ? extension.c_str() : nullptr;
    dialog.Flags = M32(io + 52) & ~static_cast<DWORD>(OFN_ENABLEHOOK | 0x40 /* OFN_ENABLETEMPLATE */); // the Mac's own window takes no parts of the program's
    BOOL good = F(&dialog);
    if (good) {
        auto give = [](uint32_t to, const char *from, uint32_t size) { if (Wide) put_wide(from, to, size); else if (to && size) std::snprintf(pointer<char>(to), size, "%s", from); };
        if (std::strlen(file.c_str()) >= room) good = FALSE, kit_dialog_error = FNERR_BUFFERTOOSMALL;
        else give(M32(io + 28), file.c_str(), room);
        if (M32(io + 36)) give(M32(io + 36), name.c_str(), name_room);
        M32(io + 24) = dialog.nFilterIndex, M32(io + 52) = dialog.Flags, M16(io + 56) = dialog.nFileOffset, M16(io + 58) = dialog.nFileExtension;
    }
    finish(c, static_cast<uint32_t>(good), 1);
}
void bridge_CommDlgExtendedError(Cpu *c) { finish(c, CommDlgExtendedError(), 0); }
template <uint32_t Error> void no_dialog(Cpu *c)
{
    kit_absent("a common dialog", "this one is not here; the program is told that it failed");
    kit_dialog_error = Error;
    finish(c, 0, 1);
}
template <bool Wide> void file_title(Cpu *c)
{
    std::string path = Wide ? ansi_text(argument(c, 0)) : pointer<char>(argument(c, 0));
    uint32_t out = argument(c, 1), room = argument(c, 2) & 0xffff;
    path.erase(0, path.find_last_of("\\/:") + 1);
    if (path.empty()) return finish(c, UINT32_MAX, 3);
    if (!out || room <= path.size()) return finish(c, path.size() + 1, 3);
    if (Wide) put_wide(path.c_str(), out, room);
    else std::memcpy(&M8(out), path.c_str(), path.size() + 1);
    finish(c, 0, 3);
}

// Places as item lists: one item that holds the path, and an empty one.
enum : uint32_t { ITEM_MARK = 0x6b69 };
} // namespace
uint32_t path_as_list(const char *path)
{
    const auto length = static_cast<uint32_t>(std::strlen(path) + 1);
    const uint32_t list = guest_task_alloc(length + 6);
    if (list) M16(list) = static_cast<uint16_t>(length + 4), M16(list + 2) = ITEM_MARK, std::memcpy(&M8(list + 4), path, length), M16(list + 4 + length) = 0;
    return list;
}
namespace {
void bridge_SHGetSpecialFolderLocation(Cpu *c)
{
    char path[MAX_PATH] = "";
    uint32_t out = argument(c, 2);
    M32(out) = 0;
    if (HRESULT result = SHGetFolderPathA(nullptr, static_cast<int>(argument(c, 1)), nullptr, 0, path); result != S_OK) return finish(c, static_cast<uint32_t>(result), 3);
    M32(out) = path_as_list(path);
    finish(c, M32(out) ? 0 : static_cast<uint32_t>(E_OUTOFMEMORY), 3);
}
template <bool Wide> void path_from_list(Cpu *c)
{
    uint32_t list = argument(c, 0), out = argument(c, 1);
    bool good = list && out && M16(list) > 4 && M16(list + 2) == ITEM_MARK;
    if (good && Wide) put_wide(pointer<char>(list + 4), out, MAX_PATH);
    else if (good) std::memcpy(&M8(out), &M8(list + 4), M16(list) - 4u);
    else if (out) Wide ? void(M16(out) = 0) : void(M8(out) = 0);
    if (!good) SetLastError(list && out ? ERROR_INVALID_HANDLE : ERROR_INVALID_PARAMETER);
    finish(c, good, 2);
}
// The shell's memory is the same as CoTaskMemAlloc's.
void bridge_SHGetMalloc(Cpu *c)
{
    static uint32_t object;
    if (!object) object = guest_alloc(4), M32(object) = bridge_methods("IMalloc");
    M32(argument(c, 0)) = object;
    finish(c, 0, 1);
}
void bridge_IMalloc_QueryInterface(Cpu *c) { M32(argument(c, 2)) = argument(c, 0); finish(c, 0, 3); }
void bridge_IMalloc_AddRef(Cpu *c) { finish(c, 1, 1); }
void bridge_IMalloc_Release(Cpu *c) { finish(c, 1, 1); }
void bridge_IMalloc_Alloc(Cpu *c) { finish(c, guest_task_alloc(argument(c, 1)), 2); }
void bridge_IMalloc_Realloc(Cpu *c) { finish(c, windows("CoTaskMemRealloc", {argument(c, 1), argument(c, 2)}), 3); }
void bridge_IMalloc_Free(Cpu *c) { guest_task_free(argument(c, 1)); finish(c, 0, 2); }
void bridge_IMalloc_GetSize(Cpu *c) { finish(c, UINT32_MAX, 2); }
void bridge_IMalloc_DidAlloc(Cpu *c) { finish(c, UINT32_MAX, 2); } // it cannot tell
void bridge_IMalloc_HeapMinimize(Cpu *c) { finish(c, 0, 1); }

void bridge_ShellExecuteW(Cpu *c)
{
    TextOrNumber verb(argument(c, 1), true), file(argument(c, 2), true), parameters(argument(c, 3), true), folder(argument(c, 4), true);
    finish(c, number_of(ShellExecuteA(take<HWND>(argument(c, 0)), verb, file, parameters, folder, static_cast<int>(argument(c, 5)))), 6);
}
void bridge_DragQueryFileW(Cpu *c)
{
    if (argument(c, 2) && argument(c, 3)) M16(argument(c, 2)) = 0;
    finish(c, 0, 4);
}
void bridge_DragQueryPoint(Cpu *c)
{
    if (argument(c, 1)) *pointer<POINT>(argument(c, 1)) = {};
    finish(c, 0, 2);
}
void bridge_PathFileExistsA(Cpu *c) { finish(c, argument(c, 0) && GetFileAttributesA(pointer<char>(argument(c, 0))) != INVALID_FILE_ATTRIBUTES, 1); }
void bridge_PathFileExistsW(Cpu *c) { finish(c, argument(c, 0) && GetFileAttributesA(ansi_text(argument(c, 0)).c_str()) != INVALID_FILE_ATTRIBUTES, 1); }

// OLE and RPC: identifiers and texts
void bridge_IsEqualGUID(Cpu *c) { finish(c, !std::memcmp(&M8(argument(c, 0)), &M8(argument(c, 1)), sizeof(GUID)), 2); }
std::string guid_text(uint32_t at)
{
    const GUID &g = *pointer<GUID>(at);
    char out[40];
    std::snprintf(out, sizeof out, "%08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X", static_cast<unsigned>(g.Data1), g.Data2, g.Data3, g.Data4[0], g.Data4[1], g.Data4[2], g.Data4[3], g.Data4[4], g.Data4[5], g.Data4[6], g.Data4[7]);
    return out;
}
bool guid_from(const char *text, uint32_t to)
{
    unsigned a, b, d, e[8];
    int end = 0;
    if (std::sscanf(text, "%8x-%4x-%4x-%2x%2x-%2x%2x%2x%2x%2x%2x%n", &a, &b, &d, e, e + 1, e + 2, e + 3, e + 4, e + 5, e + 6, e + 7, &end) != 11 || end != 36) return false;
    GUID g = {a, static_cast<WORD>(b), static_cast<WORD>(d), {}};
    std::copy(e, e + 8, g.Data4);
    *pointer<GUID>(to) = g;
    return true;
}
void bridge_StringFromCLSID(Cpu *c)
{
    std::string text = "{" + guid_text(argument(c, 0)) + "}";
    uint32_t block = guest_task_alloc(static_cast<uint32_t>(text.size() * 2 + 2));
    if (block) put_wide(text.c_str(), block, static_cast<uint32_t>(text.size() + 1));
    M32(argument(c, 1)) = block;
    finish(c, static_cast<uint32_t>(block ? S_OK : E_OUTOFMEMORY), 2);
}
void bridge_CLSIDFromProgID(Cpu *c) // no program put one in the registry
{
    if (argument(c, 1)) *pointer<GUID>(argument(c, 1)) = {};
    finish(c, 0x800401f3u /* CO_E_CLASSSTRING */, 2);
}
void bridge_UuidCreate(Cpu *c) { finish(c, windows("CoCreateGuid", {argument(c, 0)}) ? 1 : 0, 1); }
void bridge_UuidToStringA(Cpu *c)
{
    std::string text = guid_text(argument(c, 0));
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char l) { return static_cast<char>(std::tolower(l)); });
    M32(argument(c, 1)) = guest_copy(text.c_str(), text.size() + 1);
    finish(c, 0, 2);
}
void bridge_RpcStringFreeA(Cpu *c)
{
    guest_free(M32(argument(c, 0)));
    M32(argument(c, 0)) = 0;
    finish(c, 0, 1);
}
void bridge_UuidFromStringA(Cpu *c)
{
    enum : uint32_t { BAD_TEXT = 1705 /* RPC_S_INVALID_STRING_UUID */ };
    if (!argument(c, 0)) return *pointer<GUID>(argument(c, 1)) = {}, finish(c, 0, 2);
    finish(c, guid_from(pointer<char>(argument(c, 0)), argument(c, 1)) ? 0 : BAD_TEXT, 2);
}
void bridge_SysReAllocStringLen(Cpu *c)
{
    uint32_t at = argument(c, 0), made = ole_bstr_alloc(argument(c, 1), argument(c, 2)); // before the old one goes: the text may be in it
    if (made) ole_bstr_free(M32(at)), M32(at) = made;
    finish(c, made != 0, 3);
}
void bridge_VarBstrFromCy(Cpu *c) // money: a 64-bit number of ten-thousandths
{
    auto value = static_cast<int64_t>(M64(c->esp + 4));
    uint64_t size = value < 0 ? 0 - static_cast<uint64_t>(value) : static_cast<uint64_t>(value);
    char text[40];
    std::snprintf(text, sizeof text, "%s%llu.%04llu", value < 0 ? "-" : "", static_cast<unsigned long long>(size / 10000), static_cast<unsigned long long>(size % 10000));
    std::string plain = text;
    while (plain.back() == '0') plain.pop_back();
    if (plain.back() == '.') plain.pop_back();
    uint32_t wide = guest_wide(plain.c_str());
    M32(argument(c, 4)) = ole_bstr_alloc(wide, static_cast<uint32_t>(plain.size()));
    guest_free(wide);
    finish(c, 0, 5);
}

// Hashes. The kit's are pointers.
HCRYPTHASH hash_of(uint32_t number) { return reinterpret_cast<HCRYPTHASH>(object_or_number(number)); }
void bridge_CryptCreateHash(Cpu *c)
{
    HCRYPTHASH hash = 0;
    BOOL good = CryptCreateHash(argument(c, 0), argument(c, 1), argument(c, 2), argument(c, 3), &hash);
    if (good) M32(argument(c, 4)) = number_of(reinterpret_cast<void *>(hash));
    finish(c, static_cast<uint32_t>(good), 5);
}
void bridge_CryptHashData(Cpu *c) { finish(c, static_cast<uint32_t>(CryptHashData(hash_of(argument(c, 0)), pointer<BYTE>(argument(c, 1)), argument(c, 2), argument(c, 3))), 4); }
void bridge_CryptGetHashParam(Cpu *c)
{
    finish(c, static_cast<uint32_t>(CryptGetHashParam(hash_of(argument(c, 0)), argument(c, 1), argument(c, 2) ? pointer<BYTE>(argument(c, 2)) : nullptr, pointer<DWORD>(argument(c, 3)), argument(c, 4))), 5);
}
void bridge_CryptDestroyHash(Cpu *c) { finish(c, static_cast<uint32_t>(CryptDestroyHash(hash_of(argument(c, 0)))), 1); }

// Sound
void bridge_waveOutGetErrorTextA(Cpu *c) // the kit has the texts of all of winmm in one place
{
    finish(c, midiOutGetErrorTextA(argument(c, 0), pointer<char>(argument(c, 1)), argument(c, 2)), 3);
}
void bridge_mmioStringToFOURCCA(Cpu *c)
{
    enum { TO_UPPER = 0x10 };
    const char *text = pointer<char>(argument(c, 0));
    uint32_t code = 0;
    for (unsigned i = 0; i < 4; ++i) {
        int letter = *text ? static_cast<unsigned char>(*text++) : ' ';
        code |= static_cast<uint32_t>(argument(c, 1) & TO_UPPER ? std::toupper(letter) : letter) << (8 * i);
    }
    finish(c, code, 2);
}

} // namespace

BRIDGE_TABLE(guest_bridge_shell_more) {
    {"GetOpenFileNameA", choose_file<GetOpenFileNameA, false>}, {"GetOpenFileNameW", choose_file<GetOpenFileNameA, true>}, {"GetSaveFileNameA", choose_file<GetSaveFileNameA, false>},
    {"GetSaveFileNameW", choose_file<GetSaveFileNameA, true>}, OWN(CommDlgExtendedError), {"PrintDlgA", no_dialog<0x1008 /* PDERR_NODEFAULTPRN */>}, {"PrintDlgW", no_dialog<0x1008>},
    {"PageSetupDlgA", no_dialog<0x1008>}, {"PageSetupDlgW", no_dialog<0x1008>}, {"FindTextA", no_dialog<0xffff /* CDERR_DIALOGFAILURE */>}, {"FindTextW", no_dialog<0xffff>}, {"ReplaceTextA", no_dialog<0xffff>}, {"ReplaceTextW", no_dialog<0xffff>},
    {"GetFileTitleA", file_title<false>}, {"GetFileTitleW", file_title<true>},
    OWN(SHGetSpecialFolderLocation), {"SHGetPathFromIDListA", path_from_list<false>}, {"SHGetPathFromIDListW", path_from_list<true>}, OWN(SHGetMalloc), {"CoGetMalloc", [](Cpu *c) {
        uint32_t out = argument(c, 1);
        finish(c, windows("SHGetMalloc", {out}), 2);
    }},
    OWN_METHOD(IMalloc, QueryInterface), OWN_METHOD(IMalloc, AddRef), OWN_METHOD(IMalloc, Release), OWN_METHOD(IMalloc, Alloc), OWN_METHOD(IMalloc, Realloc), OWN_METHOD(IMalloc, Free), OWN_METHOD(IMalloc, GetSize),
    OWN_METHOD(IMalloc, DidAlloc), OWN_METHOD(IMalloc, HeapMinimize),
    OWN(ShellExecuteW), OWN(DragQueryFileW), OWN(DragQueryPoint), OWN(PathFileExistsA), OWN(PathFileExistsW),
    {"IsEqualGUID", bridge_IsEqualGUID}, OWN(StringFromCLSID), {"StringFromIID", bridge_StringFromCLSID}, OWN(CLSIDFromProgID), OWN(UuidCreate), OWN(UuidToStringA), OWN(RpcStringFreeA), OWN(UuidFromStringA),
    ABSENT(OleSetMenuDescriptor, 5, E_INVALIDARG, NO_ERROR, "programs do not embed each other's documents here"), OWN(SysReAllocStringLen), OWN(VarBstrFromCy),
    OWN(CryptCreateHash), OWN(CryptHashData), OWN(CryptGetHashParam), OWN(CryptDestroyHash),
    CALL(ImmAssociateContextEx), CALL(ImmCreateContext), CALL(ImmDestroyContext), CALL(ImmGetDefaultIMEWnd), CALL(ImmNotifyIME), BUFFERS(ImmGetCompositionStringA, 4), BUFFERS(ImmGetCompositionStringW, 4),
    BUFFERS(ImmSetCompositionStringW, 4 | 16), CALL(ImmGetConversionStatus), CALL(ImmSetConversionStatus), CALL(ImmGetProperty), CALL(ImmIsIME), CALL(ImmGetIMEFileNameA), CALL(ImmGetDescriptionW), CALL(ImmGetVirtualKey), CALL(ImmDisableIME),
    {"ImmGetGuideLineA", [](Cpu *c) { finish(c, 0, 4); }}, {"ImmGetGuideLineW", [](Cpu *c) { finish(c, 0, 4); }}, {"ImmGetCandidateListA", [](Cpu *c) { finish(c, 0, 4); }}, {"ImmGetCandidateListW", [](Cpu *c) { finish(c, 0, 4); }},
    CALL(ImmSetCandidateWindow), CALL(ImmSetCompositionWindow), CALL(ImmGetCompositionWindow), CALL(ImmSetCompositionFontA), CALL(ImmSetCompositionFontW), CALL(ImmGetCompositionFontA),
    CALL(ImmGetCompositionFontW),
    OWN(waveOutGetErrorTextA), CALL(midiOutGetErrorTextA), {"midiInGetErrorTextA", automatic<midiOutGetErrorTextA>}, {"waveInGetErrorTextA", bridge_waveOutGetErrorTextA}, OWN(mmioStringToFOURCCA), CALL(PlaySoundW), CALL(sndPlaySoundW), CALL(midiOutGetVolume),
    CALL(GetFileVersionInfoSizeW), BUFFERS(GetFileVersionInfoW, 8),
    {nullptr, nullptr},
};
