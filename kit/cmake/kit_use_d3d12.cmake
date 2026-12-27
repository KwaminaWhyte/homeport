# Direct3D 12 for games: kit_use_d3d12(<game>) after kit_add_game(<game> ...). DXGI comes with it, from kit_use_d3d11.cmake.
# The kit has its own layer on MoltenVK (kit/src/d3d12); dxil-spirv, built once by kit/third_party/d3d12/{fetch,build}.sh,
# translates the shaders.
set(KIT_D3D12 "${KIT_DIR}/third_party/d3d12/out" CACHE PATH "Folder with libdxil-spirv.dylib and the Direct3D 12 and Vulkan headers")

add_library(kit_d3d12_headers INTERFACE)
target_include_directories(kit_d3d12_headers INTERFACE "${KIT_DIR}/include_d3d12" "${KIT_DIR}/src/d3d12" "${KIT_DIR}/src/d3d11")
target_include_directories(kit_d3d12_headers SYSTEM INTERFACE "${KIT_D3D12}/include")

if(TARGET kit_d3d11 AND EXISTS "${KIT_D3D12}/libdxil-spirv.dylib" AND EXISTS "${KIT_D3D12}/include/directx/d3d12.h")
    file(GLOB d3d12_sources CONFIGURE_DEPENDS "${KIT_DIR}/src/d3d12/*.cpp")
    add_library(kit_d3d12_objects OBJECT ${d3d12_sources})
    target_compile_definitions(kit_d3d12_objects PRIVATE NOMINMAX)
    target_include_directories(kit_d3d12_objects PRIVATE "${KIT_DIR}/src/d3d9")
    # Vulkan's structures are filled in by name after an initialiser with only their type.
    target_compile_options(kit_d3d12_objects PRIVATE -Wall -Wextra -Werror -Wno-missing-field-initializers)
    target_link_libraries(kit_d3d12_objects PUBLIC kit_flags kit_d3d12_headers)
    add_library(kit_d3d12 INTERFACE)
    target_link_libraries(kit_d3d12 INTERFACE kit_d3d12_headers kit_d3d12_objects $<TARGET_OBJECTS:kit_d3d12_objects>
        "${KIT_D3D12}/libdxil-spirv.dylib" "${KIT_DXVK}/libMoltenVK.dylib")
else()
    message(STATUS "Direct3D 12: headers only, run fetch.sh and build.sh in kit/third_party/dxvk and kit/third_party/d3d12 for the rest")
endif()

function(kit_use_d3d12 name)
    if(TARGET ${name}_game)
        target_link_libraries(${name}_game PRIVATE kit_d3d12_headers)
    endif()
    if(NOT TARGET kit_d3d12)
        message(WARNING "${name}: Direct3D 12 libraries missing, linking will fail")
        return()
    endif()
    kit_use_d3d11(${name})
    target_link_libraries(${name} PRIVATE kit_d3d12)
    add_custom_command(TARGET ${name} POST_BUILD COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${KIT_D3D12}/libdxil-spirv.dylib" "${KIT_D3D12}/Direct3D-12-licences.txt" "$<TARGET_FILE_DIR:${name}>" VERBATIM)
endfunction()
