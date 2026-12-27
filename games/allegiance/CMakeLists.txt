# Allegiance's client. The file lists come from upstream's own Visual Studio projects.
set(src "${CMAKE_CURRENT_SOURCE_DIR}/upstream/src")
set(sources "")
foreach(project ZLibrary Utility Igc ClintLib Engine effect SoundEngine Ui training Allegiance)
    file(STRINGS "upstream/VS2022/${project}.vcxproj" lines ENCODING UTF-8 REGEX "<ClCompile Include=")
    set(${project}_files "")
    foreach(line ${lines})
        string(REGEX REPLACE ".*Include=\"([^\"]*)\".*" "\\1" file "${line}")
        string(REPLACE "\\" "/" file "${file}")
        if(file MATCHES "\\.cpp$")
            get_filename_component(file "upstream/VS2022/${file}" ABSOLUTE)
            list(APPEND ${project}_files "${file}")
        endif()
    endforeach()
    # The game server's SQL Server access (OLE DB). It is in the shared library, but the client never calls it.
    list(FILTER ${project}_files EXCLUDE REGEX "/allegdb\\.cpp$")
    # Not in upstream's build either.
    list(FILTER ${project}_files EXCLUDE REGEX "/effect/(efsound|panes)\\.cpp$")
    # Upstream's own project settings name each module for its debug log; the others do it in pch.h.
    if(project MATCHES "ZLibrary|Igc|Engine|effect|SoundEngine")
        set_source_files_properties(${${project}_files} PROPERTIES COMPILE_DEFINITIONS "__MODULE__=\"${project}\"")
    endif()
    list(APPEND sources ${${project}_files})
endforeach()

# Lua 5.3.4 from source, in place of upstream's lua53.lib.
file(GLOB lua "${CMAKE_CURRENT_SOURCE_DIR}/lua/src/*.c")
list(FILTER lua EXCLUDE REGEX "/luac?\\.c$")
add_library(allegiance_lua STATIC ${lua})
target_compile_options(allegiance_lua PRIVATE -w)

find_package(PkgConfig REQUIRED)
pkg_check_modules(VORBISFILE REQUIRED IMPORTED_TARGET vorbisfile)

# A template in imagetransform.h inherits from a class only defined by a later include; Microsoft's compiler does
# not look until the template is used.
set_source_files_properties("${src}/engine/imagetransform.cpp" PROPERTIES COMPILE_OPTIONS "-include;image.h")
# The one file that says "for each (a in b)". The two words become macros after the last system header.
set_source_files_properties("${src}/training/trainingmission.cpp" PROPERTIES COMPILE_OPTIONS
    "-include;${src}/training/pch.h;-include;rr95_win32/for_each.h")

set(includes compat upstream/src)
foreach(folder Lib/AllegianceSecurity Lib/steam Lib/sol/include Lib/lua/include Lib/nlohmann/json/include effect engine
        ui zlib _Utility Igc clintlib soundengine AGC FedSrv training lobby Inc guids Zone
        Lang/NonIntl/allegiance Lang/Usa/allegiance)
    list(APPEND includes "upstream/src/${folder}")
endforeach()

kit_add_game(allegiance
    SOURCES ${sources} compat/allegiance_security.cpp compat/steam_api.cpp compat/guids.cpp
    RC upstream/src/Lang/Usa/allegiance/allegiance.rc
    INCLUDES ${includes}
    # As in upstream's release projects.
    DEFINES NOMINMAX STRICT _WINDOWS DEBUG SRVLOG WINTREK igc_static IGC_SHIP DIRECTINPUT_VERSION=0x0800
        STEAM_APP_ID=700480 EnablePerformanceCounters FLAVOR=\"Release\"
        # On a Mac the Lua binding leaves out sol::nil, in case the program is Objective-C. sol::lua_nil is the same.
        nil=lua_nil
    OPTIONS "$<$<COMPILE_LANGUAGE:CXX>:SHELL:-include ${CMAKE_CURRENT_SOURCE_DIR}/compat/zstring_first.h>"
        # The screens call this folder's headers "ddstream.h" as well as the DirectX one: search it last.
        "SHELL:-idirafter ${src}/WinTrek")
target_link_libraries(allegiance_game PRIVATE PkgConfig::VORBISFILE)
target_link_libraries(allegiance PRIVATE PkgConfig::VORBISFILE allegiance_lua)
kit_use_d3d9(allegiance)
# The artwork is 2 GB, so the program gets a link to it, not a copy.
add_custom_command(TARGET allegiance POST_BUILD COMMAND "${CMAKE_COMMAND}" -E create_symlink "${CMAKE_CURRENT_SOURCE_DIR}/artwork"
    "$<TARGET_FILE_DIR:allegiance>/Artwork" VERBATIM)
