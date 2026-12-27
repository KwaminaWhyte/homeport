# Direct3D 9 for games: kit_use_d3d9(<game>) after kit_add_game(<game> ...).
# The drawing is DXVK on MoltenVK, built once by kit/third_party/dxvk/{fetch,build}.sh. Without that
# the headers still work, so a game's source can be compiled before the libraries are there.
set(KIT_DXVK "${KIT_DIR}/third_party/dxvk/out" CACHE PATH "Folder with libdxvk_d3d9.dylib and libMoltenVK.dylib")

add_library(kit_d3d9_headers INTERFACE)
target_include_directories(kit_d3d9_headers INTERFACE "${KIT_DIR}/include_d3d9")

if(EXISTS "${KIT_DXVK}/libdxvk_d3d9.dylib" AND EXISTS "${KIT_DXVK}/libMoltenVK.dylib")
    file(GLOB d3d9_sources CONFIGURE_DEPENDS "${KIT_DIR}/src/d3d9/*.c" "${KIT_DIR}/src/d3d9/*.cpp")
    add_library(kit_d3d9_objects OBJECT ${d3d9_sources})
    target_compile_definitions(kit_d3d9_objects PRIVATE $<$<COMPILE_LANGUAGE:CXX>:NOMINMAX>)
    target_compile_options(kit_d3d9_objects PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(kit_d3d9_objects PUBLIC kit_flags kit_d3d9_headers SDL3::SDL3)
    if(APPLE)
        target_link_libraries(kit_d3d9_objects PUBLIC "-framework ImageIO" "-framework CoreGraphics" "-framework CoreFoundation")
    endif()
    add_library(kit_d3d9 INTERFACE)
    target_link_libraries(kit_d3d9 INTERFACE kit_d3d9_headers kit_d3d9_objects $<TARGET_OBJECTS:kit_d3d9_objects>
        "${KIT_DXVK}/libdxvk_d3d9.dylib")
else()
    message(STATUS "Direct3D 9: headers only, run kit/third_party/dxvk/fetch.sh and build.sh for the rest")
endif()

function(kit_use_d3d9 name)
    if(TARGET ${name}_game)
        target_link_libraries(${name}_game PRIVATE kit_d3d9_headers)
    endif()
    if(NOT TARGET kit_d3d9)
        message(WARNING "${name}: Direct3D 9 libraries missing, linking will fail")
        return()
    endif()
    target_link_libraries(${name} PRIVATE kit_d3d9)
    set_target_properties(${name} PROPERTIES LINKER_LANGUAGE CXX
        BUILD_WITH_INSTALL_RPATH ON INSTALL_RPATH "@executable_path")
    add_custom_command(TARGET ${name} POST_BUILD COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${KIT_DXVK}/libdxvk_d3d9.dylib" "${KIT_DXVK}/libMoltenVK.dylib" "${KIT_DXVK}/Direct3D-licences.txt"
        "$<TARGET_FILE_DIR:${name}>" VERBATIM)
endfunction()
