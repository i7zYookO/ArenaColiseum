// Records a short video of the real menus, editor and bot matches, with sound.
// Usage: ArenaTrailer out.mp4 [icon.ico]   (the window stays hidden)
#include "VideoWriter.h"
#include "app/Coliseum.h"
#include "app/GameApp.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
namespace ac::app {
using namespace royale;
struct AppRegression {  // same friend as the menu test
    static constexpr int kFps = 30, kRate = 44100, W = 1280, H = 720;
    struct Mixer {
        std::vector<float> mix;  // stereo
        std::vector<std::vector<float>> bank;
        static std::vector<float> Mono(Wave w) {
            WaveFormat(&w, kRate, 32, 1); const float* d = static_cast<float*>(w.data);
            std::vector<float> v(d, d + w.frameCount); UnloadWave(w); return v;
        }
        void Put(const std::vector<float>& s, double at, float volume, float pitch, float pan) {
            const size_t start = static_cast<size_t>(at * kRate), n = static_cast<size_t>(s.size() / pitch);
            if (s.empty()) return;
            if (mix.size() < (start + n) * 2) mix.resize((start + n) * 2);
            for (size_t i = 0; i < n; ++i) {
                const float v = s[std::min(s.size() - 1, static_cast<size_t>(i * pitch))] * volume;
                mix[(start + i) * 2] += v * std::min(1.0f, 2 * (1 - pan)); mix[(start + i) * 2 + 1] += v * std::min(1.0f, 2 * pan);
            }
        }
    };
    static void Icon(Art& art, const char* path) {
        // Several sizes of the gladiator, each stored as PNG inside the .ico.
        std::vector<std::vector<unsigned char>> pngs; const int sizes[] = {256, 64, 48, 32, 16};
        for (int s : sizes) {
            RenderTexture2D rt = LoadRenderTexture(s, s); BeginTextureMode(rt); ClearBackground(BLANK);
            const float k = s / 32.0f; DrawRectangleRounded({0, 0, 32 * k, 32 * k}, .3f, 8, {255, 170, 60, 255}); DrawRectangleRounded({1.5f * k, 1.5f * k, 29 * k, 29 * k}, .26f, 8, {52, 32, 92, 255});
            DrawTexturePro(art.Character(0, 1), {0, 0, kFrameSize, kFrameSize}, {2 * k, 1.5f * k, 28 * k, 28 * k}, {}, 0, WHITE);
            EndTextureMode(); Image img = LoadImageFromTexture(rt.texture); ImageFlipVertical(&img);
            int size = 0; unsigned char* data = ExportImageToMemory(img, ".png", &size); pngs.emplace_back(data, data + size); MemFree(data); UnloadImage(img); UnloadRenderTexture(rt);
        }
        std::ofstream out(path, std::ios::binary); auto put = [&](uint32_t v, int n) { for (int i = 0; i < n; ++i) out.put(static_cast<char>(v >> (8 * i))); };
        put(0, 2); put(1, 2); put(5, 2); uint32_t at = 6 + 16 * 5;
        for (int i = 0; i < 5; ++i) { put(sizes[i] & 255, 1); put(sizes[i] & 255, 1); put(0, 2); put(1, 2); put(32, 2); put(static_cast<uint32_t>(pngs[i].size()), 4); put(at, 4); at += static_cast<uint32_t>(pngs[i].size()); }
        for (auto& p : pngs) out.write(reinterpret_cast<const char*>(p.data()), static_cast<std::streamsize>(p.size()));
    }
    static int Main(int argc, char** argv) {
        const std::string out = argc > 1 ? argv[1] : "reports/arena.mp4";
        const auto temp = std::filesystem::temp_directory_path() / "ArenaTrailer"; std::error_code ec; std::filesystem::remove_all(temp / "ArenaColiseum", ec);
        _putenv_s("LOCALAPPDATA", temp.string().c_str());
        SetTraceLogLevel(LOG_WARNING); SetConfigFlags(FLAG_WINDOW_HIDDEN);
        GameApp app; app.Init(); SetTargetFPS(0); ClearWindowState(FLAG_VSYNC_HINT); SetMasterVolume(0);
        Coliseum& c = *app.coliseum_;
        if (argc > 2) Icon(c.art_, argv[2]);
        RenderTexture2D all = LoadRenderTexture(W, H), world = LoadRenderTexture(kViewW, kViewH), ui = LoadRenderTexture(kUiW, kUiH);
        VideoWriter video(out, W, H, kFps, kRate); if (!video.ok()) { std::cerr << "sin codificador\n"; return 1; }
        Mixer mixer; for (int i = 0; i < static_cast<int>(Snd::Count); ++i) mixer.bank.push_back(Mixer::Mono(Sfx::Render(static_cast<Snd>(i))));
        double now = 0; c.sfx_.listener = [&](Snd s, float v, float p, float pan) { mixer.Put(mixer.bank[static_cast<size_t>(s)], now, v * .5f, p, pan); };
        float fade = 0; std::vector<float> bed; float bedVolume = 0; size_t bedAt = 0; constexpr size_t kBlock = kRate / kFps;
        // Sound travels with the picture: the encoder waits for whichever falls behind.
        auto flush = [&] {
            const size_t at = static_cast<size_t>(std::lround(now * kFps)) * kBlock; if (mixer.mix.size() < (at + kBlock) * 2) mixer.mix.resize((at + kBlock) * 2);
            std::vector<int16_t> pcm(kBlock * 2);
            for (size_t i = 0; i < kBlock; ++i) { const float b = bed.empty() ? 0 : bed[bedAt++ % bed.size()] * bedVolume * (1 - fade); for (size_t s = 0; s < 2; ++s) pcm[i * 2 + s] = static_cast<int16_t>(std::tanh(mixer.mix[(at + i) * 2 + s] + b) * 32000); }
            video.Sound(pcm);
        };
        auto put = [&](const RenderTexture2D& w, const RenderTexture2D& u, const std::string& caption) {
            BeginTextureMode(all); ClearBackground(BLACK); PresentLayer(w, {0, 0, W, H}, false); PresentLayer(u, {0, 0, W, H}, true);
            if (!caption.empty()) { const float tw = TextWidth(caption.c_str(), 30); DrawRectangleRec({W / 2 - tw / 2 - 24, 540, tw + 48, 50}, {20, 12, 40, 225}); DrawRectangleRec({W / 2 - tw / 2 - 24, 587, tw + 48, 3}, ink::Gold); Text(caption.c_str(), W / 2, 549, 30, WHITE, Align::Center); }
            if (fade > 0) DrawRectangle(0, 0, W, H, ColorAlpha(BLACK, fade));
            EndTextureMode();
            Image img = LoadImageFromTexture(all.texture); ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8); video.Frame(static_cast<uint8_t*>(img.data), true); UnloadImage(img); flush(); now += 1.0 / kFps;
        };
        // Menus: the pointer glides to each place and clicks.
        Vector2 mouse{420, 120}; std::string caption;
        auto step = [&](bool click) { Coliseum::Pointer p{mouse, click, click}; c.Frame(1.0f / 60, &p); p.pressed = p.down = false; c.Frame(1.0f / 60, &p); put(c.world_, c.canvas_, caption); };
        auto wait = [&](float s) { for (int i = 0; i < static_cast<int>(s * kFps); ++i) { fade = std::max(0.0f, fade - .1f); step(false); } };
        auto click = [&](float x, float y, float after) { const Vector2 from = mouse; for (int i = 1; i <= 12; ++i) { const float t = i / 12.0f, e = t * t * (3 - 2 * t); mouse = {from.x + (x - from.x) * e, from.y + (y - from.y) * e}; step(false); } step(true); wait(after); };
        const std::vector<float> song = Mixer::Mono(LoadWave("media/sfx/MenuSong.mp3")); bed = song; bedVolume = .28f; fade = 1; wait(1.6f);
        click(90, 236, .4f); caption = "16 personajes"; for (int x : {5, 1, 3}) click(268.f + 47 * x, 175, .5f); click(400, 256, .3f); caption.clear(); click(570, 309, .3f);
        click(140, 155, .4f); caption = "10 arenas, y las que tú hagas"; wait(.8f); click(573, 28, 1.2f); caption.clear(); click(50, 25, .3f);
        // Matches: replay the liveliest seconds of a few arenas.
        std::array<FighterInput, kMaxFighters> none{};
        const auto arenas = BuildArenas(); const int order[] = {6, 9, 7, 8, 3};
        for (int a : order) {
            const float length = 8; float bestScore = -1; uint32_t bestSeed = 1; size_t bestMark = 0;
            auto start = [&](Match& m, uint32_t seed) { MatchConfig k; k.seed = seed * 31 + a; k.skill = BotSkill::Hard; m.Start(arenas[a], k, {}); m.fighters[0].character = static_cast<uint8_t>((a * 5 + 3) % kCharacterCount); };
            for (uint32_t seed = 1; seed <= 4; ++seed) {
                Match m; start(m, seed); std::vector<float> score;
                for (int i = 0; i < 60 * 110 && !m.over && m.fighters[0].alive; ++i) {
                    if (i % 120 == 0) score.push_back(0);
                    m.Step(none, 1.0f / 60);
                    for (const Event& e : m.events) { const float d = std::hypot(e.pos.x - m.fighters[0].Center().x, e.pos.y - m.fighters[0].Center().y); if (d < 230) score.back() += e.type == EventType::Kill ? 12 : e.type == EventType::ComboUnlocked ? 8 : e.type == EventType::Blast ? 2 : e.type == EventType::Hit ? 1 : e.type == EventType::ChestOpen ? 4 : 0; }
                    m.ClearEvents();
                }
                for (size_t i = 2; i + 6 < score.size(); ++i) { float s = 0; for (size_t j = i; j < i + 4; ++j) s += std::min(30.0f, score[j]); if (s > bestScore) { bestScore = s; bestSeed = seed; bestMark = i - 1; } }
            }
            Match m; start(m, bestSeed); for (size_t i = 0; i < bestMark * 120; ++i) { m.Step(none, 1.0f / 60); m.ClearEvents(); }
            View view(c.art_, c.sfx_); view.Begin(m, 0); bed = Mixer::Mono(Sfx::RenderAmbient(static_cast<int>(arenas[a].theme))); bedVolume = .35f; bedAt = 0;
            auto aim = [&] { const Fighter& f = m.fighters[0]; const float l = std::max(1.0f, std::hypot(f.aim.x, f.aim.y)); return Vector2{240 + f.aim.x / l * 70, 135 + f.aim.y / l * 70}; };
            auto listener = c.sfx_.listener; c.sfx_.listener = nullptr;
            auto sim = [&] { m.Step(none, 1.0f / 60); view.Consume(m, m.events, 0); m.ClearEvents(); view.Update(m, 0, aim(), 1.0f / 60); };
            for (int i = 0; i < 118; ++i) sim();
            c.sfx_.listener = listener;
            const int frames = static_cast<int>(length * kFps);
            for (int i = 0; i < frames; ++i) {
                sim(); sim(); fade = std::max({0.0f, 1 - i / 6.0f, 1 - (frames - i) / 6.0f});
                const Vector2 at = aim();
                BeginLayer(world, false); view.DrawWorld(m, 0); EndLayer(false); BeginLayer(ui, true); view.DrawHud(m, 0, {at.x * kUiW / kViewW, at.y * kUiH / kViewH}, false); EndLayer(true);
                put(world, ui, i < 70 ? arenas[a].map.name : "");
            }
            std::cout << arenas[a].map.name << " puntaje " << bestScore << '\n';
        }
        // Editor.
        fade = 1; bed = song; bedVolume = .28f; c.Go(Coliseum::Page::Modes); mouse = {300, 200}; wait(.4f); click(515, 278, .3f); caption = "Editor de arenas"; wait(.4f);
        click(451, 16, .8f); click(43, 147, .1f); click(43, 223, .1f); click(43, 223, .1f); click(260, 170, .3f); click(300, 100, .3f); click(451, 16, .8f); click(331, 16, .4f); click(597, 16, 2.5f); caption.clear();
        for (int i = 0; i < 12; ++i) { fade = i / 11.0f; step(false); }
        const bool ok = video.Finish(); std::cout << (ok ? "video " : "FALLO video ") << now << " s\n";
        if (ok) {  // contact sheet from the encoded file
            int w = 0, h = 0; double peak = 0; auto shots = ReadVideo(out, 2.6, w, h, peak); const int columns = 5, sw = 400, sh = 225;
            Image sheet = GenImageColor(columns * sw, static_cast<int>((shots.size() + columns - 1) / columns) * sh, BLACK);
            for (size_t i = 0; i < shots.size(); ++i) { Image one{shots[i].data(), w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8}; ImageDraw(&sheet, one, {0, 0, static_cast<float>(w), static_cast<float>(h)}, {static_cast<float>(i % columns * sw), static_cast<float>(i / columns * sh), sw, sh}, WHITE); }
            ExportImage(sheet, "reports/arena_video.png"); UnloadImage(sheet); std::cout << shots.size() << " cuadros leidos, " << w << "x" << h << ", sonido maximo " << peak << "\n";
        }
        c.sfx_.listener = nullptr; app.Shutdown(); return ok ? 0 : 1;
    }
};
}
int main(int argc, char** argv) { return ac::app::AppRegression::Main(argc, argv); }
