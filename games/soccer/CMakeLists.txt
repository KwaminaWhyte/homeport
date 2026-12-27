file(GLOB sources CONFIGURE_DEPENDS upstream/src/*.cpp)
# The project file asks for Unicode.
kit_add_game(soccer SOURCES ${sources} RC upstream/SoccerGame.rc DEFINES UNICODE _UNICODE)
