# The part of every converted game that does not depend on the game: the kit, the 32-bit machine and the bridge to
# Windows calls, built once. The game's own code is libgame.dylib, made on the player's Mac by make_game.py.
cmake_minimum_required(VERSION 3.24)
project(game_runner C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
add_subdirectory(../kit kit)

# Stands in for a game's code while the runner is linked, and is never shipped.
add_library(game SHARED runner/no_game.c)
target_include_directories(game PRIVATE ../convert)
set_target_properties(game PROPERTIES BUILD_WITH_INSTALL_NAME_DIR ON INSTALL_NAME_DIR "@rpath")

file(GLOB machine CONFIGURE_DEPENDS ../convert/*.c ../convert/*.cpp)
add_executable(runner ${machine} $<TARGET_OBJECTS:kit_main>)
target_include_directories(runner PRIVATE ../convert)
target_compile_definitions(runner PRIVATE NOMINMAX)
target_compile_options(runner PRIVATE -w -fshort-wchar "SHELL:-include \"${KIT_DIR}/src/window/game_names.h\""
    $<$<COMPILE_LANGUAGE:C>:-Wno-incompatible-function-pointer-types> $<$<COMPILE_LANGUAGE:CXX>:-fms-extensions>)
target_link_libraries(runner PRIVATE kit game)
# Converted games draw Direct3D 3 to 11 through DXVK, and 12 through the kit's own layer. The libraries are copied into the app's Frameworks like SDL.
if(TARGET kit_d3d11)
    kit_use_d3d11(runner)
endif()
if(TARGET kit_d3d12)
    kit_use_d3d12(runner)
endif()
if(TARGET kit_d3d10)
    kit_use_d3d10(runner)
endif()
if(TARGET kit_d3d8)
    kit_use_d3d8(runner)
endif()
if(TARGET kit_d3d7)
    kit_use_d3d7(runner AT_RUN_TIME) # for games that ask for it, see convert/bridge_d3d7_wanted.cpp
endif()
if(TARGET kit_d3d9)
    kit_use_d3d9(runner)
endif()
# The game's code calls back into the runner, so its functions stay visible.
target_link_options(runner PRIVATE -Wl,-export_dynamic)
set_target_properties(runner PROPERTIES LINKER_LANGUAGE CXX BUILD_WITH_INSTALL_RPATH ON INSTALL_RPATH "@executable_path/../Frameworks")
