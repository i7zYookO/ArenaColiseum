// Exports the drawings of the game to PNG sheets, to review them at a glance.
#include "royale/ArtKit.h"
#include "royale/Match.h"
#include "rlgl.h"

#include <string>
using namespace ac::royale;
int main(int argc, char** argv) {
    const std::string out = argc > 1 ? argv[1] : "reports/laminas";
    SetTraceLogLevel(LOG_WARNING); SetConfigFlags(FLAG_WINDOW_HIDDEN); InitWindow(320, 180, "laminas");
    MakeDirectory(out.c_str());
    Art art; art.Load();
    auto sheet = [&](const char* name, int w, int h, Color back, auto&& draw) {
        RenderTexture2D rt = LoadRenderTexture(w, h);
        BeginTextureMode(rt); ClearBackground(back); draw(); EndTextureMode();
        Image img = LoadImageFromTexture(rt.texture); ImageFlipVertical(&img); ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8);
        ExportImage(img, (out + "/" + name + ".png").c_str()); UnloadImage(img); UnloadRenderTexture(rt);
    };
    auto person = [&](Outfit o, int pose, float x, float y, float scale) { art.DrawCharacter(o, 2, pose, {x, y}, false, WHITE, scale); };
    const Color back{70, 80, 110, 255};
    sheet("personajes", 1200, 1000, back, [&] {
        for (int i = 0; i < kPartCount; ++i) { const float x = 50.0f + (i % 12) * 98, y = 105.0f + (i / 12) * 160; person(Outfit::Set(i), PoseIdle, x - 12, y, 3); DrawText(TextFormat("%d", i), static_cast<int>(x) - 40, static_cast<int>(y) - 96, 10, WHITE); }
    });
    sheet("poses", 1200, 700, back, [&] {
        const int ids[] = {16, 17, 35, 41, 51, 62, 39}; const int poses[] = {0, 1, 2, 4, 6, 8, 10, 11, 12, 13, 14, 15};
        for (int r = 0; r < 7; ++r) for (int c = 0; c < 12; ++c) { Outfit o = Outfit::Set(ids[r]); o.back = static_cast<uint8_t>(r * 2 + 1); person(o, poses[c], 50.0f + c * 98, 98.0f + r * 98, 3); }
    });
    sheet("cerca", 1400, 1100, back, [&] { const int ids[] = {0, 1, 3, 4, 7, 8, 16, 17, 21, 24, 28, 34, 36, 39, 41, 43, 49, 51, 55, 63, 64, 66, 15, 12}; for (int i = 0; i < 24; ++i) person(Outfit::Set(ids[i]), i % 5 == 4 ? PoseRun + i % 8 : PoseIdle, 100.0f + (i % 6) * 220, 240.0f + (i / 6) * 260, 8); });
    sheet("espaldas", 1200, 260, back, [&] { for (int i = 1; i < kBackCount; ++i) { Outfit o = Outfit::Set(kBasePart); o.back = static_cast<uint8_t>(i); person(o, PoseIdle, i * 72.0f - 20, 110, 3); person(o, PoseRun + 2, i * 72.0f - 20, 230, 3); } });
    sheet("criaturas", 1200, 640, back, [&] { for (int k = 1; k < K_Colossus; ++k) { const auto& c = Creature(k); const float x = 80.0f + ((k - 1) % 9) * 130, y = 190.0f + ((k - 1) / 9) * 205; art.DrawCharacter(Outfit::Set(kFirstCreatureLook + c.look), c.color, PoseIdle, {x, y}, false, WHITE, 5); DrawText(TextFormat("%d", k), static_cast<int>(x) - 60, static_cast<int>(y) - 160, 20, WHITE); } });
    sheet("armas", 1280, 960, back, [&] { for (int i = 0; i < kWeaponCount; ++i) art.DrawWeaponIcon(WeaponOrder()[static_cast<size_t>(i)], {(i % 15) * 85.0f + 4, (i / 15) * 95.0f + 6, 77, 80}); });
    sheet("poderes", 1200, 720, back, [&] { for (int i = 0; i < P_COUNT; ++i) { const auto& p = PerkInfo(i); const float x = 12.0f + (i % 17) * 70, y = 12.0f + (i / 17) * 78; art.DrawPerkIcon(i, {x, y}, 4, PerkGroupColor(p.group), WHITE); DrawText(TextFormat("%d", i), static_cast<int>(x), static_cast<int>(y) + 48, 10, WHITE); } });
    sheet("jefes", 1600, 1000, back, [&] {
        float x = 10, y = 10, tall = 0;
        for (int k = K_Colossus; k < K_COUNT; ++k) for (int part = 0; part < 2; ++part) {
            const bool own = k == K_Colossus || k == K_Skull || k == K_Dragon || k == K_Eye || k == K_Phoenix || k == K_Sun || (k >= K_Reaper && k != K_Whale); if (part && !own) continue;
            const Texture2D t = art.Giant(k, part); if (x + WideOf(t) * 2 > 1590) { x = 10; y += tall + 10; tall = 0; }
            DrawTextureEx(t, {x, y}, 0, 1, WHITE); x += WideOf(t) * 2 + 10; tall = std::max(tall, TallOf(t) * 2);
        }
    });
    for (int t = 0; t < kThemeCount; ++t) sheet(TextFormat("mundo_%02d", t), 960, 660, BLACK, [&] {
        const ThemeArt& a = art.Theme(static_cast<Theme>(t)); rlPushMatrix(); rlScalef(2, 2, 1); DrawRectangleGradientV(0, 0, 480, 270, a.skyTop, a.skyBottom);
        for (const auto& l : a.layers) DrawTextureEx(l, {0, 0}, 0, .5f, WHITE);
        DrawRectangle(0, 270, 480, 60, a.skyBottom);
        auto cell = [&](int c, float x, float y) { DrawTexturePro(a.tiles, Art2(c * 16.0f, 0, 16, 16), {x, y, 16, 16}, {}, 0, WHITE); };
        for (int c = 0; c < TcCount; ++c) cell(c, c * 23.0f + 6, 276);
        for (int c = 0; c < 28; ++c) { const float n = Noise(c, 1, 77); cell(n < .5f ? 0 : n < .7f ? 1 : n < .85f ? 2 : 3, c * 16.0f, 300); cell(c % 4, c * 16.0f, 316); cell(TcTop + c * 5 % 4, c * 16.0f, 300); }
        rlPopMatrix();
    });
    art.Unload(); CloseWindow(); return 0;
}
