file(GLOB sources CONFIGURE_DEPENDS upstream/src/*.cpp)
kit_add_game(tetris SOURCES ${sources})
