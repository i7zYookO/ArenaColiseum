#include "app/Coliseum.h"
#include "raymath.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstring>
#include <fstream>

#ifndef ARENA_VERSION_STRING
#define ARENA_VERSION_STRING "desarrollo"
#endif

namespace ac::app {
using namespace royale;
namespace {
constexpr const char* kGuideUrl = "https://github.com/i7zYookO/ArenaColiseum/blob/main/JUGAR_CON_AMIGOS.md";
constexpr const char* kSkillNames[3] = {"Tranquila", "Reñida", "Brutal"};
constexpr const char* kSkillBlurbs[3] = {"Rivales lentos y con mala puntería", "Rivales que esquivan y buscan cofres", "Rivales rápidos que no perdonan"};
Color Alpha(Color c, float a) { c.a = static_cast<unsigned char>(c.a * std::clamp(a, 0.0f, 1.0f)); return c; }
float Wave(float t) { return .5f + .5f * std::sin(t); }
Rectangle Fit(float w, float h) {
    const float s = std::max(.01f, std::min(GetScreenWidth() / w, GetScreenHeight() / h));
    return {(GetScreenWidth() - w * s) * .5f, (GetScreenHeight() - h * s) * .5f, w * s, h * s};
}
constexpr Rectangle kHudPanel{208, 70, 224, 214};
}  // namespace

bool ParseEndpoint(const std::string& text, std::string& host, uint16_t& port) {
    host.clear(); port = net::DEFAULT_PORT;
    const size_t colon = text.find(':');
    const std::string name = text.substr(0, colon);
    if (name.empty() || name.size() > 253 || name.front() == '.' || name.front() == '-') return false;
    bool numeric = true;
    for (char c : name) {
        const bool digit = c >= '0' && c <= '9', letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
        if (!digit && !letter && c != '.' && c != '-') return false;
        numeric &= digit || c == '.';
    }
    if (numeric) {  // must be a complete IPv4
        int parts = 0; size_t at = 0;
        while (at <= name.size()) {
            const size_t end = std::min(name.find('.', at), name.size());
            if (end == at || end - at > 3 || std::stoi(name.substr(at, end - at)) > 255) return false;
            ++parts; at = end + 1;
        }
        if (parts != 4) return false;
    }
    if (colon != std::string::npos) {
        const std::string digits = text.substr(colon + 1);
        unsigned value = 0;
        const auto r = std::from_chars(digits.data(), digits.data() + digits.size(), value);
        if (r.ec != std::errc{} || r.ptr != digits.data() + digits.size() || value < 1 || value > 65535) return false;
        port = static_cast<uint16_t>(value);
    }
    host = name;
    return true;
}

void Coliseum::Load() {
    arenas_ = BuildArenas();
    profile_.all = admin_; profile_.Load(); ReloadArenas(); address_ = profile_.address;
    if (!admin_) profile_.mode = std::min(profile_.mode, kModeCount - 1);
    if (std::getenv("ARENA_TACTIL")) touch_ = true;  // try the phone controls on a PC, with the mouse as a finger
    if (const char* room = std::getenv("ARENA_SALA")) { address_ = room; autoJoin_ = 90; }  // automatic tests on a phone
    pad_.Load();
    art_.Load(); sfx_.Load(); ui_.sfx = &sfx_;
    world_ = LoadRenderTexture(kViewW, kViewH); canvas_ = LoadRenderTexture(kUiW, kUiH);
    SetTextureFilter(world_.texture, TEXTURE_FILTER_POINT); SetTextureFilter(canvas_.texture, TEXTURE_FILTER_POINT);
    PickArena(profile_.arena); setupPage_ = profile_.arena / 6; ApplySettings();
}

void Coliseum::Unload() {
    session_.Leave(); view_.Unload();
    for (auto& p : previews_) UnloadRenderTexture(p);
    previews_.clear();
    if (guestPreview_.id) UnloadRenderTexture(guestPreview_);
    guestPreview_ = {}; guestVersion_ = 0;
    if (world_.id) UnloadRenderTexture(world_);
    if (canvas_.id) UnloadRenderTexture(canvas_);
    world_ = canvas_ = {};
    sfx_.Unload(); art_.Unload();
}

void Coliseum::ApplySettings() { sfx_.master = settings_.sfx; view_.shakeAmount = profile_.shake / 100.0f; }

void Coliseum::Go(Page page) { if (page == Page::Character) trial_ = profile_.me.outfit; page_ = page; panel_ = false; fade_ = 1; ui_.focus = -1; ui_.drag = -1; notice_.clear(); }

// Thumbnails are made one per frame, so opening the menu never stalls.
void Coliseum::EnsurePreview() { if (previews_.size() < arenas_.size()) previews_.push_back(MakePreview(arenas_[previews_.size()])); }

RenderTexture2D Coliseum::MakePreview(const Arena& arena) {
    RenderTexture2D full = art_.BakeMap(arena.map, arena.theme), small = LoadRenderTexture(264, 132);
    SetTextureFilter(full.texture, TEXTURE_FILTER_BILINEAR);
    BeginLayer(small, false);
    view_.DrawBackdrop(arena.theme, {600, 0}, 0, 264, 132);
    const float W = static_cast<float>(full.texture.width), H = static_cast<float>(full.texture.height), w = std::min({W, H * 2, 1100.0f}), h = w * .5f;
    DrawTexturePro(full.texture, {(W - w) * .5f, std::clamp(H * .30f - 40, 0.0f, H - h), w, -h}, {0, 0, 264, 132}, {}, 0, WHITE);
    EndLayer(false);
    UnloadRenderTexture(full);
    return small;
}

// The arenas of the game keep their numbers; the player's own come after them.
void Coliseum::ReloadArenas() {
    custom_ = LoadArenas(UserDataDir() / "arenas");
    arenas_.resize(kArenaCount);
    for (const auto& c : custom_) arenas_.push_back(c.arena);
    while (previews_.size() > static_cast<size_t>(kArenaCount)) { UnloadRenderTexture(previews_.back()); previews_.pop_back(); }
    if (profile_.arena >= static_cast<int>(arenas_.size())) profile_.arena = 0;
}

void Coliseum::Background(float dt) {
    (void)dt;
    const Theme theme = static_cast<Theme>(theme_);
    view_.DrawBackdrop(theme, {time_ * 26, 0}, time_);
    for (int i = 0; i < 46; ++i) {  // drifting embers
        const float s = 8 + (i * 37 % 17), x = std::fmod(i * 97.0f + time_ * s * .6f + std::sin(time_ + i) * 8, kViewW + 10.0f) - 5, y = kViewH + 5 - std::fmod(i * 53.0f + time_ * s, kViewH + 10.0f);
        DrawRectangleRec({std::floor(x), std::floor(y), i % 5 ? 1.0f : 2.0f, i % 5 ? 1.0f : 2.0f}, Alpha(art_.Theme(theme).dust, .35f + .5f * Wave(time_ * 2 + i)));
    }
    DrawRectangleGradientH(0, 0, kViewW, kViewH, Alpha({14, 9, 30, 255}, .72f), Alpha({14, 9, 30, 255}, page_ == Page::Home ? .18f : .68f));
    DrawRectangleGradientV(0, kViewH - 80, kViewW, 80, Alpha({10, 6, 22, 255}, 0), Alpha({10, 6, 22, 255}, .75f));
}

void Coliseum::Header(const char* title, Page back) {
    Title(title, 320, 12, 30);
    if (ui_.Button(1, {14, 14, 76, 22}, "< Volver") || Escape()) Go(back);
}

void Coliseum::Hero(const Outfit& outfit, int color, Vector2 feet, float scale, int pose, bool weapon) {
    DrawEllipse(static_cast<int>(feet.x), static_cast<int>(feet.y), 9 * scale, 2.2f * scale, Alpha(BLACK, .4f));
    art_.DrawCharacter(outfit, color, pose, feet, false, WHITE, scale);
    if (weapon) art_.DrawWeapon(profile_.loadout[0], {feet.x + 2 * scale, feet.y - 6 * scale}, -.12f + .05f * std::sin(time_ * 2), scale, WHITE, outfit.skin);
}

void Coliseum::UpdateCloud() {
    if (kMobile) { Text("Versión " ARENA_VERSION_STRING " para celular", kUiW - 12, kUiH - 18, 10, ink::Dim, Align::Right); return; }
    using S = UpdateService::State;
    const S s = updater_.state;
    const Color c = s == S::Current ? ink::Good : s == S::Outdated ? ink::Bad : s == S::Checking ? ink::Sky : ink::Gold;
    const char* text = s == S::Outdated ? "¡Hay versión nueva! Actualizar" : s == S::Current ? "Versión al día" : s == S::Checking ? "Buscando versión..." : s == S::Ahead ? "Versión de prueba" : "Sin conexión con GitHub";
    const float w = TextWidth(text) + 24; const Rectangle r{kUiW - 12 - w, 12, w, 18};
    if (s == S::Outdated) {
        if (ui_.Button(9, r, text, Look::Danger) && updater_.LaunchUpdater()) action_ = Action::Quit;
    } else {
        const bool over = ui_.Hover(r);
        DrawRectangleRec(r, Alpha(ink::Night, over ? .85f : .55f)); DrawCircleV({r.x + 9, r.y + 9}, 3 + (s == S::Checking ? Wave(time_ * 6) : 0), c); Text(text, r.x + 17, r.y + 4, 10, over ? WHITE : ink::Dim);
#ifndef ARENA_ADMIN
        if (over && ui_.pressed && s != S::Checking) { ui_.Click(); updater_.Check(); }
#endif
    }
    Text("Versión " ARENA_VERSION_STRING, kUiW - 12, kUiH - 18, 10, ink::Dim, Align::Right);
}

// A new version installs itself: a short countdown that can be cancelled, once
// per version, so a failed update never leaves the player in a loop.
void Coliseum::AutoUpdate(float dt) {
    if (updater_.state != UpdateService::State::Outdated) return;
    const auto mark = UserDataDir() / "actualizacion.txt";
    if (!updateAsked_) {
        updateAsked_ = true;
        std::string tried; { std::ifstream in(mark); std::getline(in, tried); }
        if (tried != updater_.detail) updateT_ = 6;
    }
    if (updateT_ < 0) return;
    ui_.enabled = true;
    updateT_ -= dt;
    DrawRectangle(0, 0, kUiW, kUiH, Alpha({10, 6, 22, 255}, .7f)); Panel({170, 112, 300, 132}, ink::Panel, ink::Gold);
    Title("¡VERSIÓN NUEVA!", 320, 122, 20);
    Text(TextFormat("Tienes la %s y ya salió la %s", ARENA_VERSION_STRING, updater_.detail.c_str()), 320, 152, 10, WHITE, Align::Center);
    Text(TextFormat("El juego se actualiza y se abre solo en %d", static_cast<int>(std::ceil(std::max(0.0f, updateT_)))), 320, 168, 10, ink::Dim, Align::Center);
    Bar({190, 186, 260, 5}, 1 - updateT_ / 6, ink::Gold);
    const bool now = ui_.Button(5, {190, 206, 146, 24}, "Actualizar ahora", Look::Primary);
    if (ui_.Button(6, {346, 206, 104, 24}, "Después") || BackPressed()) { updateT_ = -1; return; }
    if (!now && updateT_ > 0) return;
    updateT_ = -1;
    { std::ofstream out(mark); out << updater_.detail; }
    if (updater_.LaunchUpdater()) action_ = Action::Quit;
}

void Coliseum::HomePage() {
    const float bob = std::sin(time_ * 1.6f) * 2;
    Title("ARENA", 40, 24 + bob, 30, Align::Left, {255, 255, 255, 255}, {190, 182, 226, 255});
    Title("COLISEUM", 40, 54 + bob, 50, Align::Left);
    Text("Cien entran, uno sale. Junta mejoras y arma combos.", 42, 114, 10, {216, 208, 240, 255});
    if (ui_.Button(10, {40, 136, 204, 38}, "JUGAR", Look::Primary)) Go(Page::Setup);
    if (ui_.Button(11, {40, 182, 204, 32}, "EN LÍNEA")) Go(Page::Online);
    if (ui_.Button(12, {40, 224, 98, 24}, "Personaje")) { characterBack_ = Page::Home; Go(Page::Character); }
    if (ui_.Button(13, {146, 224, 98, 24}, "Arsenal")) Go(Page::Arsenal);
    // The other modes and the arena editor need a keyboard.
    if (touch_) { if (ui_.Button(14, {40, 256, 98, 24}, "Controles")) hud_ = true; }
    else if (ui_.Button(14, {40, 256, 98, 24}, "Más modos")) Go(Page::Modes);
    if (ui_.Button(15, {146, 256, 98, 24}, "Opciones")) { optionsBack_ = Page::Home; Go(Page::Options); }
    if (ui_.Button(16, {40, 288, 204, 22}, "Salir")) action_ = Action::Quit;
    if (admin_ && ui_.Button(18, {40, 318, 204, 22}, "MODO DE PRUEBA", Look::Tab, true)) { profile_.mode = static_cast<int>(GameMode::Test); Go(Page::Setup); }
    const Identity& me = profile_.me;
    const int pose = PoseIdle + (std::fmod(time_, .9f) > .45f);
    const Color team = kTeamColors[me.color];
    BeginBlendMode(BLEND_ADDITIVE); art_.DrawGlow({450, 200}, 130 + 6 * Wave(time_ * 2), Alpha(team, .35f)); EndBlendMode();
    DrawRectangleRec({382, 280, 136, 6}, Mix(team, {40, 30, 60, 255}, .35f)); DrawRectangleRec({382, 286, 136, 20}, {38, 31, 66, 255}); DrawRectangleRec({390, 306, 120, 5}, {24, 19, 44, 255});
    Hero(me.outfit, me.color, {450, 281}, 7, pose, true);
    Coins(450, 335, Align::Center);
    Text(me.name.c_str(), 450, 291, 10, WHITE, Align::Center);
    Text(TextFormat("%d partidas  ·  %d victorias  ·  %d kills  ·  %d jefes", profile_.matches, profile_.wins, profile_.kills, profile_.bosses), 450, 320, 10, ink::Dim, Align::Center);
    UpdateCloud();
}

bool Coliseum::ArenaCard(int id, int arena, Rectangle r, bool selected, bool active) { return ArenaCard(id, arenas_[arena], arena < static_cast<int>(previews_.size()) ? &previews_[arena] : nullptr, r, selected, active); }

bool Coliseum::ArenaCard(int id, const Arena& arena, const RenderTexture2D* preview, Rectangle r, bool selected, bool active) {
    const bool over = active && ui_.Hover(r);
    const Rectangle b{r.x, r.y - (over ? 1 : 0), r.width, r.height};
    Panel(b, ink::Panel, selected ? ink::Gold : over ? ink::Sky : ink::Line);
    const Rectangle pic{b.x + 3, b.y + 3, b.width - 6, b.height - 34};
    if (preview) DrawTexturePro(preview->texture, {0, 0, 264, -132}, pic, {}, 0, selected || over ? WHITE : Color{190, 184, 214, 255});
    else { DrawRectangleRec(pic, ink::Night); Text("...", pic.x + pic.width * .5f, pic.y + pic.height * .4f, 10, ink::Dim, Align::Center); }
    Text(arena.map.name.c_str(), b.x + 7, b.y + b.height - 28, 10, selected ? ink::Gold : WHITE);
    Text(arena.tagline.c_str(), b.x + 7, b.y + b.height - 15, 10, ink::Dim);
    if (selected) DrawRectangleLinesEx({b.x - 1, b.y - 1, b.width + 2, b.height + 2}, 1, ink::Gold);
    if (over && ui_.lastHot != id) sfx_.Play(Snd::Hover);
    if (over) ui_.hot = id;
    if (over && ui_.pressed) { ui_.Click(); return true; }
    return false;
}

bool Coliseum::ModeTabs(int id, float x, float y, float w, int& mode, bool test) {
    const int before = mode;
    for (int i = 0; i < kModeCount + test; ++i) if (ui_.Button(id + i, {x + i * (w + 6), y, w, 18}, ModeName(static_cast<GameMode>(i)), Look::Tab, mode == i)) mode = i;
    return mode != before;
}

void Coliseum::SetupPage() {
    EnsurePreview();
    Header("ELIGE TU ARENA", Page::Home);
    const int count = static_cast<int>(arenas_.size()), pages = (count + 5) / 6; setupPage_ = std::clamp(setupPage_, 0, pages - 1);
    for (int k = 0; k < 6 && setupPage_ * 6 + k < count; ++k) {
        const int i = setupPage_ * 6 + k;
        if (ArenaCard(20 + k, i, {22 + (k % 3) * 202.0f, 73 + (k / 3) * 101.0f, 192, 96}, profile_.arena == i)) PickArena(i);
    }
    ModeTabs(36, 22, 48, 88, profile_.mode, admin_);
    constexpr const char* rules[] = {"Cofres, jefes y eventos: el último gana", "Cualquier arma, sin poderes: a 20 kills", "Cada kill te da otra arma y otro poder", "Solo admin: pon lo que quieras"};
    Text(rules[profile_.mode], 618, 52, 10, ink::Gold, Align::Right);
    const bool test = profile_.mode == static_cast<int>(GameMode::Test);
    if (ui_.Button(26, {470, 18, 26, 20}, "<", Look::Normal, false, setupPage_ > 0) || (IsKeyPressed(KEY_LEFT) && setupPage_ > 0)) --setupPage_;
    Text(TextFormat("%d de %d", setupPage_ + 1, pages), 528, 23, 10, ink::Dim, Align::Center);
    if (ui_.Button(27, {560, 18, 26, 20}, ">", Look::Normal, false, setupPage_ + 1 < pages) || (IsKeyPressed(KEY_RIGHT) && setupPage_ + 1 < pages)) ++setupPage_;
    Panel({22, 280, 596, 68}, Alpha(ink::Panel, .92f));
    Text("Dificultad", 34, 288, 10, ink::Dim);
    for (int i = 0; i < 3; ++i) if (ui_.Button(30 + i, {34 + i * 78.0f, 302, 72, 20}, kSkillNames[i], Look::Tab, profile_.skill == i)) profile_.skill = i;
    Text(kSkillBlurbs[profile_.skill], 34, 329, 10, ink::Dim);
    if (test) Wrapped("Empiezas solo. Agrega rivales y jefes desde el panel.", {290, 290, 140, 40}, 10, ink::Dim);
    else {
        int& count = profile_.Fighters(profile_.mode); const int step = Profile::Step(profile_.mode), least = Profile::Least(profile_.mode), most = MostFighters(static_cast<GameMode>(profile_.mode));
        Text("Luchadores", 290, 288, 10, ink::Dim);
        if (ui_.Button(33, {290, 302, 24, 20}, "-", Look::Normal, false, count > least)) count = std::max(least, count - step);
        Text(TextFormat("%d", count), 339, 303, 20, WHITE, Align::Center);
        if (ui_.Button(34, {364, 302, 24, 20}, "+", Look::Normal, false, count < most)) count = std::min(most, count + step);
    }
    if (ui_.Button(35, {440, 292, 164, 40}, test ? "PROBAR" : "¡A PELEAR!", Look::Primary) || (IsKeyPressed(KEY_ENTER) && !typing_)) StartOffline();
}

void Coliseum::StartOffline() {
    profile_.Save();
    MatchConfig c; c.arena = profile_.arena; c.skill = static_cast<BotSkill>(profile_.skill); c.totalFighters = profile_.Fighters(testing_ ? 0 : profile_.mode);
    c.mode = testing_ ? GameMode::Chaos : static_cast<GameMode>(profile_.mode);
    if (c.mode == GameMode::Test) c.totalFighters = 1;
    c.seed = static_cast<uint32_t>(GetRandomValue(1, 2000000000));
    session_.StartOffline(testing_ ? editor_.arena : arenas_[c.arena], c, profile_.me);
}

void Coliseum::OnlinePage() {
    const bool busy = session_.Connecting();
    Title("EN LÍNEA", 320, 12, 30);
    if (ui_.Button(1, {14, 14, 76, 22}, busy ? "Cancelar" : "< Volver") || Escape()) { if (busy) { session_.Leave(); notice_ = "Conexión cancelada"; } else Go(Page::Home); }
    Text(TextFormat("Entras como %s", profile_.me.name.c_str()), 320, 48, 10, ink::Dim, Align::Center);

    Panel({40, 70, 270, 150});
    Title("CREAR SALA", 175, 82, 20);
    Wrapped("Te damos un código. Mándaselo a tus amigos y empieza cuando estén todos.", {56, 112, 238, 40}, 10, ink::Dim, Align::Center);
    if (ui_.Button(40, {75, 172, 200, 34}, "Crear sala", Look::Primary, false, !busy)) {
        if (session_.Open(profile_.me)) { MatchConfig c; c.arena = profile_.arena; c.skill = static_cast<BotSkill>(profile_.skill); c.mode = static_cast<GameMode>(std::min(profile_.mode, kModeCount - 1)); c.totalFighters = std::max(4, profile_.Fighters(static_cast<int>(c.mode))); session_.SetLobby(c); chatSeen_ = 0; Go(Page::Lobby); return; }
        notice_ = session_.error();
    }
    Panel({330, 70, 270, 150});
    Title("UNIRTE", 465, 82, 20);
    Text("Código que te pasó tu amigo", 465, 112, 10, ink::Dim, Align::Center);
    const bool enter = ui_.TextField(41, {350, 130, 230, 22}, address_, 60, "Por ejemplo K7QM-3XTA", true) || (autoJoin_ > 0 && --autoJoin_ == 0);
    if (ui_.Button(42, {365, 172, 200, 34}, busy ? "Conectando..." : "Unirme", Look::Primary, false, !busy && !address_.empty()) || (enter && !busy)) {
        std::string host, code; uint16_t port = 0;
        if (net::Rendezvous::ParseCode(address_, code)) { address_ = code; notice_ = "Buscando la sala " + code + "..."; chatSeen_ = 0; if (!session_.JoinRoom(code, profile_.me)) notice_ = session_.error(); }
        else if ((address_.find('.') == std::string::npos && address_ != "localhost") || !ParseEndpoint(address_, host, port)) notice_ = "Ese código no está completo. Son 8 letras y números, como K7QM-3XTA";
        else { profile_.address = address_; profile_.Save(); notice_ = "Buscando la sala en " + address_ + "..."; chatSeen_ = 0; if (!session_.Join(host, port, profile_.me)) notice_ = session_.error(); }
    }
    if (!notice_.empty()) { const float w = std::min(560.0f, TextWidth(notice_.c_str()) + 30); DrawRectangleRec({320 - w * .5f, 230, w, 20}, Alpha(ink::Night, .85f)); Text(notice_.c_str(), 320, 235, 10, busy ? ink::Sky : ink::Gold, Align::Center); }
    Panel({40, 260, 560, 84}, Alpha(ink::Panel, .85f));
    Text("Cada quien desde su casa, sin instalar nada más", 54, 268, 10, ink::Gold);
    Text("1.", 54, 285, 10, WHITE); Text("Uno crea la sala y manda el código por WhatsApp o Discord.", 70, 285, 10, ink::Dim);
    Text("2.", 54, 301, 10, WHITE); Text(touch_ ? "Los demás lo escriben aquí y tocan Unirme. Celular y PC entran a la misma sala." : "Los demás lo escriben aquí (o Ctrl+V) y tocan Unirme. Todos con la misma versión.", 70, 301, 10, ink::Dim);
    Text("3.", 54, 317, 10, WHITE); Text("¿No conecta? Usen Tailscale y escriban aquí la dirección que ve el anfitrión.", 70, 317, 10, ink::Dim);
    if (ui_.Button(43, {496, 264, 96, 18}, "Ver la guía")) OpenURL(kGuideUrl);
}

void Coliseum::ChatBox(Rectangle r, bool always) {
    const auto& log = session_.chat;
    if (!always && !chatting_ && chatT_ <= 0) return;
    const int rows = static_cast<int>((r.height - 26) / 13), first = std::max(0, static_cast<int>(log.size()) - rows);
    if (always) Panel(r, Alpha(ink::Panel, .92f)); else if (!log.empty()) DrawRectangleRec({r.x, r.y, r.width, 8 + 13.0f * (log.size() - first)}, Alpha(ink::Night, .55f));
    BeginScissorMode(static_cast<int>(r.x) + 3, static_cast<int>(r.y) + 3, static_cast<int>(r.width) - 6, static_cast<int>(r.height) - 6);
    for (int i = first; i < static_cast<int>(log.size()); ++i) {
        const std::string who = log[i].sender + ":"; const float y = r.y + 6 + (i - first) * 13.0f;
        Text(who.c_str(), r.x + 7, y, 10, ink::Gold); Text(log[i].text.c_str(), r.x + 12 + TextWidth(who.c_str()), y, 10);
    }
    EndScissorMode();
    if (log.empty() && always) Text("Aquí sale el chat de la sala", r.x + 7, r.y + 6, 10, {112, 104, 150, 255});
    if (always || chatting_) {
        if (chatting_ && ui_.cancelled) { chatting_ = false; chatText_.clear(); ui_.focus = -1; return; }
        if (chatting_) ui_.focus = 90;
        if (ui_.TextField(90, {r.x + 4, r.y + r.height - 22, r.width - 8, 18}, chatText_, 90, "Escribe y presiona Enter")) {
            session_.Chat(chatText_); chatText_.clear(); chatting_ = false; if (always) ui_.focus = 90;
        }
    }
}

void Coliseum::LobbyPage() {
    EnsurePreview();
    const net::NetLobbyUpdate lobby = session_.Lobby();
    const bool host = session_.mode() == Session::Mode::Host;
    Title("SALA", 320, 12, 30);
    if (ui_.Button(1, {14, 14, 76, 22}, "Salir") || Escape()) { session_.Leave(); Go(Page::Online); return; }
    if (ui_.Button(2, {550, 14, 76, 22}, "Opciones")) { optionsBack_ = Page::Lobby; Go(Page::Options); return; }
    for (int i = 0; i < net::MAX_PLAYERS; ++i) {
        const Rectangle r{22 + (i % 4) * 101.0f, 48 + (i / 4) * 65.0f, 94, 61}; const bool here = (lobby.activePlayerMask >> i) & 1, mine = here && i == lobby.yourSlot;
        const Color team = kTeamColors[lobby.colors[i] % kColorCount];
        Panel(r, here ? Mix(ink::Panel, team, .14f) : Alpha(ink::Panel, .6f), mine ? ink::Gold : here ? team : ink::Line);
        if (!here) { Text("Libre", r.x + 47, r.y + 25, 10, {112, 104, 150, 255}, Align::Center); continue; }
        Hero(FromWire(lobby.outfits[i]), lobby.colors[i], {r.x + 24, r.y + 44}, 1.6f, PoseIdle + (std::fmod(time_ + i * .2f, .9f) > .45f));
        Text(i == 0 ? "Anfitrión" : mine ? "Tú" : "Listo", r.x + 88, r.y + 7, 10, i == 0 ? ink::Gold : ink::Good, Align::Right);
        if (i > 0 && (host || mine)) {
            const int q = session_.Quality(i); const Color c = q >= 3 ? ink::Good : q == 2 ? ink::Gold : ink::Bad;
            for (int b = 0; b < 3; ++b) DrawRectangleRec({r.x + 76 + b * 4, r.y + 34 - b * 3.0f, 3, 3 + b * 3.0f}, b < q ? c : Color{74, 66, 104, 255});
            Text(TextFormat("%d ms", session_.PingOf(i)), r.x + 73, r.y + 27, 10, c, Align::Right);
        }
        Text(lobby.names[i], r.x + 47, r.y + 47, 10, WHITE, Align::Center);
    }
    ChatBox({22, 182, 397, 118}, true);

    // A guest sees the arena the host made; it travels with the room.
    const Arena* theirs = !host && lobby.arena == net::CUSTOM_ARENA ? session_.HostArena() : nullptr;
    if (theirs && guestVersion_ != session_.hostArenaVersion) { if (guestPreview_.id) UnloadRenderTexture(guestPreview_); guestPreview_ = MakePreview(*theirs); guestVersion_ = session_.hostArenaVersion; }
    const int arena = std::clamp<int>(lobby.arena, 0, static_cast<int>(host ? arenas_.size() : kArenaCount) - 1);
    theme_ = static_cast<int>(theirs ? theirs->theme : arenas_[arena].theme);
    MatchConfig c; c.arena = arena; c.skill = static_cast<BotSkill>(std::min<int>(lobby.skill, 2)); c.mode = static_cast<GameMode>(std::min<int>(lobby.mode, kModeCount - 1)); c.totalFighters = std::clamp<int>(lobby.fighters, 4, MostFighters(c.mode));
    const MatchConfig before = c;
    if (theirs) ArenaCard(50, *theirs, &guestPreview_, {428, 52, 190, 122}, false, false);
    else if (!host && lobby.arena == net::CUSTOM_ARENA) { Panel({428, 52, 190, 122}); Text("Recibiendo la arena...", 523, 106, 10, ink::Dim, Align::Center); }
    else ArenaCard(50, arena, {428, 52, 190, 122}, false, false);
    if (host) {
        const int count = static_cast<int>(arenas_.size());
        if (ui_.Button(51, {432, 84, 20, 24}, "<")) c.arena = (arena + count - 1) % count;
        if (ui_.Button(52, {594, 84, 20, 24}, ">")) c.arena = (arena + 1) % count;
    }
    Panel({428, 182, 190, 118});
    Text("Modo", 438, 192, 10, ink::Dim); Text(ModeName(c.mode), 538, 192, 10, ink::Gold, Align::Center);
    if (host) {
        const int mode = static_cast<int>(c.mode);
        if (ui_.Button(61, {474, 188, 20, 18}, "<")) c.mode = static_cast<GameMode>((mode + kModeCount - 1) % kModeCount);
        if (ui_.Button(62, {584, 188, 20, 18}, ">")) c.mode = static_cast<GameMode>((mode + 1) % kModeCount);
    }
    Text("Bots", 438, 214, 10, ink::Dim);
    if (host) { for (int i = 0; i < 3; ++i) if (ui_.Button(53 + i, {438 + i * 58.0f, 227, 54, 18}, kSkillNames[i], Look::Tab, static_cast<int>(c.skill) == i)) c.skill = static_cast<BotSkill>(i); }
    else Text(kSkillNames[static_cast<int>(c.skill)], 474, 214, 10);
    Text("Luchadores", 438, 258, 10, ink::Dim);
    if (host) {
        const int mode = static_cast<int>(c.mode), step = Profile::Step(mode), least = std::max(4, Profile::Least(mode)), most = MostFighters(c.mode);
        if (c.mode != before.mode) c.totalFighters = std::max(4, profile_.Fighters(mode));  // each kind of match remembers its own
        if (ui_.Button(56, {510, 254, 22, 18}, "-", Look::Normal, false, c.totalFighters > least)) c.totalFighters = std::max(least, c.totalFighters - step);
        if (ui_.Button(57, {584, 254, 22, 18}, "+", Look::Normal, false, c.totalFighters < most)) c.totalFighters = std::min(most, c.totalFighters + step);
    }
    Text(TextFormat("%d", c.totalFighters), 558, 253, 20, WHITE, Align::Center);
    Text(host ? "Tú eliges las reglas" : "El anfitrión elige las reglas", 438, 280, 10, {112, 104, 150, 255});
    if (host) {
        if (c.arena != before.arena || c.skill != before.skill || c.totalFighters != before.totalFighters || c.mode != before.mode) { profile_.mode = static_cast<int>(c.mode); profile_.arena = c.arena; profile_.skill = static_cast<int>(c.skill); profile_.Fighters(profile_.mode) = c.totalFighters; session_.SetLobby(c); }
        const auto& room = session_.host()->Room(); const std::string code = session_.host()->RoomCode();
        Panel({22, 306, 397, 42}, Alpha(ink::Night, .9f), room.Announced() ? ink::Gold : ink::Line);
        Text("Código de la sala", 32, 312, 10, ink::Dim); Text(code.empty() ? "---- ----" : code.c_str(), 32, 324, 20, room.Announced() ? ink::Gold : ink::Dim);
        if (ui_.Button(58, {150, 316, 84, 22}, "Copiar", Look::Primary, false, !code.empty())) { SetClipboardText(code.c_str()); notice_ = "¡Copiado! Mándalo a tus amigos"; status_ = 2.5f; }
        const std::string tail = session_.host()->GetTailscaleIP(), direct = (tail.empty() ? session_.host()->GetLanIP() : tail) + (session_.host()->GetPort() == net::DEFAULT_PORT ? "" : ":" + std::to_string(session_.host()->GetPort()));
        if (status_ > 0) Text(notice_.c_str(), 242, 313, 10, ink::Good);
        else if (room.Announced()) Text(room.StrictRouter() ? "Tu red es estricta: puede fallar" : "Listo para recibir amigos", 242, 313, 10, room.StrictRouter() ? ink::Gold : ink::Good);
        else Text(room.MailboxFailed() ? "Sin internet: solo en tu casa" : "Preparando el código...", 242, 313, 10, room.MailboxFailed() ? ink::Bad : ink::Sky);
        Text(((tail.empty() ? "En casa: " : "Tailscale: ") + direct).c_str(), 242, 329, 10, {112, 104, 150, 255});
        if (ui_.Button(60, {428, 308, 190, 36}, "EMPEZAR", Look::Primary)) { c.seed = static_cast<uint32_t>(GetRandomValue(1, 2000000000)); profile_.Save(); session_.HostStart(c); }
    } else {
        const char* text = lobby.inMatch ? "Hay una partida en curso. Entras en la siguiente" : "Esperando a que el anfitrión empiece";
        Text((std::string(text) + std::string(1 + static_cast<int>(time_ * 2) % 3, '.')).c_str(), 22, 320, 10, WHITE);
        Text("Caben 8 personas y los demás son bots", 618, 320, 10, ink::Dim, Align::Right);
    }
}

void Coliseum::ArsenalPage() {
    Header("ARSENAL", Page::Home);
    static const char* const tabs[3] = {"50 armas", "50 mejoras", "18 combos"};
    for (int i = 0; i < 3; ++i) if (ui_.Button(80 + i, {170 + i * 102.0f, 48, 96, 20}, tabs[i], Look::Tab, tab_ == i)) tab_ = i;
    static int picked[3] = {0, 0, 0};
    const Rectangle side{446, 78, 172, 268};
    if (tab_ < 2) {
        const int count = tab_ ? static_cast<int>(P_COUNT) : kWeaponCount, cols = tab_ ? 10 : 7; const float cw = tab_ ? 41 : 59, ch = tab_ ? 52 : 33;
        if (tab_) SortTabs(83, 480 - 74, 18);
        for (int k = 0; k < count; ++k) {
            const int i = tab_ ? PerkOrder(perkSort_)[k] : k;
            const Rectangle r{22 + (k % cols) * cw, 78 + (k / cols) * ch, cw - 5, ch - 5}; const bool over = ui_.Hover(r);
            if (over && picked[tab_] != i) { picked[tab_] = i; sfx_.Play(Snd::Hover); }
            const Color rc = RarityColor(tab_ ? PerkInfo(i).rarity : Weapon(i).rarity); const bool sel = picked[tab_] == i;
            DrawRectangleRec({r.x, r.y, r.width, r.height}, sel ? WHITE : Mix({12, 9, 24, 255}, rc, .55f)); DrawRectangleRec({r.x + 1, r.y + 1, r.width - 2, r.height - 2}, Mix(ink::Night, rc, sel ? .32f : .14f));
            if (tab_) art_.DrawPerkIcon(i, {r.x + (r.width - 24) * .5f, r.y + (r.height - 24) * .5f}, 2, WHITE, rc); else art_.DrawWeaponIcon(i, {r.x + 4, r.y + 3, r.width - 8, r.height - 6});
        }
        Panel(side);
        if (tab_ == 0) {
            const WeaponDef& w = Weapon(picked[0]); const Color rc = RarityColor(w.rarity);
            DrawRectangleRec({side.x + 8, side.y + 8, 156, 58}, Mix(ink::Night, rc, .16f)); art_.DrawWeaponIcon(picked[0], {side.x + 22, side.y + 12, 128, 50});
            Text(w.name, side.x + 10, side.y + 74, 10, WHITE); Text(TextFormat("%s · %s", RarityName(w.rarity), WeaponClassName(w.cls)), side.x + 10, side.y + 88, 10, rc);
            const float used = Wrapped(w.blurb, {side.x + 10, side.y + 106, 152, 40}, 10, ink::Dim);
            const float perShot = w.damage * w.pellets, dps = perShot * w.burst / std::max(.05f, w.cooldown), range = std::min(w.speed * w.life, 1500.0f);
            float y = side.y + 116 + used;
            for (const auto& [label, value, text] : {std::tuple<const char*, float, std::string>{"Daño", perShot / 110, w.pellets > 1 ? TextFormat("%d x %d", static_cast<int>(w.damage), w.pellets) : TextFormat("%d", static_cast<int>(w.damage))},
                     {"Por segundo", dps / 190, TextFormat("%d", static_cast<int>(dps))}, {"Alcance", range / 1500, range < 200 ? "corto" : range < 700 ? "medio" : "largo"}, {"Cargador", w.mag / 80.0f, TextFormat("%d", w.mag)}}) {
                Text(label, side.x + 10, y, 10, ink::Dim); Text(text.c_str(), side.x + 162, y, 10, WHITE, Align::Right); Bar({side.x + 11, y + 13, 150, 4}, value, rc); y += 25;
            }
        } else {
            const int id = picked[1]; const PerkDef& p = PerkInfo(id); const Color rc = RarityColor(p.rarity);
            art_.DrawPerkIcon(id, {side.x + 62, side.y + 12}, 4, WHITE, rc);
            Text(p.name, side.x + 86, side.y + 70, 10, WHITE, Align::Center); Text(TextFormat("%s · %s", RarityName(p.rarity), PerkGroupName(p.group)), side.x + 86, side.y + 84, 10, rc, Align::Center);
            const float used = Wrapped(p.effect, {side.x + 12, side.y + 104, 148, 40}, 10, {226, 220, 244, 255}, Align::Center);
            Text(TextFormat("Se acumula hasta %d", p.maxStacks), side.x + 86, side.y + 110 + used, 10, ink::Dim, Align::Center);
            float y = side.y + 136 + used; bool any = false;
            for (int c = 0; c < C_COUNT; ++c) { const ComboDef& k = ComboInfo(c); if (k.a != id && k.b != id) continue; if (!any) { Text("Hace combo con", side.x + 12, y, 10, ink::Gold); y += 15; any = true; }
                const int other = k.a == id ? k.b : k.a; art_.DrawPerkIcon(other, {side.x + 12, y}, 1, WHITE, RarityColor(PerkInfo(other).rarity)); Text(PerkInfo(other).name, side.x + 30, y + 1, 10, WHITE); Text(k.name, side.x + 30, y + 13, 10, {255, 150, 230, 255}); y += 28; }
        }
    } else {
        for (int c = 0; c < C_COUNT; ++c) {
            const ComboDef& k = ComboInfo(c); const Rectangle r{22 + (c % 2) * 300.0f, 76 + (c / 2) * 31.0f, 296, 28}; const bool over = ui_.Hover(r);
            DrawRectangleRec(r, over ? Color{96, 40, 92, 255} : Alpha(ink::Panel, .95f)); DrawRectangleRec({r.x, r.y, 2, r.height}, {255, 120, 220, 255});
            int x = 0; for (const auto& [perk, need] : {std::pair<int, int>{k.a, k.needA}, {k.b, k.needB}}) { art_.DrawPerkIcon(perk, {r.x + 8 + x, r.y + 5}, 1.5f, WHITE, RarityColor(PerkInfo(perk).rarity)); if (need > 1) OutlinedText(TextFormat("x%d", need), r.x + 28 + x, r.y + 16, 10, ink::Gold, Align::Right); x += 26; }
            Text(k.name, r.x + 64, r.y + 3, 10, {255, 170, 236, 255});
            if (over) Text((std::string(PerkInfo(k.a).name) + " + " + PerkInfo(k.b).name).c_str(), r.x + 64, r.y + 15, 10, WHITE);
            else { BeginScissorMode(static_cast<int>(r.x) + 64, static_cast<int>(r.y), 230, 28); Text(k.effect, r.x + 64, r.y + 15, 10, ink::Dim); EndScissorMode(); }
        }
    }
}

void Coliseum::ModesPage() {
    Header("MÁS MODOS", Page::Home);
    struct Mode { const char *name, *text, *button; Action action; Color color; };
    static const Mode modes[3] = {{"ARENA CLÁSICA", "El modo original: tú contra los bots en mapas pequeños. También juega los mapas que hagas en el editor.", "Elegir mapa", Action::ClassicArena, {92, 170, 250, 255}},
        {"SIN FIN", "Corre hacia la derecha por un mapa que nunca se acaba y aguanta lo más que puedas.", "Jugar", Action::Endless, {92, 222, 132, 255}},
        {"EDITOR", "Construye arenas para el Coliseo, pruébalas al momento y juégalas con tus amigos.", "Abrir editor", Action::None, {255, 180, 72, 255}}};
    for (int i = 0; i < 3; ++i) {
        const Rectangle r{30 + i * 197.0f, 70, 186, 230}; Panel(r, Mix(ink::Panel, modes[i].color, .08f), Mix(ink::Line, modes[i].color, .5f));
        BeginBlendMode(BLEND_ADDITIVE); art_.DrawGlow({r.x + 93, r.y + 56}, 56, Alpha(modes[i].color, .4f)); EndBlendMode();
        const int who[3] = {0, 1, 2}, pose[3] = {PoseIdle, PoseRun + static_cast<int>(time_ * 13) % kRunFrames, PoseJump};
        art_.DrawCharacter(Outfit::Set(who[i]), i * 2, pose[i], {r.x + 93, r.y + 92}, false, WHITE, 3);
        Title(modes[i].name, r.x + 93, r.y + 106, 20, Align::Center, WHITE, modes[i].color);
        Wrapped(modes[i].text, {r.x + 14, r.y + 136, 158, 60}, 10, {214, 206, 238, 255}, Align::Center);
        if (ui_.Button(100 + i, {r.x + 23, r.y + 196, 140, 24}, modes[i].button, Look::Primary)) {
            if (modes[i].action != Action::None) action_ = modes[i].action;
            else { if (!editor_.Ready()) editor_.Open(RandomArena(static_cast<uint32_t>(GetRandomValue(1, 2000000000)), 170, 70, Theme::Jungle)); editor_.arena.map.name = "Mi arena"; Go(Page::Editor); }
        }
    }
    if (ui_.Button(103, {30, 310, 186, 20}, "Editor clásico (mapas pequeños)")) action_ = Action::ClassicEditor;
}

void Coliseum::EditorPage(float dt) {
    switch (editor_.Frame(dt, custom_, arenas_, UserDataDir() / "arenas")) {
        case ArenaEditor::Result::Back: ReloadArenas(); Go(Page::Modes); break;
        case ArenaEditor::Result::Saved: ReloadArenas(); break;
        case ArenaEditor::Result::Play: testing_ = true; StartOffline(); break;
        default: break;
    }
}

void Coliseum::AudioOptions(float x, float y, float w) {
    struct Row { const char* label; float* value; };
    float shake = profile_.shake / 100.0f;
    const Row rows[3] = {{"Música", &settings_.music}, {"Efectos", &settings_.sfx}, {"Sacudida de cámara", &shake}};
    const int dragging = ui_.drag;
    for (int i = 0; i < 3; ++i) {
        const float ry = y + i * 34; Text(rows[i].label, x, ry, 10); Text(TextFormat("%d%%", static_cast<int>(std::lround(*rows[i].value * 100))), x + w, ry, 10, ink::Gold, Align::Right);
        if (ui_.Slider(110 + i, {x, ry + 15, w, 7}, *rows[i].value, 0, 1)) { profile_.shake = static_cast<int>(std::lround(shake * 100)); ApplySettings(); }
    }
    if (dragging >= 110 && ui_.drag < 0) { settings_.Save(); profile_.Save(); }  // released
}

void Coliseum::OptionsPage() {
    Title("OPCIONES", 320, 12, 30);
    if (ui_.Button(1, {14, 14, 76, 22}, "< Volver") || Escape()) { Go(optionsBack_); return; }
    Panel({40, 60, 270, 200}); Text("Sonido y pantalla", 56, 72, 10, ink::Gold);
    AudioOptions(56, 94, 238);
    if (touch_) {
        Text("Todo se guarda solo", 175, 244, 10, {112, 104, 150, 255}, Align::Center);
        Panel({330, 60, 270, 200}); Text("Controles", 346, 72, 10, ink::Gold);
        Wrapped("Izquierda: caminar. Hacia abajo te bajas de una plataforma. Derecha: apuntar; empújala hasta el borde para disparar, o dale un toque para tirarle al más cercano.", {346, 92, 238, 60}, 10, ink::Text);
        Wrapped("Toca tu arma para cambiarla. Dash y Abrir aparecen cuando los puedes usar.", {346, 158, 238, 40}, 10, ink::Dim);
        if (ui_.Button(116, {346, 214, 238, 30}, "Acomodar los controles", Look::Primary)) hud_ = true;
        return;
    }
    if (ui_.Button(115, {56, 208, 238, 26}, IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE) ? "Pasar a ventana (F11)" : "Pantalla completa (F11)")) ToggleBorderlessWindowed();
    Panel({330, 60, 270, 270}); Text("Controles", 346, 72, 10, ink::Gold);
    static const char* const keys[][2] = {{"A  D", "Moverte"}, {"W / Espacio", "Saltar"}, {"S", "Bajar de una plataforma"}, {"Shift", "Dash (cuando lo consigas)"}, {"Clic", "Disparar"}, {"Clic derecho", "Escudo"}, {"E", "Abrir cofre o tomar arma"}, {"B", "Elegir armas (Deathmatch)"}, {"Q / Rueda", "Cambiar de arma"}, {"R", "Recargar"}, {"1  2  3", "Elegir mejora"}, {"Tab", "Tabla de luchadores"}, {"T", "Chat en línea"}, {"Esc", "Pausa"}};
    float y = 92; for (const auto& k : keys) { Keycap(k[0], 346, y); Text(k[1], 440, y + 2, 10); y += 17; }
    Text("Todo se guarda solo", 175, 244, 10, {112, 104, 150, 255}, Align::Center);
}

FighterInput Coliseum::ReadControls() {
    FighterInput in = counters_;
    in.aim = view_.ToWorld({ui_.mouse.x * kViewW / kUiW, ui_.mouse.y * kViewH / kUiH});
    if (touch_) { const Vector2 c = session_.match.fighters[session_.me()].Center(); in.aim = {c.x + lastAim_.x * 160, c.y + lastAim_.y * 160}; }
    if (paused_ || chatting_) return in;
    in.move = static_cast<float>(IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) - static_cast<float>(IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT));
    in.jump = IsKeyDown(KEY_SPACE) || IsKeyDown(KEY_W) || IsKeyDown(KEY_UP); in.down = IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN);
    in.dash = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT); in.fire = ui_.down && fade_ <= 0 && !OverPanel(); in.shield = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
    if (IsKeyPressed(KEY_E)) ++counters_.interact;
    if (IsKeyPressed(KEY_Q) || GetMouseWheelMove() != 0) ++counters_.swap;
    if (IsKeyPressed(KEY_R)) ++counters_.reload;
    if (touch_) TouchControls(in);
    const royale::Match& m = session_.match; const Fighter& f = m.fighters[session_.me()];
    if (m.config.mode == GameMode::Deathmatch) {  // ask again until the host agrees
        for (int h = 0; h < 2 && resend_ <= 0 && f.alive && !m.over; ++h) if (f.weapons[h] != profile_.loadout[h]) { counters_.choice = static_cast<uint8_t>(profile_.loadout[h] | h << 7); ++counters_.choose; resend_ = .35f; }
    } else if (view_.watching < 0) for (int i = 0; i < 3; ++i) if (IsKeyPressed(KEY_ONE + i) || IsKeyPressed(KEY_KP_1 + i) || (touch_ && now_.card == i)) { counters_.choice = static_cast<uint8_t>(i); ++counters_.choose; }
    in.interact = counters_.interact; in.swap = counters_.swap; in.reload = counters_.reload; in.choose = counters_.choose; in.choice = counters_.choice;
    return in;
}

void Coliseum::PlayingPage(float dt) {
    royale::Match& m = session_.match; const int me = session_.me(); const Fighter& f = m.fighters[me];
    const bool out = !f.alive && f.respawn <= 0, finished = m.over && overTime_ > 2.2f;
    const GameMode mode = m.config.mode;
    if (!paused_ && !chatting_ && !m.over && ((mode == GameMode::Test && IsKeyPressed(KEY_F1)) || (mode == GameMode::Deathmatch && IsKeyPressed(KEY_B)) || now_.panel)) { panel_ = !panel_; ui_.Click(); }
    if (panel_ && BackPressed()) { panel_ = false; }
    else if (chatting_ && BackPressed()) { chatting_ = false; chatText_.clear(); ui_.focus = -1; }
    else if ((BackPressed() || now_.pause) && !finished && !hud_) { paused_ = !paused_; ui_.focus = ui_.drag = -1; }
    else if ((IsKeyPressed(KEY_T) || now_.chat) && session_.Online() && !paused_ && !chatting_) { chatting_ = true; while (GetCharPressed() > 0) {} }
    if (out && !m.over && !chatting_) {
        const int step = touch_ && now_.freePressed && !paused_ ? (now_.freeAt.x > PadWidth() * .5f ? 1 : -1) : IsKeyPressed(KEY_D) - IsKeyPressed(KEY_A);
        for (int k = 1; step && k <= kContestants; ++k) { const int i = ((view_.watching < 0 ? me : view_.watching) + step * k + kContestants * 2) % kContestants; if (m.fighters[i].active && m.fighters[i].alive) { view_.watching = i; break; } }
    }
    resend_ -= dt; view_.lean = panel_ && mode == GameMode::Test && !paused_ ? 126.0f : 0.0f;
    const bool frozen = paused_ && !session_.Online();
    if (!frozen) {
        const FighterInput in = ReadControls();
        // Once eliminated there is nobody to wait for offline: hold to skip ahead.
        const int speed = out && !m.over && !session_.Online() && (IsKeyDown(KEY_SPACE) || (touch_ && now_.freeTime > .4f)) ? 6 : 1;
        // On a phone the camera looks where the stick points.
        const Vector2 look = touch_ ? Vector2{kViewW * .5f + now_.aim.x * 95, kViewH * .5f + now_.aim.y * 70} : Vector2{ui_.mouse.x * kViewW / kUiW, ui_.mouse.y * kViewH / kUiH};
        for (int i = 0; i < speed; ++i) { session_.Update(in, dt);
            for (const Event& e : session_.events) if (e.type == EventType::Kill && e.b == me && e.a >= kContestants && e.a < kMaxFighters && m.fighters[e.a].kind >= K_Brute) ++bossKills_;
            view_.Consume(m, session_.events, me); session_.events.clear(); session_.BeginPicture(); view_.Update(m, me, look, dt); session_.EndPicture(); }
        session_.watch = out ? view_.watching : -1;
        if (m.over) overTime_ += dt;
    }
    if (m.over && !recorded_) {
        recorded_ = true; const bool won = m.winner == me;
        panel_ = false;
        if (!testing_ && mode != GameMode::Test) { EarnCoins(m, me); ++profile_.matches; profile_.kills += f.kills; profile_.wins += won; newRecord_ = f.kills > profile_.best && f.kills > 0; profile_.best = std::max(profile_.best, f.kills); profile_.Save(); }
        sfx_.Play(won ? Snd::Win : Snd::Last); if (won) sfx_.Play(Snd::Cheer, .7f); view_.Say(won ? "¡VICTORIA!" : m.winner >= 0 ? "Ganó " + m.fighters[m.winner].name : "Nadie quedó en pie", won ? (mode == GameMode::Chaos ? "Eres el último en pie" : "Llegaste primero a la meta") : TextFormat("Quedaste en el lugar %d", std::max(1, f.place)), won ? ink::Gold : ink::Sky, 3);
    }
    // How good the connection of each person is, in the corner below the map.
    view_.links.clear();
    if (session_.mode() == Session::Mode::Client) view_.links.push_back({"Tu conexión", session_.Ping(), session_.Quality(me)});
    else if (session_.host()) for (const auto& p : session_.host()->GetPlayers()) if (p.slot > 0) view_.links.push_back({p.name, session_.PingOf(p.slot), session_.Quality(p.slot)});
    if (session_.chat.size() != chatSeen_) { chatSeen_ = session_.chat.size(); chatT_ = 8; }
    chatT_ = std::max(0.0f, chatT_ - dt);
}

void Coliseum::PauseMenu() {
    DrawRectangle(0, 0, kUiW, kUiH, Alpha({10, 6, 22, 255}, .62f));
    Title("PAUSA", 320, 42, 30);
    if (session_.Online()) Text("En línea la partida sigue mientras estás aquí", 320, 78, 10, ink::Gold, Align::Center);
    Panel({210, 94, 220, 224});
    if (ui_.Button(120, {226, 108, 188, 30}, "Seguir", Look::Primary)) paused_ = false;

    AudioOptions(226, 154, 188);
    if (touch_) { if (ui_.Button(123, {226, 260, 188, 20}, "Acomodar los controles")) hud_ = true; }
    else if (ui_.Button(121, {226, 260, 188, 20}, IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE) ? "Pasar a ventana" : "Pantalla completa")) ToggleBorderlessWindowed();
    if (ui_.Button(122, {226, 288, 188, 20}, session_.mode() == Session::Mode::Host ? "Terminar partida" : "Salir de la partida", Look::Danger)) {
        paused_ = false;
        if (session_.mode() == Session::Mode::Host) { session_.BackToLobby(); Go(Page::Lobby); }
        else { const bool online = session_.Online(); session_.Leave(); Go(online ? Page::Online : testing_ ? Page::Editor : Page::Home); testing_ = false; }
    }
}

void Coliseum::Results() {
    const royale::Match& m = session_.match; const int me = session_.me(); const Fighter& f = m.fighters[me]; const bool won = m.winner == me;
    const float in = std::clamp((overTime_ - 2.2f) * 4, 0.0f, 1.0f);
    DrawRectangle(0, 0, kUiW, kUiH, Alpha({10, 6, 22, 255}, .74f * in));
    if (in < .6f) return;
    if (won) Title("¡VICTORIA!", 320, 14, 40); else Title(TextFormat("LUGAR %d", std::max(1, f.place)), 320, 14, 40, Align::Center, WHITE, {150, 170, 240, 255});
    Panel({22, 66, 176, 234});
    if (m.winner >= 0) {
        const Fighter& w = m.fighters[m.winner]; const Color team = kTeamColors[w.color];
        Text(m.config.mode == GameMode::Chaos ? "Último en pie" : "Primer lugar", 110, 76, 10, ink::Gold, Align::Center);
        BeginBlendMode(BLEND_ADDITIVE); art_.DrawGlow({110, 160}, 80, Alpha(team, .5f)); EndBlendMode();
        Hero(w.outfit, w.color, {110, 226 - std::fabs(std::sin(time_ * 4)) * 10}, 5, std::fabs(std::sin(time_ * 4)) > .3f ? PoseJump : PoseIdle);
        Text(w.name.c_str(), 110, 240, 20, WHITE, Align::Center);
        Text(TextFormat("%d kills  ·  %s", w.kills, Weapon(std::max(0, w.WeaponId())).name), 110, 266, 10, ink::Dim, Align::Center);
    } else Text("Todos cayeron", 110, 170, 10, ink::Dim, Align::Center);
    Panel({208, 66, 196, 234}); Text("Tu partida", 220, 76, 10, ink::Gold);
    const int minutes = static_cast<int>(m.time) / 60, seconds = static_cast<int>(m.time) % 60;
    float y = 94;
    for (const auto& [label, value] : {std::pair<const char*, std::string>{"Kills", std::to_string(f.kills) + (newRecord_ ? "  ¡récord!" : "")}, {"Daño", std::to_string(static_cast<int>(f.damageDone))}, {"Duración", TextFormat("%d:%02d", minutes, seconds)}}) { Text(label, 220, y, 10, ink::Dim); Text(value.c_str(), 392, y, 10, WHITE, Align::Right); y += 15; }
    y += 4; float x = 220;
    for (int c = 0; c < C_COUNT; ++c) if (f.stats.Has(static_cast<Combo>(c))) { const char* n = ComboInfo(c).name; const float w = TextWidth(n) + 8; if (x + w > 394) { x = 220; y += 15; } DrawRectangleRec({x, y, w, 13}, {120, 26, 98, 255}); Text(n, x + 4, y + 2, 10, {255, 214, 246, 255}); x += w + 3; }
    if (x > 220) { x = 220; y += 18; }
    for (int p = 0; p < P_COUNT; ++p) if (f.perks[p]) { if (x > 376) { x = 220; y += 19; } if (y > 280) break; DrawRectangleRec({x, y, 16, 16}, ink::Night); art_.DrawPerkIcon(p, {x + 2, y + 2}, 1, WHITE, RarityColor(PerkInfo(p).rarity)); if (f.perks[p] > 1) OutlinedText(TextFormat("%d", f.perks[p]), x + 17, y + 7, 10, ink::Gold, Align::Right); x += 19; }
    Panel({414, 66, 204, 234}); Text("Tabla", 426, 76, 10, ink::Gold); Text("Kills", 560, 76, 10, ink::Dim, Align::Right); Text("Daño", 608, 76, 10, ink::Dim, Align::Right);
    if (coinsWon_) {
        DrawRectangleRec({22, 46, 176, 16}, Alpha(ink::Night, .9f)); Text(TextFormat("+%d monedas", coinsWon_), 110, 49, 10, ink::Gold, Align::Center);
        if (giftSlot_ >= 0) { DrawRectangleRec({414, 46, 204, 16}, Alpha(ink::Night, .9f)); Text(TextFormat("¡Desbloqueaste ropa de %s!", kCharacterNames[giftId_]), 516, 49, 10, ink::Good, Align::Center); }
    }
    std::vector<int> order; for (int i = 0; i < kContestants; ++i) if (m.fighters[i].active || m.fighters[i].place > 0) order.push_back(i);
    std::sort(order.begin(), order.end(), [&](int a, int b) { const int pa = a == m.winner ? 0 : m.fighters[a].place, pb = b == m.winner ? 0 : m.fighters[b].place; return pa < pb; });
    const int mine = static_cast<int>(std::find(order.begin(), order.end(), me) - order.begin()); constexpr int rows = 11;
    if (static_cast<int>(order.size()) > rows) { if (mine >= rows) order[rows - 1] = me; order.resize(rows); }  // the first ones and you
    y = 92; for (size_t k = 0; k < order.size(); ++k) { const Fighter& o = m.fighters[order[k]]; if (order[k] == me) DrawRectangleRec({418, y - 2, 196, 15}, Alpha(ink::Gold, .25f)); Text(TextFormat("%d", order[k] == me ? mine + 1 : static_cast<int>(k) + 1), 438, y, 10, k ? ink::Dim : ink::Gold, Align::Right); Text(o.name.c_str(), 444, y, 10, Mix(kTeamColors[o.color], WHITE, .4f)); Text(TextFormat("%d", o.kills), 560, y, 10, WHITE, Align::Right); Text(TextFormat("%d", static_cast<int>(o.damageDone)), 608, y, 10, WHITE, Align::Right); y += 18; }
    if (session_.mode() == Session::Mode::Offline) {
        if (ui_.Button(130, {208, 312, 196, 34}, "OTRA PARTIDA", Look::Primary) || IsKeyPressed(KEY_ENTER)) { StartOffline(); return; }
        if (ui_.Button(131, {22, 318, 176, 24}, testing_ ? "Volver al editor" : "Menú principal") || Escape()) { session_.Leave(); Go(testing_ ? Page::Editor : Page::Home); testing_ = false; return; }
        if (!testing_ && ui_.Button(132, {414, 318, 204, 24}, "Cambiar arena")) { session_.Leave(); Go(Page::Setup); }
    } else if (session_.mode() == Session::Mode::Host) {
        if (ui_.Button(133, {208, 312, 196, 34}, "VOLVER A LA SALA", Look::Primary) || IsKeyPressed(KEY_ENTER)) { session_.BackToLobby(); Go(Page::Lobby); }
    } else {
        Text("Esperando a que el anfitrión vuelva a la sala", 320, 316, 10, WHITE, Align::Center);
        if (ui_.Button(134, {232, 330, 176, 22}, "Salir")) { session_.Leave(); Go(Page::Online); }
    }
}

float Coliseum::PadWidth() const { return static_cast<float>(GetScreenWidth()) / (Fit(kUiW, kUiH).height / kUiH); }

// Fingers become a pointer for the menus and controls for the match.
void Coliseum::ReadFingers(const std::vector<Finger>* fake, float dt) {
    const Rectangle fit = Fit(kUiW, kUiH); const float unit = fit.height / kUiH, width = PadWidth(), side = (width - kUiW) * .5f;
    std::vector<Finger> fingers;
    if (fake) fingers = *fake;
    else {
        for (int i = 0; i < std::min(GetTouchPointCount(), 10); ++i) { const Vector2 at = GetTouchPosition(i); fingers.push_back({GetTouchPointId(i), {at.x / unit, (at.y - fit.y) / unit}}); }
        if (!kMobile && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) { const Vector2 at = GetMousePosition(); fingers.assign(1, {1, {at.x / unit, (at.y - fit.y) / unit}}); }
    }
    context_ = {}; context_.playing = page_ == Page::Playing && !paused_ && !hud_ && !chatting_ && !(session_.match.over && overTime_ > 2.2f);
    if (page_ == Page::Playing) {
        const royale::Match& m = session_.match; const int me = session_.me(); const Fighter& f = m.fighters[me];
        context_.dead = !f.alive; context_.dash = f.stats.dashCharges > 0; context_.dashes = f.body.dashes;
        context_.dashFill = 1 - f.body.dashCooldown / (kDashRefill * f.stats.dashCooldown);
        context_.chest = f.alive && m.NearChest(me) >= 0; context_.use = context_.chest || (f.alive && m.NearDrop(me) >= 0);
        context_.panel = !m.over && (m.config.mode == GameMode::Test || m.config.mode == GameMode::Deathmatch); context_.chat = session_.Online();
        if (panel_) { const Rectangle r = PanelRect(); context_.covered = {r.x + side, r.y, r.width, r.height}; }
        if (!f.offers.empty() && view_.watching < 0) for (int i = 0; i < 3; ++i) { Rectangle r = royale::View::OfferCard(i); r.x += side; if (f.offers.front().perks[i] < P_COUNT) context_.cards.push_back(r); }
    }
    now_ = pad_.Update(fingers, width, context_, dt);
    ui_.mouse = now_.free ? Vector2{now_.freeAt.x - side, now_.freeAt.y} : Vector2{-50, -50}; ui_.pressed = now_.freePressed; ui_.down = now_.free;
    view_.touch = true;
    const Rectangle health = pad_.Box(TouchPad::Health, width), weapon = pad_.Box(TouchPad::Weapon, width);
    view_.healthAt = {std::floor(health.x - side), std::floor(health.y)}; view_.weaponAt = {std::floor(weapon.x - side), std::floor(weapon.y)};
}

void Coliseum::TouchControls(FighterInput& in) {
    const royale::Match& m = session_.match; const int me = session_.me(); const Fighter& f = m.fighters[me]; const Vector2 c = f.Center();
    in.move = now_.move.x; in.jump = now_.jump; in.down = now_.down; in.dash = now_.dash; in.shield = now_.shield; in.fire = now_.fire && fade_ <= 0;
    if (now_.aiming) lastAim_ = now_.aim; else if (!now_.quick && std::fabs(now_.move.x) > .3f) lastAim_ = {now_.move.x > 0 ? 1.0f : -1.0f, 0};
    // A light help: a thumb is away less precise than a mouse. It only snaps to
    // rivals in sight that are already close to where the stick points.
    int best = -1; float score = 1e9f;
    if (now_.quick || (now_.aiming && pad_.assist)) for (int i = 0; i < kMaxFighters; ++i) {
        const Fighter& e = m.fighters[i]; if (!e.active || !e.alive || !m.Foes(me, i)) continue;
        const Vector2 at = e.kind ? e.Heart() : e.Center(), d = Vector2Subtract(at, c); const float away = Vector2Length(d);
        if (away > 380 || away < 1 || !m.Sees(c, at)) continue;
        const float angle = std::acos(std::clamp(Vector2DotProduct(Vector2Scale(d, 1 / away), lastAim_), -1.0f, 1.0f));
        if (!now_.quick && angle > .20f + std::min(.25f, 12 / away)) continue;
        if (const float s = now_.quick ? away : angle; s < score) { score = s; best = i; }
    }
    in.aim = {c.x + lastAim_.x * 160, c.y + lastAim_.y * 160};
    if (best >= 0) { const Fighter& e = m.fighters[best]; in.aim = e.kind ? e.Heart() : e.Center(); if (now_.quick) lastAim_ = Vector2Normalize(Vector2Subtract(in.aim, c)); }
    if (now_.use) ++counters_.interact;
    if (now_.swap) ++counters_.swap;
    if (now_.reload) ++counters_.reload;
}

void Coliseum::HudEditorDrag() {
    if (CheckCollisionPointRec(ui_.mouse, kHudPanel) && ui_.pressed) return;
    if (ui_.drag >= 0) return;
    const float side = (PadWidth() - kUiW) * .5f;
    static bool dragging = false;
    if (ui_.pressed) dragging = true;
    pad_.Edit({ui_.mouse.x + side, ui_.mouse.y}, ui_.pressed, ui_.down && dragging, PadWidth());
    if (!ui_.down) dragging = false;
}

void Coliseum::HudEditor() {
    const Rectangle r = kHudPanel; const float x = r.x + 14, w = r.width - 28;
    Panel(r, ink::Panel, ink::Gold); Text("Arrastra cada control a su lugar", r.x + r.width * .5f, r.y + 8, 10, ink::Gold, Align::Center);
    Text("Transparencia", x, r.y + 26, 10); Text(TextFormat("%d%%", static_cast<int>(std::lround((1 - pad_.opacity) * 100))), x + w, r.y + 26, 10, ink::Gold, Align::Right);
    float clear = 1 - pad_.opacity; if (ui_.Slider(124, {x, r.y + 41, w, 7}, clear, 0, .8f)) pad_.opacity = 1 - clear;
    const int s = pad_.selected; const bool sized = s >= 0 && s < TouchPad::Health;
    Text(s < 0 ? "Toca un control para elegirlo" : TextFormat(sized ? "Tamaño: %s" : "%s", TouchPad::Name(s)), x, r.y + 60, 10, s < 0 ? ink::Dim : ink::Text);
    if (sized) { Text(TextFormat("%d%%", static_cast<int>(std::lround(pad_.places[s].size * 100))), x + w, r.y + 60, 10, ink::Gold, Align::Right); ui_.Slider(125, {x, r.y + 75, w, 7}, pad_.places[s].size, .6f, 1.8f); }
    auto toggle = [&](int id, float y, const char* label, bool& value) { Text(label, x, y + 5, 10); if (ui_.Button(id, {x + w - 46, y, 46, 18}, value ? "Sí" : "No", Look::Tab, value)) value = !value; };
    toggle(126, r.y + 94, "Ayuda de puntería", pad_.assist);
    toggle(127, r.y + 117, "Zurdo (cambia los lados)", pad_.lefty);
    toggle(128, r.y + 140, "Saltar con el joystick", pad_.stickJump);
    if (ui_.Button(129, {x, r.y + 178, 92, 24}, "Restaurar")) pad_.Reset();
    if (ui_.Button(130, {x + w - 96, r.y + 178, 96, 24}, "Listo", Look::Primary) || BackPressed()) { hud_ = false; pad_.selected = -1; pad_.Save(); }
}

Coliseum::Action Coliseum::Frame(float dt, const Pointer* fake, const std::vector<Finger>* fakeFingers) {
    time_ += dt; action_ = Action::None;
    fade_ = std::max(0.0f, fade_ - dt * 5); status_ = std::max(0.0f, status_ - dt);
    typing_ = ui_.focus >= 0;
    const Rectangle uiRect = Fit(kUiW, kUiH), worldRect = Fit(kViewW, kViewH);
    Pointer p;
    if (fake) p = *fake;
    else { const Vector2 at = GetMousePosition(); p = {{(at.x - uiRect.x) * kUiW / uiRect.width, (at.y - uiRect.y) * kUiH / uiRect.height}, IsMouseButtonPressed(MOUSE_BUTTON_LEFT), IsMouseButtonDown(MOUSE_BUTTON_LEFT)}; }
    ui_.mouse = {std::clamp(p.at.x, 0.0f, kUiW - 1.0f), std::clamp(p.at.y, 0.0f, kUiH - 1.0f)};
    ui_.pressed = p.pressed; ui_.down = p.down;
    if (touch_) ReadFingers(fakeFingers, dt);
    ui_.touch = touch_; ui_.Keys();
    ui_.dt = dt; ui_.time = time_; ui_.lastHot = ui_.hot; ui_.hot = -1; ui_.enabled = !hud_;

    // The session decides when matches begin and end, for hosts and guests alike.
    const bool wasOnline = session_.Online();
    session_.Poll();
    if (autoJoin_ > 0 && page_ == Page::Home) Go(Page::Online);
    if (wasOnline && !session_.Online() && page_ != Page::Home) { const std::string why = session_.error(); Go(Page::Online); notice_ = why.empty() ? "Se cerró la conexión" : why; session_.ClearError(); }
    if (page_ == Page::Online && session_.InLobby()) Go(Page::Lobby);
    if (page_ == Page::Playing && session_.mode() == Session::Mode::Client && !session_.playing()) Go(Page::Lobby);
    auto begin = [&] {
        if (!session_.started) return;
        session_.started = false; view_.Begin(session_.match, session_.me()); Go(Page::Playing);
        paused_ = chatting_ = recorded_ = false; overTime_ = 0; newRecord_ = 0; counters_ = {}; chatT_ = 0;
        bossKills_ = coinsWon_ = 0; giftSlot_ = -1; panelHand_ = 0; resend_ = 0; panel_ = session_.match.config.mode == GameMode::Test;
        sfx_.Play(Snd::Start, .8f);
    };
    begin();
    if (page_ == Page::Playing) PlayingPage(dt);
    else if (session_.playing() && session_.mode() == Session::Mode::Host) session_.Update({}, dt);
    sfx_.Ambient(page_ == Page::Playing ? static_cast<int>(session_.match.theme) : -1, paused_ ? .2f : .45f);

    BeginLayer(world_, false);
    const bool match = page_ == Page::Playing;
    if (match) { session_.BeginPicture(); view_.DrawWorld(session_.match, session_.me()); session_.EndPicture(); } else if (page_ == Page::Editor) view_.DrawBackdrop(editor_.arena.theme, {600, 0}, time_); else Background(dt);
    EndLayer(false);
    BeginLayer(canvas_, true);
    switch (page_) {
        case Page::Home: { const bool modal = updateT_ >= 0; if (modal) ui_.enabled = false; HomePage(); AutoUpdate(dt); break; }
        case Page::Setup: SetupPage(); break;
        case Page::Online: OnlinePage(); break;
        case Page::Lobby: LobbyPage(); break;
        case Page::Character: CharacterPage(); break;
        case Page::Draw: DrawPage(); break;
        case Page::Arsenal: ArsenalPage(); break;
        case Page::Modes: ModesPage(); break;
        case Page::Options: OptionsPage(); break;
        case Page::Editor: EditorPage(dt); break;
        case Page::Playing: {
            const royale::Match& m = session_.match; const Fighter& f = m.fighters[session_.me()];
            const bool results = m.over && overTime_ > 2.2f;
            if (!results) view_.DrawHud(m, session_.me(), paused_ || OverPanel() ? Vector2{-50, -50} : !touch_ ? ui_.mouse : now_.aiming ? view_.ToCanvas({f.Center().x + now_.aim.x * 95, f.Center().y + now_.aim.y * 95}) : Vector2{-50, -50}, (IsKeyDown(KEY_TAB) || now_.scores) && !chatting_);
            if (!f.alive && f.respawn <= 0 && !m.over && !paused_) Text(touch_ ? (session_.Online() ? "" : "Deja el dedo puesto para acelerar") : session_.Online() ? "Esc: salir de la partida" : "Mantén Espacio: acelerar     Esc: salir", 320, 290, 10, ink::Dim, Align::Center);
            if (session_.Online()) ChatBox({7, 190, 240, 112}, false);
            if (m.config.mode == GameMode::Deathmatch && !panel_ && !m.over && m.time < 12) Text(touch_ ? "Toca + para elegir tus armas" : "B: elige tus armas", 320, 306, 10, ink::Gold, Align::Center);
            if (panel_ && !results && !paused_) { if (m.config.mode == GameMode::Test) TestPanel(); else WeaponPicker(); }
            if (results) Results(); else if (paused_) PauseMenu();
            break;
        }
    }
    if (hud_) { ui_.enabled = true; HudEditorDrag(); HudEditor(); }
    ui_.DrawKeyboard();
    if (touch_) {} else if (page_ != Page::Playing || paused_ || OverPanel() || (session_.match.over && overTime_ > 2.2f)) {  // arrow pointer
        const Vector2 m{std::floor(ui_.mouse.x), std::floor(ui_.mouse.y)};
        for (int k = 0; k < 11; ++k) DrawRectangleRec({m.x - 1, m.y - 1 + k, std::min(k, 7) + 3.0f, 1}, {12, 9, 24, 255});
        for (int k = 0; k < 8; ++k) DrawRectangleRec({m.x, m.y + k, k + 1.0f, 1}, ui_.hot >= 0 ? ink::Gold : WHITE);
    }
    EndLayer(true);
    begin();  // a button of this frame may have started a match

    BeginDrawing(); ClearBackground(touch_ ? Color{12, 9, 24, 255} : BLACK);
    PresentLayer(world_, worldRect, false); PresentLayer(canvas_, uiRect, true);
    if (touch_ && (hud_ || context_.playing)) {
        Camera2D units{}; units.offset = {0, uiRect.y}; units.zoom = uiRect.height / kUiH;
        BeginMode2D(units); if (hud_) pad_.DrawEditor(PadWidth()); else pad_.Draw(PadWidth(), context_); EndMode2D();
    }
    if (fade_ > 0) DrawRectangleRec(uiRect, Alpha({12, 8, 26, 255}, fade_ * .85f));
    EndDrawing();
    return action_;
}
}  // namespace ac::app
