# Each test draws with no visible window, reads the pixels back or takes the picture the window shows, and checks them.
if(NOT TARGET kit_d3d7)
    return()
endif()
set(folder "${CMAKE_BINARY_DIR}/tests/d3d7")
file(MAKE_DIRECTORY "${folder}/home/Library/Application Support")
file(COPY "${KIT_DIR}/assets/FONTS" DESTINATION "${folder}/rr95data")

add_executable(d3d7_tests check.cpp drawing.cpp textures.cpp screen.cpp older.cpp frames.cpp)
target_compile_definitions(d3d7_tests PRIVATE NOMINMAX)
target_link_libraries(d3d7_tests PRIVATE kit)
target_compile_options(d3d7_tests PRIVATE -Wall -Wextra -Werror)
kit_use_d3d7(d3d7_tests)

foreach(case triangle triangle_16 triangle_tnl triangle_rgb edges depth clear_parts blend light fog vertex_buffers strided_and_lines state_blocks
        formats palette colour_key mipmaps multitexture into_texture cube load
        mixed mixed_16 before_and_after on_the_front modes windowed three_buffers version_6 version_5 version_3 compressed_5 compressed_6 only_2d
        depth_fill two_targets copies new_mode resized compressed stages process_vertices)
    add_test(NAME d3d7_${case} COMMAND d3d7_tests ${case})
    set_tests_properties(d3d7_${case} PROPERTIES TIMEOUT 60 ENVIRONMENT "HOME=${folder}/home;SDL_VIDEO_DRIVER=dummy")
endforeach()
set_target_properties(d3d7_tests PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${folder}")
