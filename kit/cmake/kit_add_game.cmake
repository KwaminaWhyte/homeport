find_program(KIT_RC llvm-rc HINTS /opt/homebrew/opt/llvm/bin /opt/homebrew/opt/llvm@22/bin /usr/lib/llvm-22/bin)

include("${KIT_DIR}/cmake/kit_microsoft_text.cmake")

# kit_add_game(<name> SOURCES ... [RC file.rc | IMAGE original.exe] [INCLUDES ...] [DEFINES ...] [OPTIONS ...] [DATA dir]
#              [FILES ...] [START_IN folder] [PROGRAM_FILE file] [HIGHER_LEVEL_DEVICE])
#   RC      the game's resource script, compiled into the program
#   IMAGE   an original .exe or .dll, linked in as data for its resources; it never runs
#   OPTIONS compiler options for the game's own source
#   DATA    a folder whose contents are placed beside the program
#   FILES   single files placed beside the program
#   START_IN the folder beside the program that it starts in, as a Windows shortcut's "Start in" sets
#   PROGRAM_FILE the original program below DATA: a game that asks where it lies looks for its files from there
#   HIGHER_LEVEL_DEVICE Direct3D 12 gives the game a device although it asks for a higher feature level than the kit's has. For
#           a game that asks for the level and does not use what is new in it; what it uses all the same fails there
function(kit_add_game name)
    cmake_parse_arguments(GAME "HIGHER_LEVEL_DEVICE" "RC;IMAGE;DATA;START_IN;PROGRAM_FILE" "SOURCES;INCLUDES;DEFINES;OPTIONS;FILES" ${ARGN})
    set(blob "")
    kit_microsoft_text(overlay)
    if(GAME_RC)
        if(NOT KIT_RC)
            message(FATAL_ERROR "${name}: llvm-rc not found (brew install llvm)")
        endif()
        get_filename_component(rc "${GAME_RC}" ABSOLUTE)
        get_filename_component(rc_dir "${rc}" DIRECTORY)
        set(blob "${CMAKE_CURRENT_BINARY_DIR}/${name}.res")
        set(rc_options "")
        foreach(folder ${GAME_INCLUDES})
            get_filename_component(folder "${folder}" ABSOLUTE)
            list(APPEND rc_options -I "${folder}")
        endforeach()
        foreach(define ${GAME_DEFINES})
            list(APPEND rc_options "-D${define}")
        endforeach()
        add_custom_command(OUTPUT "${blob}" COMMAND bash "${KIT_DIR}/cmake/compile_rc.sh" "${KIT_RC}"
            "${KIT_DIR}/src/platform/posix/include" "${rc}" "${blob}" "${CMAKE_C_COMPILER}" -I "${KIT_DIR}/src/mfc/include" ${overlay} ${rc_options}
            DEPENDS "${rc}" "${KIT_DIR}/cmake/compile_rc.sh" WORKING_DIRECTORY "${rc_dir}" VERBATIM)
    elseif(GAME_IMAGE)
        get_filename_component(blob "${GAME_IMAGE}" ABSOLUTE)
    endif()
    set(embed "${CMAKE_CURRENT_BINARY_DIR}/${name}_program.c")
    set(text "#include <stddef.h>\nconst char kit_program_name[] = \"${name}\";\n"
        "const char kit_start_folder[] = \"${GAME_START_IN}\";\n")
    if(GAME_PROGRAM_FILE)
        string(APPEND text "const char kit_program_file[] = \"${GAME_PROGRAM_FILE}\";\n")
    endif()
    if(GAME_HIGHER_LEVEL_DEVICE)
        string(APPEND text "const int kit_higher_level_device = 1;\n")
    endif()
    if(blob)
        string(APPEND text "__asm__(\".section __TEXT,__const\\n.globl _kit_program_resources\\n.p2align 4\\n_kit_program_resources:\\n\"\n"
            "\".incbin \\\"${blob}\\\"\\n_kit_program_resources_end:\\n.globl _kit_program_resources_size\\n.p2align 3\\n\"\n"
            "\"_kit_program_resources_size:\\n.quad _kit_program_resources_end - _kit_program_resources\\n.text\\n\");\n")
    endif()
    file(CONFIGURE OUTPUT "${embed}" CONTENT "${text}" @ONLY)
    if(blob)
        set_source_files_properties("${embed}" PROPERTIES OBJECT_DEPENDS "${blob}")
    endif()

    add_library(${name}_game OBJECT ${GAME_SOURCES})
    target_link_libraries(${name}_game PRIVATE kit_flags)
    target_include_directories(${name}_game PRIVATE ${GAME_INCLUDES})
    target_compile_definitions(${name}_game PRIVATE ${GAME_DEFINES})
    target_compile_options(${name}_game PRIVATE -w ${overlay}
        -fshort-wchar # Windows characters are 16 bits wide
        -fno-builtin-wcslen # or clang calls the Mac's own for a loop over them, which counts 32-bit ones
        # Visual C++ lets a function end without its return, and the caller gets whatever was there.
        $<$<COMPILE_LANGUAGE:CXX>:-fno-strict-return>
        "SHELL:-include \"${KIT_DIR}/src/window/game_names.h\""
        # Old code passes callbacks and pointers whose types differ only in width.
        $<$<COMPILE_LANGUAGE:C>:-Wno-incompatible-function-pointer-types>
        # What Microsoft's C++ compiler accepts: anonymous structures, __super and friends, templates that are
        # only checked when used, and the address of a temporary object.
        $<$<COMPILE_LANGUAGE:CXX>:-fms-extensions> $<$<COMPILE_LANGUAGE:CXX>:-fdelayed-template-parsing>
        # It also finds a template's inherited members by their plain names. The flag for that hides that this is
        # clang, which the Mac's own headers must know.
        "$<$<COMPILE_LANGUAGE:CXX>:SHELL:-fms-compatibility -fms-compatibility-version=19.30 -U_MSC_VER -U_MSC_FULL_VER -U_MSC_BUILD -U_MSC_EXTENSIONS -D__GNUC__=4 -D__GNUC_MINOR__=2 -D__GNUC_PATCHLEVEL__=1 -D__GNUG__=4 -D__GXX_RTTI=1 -D__EXCEPTIONS=1>"
        $<$<COMPILE_LANGUAGE:CXX>:-Wno-address-of-temporary>
        # Microsoft's library keeps std::bind1st and the others that newer C++ took away.
        $<$<COMPILE_LANGUAGE:CXX>:-D_LIBCPP_ENABLE_CXX17_REMOVED_BINDERS>
        ${GAME_OPTIONS})
    add_executable(${name} "${embed}" $<TARGET_OBJECTS:${name}_game> $<TARGET_OBJECTS:kit_main>)
    set_target_properties(${name} PROPERTIES LINKER_LANGUAGE CXX RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/${name}")
    target_link_libraries(${name} PRIVATE kit)
    if("UNICODE" IN_LIST GAME_DEFINES AND TARGET kit_wide)
        target_link_libraries(${name}_game PRIVATE kit_wide_flags)
        target_link_libraries(${name} PRIVATE kit_wide)
    endif()
    add_custom_command(TARGET ${name} POST_BUILD COMMAND "${CMAKE_COMMAND}" -E copy_directory "${KIT_DIR}/assets/FONTS"
        "$<TARGET_FILE_DIR:${name}>/rr95data/FONTS" VERBATIM)
    if(GAME_DATA)
        get_filename_component(data "${GAME_DATA}" ABSOLUTE)
        add_custom_command(TARGET ${name} POST_BUILD COMMAND "${CMAKE_COMMAND}" -E copy_directory "${data}"
            "$<TARGET_FILE_DIR:${name}>" VERBATIM)
    endif()
    if(GAME_FILES)
        list(TRANSFORM GAME_FILES PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")
        add_custom_command(TARGET ${name} POST_BUILD COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${GAME_FILES}
            "$<TARGET_FILE_DIR:${name}>" VERBATIM)
    endif()
endfunction()

set(KIT_CONVERT_OPTIONS -O3)
if(APPLE AND CMAKE_SYSTEM_PROCESSOR MATCHES "arm64|aarch64")
    set(KIT_CONVERT_OPTIONS -O3 -mcpu=apple-m1)
endif()

# Whether a Windows program is for 64-bit x86, by its header.
function(kit_is_64_bit result exe)
    file(READ "${exe}" at OFFSET 60 LIMIT 4 HEX)
    string(REGEX REPLACE "^(..)(..)(..)(..)$" "0x\\4\\3\\2\\1" at "${at}")
    math(EXPR at "${at} + 4")
    file(READ "${exe}" machine OFFSET ${at} LIMIT 2 HEX)
    string(COMPARE EQUAL "${machine}" 6486 is)
    set(${result} ${is} PARENT_SCOPE)
endfunction()

# kit_convert_support(<files> <include folders> <32 or 64>): the part of a converted program that is the same for all, from convert/. The folder
# says for which size of program a file is; what both have is in shared/.
function(kit_convert_support files includes bits)
    set(folders32 runtime bridge shaders shared)
    set(folders64 runtime64 bridge64 shared)
    set(patterns "")
    foreach(folder ${folders${bits}})
        list(APPEND patterns "${KIT_DIR}/../convert/${folder}/*.c" "${KIT_DIR}/../convert/${folder}/*.cpp")
    endforeach()
    file(GLOB found CONFIGURE_DEPENDS ${patterns})
    list(SORT found COMPARE FILE_BASENAME)
    set(${files} ${found} PARENT_SCOPE)
    set(headers runtime runtime64 bridge bridge64 shaders shared)
    list(TRANSFORM headers PREPEND "${KIT_DIR}/../convert/")
    set(${includes} ${headers} PARENT_SCOPE)
endfunction()

# kit_convert_game(<name> <original.exe> [START addresses...] [DATA dir] [START_IN folder] [LOOK folder] [CODE_PAGE number] [HIGHER_LEVEL_DEVICE])
#   Turns a .exe into native code (convert/convert.py) and builds it on the kit. Programs for 32 and for 64 bits get different
#   parts of convert/, see kit_convert_support.
#   LOOK is a folder with DLLs that the program loads by name while it runs.
#   CODE_PAGE is for a program whose resources do not tell its 8-bit letters, or tell them wrong.
#   START lists code addresses the program reached that the converter did not find by itself.
set(KIT_CONVERT_PYTHON "" CACHE FILEPATH "Python with the capstone and pefile packages, for kit_convert_game")
# The DLLs that the converted code in a folder holds, and with `hashes` their contents. Each module_<n>.c takes one in as it is, by .incbin,
# which no compiler tells of: without OBJECT_DEPENDS an old DLL would stay in the program.
function(kit_converted_modules out files hashes)
    set(found "")
    set(contents "")
    file(GLOB sources "${out}/module_*.c")
    foreach(source ${sources})
        file(STRINGS "${source}" line REGEX "\\.incbin")
        if(line MATCHES "\\.incbin \" \"\\\\\"([^\"]+)\\\\\"")
            set(module "${CMAKE_MATCH_1}")
            if(NOT EXISTS "${module}")
                continue()
            endif()
            set_source_files_properties("${source}" PROPERTIES OBJECT_DEPENDS "${module}")
            file(SHA256 "${module}" hash)
            list(APPEND found "${module}")
            string(APPEND contents " ${hash}")
        endif()
    endforeach()
    set(${files} "${found}" PARENT_SCOPE)
    set(${hashes} "${contents}" PARENT_SCOPE)
endfunction()

function(kit_convert_game name exe)
    cmake_parse_arguments(CONVERT "HIGHER_LEVEL_DEVICE" "DATA;START_IN;LOOK;CODE_PAGE" "START;MODULES" ${ARGN})
    if(NOT KIT_CONVERT_PYTHON)
        message(STATUS "${name}: skipped, set KIT_CONVERT_PYTHON to a Python with capstone and pefile")
        return()
    endif()
    get_filename_component(exe "${exe}" ABSOLUTE)
    set(program_file "") # as app/build_code.py tells it to the games of the app
    if(CONVERT_DATA)
        get_filename_component(data "${CONVERT_DATA}" ABSOLUTE)
        file(RELATIVE_PATH program_file "${data}" "${exe}")
        if(program_file MATCHES "^\\.\\./")
            set(program_file "")
        endif()
    endif()
    set(out "${CMAKE_CURRENT_BINARY_DIR}/${name}_code")
    set(starts "")
    foreach(address ${CONVERT_START})
        list(APPEND starts --start ${address})
    endforeach()
    set(extra "")
    foreach(module ${CONVERT_MODULES})
        get_filename_component(module "${module}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
        list(APPEND extra --module "${module}")
    endforeach()
    if(CONVERT_LOOK)
        list(APPEND extra --look "${CONVERT_LOOK}")
    endif()
    if(CONVERT_CODE_PAGE)
        list(APPEND extra --code-page ${CONVERT_CODE_PAGE})
    endif()
    # Runs at configure time: the number of files it writes depends on the program.
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${exe}" "${KIT_DIR}/../convert/convert.py" "${KIT_DIR}/../convert/translate/x86_to_c.py"
        "${KIT_DIR}/../convert/translate/sse_to_c.py" "${KIT_DIR}/../convert/translate/packed_to_c.py" "${KIT_DIR}/../convert/translate/x87_to_c.py" "${KIT_DIR}/../convert/translate/x87_cache.py"
        "${KIT_DIR}/../convert/translate/flags.py" "${KIT_DIR}/../convert/translate/upx.py" "${KIT_DIR}/../convert/translate/registers32.py" "${KIT_DIR}/../convert/translate/left_out.py" "${KIT_DIR}/../convert/translate/packed.py" "${KIT_DIR}/../convert/translate/limits.py" "${KIT_DIR}/../convert/translate/named.py" "${KIT_DIR}/../convert/translate/code_page.py" "${KIT_DIR}/../convert/translate/bridge_lists.py" "${KIT_DIR}/../convert/translate/setjmp.py" "${KIT_DIR}/../convert/translate/movable.py" "${KIT_DIR}/../convert/translate/borland.py" "${KIT_DIR}/../convert/translate/newer_to_c.py")
    kit_is_64_bit(is_64_bit "${exe}")
    if(is_64_bit)
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${KIT_DIR}/../convert/convert64.py" "${KIT_DIR}/../convert/translate/program64.py"
            "${KIT_DIR}/../convert/translate/unwind64.py" "${KIT_DIR}/../convert/translate/x64_to_c.py" "${KIT_DIR}/../convert/translate/avx_to_c.py" "${KIT_DIR}/../convert/translate/vectors_to_c.py")
    endif()
    # The same program through the same converter gives the same code, so what is there is kept.
    set(made_from "${starts} ${extra}")
    file(GLOB converter "${KIT_DIR}/../convert/*.py" "${KIT_DIR}/../convert/translate/*.py")
    if(NOT is_64_bit)
        list(FILTER converter EXCLUDE REGEX "/[^/]*64[^/]*$")
        if(EXISTS "${out}/newer.h") # it has instructions that newer_to_c.py takes from these
            list(APPEND converter "${KIT_DIR}/../convert/translate/x64_to_c.py" "${KIT_DIR}/../convert/runtime64/guest64.h" "${KIT_DIR}/../convert/shared/newer_instructions.inc")
            set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${KIT_DIR}/../convert/translate/x64_to_c.py" "${KIT_DIR}/../convert/runtime64/guest64.h"
                "${KIT_DIR}/../convert/shared/newer_instructions.inc")
        endif()
    endif()
    # Our own libraries that the converter takes along, see convert/own_libraries.py.
    if(is_64_bit)
        file(GLOB own_libraries "${KIT_DIR}/third_party/cpp/out/64/*.dll")
    else()
        file(GLOB own_libraries "${KIT_DIR}/third_party/cpp/out/32/*.dll")
    endif()
    foreach(file "${exe}" ${CONVERT_MODULES} ${converter} ${own_libraries})
        file(SHA256 "${file}" hash)
        string(APPEND made_from " ${hash}")
    endforeach()
    set(before "")
    if(EXISTS "${out}/made_from.txt")
        file(READ "${out}/made_from.txt" before)
    endif()
    kit_converted_modules("${out}" taken hashes) # those too that the program only imports
    if(NOT before STREQUAL "${made_from}${hashes}")
        file(REMOVE "${out}/made_from.txt")
        execute_process(COMMAND "${KIT_CONVERT_PYTHON}" "${KIT_DIR}/../convert/convert.py" "${exe}" "${out}" ${starts} ${extra}
            OUTPUT_VARIABLE report RESULT_VARIABLE result OUTPUT_STRIP_TRAILING_WHITESPACE)
        message(STATUS "${name}: ${report}")
        if(result)
            message(FATAL_ERROR "${name}: conversion failed")
        endif()
        kit_converted_modules("${out}" taken hashes)
        file(WRITE "${out}/made_from.txt" "${made_from}${hashes}")
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${taken})
    if(EXISTS "${out}/unpacked.exe") # UPX was around it
        set(exe "${out}/unpacked.exe")
    endif()
    file(GLOB code "${out}/*.c")
    if(is_64_bit)
        kit_convert_support(support headers 64)
        list(APPEND support "${KIT_DIR}/../convert/mono_icall_stubs.cpp") # weak defaults when no Unity icall table is linked in
    else()
        kit_convert_support(support headers 32)
    endif()
    set(settings "")
    if(CONVERT_HIGHER_LEVEL_DEVICE)
        set(settings HIGHER_LEVEL_DEVICE)
    endif()
    kit_add_game(${name} ${settings} SOURCES ${code} ${support} IMAGE "${exe}"
        INCLUDES ${headers} "${out}" DEFINES NOMINMAX OPTIONS ${KIT_CONVERT_OPTIONS}
        DATA "${CONVERT_DATA}" START_IN "${CONVERT_START_IN}" PROGRAM_FILE "${program_file}")
    target_include_directories(${name}_game SYSTEM PRIVATE ${KIT_SDL_HEADERS}) # with Khronos' own for OpenGL
endfunction()
