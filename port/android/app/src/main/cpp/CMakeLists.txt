cmake_minimum_required(VERSION 3.22)

project(gtasa_android C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# EOL 73 P02: Android 16 KB memory page compatibility for all ARM64 shared libraries (libSDL2, libmain,
# libgtaind_vault, libgtaind_archive, libgtaind_asi_ai, libgtaind_poc, libgtaind_bullet_time).
# Keeps NDK r26 (26.1.10909125) to avoid toolchain regressions while producing PT_LOAD p_align >= 16384
# compatible with both 4 KB and 16 KB Android devices.
if(ANDROID_ABI STREQUAL "arm64-v8a")
    add_link_options(-Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=16384)
    string(APPEND CMAKE_SHARED_LINKER_FLAGS " -Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=16384")
    string(APPEND CMAKE_MODULE_LINKER_FLAGS " -Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=16384")
endif()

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
# v1.1.0 (55) P01: build.gradle's versionName / versionCode for port.log's [session] line (session_fingerprint.h)
if(DEFINED GTAIND_VERSION_CODE)
    target_compile_definitions(main PRIVATE GTAIND_VERSION_NAME="${GTAIND_VERSION_NAME}"
                               GTAIND_VERSION_CODE=${GTAIND_VERSION_CODE})
endif()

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
# v1.1.0 (55) P11: the proof-of-concept native plugin (pc_plugin_api.h only). EXPERIMENTAL: asi_loader.cpp dlopens it
# only when the launcher's ASI PoC switch is on, never in Safe Mode. Two exports, nothing linked in.
add_library(gtaind_poc SHARED poc/gtaind_poc.c)
add_library(gtaind_bullet_time SHARED poc/bullet_time.c)
target_compile_options(gtaind_bullet_time PRIVATE -fvisibility=hidden -Wall -Wextra)
target_link_options(gtaind_bullet_time PRIVATE -Wl,--gc-sections -Wl,--strip-all)
target_compile_options(gtaind_poc PRIVATE -fvisibility=hidden -Wall -Wextra)
target_link_options(gtaind_poc PRIVATE -Wl,--gc-sections -Wl,--strip-all)

add_library(gtaind_vault SHARED vault/vault_jni.cpp vault/vault_core.cpp)
target_compile_options(gtaind_vault PRIVATE -O2 -fvisibility=hidden -fvisibility-inlines-hidden -fno-rtti
    -fno-exceptions -ffunction-sections -fdata-sections -Wall -Wextra)
target_link_options(gtaind_vault PRIVATE -Wl,--gc-sections -Wl,--strip-all -Wl,--exclude-libs,ALL)
target_link_libraries(gtaind_vault PRIVATE c++_static c++abi)

# v1.1.0 (55) P06: libgtaind_archive.so, the mod installer's archive reader (ZIP, RAR, RAR5, 7z). Loaded only by the
# launcher (ModArchiveNative). libarchive 3.8.11 (BSD-2-Clause) read side + liblzma 5.8.5 (0BSD) decoders from
# tools/fetch_libarchive.py, the source list shared with the host suites (tools/libarchive_sources.txt), and the
# NDK's system libz. Only JNI_OnLoad is exported.
set(GTAIND_THIRD_PARTY "${REPO_ROOT}/port/android/third_party")
set(GTAIND_ARCHIVE_CONFIG "${REPO_ROOT}/port/linux/platform/archive_config")
if(NOT EXISTS "${GTAIND_THIRD_PARTY}/libarchive/libarchive/archive.h" OR
   NOT EXISTS "${GTAIND_THIRD_PARTY}/xz/src/liblzma/api/lzma.h")
    message(FATAL_ERROR "libarchive / xz not found. Run python -I port/android/tools/fetch_libarchive.py first.")
endif()
file(STRINGS "${REPO_ROOT}/port/android/tools/libarchive_sources.txt" GTAIND_ARCHIVE_LIST)
set(GTAIND_LIBARCHIVE_SOURCES)
set(GTAIND_LZMA_SOURCES)
foreach(line IN LISTS GTAIND_ARCHIVE_LIST)
    if(line MATCHES "^libarchive/")
        list(APPEND GTAIND_LIBARCHIVE_SOURCES "${GTAIND_THIRD_PARTY}/${line}")
    elseif(line MATCHES "^xz/")
        list(APPEND GTAIND_LZMA_SOURCES "${GTAIND_THIRD_PARTY}/${line}")
    endif()
endforeach()
set(GTAIND_LZMA_INCLUDES)
foreach(dir api common check lz rangecoder lzma delta simple)
    list(APPEND GTAIND_LZMA_INCLUDES "${GTAIND_THIRD_PARTY}/xz/src/liblzma/${dir}")
endforeach()
list(APPEND GTAIND_LZMA_INCLUDES "${GTAIND_THIRD_PARTY}/xz/src/common")

add_library(gtaind_lzma STATIC ${GTAIND_LZMA_SOURCES})
target_compile_definitions(gtaind_lzma PRIVATE HAVE_CONFIG_H)
target_include_directories(gtaind_lzma PRIVATE "${GTAIND_ARCHIVE_CONFIG}" ${GTAIND_LZMA_INCLUDES})
target_compile_options(gtaind_lzma PRIVATE -O2 -fvisibility=hidden -ffunction-sections -fdata-sections -w)

add_library(gtaind_libarchive STATIC ${GTAIND_LIBARCHIVE_SOURCES})
target_compile_definitions(gtaind_libarchive PRIVATE "PLATFORM_CONFIG_H=\"gtaind_archive_config.h\"" LIBARCHIVE_STATIC)
# contrib/android/include: android_lf.h, which archive.h takes on Android (64-bit file offsets on armeabi-v7a)
target_include_directories(gtaind_libarchive PRIVATE "${GTAIND_ARCHIVE_CONFIG}" ${GTAIND_LZMA_INCLUDES}
    "${GTAIND_THIRD_PARTY}/libarchive/contrib/android/include")
target_compile_options(gtaind_libarchive PRIVATE -O2 -fvisibility=hidden -ffunction-sections -fdata-sections -w)

add_library(gtaind_archive SHARED archive/archive_jni.cpp "${REPO_ROOT}/port/linux/platform/mod_archive.cpp")
target_compile_definitions(gtaind_archive PRIVATE LIBARCHIVE_STATIC)
# -iquote, not -I: port/linux/platform has a limits.h of its own that must not stand in for <limits.h>
target_compile_options(gtaind_archive PRIVATE "-iquote${REPO_ROOT}/port/linux/platform")
target_include_directories(gtaind_archive SYSTEM PRIVATE "${GTAIND_THIRD_PARTY}/libarchive/libarchive"
    "${GTAIND_THIRD_PARTY}/libarchive/contrib/android/include")
target_compile_options(gtaind_archive PRIVATE -O2 -fvisibility=hidden -fvisibility-inlines-hidden -fno-rtti
    -fno-exceptions -ffunction-sections -fdata-sections -Wall -Wextra)
target_link_options(gtaind_archive PRIVATE -Wl,--gc-sections -Wl,--strip-all -Wl,--exclude-libs,ALL)
target_link_libraries(gtaind_archive PRIVATE gtaind_libarchive gtaind_lzma z c++_static c++abi)

# EOL (65) P04: optional offline AI inference runtime (libgtaind_asi_ai.so), ARM64-only CPU NEON build.
# Isolated from libmain.so, libgtaind_vault.so, libgtaind_archive.so, and armeabi-v7a so ARMv7 builds and
# runs the full launcher and deterministic compatibility engine without any AI dependency.
if(ANDROID_ABI STREQUAL "arm64-v8a")
    set(LLAMA_DIR "${GTAIND_THIRD_PARTY}/llama.cpp")
    if(NOT EXISTS "${LLAMA_DIR}/CMakeLists.txt")
        message(FATAL_ERROR "llama.cpp not found at ${LLAMA_DIR}. Run python -I port/android/tools/fetch_llama.py first.")
    endif()
    set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
    set(GGML_CPU ON CACHE BOOL "" FORCE)
    set(GGML_NATIVE OFF CACHE BOOL "" FORCE)
    set(GGML_CPU_ARM_ARCH "armv8-a" CACHE STRING "" FORCE)
    set(GGML_CPU_KLEIDIAI OFF CACHE BOOL "" FORCE)
    set(GGML_OPENMP OFF CACHE BOOL "" FORCE)
    set(GGML_VULKAN OFF CACHE BOOL "" FORCE)
    set(GGML_BACKEND_DL OFF CACHE BOOL "" FORCE)
    set(GGML_LLAMAFILE OFF CACHE BOOL "" FORCE)
    set(LLAMA_CURL OFF CACHE BOOL "" FORCE)
    set(LLAMA_OPENSSL OFF CACHE BOOL "" FORCE)
    set(LLAMA_BUILD_COMMON OFF CACHE BOOL "" FORCE)
    set(LLAMA_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(LLAMA_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
    set(LLAMA_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(LLAMA_BUILD_SERVER OFF CACHE BOOL "" FORCE)
    set(LLAMA_BUILD_APP OFF CACHE BOOL "" FORCE)
    set(LLAMA_BUILD_UI OFF CACHE BOOL "" FORCE)
    set(LLAMA_BUILD_HTML OFF CACHE BOOL "" FORCE)
    add_subdirectory("${LLAMA_DIR}" "${CMAKE_BINARY_DIR}/llama" EXCLUDE_FROM_ALL)

    add_library(gtaind_asi_ai SHARED
        asi_ai/asi_ai_engine.cpp
        asi_ai/asi_ai_jni.cpp)
    target_include_directories(gtaind_asi_ai PRIVATE
        "${LLAMA_DIR}/include"
        "${LLAMA_DIR}/ggml/include"
        "${CMAKE_CURRENT_LIST_DIR}/asi_ai")
    target_compile_options(gtaind_asi_ai PRIVATE
        -O2 -fvisibility=hidden -fvisibility-inlines-hidden -ffunction-sections -fdata-sections -Wall -Wextra)
    target_link_options(gtaind_asi_ai PRIVATE -Wl,--gc-sections -Wl,--exclude-libs,ALL)
    target_link_libraries(gtaind_asi_ai PRIVATE llama ggml log c++_static c++abi)
endif()
