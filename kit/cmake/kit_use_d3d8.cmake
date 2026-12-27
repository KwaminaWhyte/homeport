# Direct3D 8 for games: kit_use_d3d8(<game>) after kit_add_game(<game> ...).
# DXVK's Direct3D 8 draws with its Direct3D 9, so this is kit_use_d3d9 and one more library.
add_library(kit_d3d8_headers INTERFACE)
target_include_directories(kit_d3d8_headers INTERFACE "${KIT_DIR}/include_d3d8")

if(TARGET kit_d3d9 AND EXISTS "${KIT_DXVK}/libdxvk_d3d8.dylib")
    file(GLOB d3d8_sources CONFIGURE_DEPENDS "${KIT_DIR}/src/d3d8/*.c")
    add_library(kit_d3d8_objects OBJECT ${d3d8_sources})
    target_compile_options(kit_d3d8_objects PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(kit_d3d8_objects PUBLIC kit_flags kit_d3d8_headers)
    add_library(kit_d3d8 INTERFACE)
    target_link_libraries(kit_d3d8 INTERFACE kit_d3d8_headers kit_d3d8_objects $<TARGET_OBJECTS:kit_d3d8_objects>
        "${KIT_DXVK}/libdxvk_d3d8.dylib")
else()
    message(STATUS "Direct3D 8: headers only, run kit/third_party/dxvk/fetch.sh and build.sh for the rest")
endif()

function(kit_use_d3d8 name)
    if(TARGET ${name}_game)
        target_link_libraries(${name}_game PRIVATE kit_d3d8_headers)
    endif()
    if(NOT TARGET kit_d3d8)
        message(WARNING "${name}: Direct3D 8 libraries missing, linking will fail")
        return()
    endif()
    kit_use_d3d9(${name})
    target_link_libraries(${name} PRIVATE kit_d3d8)
    add_custom_command(TARGET ${name} POST_BUILD COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${KIT_DXVK}/libdxvk_d3d8.dylib" "$<TARGET_FILE_DIR:${name}>" VERBATIM)
endfunction()
