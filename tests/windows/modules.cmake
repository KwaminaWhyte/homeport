# Converted multi-module test: forwarded exports, per-module TLS, DllMain notifications, subfolder .ocx, LoadLibrary/FreeLibrary.
if(NOT KIT_CONVERT_PYTHON)
    return()
endif()
set(modules_exe "${CMAKE_CURRENT_BINARY_DIR}/modules.exe")
file(GLOB modules_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/modules/*")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${modules_sources})
execute_process(COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/modules/build.sh" "${CMAKE_CURRENT_BINARY_DIR}"
    RESULT_VARIABLE modules_failed)
if(modules_failed EQUAL 3)
    message(STATUS "windows-modules: skipped, it needs llvm and lld")
    return()
elseif(modules_failed)
    message(FATAL_ERROR "windows-modules did not build")
endif()
# These two come packed.
execute_process(COMMAND "${KIT_CONVERT_PYTHON}" -B "${PROJECT_SOURCE_DIR}/tests/python/upx_fixtures.py" "${modules_exe}" "${CMAKE_CURRENT_BINARY_DIR}/modules_quiet.dll"
    COMMAND_ERROR_IS_FATAL ANY)
# Discovered modules are not hashed by kit_convert_game, so always convert this test again.
file(REMOVE "${CMAKE_CURRENT_BINARY_DIR}/windows-modules_code/made_from.txt")
kit_convert_game(windows-modules "${modules_exe}" MODULES
    "${CMAKE_CURRENT_BINARY_DIR}/modules_dyn.dll"
    "${CMAKE_CURRENT_BINARY_DIR}/modules_holds.dll" # it brings modules_held.dll
    "${CMAKE_CURRENT_BINARY_DIR}/modules_fail.dll"
    "${CMAKE_CURRENT_BINARY_DIR}/modules_quiet.dll"
    "${CMAKE_CURRENT_BINARY_DIR}/modules_texts.dll"
    "${CMAKE_CURRENT_BINARY_DIR}/modules_lost.dll"
    "${CMAKE_CURRENT_BINARY_DIR}/modules_asks.dll")
configure_file("${CMAKE_CURRENT_BINARY_DIR}/modules_unknown.dll" "${CMAKE_BINARY_DIR}/bin/windows-modules/modules_unknown.dll" COPYONLY)
configure_file("${CMAKE_CURRENT_BINARY_DIR}/modules_fail.dll" "${CMAKE_BINARY_DIR}/bin/windows-modules/modules_fail.dll" COPYONLY)
add_test(NAME converted_modules COMMAND windows-modules)
set_tests_properties(converted_modules PROPERTIES TIMEOUT 60
    ENVIRONMENT "HOME=${CMAKE_BINARY_DIR}/tests/home;SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;RR95_DEBUG_OUTPUT=1")
