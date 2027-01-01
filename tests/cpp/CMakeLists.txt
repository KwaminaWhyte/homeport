# Windows programs that use our own build of the C++ library, converted with it like a game. Skipped where kit/third_party/cpp is not built.
if(NOT KIT_CONVERT_PYTHON)
    return()
endif()

function(cpp_test name) # and the sizes
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${name}.cpp build.sh "${PROJECT_SOURCE_DIR}/kit/third_party/cpp/src/start.cpp"
        "${PROJECT_SOURCE_DIR}/kit/third_party/cpp/old/streams71.h" "${PROJECT_SOURCE_DIR}/kit/third_party/cpp/old/string71.h" "${PROJECT_SOURCE_DIR}/kit/third_party/cpp/old/start.cpp"
        "${PROJECT_SOURCE_DIR}/kit/third_party/cpp/old/vcomp90.cpp" "${PROJECT_SOURCE_DIR}/kit/third_party/cpp/old/streams90.h"
        "${PROJECT_SOURCE_DIR}/kit/third_party/cpp/old/mfc71.h" mfc.rc)
    foreach(size ${ARGN})
        set(exe "${CMAKE_CURRENT_BINARY_DIR}/${size}/${name}.exe")
        file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/${size}")
        execute_process(COMMAND ./build.sh ${size} "${exe}" ${name}.cpp WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" RESULT_VARIABLE failed)
        if(failed EQUAL 3)
            message(STATUS "cpp${size}-${name}: skipped, it needs llvm@22, lld@22 and kit/third_party/cpp built")
            continue()
        elseif(failed)
            message(FATAL_ERROR "cpp${size}-${name} did not build")
        endif()
        kit_convert_game(cpp${size}-${name} "${exe}")
        foreach(clock virtual real)
            set(home "${CMAKE_BINARY_DIR}/tests/home/cpp${size}_${name}_${clock}")
            file(MAKE_DIRECTORY "${home}/Library/Application Support")
            add_test(NAME converted_cpp${size}_${name}_${clock}_clock COMMAND cpp${size}-${name} --clock ${clock})
            # One after the other: they write files of the same names into the folder that the programs start in.
            set_tests_properties(converted_cpp${size}_${name}_${clock}_clock PROPERTIES TIMEOUT 60 RESOURCE_LOCK cpp_streams PASS_REGULAR_EXPRESSION "all passed" FAIL_REGULAR_EXPRESSION "FAILED"
                ENVIRONMENT "HOME=${home};SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy")
        endforeach()
    endforeach()
endfunction()

cpp_test(streams 32 64)
cpp_test(old71 32)
cpp_test(old90 32)
cpp_test(mfc 32)
cpp_test(openmp 32)
