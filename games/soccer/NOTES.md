# simple-soccer-game

Win32 and GDI, C++. Source edits: none. Game-only settings: `UNICODE` and `_UNICODE`, as in the author's project file.

- Left click starts or goes on, right click pauses, the mouse moves the left player. A match is 45 seconds; each goal pauses it.
- `SoccerGame.rc` and `resource.h` are UTF-16. The kit reads any such file through a UTF-8 copy in the build folder.
- Each frame moves things by a fixed step, so speed follows the frame rate. Without a screen the kit runs it at 550 to 690 frames a second.
- On the end screen the game makes a font every frame, and two trophy pictures after a win, and never deletes them. At 10,000 objects, Windows' own limit, `New Game` can no longer make its picture and the window stays still. In the kit it still worked 4 seconds after a tie and no longer did after 8. The limit is documented; the freeze has not been checked on Windows. Up to then a win uses about 1 GB.
- A left click while the match is running puts the clock back. The game's timer adds the time since the last pause again.
- The About box leaves room for a picture, number 118, that the resource script does not have.
- The About box opens at the window's top left corner, because its template says 0, 0 and does not ask to be centred.
- The author's sizes fit Windows 8 and 10 frames. With the kit's classic frame, 5 rows at the bottom and 1 column at the right are never drawn, and stay black.
