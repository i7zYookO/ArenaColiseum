// Drives the real application (hidden window): menus by clicking, a whole
// offline match, an online lobby with a second player, and the classic modes.
#include "server/Server.h"
#include "royale/Lang.h"
#include "app/Coliseum.h"
#include "app/GameApp.h"
#include "raymath.h"
#include "external/glad.h"
#include <chrono>
#include <cstdlib>
#include <cstring>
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
    // The same game on a phone: fingers instead of mouse and keyboard.
    static void Phone(GameApp& app) {
        Coliseum& c = *app.coliseum_; c.touch_ = true; c.session_.useRooms = c.session_.intro = false; c.pad_.Reset();
        ClearWindowState(FLAG_BORDERLESS_WINDOWED_MODE); SetWindowSize(1200, 540); PollInputEvents();
        const float width = c.PadWidth(), side = (width - 640) * .5f; std::vector<Finger> fingers;
        Require(std::fabs(width - 800) < 2, "pantalla larga de celular: " + std::to_string(width));
        auto frames = [&](int n) { for (int i = 0; i < n; ++i) c.Frame(1.0f / 60, nullptr, &fingers); };
        auto tap = [&](float x, float y) { fingers = {{7, {x + side, y}}}; frames(2); fingers.clear(); frames(12); };
        auto at = [&](int control, float dx = 0, float dy = 0) { const Vector2 p = c.pad_.Center(control, width); return Vector2{p.x + dx, p.y + dy}; };
        auto shot = [&](const std::string& name) { frames(3); Image img = LoadImageFromScreen(); ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8); const bool ok = ExportImage(img, ("reports/screenshots/" + name + ".png").c_str()); UnloadImage(img); Require(ok, "captura " + name); };
        c.Go(Coliseum::Page::Home); frames(20); shot("celular_inicio");
        tap(140, 155); shot("celular_tres_modos"); tap(520, 304); Require(c.page_ == Page::Custom, "tocar Custom"); c.address_.clear();
        tap(465, 141); Require(c.ui_.Typing(), "tocar el campo abre el teclado");
        for (char k : std::string("k7qm-3xta")) { const char* rows[4] = {"1234567890", "qwertyuiop", "asdfghjkl", " zxcvbnm-"}; for (int r = 0; r < 4; ++r) if (const char* p = std::strchr(rows[r], k)) tap(50 + (p - rows[r]) * 60.0f, 230 + r * 28.0f); }
        shot("celular_teclado"); Require(c.address_ == "K7QM-3XTA", "escribir el codigo: " + c.address_);
        tap(590, 314); Require(c.address_ == "K7QM-3XT", "borrar"); tap(560, 342); Require(!c.ui_.Typing(), "listo cierra el teclado"); tap(50, 25); tap(50, 25);

        // The editor of the controls: move, resize, left-handed, restore.
        tap(90, 268); Require(c.hud_, "abrir el editor de controles");
        const Vector2 from = at(TouchPad::Jump); fingers = {{3, from}}; frames(2); fingers = {{3, {from.x - 60, from.y - 40}}}; frames(2); fingers.clear(); frames(2);
        Require(std::fabs(at(TouchPad::Jump).x - from.x + 60) < 1 && std::fabs(at(TouchPad::Jump).y - from.y + 40) < 1 && c.pad_.selected == TouchPad::Jump, "arrastrar un control");
        tap(390, 148); Require(c.pad_.places[TouchPad::Jump].size > 1.3f, "cambiar el tamaño"); shot("celular_editor");
        TouchPad copy = c.pad_; tap(395, 196); Require(c.pad_.lefty && at(TouchPad::Move).x > width * .5f, "zurdo"); tap(395, 196); tap(370, 260); Require(!c.hud_, "listo");
        TouchPad saved; saved.Load(); Require(std::fabs(saved.places[TouchPad::Jump].size - copy.places[TouchPad::Jump].size) < .01f && std::fabs(saved.places[TouchPad::Jump].x - copy.places[TouchPad::Jump].x) < 1, "los controles se guardan");
        tap(90, 268); tap(260, 260); tap(370, 260); Require(c.pad_.places[TouchPad::Jump].size == 1, "restaurar");

        // A match with both thumbs at once.
        c.profile_.mode = 0; c.profile_.arena = 0; tap(140, 155); tap(120, 304); tap(471, 117); tap(520, 312); Require(c.page_ == Page::Playing, "empezar una partida"); frames(30);
        royale::Match& m = c.session_.match; royale::Fighter& f = m.fighters[0]; const float x0 = f.Center().x; const int ammo = f.ammo[f.hand];
        fingers = {{1, at(TouchPad::Move)}, {2, at(TouchPad::Aim)}}; frames(2); fingers = {{1, at(TouchPad::Move, 40)}, {2, at(TouchPad::Aim, 25, -30)}}; frames(24);
        Require(c.now_.move.x == 1 && c.now_.fire && c.now_.aim.y < -.5f, "los dos joysticks a la vez"); Require(std::fabs(f.Center().x - x0) > 6, "caminar"); Require(f.ammo[f.hand] < ammo || f.reloadTime > 0, "disparar"); shot("celular_juego");
        fingers = {{2, at(TouchPad::Aim, 12)}}; frames(4); Require(c.now_.aiming && !c.now_.fire && c.now_.move.x == 0, "apuntar sin disparar");
        fingers = {{4, at(TouchPad::Jump)}, {5, at(TouchPad::Shield)}}; frames(3); Require(c.now_.jump && c.now_.shield, "saltar y escudo"); fingers.clear(); frames(40);
        const int hand = f.hand; const auto keep = f.weapons; if (f.weapons[1] < 0) { f.weapons[1] = 3; f.ammo[1] = 5; }
        tap(at(TouchPad::Weapon).x - side, at(TouchPad::Weapon).y); Require(f.hand != hand || !f.alive, "tocar el arma la cambia"); f.weapons = keep; f.hand = 0;
        if (f.alive && f.offers.empty()) m.MakeOffer(0, 0);
        frames(30); shot("celular_mejoras"); const size_t offers = f.offers.size(); tap(320, 270); frames(3); Require(f.offers.size() + 1 == offers, "elegir una mejora con el dedo");
        // Several things on the floor: a list, and a touch takes that one.
        const auto before = f.weapons; m.god = true; f.offers.clear(); m.chests.clear(); for (auto& e : m.fighters) if (&e != &f && e.active && Vector2Distance(e.Center(), f.Center()) < 400) { for (const auto& o : m.fighters) if (o.active && Vector2Distance(o.Center(), f.Center()) > 700) { e.body.pos = o.body.pos; break; } }
        m.drops.clear(); const Vector2 here = f.Center(); { uint16_t id = 60000; for (int k : {5, 9, 14, static_cast<int>(royale::Drop::OfItem(2))}) m.drops.push_back({++id, static_cast<int16_t>(k), 5, 5, here, {}, 0}); }
        frames(40); Require(c.view_.Around(m, 0).size() == 4 && c.context_.cards.size() == 4, "la lista del suelo"); shot("celular_lista");
        { const Rectangle row = c.view_.Row(2); tap(row.x + 60, row.y + 12); Require(f.weapons[0] == 14 || f.weapons[1] == 14, "tocar la lista toma esa arma"); Require(m.drops.size() >= 3, "y solo esa"); }
        c.view_.Choose(m, 1); const uint16_t marked = c.view_.ChosenId(m, 0); c.Take(-1); frames(3); Require(std::none_of(m.drops.begin(), m.drops.end(), [&](const royale::Drop& d) { return d.id == marked; }), "tomar lo marcado"); f.weapons = before; f.hand = 0;
        tap(at(TouchPad::Pause).x - side, at(TouchPad::Pause).y); Require(c.paused_, "pausa"); shot("celular_pausa"); tap(320, 280); Require(c.hud_, "acomodar desde la pausa"); tap(370, 260); Require(!c.hud_ && c.paused_, std::string("vuelve a la pausa ") + (c.hud_ ? "hud " : "") + (c.paused_ ? "pausa" : "")); tap(320, 122); Require(!c.paused_, "seguir");
        c.paused_ = true; tap(320, 306); Require(c.page_ == Page::Home, "salir");
        tap(190, 268); shot("celular_opciones"); tap(50, 25);
        c.profile_.mode = 1; tap(140, 155); tap(120, 304); tap(78, 270); tap(520, 312); frames(20); tap(at(TouchPad::Panel).x - side, at(TouchPad::Panel).y); Require(c.panel_, "abrir las armas de Deathmatch"); shot("celular_armas"); c.panel_ = false; c.paused_ = true; tap(320, 306);
        c.profile_.mode = 0; c.touch_ = false; c.view_.touch = false; c.view_.healthAt = {8, 314}; c.view_.weaponAt = {460, 314}; c.now_ = {}; c.context_ = {}; c.ui_.touch = false;
    }
    static void Run(GameApp& app) {
        Coliseum& c = *app.coliseum_; c.session_.intro = false;  // News looks at the entrance
        RenderTexture2D all = LoadRenderTexture(1280, 720);
        Vector2 mouse{620, 200};
        auto frames = [&](int n, float dt = 1.0f / 60) { const Coliseum::Pointer p{mouse, false, false}; for (int i = 0; i < n; ++i) c.Frame(dt, &p); };
        auto click = [&](float x, float y) { mouse = {x, y}; frames(8); const Coliseum::Pointer p{mouse, true, true}; const auto a = c.Frame(1.0f / 60, &p); frames(12); return a; };
        auto shot = [&](const std::string& name) {
            frames(14);
            BeginTextureMode(all); royale::PresentLayer(c.world_, {0, 0, 1280, 720}, false, 1, c.page_ == Page::Playing ? Vector2{static_cast<float>(c.view_.Width()), static_cast<float>(c.view_.Height())} : Vector2{480, 270}); royale::PresentLayer(c.canvas_, {0, 0, 1280, 720}, true); EndTextureMode();
            Save(all, name);
        };

        for (const auto& [typed, shown] : {std::pair<const char*, const char*>{"k7qm3xta", "K7QM-3XTA"}, {"K7QM", "K7QM"}, {"k7qm3", "K7QM-3"}, {"K7QM-", "K7QM"}, {"100.64.0.1:7777", "100.64.0.1:7777"}, {"", ""}}) Require(royale::TidyCode(typed) == shown, std::string("guion automatico: ") + typed);
        std::string host; uint16_t port = 0;
        struct Case { const char* text; bool ok; const char* host; int port; };
        for (const Case& t : {Case{"192.168.1.25", true, "192.168.1.25", 7777}, Case{"100.101.102.103:7777", true, "100.101.102.103", 7777}, Case{"147.185.221.20:42001", true, "147.185.221.20", 42001}, Case{"sala.ejemplo-1.net:12345", true, "sala.ejemplo-1.net", 12345},
                 Case{"255.255.255.255:65535", true, "255.255.255.255", 65535}, Case{"192.168.1.25:0", false, "", 0}, Case{"192.168.1.25:65536", false, "", 0}, Case{"192.168.1.25:abc", false, "", 0}, Case{"192.168.1.25:", false, "", 0},
                 Case{":7777", false, "", 0}, Case{"192.168.1", false, "", 0}, Case{"192.168.1.256", false, "", 0}, Case{"192.168..5", false, "", 0}, Case{"", false, "", 0}, Case{"dos palabras", false, "", 0}, Case{"1.2.3.4:5:6", false, "", 0}}) {
            Require(ParseEndpoint(t.text, host, port) == t.ok, std::string("direccion: ") + t.text);
            if (t.ok) Require(host == t.host && port == t.port, std::string("partes de la direccion: ") + t.text);
        }

        // Every pose of a few characters, to look at how they move.
        BeginTextureMode(all); ClearBackground({96, 92, 130, 255});
        constexpr int cast[] = {0, 5, 8, 12, 13, royale::kBasePart};
        for (int r = 0; r < 6; ++r) for (int f = 0; f < royale::PoseCount; ++f) c.art_.DrawCharacter(royale::Outfit::Set(cast[r]), r, f, {42 + f * 80.0f, 118 + r * 118.0f}, false, WHITE, 3.6f);
        EndTextureMode(); Save(all, "personajes");
        shot("menu_inicio");
        app.updater_.state = UpdateService::State::Outdated; app.updater_.detail = "99.0.0"; frames(30); Require(c.updateT_ > 4, "la version nueva avisa sola"); shot("menu_version_nueva");
        click(398, 218); Require(c.updateT_ < 0 && c.page_ == Page::Home, "actualizar despues"); frames(30); Require(c.updateT_ < 0, "el aviso no insiste"); app.updater_.state = UpdateService::State::Current;
        click(140, 155); Require(c.page_ == Page::Play, "Jugar abre los tres modos"); shot("menu_tres_modos"); click(320, 304); Require(c.page_ == Page::Online, "online en construccion"); shot("menu_online"); click(50, 25); click(120, 304); Require(c.page_ == Page::Setup, "Offline abre la eleccion de arena"); frames(50); shot("menu_elige_modo"); click(169, 117); shot("menu_ranked_mapa"); click(50, 25); click(471, 117); Require(c.profile_.mode == 0 && c.Choices(royale::GameMode::Chaos).size() == 1, "en Chaos nadie elige el mapa"); shot("menu_chaos_mapa"); click(50, 25); click(78, 270);
        click(120, 100); Require(c.profile_.mode == 1 && c.profile_.arena == royale::kAnyArena, "elegir aleatorio"); click(320, 100); Require(c.profile_.arena == 0, "la primera arena"); click(520, 100); Require(c.profile_.arena == 1, "elegir la segunda arena");
        click(50, 25); click(441, 270); Require(c.profile_.mode == static_cast<int>(royale::GameMode::Duel) && c.Choices(royale::GameMode::Duel).size() == 6, "los duelos tienen sus arenas"); frames(40); shot("menu_uno_contra_uno"); click(320, 200); Require(c.profile_.tiny == 24 && c.profile_.arena == 1, "cada tipo recuerda la suya"); click(50, 25); click(78, 270); click(70, 312); Require(c.profile_.skill == 0, "dificultad"); click(150, 312); shot("menu_jugar");
        click(50, 25); click(50, 25); click(50, 25); Require(c.page_ == Page::Home, "volver al inicio");
        click(90, 236); Require(c.page_ == Page::Character, "personaje");         Require(c.profile_.me.outfit == royale::Outfit{} && c.profile_.coins == 250, "todos empiezan con el cuerpo basico"); shot("menu_ropero");
        click(596, 100); Require(c.trial_.head == 6 && c.profile_.me.outfit.head == royale::kBasePart, "probarse algo que no es tuyo"); click(127, 287); Require(c.profile_.me.outfit.head == 6 && c.profile_.coins == 90, "comprar con monedas");
        click(334, 62); click(596, 100); shot("menu_ropero_compra"); click(127, 287); Require(c.profile_.me.outfit.chest == royale::kBasePart && c.profile_.coins == 90, "sin monedas no se compra");
        click(454, 62); shot("menu_ropero_espalda"); click(514, 62); click(400, 100); shot("menu_ropero_estela"); click(274, 62); click(523, 241); shot("menu_ropero_2"); click(523, 241); shot("menu_ropero_3"); Require(c.trial_ == c.profile_.me.outfit, "lo que no compraste se quita");
        c.profile_.studio = true; click(584, 62); Require(c.page_ == Page::Draw && static_cast<int>(c.sheet_.size()) == royale::kSpriteLetters, "creador de sprites"); const std::string blank = c.sheet_;
        click(480, 97); const char ink = c.ink_; Require(ink != 'A', "elegir tinta"); click(126, 72); Require(c.sheet_[0] == ink && c.sheet_[13] == ink, "el lapiz pinta en espejo"); shot("menu_dibujo"); click(58, 152); Require(c.sheet_ == blank, "deshacer el dibujo");
        click(126, 72); click(514, 299); Require(c.page_ == Page::Character && c.profile_.me.outfit.head == royale::kOwnPart && c.profile_.me.outfit.sprite == c.sheet_, "usar el dibujo");
        click(403, 277); Require(c.profile_.me.color == 3, "elegir color"); shot("menu_personaje");
        click(574, 318); Require(c.page_ == Page::Home, "listo");
        click(190, 236); Require(c.page_ == Page::Arsenal, "arsenal"); mouse = {300, 230}; shot("menu_armas"); click(70, 125); mouse = {300, 100}; shot("menu_armas_tipo"); click(170, 58); mouse = {220, 230}; shot("menu_mejoras"); click(270, 58); mouse = {160, 100}; shot("menu_extras"); click(370, 58); mouse = {215, 100}; shot("menu_jefes"); click(470, 58); mouse = {200, 160}; shot("menu_eventos"); click(570, 58); shot("menu_combos"); click(50, 25);
        click(90, 268); Require(c.page_ == Page::Modes, "mas modos"); shot("menu_modos");
        Require(click(120, 320) == Coliseum::Action::ClassicEditor, "abrir editor clasico");
        // Arena editor: paint, undo, save, play and come back.
        click(515, 278); Require(c.page_ == Page::Editor && c.editor_.problem_.empty(), "abrir editor"); shot("editor_nuevo");
        ArenaEditor& ed = c.editor_; const auto before = ed.arena.map.rows;
        click(300, 60); Require(ed.arena.map.rows != before && ed.dirty_, "pintar un bloque");
        { const auto& row = ed.arena.map.rows; bool same = true; for (const auto& r : row) for (size_t x = 0; x < r.size(); ++x) same &= r[x] == r[r.size() - 1 - x]; Require(same, "el espejo pinta los dos lados"); }
        click(43, 321); Require(ed.arena.map.rows == before, "deshacer"); click(43, 343); Require(ed.arena.map.rows != before, "rehacer");
        click(43, 223); click(43, 223); mouse = {360, 210}; shot("editor_pieza"); click(43, 147);
        click(331, 16); click(331, 16); click(331, 16); click(331, 16); click(331, 16); click(331, 16); Require(ed.arena.theme == royale::Theme::Haunted, "cambiar el tema");
        click(379, 16); Require(ed.open_, "ventana abrir"); shot("editor_abrir"); click(320, 328); Require(!ed.open_, "cerrar ventana");
        ed.arena.map.name = "Ñandú: la torre?"; click(521, 16); Require(!ed.dirty_ && c.arenas_.size() == royale::kArenaCount + 1 && c.arenas_.back().map.name == "Ñandú: la torre?", "guardar la arena: " + ed.message_);
        click(597, 16); Require(c.page_ == Page::Playing && c.session_.match.map.name == "Ñandú: la torre?", "probar la arena"); frames(120); shot("editor_probar");
        c.paused_ = true; click(320, 306); Require(c.page_ == Page::Editor && !c.session_.playing() && c.profile_.matches == 0, "volver al editor"); click(37, 16); Require(c.page_ == Page::Modes, "salir del editor"); click(50, 25);
        click(140, 155); click(120, 304); click(78, 270); click(605, 56); frames(10); Require(c.setupPage_ == 1, "segunda hoja de arenas"); shot("menu_jugar_2"); click(605, 56); shot("menu_jugar_3"); click(605, 56); shot("menu_jugar_4"); click(320, 210); Require(c.profile_.arena == royale::kArenaCount, "elegir mi arena"); click(513, 56); click(513, 56); click(513, 56); click(320, 100); Require(c.profile_.arena == 0, "volver a la primera"); click(520, 100); click(50, 25); click(50, 25); click(50, 25);
        click(190, 268); Require(c.page_ == Page::Options, "opciones"); click(60, 112); Require(app.settings_.music < .25f, "deslizador de musica"); shot("menu_opciones"); click(50, 25);
        Profile saved; saved.Load(); Require(saved.me.outfit == c.profile_.me.outfit && saved.me.color == 3 && saved.coins == 90 && saved.Owns(SlotHead, 6) && !saved.Owns(SlotChest, 6), "el perfil se guarda");

        // A whole offline match started from the menu.
        click(140, 155); click(120, 304); click(471, 117); click(520, 312); Require(c.page_ == Page::Playing && c.session_.playing(), "A pelear inicia la partida");
        mouse = {420, 170}; frames(60 * 6); shot("juego");
        c.paused_ = true; const float t = c.session_.match.time; shot("juego_pausa"); Require(c.session_.match.time == t, "la pausa detiene la partida"); click(320, 122); Require(!c.paused_, "seguir");
        for (int i = 0; i < 60 * 720 && !c.session_.match.over; i += 60) frames(60);
        Require(c.session_.match.over, "la partida termina"); for (int k = 0; k < 9; ++k) { frames(k ? 20 : 4); shot("victoria_" + std::to_string(k)); } frames(60); shot("juego_resultados");
        Require(c.profile_.matches == 1 && c.coinsWon_ >= 40 && c.profile_.coins == 90 + c.coinsWon_, "la partida cuenta en el perfil y da monedas");
        click(300, 328); Require(c.page_ == Page::Playing && !c.session_.match.over && c.session_.match.time < 2, "otra partida"); frames(30);
        c.paused_ = true; click(320, 306); Require(c.page_ == Page::Home && !c.session_.playing(), "salir de la partida");

        // The quick modes, and the weapons of Deathmatch.
        click(140, 155); click(120, 304); click(78, 270); Require(c.profile_.mode == 1, "elegir Deathmatch"); click(520, 312); Require(c.session_.match.config.mode == royale::GameMode::Deathmatch, "Deathmatch inicia"); frames(60);
        Require(c.session_.match.fighters[0].weapons[0] == c.profile_.loadout[0] && c.session_.match.fighters[0].weapons[1] == c.profile_.loadout[1], "empiezas con tus armas");
        c.panel_ = true; const int gun = royale::WeaponOrder()[2]; shot("juego_elegir_arma"); click(344, 94); Require(c.profile_.loadout[0] == gun, "elegir arma"); frames(60); Require(c.session_.match.fighters[0].weapons[0] == gun || !c.session_.match.fighters[0].alive, "el arma elegida llega"); c.panel_ = false;
        frames(60 * 20); shot("juego_deathmatch"); c.paused_ = true; click(320, 306);
        click(140, 155); click(120, 304); click(320, 270); click(520, 312); Require(c.session_.match.config.mode == royale::GameMode::GunGame, "Gun Game inicia"); frames(60 * 20); shot("juego_gungame"); c.paused_ = true; click(320, 306);

        // Two teams: nobody hurts a friend, and the end shows who won.
        click(140, 155); click(120, 304); click(199, 270); Require(c.profile_.mode == static_cast<int>(royale::GameMode::Teams), "elegir equipos"); shot("menu_equipos"); click(520, 312); frames(60 * 8);
        { royale::Match& m = c.session_.match; int red = 0, blue = 0; for (const auto& f : m.fighters) if (f.active) ++(f.team ? blue : red); Require(red == blue && red > 1, "equipos parejos"); shot("juego_equipos");
          const int had = c.profile_.coins; for (int i = 0; i < royale::kContestants; ++i) if (m.fighters[i].active && m.fighters[i].team == m.fighters[0].team) { m.fighters[i].kills = 200; break; }
          m.fighters[0].kills = 3; m.time = 9999; frames(100); shot("victoria_equipos"); frames(300); shot("resultados_equipos"); Require(c.profile_.coins > had, "ganar en equipo da monedas"); }
        click(110, 330); Require(c.page_ == Page::Home, "salir de los resultados");
        // The large card of what is about to be taken.
        click(140, 155); click(120, 304); click(471, 117); click(520, 312); frames(200);
        { royale::Match& m = c.session_.match; m.drops.clear(); const Vector2 at = m.fighters[0].Center(); int n = 0;
          for (int what : {static_cast<int>(royale::P_COUNT), 40, -static_cast<int>(royale::I_Hook)}) { m.drops.clear(); m.chests[0].pos = {0, 0}; if (what == royale::P_COUNT) { m.chests[0] = {m.fighters[0].Center(), royale::Rarity::Epic, false, 0, false, 20}; }
              else m.drops.push_back({static_cast<uint16_t>(9000 + n), what > 0 ? static_cast<int16_t>(what) : royale::Drop::OfItem(-what), 5, 5, {at.x + 12, at.y}, {}, 1}); m.fighters[0].hp = 100; frames(6); shot("recuadro_" + std::to_string(n++)); } }
        c.paused_ = true; click(320, 306);

        // The admin edition: the test mode gives and removes anything.
        click(140, 329); Require(c.page_ == Page::Home, "el modo de prueba no existe en la version normal");
        c.admin_ = true; frames(5); shot("admin_inicio"); click(140, 329); Require(c.page_ == Page::Setup && c.profile_.mode == royale::kModeCount, "modo de prueba"); shot("admin_preparar"); click(520, 312);
        royale::Match& lab = c.session_.match; Require(lab.config.mode == royale::GameMode::Test && c.panel_, "la prueba inicia con su panel"); frames(90); shot("prueba_armas");
        click(164, 111); Require(lab.fighters[0].weapons[0] == royale::WeaponOrder()[1], "dar un arma"); click(292, 86); Require(lab.endlessAmmo, "balas sin gastar");
        const int first = royale::PerkOrder(royale::PerkSort::Kind)[0];
        click(99, 63); click(109, 113); Require(lab.fighters[0].perks[first] == 1, "dar un poder"); shot("prueba_poderes"); click(111, 86); click(109, 113); click(200, 86); Require(lab.fighters[0].perks == royale::PerkStacks{}, "quitar poderes");
        click(190, 283); shot("prueba_poderes_rareza"); Require(c.perkSort_ == royale::PerkSort::Rarity, "ordenar por rareza"); mouse = {60, 290}; frames(3); click(134, 283); Require(c.perkSort_ == royale::PerkSort::Name, "ordenar por nombre"); click(45, 86); click(109, 113); Require(lab.fighters[0].perks[royale::PerkOrder(royale::PerkSort::Name)[0]] == 1, "poder en su lugar");
        click(157, 63); click(118, 118); Require(lab.fighters[0].items[0] > 0, "dar un extra"); shot("prueba_extras");
        click(215, 63); click(92, 301); Require(lab.sleepers, "enemigos dormidos"); click(256, 301); Require(lab.god, "invencible");
        auto living = [&] { int n = 0; for (const auto& f : lab.fighters) n += f.active; return n; };
        click(212, 86); click(118, 122); click(50, 149); click(118, 122); Require(living() == 4, "poner un rival, un guardia y un jefe: " + std::to_string(living())); frames(40); shot("prueba_enemigos");
        click(132, 86); click(118, 122); Require(living() == 3, "quitar un jefe");
        click(273, 63); shot("prueba_eventos"); click(156, 128); Require(static_cast<int>(lab.hazard.kind) == c.Stock(Coliseum::Ware::Events, 0)[2], "empezar un evento"); c.panel_ = false; lab.StartHazard(royale::HazardKind::Tsunami, 2); frames(60 * 6); shot("prueba_tsunami");
        // Every event with rivals fighting, one picture each, and then the giant.
        lab.sleepers = false; for (int i = 0; i < 7; ++i) lab.Spawn(royale::K_Contestant, {lab.fighters[0].Center().x + (i - 3) * 50.0f, lab.fighters[0].Center().y - 10});
        for (int k = static_cast<int>(royale::HazardKind::Tornado); k < static_cast<int>(royale::HazardKind::Count); ++k) {
            lab.StartHazard(static_cast<royale::HazardKind>(k), .1f);
            if (k == static_cast<int>(royale::HazardKind::Tornado) || k == static_cast<int>(royale::HazardKind::BlackHole)) lab.hazard.at.x = lab.fighters[0].Center().x + (k == static_cast<int>(royale::HazardKind::Tornado) ? (lab.hazard.dir > 0 ? -430 : 430) : 120);
            if (k == static_cast<int>(royale::HazardKind::BlackHole)) lab.hazard.at.y = lab.fighters[0].Center().y - 60;
            frames(230); shot("evento_" + std::to_string(k)); lab.hazard = {};
            Require(lab.fighters[0].alive, "sigo vivo en el evento " + std::to_string(k)); frames(60);
        }
        for (int kind = royale::K_Colossus; kind < royale::K_COUNT; ++kind) {
            const int giant = lab.SummonGiant({lab.fighters[0].Center().x + 90, lab.fighters[0].Center().y - 30}, kind); Require(giant >= royale::kContestants, "llega el jefe gigante"); frames(200);
            for (int k = 1; k < 4; ++k) { shot("gigante_" + std::to_string(kind) + "_" + std::to_string(k)); frames(80); }
            lab.Remove(giant); frames(30);
        }
        c.panel_ = false;
        const int coins = c.profile_.coins; c.paused_ = true; click(320, 306); Require(c.page_ == Page::Home && c.profile_.coins == coins, "la prueba no da monedas"); c.admin_ = false; c.profile_.mode = 0;

        // No public services in this test: the room code has its own.
        c.session_.useRooms = false;
        // Online: this app hosts and a second player joins over UDP.
        click(140, 155); click(520, 304); Require(c.page_ == Page::Custom, "custom"); shot("menu_en_linea");
        c.profile_.mode = 0; c.address_ = "k7qm"; click(465, 188); Require(!c.session_.Online() && !c.notice_.empty(), "codigo incompleto explicado");
        c.session_.services.mailbox = "http://127.0.0.1:9"; c.session_.services.stun.clear(); c.address_ = "k7qm3xta"; click(465, 188); Require(c.session_.Connecting() && c.address_ == "K7QM-3XTA", "un codigo busca la sala"); click(50, 25); Require(!c.session_.Online(), "cancelar la busqueda");
        c.address_ = "192.168.1.25:0"; click(465, 188); Require(!c.session_.Online() && !c.notice_.empty(), "direccion mala explicada");
        Require(c.session_.Open(c.profile_.me, 0), "abrir sala: " + c.session_.error()); frames(5); Require(c.page_ == Page::Lobby, "la sala se abre");
        royale::Session guest(c.arenas_); guest.Join("127.0.0.1", c.session_.host()->GetPort(), {"Laptop", royale::Outfit::Set(4), 1});
        auto together = [&](int n) { for (int i = 0; i < n; ++i) { guest.Poll(); guest.Update({}, 1.0f / 60); guest.events.clear(); frames(1); std::this_thread::sleep_for(std::chrono::milliseconds(1)); } };
        for (int i = 0; i < 300 && std::string(c.session_.Lobby().names[1]) != "Laptop"; ++i) together(1);
        Require(std::string(c.session_.Lobby().names[1]) == "Laptop", "la segunda persona entra"); guest.Chat("¡Ya entré!"); together(80); shot("sala");
        Require(guest.Lobby().outfits[0].sprite[0] == c.profile_.me.outfit.sprite[0], "el dibujo llega a la otra PC"); click(594, 197); together(20); Require(guest.Lobby().mode == 1, "el modo llega a la otra PC"); shot("sala_modo");
        click(604, 96); together(20); Require(guest.Lobby().arena == c.profile_.arena, "la arena elegida llega a la otra PC");
        for (int k = 0; k < 40 && c.profile_.arena != royale::kArenaCount; ++k) click(604, 96);
        together(30); Require(guest.Lobby().arena == net::CUSTOM_ARENA && guest.HostArena() && guest.HostArena()->map.rows == c.arenas_.back().map.rows, "la arena del editor viaja a la otra PC");
        click(523, 326); together(60); Require(c.page_ == Page::Playing && guest.playing() && guest.snapshotsSeen > 5, "la partida en linea empieza en los dos"); Require(guest.match.map.rows == c.session_.match.map.rows && guest.match.map.rows.size() == royale::MapFor(c.arenas_.back(), false).rows.size() && guest.match.chests.size() == c.session_.match.chests.size(), "los dos juegan en la misma arena propia"); shot("juego_en_linea");
        c.paused_ = true; click(320, 306); together(40); Require(c.page_ == Page::Lobby && !guest.playing() && guest.InLobby(), "todos vuelven a la sala");
        // A full room: sixteen people, each of the modes, and a duel where fourteen watch.
        {
            std::vector<std::unique_ptr<royale::Session>> crowd; for (int i = 2; i < 16; ++i) { crowd.push_back(std::make_unique<royale::Session>(c.arenas_)); crowd.back()->Join("127.0.0.1", c.session_.host()->GetPort(), {"Amigo " + std::to_string(i), royale::Outfit::Set(i), static_cast<uint8_t>(i % 8)}); }
            auto everybody = [&](int n) { for (int i = 0; i < n; ++i) { for (auto& s : crowd) { s->Poll(); s->Update({}, 1.0f / 60); s->events.clear(); } together(1); } };
            for (int i = 0; i < 900 && c.session_.Lobby().playerCount < 16; ++i) everybody(1);
            Require(c.session_.Lobby().playerCount == 16 && c.session_.Lobby().activePlayerMask == 0xffff, "caben dieciseis"); everybody(60); shot("sala_16");
            royale::Session extra(c.arenas_); extra.Join("127.0.0.1", c.session_.host()->GetPort(), {"Tarde", {}, 1}); for (int i = 0; i < 300 && extra.Online(); ++i) { extra.Poll(); everybody(1); } Require(!extra.Online() && c.session_.Lobby().playerCount == 16, "el diecisiete no entra");
            click(523, 65); Require(c.page_ == Page::Setup && c.picking_, "elegir el mapa de la sala"); frames(40); shot("sala_mapas"); click(50, 25); click(441, 270); click(120, 100); click(520, 312); everybody(20);
            Require(c.page_ == Page::Lobby && crowd[5]->Lobby().arena == net::RANDOM_ARENA && (crowd[5]->Lobby().mode & 0x7f) == static_cast<int>(royale::GameMode::Duel), "el mapa aleatorio y el duelo llegan a todos"); shot("sala_duelo");
            int last = -1; std::array<int, 16> turns{};
            for (int round = 0; round < 8; ++round) {
                click(523, 326); everybody(40); const royale::Match& m = c.session_.match; Require(c.page_ == Page::Playing && m.InPlay() == 2, "duelo entre dos"); Require(m.config.arena >= royale::kBigArenas && m.config.arena != last, "otro mapa chico"); last = m.config.arena;
                for (int i = 0; i < 16; ++i) { turns[static_cast<size_t>(i)] += m.fighters[i].active; const royale::Match& theirs = (i > 1 ? *crowd[static_cast<size_t>(i - 2)] : guest).match; Require(theirs.map.rows == m.map.rows, "el mismo mapa"); for (int k = 0; k < 16; ++k) Require(theirs.fighters[k].active == m.fighters[k].active, "todos ven a los mismos dos"); }
                if (round == 0) { frames(1); shot("duelo_jugando"); } if (round == 1) shot("duelo_viendo");
                if (round == 1) { for (int i = 0; i < 16; ++i) if (c.session_.match.fighters[i].active) { c.session_.match.fighters[i].kills = 5; break; } c.session_.match.time = 9999; everybody(110); Require(!c.session_.match.Won(0), "quien mira no gana"); shot("duelo_final"); everybody(260); shot("duelo_resultados"); click(306, 328); } else { c.paused_ = true; click(320, 306); }
                everybody(20); Require(c.page_ == Page::Lobby, "volver a la sala"); Require(c.profile_.tiny == royale::kAnyArena, "sigue en aleatorio");
            }
            for (int n : turns) Require(n == 1, "en ocho duelos juegan los dieciseis una vez");
            click(484, 197); click(484, 197); click(484, 197); everybody(5); Require((guest.Lobby().mode & 0x7f) == static_cast<int>(royale::GameMode::Deathmatch), "cambiar a Deathmatch"); click(523, 326); everybody(120);
            int people = 0; for (const auto& f : c.session_.match.fighters) people += f.active && f.human; Require(people == 16, "los dieciseis pelean"); { size_t bytes = 0; for (int i = 1; i < 16; ++i) bytes += royale::WriteSnapshot(c.session_.match, i, 2).size(); std::cout << "subida del anfitrion con 16: " << (bytes + 15 * 44) * 30 * 8 / 1000 << " kbit/s mas eventos\n"; } shot("sala_16_partida"); c.paused_ = true; click(320, 306); everybody(20);
            for (auto& s : crowd) s->Leave();
        }
        c.profile_.mode = 0; c.session_.Leave(); frames(3); c.Go(Page::Home); guest.Leave();

        // The same screens with a public server, which runs inside this test.
        {
            server::Settings o; o.port = 0; o.gather = 4; o.results = 2; o.perAddress = 20; auto server = std::make_unique<server::Server>(o); Require(server->Start(), "el servidor abre");
            const auto address = [](const std::string& v) {
#ifdef _WIN32
                _putenv_s("ARENA_SERVIDOR", v.c_str());
#else
                if (v.empty()) unsetenv("ARENA_SERVIDOR"); else setenv("ARENA_SERVIDOR", v.c_str(), 1);
#endif
            };
            address("127.0.0.1:" + std::to_string(server->port()));
            royale::Session other(c.arenas_);
            auto all = [&](int n) { for (int i = 0; i < n; ++i) { if (server) server->Tick(0); other.Poll(); other.Update({}, 1.0f / 60); other.events.clear(); frames(1); std::this_thread::sleep_for(std::chrono::milliseconds(1)); } };
            auto until = [&](auto done, const char* what) { for (int i = 0; i < 1500 && !done(); ++i) all(1); Require(done(), what); };
            click(140, 155); click(320, 304); c.address_.clear(); c.notice_.clear(); shot("servidor_en_linea");
            click(419, 165); Require(c.findMode_ == 1, "elegir el modo que se busca"); click(221, 165);
            click(320, 212); until([&] { return c.page_ == Page::Lobby; }, "buscar partida encuentra sala");
            other.JoinServer("127.0.0.1", server->port(), {"Vecina", royale::Outfit::Set(4), 1}, net::Want::Find, royale::GameMode::Chaos);
            until([&] { return c.session_.Lobby().playerCount == 2; }, "entra otra persona"); shot("servidor_sala_publica");
            click(206, 69); all(3); Require(c.person_ == 1, "abrir silenciar y reportar"); shot("servidor_persona");
            click(220, 222); Require(c.session_.muted.count("Vecina") == 1, "silenciar"); other.Chat("no se oye"); all(20); Require(c.session_.chat.empty(), "no llega lo que escribe"); click(220, 252); Require(c.session_.reported == 2, "reportar"); click(220, 283); Require(c.person_ < 0, "cerrar");
            until([&] { return c.page_ == Page::Playing && c.session_.snapshotsSeen > 3; }, "la partida empieza sola"); all(30); shot("servidor_partida");
            c.paused_ = true; frames(2); shot("servidor_pausa"); click(320, 306); Require(c.page_ == Page::Online && !c.session_.Online(), "salir de la partida publica");
            // A private room of the server is entered with its code.
            other.Leave(); other.JoinServer("127.0.0.1", server->port(), {"Vecina", royale::Outfit::Set(4), 1}, net::Want::Create, royale::GameMode::Chaos);
            until([&] { return other.InLobby() && other.Boss(); }, "crear sala en el servidor"); const std::string code = other.Lobby().code; Require(code.size() == 9 && code[0] == 'S', "codigo del servidor");
            click(50, 25); click(520, 304); c.address_ = code; click(465, 188); until([&] { return c.page_ == Page::Lobby && c.session_.Lobby().playerCount == 2; }, "entrar con el codigo"); shot("servidor_sala_propia");
            { royale::MatchConfig r; r.mode = royale::GameMode::Duel; r.arena = royale::kAnyArena; r.totalFighters = 2; other.SetLobby(r); all(20); Require(c.session_.Lobby().arena == net::RANDOM_ARENA && c.session_.Lobby().fighters == 2, "mapa aleatorio en un duelo"); other.HostStart(r); }
            until([&] { return c.page_ == Page::Playing && other.playing(); }, "empezar"); Require(c.session_.match.InPlay() == 2 && c.session_.match.config.arena >= royale::kBigArenas, "un duelo en un mapa chico"); other.BackToLobby(); until([&] { return c.page_ == Page::Lobby && !other.playing(); }, "terminar la partida regresa a todos");
            server.reset(); until([&] { return c.page_ == Page::Custom; }, "el servidor se cierra"); Require(c.notice_.find("reiniciando") != std::string::npos, "y dice por que"); shot("servidor_cerrado");
            c.session_.Leave(); other.Leave(); frames(3); c.Go(Page::Home); address("");
        }

        Phone(app);
        News(app); c.session_.intro = false;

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
    // How long each part of a frame takes with a hundred fighters, and how much
    // it asks of the graphics: argument "medir".
    // What came with 5.0: the entrance, Ranked Chaos, the ranks and the drawing workshop.
    // What arrives without a new version, and the note of each song: argument "novedades".
    static void Board(GameApp& app) {
        Coliseum& c = *app.coliseum_; namespace fs = std::filesystem; RenderTexture2D all = LoadRenderTexture(1280, 720); Vector2 mouse{620, 200};
        auto frames = [&](int n, float dt = 1.0f / 60) { const Coliseum::Pointer p{mouse, false, false}; for (int i = 0; i < n; ++i) c.Frame(dt, &p); };
        auto click = [&](float x, float y) { mouse = {x, y}; frames(8); const Coliseum::Pointer p{mouse, true, true}; c.Frame(1.0f / 60, &p); frames(12); };
        auto shot = [&](const std::string& name, int rest = 14) {
            frames(rest); BeginTextureMode(all); royale::PresentLayer(c.world_, {0, 0, 1280, 720}, false, 1, c.page_ == Page::Playing ? Vector2{static_cast<float>(c.view_.Width()), static_cast<float>(c.view_.Height())} : Vector2{480, 270}); royale::PresentLayer(c.canvas_, {0, 0, 1280, 720}, true); EndTextureMode(); Save(all, name);
        };
        const fs::path source = UserDataDir() / "fuente"; fs::create_directories(source); const Image picture = LoadImageFromTexture(c.previews_.empty() ? c.world_.texture : c.previews_[0].texture); ExportImage(picture, (source / "aviso-1.png").string().c_str()); UnloadImage(picture);
        ac::app::Board b; Notice n; n.id = "uno"; n.title[0] = "Torneo del sábado"; n.title[1] = "Saturday tournament"; n.body[0] = "Este sábado a las 8 de la noche nos juntamos todos en una sala pública. El que gane más partidas se lleva un saludo en el próximo tráiler. ¡Trae a tus amigos!"; n.body[1] = "See you on Saturday."; n.until = Today(5); n.image = "aviso-1.png"; b.notices.push_back(n);
        n = {}; n.id = "dos"; n.title[0] = "Gracias por jugar"; n.body[0] = "Ya somos más de cien."; b.notices.push_back(n); b.coins = 2; b.coinsUntil = Today(2);
        { std::ofstream(source / "novedades.txt", std::ios::binary) << WriteBoard(b); } _putenv_s("ARENA_NOVEDADES", source.string().c_str());
        c.updateT_ = -1; c.Go(Page::Home); shot("novedades_boton_0"); c.StartNews(); for (int i = 0; i < 200 && c.news_.board.notices.empty(); ++i) { frames(1); std::this_thread::sleep_for(std::chrono::milliseconds(5)); } for (int i = 0; i < 40; ++i) { frames(1); std::this_thread::sleep_for(std::chrono::milliseconds(5)); }
        Require(c.news_.board.notices.size() == 2 && c.newsOpen_ && c.newsPics_[0].id, "el aviso nuevo se abre solo"); shot("novedades_aviso"); click(207, 292); shot("novedades_aviso_2"); click(480, 292); Require(!c.newsOpen_ && c.Unread() < 0, "ya estan vistas"); shot("novedades_boton");
        Require(c.CoinEvent() == 2, "monedas dobles");
        if (!c.songs_.tracks().empty()) { for (int i = 0; i < 400 && !c.songs_.Playing(); ++i) { frames(1); std::this_thread::sleep_for(std::chrono::milliseconds(5)); } Require(c.songs_.Playing(), "suena una cancion"); c.songs_.since = 3; shot("novedades_cancion", 1); }
#ifdef ARENA_ADMIN
        const std::string remote = (UserDataDir() / "remoto.git").generic_string(); Require(std::system(("git init -q --bare \"" + remote + "\"").c_str()) == 0, "git"); _putenv_s("ARENA_NOVEDADES_GIT", remote.c_str());
        auto wait = [&] { for (int i = 0; i < 3000 && (i < 5 || c.desk_.Busy()); ++i) { frames(1); std::this_thread::sleep_for(std::chrono::milliseconds(5)); } };
        click(308, 299); Require(c.page_ == Page::Desk, "la mesa de novedades"); wait(); shot("mesa_vacia"); c.draft_ = b.notices[0]; c.draft_.id.clear(); c.draft_.image.clear(); c.TakeFile((source / "aviso-1.png").string()); shot("mesa_aviso"); click(507, 306); shot("mesa_seguro"); click(507, 306); wait();
        Require(c.desk_.state == NewsDesk::State::Ready && c.desk_.board.notices.size() == 1, "publicar un aviso: " + c.desk_.error); shot("mesa_publicado"); click(398, 67); shot("mesa_cancion"); click(482, 67); shot("mesa_evento"); click(507, 306); click(507, 306); wait(); Require(c.desk_.board.coins == 2, "publicar un evento"); shot("mesa_evento_listo");
#endif
        c.Go(Page::Home); UnloadRenderTexture(all);
    }
    // The cover of the store page, 630x500: argument "portada".
    static void Cover(GameApp& app) {
        Coliseum& c = *app.coliseum_; c.settings_.music = 0; RenderTexture2D all = LoadRenderTexture(1280, 1000), out = LoadRenderTexture(630, 500); const Coliseum::Pointer p{{620, 340}, false, false}; c.Go(Page::Home); c.newsOpen_ = false; for (int i = 0; i < 30; ++i) c.Frame(1.0f / 60, &p);
        royale::BeginLayer(c.world_, false); c.view_.DrawBackdrop(royale::Theme::Volcano, {500, 0}, 2); royale::EndLayer(false);
        royale::BeginLayer(c.canvas_, true);
        DrawRectangleGradientV(0, 230, 640, 130, {20, 8, 26, 0}, {20, 8, 26, 220});
        const struct { int set; float x, y, size; int color; } crowd[] = {{5, 178, 262, 2.6f, 1}, {9, 462, 262, 2.6f, 3}, {12, 218, 290, 3.4f, 2}, {17, 424, 290, 3.4f, 5}, {3, 320, 318, 5.2f, 0}};
        for (const auto& w : crowd) c.Hero(royale::Outfit::Set(w.set), w.color, {w.x, w.y}, w.size, royale::PoseIdle, true);
        royale::Title("ARENA", 320, 62, 40); royale::Title("COLISEUM", 320, 100, 50); royale::EndLayer(true);
        BeginTextureMode(all); ClearBackground(BLACK); royale::PresentLayer(c.world_, {-249, 0, 1778, 1000}, false, 1, {480, 270}); royale::PresentLayer(c.canvas_, {-249, 0, 1778, 1000}, true); EndTextureMode();
        SetTextureFilter(all.texture, TEXTURE_FILTER_BILINEAR); BeginTextureMode(out); DrawTexturePro(all.texture, {10, 0, 1260, -1000}, {0, 0, 630, 500}, {}, 0, WHITE); EndTextureMode(); Save(out, "portada"); UnloadRenderTexture(all); UnloadRenderTexture(out);
    }
    // Fights for the store page, in English: argument "tienda".
    static void Store(GameApp& app) {
        using namespace royale; Coliseum& c = *app.coliseum_; c.settings_.music = 0; c.profile_.language = 1; SetLanguage(1); c.profile_.meter = false; c.session_.intro = false;
        RenderTexture2D all = LoadRenderTexture(1280, 720); const int giants[] = {K_Dragon, K_Mecha, K_Reaper, K_Hydra, K_Kraken, K_Phoenix, K_Spider, K_Colossus};
        for (int g = 0; g < 8; ++g) {
            c.profile_.mode = 0; c.profile_.me.outfit = Outfit::Set(3 + g * 5); c.StartOffline(); Coliseum::Pointer p{{420, 150}, false, false}; for (int i = 0; i < 200; ++i) c.Frame(1.0f / 60, &p);
            Match& m = c.session_.match; m.god = m.endlessAmmo = true; m.fighters[0].weapons[0] = WeaponOrder()[static_cast<size_t>(60 + g * 9)];
            Vector2 me = m.fighters[0].Center(); int put = 0; for (size_t i = 1; i < m.fighters.size() && put < 5; ++i) if (m.fighters[i].active && m.fighters[i].alive && static_cast<int>(i) < kContestants) { m.fighters[i].body.pos = {me.x + (put % 2 ? 1 : -1) * (40.0f + put * 22), m.fighters[0].body.pos.y - 20}; ++put; }
            m.SummonGiant({me.x + 110, me.y - 40}, giants[g]); p.down = true; for (int i = 0; i < 170; ++i) c.Frame(1.0f / 60, &p);
            for (int k = 0; k < 3; ++k) {
                for (int i = 0; i < 50; ++i) c.Frame(1.0f / 60, &p);
                BeginTextureMode(all); PresentLayer(c.world_, {0, 0, 1280, 720}, false, 1, {static_cast<float>(c.view_.Width()), static_cast<float>(c.view_.Height())}); PresentLayer(c.canvas_, {0, 0, 1280, 720}, true); EndTextureMode(); Save(all, "tienda_" + std::to_string(g) + "_" + std::to_string(k));
            }
        }
        UnloadRenderTexture(all);
    }
    // The shields, big, and what happens when one goes up: argument "rangos".
    static void Ranks(GameApp& app) {
        Coliseum& c = *app.coliseum_; RenderTexture2D all = LoadRenderTexture(1280, 720); const Coliseum::Pointer p{{620, 340}, false, false};
        royale::BeginLayer(c.canvas_, true); DrawRectangle(0, 0, 640, 360, {34, 27, 58, 255}); for (int t = 0; t < kTierCount; ++t) c.DrawBadge({static_cast<Tier>(t), t < 6 ? t % 3 + 1 : 0, 0}, {80.0f + (t % 4) * 160, 92.0f + (t / 4) * 176}, 2.8f); royale::EndLayer(true);
        BeginTextureMode(all); ClearBackground(BLACK); royale::PresentLayer(c.canvas_, {0, 0, 1280, 720}, true); EndTextureMode(); Save(all, "rangos_escudos");
        const struct { const char* name; int before, after; } ups[] = {{"paso", 110, 205}, {"plata", 590, 640}, {"hell", 1790, 1830}, {"heaven", 2100, 9000}, {"baja", 610, 590}};
        for (const auto& u : ups) {
            c.Go(Page::Ranks); c.profile_.points = u.before; c.rankBefore_ = c.profile_.Rank(); c.pointsBefore_ = u.before; c.placeWas_ = c.profile_.Place(); c.profile_.points = u.after; c.pointsWon_ = u.after - u.before; c.pointsWhy_ = PointsFor(c.rankBefore_, u.after > u.before ? 1 : 70, 100, 13, 1, 3600); c.rankStep_ = 0;
            for (const float at : {2.6f, 2.95f, 3.1f, 3.3f, 3.7f, 5.0f}) { c.rankT_ = at - 1.0f / 60; c.Frame(1.0f / 60, &p); c.fade_ = 0; c.rankT_ = at - 1.0f / 60; c.Frame(1.0f / 60, &p); BeginTextureMode(all); royale::PresentLayer(c.world_, {0, 0, 1280, 720}, false, 1, {480, 270}); royale::PresentLayer(c.canvas_, {0, 0, 1280, 720}, true); EndTextureMode(); Save(all, std::string("rangos_") + u.name + TextFormat("_%d", static_cast<int>(at * 100))); }
        }
        c.rankT_ = -1; UnloadRenderTexture(all);
    }
    static void News(GameApp& app) {
        Coliseum& c = *app.coliseum_; RenderTexture2D all = LoadRenderTexture(1280, 720); Vector2 mouse{620, 200};
        auto frames = [&](int n, float dt = 1.0f / 60) { const Coliseum::Pointer p{mouse, false, false}; for (int i = 0; i < n; ++i) c.Frame(dt, &p); };
        auto click = [&](float x, float y) { mouse = {x, y}; frames(8); const Coliseum::Pointer p{mouse, true, true}; c.Frame(1.0f / 60, &p); frames(12); };
        auto shot = [&](const std::string& name, int rest = 14) {
            frames(rest);
            BeginTextureMode(all); royale::PresentLayer(c.world_, {0, 0, 1280, 720}, false, 1, c.page_ == Page::Playing ? Vector2{static_cast<float>(c.view_.Width()), static_cast<float>(c.view_.Height())} : Vector2{480, 270}); royale::PresentLayer(c.canvas_, {0, 0, 1280, 720}, true); EndTextureMode();
            Save(all, name);
        };
        c.session_.intro = true; c.Go(Page::Home); shot("nuevo_inicio");
        click(308, 190); Require(c.page_ == Page::Ranks, "la insignia abre la tabla"); shot("nuevo_tabla");
        click(410, 64); shot("nuevo_rangos"); c.profile_.points = 1730; c.rankPage_ = 0; shot("nuevo_tabla_alta"); c.profile_.points = 2600; shot("nuevo_tabla_heaven"); c.profile_.points = 260;
        click(117, 321); Require(c.page_ == Page::Setup && c.profile_.mode == static_cast<int>(royale::GameMode::Ranked), "jugar ranked"); shot("nuevo_elegir");
        Require(c.profile_.Fighters(c.profile_.mode) == 100 && (c.admin_ || c.profile_.Fighters(0) == 50), "50 en Chaos y 100 en Ranked");
        c.PickArena(0); click(520, 312); Require(c.page_ == Page::Playing && c.session_.match.InPlay() == 100 && c.session_.match.intro > 5, "ranked empieza con la entrada");
        shot("nuevo_entrada_1", 60); shot("nuevo_entrada_2", 70); shot("nuevo_entrada_3", 55); shot("nuevo_entrada_4", 24); const Vector2 stood = c.session_.match.fighters[0].body.pos; shot("nuevo_cuenta_3", 20); shot("nuevo_cuenta_2", 60); shot("nuevo_cuenta_1", 60);
        Require(c.session_.match.time == 0 && Vector2Distance(stood, c.session_.match.fighters[0].body.pos) < .01f, "nadie se mueve antes de tiempo");
        frames(80); Require(c.session_.match.intro <= 0 && c.session_.match.time > 0, "despues de la cuenta empieza"); shot("nuevo_empieza");
        auto& m = c.session_.match; m.fighters[0].shieldUp = true; shot("nuevo_ranked");
        // A victory in Copper 3, one step below Silver.
        c.profile_.points = 590; m.winner = 0; m.over = true; frames(400); Require(c.Finished() && c.rankT_ >= 0, "el resultado del rango sale primero"); c.rankT_ = 1.2f; shot("nuevo_puntos"); c.rankT_ = 2.3f; shot("nuevo_sube", 10);
        Require(c.profile_.points > 600 && c.profile_.Rank().tier == Tier::Silver && c.profile_.ranked == 1, "ganar sube de rango"); c.rankT_ = 4; click(320, 324); Require(c.rankT_ < 0, "continuar"); shot("nuevo_resultados");
        click(110, 330); Require(c.page_ == Page::Home, "volver al inicio");
        // Leaving has a price, and can be seen at once.
        const int had = c.profile_.points; c.StartOffline(); frames(10); c.session_.SkipIntro(); frames(260); Require(c.session_.match.time > 0, "saltar la entrada"); c.paused_ = true; frames(5); click(320, 306); Require(c.page_ == Page::Ranks && c.rankT_ >= 0 && c.profile_.points < had, "salirse cuesta puntos"); shot("nuevo_salirse", 150); c.rankT_ = -1;
        // The workshop.
        const bool all_ = c.profile_.all; c.profile_.all = false; c.profile_.studio = false; c.profile_.drawing.clear(); c.profile_.coins = 4999; c.Go(Page::Character); frames(5); click(584, 62); Require(c.studio_ && c.page_ == Page::Character, "dibujar ya no es gratis"); shot("nuevo_taller");
        click(260, 249); Require(c.studio_ && !c.profile_.studio, "sin monedas no hay taller"); c.profile_.coins = 5200; click(260, 249); Require(c.profile_.studio && c.profile_.coins == 200 && c.page_ == Page::Draw, "comprar el taller"); c.Go(Page::Character);
        c.slot_ = SlotTrail; shot("nuevo_estelas"); for (int id = 17; id < royale::kTrailCount; ++id) { c.trial_.trail = static_cast<uint8_t>(id); shot("nuevo_estela_" + std::to_string(id), 40); }
        c.profile_.all = all_; c.Go(Page::Home); UnloadRenderTexture(all);
    }

    // Every page in each language: nothing without a translation, and everything fits.
    static void Languages(GameApp& app, const std::string& only) {
        using namespace royale; Coliseum& c = *app.coliseum_; RenderTexture2D all = LoadRenderTexture(1280, 720); Vector2 mouse{639, 359}; int bad = 0;
        auto frames = [&](int n, float dt = 1.0f / 60) { const Coliseum::Pointer p{mouse, false, false}; for (int i = 0; i < n; ++i) c.Frame(dt, &p); };
        for (int l = 1; l < kLanguages; ++l) {
            const char* codes[] = {"es", "en", "fr", "de", "zh", "ja"}; if (!only.empty() && only != codes[l]) continue;
            c.profile_.language = l; SetLanguage(l); watchTexts = true; MissingTexts().clear(); TightTexts().clear(); Require(CurrentLanguage() == l, "hay textos del idioma");
            for (const char* who : {"Rey", "Cactus", "Zorro"}) {  // names like a word of the game stay as they are
                const std::string score = Tr("Tú 0 / 20    " + Own(who) + " 2"), won = Tr("¡Eliminaste a " + Own(who) + "!");
                Require(Tr(Own(who)) == std::string(who) && score.find(std::string(who) + " 2") != std::string::npos && score.find("Tú") == std::string::npos && won.find(who) != std::string::npos && won.find("Eliminaste") == std::string::npos && (score + won).find('\x02') == std::string::npos, "nombre dentro de un texto: " + score + " | " + won);
            }
            auto shot = [&](const std::string& name, int rest = 14) {
                frames(rest); BeginTextureMode(all); PresentLayer(c.world_, {0, 0, 1280, 720}, false, 1, c.page_ == Page::Playing ? Vector2{static_cast<float>(c.view_.Width()), static_cast<float>(c.view_.Height())} : Vector2{480, 270}); PresentLayer(c.canvas_, {0, 0, 1280, 720}, true); EndTextureMode();
                Save(all, std::string("idioma_") + codes[l] + "_" + name);
            };
            c.profile_.me.name = "Coyote"; c.profile_.studio = true; c.Go(Page::Home); shot("inicio"); c.Go(Page::Play); shot("jugar"); c.Go(Page::Setup); shot("modos_cajas", 40); c.setupStep_ = 1; for (int mode = 0; mode <= static_cast<int>(royale::GameMode::Ranked); ++mode) { c.profile_.mode = mode; shot("elegir_" + std::to_string(mode)); } c.profile_.mode = 0;
            c.Go(Page::Custom); shot("custom"); c.Go(Page::Online); shot("online"); c.Go(Page::Modes); shot("modos"); c.Go(Page::Options); shot("opciones"); c.Go(Page::Ranks); c.rankPage_ = 0; shot("tabla"); c.rankPage_ = 1; shot("rangos"); c.rankPage_ = 0;
            c.Go(Page::Character); for (int s = 0; s < 6; ++s) { c.slot_ = s; shot("ropa_" + std::to_string(s)); } c.studio_ = true; c.profile_.studio = false; shot("taller"); c.studio_ = false; c.profile_.studio = true; c.Go(Page::Draw); shot("dibujo"); c.editor_.Open(c.arenas_[0]); c.Go(Page::Editor); shot("editor");
            c.Go(Page::Arsenal); for (int t = 0; t < 6; ++t) { c.tab_ = t; mouse = {t == 4 ? 200.0f : 170.0f, 120}; shot("arsenal_" + std::to_string(t)); } mouse = {639, 359};
            c.profile_.mode = 0; c.session_.intro = false; c.PickArena(0); c.StartOffline(); auto& m = c.session_.match; m.god = true; frames(100); m.MakeOffer(0, 0); shot("juego"); m.fighters[0].offers.clear();
            for (int k = 1; k < static_cast<int>(HazardKind::Count); k += 9) { c.view_.Say(HazardName(static_cast<HazardKind>(k)), HazardHint(static_cast<HazardKind>(k)), ink::Gold, 2); shot("evento_" + std::to_string(k), 30); frames(140); }
            c.paused_ = true; shot("pausa"); c.paused_ = false; m.winner = 0; m.over = true; shot("victoria", 120); frames(400); shot("resultados", 120); c.Go(Page::Home); frames(4);
            // What the pages did not show.
            auto say = [&](const char* text) { if (text && *text) Tr(text); };
            for (int i = 0; i < kWeaponCount; ++i) { say(Weapon(i).name); say(Weapon(i).blurb); }
            for (int i = 0; i < P_COUNT; ++i) { say(PerkInfo(i).name); say(PerkInfo(i).effect); }
            for (int i = 0; i < C_COUNT; ++i) { say(ComboInfo(i).name); say(ComboInfo(i).effect); }
            for (int i = 1; i < I_COUNT; ++i) { say(ItemInfo(i).name); say(ItemInfo(i).effect); }
            for (int i = 1; i < K_COUNT; ++i) { say(Creature(i).name); say(Creature(i).hint); }
            for (int i = 1; i < static_cast<int>(HazardKind::Count); ++i) { say(HazardName(static_cast<HazardKind>(i))); say(HazardHint(static_cast<HazardKind>(i))); }
            for (const auto& a : c.arenas_) { say(a.map.name.c_str()); say(a.tagline.c_str()); }
            watchTexts = false; for (const auto& t : MissingTexts()) { std::printf("%s FALTA  %s\n", codes[l], t.c_str()); ++bad; } for (const auto& t : TightTexts()) { std::printf("%s ESTRECHO  %s\n", codes[l], t.c_str()); ++bad; }
        }
        c.profile_.language = 0; SetLanguage(0); UnloadRenderTexture(all); std::printf("idiomas: %d por revisar\n", bad);
    }

    static void Speed(GameApp& app) {
        using Clock = std::chrono::steady_clock; Coliseum& c = *app.coliseum_; auto ms = [](Clock::time_point a) { return std::chrono::duration<double, std::milli>(Clock::now() - a).count(); };
        static unsigned calls = 0; static long long points = 0; static PFNGLDRAWELEMENTSPROC real = glad_glDrawElements;
        glad_glDrawElements = [](GLenum mode, GLsizei n, GLenum type, const void* p) { ++calls; points += n; real(mode, n, type, p); };
        static PFNGLDRAWARRAYSPROC realArrays = glad_glDrawArrays;
        glad_glDrawArrays = [](GLenum mode, GLint first, GLsizei n) { ++calls; points += n; realArrays(mode, first, n); };
        c.touch_ = c.view_.touch = true; c.pad_.Reset(); c.profile_.mode = 0; c.session_.intro = false;
        for (int arena : {6, 100, 106, 112}) {  // from 100 on, the giant ones of a ranked match
            const bool ranked = arena >= 100;
            royale::MatchConfig setup; setup.totalFighters = ranked ? 100 : royale::kCrowd; setup.mode = ranked ? royale::GameMode::Ranked : royale::GameMode::Chaos; setup.seed = 77; setup.arena = arena % 100;
            c.session_.StartOffline(c.arenas_[static_cast<size_t>(arena % 100)], setup, c.profile_.me); std::vector<Finger> none; c.Frame(.016f, nullptr, &none);
            royale::Match& m = c.session_.match; double sim = 0, view = 0, world = 0, whole = 0, worst = 0, worstView = 0, worstWorld = 0; int slow = 0; unsigned worldCalls = 0, allCalls = 0; long long worldPoints = 0; int n = 0;
            for (int i = 0; i < 60 * 22; ++i) {
                if (i == 60) { m.fighters[0].alive = false; m.fighters[0].hp = 0; }  // the camera follows somebody who plays
                if (m.over) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));  // the work done aside needs its time
                auto t = Clock::now(); c.session_.Update({}, 1.0f / 60); const double a = ms(t); t = Clock::now(); c.view_.Consume(m, c.session_.events, 0); c.session_.events.clear(); c.view_.Update(m, 0, {240, 135}, 1.0f / 60); const double b = ms(t);
                if (i > 120) { worst = std::max(worst, a); worstView = std::max(worstView, b); slow += a > 1; }
                if (i < 600 || i % 6) continue;
                calls = 0; points = 0; t = Clock::now(); royale::BeginLayer(c.world_, false); c.view_.DrawWorld(m, 0); royale::EndLayer(false); const double d = ms(t); worldCalls += calls; worldPoints += points;
                calls = 0; t = Clock::now(); c.Frame(0, nullptr, &none); allCalls += calls; whole += ms(t);
                sim += a; view += b; world += d; worstWorld = std::max(worstWorld, d); ++n;
            }
            if (!n) continue;
            std::printf("arena %2d: reglas %.2f ms (peor %.1f, %d de mas de 1)  efectos %.2f (peor %.1f)  mundo %.2f (peor %.1f)  cuadro completo %.2f  |  pedidos: mundo %u, todo %u  vertices %lld\n", arena, sim / n, worst, slow, view / n, worstView, world / n, worstWorld, whole / n, worldCalls / n, allCalls / n, worldPoints / n);
        }
        glad_glDrawElements = real; glad_glDrawArrays = realArrays;
    }
    static int Main(const std::string& part) {
        const bool phone = !part.empty();
        // Isolate the profile and cosmetics from the player's own.
        const auto temp = std::filesystem::temp_directory_path() / "ArenaAppRegression";
        std::error_code ec; std::filesystem::remove(temp / "ArenaColiseum" / "perfil.txt", ec); std::filesystem::remove(temp / "ArenaColiseum" / "settings.txt", ec); std::filesystem::remove(temp / "ArenaColiseum" / "arenas" / "mapa____and____la_torre_.arena", ec);
        for (const char* name : {"novedades", "fuente", "mesa", "remoto.git"}) {  // git leaves its files read-only
            const auto folder = temp / "ArenaColiseum" / name; if (!std::filesystem::exists(folder, ec)) continue;
            for (const auto& e : std::filesystem::recursive_directory_iterator(folder, ec)) std::filesystem::permissions(e.path(), std::filesystem::perms::owner_all, ec);
            std::filesystem::remove_all(folder, ec);
        }
#ifdef _WIN32
        _putenv_s("LOCALAPPDATA", temp.string().c_str());
#endif
        SetTraceLogLevel(LOG_WARNING); SetConfigFlags(FLAG_WINDOW_HIDDEN);
        std::filesystem::create_directories("reports/screenshots");
        GameApp app; app.Init(); SetTargetFPS(0); ClearWindowState(FLAG_VSYNC_HINT); SetMasterVolume(0);
        int result = 0; app.coliseum_->profile_.language = 0; royale::SetLanguage(0);
        try { if (part.rfind("toques:", 0) == 0) {  // the phone pages in one language
                const int l = std::stoi(part.substr(7)); app.coliseum_->profile_.language = l; royale::SetLanguage(l); royale::watchTexts = true; Phone(app);
                for (const auto& t : royale::MissingTexts()) std::printf("FALTA  %s\n", t.c_str()); for (const auto& t : royale::TightTexts()) std::printf("ESTRECHO  %s\n", t.c_str());
            } else if (part.rfind("idioma", 0) == 0) Languages(app, part.size() > 7 ? part.substr(7) : ""); else if (part == "medir") Speed(app); else if (part == "portada") Cover(app); else if (part == "tienda") Store(app); else if (part == "rangos") Ranks(app); else if (part == "novedades") Board(app); else if (part == "nuevo") News(app); else if (phone) Phone(app); else Run(app); std::cout << "OK: direcciones, menus, partida completa, sala en linea y modos clasicos\n"; }
        catch (const std::exception& e) { std::cerr << "FALLO: " << e.what() << '\n'; result = 1; }
        app.Shutdown();
        return result;
    }
};
}
int main(int argc, char** argv) { return ac::app::AppRegression::Main(argc > 1 ? argv[1] : ""); }  // any argument: only the phone part
