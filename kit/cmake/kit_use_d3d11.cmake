# Direct3D 11 and DXGI for games: kit_use_d3d11(<game>) after kit_add_game(<game> ...).
# The drawing is DXVK on MoltenVK, built once by kit/third_party/dxvk/{fetch,build}.sh.
set(KIT_DXVK "${KIT_DIR}/third_party/dxvk/out" CACHE PATH "Folder with the DXVK libraries and MoltenVK")

add_library(kit_d3d11_headers INTERFACE)
target_include_directories(kit_d3d11_headers INTERFACE "${KIT_DIR}/include_d3d11" "${KIT_DIR}/src/d3d11")

if(EXISTS "${KIT_DXVK}/libdxvk_d3d11.dylib" AND EXISTS "${KIT_DXVK}/libdxvk_dxgi.dylib" AND EXISTS "${KIT_DXVK}/libMoltenVK.dylib")
    file(GLOB d3d11_sources CONFIGURE_DEPENDS "${KIT_DIR}/src/d3d11/*.c" "${KIT_DIR}/src/d3d11/*.cpp")
    add_library(kit_d3d11_objects OBJECT ${d3d11_sources})
    target_include_directories(kit_d3d11_objects PRIVATE "${KIT_DIR}/src/d3d9" "${KIT_DIR}/include_d3d9")
    target_compile_definitions(kit_d3d11_objects PRIVATE $<$<COMPILE_LANGUAGE:CXX>:NOMINMAX>)
    target_compile_options(kit_d3d11_objects PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(kit_d3d11_objects PUBLIC kit_flags kit_d3d11_headers SDL3::SDL3)
    add_library(kit_d3d11 INTERFACE)
    target_link_libraries(kit_d3d11 INTERFACE kit_d3d11_headers kit_d3d11_objects $<TARGET_OBJECTS:kit_d3d11_objects>
        "${KIT_DXVK}/libdxvk_dxgi.dylib" "${KIT_DXVK}/libdxvk_d3d11.dylib")
else()
    message(STATUS "Direct3D 11: headers only, run kit/third_party/dxvk/fetch.sh and build.sh for the rest")
endif()

function(kit_use_d3d11 name)
    if(TARGET ${name}_game)
        target_link_libraries(${name}_game PRIVATE kit_d3d11_headers)
    endif()
    if(NOT TARGET kit_d3d11)
        message(WARNING "${name}: Direct3D 11 libraries missing, linking will fail")
        return()
    endif()
    target_link_libraries(${name} PRIVATE kit_d3d11)
    set_target_properties(${name} PROPERTIES LINKER_LANGUAGE CXX
        BUILD_WITH_INSTALL_RPATH ON INSTALL_RPATH "@executable_path")
    add_custom_command(TARGET ${name} POST_BUILD COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${KIT_DXVK}/libdxvk_dxgi.dylib" "${KIT_DXVK}/libdxvk_d3d11.dylib" "${KIT_DXVK}/libMoltenVK.dylib"
        "${KIT_DXVK}/Direct3D-licences.txt" "$<TARGET_FILE_DIR:${name}>" VERBATIM)
endfunction()
