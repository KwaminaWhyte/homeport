# A Direct3D 10 program that reads back what it cleared, copied and showed. It says what is wrong and ends with 1.
if(TARGET kit_d3d10)
    kit_add_game(d3d10_pixels SOURCES pixels.cpp)
    kit_use_d3d10(d3d10_pixels)
    add_test(NAME d3d10_pixels COMMAND d3d10_pixels --clock virtual)
    set_tests_properties(d3d10_pixels PROPERTIES TIMEOUT 60
        ENVIRONMENT "HOME=${CMAKE_BINARY_DIR}/tests/d3d10/home;SDL_VIDEO_DRIVER=dummy")
    file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/tests/d3d10/home/Library/Application Support")
endif()
