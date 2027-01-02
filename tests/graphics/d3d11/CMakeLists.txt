# A Direct3D 11 window that clears its back buffer to a colour and presents. Its picture is taken with --shot.
if(TARGET kit_d3d11)
    kit_add_game(d3d11_smoke SOURCES smoke.cpp)
    kit_use_d3d11(d3d11_smoke)
    add_test(NAME d3d11_smoke COMMAND d3d11_smoke --clock virtual --shot 200:smoke.png --quit 400)
    set_tests_properties(d3d11_smoke PROPERTIES TIMEOUT 60
        ENVIRONMENT "HOME=${CMAKE_BINARY_DIR}/tests/d3d11/home;SDL_VIDEO_DRIVER=dummy;PICTURES=${CMAKE_BINARY_DIR}/tests/d3d11")
    # Five draw calls a frame, with shaders made by the converter's own compiler.
    kit_convert_support(converter converter_headers 32)
    kit_add_game(d3d11_draws SOURCES draws.cpp "${PROJECT_SOURCE_DIR}/convert/shaders/hlsl_front.cpp" "${PROJECT_SOURCE_DIR}/convert/shaders/hlsl_gen10.cpp")
    target_include_directories(d3d11_draws_game PRIVATE ${converter_headers})
    kit_use_d3d11(d3d11_draws)
    file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/tests/d3d11/home/Library/Application Support")
endif()
