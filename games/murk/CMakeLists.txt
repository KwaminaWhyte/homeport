# The files Murk.vcxproj builds, with its Release settings.
set(sources Murk.cpp CDIB.CPP cdirdraw.cpp Cdirsnd.cpp CMYDD.CPP Cwave.cpp Dialogs.cpp file.cpp GAME.CPP joystick.cpp menu.cpp
    Midistrm.cpp MMIO.CPP MurkControls.cpp MurkInit.cpp MurkMusic.cpp MurkScreens.cpp MurkSound.cpp MurkThink.cpp MurkTimer.cpp
    MurkUtils.cpp Registry.cpp)
list(TRANSFORM sources PREPEND upstream/src/)
kit_add_game(murk SOURCES ${sources} RC upstream/src/murk.rc DATA data START_IN bin
    DEFINES WIN32 NDEBUG _WINDOWS _WIN32_WINNT=0x0502
        # The game carries a copy of Microsoft's mapiwin.h and uses nothing from it. Its typedefs repeat windows.h with
        # DWORD as an unsigned long, which is 64 bits on a Mac, so this marks the header as already included.
        __MAPIWIN_H__)

# The same game from its Windows .exe, with no source: see convert/.
kit_convert_game(murk-exe upstream/bin/Murk.exe DATA data START_IN bin)
