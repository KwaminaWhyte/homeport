# The part of every converted game that does not depend on the game: the kit, the 32-bit or 64-bit machine and its bridge to
# Windows calls, built once each. The game's own code is libgame.dylib, made on the player's Mac by make_game.py.
cmake_minimum_required(VERSION 3.24)
project(game_runner C CXX ASM)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
add_subdirectory(../kit kit)

# app_runner(<name> <stand-in> <the code that the machine is made of>...): a runner, linked with a stand-in for a game's code that
# is never shipped. It is called libgame.dylib, as the real one.
function(app_runner name stand_in)
    set(game game)
    if(NOT name STREQUAL "runner")
        set(game ${name}_game_code)
    endif()
    add_library(${game} SHARED ${stand_in})
    target_include_directories(${game} PRIVATE ${headers})
    set_target_properties(${game} PROPERTIES BUILD_WITH_INSTALL_NAME_DIR ON INSTALL_NAME_DIR "@rpath")
    if(NOT game STREQUAL "game")
        set_target_properties(${game} PROPERTIES OUTPUT_NAME game LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/${game}")
    endif()
    # The number of what the runner and the game's code agree on, see runner/layout.c.
    string(REGEX MATCH "64" size ${name})
    file(GLOB agreed CONFIGURE_DEPENDS ../convert/runtime/*.h ../convert/runtime64/*.h ../convert/shared/*.h)
    set(layout "${CMAKE_CURRENT_BINARY_DIR}/${name}_layout")
    file(MAKE_DIRECTORY "${layout}")
    add_custom_command(OUTPUT "${layout}/layout.h" DEPENDS build_code.py ${agreed} VERBATIM
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/build_code.py" "${size}" > "${layout}/layout.h")
    add_executable(${name} ${ARGN} runner/layout.c "${layout}/layout.h" $<TARGET_OBJECTS:kit_main>)
    target_include_directories(${name} PRIVATE ${headers} "${layout}")
    target_compile_definitions(${name} PRIVATE NOMINMAX)
    target_compile_options(${name} PRIVATE -w -fshort-wchar -fno-builtin-wcslen "SHELL:-include \"${KIT_DIR}/src/window/game_names.h\""
        $<$<COMPILE_LANGUAGE:C>:-Wno-incompatible-function-pointer-types> $<$<COMPILE_LANGUAGE:CXX>:-fms-extensions>)
    target_link_libraries(${name} PRIVATE kit)
    add_dependencies(${name} ${game})
    target_link_options(${name} PRIVATE "SHELL:-Wl,-weak_library,$<TARGET_FILE:${game}>" # it starts without a table too, and says so
        -Wl,-e,_layout_main)
endfunction()

# The game's code calls back into its runner, so the runner's functions stay visible.
function(app_runner_done name)
    target_link_options(${name} PRIVATE -Wl,-export_dynamic)
    set_target_properties(${name} PROPERTIES LINKER_LANGUAGE CXX BUILD_WITH_INSTALL_RPATH ON INSTALL_RPATH "@executable_path/../Frameworks")
endfunction()

kit_convert_support(machine headers 32) # 64-bit programs have a runner of their own below
app_runner(runner runner/no_game.c ${machine})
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
    kit_use_d3d7(runner AT_RUN_TIME) # for games that ask for it, see convert/bridge/bridge_d3d7_wanted.cpp
endif()
if(TARGET kit_d3d9)
    kit_use_d3d9(runner)
endif()
app_runner_done(runner)

# 64-bit programs: the same choice of files as kit_convert_game makes, and the versions of Direct3D that their bridge has.
kit_convert_support(machine64 headers 64)
app_runner(runner64 runner/no_game64.c ${machine64})
target_compile_definitions(runner64 PRIVATE GUEST_APART) # the game's code is a library of its own, see runner/no_game64.c
if(TARGET kit_d3d11)
    kit_use_d3d11(runner64)
endif()
if(TARGET kit_d3d12)
    kit_use_d3d12(runner64)
endif()
if(TARGET kit_vulkan)
    kit_use_vulkan(runner64)
endif()
if(TARGET kit_d3d10)
    kit_use_d3d10(runner64)
endif()
if(TARGET kit_d3d9)
    kit_use_d3d9(runner64)
endif()
app_runner_done(runner64)
