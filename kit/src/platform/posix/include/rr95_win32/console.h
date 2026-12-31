/* The console calls of wincon.h, see console.c. */
#ifndef RR95_WIN32_CONSOLE_H
#define RR95_WIN32_CONSOLE_H

RR95_EXTERN_C_BEGIN

typedef struct _COORD { SHORT X, Y; } COORD, *PCOORD;
typedef struct _SMALL_RECT { SHORT Left, Top, Right, Bottom; } SMALL_RECT, *PSMALL_RECT;
typedef struct _CONSOLE_SCREEN_BUFFER_INFO {
    COORD dwSize, dwCursorPosition;
    WORD wAttributes;
    SMALL_RECT srWindow;
    COORD dwMaximumWindowSize;
} CONSOLE_SCREEN_BUFFER_INFO, *PCONSOLE_SCREEN_BUFFER_INFO;
typedef struct _CONSOLE_CURSOR_INFO { DWORD dwSize; BOOL bVisible; } CONSOLE_CURSOR_INFO, *PCONSOLE_CURSOR_INFO;
typedef struct _CHAR_INFO { union { WCHAR UnicodeChar; CHAR AsciiChar; } Char; WORD Attributes; } CHAR_INFO, *PCHAR_INFO;
typedef struct _KEY_EVENT_RECORD {
    BOOL bKeyDown;
    WORD wRepeatCount, wVirtualKeyCode, wVirtualScanCode;
    union { WCHAR UnicodeChar; CHAR AsciiChar; } uChar;
    DWORD dwControlKeyState;
} KEY_EVENT_RECORD;
typedef struct _INPUT_RECORD { WORD EventType; union { KEY_EVENT_RECORD KeyEvent; DWORD words[4]; } Event; } INPUT_RECORD, *PINPUT_RECORD;

#define FOREGROUND_BLUE 0x0001
#define FOREGROUND_GREEN 0x0002
#define FOREGROUND_RED 0x0004
#define FOREGROUND_INTENSITY 0x0008
#define KEY_EVENT 0x0001
#define ENABLE_PROCESSED_OUTPUT 0x0001
#define ENABLE_WRAP_AT_EOL_OUTPUT 0x0002
#define ATTACH_PARENT_PROCESS ((DWORD)-1)

BOOL WINAPI AllocConsole(void);
BOOL WINAPI FreeConsole(void);
BOOL WINAPI AttachConsole(DWORD process);
HWND WINAPI GetConsoleWindow(void);
DWORD WINAPI GetConsoleProcessList(LPDWORD list, DWORD room);
BOOL WINAPI GetConsoleMode(HANDLE console, LPDWORD mode);
BOOL WINAPI SetConsoleMode(HANDLE console, DWORD mode);
UINT WINAPI GetConsoleCP(void);
UINT WINAPI GetConsoleOutputCP(void);
BOOL WINAPI SetConsoleCP(UINT page);
BOOL WINAPI SetConsoleOutputCP(UINT page);
DWORD WINAPI GetConsoleTitleA(LPSTR title, DWORD room);
DWORD WINAPI GetConsoleTitleW(LPWSTR title, DWORD room);
BOOL WINAPI SetConsoleTitleA(LPCSTR title);
BOOL WINAPI SetConsoleTitleW(LPCWSTR title);
BOOL WINAPI WriteConsoleA(HANDLE console, LPCVOID text, DWORD count, LPDWORD written, LPVOID none);
BOOL WINAPI WriteConsoleW(HANDLE console, LPCVOID text, DWORD count, LPDWORD written, LPVOID none);
BOOL WINAPI ReadConsoleA(HANDLE console, LPVOID text, DWORD room, LPDWORD got, LPVOID control);
BOOL WINAPI ReadConsoleW(HANDLE console, LPVOID text, DWORD room, LPDWORD got, LPVOID control);
BOOL WINAPI GetConsoleScreenBufferInfo(HANDLE console, PCONSOLE_SCREEN_BUFFER_INFO info);
BOOL WINAPI SetConsoleScreenBufferSize(HANDLE console, COORD size);
BOOL WINAPI SetConsoleWindowInfo(HANDLE console, BOOL absolute, const SMALL_RECT *window);
COORD WINAPI GetLargestConsoleWindowSize(HANDLE console);
BOOL WINAPI SetConsoleTextAttribute(HANDLE console, WORD attributes);
BOOL WINAPI SetConsoleCursorPosition(HANDLE console, COORD place);
BOOL WINAPI GetConsoleCursorInfo(HANDLE console, PCONSOLE_CURSOR_INFO info);
BOOL WINAPI SetConsoleCursorInfo(HANDLE console, const CONSOLE_CURSOR_INFO *info);
BOOL WINAPI FillConsoleOutputCharacterA(HANDLE console, CHAR letter, DWORD count, COORD place, LPDWORD done);
BOOL WINAPI FillConsoleOutputCharacterW(HANDLE console, WCHAR letter, DWORD count, COORD place, LPDWORD done);
BOOL WINAPI FillConsoleOutputAttribute(HANDLE console, WORD attributes, DWORD count, COORD place, LPDWORD done);
BOOL WINAPI WriteConsoleOutputCharacterA(HANDLE console, LPCSTR text, DWORD count, COORD place, LPDWORD done);
BOOL WINAPI WriteConsoleOutputCharacterW(HANDLE console, LPCWSTR text, DWORD count, COORD place, LPDWORD done);
BOOL WINAPI WriteConsoleOutputAttribute(HANDLE console, const WORD *attributes, DWORD count, COORD place, LPDWORD done);
BOOL WINAPI ReadConsoleOutputCharacterA(HANDLE console, LPSTR text, DWORD count, COORD place, LPDWORD done);
BOOL WINAPI ReadConsoleOutputCharacterW(HANDLE console, LPWSTR text, DWORD count, COORD place, LPDWORD done);
BOOL WINAPI ReadConsoleOutputAttribute(HANDLE console, LPWORD attributes, DWORD count, COORD place, LPDWORD done);
BOOL WINAPI WriteConsoleOutputA(HANDLE console, const CHAR_INFO *cells, COORD size, COORD from, PSMALL_RECT region);
BOOL WINAPI WriteConsoleOutputW(HANDLE console, const CHAR_INFO *cells, COORD size, COORD from, PSMALL_RECT region);
BOOL WINAPI ReadConsoleOutputA(HANDLE console, PCHAR_INFO cells, COORD size, COORD to, PSMALL_RECT region);
BOOL WINAPI ReadConsoleOutputW(HANDLE console, PCHAR_INFO cells, COORD size, COORD to, PSMALL_RECT region);
BOOL WINAPI ScrollConsoleScreenBufferA(HANDLE console, const SMALL_RECT *part, const SMALL_RECT *clip, COORD to, const CHAR_INFO *fill);
BOOL WINAPI ScrollConsoleScreenBufferW(HANDLE console, const SMALL_RECT *part, const SMALL_RECT *clip, COORD to, const CHAR_INFO *fill);
BOOL WINAPI GetNumberOfConsoleInputEvents(HANDLE console, LPDWORD count);
BOOL WINAPI PeekConsoleInputA(HANDLE console, PINPUT_RECORD records, DWORD room, LPDWORD got);
BOOL WINAPI PeekConsoleInputW(HANDLE console, PINPUT_RECORD records, DWORD room, LPDWORD got);
BOOL WINAPI ReadConsoleInputA(HANDLE console, PINPUT_RECORD records, DWORD room, LPDWORD got);
BOOL WINAPI ReadConsoleInputW(HANDLE console, PINPUT_RECORD records, DWORD room, LPDWORD got);
BOOL WINAPI WriteConsoleInputA(HANDLE console, const INPUT_RECORD *records, DWORD count, LPDWORD written);
BOOL WINAPI WriteConsoleInputW(HANDLE console, const INPUT_RECORD *records, DWORD count, LPDWORD written);
BOOL WINAPI FlushConsoleInputBuffer(HANDLE console);

RR95_EXTERN_C_END

#endif
