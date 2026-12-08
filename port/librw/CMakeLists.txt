cmake_minimum_required(VERSION 3.16)
project(gtasa-librw C CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(RESLOPSA_GAME_DIR "${CMAKE_SOURCE_DIR}/vendor/gtasa-pc-matching" CACHE PATH "The pinned gtasa-pc-matching tree")
set(RESLOPSA_LIBRW_DIR "${CMAKE_SOURCE_DIR}/vendor/librw" CACHE PATH "A patched librw checkout")
option(RESLOPSA_SYSTEM_LIBRW "Use find_package(librw)" OFF)
option(LIBRW_FORCE_GLES "Force librw's GLES context" OFF)
if(NOT EXISTS "${RESLOPSA_GAME_DIR}/src/Game")
  message(FATAL_ERROR "No gtasa-pc-matching tree at ${RESLOPSA_GAME_DIR}")
endif()
set(GAME_DIR "${RESLOPSA_GAME_DIR}")
set(GTASA_LIBRW_DIR "${RESLOPSA_LIBRW_DIR}")

find_package(Python3 REQUIRED COMPONENTS Interpreter)

if(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64")
  set(GTASA_PORT_ARCH_DEFAULT aarch64)
else()
  set(GTASA_PORT_ARCH_DEFAULT x86_64)
endif()
set(GTASA_PORT_ARCH "${GTASA_PORT_ARCH_DEFAULT}" CACHE STRING "The target: i386, x86_64 or aarch64")
set_property(CACHE GTASA_PORT_ARCH PROPERTY STRINGS i386 x86_64 aarch64)
if(GTASA_PORT_ARCH STREQUAL "aarch64")
  set(GTASA_ARCH_OPTIONS)
  set(GTASA_ARCH_COMPILE_OPTIONS)
elseif(GTASA_PORT_ARCH STREQUAL "i386")
  set(GTASA_ARCH_OPTIONS -m32)
  set(GTASA_ARCH_COMPILE_OPTIONS -msse2 -mfpmath=sse)
elseif(GTASA_PORT_ARCH STREQUAL "x86_64")
  set(GTASA_ARCH_OPTIONS -m64)
  set(GTASA_ARCH_COMPILE_OPTIONS)
else()
  message(FATAL_ERROR "GTASA_PORT_ARCH is ${GTASA_PORT_ARCH}: i386, x86_64 or aarch64")
endif()
add_compile_options(${GTASA_ARCH_OPTIONS} ${GTASA_ARCH_COMPILE_OPTIONS})
add_link_options(${GTASA_ARCH_OPTIONS})
message(STATUS "librw port: ${GTASA_PORT_ARCH}")

if(NOT RESLOPSA_SYSTEM_LIBRW AND NOT EXISTS "${GTASA_LIBRW_DIR}/CMakeLists.txt")
  message(FATAL_ERROR "No vendored librw at ${GTASA_LIBRW_DIR}: run tools/bootstrap.py")
endif()

set(GTASA_LIBRW_PLATFORM "GL3" CACHE STRING "librw's platform: GL3 or NULL")
set_property(CACHE GTASA_LIBRW_PLATFORM PROPERTY STRINGS GL3 NULL)
set(GTASA_LIBRW_GFXLIB "SDL2" CACHE STRING "GL3's window library")
set(LIBRW_PLATFORM "${GTASA_LIBRW_PLATFORM}" CACHE STRING "librw's platform" FORCE)
set(LIBRW_GL3_GFXLIB "${GTASA_LIBRW_GFXLIB}" CACHE STRING "librw's GL3 window library" FORCE)
set(LIBRW_TOOLS OFF CACHE BOOL "librw's tools" FORCE)
set(LIBRW_INSTALL OFF CACHE BOOL "librw's install rules" FORCE)
set(LIBRW_EXAMPLES OFF CACHE BOOL "librw's examples" FORCE)
if(RESLOPSA_SYSTEM_LIBRW)
  find_package(librw REQUIRED)
else()
  add_subdirectory(${GTASA_LIBRW_DIR} ${CMAKE_CURRENT_BINARY_DIR}/librw)
endif()

find_package(PkgConfig)
if(PKG_CONFIG_FOUND)
  pkg_check_modules(VORBISFILE IMPORTED_TARGET vorbisfile ogg)
endif()

add_library(gtasa_librw_flags INTERFACE)
target_compile_definitions(gtasa_librw_flags INTERFACE PLATFORM_LINUX GTA_PORT GTA_LIBRW NONMATCHING NOASM DEBUGMENU)
option(GTASA_FIXES "Define GTA_FIXES: the fixes of PC's own bugs" ON)
if(GTASA_FIXES)
  target_compile_definitions(gtasa_librw_flags INTERFACE GTA_FIXES)
endif()
if(GTASA_PORT_ARCH STREQUAL "aarch64")
  set(GTASA_CXX_STANDARD gnu++11)
else()
  set(GTASA_CXX_STANDARD gnu++98)
endif()
target_compile_options(gtasa_librw_flags INTERFACE
  -fno-strict-aliasing
  -fsigned-char
  "SHELL:-isystem ${GAME_DIR}/port/linux/include"
  "SHELL:-include ${GAME_DIR}/port/linux/include/gtasa_linux_compat.h"
  $<$<COMPILE_LANGUAGE:CXX>:-std=${GTASA_CXX_STANDARD} -fno-exceptions -fno-rtti>
  $<$<COMPILE_LANGUAGE:C>:-std=gnu99>
  $<$<COMPILE_LANGUAGE:CXX>:-Wno-narrowing>
  -Wno-format-security)
target_include_directories(gtasa_librw_flags INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/fakerw ${CMAKE_CURRENT_SOURCE_DIR}/debugmenu ${GAME_DIR}/src)
target_include_directories(gtasa_librw_flags SYSTEM INTERFACE ${GTASA_LIBRW_DIR})
target_link_libraries(gtasa_librw_flags INTERFACE librw)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  target_compile_options(gtasa_librw_flags INTERFACE $<$<COMPILE_LANGUAGE:CXX>:-fdelayed-template-parsing -fno-strict-return>)
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 14)
  target_compile_options(gtasa_librw_flags INTERFACE $<$<COMPILE_LANGUAGE:CXX>:-Wno-template-body>)
endif()
if(VORBISFILE_FOUND)
  target_link_libraries(gtasa_librw_flags INTERFACE PkgConfig::VORBISFILE)
endif()

include(${GAME_DIR}/port/linux/platform-units.cmake)

if(GTASA_PORT_ARCH STREQUAL "aarch64")
  set(GTASA_OPENAL_MIN 1.19)
else()
  set(GTASA_OPENAL_MIN 1.21)
endif()
if(PKG_CONFIG_FOUND)
  pkg_check_modules(OPENAL IMPORTED_TARGET openal>=${GTASA_OPENAL_MIN})
  pkg_check_modules(FFMPEG_AUDIO IMPORTED_TARGET libavformat libavcodec libavutil libswscale libswresample)
endif()

set(GTASA_PORT_AUDIO "auto" CACHE STRING "The audio device: openal, null, or auto (openal if found)")
set_property(CACHE GTASA_PORT_AUDIO PROPERTY STRINGS auto openal null)
if(GTASA_PORT_AUDIO STREQUAL "openal" AND NOT OPENAL_FOUND)
  message(FATAL_ERROR "GTASA_PORT_AUDIO is openal, but pkg-config finds no openal 1.21 or later")
endif()
set(GTASA_LIBRW_AUDIO_OPENAL OFF)
if(OPENAL_FOUND AND NOT GTASA_PORT_AUDIO STREQUAL "null")
  set(GTASA_LIBRW_AUDIO_OPENAL ON)
  list(REMOVE_ITEM GTASA_PLATFORM_UNITS ${GTASA_AUDIO_DEVICE_UNITS})
  set(GTASA_LIBRW_AUDIO_SOURCES ${GAME_DIR}/port/linux/audio/dsound_openal.cpp)
  message(STATUS "librw port: audio OpenAL")
else()
  set(GTASA_LIBRW_AUDIO_SOURCES ${GAME_DIR}/port/linux/stubs/audio_null.cpp)
  message(STATUS "librw port: audio null")
endif()

set(GTASA_PORT_USERTRACKS "auto" CACHE STRING "The user tracks: ffmpeg, null, or auto (ffmpeg if found)")
set_property(CACHE GTASA_PORT_USERTRACKS PROPERTY STRINGS auto ffmpeg null)
if(GTASA_PORT_USERTRACKS STREQUAL "ffmpeg" AND NOT FFMPEG_AUDIO_FOUND)
  message(FATAL_ERROR "GTASA_PORT_USERTRACKS is ffmpeg, but pkg-config finds no FFmpeg")
endif()
set(GTASA_LIBRW_USERTRACKS_FFMPEG OFF)
if(FFMPEG_AUDIO_FOUND AND NOT GTASA_PORT_USERTRACKS STREQUAL "null")
  set(GTASA_LIBRW_USERTRACKS_FFMPEG ON)
  list(REMOVE_ITEM GTASA_PLATFORM_UNITS src/Game/Audio/AEUserRadioTrackManager.cpp)
  set(GTASA_LIBRW_USERTRACKS_SOURCES ${GAME_DIR}/port/linux/audio/usertracks_ffmpeg.cpp)
  set_property(SOURCE ${GAME_DIR}/port/linux/audio/usertracks_ffmpeg.cpp APPEND PROPERTY COMPILE_OPTIONS -std=gnu++11)
  message(STATUS "librw port: user tracks FFmpeg")
else()
  set(GTASA_LIBRW_USERTRACKS_SOURCES ${GAME_DIR}/port/linux/stubs/usertracks_null.cpp)
  message(STATUS "librw port: user tracks null")
endif()

set(GTASA_PORT_MOVIES "auto" CACHE STRING "The movies: ffmpeg, null, or auto (ffmpeg if found)")
set_property(CACHE GTASA_PORT_MOVIES PROPERTY STRINGS auto ffmpeg null)
if(GTASA_PORT_MOVIES STREQUAL "ffmpeg" AND NOT FFMPEG_AUDIO_FOUND)
  message(FATAL_ERROR "GTASA_PORT_MOVIES is ffmpeg, but pkg-config finds no FFmpeg")
endif()
if(FFMPEG_AUDIO_FOUND AND NOT GTASA_PORT_MOVIES STREQUAL "null")
  set(GTASA_LIBRW_MOVIE_SOURCES ${GAME_DIR}/port/linux/movie/dshow_ffmpeg.cpp)
  set_property(SOURCE ${GAME_DIR}/port/linux/movie/dshow_ffmpeg.cpp APPEND PROPERTY COMPILE_OPTIONS -std=gnu++11)
  if(OPENAL_FOUND AND NOT GTASA_PORT_AUDIO STREQUAL "null")
    set_property(SOURCE ${GAME_DIR}/port/linux/movie/dshow_ffmpeg.cpp APPEND PROPERTY COMPILE_DEFINITIONS GTASA_PORT_MOVIE_SOUND)
  endif()
  message(STATUS "librw port: movies FFmpeg")
else()
  set(GTASA_LIBRW_MOVIE_SOURCES ${GAME_DIR}/port/linux/stubs/movie_null.cpp)
  message(STATUS "librw port: movies null")
endif()

function(gtasa_librw_quote_folders)
  foreach(source ${ARGN})
    get_filename_component(folder ${source} DIRECTORY)
    set_property(SOURCE ${source} APPEND PROPERTY COMPILE_OPTIONS "-iquote${folder}")
  endforeach()
endfunction()

set(GTASA_LIBRW_GAME_SOURCES)
file(GLOB_RECURSE GTASA_LIBRW_ALL_SOURCES RELATIVE ${GAME_DIR} CONFIGURE_DEPENDS
     ${GAME_DIR}/src/Game/*.cpp ${GAME_DIR}/src/Game/*.c)
foreach(source ${GTASA_LIBRW_ALL_SOURCES})
  list(FIND GTASA_PLATFORM_UNITS ${source} index)
  if(index EQUAL -1)
    list(APPEND GTASA_LIBRW_GAME_SOURCES ${GAME_DIR}/${source})
  endif()
endforeach()

set(THIRDPARTY_OUT ${CMAKE_CURRENT_BINARY_DIR}/thirdparty)
execute_process(COMMAND ${Python3_EXECUTABLE} ${GAME_DIR}/port/linux/tools/thirdparty.py ${THIRDPARTY_OUT}
                RESULT_VARIABLE thirdparty_result)
if(NOT thirdparty_result EQUAL 0)
  message(FATAL_ERROR "port/linux/tools/thirdparty.py failed (${thirdparty_result})")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${GAME_DIR}/port/linux/tools/thirdparty.py)
file(GLOB JPEG_SOURCES ${THIRDPARTY_OUT}/jpeg-6b/j*.c)
list(FILTER JPEG_SOURCES EXCLUDE REGEX "/(jmemansi|jmemdos|jmemmac|jmemname)\\.c$")
file(GLOB ZLIB_SOURCES ${THIRDPARTY_OUT}/zlib-1.1.3/*.c)
file(GLOB PNG_SOURCES ${THIRDPARTY_OUT}/libpng-1.0.12/png*.c)
set_source_files_properties(${JPEG_SOURCES} PROPERTIES LANGUAGE CXX COMPILE_OPTIONS "-funsigned-char")
add_library(gtasa_librw_thirdparty OBJECT ${JPEG_SOURCES} ${ZLIB_SOURCES} ${PNG_SOURCES})
target_link_libraries(gtasa_librw_thirdparty PRIVATE gtasa_librw_flags)
target_include_directories(gtasa_librw_thirdparty PRIVATE ${THIRDPARTY_OUT}/zlib-1.1.3)
target_compile_definitions(gtasa_librw_thirdparty PRIVATE PNG_USER_MEM_SUPPORTED PNG_NO_STDIO PNG_NO_PROGRESSIVE_READ
                           PNG_NO_WRITE_tIME)
target_compile_options(gtasa_librw_thirdparty PRIVATE -w)

if(NOT GTASA_LIBRW_PLATFORM STREQUAL "NULL")
  add_library(gtasa_librw_fakerw OBJECT fakerw/fake.cpp fakerw/fake_anim.cpp fakerw/fake_d3d9.cpp)
  target_link_libraries(gtasa_librw_fakerw PRIVATE gtasa_librw_flags)
  target_include_directories(gtasa_librw_fakerw PRIVATE ${GAME_DIR}/port/linux/platform)
  set_property(SOURCE fakerw/fake.cpp fakerw/fake_anim.cpp fakerw/fake_d3d9.cpp APPEND PROPERTY COMPILE_OPTIONS
               -std=gnu++11)

  set(GTASA_LIBRW_PROBE_UNITS
    src/Game/RwStuff/NodeNamePlugin.cpp
    src/Game/RwStuff/TxdStore.cpp
    src/Game/RwStuff/ClumpLoad.cpp
  )
  add_library(gtasa_librw_probe OBJECT ${CMAKE_CURRENT_SOURCE_DIR}/tests/headers.cpp)
  foreach(source ${GTASA_LIBRW_PROBE_UNITS})
    target_sources(gtasa_librw_probe PRIVATE ${GAME_DIR}/${source})
  endforeach()
  target_link_libraries(gtasa_librw_probe PRIVATE gtasa_librw_flags)
  foreach(source ${GTASA_LIBRW_PROBE_UNITS})
    set_property(SOURCE ${GAME_DIR}/${source} APPEND PROPERTY COMPILE_OPTIONS
                 -funsigned-char -include ${GAME_DIR}/src/Game/precompiled.h)
  endforeach()
  gtasa_librw_quote_folders(${GTASA_LIBRW_PROBE_UNITS})

  add_library(gtasa_librw_game OBJECT ${GTASA_LIBRW_GAME_SOURCES})
  target_link_libraries(gtasa_librw_game PRIVATE gtasa_librw_flags)
  target_compile_definitions(gtasa_librw_game PRIVATE GTASA_PORT_IJG_JPEGLIB)
  target_include_directories(gtasa_librw_game BEFORE PRIVATE ${THIRDPARTY_OUT}/jpeg-6b)
  foreach(source ${GTASA_LIBRW_GAME_SOURCES})
    if(source MATCHES "\\.cpp$")
      set_property(SOURCE ${source} APPEND PROPERTY COMPILE_OPTIONS
                   -funsigned-char -include ${GAME_DIR}/src/Game/precompiled.h)
    else()
      set_property(SOURCE ${source} APPEND PROPERTY COMPILE_OPTIONS -funsigned-char)
    endif()
  endforeach()
  gtasa_librw_quote_folders(${GTASA_LIBRW_GAME_SOURCES})

  set(GTASA_LIBRW_PLATFORM_GAME_SOURCES
    ${GAME_DIR}/port/linux/platform/osw_linux.cpp
    ${GAME_DIR}/port/linux/platform/cdstream_linux.cpp
    ${GAME_DIR}/port/linux/platform/aliases.cpp
    ${GAME_DIR}/port/linux/platform/window_sdl2.cpp
    ${GAME_DIR}/port/linux/platform/select_dialog_sdl2.cpp
  )
  set(GTASA_LIBRW_PLATFORM_SOURCES
    ${GAME_DIR}/port/linux/platform/win32.cpp
    ${GAME_DIR}/port/linux/platform/crt.c
    ${GAME_DIR}/port/linux/platform/paths.cpp
    ${GAME_DIR}/port/linux/platform/settings.cpp
    ${GAME_DIR}/port/linux/platform/dinput_port.cpp
    ${GAME_DIR}/port/linux/platform/diagnostics.cpp
    ${GAME_DIR}/port/linux/platform/hang_watchdog.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/render_librw.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/pipes/CustomBuildingDNPipeline.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/pipes/CustomBuildingPipeline.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/pipes/CustomCarEnvMapPipeline.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/pipes/EnvMapShader.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/debugmenu/debugmenu.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/debugmenu/Populate.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/stubs/texturepool.cpp
    ${GTASA_LIBRW_MOVIE_SOURCES}
    ${GTASA_LIBRW_PLATFORM_GAME_SOURCES}
  )
  if(GTASA_LIBRW_AUDIO_OPENAL)
    list(APPEND GTASA_LIBRW_PLATFORM_SOURCES ${GTASA_LIBRW_AUDIO_SOURCES})
  else()
    list(APPEND GTASA_LIBRW_PLATFORM_GAME_SOURCES ${GTASA_LIBRW_AUDIO_SOURCES})
    list(APPEND GTASA_LIBRW_PLATFORM_SOURCES ${GTASA_LIBRW_AUDIO_SOURCES})
  endif()
  if(GTASA_LIBRW_USERTRACKS_FFMPEG)
    list(APPEND GTASA_LIBRW_PLATFORM_SOURCES ${GTASA_LIBRW_USERTRACKS_SOURCES})
  else()
    list(APPEND GTASA_LIBRW_PLATFORM_GAME_SOURCES ${GTASA_LIBRW_USERTRACKS_SOURCES})
    list(APPEND GTASA_LIBRW_PLATFORM_SOURCES ${GTASA_LIBRW_USERTRACKS_SOURCES})
  endif()
  if(NOT VORBISFILE_FOUND)
    list(APPEND GTASA_LIBRW_PLATFORM_SOURCES ${GAME_DIR}/port/linux/stubs/vorbis_null.c)
  endif()
  add_library(gtasa_librw_platform OBJECT ${GTASA_LIBRW_PLATFORM_SOURCES})
  set_property(SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/pipes/CustomBuildingDNPipeline.cpp
                        ${CMAKE_CURRENT_SOURCE_DIR}/pipes/CustomBuildingPipeline.cpp
                        ${CMAKE_CURRENT_SOURCE_DIR}/pipes/CustomCarEnvMapPipeline.cpp
                        ${CMAKE_CURRENT_SOURCE_DIR}/pipes/EnvMapShader.cpp
                        ${CMAKE_CURRENT_SOURCE_DIR}/debugmenu/debugmenu.cpp
                        ${CMAKE_CURRENT_SOURCE_DIR}/debugmenu/Populate.cpp
               APPEND PROPERTY COMPILE_OPTIONS -std=gnu++11)
  target_link_libraries(gtasa_librw_platform PRIVATE gtasa_librw_flags)
  if(GTASA_PORT_ARCH STREQUAL "aarch64")
    target_compile_definitions(gtasa_librw_platform PRIVATE GTASA_NO_RAND_MACRO)
  endif()
  if(GTASA_LIBRW_AUDIO_OPENAL)
    target_link_libraries(gtasa_librw_platform PRIVATE PkgConfig::OPENAL)
  endif()
  if(FFMPEG_AUDIO_FOUND)
    target_link_libraries(gtasa_librw_platform PRIVATE PkgConfig::FFMPEG_AUDIO)
  endif()
  target_include_directories(gtasa_librw_platform PRIVATE ${GAME_DIR}/src/Game ${GAME_DIR}/port/linux/platform)
  foreach(source ${GTASA_LIBRW_PLATFORM_GAME_SOURCES})
    set_property(SOURCE ${source} APPEND PROPERTY COMPILE_OPTIONS
                 -funsigned-char -include ${GAME_DIR}/src/Game/precompiled.h)
    get_filename_component(folder ${source} DIRECTORY)
    set_property(SOURCE ${source} APPEND PROPERTY COMPILE_OPTIONS "-iquote${folder}")
  endforeach()
  if(PKG_CONFIG_FOUND)
    set_property(SOURCE ${GAME_DIR}/port/linux/platform/diagnostics.cpp APPEND PROPERTY COMPILE_DEFINITIONS GTASA_PORT_SDL2)
  endif()

  add_executable(reslopsa
                 $<TARGET_OBJECTS:gtasa_librw_game>
                 $<TARGET_OBJECTS:gtasa_librw_fakerw>
                 $<TARGET_OBJECTS:gtasa_librw_thirdparty>
                 $<TARGET_OBJECTS:gtasa_librw_platform>)
  set_target_properties(reslopsa PROPERTIES LINKER_LANGUAGE CXX)
  target_link_libraries(reslopsa PRIVATE gtasa_librw_flags pthread m ${CMAKE_DL_LIBS})
  if(GTASA_LIBRW_AUDIO_OPENAL)
    target_link_libraries(reslopsa PRIVATE PkgConfig::OPENAL)
  endif()
  if(FFMPEG_AUDIO_FOUND)
    target_link_libraries(reslopsa PRIVATE PkgConfig::FFMPEG_AUDIO)
  endif()
endif()

set(GTASA_ASSETS "" CACHE PATH "A game folder for tests/read_assets.cpp (the GL3 backend)")
if(GTASA_ASSETS AND GTASA_LIBRW_PLATFORM STREQUAL "GL3")
  enable_testing()
  add_executable(gtasa_librw_assets tests/read_assets.cpp)
  target_link_libraries(gtasa_librw_assets PRIVATE librw)
  add_test(NAME librw_assets COMMAND gtasa_librw_assets "${GTASA_ASSETS}")
  set_tests_properties(librw_assets PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=offscreen")
elseif(GTASA_ASSETS)
  message(STATUS "GTASA_ASSETS is set, but the asset test needs GTASA_LIBRW_PLATFORM=GL3")
endif()
