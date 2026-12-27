# Duel

Shoot the ships that come down over a desert. C++ with a dialog script and sounds, UNICODE, from ERScara/Duel at 354b5ac (MIT). Source edits: none. Game-only settings: none; `UNICODE` is how its own project file builds it.

Arrows move, Space fires, P pauses, R brings the ship back for one life. The Restart and Sound buttons are at x = 1300, so a narrower screen does not show them, as on Windows. The game writes `best.dat` beside itself.

Needed from the kit: wide C++ streams, a window that takes over when the one behind it closes, resizing and maximising the main window, list views, owner-drawn buttons, class data, `TransparentBlt`, `DrawEdge`, system color brushes, and drawing calls that survive a deleted brush.

The game's own bugs, left alone:
- `Enemy e;` in its spawn timer never sets `exploding`, which the undefined-behaviour checker reports at `duel.cpp:368`.
- Every `WM_PAINT` selects a brush it has just deleted. Windows refuses the handle, and so does the kit.
- Paused with enemy shots on the screen, `WM_PAINT` returns early and leaks two brushes each time.
- After a click on a button the keyboard stays with the button, so P, R and the sound of Space stop until the window is chosen again.
