# The game itself, for Android: the Linux port's sources (src/, port/linux/platform,
# port/linux/renderer) compiled for arm64 against the NDK's GL ES 2 and SDL2.
#
# It is the same code the Linux port builds, with the same switches (PLATFORM_LINUX,
# GTA_PORT) and the same platform units replaced. What differs is the backend choice:
# OpenAL Soft's OpenSL ES output (port/linux/audio/dsound_openal.cpp), no user-track
# decoders, no movies, and the render queue's GL ES 2 backend linked as the only one
# (RQ_SINGLE_BACKEND), so no symbol prefixing step is needed. The launcher
# (app/src/main/cpp/main.c) calls gtasa_main().
#
# Expected to be added by the app's CMakeLists after SDL2::SDL2 exists.

get_filename_component(REPO_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../../.. ABSOLUTE)
set(PORT_LINUX ${REPO_ROOT}/port/linux)

if(NOT DEFINED GTASA_RW_INCLUDE)
    set(GTASA_RW_INCLUDE
        ${REPO_ROOT}/port/android/third_party/rw36/Graphics/rwsdk/include/d3d9)
endif()
if(NOT EXISTS ${GTASA_RW_INCLUDE}/rwcore.h)
    message(FATAL_ERROR
        "RenderWare 3.6 headers not found at ${GTASA_RW_INCLUDE}. "
        "Run port/android/tools/fetch-rw36.sh first.")
endif()

include(${PORT_LINUX}/platform-units.cmake)

# PC's audio device units are compiled as they are on OpenAL (audio/dsound_openal.cpp),
# so they stay out of the replaced-units list.
list(REMOVE_ITEM GTASA_PLATFORM_UNITS ${GTASA_AUDIO_DEVICE_UNITS})
# The user track player is PC's own code here too, with audio/usertracks_minimp3.cpp's MP3
# decoder for its QuickTime half (.ogg and .wav are the game's own decoders).
list(REMOVE_ITEM GTASA_PLATFORM_UNITS src/Game/Audio/AEUserRadioTrackManager.cpp)

# ---- sources -------------------------------------------------------------

file(GLOB_RECURSE GAME_SOURCES CONFIGURE_DEPENDS
     ${REPO_ROOT}/src/Game/*.cpp ${REPO_ROOT}/src/Game/*.c)
file(GLOB_RECURSE RW_SOURCES CONFIGURE_DEPENDS
     ${REPO_ROOT}/src/RenderWare/*.c)

set(PLATFORM_UNITS_ABS)
foreach(unit ${GTASA_PLATFORM_UNITS})
    list(APPEND PLATFORM_UNITS_ABS ${REPO_ROOT}/${unit})
endforeach()
list(REMOVE_ITEM GAME_SOURCES ${PLATFORM_UNITS_ABS})
list(REMOVE_ITEM RW_SOURCES ${PLATFORM_UNITS_ABS})

# the game's third-party libraries, prepared by the Linux port's script
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(THIRDPARTY_OUT ${CMAKE_CURRENT_BINARY_DIR}/thirdparty)
execute_process(COMMAND ${Python3_EXECUTABLE} ${PORT_LINUX}/tools/thirdparty.py ${THIRDPARTY_OUT}
                RESULT_VARIABLE thirdparty_result)
if(NOT thirdparty_result EQUAL 0)
    message(FATAL_ERROR "tools/thirdparty.py failed (${thirdparty_result})")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
             ${PORT_LINUX}/tools/thirdparty.py ${PORT_LINUX}/thirdparty/pngrwreal.h)

file(GLOB JPEG_SOURCES ${THIRDPARTY_OUT}/jpeg-6b/j*.c)
list(FILTER JPEG_SOURCES EXCLUDE REGEX "/(jmemansi|jmemdos|jmemmac|jmemname)\\.c$")
file(GLOB ZLIB_SOURCES ${THIRDPARTY_OUT}/zlib-1.1.3/*.c)
file(GLOB PNG_SOURCES ${THIRDPARTY_OUT}/libpng-1.0.12/png*.c)

# ---- the port's compiler dialect -----------------------------------------

add_library(gtasa_port_flags INTERFACE)
target_compile_definitions(gtasa_port_flags INTERFACE
    PLATFORM_LINUX GTA_PORT NONMATCHING NOASM GTA_FIXES)
# -O2 for every unit of the game, the renderer and the platform layer, debug or not: the NDK's Debug
# configuration gives C++ no -O at all (only cFlags had -O2), so the whole engine ran at -O0 on the phone.
# -g stays (the toolchain's), so the unstripped libmain.so keeps its symbols for the crash reports.
# The three guards keep -O2 from changing what the decompiled code does: signed overflow wraps as on
# x86 (-fwrapv), a test for NULL after a dereference stays (-fno-delete-null-pointer-checks), and a
# local read before it is written is 0, not whatever -O2's register allocation left there.
target_compile_options(gtasa_port_flags INTERFACE
    -O2
    -fwrapv
    -fno-delete-null-pointer-checks
    -ftrivial-auto-var-init=zero
    -fno-strict-aliasing
    -fsigned-char
    -ffp-contract=off
    "SHELL:-isystem ${PORT_LINUX}/include"
    "SHELL:-include ${PORT_LINUX}/include/gtasa_linux_compat.h"
    $<$<COMPILE_LANGUAGE:CXX>:-std=gnu++98 -fno-exceptions -fno-rtti>
    $<$<COMPILE_LANGUAGE:C>:-std=gnu99>
    $<$<COMPILE_LANGUAGE:CXX>:-Wno-narrowing>
    $<$<COMPILE_LANGUAGE:CXX>:-fdelayed-template-parsing -fno-strict-return>
    -Wno-format-security)
target_include_directories(gtasa_port_flags INTERFACE ${REPO_ROOT}/src)
target_include_directories(gtasa_port_flags SYSTEM INTERFACE ${GTASA_RW_INCLUDE})
# Vorbis's headers (the game's AEVorbisDecoder.cpp). The decoder itself is the
# vendored libogg/libvorbis, built by app/src/main/cpp/CMakeLists.txt: with the
# real library the radio and the cutscene streams open, so the game does not
# wait forever for the intro's cutscene track.
target_include_directories(gtasa_port_flags INTERFACE
    ${REPO_ROOT}/thirdparty/libvorbis-1.3.7/include
    ${REPO_ROOT}/thirdparty/libogg-1.3.6/include
    ${REPO_ROOT}/port/android/include)

function(gtasa_quote_folders)
    foreach(source ${ARGN})
        get_filename_component(folder ${source} DIRECTORY)
        set_property(SOURCE ${source} APPEND PROPERTY COMPILE_OPTIONS "-iquote${folder}")
    endforeach()
endfunction()
gtasa_quote_folders(${GAME_SOURCES} ${RW_SOURCES})

# the game's C++ is char-unsigned (build.py's /J) and gets the precompiled header
set(GAME_CXX_OPTIONS -funsigned-char -include ${REPO_ROOT}/src/Game/precompiled.h)
foreach(source ${GAME_SOURCES})
    if(source MATCHES "/src/Game/")
        if(source MATCHES "\\.cpp$")
            set_property(SOURCE ${source} APPEND PROPERTY COMPILE_OPTIONS ${GAME_CXX_OPTIONS})
        else()
            set_property(SOURCE ${source} APPEND PROPERTY COMPILE_OPTIONS -funsigned-char)
        endif()
    endif()
endforeach()

add_library(gtasa_game OBJECT ${GAME_SOURCES})
target_link_libraries(gtasa_game PRIVATE gtasa_port_flags)

add_library(gtasa_renderware OBJECT ${RW_SOURCES})
target_link_libraries(gtasa_renderware PRIVATE gtasa_port_flags)

# ---- third-party ---------------------------------------------------------

set_source_files_properties(${JPEG_SOURCES} PROPERTIES LANGUAGE CXX COMPILE_OPTIONS "-funsigned-char")
add_library(gtasa_thirdparty OBJECT ${JPEG_SOURCES} ${ZLIB_SOURCES} ${PNG_SOURCES})
target_link_libraries(gtasa_thirdparty PRIVATE gtasa_port_flags)
target_include_directories(gtasa_thirdparty PRIVATE ${THIRDPARTY_OUT}/zlib-1.1.3)
target_compile_definitions(gtasa_thirdparty PRIVATE
    PNG_USER_MEM_SUPPORTED PNG_NO_STDIO PNG_NO_PROGRESSIVE_READ PNG_NO_WRITE_tIME)
target_compile_options(gtasa_thirdparty PRIVATE -w)
target_compile_definitions(gtasa_game PRIVATE GTASA_PORT_IJG_JPEGLIB)
target_include_directories(gtasa_game BEFORE PRIVATE ${THIRDPARTY_OUT}/jpeg-6b)

# ---- the renderer: RWMBR's GL ES 2 backend, linked as the only one -------

set(RENDERER_DIR ${PORT_LINUX}/renderer)
set(RQ_DIR ${RENDERER_DIR}/RWMBR/SDK/rq)

file(GLOB RENDERER_SOURCES
     ${RENDERER_DIR}/RWMBR/SDK/driver/mbr/*.cpp
     ${RQ_DIR}/*.cpp
     ${RQ_DIR}/es2/*.cpp
     ${RENDERER_DIR}/RWMBR/SDK/gl2toes2/*.cpp
     ${RENDERER_DIR}/RWMBR/SDK/world/pipe/p2/mbr/*.cpp
     ${RENDERER_DIR}/RWMBR/SDK/src/pipe/p2/mbr/*.cpp
     ${RENDERER_DIR}/RWMBR/SDK/plugin/skin2/mbr/*.cpp
     ${RENDERER_DIR}/RWMBR/SDK/plugin/matfx/mbr/*.cpp
     ${RENDERER_DIR}/glue/*.cpp)

file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/rq)
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/rq/rq_backends.h
     "// written by port/android/game/CMakeLists.txt\n#define GTASA_RQ_BACKENDS RQ_BACKEND(\"gles2\", )\n")

add_library(gtasa_renderer OBJECT ${RENDERER_SOURCES})
target_link_libraries(gtasa_renderer PRIVATE gtasa_port_flags SDL2::SDL2)
target_include_directories(gtasa_renderer PRIVATE
    ${RENDERER_DIR} ${CMAKE_CURRENT_BINARY_DIR}/rq ${REPO_ROOT}/src/Game ${REPO_ROOT}/src/RenderWare)
target_compile_definitions(gtasa_renderer PRIVATE
    RQ_SINGLE_BACKEND "RQ_BACKEND_DESCRIPTION=\"GL ES 2 (rq/es2)\"" RQ_BACKEND_VULKAN_WINDOW=0)
set_source_files_properties(${RENDERER_SOURCES} PROPERTIES COMPILE_OPTIONS "-std=gnu++11;-w")
set_property(SOURCE ${RENDERER_DIR}/RWMBR/SDK/gl2toes2/ImplShaderCache.cpp
             APPEND PROPERTY COMPILE_OPTIONS ${GAME_CXX_OPTIONS})

# ---- the platform layer --------------------------------------------------

set(WINDOW_SOURCE ${PORT_LINUX}/platform/window_sdl2.cpp
                  ${PORT_LINUX}/platform/select_dialog_sdl2.cpp)
set(RENDER_SOURCE ${PORT_LINUX}/stubs/render_null.cpp
                  ${PORT_LINUX}/renderer/pipes/CustomBuildingDNPipeline.cpp
                  ${PORT_LINUX}/renderer/pipes/CustomBuildingPipeline.cpp
                  ${PORT_LINUX}/renderer/pipes/CustomCarEnvMapPipeline.cpp)
set(PLATFORM_GAME_SOURCES
    ${PORT_LINUX}/platform/osw_linux.cpp
    ${PORT_LINUX}/platform/imfx_port.cpp
    ${PORT_LINUX}/platform/effect_loader.cpp
    ${PORT_LINUX}/platform/cdstream_linux.cpp
    ${PORT_LINUX}/platform/aliases.cpp
    ${WINDOW_SOURCE}
    ${RENDER_SOURCE}
    ${REPO_ROOT}/port/android/audio/usertracks_minimp3.cpp)
set(PLATFORM_SOURCES
    ${PORT_LINUX}/platform/win32.cpp
    ${PORT_LINUX}/platform/crt.c
    ${PORT_LINUX}/platform/paths.cpp
    ${PORT_LINUX}/platform/settings.cpp
    ${PORT_LINUX}/platform/dinput_port.cpp
    ${PORT_LINUX}/platform/diagnostics.cpp
    ${PORT_LINUX}/platform/hang_watchdog.cpp
    ${PORT_LINUX}/platform/modloader.cpp
    ${PORT_LINUX}/platform/material_tex_recovery.cpp
    ${PORT_LINUX}/platform/save_transaction.cpp
    ${PORT_LINUX}/platform/asi_loader.cpp
    ${PORT_LINUX}/platform/asi_compat_engine.cpp
    ${PORT_LINUX}/platform/plugin_runtime.cpp
    ${PORT_LINUX}/platform/plugin_api.cpp
    ${PORT_LINUX}/platform/adapter_services.cpp
    ${PORT_LINUX}/platform/cacmods_native.cpp
    ${PORT_LINUX}/platform/cleo.cpp
    ${PORT_LINUX}/platform/cleo_ext_handlers.cpp
    ${PORT_LINUX}/platform/cleo_plus.cpp
    ${PORT_LINUX}/platform/dyom_recovery.cpp
    ${PORT_LINUX}/platform/cleo_audio.cpp
    ${PORT_LINUX}/platform/cleo_fs.cpp
    ${PORT_LINUX}/platform/cleo_input.cpp
    ${PORT_LINUX}/platform/native_input.cpp
    ${PORT_LINUX}/platform/cleo_path.cpp
    ${PORT_LINUX}/platform/pc_compat_bridge.cpp
    ${PORT_LINUX}/platform/pc_compat_game.cpp
    ${PORT_LINUX}/platform/limits.cpp
    ${PORT_LINUX}/platform/gtaind_mods.cpp
    ${PORT_LINUX}/platform/effect_loader_check.cpp
    ${PORT_LINUX}/platform/mission_tools.cpp
    ${PORT_LINUX}/platform/port_mods_menu.cpp
    ${PORT_LINUX}/platform/coop.cpp
    ${PORT_LINUX}/platform/shadow_quality.cpp
    ${PORT_LINUX}/platform/perf_tuning.cpp
    ${PORT_LINUX}/audio/dsound_openal.cpp
    ${REPO_ROOT}/port/android/platform/android_compat.c
    ${REPO_ROOT}/port/android/audio/movie_mpeg.cpp
    ${PLATFORM_GAME_SOURCES})

set(LUA_DIR "${REPO_ROOT}/port/android/third_party/lua")
if(NOT EXISTS "${LUA_DIR}/lua.h")
    message(FATAL_ERROR "Run python port/android/tools/fetch_lua.py before configuring Android")
endif()
file(GLOB LUA_CORE "${LUA_DIR}/l*.c")
list(REMOVE_ITEM LUA_CORE "${LUA_DIR}/lua.c" "${LUA_DIR}/luac.c" "${LUA_DIR}/lgc.c")
set(LUA_GC_TOOL "${REPO_ROOT}/port/android/tools/lua_gc_source.py")
set(LUA_GC "${CMAKE_CURRENT_BINARY_DIR}/lgc_port.c")
add_custom_command(OUTPUT "${LUA_GC}"
    COMMAND "${Python3_EXECUTABLE}" -I "${LUA_GC_TOOL}" "${LUA_DIR}/lgc.c" "${LUA_GC}"
    DEPENDS "${LUA_DIR}/lgc.c" "${LUA_GC_TOOL}" VERBATIM)
add_library(lua51 OBJECT ${LUA_CORE} "${LUA_GC}")
target_include_directories(lua51 PRIVATE "${LUA_DIR}")
set_target_properties(lua51 PROPERTIES POSITION_INDEPENDENT_CODE ON)
add_library(gtasa_platform OBJECT ${PLATFORM_SOURCES} ${PORT_LINUX}/platform/moonloader.cpp)
target_include_directories(gtasa_platform PRIVATE ${LUA_DIR})
target_link_libraries(gtasa_platform PRIVATE gtasa_port_flags SDL2::SDL2 openal)
target_include_directories(gtasa_platform PRIVATE ${REPO_ROOT}/src/Game ${REPO_ROOT}/src/RenderWare)
foreach(source ${PLATFORM_GAME_SOURCES})
    set_property(SOURCE ${source} APPEND PROPERTY COMPILE_OPTIONS ${GAME_CXX_OPTIONS})
endforeach()
# minimp3's headers are C99 and use newer C++'s std::vector
set_property(SOURCE ${REPO_ROOT}/port/android/audio/movie_mpeg.cpp ${REPO_ROOT}/port/android/audio/usertracks_minimp3.cpp
             APPEND PROPERTY COMPILE_OPTIONS -std=gnu++11)
set_property(SOURCE ${PORT_LINUX}/platform/cleo_audio.cpp APPEND PROPERTY COMPILE_OPTIONS -std=gnu++11)
target_include_directories(gtasa_platform PRIVATE ${REPO_ROOT}/port/android/third_party/minimp3)
set_property(SOURCE ${PORT_LINUX}/platform/diagnostics.cpp APPEND PROPERTY COMPILE_DEFINITIONS GTASA_PORT_SDL2)
set_property(SOURCE ${PORT_LINUX}/stubs/render_null.cpp APPEND PROPERTY COMPILE_DEFINITIONS GTASA_PORT_GLES2)

set(GTASA_CORE_OBJECTS
    $<TARGET_OBJECTS:gtasa_game>
    $<TARGET_OBJECTS:gtasa_renderware>
    $<TARGET_OBJECTS:gtasa_thirdparty>
    $<TARGET_OBJECTS:gtasa_renderer>
    $<TARGET_OBJECTS:lua51>
    $<TARGET_OBJECTS:gtasa_platform>
    PARENT_SCOPE)
