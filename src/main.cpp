#include "app/GameApp.h"
#include "raylib.h"

int main() {
    // Shortcuts can start the game from another folder; sounds live next to the exe.
    if (!DirectoryExists("media")) ChangeDirectory(GetApplicationDirectory());
    ac::app::GameApp app;
    app.Run();
    return 0;
}
