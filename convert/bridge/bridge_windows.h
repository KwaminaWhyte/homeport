// Windows and their messages, between bridge_messages.cpp, bridge_classes.cpp, bridge_user.cpp and the files with more calls on windows.
#ifndef CONVERT_BRIDGE_WINDOWS_H
#define CONVERT_BRIDGE_WINDOWS_H

#include "bridge.h"

// A program for Windows NT may have windows whose text has 16-bit letters. The kit's own text is in the program's code page.
std::string ansi_text(uint32_t wide); // of the letters at this address, "" for none
uint32_t guest_wide(const char *text); // a new block
uint32_t put_wide(const char *text, uint32_t out, uint32_t room); // room in letters, with the 0; gives how many without it
struct TextOrNumber { // the name of a class or a resource
    TextOrNumber(uint32_t address, bool wide) : text(wide && address >= 0x10000 ? ansi_text(address) : ""), number(address), converted(wide && address >= 0x10000) {}
    operator const char *() const { return converted ? text.c_str() : pointer<char>(number); }
    std::string text;
    uint32_t number;
    bool converted;
};

// A window whose procedure is the program's, or null.
struct GuestWindow { uint32_t procedure; bool wide; };
const GuestWindow *guest_window(HWND hwnd);
LRESULT CALLBACK guest_window_procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam); // the kit calls it for all of them
bool of_ended_thread(HWND hwnd);

// The kit's procedures, such as that of a button, have a number for the program.
uint32_t procedure_number(WNDPROC procedure);
WNDPROC kit_procedure(uint32_t number); // null when it is the program's own

LRESULT deliver(uint32_t procedure, bool wide, HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam); // calls the program's procedure
uint32_t message_result(UINT message, LRESULT result); // the kit's answer, for the program

// The two values of a message from the program, as the kit wants them, as long as this lives.
class FromGuest {
public:
    FromGuest(UINT message, uint32_t w, uint32_t l, bool wide);
    FromGuest(const FromGuest &) = delete;
    ~FromGuest(); // the program gets what the kit wrote
    WPARAM wparam;
    LPARAM lparam;
private:
    UINT message;
    uint32_t guest;
    bool wide;
    std::vector<char> text;
    std::string name, kind;
    CREATESTRUCTA create = {};
    WINDOWPOS place = {};
};

void give_message(uint32_t to, const MSG &m, bool wide);
MSG message_at(uint32_t in, bool wide);
void timer_calls(HWND hwnd, UINT_PTR id, uint32_t procedure);

uint32_t path_as_list(const char *path); // a place as the shell names it, for the program to free with CoTaskMemFree; 0 without room

#endif
