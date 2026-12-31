# The game for phones. Built by .github/workflows/celular.yml, or by hand with
# the Android NDK toolchain or with Xcode (-DCMAKE_SYSTEM_NAME=iOS).
cmake_minimum_required(VERSION 3.22)
get_filename_component(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
file(STRINGS "${ROOT}/version.txt" ARENA_VERSION LIMIT_COUNT 1)
project(ArenaColiseum VERSION ${ARENA_VERSION} LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

include(FetchContent)
# Same pinned versions as the PC. SOURCE_SUBDIR points nowhere on purpose: only
# the sources are wanted, compiled below for each phone.
FetchContent_Declare(raylib GIT_REPOSITORY https://github.com/raysan5/raylib.git GIT_TAG 5.5 GIT_SHALLOW ON SOURCE_SUBDIR sin-cmake)
FetchContent_Declare(enet GIT_REPOSITORY https://github.com/lsalzman/enet.git GIT_TAG 5a9c537fd464b3c6d3c55e1d3bd47588faf71b42 SOURCE_SUBDIR sin-cmake)
FetchContent_MakeAvailable(raylib enet)
set(RL "${raylib_SOURCE_DIR}/src")

# Replaces text in a file of raylib once; stops the build if raylib changed.
function(patch FILE OLD NEW)
  file(READ "${FILE}" TEXT)
  string(FIND "${TEXT}" "${NEW}" DONE)
  if(NOT DONE EQUAL -1)
    return()
  endif()
  string(FIND "${TEXT}" "${OLD}" AT)
  if(AT EQUAL -1)
    message(FATAL_ERROR "No encontre en ${FILE}: ${OLD}")
  endif()
  string(REPLACE "${OLD}" "${NEW}" TEXT "${TEXT}")
  file(WRITE "${FILE}" "${TEXT}")
endfunction()

file(WRITE "${CMAKE_BINARY_DIR}/generated/raylib_actual.h" "#pragma once\n#include \"${RL}/raylib.h\"\n")
file(WRITE "${CMAKE_BINARY_DIR}/generated/raymath_actual.h" "#pragma once\n#include \"${RL}/raymath.h\"\n")

add_library(enet STATIC ${enet_SOURCE_DIR}/callbacks.c ${enet_SOURCE_DIR}/compress.c ${enet_SOURCE_DIR}/host.c ${enet_SOURCE_DIR}/list.c
  ${enet_SOURCE_DIR}/packet.c ${enet_SOURCE_DIR}/peer.c ${enet_SOURCE_DIR}/protocol.c ${enet_SOURCE_DIR}/unix.c)
target_include_directories(enet PUBLIC ${enet_SOURCE_DIR}/include)
target_compile_definitions(enet PRIVATE HAS_FCNTL=1 HAS_POLL=1 HAS_GETADDRINFO=1 HAS_GETNAMEINFO=1 HAS_INET_PTON=1 HAS_INET_NTOP=1 HAS_MSGHDR_FLAGS=1 HAS_SOCKLEN_T=1)

add_library(raylib STATIC ${RL}/raudio.c ${RL}/rcore.c ${RL}/rmodels.c ${RL}/rshapes.c ${RL}/rtext.c ${RL}/rtextures.c ${RL}/utils.c)
target_include_directories(raylib PUBLIC ${RL})
target_compile_definitions(raylib PUBLIC GRAPHICS_API_OPENGL_ES2)
target_compile_options(raylib PRIVATE -w)

include(${ROOT}/sources.cmake)
list(APPEND ARENA_GAME_SOURCES src/core/Mobile.cpp)
list(TRANSFORM ARENA_GAME_SOURCES PREPEND "${ROOT}/")

if(ANDROID)
  set(GLUE ${ANDROID_NDK}/sources/android/native_app_glue)
  add_library(arena SHARED ${ARENA_GAME_SOURCES} ${ROOT}/src/net/HttpAndroid.cpp ${GLUE}/android_native_app_glue.c)
  target_compile_definitions(raylib PUBLIC PLATFORM_ANDROID)
  target_include_directories(raylib PRIVATE ${GLUE})
  target_include_directories(arena PRIVATE ${GLUE})
  target_link_libraries(raylib PUBLIC log android EGL GLESv2 OpenSLES m)
  target_link_options(arena PRIVATE -u ANativeActivity_onCreate -Wl,-z,max-page-size=16384 -s)
else()
  enable_language(OBJC OBJCXX)
  set(SDL_SHARED OFF CACHE BOOL "" FORCE)
  set(SDL_TEST OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(SDL2 GIT_REPOSITORY https://github.com/libsdl-org/SDL.git GIT_TAG release-2.30.9 GIT_SHALLOW ON)
  FetchContent_MakeAvailable(SDL2)
  # On iPhone the screen is not framebuffer 0: SDL draws into one of its own.
  file(READ "${RL}/rlgl.h" TEXT)
  if(NOT TEXT MATCHES "rlScreenFramebuffer")
    string(REPLACE "glBindFramebuffer(GL_FRAMEBUFFER, 0)" "glBindFramebuffer(GL_FRAMEBUFFER, rlScreenFramebuffer)" TEXT "${TEXT}")
    string(REPLACE "#if defined(RLGL_IMPLEMENTATION)" "extern unsigned int rlScreenFramebuffer;\n#if defined(RLGL_IMPLEMENTATION)\nunsigned int rlScreenFramebuffer = 0;" TEXT "${TEXT}")
    file(WRITE "${RL}/rlgl.h" "${TEXT}")
  endif()
  # Real pixels instead of points, and the framebuffer above.
  patch("${RL}/platforms/rcore_desktop_sdl.c" "        CORE.Window.render.width = CORE.Window.screen.width;"
    "        SDL_GL_GetDrawableSize(platform.window, (int *)&CORE.Window.screen.width, (int *)&CORE.Window.screen.height);\n        CORE.Window.render.width = CORE.Window.screen.width;")
  patch("${RL}/platforms/rcore_desktop_sdl.c" "    rlLoadExtensions(SDL_GL_GetProcAddress);"
    "    rlLoadExtensions(SDL_GL_GetProcAddress);\n    glGetIntegerv(GL_FRAMEBUFFER_BINDING, (int *)&rlScreenFramebuffer);")
  patch("${RL}/platforms/rcore_desktop_sdl.c" "const int width = event.window.data1;" "int width = 0, sizeY = 0; SDL_GL_GetDrawableSize(platform.window, &width, &sizeY);")
  patch("${RL}/platforms/rcore_desktop_sdl.c" "const int height = event.window.data2;" "const int height = sizeY;")
  target_compile_definitions(raylib PUBLIC PLATFORM_DESKTOP_SDL)
  target_link_libraries(raylib PUBLIC SDL2::SDL2-static "-framework AVFoundation" "-framework AudioToolbox" "-framework CoreAudio")
  set_source_files_properties(${RL}/raudio.c PROPERTIES LANGUAGE OBJC)

  file(GLOB_RECURSE MEDIA RELATIVE ${ROOT} ${ROOT}/media/*)
  set(MEDIA_FILES)
  foreach(F ${MEDIA})
    get_filename_component(DIR ${F} DIRECTORY)
    set_source_files_properties(${ROOT}/${F} PROPERTIES MACOSX_PACKAGE_LOCATION ${DIR})
    list(APPEND MEDIA_FILES ${ROOT}/${F})
  endforeach()
  file(GLOB ICONS ${CMAKE_CURRENT_SOURCE_DIR}/ios/*.png)
  set_source_files_properties(${ICONS} PROPERTIES MACOSX_PACKAGE_LOCATION ".")
  set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/ios/Launch.storyboard PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
  add_executable(arena MACOSX_BUNDLE ${ARENA_GAME_SOURCES} ${ROOT}/src/net/HttpApple.mm ${MEDIA_FILES} ${ICONS} ios/Launch.storyboard)
  set_source_files_properties(${ROOT}/src/net/HttpApple.mm PROPERTIES COMPILE_OPTIONS -fobjc-arc)
  target_link_libraries(arena PRIVATE SDL2::SDL2main "-framework Foundation")
  set_target_properties(arena PROPERTIES OUTPUT_NAME ArenaColiseum MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/ios/Info.plist
    XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER com.yooko.arenacoliseum XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "1,2"
    XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED NO XCODE_ATTRIBUTE_CODE_SIGN_IDENTITY "")
endif()

target_include_directories(arena PRIVATE "${CMAKE_BINARY_DIR}/generated" ${ROOT}/src)
target_compile_definitions(arena PRIVATE ARENA_MOBILE=1 ARENA_VERSION_STRING="${ARENA_VERSION}")
target_link_libraries(arena PRIVATE raylib enet)
