// Renders real bot matches to PNG files without opening a window.
#include "royale/View.h"
#include "raymath.h"
#include <cstdlib>
#include <string>
using namespace ac::royale;
int main(int argc, char** argv) {
    const std::string out = argc > 1 ? argv[1] : "reports/screenshots";
    SetTraceLogLevel(LOG_WARNING); SetConfigFlags(FLAG_WINDOW_HIDDEN); InitWindow(320, 180, "preview");
    MakeDirectory(out.c_str());
    { Art art; art.Load(); Sfx sfx; View view(art, sfx);
    RenderTexture2D world = LoadRenderTexture(kViewW, kViewH), ui = LoadRenderTexture(kUiW, kUiH), all = LoadRenderTexture(1280, 720);
    const auto arenas = BuildArenas();
    std::array<FighterInput, kMaxFighters> none{};
    for (size_t a = 0; a < arenas.size(); ++a) {
        Match m; MatchConfig c; c.seed = 40 + static_cast<uint32_t>(a); c.skill = BotSkill::Hard;
        m.Start(arenas[a], c, {}); view.Begin(m, 0);
        for (int shot = 0; shot < 2; ++shot) {
            const int steps = shot ? 60 * 45 : 60 * 9;
            for (int i = 0; i < steps && !m.over; ++i) { m.Step(none, 1.0f / 60); view.Consume(m, m.events, 0); m.ClearEvents(); view.Update(m, 0, {240, 135}, 1.0f / 60); }
            for (int i = 0; i < 1500 && !m.over; ++i) { bool busy = m.fighters[0].alive && m.shots.size() > 4 && m.NearestEnemy(m.fighters[0].Center(), 0, 190, true) >= 0; if (busy) break; m.Step(none, 1.0f / 60); view.Consume(m, m.events, 0); m.ClearEvents(); view.Update(m, 0, {240, 135}, 1.0f / 60); }
            if (shot) { m.fighters[0].offers = {Offer{{P_Bounce, P_Homing, P_Revive}}}; m.fighters[0].perks[P_Bounce] = 1; for (int i = 0; i < 20; ++i) view.Update(m, 0, {240, 135}, 1.0f / 60); }
            BeginLayer(world, false); view.DrawWorld(m, 0); EndLayer(false);
            BeginLayer(ui, true); view.DrawHud(m, 0, {400, 150}, false); EndLayer(true);
            BeginTextureMode(all);
            PresentLayer(world, {0, 0, 1280, 720}, false);
            PresentLayer(ui, {0, 0, 1280, 720}, true);
            EndTextureMode();
            Image img = LoadImageFromTexture(all.texture); ImageFlipVertical(&img); ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8);
            ExportImage(img, (out + "/coliseo_" + std::to_string(a) + "_" + std::to_string(shot) + ".png").c_str()); UnloadImage(img);
        }
    }
    view.Unload(); art.Unload(); UnloadRenderTexture(world); UnloadRenderTexture(ui); UnloadRenderTexture(all); }
    CloseWindow();
}
