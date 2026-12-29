# Direct3D 3 to 7 for games: kit_use_d3d7(<game>) after kit_add_game(<game> ...).
# D7VK wraps the kit's DirectDraw and draws with DXVK's Direct3D 9, built once by kit/third_party/d7vk/{fetch,build}.sh. It
# has that Direct3D 9 inside, but shares its host and MoltenVK, so this is kit_use_d3d9 and one more library.
# kit_use_d3d7(<program> AT_RUN_TIME) links it without turning it on: see kit/src/d3d7/kit_d3d7.h.
set(KIT_D7VK "${KIT_DIR}/third_party/d7vk/out" CACHE PATH "Folder with libdxvk_ddraw.dylib")

add_library(kit_d3d7_headers INTERFACE)
target_include_directories(kit_d3d7_headers INTERFACE "${KIT_DIR}/include_d3d7")

if(TARGET kit_d3d9 AND EXISTS "${KIT_D7VK}/libdxvk_ddraw.dylib")
    set(layer "${KIT_DIR}/src/d3d7/d3d7_layer_darwin.m")
    set_source_files_properties("${layer}" PROPERTIES LANGUAGE C COMPILE_OPTIONS "-x;objective-c;-fobjc-arc")
    add_library(kit_d3d7_objects OBJECT "${KIT_DIR}/src/d3d7/d3d7_host.c" "${KIT_DIR}/src/d3d7/d3d7_guids.c" "${layer}")
    add_library(kit_d3d7_always OBJECT "${KIT_DIR}/src/d3d7/d3d7_always.c")
    foreach(part kit_d3d7_objects kit_d3d7_always)
        target_compile_options(${part} PRIVATE -Wall -Wextra -Werror)
        target_link_libraries(${part} PUBLIC kit_flags kit_d3d7_headers SDL3::SDL3)
    endforeach()
    add_library(kit_d3d7 INTERFACE)
    target_link_libraries(kit_d3d7 INTERFACE kit_d3d7_headers kit_d3d7_objects $<TARGET_OBJECTS:kit_d3d7_objects>
        "${KIT_D7VK}/libdxvk_ddraw.dylib")
else()
    message(STATUS "Direct3D 3 to 7: headers only, run kit/third_party/d7vk/fetch.sh and build.sh for the rest")
endif()

function(kit_use_d3d7 name)
    cmake_parse_arguments(D3D7 "AT_RUN_TIME" "" "" ${ARGN})
    if(TARGET ${name}_game)
        target_link_libraries(${name}_game PRIVATE kit_d3d7_headers)
    endif()
    if(NOT TARGET kit_d3d7)
        message(WARNING "${name}: Direct3D 3 to 7 library missing, linking will fail")
        return()
    endif()
    kit_use_d3d9(${name})
    target_link_libraries(${name} PRIVATE kit_d3d7)
    if(NOT D3D7_AT_RUN_TIME)
        target_link_libraries(${name} PRIVATE $<TARGET_OBJECTS:kit_d3d7_always>)
    endif()
    add_custom_command(TARGET ${name} POST_BUILD COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${KIT_D7VK}/libdxvk_ddraw.dylib" "${KIT_D7VK}/D7VK-licences.txt" "$<TARGET_FILE_DIR:${name}>" VERBATIM)
endfunction()
