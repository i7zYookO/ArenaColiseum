# The game itself, shared by the PC build and the phones (mobile/CMakeLists.txt).
set(ARENA_GAME_SOURCES
  src/main.cpp
  src/app/GameApp_Options.cpp
  src/core/UpdateService.cpp
  src/app/GameApp.cpp
  src/app/Coliseum.cpp src/app/Touch.cpp src/app/Wardrobe.cpp src/app/Ranks.cpp src/app/TestPanel.cpp src/app/Catalog.cpp src/app/News.cpp src/app/NewsPage.cpp src/app/ArenaEditor.cpp
  src/app/GameApp_Playing.cpp
  src/app/GameApp_Render.cpp
  src/core/Viewport.cpp
  src/game/Balance.cpp
  src/world/Map.cpp
  src/world/MapIO.cpp
  src/world/Collision.cpp
  src/world/Endless.cpp
  src/entities/Entities.cpp
  src/render/Assets.cpp
  src/ui/Widgets.cpp
  src/royale/Content.cpp src/royale/Weapons.cpp src/royale/Perks.cpp
  src/royale/Arenas.cpp src/royale/ArenaWorlds.cpp src/royale/ArenaFile.cpp
  src/royale/Match.cpp src/royale/Powers.cpp src/royale/Creatures.cpp src/royale/Chaos.cpp src/royale/MapEvents.cpp
  src/royale/Bots.cpp
  src/royale/Session.cpp
  src/royale/Art.cpp src/royale/ArtThemes.cpp src/royale/ArtGiants.cpp
  src/royale/Sfx.cpp src/royale/Music.cpp src/royale/Songs.cpp
  src/royale/Ui.cpp src/royale/Lang.cpp
  src/royale/View.cpp src/royale/Intro.cpp src/royale/Weather.cpp src/royale/MapEventsArt.cpp src/royale/Giants.cpp
  src/net/NetRuntime.cpp
  src/net/NetHost.cpp
  src/net/NetClient.cpp src/net/Rendezvous.cpp src/net/HttpWindows.cpp
)
