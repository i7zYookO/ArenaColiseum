#include "app/GameApp.h"
#include "raylib.h"
#if defined(ARENA_MOBILE)
#include "core/Mobile.h"
#include <cstdlib>
#endif

int main() {
#if defined(ARENA_MOBILE)
    ac::PrepareMobile();
    { ac::app::GameApp app; app.Run(); }
    std::_Exit(0);  // Android would keep the process, with everything half closed
#else
    // Shortcuts can start the game from another folder; sounds live next to the exe.
    if (!DirectoryExists("media")) ChangeDirectory(GetApplicationDirectory());
    ac::app::GameApp app;
    app.Run();
    return 0;
#endif
}
