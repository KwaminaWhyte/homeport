# The Win32 layer, drawing layer and window layer, as one set of objects under the plain Win32 names.
set(KIT_DIR "${CMAKE_CURRENT_SOURCE_DIR}" CACHE INTERNAL "")
set(posix "${KIT_DIR}/src/platform/posix")
find_package(SDL3 REQUIRED CONFIG)
get_target_property(headers SDL3::Headers INTERFACE_INCLUDE_DIRECTORIES)
set(KIT_SDL_HEADERS "${headers}" CACHE INTERNAL "For the code of converted games")
find_package(LibLZMA REQUIRED)
find_package(ZLIB REQUIRED)
find_package(Threads REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(FLUIDSYNTH REQUIRED IMPORTED_TARGET fluidsynth>=2.2)

# Flags the original compilers implied: signed char, two-step multiply-add, wrapping integers.
add_library(kit_flags INTERFACE)
target_include_directories(kit_flags SYSTEM INTERFACE "${posix}/include" "${KIT_DIR}/src/mfc/include" "$<$<BOOL:${APPLE}>:${posix}/include_darwin>")
target_compile_options(kit_flags INTERFACE "SHELL:-include \"${posix}/include/rr95_posix_prelude.h\"" -fsigned-char
    -ffp-contract=off -fno-strict-aliasing -fwrapv $<$<COMPILE_LANGUAGE:C>:-fno-common>
    # wchar_t has 16 bits on Windows.
    $<$<COMPILE_LANGUAGE:CXX>:-fshort-wchar>
    -fno-builtin-wcslen) # clang would call the Mac's own for a loop over 16-bit characters, which counts 32-bit ones

file(GLOB sources CONFIGURE_DEPENDS "${posix}/*.c" src/compat/*.c src/shim/*.c src/window/*.c
    src/ddraw/*.cpp src/dsound/*.c src/dsound/*.cpp src/xaudio2/*.c src/xaudio2/*.cpp src/wasapi/*.c src/wasapi/*.cpp src/mf/*.c src/mf/*.cpp src/dplay/*.c src/dmusic/*.cpp src/d3dx/*.cpp src/d3dxof/*.cpp src/dinput/*.c src/dinput/*.cpp src/xinput/*.c src/dshow/*.c src/dshow/*.cpp src/mfc/*.cpp src/opengl/*.c src/gdiplus/*.cpp)
if(APPLE)
    list(REMOVE_ITEM sources "${posix}/host_linux.c" "${KIT_DIR}/src/dshow/film_none.c" "${KIT_DIR}/src/window/mouse_counts_none.c" "${KIT_DIR}/src/window/rate_label_none.c" "${KIT_DIR}/src/window/numbers_none.c" "${KIT_DIR}/src/window/panel_none.c" "${KIT_DIR}/src/window/screen_none.c" "${KIT_DIR}/src/opengl/gl_mac_none.c"
        "${KIT_DIR}/src/dinput/wheel_none.c" "${KIT_DIR}/src/dinput/wheel_darwin.c" "${posix}/codec_none.c" "${posix}/codec_darwin.c" "${posix}/midi_apple_none.c" "${posix}/midi_apple_darwin.c")
else()
    list(REMOVE_ITEM sources "${posix}/host_darwin.c" "${KIT_DIR}/src/dinput/wheel_darwin.c" "${posix}/codec_darwin.c" "${posix}/midi_apple_darwin.c")
endif()
list(REMOVE_ITEM sources "${KIT_DIR}/src/window/main.c")
file(GLOB drawing CONFIGURE_DEPENDS src/compat/*.c)
set_source_files_properties(${drawing} PROPERTIES COMPILE_OPTIONS "-include;${posix}/system_alloc.h")
set_source_files_properties(src/shim/shim_gdi.c PROPERTIES COMPILE_DEFINITIONS RR95_GDI_PUBLIC_NAMES)
# Only the file layer itself opens native paths; everything else goes through its path translation.
file(GLOB posix_sources CONFIGURE_DEPENDS "${posix}/*.c")
set_source_files_properties(${posix_sources} PROPERTIES COMPILE_DEFINITIONS RR95_POSIX_PATHS_IMPLEMENTATION)

add_library(kit_objects OBJECT ${sources})
target_include_directories(kit_objects PRIVATE "${posix}")
target_compile_definitions(kit_objects PRIVATE $<$<COMPILE_LANGUAGE:CXX>:NOMINMAX>)
target_compile_options(kit_objects PRIVATE -Wall -Wextra -Werror)
target_link_libraries(kit_objects PUBLIC kit_flags SDL3::SDL3 LibLZMA::LibLZMA ZLIB::ZLIB Threads::Threads PkgConfig::FLUIDSYNTH)

if(APPLE) # without the kit's flags: the Mac's headers and the Windows ones cannot meet in one file
    add_library(kit_film OBJECT src/dshow/film_darwin.m src/dshow/film_avi_darwin.m)
    add_library(kit_mouse OBJECT src/window/mouse_counts_darwin.m src/window/views_darwin.m src/window/rate_label_darwin.m src/window/numbers_darwin.m src/window/graphics_time_darwin.m src/window/panel_darwin.m src/window/screen_darwin.m)
    target_link_libraries(kit_mouse PRIVATE SDL3::SDL3)
    add_library(kit_opengl OBJECT src/opengl/gl_mac_darwin.m)
    set_source_files_properties(src/dshow/film_darwin.m src/dshow/film_avi_darwin.m src/window/mouse_counts_darwin.m src/window/views_darwin.m src/window/rate_label_darwin.m src/window/numbers_darwin.m src/window/graphics_time_darwin.m src/window/panel_darwin.m src/window/screen_darwin.m src/opengl/gl_mac_darwin.m PROPERTIES LANGUAGE C COMPILE_OPTIONS "-x;objective-c;-fobjc-arc;-Wall;-Wextra;-Werror")
    add_library(kit_wheel OBJECT src/dinput/wheel_darwin.c src/platform/posix/codec_darwin.c src/platform/posix/midi_apple_darwin.c)
    target_compile_options(kit_wheel PRIVATE -Wall -Wextra -Werror)
endif()

# Objects, not an archive: a real function must win over the layer's weak placeholder of the same name.
add_library(kit INTERFACE)
target_link_libraries(kit INTERFACE kit_objects $<TARGET_OBJECTS:kit_objects>)
if(APPLE)
    target_link_libraries(kit INTERFACE c++) # for programs written in C
    target_link_libraries(kit INTERFACE kit_film $<TARGET_OBJECTS:kit_film> kit_mouse $<TARGET_OBJECTS:kit_mouse> kit_wheel $<TARGET_OBJECTS:kit_wheel>
        kit_opengl $<TARGET_OBJECTS:kit_opengl> "-framework Metal" "-framework IOSurface" # OpenGL itself is opened when a program asks for it
        "-framework AVFoundation" "-framework VideoToolbox" "-framework AudioToolbox" "-framework CoreMedia" "-framework CoreVideo" "-framework QuartzCore" "-framework AppKit" "-framework IOKit" "-framework CoreFoundation"
        "-framework CoreText" "-framework CoreGraphics" "-framework ImageIO")
    target_link_options(kit INTERFACE -Wl,-dead_strip -Wl,-U,_rr95_exe_strings -Wl,-U,_rr95_exe_string_count -Wl,-U,_shim_log
        -Wl,-U,_kit_program_resources -Wl,-U,_kit_program_resources_size -Wl,-U,_kit_program_name -Wl,-U,_kit_program_file
        -Wl,-U,_kit_higher_level_device -Wl,-U,_kit_code_page)
endif()

# The wide half of the C++ library for a 16-bit wchar_t, for C++ programs built with UNICODE.
if(APPLE)
    add_library(kit_wide_flags INTERFACE)
    target_include_directories(kit_wide_flags SYSTEM BEFORE INTERFACE "${KIT_DIR}/src/cxx/include")
    add_library(kit_wide_stl OBJECT src/cxx/wide_stl.cpp src/cxx/wide_crt.c)
    target_compile_options(kit_wide_stl PRIVATE -fshort-wchar)
    target_link_libraries(kit_wide_stl PRIVATE kit_wide_flags kit_flags)
    add_library(kit_wide INTERFACE)
    target_link_libraries(kit_wide INTERFACE $<TARGET_OBJECTS:kit_wide_stl>)
    # The program's 16-bit wide functions must not reach the system's libraries, which use 32 bits.
    target_link_options(kit_wide INTERFACE -Wl,-no_exported_symbols)
endif()

add_library(kit_main OBJECT src/window/main.c)
target_link_libraries(kit_main PUBLIC kit_flags SDL3::SDL3)
include("${KIT_DIR}/cmake/kit_add_game.cmake")
include("${KIT_DIR}/cmake/kit_use_d3d9.cmake")
include("${KIT_DIR}/cmake/kit_use_d3d8.cmake")
include("${KIT_DIR}/cmake/kit_use_d3d7.cmake")
include("${KIT_DIR}/cmake/kit_use_d3d11.cmake")
include("${KIT_DIR}/cmake/kit_use_d3d10.cmake")
include("${KIT_DIR}/cmake/kit_use_d3d12.cmake")
include("${KIT_DIR}/cmake/kit_use_vulkan.cmake")
