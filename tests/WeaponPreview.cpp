#include "ui/Widgets.h"
#include "render/Assets.h"

#include "raylib.h"

namespace ac::render {

// The preview only needs the text helper used by Widgets; loading the complete
// game asset/audio bundle would make this visual smoke tool unnecessarily slow.
void DrawTextShadow(const char* text, int x, int y, int fontSize, Color fg) {
    DrawText(text, x + 1, y + 1, fontSize, Fade(BLACK, 0.6f));
    DrawText(text, x, y, fontSize, fg);
}

}  // namespace ac::render

int main() {
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    InitWindow(320, 180, "Arena Coliseum - Weapon Preview");

    RenderTexture2D preview = LoadRenderTexture(320, 180);
    SetTextureFilter(preview.texture, TEXTURE_FILTER_POINT);
    BeginTextureMode(preview);
    ClearBackground(Color{18, 16, 22, 255});
    DrawText("PIXEL WEAPON VISUAL CHECK", 8, 8, 10, Color{255, 235, 120, 255});

    const char* names[4] = {"RIFLE", "SNIPER", "SHOTGUN", "LAUNCHER"};
    for (int i = 0; i < 4; ++i) {
        const float y = 34.0f + i * 25.0f;
        DrawText(names[i], 10, static_cast<int>(y - 5), 8, RAYWHITE);
        ac::ui::DrawWeaponWorld(static_cast<ac::game::WeaponType>(i),
                                Vector2{92, y}, Vector2{155, y + (i - 1) * 4.0f});
        DrawCircleV(ac::ui::GetWeaponMuzzlePosition(static_cast<ac::game::WeaponType>(i),
                                                    Vector2{92, y},
                                                    Vector2{155, y + (i - 1) * 4.0f}),
                    1.0f, Color{255, 100, 80, 255});
    }

    int ammo[4]{30, 5, 8, 3};
    ac::ui::DrawWeaponHUD(ac::game::WeaponType::Shotgun,
                          Rectangle{174, 34, 138, 28}, ammo, false, 0.0f);
    ac::ui::DrawWeaponHUD(ac::game::WeaponType::Launcher,
                          Rectangle{174, 74, 138, 28}, ammo, true, 0.65f);
    DrawText("HUD NORMAL / RELOAD", 181, 112, 8, Color{170, 170, 185, 255});
    EndTextureMode();

    Image image = LoadImageFromTexture(preview.texture);
    ImageFlipVertical(&image);
    ExportImage(image, "weapon_preview.png");
    UnloadImage(image);
    UnloadRenderTexture(preview);
    CloseWindow();
    return 0;
}
