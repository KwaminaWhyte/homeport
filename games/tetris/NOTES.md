# tetris-win32

Win32 and GDI, C++, 1,147 lines. Source edits: none. Game-only settings: none.

- Keys: arrows, Space or Up to turn, Enter after a game over, Pause. Mac laptops have no Pause key: Command and P works instead.
- The author sized the window for a 19-pixel title bar and 3-pixel edges (Windows XP, classic look). The kit uses those sizes, so the whole board shows. On Windows 7 the top half row is cut off, as in upstream's own `screenshot.png`.
- One dot stays after a single-digit score. The game writes `-1`, then `0` over it, and does not clear the wider text. Windows' System font has nothing in the columns left over; Liberation Sans, which stands in for it, has the foot of the `1`.
