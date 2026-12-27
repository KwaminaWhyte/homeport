# Each test draws with no visible window, reads the pixels back and checks them.
if(NOT TARGET kit_d3d8)
    return()
endif()
set(folder "${CMAKE_BINARY_DIR}/tests/d3d8")
file(MAKE_DIRECTORY "${folder}/home/Library/Application Support")

add_executable(d3d8_tests check.cpp drawing.cpp shaders.cpp resources.cpp from_c.c)
target_compile_definitions(d3d8_tests PRIVATE NOMINMAX)
target_link_libraries(d3d8_tests PRIVATE kit)
target_compile_options(d3d8_tests PRIVATE -Wall -Wextra -Werror)
kit_use_d3d8(d3d8_tests)

foreach(case clear texture transform light stages z_and_fog vertex_shader declaration_constants pixel_shader pixel_shader_1_4 shader_handles validate
        state_blocks copy_rects render_target mipmaps cube volume buffers reset modes swap_chain from_c)
    add_test(NAME d3d8_${case} COMMAND d3d8_tests ${case})
    set_tests_properties(d3d8_${case} PROPERTIES TIMEOUT 60 ENVIRONMENT "HOME=${folder}/home;SDL_VIDEO_DRIVER=dummy")
endforeach()
set_target_properties(d3d8_tests PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${folder}")
