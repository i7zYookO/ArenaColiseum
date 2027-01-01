cmake_minimum_required(VERSION 3.20)

file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/version.txt" ARENA_VERSION LIMIT_COUNT 1)
project(ArenaColiseum VERSION ${ARENA_VERSION} LANGUAGES CXX)
if(WIN32 AND NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "La distribucion Windows requiere 64 bits. Configura una carpeta nueva con -A x64.")
endif()
option(ARENA_ADMIN "Include local cosmetic authoring tools" OFF)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(MSVC)
  add_compile_options(/utf-8)
endif()

# Link the MSVC runtime statically so the .exe runs on any PC without
# needing to install the Visual C++ Redistributable separately.
cmake_policy(SET CMP0091 NEW)
if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

include(FetchContent)

# Store dependencies outside OneDrive to avoid file-locking during sync.
# Each compiler gets its own directory to prevent MSVC/MinGW cross-contamination.
if(MSVC)
  set(FETCHCONTENT_BASE_DIR "$ENV{USERPROFILE}/.cmake_deps/ArenaColiseum-msvc" CACHE PATH "" FORCE)
else()
  set(FETCHCONTENT_BASE_DIR "$ENV{USERPROFILE}/.cmake_deps/ArenaColiseum-mingw" CACHE PATH "" FORCE)
endif()

set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES    OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
  raylib
  GIT_REPOSITORY https://github.com/raysan5/raylib.git
  GIT_TAG 5.5
)

FetchContent_Declare(
  enet
  GIT_REPOSITORY https://github.com/lsalzman/enet.git
  # Pin the tested revision so host and client builds do not silently pick up
  # incompatible networking changes from a moving branch.
  GIT_TAG 5a9c537fd464b3c6d3c55e1d3bd47588faf71b42
)

FetchContent_MakeAvailable(raylib enet)
find_package(Threads REQUIRED)

# Generate headers with the correct absolute path to raylib for this build.
# This replaces the hardcoded relative-path proxies in src/raylib.h and src/raymath.h,
# so MSVC and MinGW each include headers from their own fetched copy of raylib.
file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/generated")
file(WRITE "${CMAKE_BINARY_DIR}/generated/raylib_actual.h"
    "#pragma once\n#include \"${raylib_SOURCE_DIR}/src/raylib.h\"\n")
file(WRITE "${CMAKE_BINARY_DIR}/generated/raymath_actual.h"
    "#pragma once\n#include \"${raylib_SOURCE_DIR}/src/raymath.h\"\n")

include(sources.cmake)
add_executable(ArenaColiseum ${ARENA_GAME_SOURCES})

if (ARENA_ADMIN)
  target_sources(ArenaColiseum PRIVATE src/app/CosmeticEditor.cpp)
  target_compile_definitions(ArenaColiseum PRIVATE ARENA_ADMIN=1 ARENA_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  set_target_properties(ArenaColiseum PROPERTIES OUTPUT_NAME ArenaColiseumAdmin)
  set(ARENA_FLAVOR admin)
else()
  set(ARENA_FLAVOR public)
endif()
if (WIN32)
  # No console window behind the game, and its own icon.
  set_target_properties(ArenaColiseum PROPERTIES WIN32_EXECUTABLE ON)
  if (MSVC)
    target_link_options(ArenaColiseum PRIVATE /ENTRY:mainCRTStartup)
  endif()
  enable_language(RC)
  target_sources(ArenaColiseum PRIVATE assets_icon/arena.rc)
endif()
file(WRITE "${CMAKE_BINARY_DIR}/build-flavor.txt" "${ARENA_FLAVOR}\n")
add_custom_command(TARGET ArenaColiseum POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_SOURCE_DIR}/version.txt" "$<TARGET_FILE_DIR:ArenaColiseum>/version.txt"
  COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_BINARY_DIR}/build-flavor.txt" "$<TARGET_FILE_DIR:ArenaColiseum>/build-flavor.txt")

# generated/ must appear before src/ so raylib_actual.h / raymath_actual.h are found
target_include_directories(ArenaColiseum PRIVATE
  "${CMAKE_BINARY_DIR}/generated"
  src
  ${enet_SOURCE_DIR}/include
)
target_compile_definitions(ArenaColiseum PRIVATE ARENA_VERSION_STRING="${ARENA_VERSION}")
target_link_libraries(ArenaColiseum PRIVATE raylib enet Threads::Threads)

if (WIN32)
  # NOGDI / NOUSER prevent Windows SDK from declaring Rectangle, LoadImage, DrawText, ShowCursor
  # etc. as macros/functions, which conflict with raylib's own definitions of those names.
  target_compile_definitions(ArenaColiseum PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN NOGDI NOUSER)
  target_link_libraries(ArenaColiseum PRIVATE ws2_32 winmm winhttp bcrypt)
endif()

# Headless networking smoke test. It starts a real ENet host and client on
# 127.0.0.1 and verifies the complete lobby/gameplay packet path without raylib.
include(CTest)
if (BUILD_TESTING)
  add_executable(ArenaNetLoopbackTest
    tests/NetLoopbackTest.cpp
    src/net/NetRuntime.cpp
    src/net/NetHost.cpp
    src/net/NetClient.cpp src/net/Rendezvous.cpp
  )
  target_include_directories(ArenaNetLoopbackTest PRIVATE
    src
    ${enet_SOURCE_DIR}/include
  )
  target_link_libraries(ArenaNetLoopbackTest PRIVATE enet Threads::Threads)
  if (WIN32)
    target_compile_definitions(ArenaNetLoopbackTest PRIVATE
      NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(ArenaNetLoopbackTest PRIVATE ws2_32 winmm winhttp bcrypt)
  endif()
  add_test(NAME net_loopback COMMAND ArenaNetLoopbackTest)
  set_tests_properties(net_loopback PROPERTIES TIMEOUT 15)
  add_executable(ArenaNetTunnelTest tests/NetTunnelTest.cpp
    src/net/NetRuntime.cpp src/net/NetHost.cpp src/net/NetClient.cpp src/net/Rendezvous.cpp)
  target_include_directories(ArenaNetTunnelTest PRIVATE src ${enet_SOURCE_DIR}/include)
  target_link_libraries(ArenaNetTunnelTest PRIVATE enet Threads::Threads)
  if(WIN32)
    target_compile_definitions(ArenaNetTunnelTest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(ArenaNetTunnelTest PRIVATE ws2_32 winmm winhttp bcrypt)
  endif()
  add_test(NAME net_tunnel COMMAND ArenaNetTunnelTest)
  set_tests_properties(net_tunnel PROPERTIES TIMEOUT 15)
  if(WIN32)
    # Room codes against local fakes; with arguments, against the real services.
    add_executable(ArenaRoomTest tests/RoomTest.cpp src/net/NetRuntime.cpp src/net/NetHost.cpp src/net/NetClient.cpp src/net/Rendezvous.cpp)
    target_include_directories(ArenaRoomTest PRIVATE src ${enet_SOURCE_DIR}/include)
    target_compile_definitions(ArenaRoomTest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(ArenaRoomTest PRIVATE enet Threads::Threads ws2_32 winmm winhttp bcrypt)
    add_test(NAME room_codes COMMAND ArenaRoomTest)
    set_tests_properties(room_codes PROPERTIES TIMEOUT 120)
  endif()
  # The public server; servidor/CMakeLists.txt builds the real one, for Linux.
  add_executable(ArenaServerTest tests/ServerTest.cpp src/server/Server.cpp src/royale/Session.cpp src/royale/Content.cpp src/royale/Weapons.cpp src/royale/Perks.cpp
    src/royale/Arenas.cpp src/royale/ArenaWorlds.cpp src/royale/ArenaFile.cpp src/royale/Match.cpp src/royale/Powers.cpp src/royale/Creatures.cpp src/royale/Chaos.cpp src/royale/MapEvents.cpp src/royale/Bots.cpp src/world/Map.cpp src/world/Collision.cpp
    src/render/Assets.cpp src/net/NetRuntime.cpp src/net/NetHost.cpp src/net/NetClient.cpp src/net/Rendezvous.cpp)
  target_include_directories(ArenaServerTest PRIVATE "${CMAKE_BINARY_DIR}/generated" src "${enet_SOURCE_DIR}/include")
  target_link_libraries(ArenaServerTest PRIVATE raylib enet Threads::Threads)
  if(WIN32)
    target_compile_definitions(ArenaServerTest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN NOGDI NOUSER)
    target_link_libraries(ArenaServerTest PRIVATE ws2_32 winmm winhttp bcrypt)
  endif()
  foreach(part buscar seguir codigo limites)
    add_test(NAME server_${part} COMMAND ArenaServerTest ${part})
    set_tests_properties(server_${part} PROPERTIES TIMEOUT 280)
  endforeach()
  # Full matches over the real network code. With arguments it also checks two PCs.
  add_executable(ArenaSessionTest tests/SessionTest.cpp src/royale/Session.cpp src/royale/Content.cpp src/royale/Weapons.cpp src/royale/Perks.cpp
    src/royale/Arenas.cpp src/royale/ArenaWorlds.cpp src/royale/ArenaFile.cpp src/royale/Match.cpp src/royale/Powers.cpp src/royale/Creatures.cpp src/royale/Chaos.cpp src/royale/MapEvents.cpp src/royale/Bots.cpp src/world/Map.cpp src/world/Collision.cpp
    src/render/Assets.cpp src/net/NetRuntime.cpp src/net/NetHost.cpp src/net/NetClient.cpp src/net/Rendezvous.cpp)
  target_include_directories(ArenaSessionTest PRIVATE "${CMAKE_BINARY_DIR}/generated" src "${enet_SOURCE_DIR}/include")
  target_link_libraries(ArenaSessionTest PRIVATE raylib enet Threads::Threads)
  if(WIN32)
    target_compile_definitions(ArenaSessionTest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN NOGDI NOUSER)
    target_link_libraries(ArenaSessionTest PRIVATE ws2_32 winmm winhttp bcrypt)
  endif()
  # Independent parts, so ctest -j can run them side by side.
  foreach(part red partida1 partida2 partida3 errores)
    add_test(NAME session_${part} COMMAND ArenaSessionTest ${part})
    set_tests_properties(session_${part} PROPERTIES TIMEOUT 160)
  endforeach()

  # Small hidden-window renderer used to visually inspect weapon silhouettes
  # without navigating through a full match.
  add_executable(ArenaWeaponPreview
    tests/WeaponPreview.cpp
    src/ui/Widgets.cpp
  )
  target_include_directories(ArenaWeaponPreview PRIVATE
    "${CMAKE_BINARY_DIR}/generated"
    src
  )
  target_link_libraries(ArenaWeaponPreview PRIVATE raylib)
  if (WIN32)
    target_compile_definitions(ArenaWeaponPreview PRIVATE
      NOMINMAX WIN32_LEAN_AND_MEAN NOGDI NOUSER)
    target_link_libraries(ArenaWeaponPreview PRIVATE ws2_32 winmm winhttp bcrypt)
  endif()
endif()

if (BUILD_TESTING)
  add_executable(ArenaGameplayRegression tests/GameplayRegression.cpp
    src/entities/Entities.cpp src/world/Endless.cpp src/world/Map.cpp src/world/Collision.cpp
    src/render/Assets.cpp src/game/Balance.cpp)
  target_include_directories(ArenaGameplayRegression PRIVATE "${CMAKE_BINARY_DIR}/generated" src)
  target_link_libraries(ArenaGameplayRegression PRIVATE raylib)
  if(WIN32)
    target_compile_definitions(ArenaGameplayRegression PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN NOGDI NOUSER)
    target_link_libraries(ArenaGameplayRegression PRIVATE winmm)
    add_test(NAME updater_regression COMMAND powershell.exe -NoProfile -ExecutionPolicy Bypass -File "${CMAKE_SOURCE_DIR}/tests/UpdaterRegression.ps1")
  endif()
  add_test(NAME gameplay_regression COMMAND ArenaGameplayRegression)
  add_executable(ArenaRoyaleTest tests/RoyaleTest.cpp src/royale/Content.cpp src/royale/Weapons.cpp src/royale/Perks.cpp src/royale/Arenas.cpp src/royale/ArenaWorlds.cpp src/royale/ArenaFile.cpp
    src/royale/Match.cpp src/royale/Powers.cpp src/royale/Creatures.cpp src/royale/Chaos.cpp src/royale/MapEvents.cpp src/royale/Bots.cpp src/world/Map.cpp src/world/Collision.cpp src/render/Assets.cpp)
  target_include_directories(ArenaRoyaleTest PRIVATE "${CMAKE_BINARY_DIR}/generated" src)
  target_link_libraries(ArenaRoyaleTest PRIVATE raylib)
  if(WIN32)
    target_compile_definitions(ArenaRoyaleTest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN NOGDI NOUSER)
    target_link_libraries(ArenaRoyaleTest PRIVATE winmm)
  endif()
  foreach(part reglas parado quieto deathmatch gungame equipos duelos enlaces vaiven)
    add_test(NAME royale_${part} COMMAND ArenaRoyaleTest ${part})
  endforeach()
  foreach(slice 0 1 2 3)
    add_test(NAME royale_chaos_${slice} COMMAND ArenaRoyaleTest chaos 1 ${slice} 4)
  endforeach()
  # Manual: renders bot matches to reports/screenshots for a visual check.
  add_executable(ArenaArtSheets tests/ArtSheets.cpp src/royale/Content.cpp src/royale/Weapons.cpp src/royale/Perks.cpp src/royale/Arenas.cpp src/royale/ArenaWorlds.cpp
    src/royale/Match.cpp src/royale/Powers.cpp src/royale/Creatures.cpp src/royale/Chaos.cpp src/royale/MapEvents.cpp src/royale/Bots.cpp src/royale/Art.cpp src/royale/ArtThemes.cpp src/royale/ArtGiants.cpp
    src/world/Map.cpp src/world/Collision.cpp)
  target_include_directories(ArenaArtSheets PRIVATE "${CMAKE_BINARY_DIR}/generated" src)
  target_link_libraries(ArenaArtSheets PRIVATE raylib)

  # Manual: from the raw voices to media/voz.
  add_executable(ArenaVoiceBaker EXCLUDE_FROM_ALL tests/VoiceBaker.cpp)
  target_include_directories(ArenaVoiceBaker PRIVATE "${CMAKE_BINARY_DIR}/generated" src)
  target_link_libraries(ArenaVoiceBaker PRIVATE raylib)

  add_executable(ArenaRoyalePreview tests/RoyalePreview.cpp src/royale/Content.cpp src/royale/Weapons.cpp src/royale/Perks.cpp src/royale/Arenas.cpp src/royale/ArenaWorlds.cpp src/royale/ArenaFile.cpp
    src/royale/Match.cpp src/royale/Powers.cpp src/royale/Creatures.cpp src/royale/Chaos.cpp src/royale/MapEvents.cpp src/royale/Bots.cpp src/royale/Art.cpp src/royale/ArtThemes.cpp src/royale/ArtGiants.cpp src/royale/Sfx.cpp src/royale/Music.cpp src/royale/Ui.cpp src/royale/Lang.cpp src/royale/View.cpp src/royale/Intro.cpp src/royale/Weather.cpp src/royale/MapEventsArt.cpp src/royale/Giants.cpp
    src/world/Map.cpp src/world/Collision.cpp src/render/Assets.cpp)
  target_include_directories(ArenaRoyalePreview PRIVATE "${CMAKE_BINARY_DIR}/generated" src)
  target_link_libraries(ArenaRoyalePreview PRIVATE raylib)
  if(WIN32)
    target_compile_definitions(ArenaRoyalePreview PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN NOGDI NOUSER)
    target_link_libraries(ArenaRoyalePreview PRIVATE winmm)
  endif()
endif()

if (BUILD_TESTING)
  get_target_property(ARENA_APP_SOURCES ArenaColiseum SOURCES)
  list(REMOVE_ITEM ARENA_APP_SOURCES src/main.cpp)
  # What arrives without a new version: reading it, and publishing it to a repository of its own.
  add_executable(ArenaNewsTest tests/NewsTest.cpp src/app/News.cpp src/net/HttpWindows.cpp src/royale/Songs.cpp)
  target_include_directories(ArenaNewsTest PRIVATE "${CMAKE_BINARY_DIR}/generated" src)
  target_compile_definitions(ArenaNewsTest PRIVATE ARENA_ADMIN=1 ARENA_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  target_link_libraries(ArenaNewsTest PRIVATE raylib Threads::Threads)
  if(WIN32)
    target_compile_definitions(ArenaNewsTest PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN NOGDI NOUSER)
    target_link_libraries(ArenaNewsTest PRIVATE winmm winhttp)
  endif()
  add_test(NAME news COMMAND ArenaNewsTest)
  set_tests_properties(news PROPERTIES TIMEOUT 120)
  add_executable(ArenaAppRegression tests/AppRegression.cpp src/server/Server.cpp ${ARENA_APP_SOURCES})
  target_include_directories(ArenaAppRegression PRIVATE "${CMAKE_BINARY_DIR}/generated" src "${enet_SOURCE_DIR}/include" "${raylib_SOURCE_DIR}/src")
  target_link_libraries(ArenaAppRegression PRIVATE raylib enet Threads::Threads)
  target_compile_definitions(ArenaAppRegression PRIVATE ARENA_VERSION_STRING="${ARENA_VERSION}")
  if(ARENA_ADMIN)
    target_compile_definitions(ArenaAppRegression PRIVATE ARENA_ADMIN=1 ARENA_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  endif()
  if(WIN32)
    target_compile_definitions(ArenaAppRegression PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN NOGDI NOUSER)
    target_link_libraries(ArenaAppRegression PRIVATE ws2_32 winmm winhttp bcrypt)
  endif()
  if(MINGW)
    # Manual: records a video of the game (reports/arena.mp4) and draws its icon.
    add_executable(ArenaTrailer EXCLUDE_FROM_ALL tests/Trailer.cpp tests/VideoWriter.cpp ${ARENA_APP_SOURCES})
    target_include_directories(ArenaTrailer PRIVATE "${CMAKE_BINARY_DIR}/generated" src tests "${enet_SOURCE_DIR}/include")
    target_compile_definitions(ArenaTrailer PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN NOGDI NOUSER)
    set_source_files_properties(tests/VideoWriter.cpp PROPERTIES COMPILE_OPTIONS "-UNOGDI;-UNOUSER;-UWIN32_LEAN_AND_MEAN")
    target_link_libraries(ArenaTrailer PRIVATE raylib enet Threads::Threads ws2_32 winmm winhttp bcrypt mf mfplat mfreadwrite mfuuid ole32)
  endif()
  # Run manually on a desktop with OpenGL; CI runs the headless gameplay/net/updater suite.
endif()

if(ARENA_ADMIN)
  add_executable(ArenaCosmeticRegression tests/CosmeticRegression.cpp src/app/CosmeticEditor.cpp
    src/core/UpdateService.cpp src/render/Assets.cpp src/ui/Widgets.cpp src/game/Balance.cpp)
  target_include_directories(ArenaCosmeticRegression PRIVATE "${CMAKE_BINARY_DIR}/generated" src)
  target_compile_definitions(ArenaCosmeticRegression PRIVATE ARENA_ADMIN=1 ARENA_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  target_link_libraries(ArenaCosmeticRegression PRIVATE raylib)
  if(WIN32)
    target_compile_definitions(ArenaCosmeticRegression PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN NOGDI NOUSER)
    target_link_libraries(ArenaCosmeticRegression PRIVATE winmm)
  endif()
endif()
