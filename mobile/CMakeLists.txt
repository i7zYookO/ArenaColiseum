# The game for Android phones. Built by .github/workflows/celular.yml, or by hand with
# the Android NDK toolchain (mobile/android/armar.sh).
cmake_minimum_required(VERSION 3.22)
get_filename_component(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
file(STRINGS "${ROOT}/version.txt" ARENA_VERSION LIMIT_COUNT 1)
project(ArenaColiseum VERSION ${ARENA_VERSION} LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

include(FetchContent)
# Same pinned versions as the PC. SOURCE_SUBDIR points nowhere on purpose: only
# the sources are wanted, compiled below for the phone.
FetchContent_Declare(raylib GIT_REPOSITORY https://github.com/raysan5/raylib.git GIT_TAG 5.5 GIT_SHALLOW ON SOURCE_SUBDIR sin-cmake)
FetchContent_Declare(enet GIT_REPOSITORY https://github.com/lsalzman/enet.git GIT_TAG 5a9c537fd464b3c6d3c55e1d3bd47588faf71b42 SOURCE_SUBDIR sin-cmake)
FetchContent_MakeAvailable(raylib enet)
set(RL "${raylib_SOURCE_DIR}/src")

file(WRITE "${CMAKE_BINARY_DIR}/generated/raylib_actual.h" "#pragma once\n#include \"${RL}/raylib.h\"\n")
file(WRITE "${CMAKE_BINARY_DIR}/generated/raymath_actual.h" "#pragma once\n#include \"${RL}/raymath.h\"\n")

add_library(enet STATIC ${enet_SOURCE_DIR}/callbacks.c ${enet_SOURCE_DIR}/compress.c ${enet_SOURCE_DIR}/host.c ${enet_SOURCE_DIR}/list.c
  ${enet_SOURCE_DIR}/packet.c ${enet_SOURCE_DIR}/peer.c ${enet_SOURCE_DIR}/protocol.c ${enet_SOURCE_DIR}/unix.c)
target_include_directories(enet PUBLIC ${enet_SOURCE_DIR}/include)
target_compile_definitions(enet PRIVATE HAS_FCNTL=1 HAS_POLL=1 HAS_GETADDRINFO=1 HAS_GETNAMEINFO=1 HAS_INET_PTON=1 HAS_INET_NTOP=1 HAS_MSGHDR_FLAGS=1 HAS_SOCKLEN_T=1)

# The game keeps running while the field of the keyboard has the focus.
file(READ "${RL}/platforms/rcore_android.c" GLUED)
if(NOT GLUED MATCHES "ArenaKeepsRunning")
  string(REPLACE "case APP_CMD_PAUSE: break;" "case APP_CMD_PAUSE: platform.appEnabled = false; break;" GLUED "${GLUED}")
  string(REPLACE "platform.appEnabled = false;\n            CORE.Window.flags |= FLAG_WINDOW_UNFOCUSED;" "{ extern bool ArenaKeepsRunning(void); platform.appEnabled = platform.appEnabled && ArenaKeepsRunning(); }\n            CORE.Window.flags |= FLAG_WINDOW_UNFOCUSED;" GLUED "${GLUED}")
  if(NOT GLUED MATCHES "ArenaKeepsRunning" OR NOT GLUED MATCHES "APP_CMD_PAUSE: platform")
    message(FATAL_ERROR "raylib changed: the keyboard would stop the game")
  endif()
  file(WRITE "${RL}/platforms/rcore_android.c" "${GLUED}")
endif()

# The picture can have fewer rows than the screen, which enlarges it by itself.
file(READ "${RL}/platforms/rcore_android.c" GLUED)
if(NOT GLUED MATCHES "ArenaRows")
  string(REPLACE "    SetupFramebuffer(CORE.Window.display.width, CORE.Window.display.height);"
    "    { extern int ArenaRows(void); const int rows = ArenaRows(), dw = CORE.Window.display.width, dh = CORE.Window.display.height, side = (dw < dh)? dw : dh; if (rows > 0 && side > rows*11/10) { CORE.Window.screen.width = (dw*rows/side + 1)/2*2; CORE.Window.screen.height = (dh*rows/side + 1)/2*2; } }\n    SetupFramebuffer(CORE.Window.display.width, CORE.Window.display.height);" GLUED "${GLUED}")
  if(NOT GLUED MATCHES "ArenaRows")
    message(FATAL_ERROR "raylib changed: the picture would not be smaller than the screen")
  endif()
  file(WRITE "${RL}/platforms/rcore_android.c" "${GLUED}")
endif()

add_library(raylib STATIC ${RL}/raudio.c ${RL}/rcore.c ${RL}/rmodels.c ${RL}/rshapes.c ${RL}/rtext.c ${RL}/rtextures.c ${RL}/utils.c)
target_include_directories(raylib PUBLIC ${RL})
target_compile_definitions(raylib PUBLIC GRAPHICS_API_OPENGL_ES2)
target_compile_options(raylib PRIVATE -w)

include(${ROOT}/sources.cmake)
list(APPEND ARENA_GAME_SOURCES src/core/Mobile.cpp src/core/KeyboardAndroid.cpp)
list(TRANSFORM ARENA_GAME_SOURCES PREPEND "${ROOT}/")

set(GLUE ${ANDROID_NDK}/sources/android/native_app_glue)
add_library(arena SHARED ${ARENA_GAME_SOURCES} ${ROOT}/src/net/HttpAndroid.cpp ${GLUE}/android_native_app_glue.c)
target_compile_definitions(raylib PUBLIC PLATFORM_ANDROID)
target_include_directories(raylib PRIVATE ${GLUE})
target_include_directories(arena PRIVATE ${GLUE})
target_link_libraries(raylib PUBLIC log android EGL GLESv2 OpenSLES m)
target_link_options(arena PRIVATE -u ANativeActivity_onCreate -Wl,-z,max-page-size=16384 -s)

target_include_directories(arena PRIVATE "${CMAKE_BINARY_DIR}/generated" ${ROOT}/src)
target_compile_definitions(arena PRIVATE ARENA_MOBILE=1 ARENA_VERSION_STRING="${ARENA_VERSION}")
target_link_libraries(arena PRIVATE raylib enet)
