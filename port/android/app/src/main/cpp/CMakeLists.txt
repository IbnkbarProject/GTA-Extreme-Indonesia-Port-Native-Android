cmake_minimum_required(VERSION 3.22)

project(gtasa_android C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

get_filename_component(REPO_ROOT ${CMAKE_CURRENT_LIST_DIR}/../../../../../.. ABSOLUTE)
set(SDL2_DIR "${REPO_ROOT}/port/android/third_party/SDL2")
set(OPENAL_DIR "${REPO_ROOT}/port/android/third_party/openal")

if(NOT EXISTS "${SDL2_DIR}/CMakeLists.txt")
    message(FATAL_ERROR
        "SDL2 not found at ${SDL2_DIR}. Run port/android/tools/fetch-sdl2.sh first.")
endif()

# OpenAL Soft per ABI (Phase 7E: arm64-v8a and armeabi-v7a), from tools/fetch-openal.sh; a 7D tree's arm64-only
# lib/ is still taken for arm64
set(OPENAL_LIB "${OPENAL_DIR}/${ANDROID_ABI}/lib/libopenal.a")
if(NOT EXISTS "${OPENAL_LIB}" AND ANDROID_ABI STREQUAL "arm64-v8a" AND EXISTS "${OPENAL_DIR}/lib/libopenal.a")
    set(OPENAL_LIB "${OPENAL_DIR}/lib/libopenal.a")
endif()
if(NOT EXISTS "${OPENAL_LIB}")
    message(FATAL_ERROR
        "OpenAL Soft for ${ANDROID_ABI} not found at ${OPENAL_LIB}. Run port/android/tools/fetch-openal.sh first.")
endif()

# Phase 7E: 32-bit ARM's off_t is 32 bits without this, and gta3.img and the mod archives are read past 1 GB offsets
if(ANDROID_ABI STREQUAL "armeabi-v7a")
    add_compile_definitions(_FILE_OFFSET_BITS=64)
endif()

# OpenAL Soft, built by tools/fetch-openal.sh: the port's audio device
# (the game's DirectSound units on OpenAL, port/linux/audio/dsound_openal.cpp).
add_library(openal STATIC IMPORTED)
set_target_properties(openal PROPERTIES
    IMPORTED_LOCATION "${OPENAL_LIB}"
    INTERFACE_INCLUDE_DIRECTORIES "${OPENAL_DIR}/include")

# Ogg Vorbis, built from the vendored sources: the game's radio and cutscene
# streams (Audio/AEVorbisDecoder.cpp) are Ogg files, and the Android NDK has no
# libvorbisfile. Without a real decoder every stream fails to open, which makes
# the game wait forever for the intro's cutscene track (a freeze at the airport)
# and leaves the radio silent.
set(VORBIS_DIR "${REPO_ROOT}/thirdparty/libvorbis-1.3.7")
set(OGG_DIR "${REPO_ROOT}/thirdparty/libogg-1.3.6")
file(GLOB VORBIS_SOURCES "${VORBIS_DIR}/lib/*.c")
list(FILTER VORBIS_SOURCES EXCLUDE REGEX "/vorbisenc\\.c$")
add_library(gtasa_vorbis STATIC
    ${VORBIS_SOURCES}
    "${OGG_DIR}/src/bitwise.c"
    "${OGG_DIR}/src/framing.c")
target_include_directories(gtasa_vorbis PUBLIC
    "${VORBIS_DIR}/include"
    "${OGG_DIR}/include")
target_include_directories(gtasa_vorbis PRIVATE
    "${VORBIS_DIR}/lib"
    "${OGG_DIR}/src"
    "${REPO_ROOT}/port/android/include")
target_compile_options(gtasa_vorbis PRIVATE -w -O2)

# SDL2 itself, for Android: SDLActivity, JNI, GL ES context, input, audio.
set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory("${SDL2_DIR}" "${CMAKE_BINARY_DIR}/SDL2" EXCLUDE_FROM_ALL)

# The game: src/, the Linux port's platform layer, RWMBR's GL ES 2 renderer.
# It defines GTASA_CORE_OBJECTS (object libraries) in this scope.
add_subdirectory("${REPO_ROOT}/port/android/game" "${CMAKE_BINARY_DIR}/game")

# libmain.so: SDL_main + every game object. android.app.lib_name is "main".
add_library(main SHARED main.c ${GTASA_CORE_OBJECTS})
set_target_properties(main PROPERTIES LINKER_LANGUAGE CXX)

target_compile_options(main PRIVATE -Wall -Wextra -O2)

# c++_static and c++abi first: the NDK's static C++ runtime, linked into libmain.so itself
# so the APK needs no libc++_shared.so, and the game does not borrow the copies SDL2 may
# carry. SDL2::SDL2 after them.
target_link_libraries(main
    c++_static
    c++abi
    SDL2::SDL2
    openal
    gtasa_vorbis
    OpenSLES
    android
    log
    EGL
    GLESv2
    m
    dl)

# libgtaind_vault.so: the launcher's encrypted community link and QRIS image (vault/, tools/gen_vault.py). Loaded
# only by LauncherVault in the launcher's process, never with libmain.so. Hidden symbols but JNI_OnLoad, no RTTI or
# exceptions, unused sections dropped and the symbol table stripped.
add_library(gtaind_vault SHARED vault/vault_jni.cpp vault/vault_core.cpp)
target_compile_options(gtaind_vault PRIVATE -O2 -fvisibility=hidden -fvisibility-inlines-hidden -fno-rtti
    -fno-exceptions -ffunction-sections -fdata-sections -Wall -Wextra)
target_link_options(gtaind_vault PRIVATE -Wl,--gc-sections -Wl,--strip-all -Wl,--exclude-libs,ALL)
target_link_libraries(gtaind_vault PRIVATE c++_static c++abi)
