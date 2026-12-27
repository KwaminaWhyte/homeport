# Allegiance

Microsoft's space combat game of 2000. C++, about 240,000 lines, from FreeAllegiance/Allegiance at c1065318 (MIT), with the free artwork at 4a60aa63 (MIT, 2.1 GB on disk). Direct3D 9, DirectInput 8, DirectSound 3D.

Works offline: menus and the seven training missions. Run with `-windowed` for a window. `\` full throttle, `=` and `-` throttle, mouse steers, Q and E roll, left button fires, F next enemy, F2 cockpit, F3 command view.

Does not work: network play, on purpose (every internet call says it is not available); the intro movies (no DirectShow, they are skipped); force feedback.

## Source edits

Six patches, 577 lines with context. `tools/make_patches.sh` writes them again from an edited `upstream`.

- `0001-hittest-pragma`: two `#pragma optimize` lines inside a class, which only Microsoft's compiler accepts.
- `0002-pointer-compared-with-zero`: `pointer > 0` is not C++. Now `!= 0`, and a cast to a whole number in one place.
- `0003-temporary-to-plain-reference`: a temporary given to a non-const reference, a Microsoft extension, and one missing `template` keyword.
- `0004-text-conversions`: `ZString` from a `long`, which is 64 bits here and has no constructor; `?:` between two text types; one more temporary.
- `0005-declarations`: an array declared without a size or `extern`; a check for a newer Microsoft compiler that must hold for clang too.
- `0006-pointers-of-eight-bytes`: the only large one. The game has never been built for 64 bits. Model scripts are run on a stack with 4 bytes for each pointer, object data is passed as a `DWORD`, and one display mode call cuts an address. It also keeps `DataPackTypeIGC` at the 400 bytes it has in the data files: a Mac puts a derived class's first member into its base's padding, Microsoft does not.

## Game-only settings

- Left out: `allegdb.cpp` (the server's SQL Server access), `efsound.cpp` and `panes.cpp` (not in upstream's build either).
- `__MODULE__` and the release defines are upstream's own project settings.
- `nil=lua_nil`: the Lua binding leaves out `sol::nil` on a Mac.
- `compat/zstring_first.h`: `ZString + 1.5f` has two equal answers in standard C++. This picks Microsoft's.
- `image.h` before `imagetransform.cpp`: a template inherits from a class defined later.
- `for_each.h` before `trainingmission.cpp`: the one file with Microsoft's `for each (a in b)`.
- `-idirafter WinTrek`: that folder has a `ddstream.h` of its own.
- `compat/allegiance_security.cpp` stands in for a closed library and passes no online check. `compat/steam_api.cpp` says Steam is not running.
- Lua is built from source, in place of upstream's Windows library.

## Upstream's own errors

A practice arena flight under the address sanitizer has no error. The undefined-behaviour sanitizer names 98 places, all upstream's: 87 reads of records packed in files at odd addresses, which this processor allows; ten uses of members never set (`m_blendMode`, `m_bBidirectional`, `m_bFocus`, `m_bRecipientVisible`, `m_bFreshInvestmentPane` and others); and one 0/0 turned to a whole number while the cockpit loads, before there is a ship.

The sanitizer build needs `DYLD_LIBRARY_PATH` to name a folder with MoltenVK as `libvulkan.1.dylib`: `@loader_path` is not resolved under it.
