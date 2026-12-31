#include "app/GameApp.h"
#include "raylib.h"
#if defined(ARENA_MOBILE)
#include "core/Mobile.h"
#include <cstdlib>
#if defined(__APPLE__)
#include <SDL.h>
#include <SDL_main.h>
#endif

#if defined(__APPLE__)
int main(int, char**) {
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    SDL_SetHint(SDL_HINT_IOS_HIDE_HOME_INDICATOR, "2");
#else
int main() {
#endif
    ac::PrepareMobile();
    { ac::app::GameApp app; app.Run(); }
    std::_Exit(0);  // Android would keep the process, with everything half closed
}
#else
int main() {
    // Shortcuts can start the game from another folder; sounds live next to the exe.
    if (!DirectoryExists("media")) ChangeDirectory(GetApplicationDirectory());
    ac::app::GameApp app;
    app.Run();
    return 0;
}
#endif
