// Renders real bot matches to PNG files without opening a window.
#include "royale/View.h"
#include "world/Map.h"
#include <cmath>
#include "raymath.h"
#include <cstdlib>
#include <string>
using namespace ac::royale;
int main(int argc, char** argv) {
    const std::string out = argc > 1 ? argv[1] : "reports/screenshots";
    SetTraceLogLevel(LOG_WARNING); SetConfigFlags(FLAG_WINDOW_HIDDEN); InitWindow(320, 180, "preview");
    MakeDirectory(out.c_str());
    { Art art; art.Load(); Sfx sfx; View view(art, sfx);
    RenderTexture2D world = LoadRenderTexture(kMaxViewW, kMaxViewH), ui = LoadRenderTexture(kUiW, kUiH), all = LoadRenderTexture(1280, 720);
    const auto arenas = BuildArenas();
    std::array<FighterInput, kMaxFighters> none{};
    auto save = [&](Match& m, const std::string& name) {
        BeginLayer(world, false); view.DrawWorld(m, 0); EndLayer(false);
        BeginLayer(ui, true); view.DrawHud(m, 0, {400, 150}, false); EndLayer(true);
        BeginTextureMode(all); PresentLayer(world, {0, 0, 1280, 720}, false, 1, {static_cast<float>(view.Width()), static_cast<float>(view.Height())}); PresentLayer(ui, {0, 0, 1280, 720}, true); EndTextureMode();
        Image img = LoadImageFromTexture(all.texture); ImageFlipVertical(&img); ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8); ExportImage(img, (out + "/" + name + ".png").c_str()); UnloadImage(img);
    };
    // Every event of the arena, and every boss while it attacks.
    const char* const events[] = {"", "meteoritos", "lava", "tsunami", "gravedad", "botin", "terremoto"};
    for (int k = 1; k < static_cast<int>(HazardKind::Count); ++k) {
        Match m; MatchConfig c; c.seed = 70 + static_cast<uint32_t>(k); m.Start(arenas[(k * 3) % arenas.size()], c, {}); view.Begin(m, 0); m.god = true;
        auto run = [&](float seconds) { for (int i = 0; i < seconds * 60; ++i) { m.Step(none, 1.0f / 60); view.Consume(m, m.events, 0); m.ClearEvents(); view.Update(m, 0, {240, 135}, 1.0f / 60); } };
        run(8); m.StartHazard(static_cast<HazardKind>(k), 1);
        const float x = m.fighters[0].Center().x, w = static_cast<float>(ac::world::MapWidth(m.map) * 16);
        if (k == 3) { run(1.1f); for (int i = 0; i < 1500; ++i) { const Stats s = m.MovingStats(0); if (s.waveDir && std::abs(s.waveX - m.fighters[0].Center().x) < 90) break; run(1.0f / 60); } } else if (k == 1) {
            run(1.1f); bool near = false;
            for (int i = 0; i < 900 && !near; ++i) { m.Step(none, 1.0f / 60); for (const Event& e : m.events) near |= e.type == EventType::Meteor && std::abs(e.pos.x - m.fighters[0].Center().x) < 170 && std::abs(e.pos.y - m.fighters[0].Center().y) < 90; view.Consume(m, m.events, 0); m.ClearEvents(); view.Update(m, 0, {240, 135}, 1.0f / 60); }
            run(.75f);
        } else run(k == 2 ? 7 : 3.4f);
        (void)x; (void)w; save(m, "evento_" + (k < static_cast<int>(std::size(events)) ? std::string(events[k]) : std::to_string(k)));
    }
    for (int kind = 1; kind < K_COUNT; ++kind) {
        Match m; MatchConfig c; c.mode = GameMode::Test; c.totalFighters = 2; c.seed = 9; m.Start(arenas[(kind + 1) % arenas.size()], c, {}); view.Begin(m, 0); m.god = true;
        const Vector2 at = m.fighters[0].Center(); const int boss = m.Spawn(kind, {at.x + 20, at.y}); bool done = false;
        for (int i = 0; i < 60 * 14 && !done; ++i) { m.Step(none, 1.0f / 60); for (const Event& e : m.events) done |= i > 240 && (kind == 1 || (e.type == EventType::Beam && e.a == boss) || (kind < 3 && e.type == EventType::Warn)); view.Consume(m, m.events, 0); m.ClearEvents(); view.Update(m, 0, {240, 135}, 1.0f / 60); }
        for (int i = 0; i < 4; ++i) view.Update(m, 0, {240, 135}, 1.0f / 60);
        save(m, "jefe_" + std::to_string(kind));
    }
    if (argc > 2) { CloseWindow(); return 0; }
    for (size_t a = 0; a < arenas.size(); ++a) {
        Match m; MatchConfig c; c.seed = 40 + static_cast<uint32_t>(a); c.skill = BotSkill::Hard;
        m.Start(arenas[a], c, {}); view.Begin(m, 0);
        for (int shot = 0; shot < 2; ++shot) {
            const int steps = shot ? 60 * 45 : 60 * 9;
            for (int i = 0; i < steps && !m.over; ++i) { m.Step(none, 1.0f / 60); view.Consume(m, m.events, 0); m.ClearEvents(); view.Update(m, 0, {240, 135}, 1.0f / 60); }
            for (int i = 0; i < 1500 && !m.over; ++i) { bool busy = m.fighters[0].alive && m.shots.size() > 4 && m.NearestEnemy(m.fighters[0].Center(), 0, 190, true) >= 0; if (busy) break; m.Step(none, 1.0f / 60); view.Consume(m, m.events, 0); m.ClearEvents(); view.Update(m, 0, {240, 135}, 1.0f / 60); }
            if (shot) { m.fighters[0].offers = {Offer{{P_Bounce, P_LaserSight, P_Revive}}}; m.fighters[0].perks[P_Bounce] = 1; for (int i = 0; i < 20; ++i) view.Update(m, 0, {240, 135}, 1.0f / 60); }
            BeginLayer(world, false); view.DrawWorld(m, 0); EndLayer(false);
            BeginLayer(ui, true); view.DrawHud(m, 0, {400, 150}, false); EndLayer(true);
            BeginTextureMode(all);
            PresentLayer(world, {0, 0, 1280, 720}, false, 1, {static_cast<float>(view.Width()), static_cast<float>(view.Height())});
            PresentLayer(ui, {0, 0, 1280, 720}, true);
            EndTextureMode();
            Image img = LoadImageFromTexture(all.texture); ImageFlipVertical(&img); ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8);
            ExportImage(img, (out + "/coliseo_" + std::to_string(a) + "_" + std::to_string(shot) + ".png").c_str()); UnloadImage(img);
        }
    }
    view.Unload(); art.Unload(); UnloadRenderTexture(world); UnloadRenderTexture(ui); UnloadRenderTexture(all); }
    CloseWindow();
}
