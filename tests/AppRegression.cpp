// Drives the real application (hidden window): menus by clicking, a whole
// offline match, an online lobby with a second player, and the classic modes.
#include "app/Coliseum.h"
#include "app/GameApp.h"
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <thread>
namespace ac::app {
struct AppRegression {
    using Page = Coliseum::Page;
    static void Require(bool yes, const std::string& message) { if (!yes) throw std::runtime_error(message); }
    static void Save(RenderTexture2D rt, const std::string& name) {
        Image img = LoadImageFromTexture(rt.texture); ImageFlipVertical(&img); ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8);
        const bool ok = ExportImage(img, ("reports/screenshots/" + name + ".png").c_str()); UnloadImage(img);
        Require(ok, "screenshot export failed");
    }
    static void Run(GameApp& app) {
        Coliseum& c = *app.coliseum_;
        RenderTexture2D all = LoadRenderTexture(1280, 720);
        Vector2 mouse{620, 200};
        auto frames = [&](int n, float dt = 1.0f / 60) { const Coliseum::Pointer p{mouse, false, false}; for (int i = 0; i < n; ++i) c.Frame(dt, &p); };
        auto click = [&](float x, float y) { mouse = {x, y}; frames(8); const Coliseum::Pointer p{mouse, true, true}; const auto a = c.Frame(1.0f / 60, &p); frames(12); return a; };
        auto shot = [&](const std::string& name) {
            frames(14);
            BeginTextureMode(all); royale::PresentLayer(c.world_, {0, 0, 1280, 720}, false); royale::PresentLayer(c.canvas_, {0, 0, 1280, 720}, true); EndTextureMode();
            Save(all, name);
        };

        std::string host; uint16_t port = 0;
        struct Case { const char* text; bool ok; const char* host; int port; };
        for (const Case& t : {Case{"192.168.1.25", true, "192.168.1.25", 7777}, Case{"100.102.73.29:7777", true, "100.102.73.29", 7777}, Case{"147.185.221.20:42001", true, "147.185.221.20", 42001}, Case{"sala.ejemplo-1.net:12345", true, "sala.ejemplo-1.net", 12345},
                 Case{"255.255.255.255:65535", true, "255.255.255.255", 65535}, Case{"192.168.1.25:0", false, "", 0}, Case{"192.168.1.25:65536", false, "", 0}, Case{"192.168.1.25:abc", false, "", 0}, Case{"192.168.1.25:", false, "", 0},
                 Case{":7777", false, "", 0}, Case{"192.168.1", false, "", 0}, Case{"192.168.1.256", false, "", 0}, Case{"192.168..5", false, "", 0}, Case{"", false, "", 0}, Case{"dos palabras", false, "", 0}, Case{"1.2.3.4:5:6", false, "", 0}}) {
            Require(ParseEndpoint(t.text, host, port) == t.ok, std::string("direccion: ") + t.text);
            if (t.ok) Require(host == t.host && port == t.port, std::string("partes de la direccion: ") + t.text);
        }

        shot("menu_inicio");
        click(140, 155); Require(c.page_ == Page::Setup, "Jugar abre la eleccion de arena"); frames(10);
        click(320, 100); Require(c.profile_.arena == 1, "elegir la segunda arena"); click(70, 312); Require(c.profile_.skill == 0, "dificultad"); click(150, 312); shot("menu_jugar");
        click(50, 25); Require(c.page_ == Page::Home, "volver al inicio");
        click(90, 236); Require(c.page_ == Page::Character, "personaje"); click(480, 175); Require(c.profile_.me.character == 6, "elegir personaje"); click(400, 256); Require(c.profile_.me.color == 3, "elegir color"); shot("menu_personaje");
        click(570, 309); Require(c.page_ == Page::Home, "listo");
        click(190, 236); Require(c.page_ == Page::Arsenal, "arsenal"); mouse = {300, 230}; shot("menu_armas"); click(320, 58); mouse = {150, 230}; shot("menu_mejoras"); click(420, 58); shot("menu_combos"); click(50, 25);
        click(90, 268); Require(c.page_ == Page::Modes, "mas modos"); shot("menu_modos");
        Require(click(515, 278) == Coliseum::Action::Editor, "abrir editor"); click(50, 25);
        click(190, 268); Require(c.page_ == Page::Options, "opciones"); click(80, 112); Require(app.settings_.music < .25f, "deslizador de musica"); shot("menu_opciones"); click(50, 25);
        Profile saved; saved.Load(); Require(saved.me.character == 6 && saved.me.color == 3, "el perfil se guarda");

        // A whole offline match started from the menu.
        click(140, 155); click(520, 312); Require(c.page_ == Page::Playing && c.session_.playing(), "A pelear inicia la partida");
        mouse = {420, 170}; frames(60 * 6); shot("juego");
        c.paused_ = true; const float t = c.session_.match.time; shot("juego_pausa"); Require(c.session_.match.time == t, "la pausa detiene la partida"); click(320, 122); Require(!c.paused_, "seguir");
        for (int i = 0; i < 60 * 260 && !c.session_.match.over; i += 60) frames(60);
        Require(c.session_.match.over, "la partida termina"); frames(200); shot("juego_resultados");
        Require(c.profile_.matches == 1, "la partida cuenta en el perfil");
        click(300, 328); Require(c.page_ == Page::Playing && !c.session_.match.over && c.session_.match.time < 2, "otra partida"); frames(30);
        c.paused_ = true; click(320, 298); Require(c.page_ == Page::Home && !c.session_.playing(), "salir de la partida");

        // Online: this app hosts and a second player joins over UDP.
        click(140, 197); Require(c.page_ == Page::Online, "en linea"); shot("menu_en_linea");
        c.address_ = "192.168.1.25:0"; click(465, 188); Require(!c.session_.Online() && !c.notice_.empty(), "direccion mala explicada");
        Require(c.session_.Open(c.profile_.me, 0), "abrir sala: " + c.session_.error()); frames(5); Require(c.page_ == Page::Lobby, "la sala se abre");
        royale::Session guest(c.arenas_); guest.Join("127.0.0.1", c.session_.host()->GetPort(), {"Laptop", 4, 1});
        auto together = [&](int n) { for (int i = 0; i < n; ++i) { guest.Poll(); guest.Update({}, 1.0f / 60); guest.events.clear(); frames(1); std::this_thread::sleep_for(std::chrono::milliseconds(1)); } };
        for (int i = 0; i < 300 && std::string(c.session_.Lobby().names[1]) != "Laptop"; ++i) together(1);
        Require(std::string(c.session_.Lobby().names[1]) == "Laptop", "la segunda persona entra"); guest.Chat("¡Ya entré!"); together(80); shot("sala");
        click(604, 96); together(20); Require(guest.Lobby().arena == c.profile_.arena, "la arena elegida llega a la otra PC");
        click(523, 326); together(60); Require(c.page_ == Page::Playing && guest.playing() && guest.snapshotsSeen > 5, "la partida en linea empieza en los dos"); shot("juego_en_linea");
        c.paused_ = true; click(320, 298); together(40); Require(c.page_ == Page::Lobby && !guest.playing() && guest.InLobby(), "todos vuelven a la sala");
        c.session_.Leave(); frames(3); c.Go(Page::Home); guest.Leave();

        // Classic modes.
        auto capture = [&](Scene scene, const std::string& name) { app.scene_ = scene; app.sceneTransitionT_ = 0; app.hasRenderedFrame_ = false; app.Render(); Save(app.rt_, name); };
        for (float scale : {.75f, 1.0f, 1.15f}) { app.settings_.uiScale = scale; app.ApplySettings(); app.gameMode_ = GameMode::Arena; app.selectedMap_ = 0; app.ResetRun(); capture(Scene::Playing, "clasico_" + std::to_string(static_cast<int>(scale * 100))); }
        app.settings_.uiScale = 1; app.ApplySettings();
        app.OpenClassic(Coliseum::Action::ClassicArena); Require(app.scene_ == Scene::MenuMap, "arena clasica"); capture(Scene::MenuMap, "clasico_mapas");
        app.mapPickerOpen_ = true; capture(Scene::MenuMap, "clasico_importar"); app.mapPickerOpen_ = false;
        app.scene_ = Scene::MenuMap; app.UpdateMenu(.016f, {{278, 163}, true, false}); Require(app.scene_ == Scene::MenuDifficulty, "siguiente"); capture(Scene::MenuDifficulty, "clasico_dificultad");
        app.scene_ = Scene::MenuMap; app.UpdateMenu(.016f, {{40, 163}, true, false}); Require(app.scene_ == Scene::Home, "atras vuelve al inicio");
        app.OpenClassic(Coliseum::Action::Endless); Require(app.scene_ == Scene::MenuDifficulty && app.gameMode_ == GameMode::Endless, "sin fin");
        app.ResetRun(); world::UpdateEndless(app.currentMap_, app.endlessState_, 1500); app.cam_.target = {950, 150}; capture(Scene::Playing, "clasico_sin_fin");
        app.editorDialogOpen_ = true; capture(Scene::Editor, "editor"); app.editorDialogOpen_ = false;

        // Classic combat: a bot bullet hurts, and killing every bot wins.
        app.gameMode_ = GameMode::Arena; app.ResetRun(); app.sceneTransitionT_ = 0; app.bots_.clear(); app.pickups_.clear();
        app.currentMap_.rows.assign(20, std::string(40, '.')); for (int x = 0; x < 40; ++x) app.currentMap_.rows[14][x] = '#';
        ent::Actor rival{}; rival.pos = {620, 210}; rival.size = {12, 14}; rival.hp = 100; rival.shootCd = 1000; app.bots_.push_back(rival);
        app.player_.pos = {100, 100}; app.player_.hp = 100; app.optionsOpen_ = true;
        ent::Projectile p{}; p.pos = {80, 107}; p.vel = {900, 0}; p.radius = 1; p.damage = 30; p.fromPlayer = false; p.ownerSlot = -1; p.life = 2; app.projectiles_.push_back(p);
        app.UpdatePlaying(.04f, {{200, 107}, false, false}); Require(app.player_.hp == 70, "una bala de bot quita vida"); Require(app.scene_ == Scene::Playing, "sigue la partida");
        app.bots_[0].alive = false; app.UpdatePlaying(.016f, {{200, 107}, false, false}); Require(app.scene_ == Scene::GameOver, "sin bots se gana"); app.optionsOpen_ = false;
        UnloadRenderTexture(all);
    }
    static int Main() {
        // Isolate the profile and cosmetics from the player's own.
        const auto temp = std::filesystem::temp_directory_path() / "ArenaAppRegression";
        std::error_code ec; std::filesystem::remove(temp / "ArenaColiseum" / "perfil.txt", ec); std::filesystem::remove(temp / "ArenaColiseum" / "settings.txt", ec);
#ifdef _WIN32
        _putenv_s("LOCALAPPDATA", temp.string().c_str());
#endif
        SetTraceLogLevel(LOG_WARNING); SetConfigFlags(FLAG_WINDOW_HIDDEN);
        std::filesystem::create_directories("reports/screenshots");
        GameApp app; app.Init(); SetTargetFPS(0); ClearWindowState(FLAG_VSYNC_HINT); SetMasterVolume(0);
        int result = 0;
        try { Run(app); std::cout << "OK: direcciones, menus, partida completa, sala en linea y modos clasicos\n"; }
        catch (const std::exception& e) { std::cerr << "FALLO: " << e.what() << '\n'; result = 1; }
        app.Shutdown();
        return result;
    }
};
}
int main() { return ac::app::AppRegression::Main(); }
