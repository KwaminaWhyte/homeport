# Each test draws with no visible window, reads the pixels back and checks them; pictures go to
# tests/d3d12/pictures in the build folder.
if(NOT TARGET kit_d3d12)
    return()
endif()
set(folder "${CMAKE_BINARY_DIR}/tests/d3d12")
file(MAKE_DIRECTORY "${folder}/pictures" "${folder}/home/Library/Application Support")

add_executable(d3d12_tests check.cpp layouts.cpp basics.cpp drawing.cpp compute.cpp)
target_compile_definitions(d3d12_tests PRIVATE NOMINMAX) # the tests use std::min
target_link_libraries(d3d12_tests PRIVATE kit)
target_compile_options(d3d12_tests PRIVATE -Wall -Wextra -Werror)
kit_use_d3d12(d3d12_tests)

set(CASES clear copies fences features refusals heaps triangle textured state multisample compute compute_queue)
foreach(case ${CASES})
    add_test(NAME d3d12_${case} COMMAND d3d12_tests ${case})
    set_tests_properties(d3d12_${case} PROPERTIES TIMEOUT 60
        ENVIRONMENT "HOME=${folder}/home;SDL_VIDEO_DRIVER=dummy;PICTURES=${folder}/pictures")
endforeach()
set_target_properties(d3d12_tests PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${folder}")

# The way a game is added, with its window's picture taken by the kit's own test options.
kit_add_game(d3d12_smoke SOURCES smoke.cpp)
kit_use_d3d12(d3d12_smoke)
add_test(NAME d3d12_smoke COMMAND d3d12_smoke --clock virtual --shot 200:smoke.png --press 300:R --shot 500:smoke_small.png --quit 700
    WORKING_DIRECTORY "${folder}/pictures")
add_test(NAME d3d12_smoke_pictures COMMAND d3d12_tests smoke_pictures)
set_tests_properties(d3d12_smoke d3d12_smoke_pictures PROPERTIES TIMEOUT 60
    ENVIRONMENT "HOME=${folder}/home;SDL_VIDEO_DRIVER=dummy;PICTURES=${folder}/pictures")
set_tests_properties(d3d12_smoke_pictures PROPERTIES DEPENDS d3d12_smoke)
