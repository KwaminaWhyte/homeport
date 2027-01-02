# Each test draws with no visible window, reads the pixels back and checks them; pictures go to
# tests/d3d9/pictures in the build folder.
if(NOT TARGET kit_d3d9)
    return()
endif()
set(folder "${CMAKE_BINARY_DIR}/tests/d3d9")
file(MAKE_DIRECTORY "${folder}/pictures" "${folder}/home/Library/Application Support")

add_executable(d3d9_tests check.cpp drawing.cpp fixed_function.cpp resources.cpp images.cpp d3dx_more.cpp d3dx_objects.cpp pipelines.cpp)
target_compile_definitions(d3d9_tests PRIVATE NOMINMAX) # the tests use std::min
target_link_libraries(d3d9_tests PRIVATE kit)
target_compile_options(d3d9_tests PRIVATE -Wall -Wextra -Werror)
kit_use_d3d9(d3d9_tests)
add_custom_command(TARGET d3d9_tests POST_BUILD COMMAND "${CMAKE_COMMAND}" -E copy_directory "${KIT_DIR}/assets/FONTS" "${folder}/rr95data/FONTS" VERBATIM)

set(CASES clear winding texture_point texture_linear alpha_blend z_test transform light fog stages missing_inputs pixel_shader depth_compare
    clipping indexed_dynamic dxt mipmaps render_target reset modes hidden_window present present_part surface_dc d3dx_formats d3dx_jpeg d3dx_scale d3dx_requirements d3dx_surfaces d3dx_errors
    d3dx_math_kit d3dx_extra_formats d3dx_cube_volume d3dx_palette_save_normal d3dx_constants d3dx_drawing d3dx_effects d3dx_effects_drawn)
foreach(case ${CASES})
    add_test(NAME d3d9_${case} COMMAND d3d9_tests ${case})
    set_tests_properties(d3d9_${case} PROPERTIES TIMEOUT 60
        ENVIRONMENT "HOME=${folder}/home;SDL_VIDEO_DRIVER=dummy;PICTURES=${folder}/pictures")
endforeach()
set_target_properties(d3d9_tests PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${folder}")
if(KIT_CONVERT_PYTHON)
    add_test(NAME d3d9_pipelines COMMAND "${KIT_CONVERT_PYTHON}" -B "${PROJECT_SOURCE_DIR}/tests/python/test_pipelines.py" "$<TARGET_FILE:d3d9_tests>")
    set_tests_properties(d3d9_pipelines PROPERTIES TIMEOUT 120)
endif()

# The way a game is added. Its pictures are taken by the kit's own test options. On the real clock the cube
# would be caught at a different angle each time, sometimes with its arrow hidden.
kit_add_game(d3d9_cube SOURCES cube.cpp)
kit_use_d3d9(d3d9_cube)
add_test(NAME d3d9_cube COMMAND d3d9_cube --clock virtual --shot 300:cube_a.png --shot 900:cube_b.png --press 1000:F --shot 1500:cube_full.png
    --press 1600:F --shot 2000:cube_c.png --quit 2200 WORKING_DIRECTORY "${folder}/pictures")
add_test(NAME d3d9_cube_pictures COMMAND d3d9_tests cube_pictures)
set_tests_properties(d3d9_cube d3d9_cube_pictures PROPERTIES TIMEOUT 60
    ENVIRONMENT "HOME=${folder}/home;SDL_VIDEO_DRIVER=dummy;PICTURES=${folder}/pictures")
set_tests_properties(d3d9_cube_pictures PROPERTIES DEPENDS d3d9_cube)
