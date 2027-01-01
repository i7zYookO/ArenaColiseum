#include "app/Coliseum.h"
#include "raymath.h"
#include "rlgl.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>

#ifndef ARENA_VERSION_STRING
#define ARENA_VERSION_STRING "desarrollo"
#endif

namespace ac::app {
using namespace royale;
namespace {
constexpr const char* kGuideUrl = "https://github.com/i7zYookO/ArenaColiseum/blob/main/JUGAR_CON_AMIGOS.md";
constexpr const char* kSkillNames[3] = {"Fácil", "Media", "Reñida"};
constexpr const char* kSkillBlurbs[3] = {"Rivales torpes que casi nunca atinan", "Rivales que se defienden, pero fallan", "Rivales que esquivan y buscan cofres"};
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
    arenas_ = BuildArenas(); session_.intro = true;
    profile_.all = admin_; profile_.Load(); ReloadArenas(); address_ = profile_.address;
    if (!admin_) profile_.mode = std::min(profile_.mode, kModeCount - 1);
    if (std::getenv("ARENA_TACTIL")) touch_ = true;  // try the phone controls on a PC, with the mouse as a finger
    if (const char* room = std::getenv("ARENA_SALA")) { address_ = room; autoJoin_ = 90; }  // automatic tests on a phone
    pad_.Load();
    art_.Load(); sfx_.Load(); songs_.Load(); ui_.sfx = &sfx_;
    world_ = LoadLayer(kMaxViewW, kMaxViewH); canvas_ = LoadLayer(kUiW, kUiH);
    PickArena(profile_.Arena(profile_.mode)); ApplySettings(); SetLanguage(profile_.language < 0 ? SystemLanguage() : profile_.language);
}

// Two letters for each language, which anybody finds in any of them.
void Coliseum::LanguageRow(float x, float y) {
    static const char* const codes[kLanguages] = {"ES", "EN", "FR", "DE", "ZH", "JA"}; const Verbatim own;
    for (int i = 0; i < kLanguages; ++i) if (ui_.Button(240 + i, {x + i * 34.0f, y, 30, 18}, codes[i], Look::Tab, CurrentLanguage() == i)) { profile_.language = i; SetLanguage(i); profile_.Save(); }
}

void Coliseum::Unload() {
    session_.Leave(); view_.Unload(); news_.Stop(); songs_.Unload(); DropPictures();
    for (auto& b : badges_) if (b.id) { UnloadTexture(b); b = {}; }
    for (auto& p : previews_) UnloadRenderTexture(p);
    previews_.clear();
    if (guestPreview_.id) UnloadRenderTexture(guestPreview_);
    guestPreview_ = {}; guestVersion_ = 0;
    if (world_.id) UnloadRenderTexture(world_);
    if (canvas_.id) UnloadRenderTexture(canvas_);
    world_ = canvas_ = {};
    sfx_.Unload(); art_.Unload();
}

void Coliseum::ApplySettings() { sfx_.master = settings_.sfx; sfx_.music = settings_.music; sfx_.shots = profile_.volume[0] / 100.0f; sfx_.moves = profile_.volume[1] / 100.0f; sfx_.voice = profile_.volume[2] / 100.0f;
    view_.shakeAmount = profile_.shake / 100.0f;
    // Automatic: everything on a PC; on a phone the middle, and down when it cannot keep up.
    view_.detail = (profile_.graphics ? profile_.graphics : profile_.reached ? profile_.reached : kMobile ? Profile::Medium : Profile::High) - 1;
}

// Pictures per second, counted every half second, and with the automatic
// graphics what to do when they are too few for a while.
void Coliseum::Measure(const royale::Match* match) {
    const float dt = GetFrameTime(); countT_ += dt; ++count_;
    if (countT_ >= .5f) { rate_ = static_cast<int>(std::lround(count_ / countT_)); countT_ = 0; count_ = 0;
        if (match && !paused_ && !profile_.graphics && rate_ > 0) {
            struggling_ = rate_ < 48 ? struggling_ + 1 : std::max(0, struggling_ - 1);
            if (struggling_ >= 10 && view_.detail > 0) { profile_.reached = view_.detail; struggling_ = 0; ApplySettings(); profile_.Save(); }
        }
    }
    if (!profile_.meter || !match) { view_.meter.clear(); return; }
    int ping = session_.mode() == Session::Mode::Client ? session_.Ping() : -1;
    if (session_.host()) for (const auto& p : session_.host()->GetPlayers()) if (p.slot > 0) ping = std::max(ping, session_.PingOf(p.slot));
    view_.meter = TextFormat("%d FPS", rate_); if (ping >= 0) view_.meter += TextFormat("  %d ms", ping);
}

void Coliseum::Go(Page page) { if (page != Page::Setup) picking_ = false; else if (page_ != Page::Ranks) setupStep_ = 0; if (page == Page::Character) trial_ = profile_.me.outfit; page_ = page; panel_ = false; fade_ = 1; ui_.focus = -1; ui_.drag = -1; notice_.clear(); }

// Thumbnails are made one per frame, so opening the menu never stalls.
void Coliseum::EnsurePreview() { if (previews_.size() < arenas_.size()) previews_.push_back(MakePreview(arenas_[previews_.size()])); }

RenderTexture2D Coliseum::MakePreview(const Arena& arena) {
    // Only a piece around the best part: the arenas are much bigger than a picture.
    const int mw = world::MapWidth(arena.map), mh = world::MapHeight(arena.map), tw = std::min({mw, mh * 2, 72}), th = tw / 2;
    const Heart& core = arena.heart; const int left = std::clamp(core.w ? core.x + core.w / 2 - tw / 2 : (mw - tw) / 2, 0, mw - tw), top = std::clamp(core.h ? core.y + core.h / 2 - th / 2 : mh * 3 / 10 - 2, 0, mh - th);
    RenderTexture2D full = art_.BakeMap(arena.map, arena.theme, left, top, tw, th), small = LoadLayer(264, 132);
    SetTextureFilter(full.texture, TEXTURE_FILTER_BILINEAR);
    BeginLayer(small, false);
    view_.DrawBackdrop(arena.theme, {600, 0}, 0, 264, 132);
    const float W = static_cast<float>(full.texture.width), H = static_cast<float>(full.texture.height);
    DrawTexturePro(full.texture, {0, 0, W, -H}, {0, 0, 264, 132}, {}, 0, WHITE);
    EndLayer(false);
    UnloadRenderTexture(full);
    return small;
}

// Where the public server lives. Empty while there is none: then rooms open in
// the PC of whoever creates them, as always. "servidor.txt" with the data of the
// player, or ARENA_SERVIDOR, point to another one for tests.
static constexpr const char* kPublicServer = "";
static bool FindServer(std::string& host, uint16_t& port) {
    std::string where = kPublicServer;
    if (const char* forced = std::getenv("ARENA_SERVIDOR")) where = forced;
    else { std::ifstream in(UserDataDir() / "servidor.txt"); std::string line; if (in && std::getline(in, line)) { while (!line.empty() && static_cast<unsigned char>(line.back()) <= 32) line.pop_back(); if (!line.empty()) where = line; } }
    return !where.empty() && ParseEndpoint(where, host, port);
}
// The arenas of the game keep their numbers; the player's own come after them.
void Coliseum::ReloadArenas() {
    custom_ = LoadArenas(UserDataDir() / "arenas");
    arenas_.resize(kArenaCount);
    for (const auto& c : custom_) arenas_.push_back(c.arena);
    while (previews_.size() > static_cast<size_t>(kArenaCount)) { UnloadRenderTexture(previews_.back()); previews_.pop_back(); }
    if (profile_.arena >= static_cast<int>(arenas_.size()) || !Fits(GameMode::Chaos, profile_.arena)) profile_.arena = 0;
    if (!Fits(GameMode::Duel, profile_.tiny)) profile_.tiny = kAnyArena;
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
    if (weapon) art_.DrawWeapon(profile_.loadout[0], {feet.x + 2 * scale, feet.y - 6 * scale}, -.12f + .05f * std::sin(time_ * 2), scale);
}

void Coliseum::UpdateCloud() {
    using S = UpdateService::State;
    const S s = updater_.state;
    if (s == S::Off) { Text("Versión " ARENA_VERSION_STRING, kUiW - 12, kUiH - 18, 10, ink::Dim, Align::Right); return; }  // the store updates it
    const Color c = s == S::Current ? ink::Good : s == S::Outdated ? ink::Bad : s == S::Checking ? ink::Sky : ink::Gold;
    const char* text = s == S::Outdated ? "¡Hay versión nueva! Actualizar" : s == S::Current ? "Versión al día" : s == S::Checking ? "Buscando versión..." : s == S::Installing ? "Actualizando..." : s == S::Failed ? "No se pudo actualizar" : s == S::Ahead ? "Versión de prueba" : "Sin conexión con GitHub";
    const float w = TextWidth(text) + 24; const Rectangle r{kUiW - 12 - w, 12, w, 18};
    if (s == S::Outdated) {
        if (ui_.Button(9, r, text, Look::Danger) && updater_.LaunchUpdater()) action_ = Action::Quit;
    } else {
        const bool over = ui_.Hover(r);
        DrawRectangleRec(r, Alpha(ink::Night, over ? .85f : .55f)); DrawCircleV({r.x + 9, r.y + 9}, 3 + (s == S::Checking ? Wave(time_ * 6) : 0), c); Text(text, r.x + 17, r.y + 4, 10, over ? WHITE : ink::Dim);
#ifndef ARENA_ADMIN
        if (over && ui_.pressed && s != S::Checking && s != S::Installing) { ui_.Click(); updater_.Check(); }
#endif
    }
    Text("Versión " ARENA_VERSION_STRING, kUiW - 12, kUiH - 18, 10, ink::Dim, Align::Right);
}

// A new version installs itself: a short countdown that can be cancelled, once
// per version, so a failed update never leaves the player in a loop.
void Coliseum::AutoUpdate(float dt) {
    if (updater_.state == UpdateService::State::Installing) {  // phones: the game downloads it and Android installs it
        ui_.enabled = true; DrawRectangle(0, 0, kUiW, kUiH, Alpha({10, 6, 22, 255}, .8f)); Panel({150, 112, 340, 120}, ink::Panel, ink::Gold);
        Title("ACTUALIZANDO", 320, 122, 20);
        Text(updater_.progress < 100 ? TextFormat("Bajando la versión %s: %d%%", updater_.detail.c_str(), updater_.progress) : "Lista. Android la está instalando", 320, 152, 10, WHITE, Align::Center);
        Bar({180, 170, 280, 6}, updater_.progress / 100.0f, ink::Gold);
        Text("Si tu celular pregunta, acepta instalarla.", 320, 188, 10, ink::Dim, Align::Center); Text("El juego se cierra solo al terminar: vuelve a abrirlo.", 320, 202, 10, ink::Dim, Align::Center);
        return;
    }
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
    Text(TextFormat(kMobile ? "El juego se actualiza solo en %d" : "El juego se actualiza y se abre solo en %d", static_cast<int>(std::ceil(std::max(0.0f, updateT_)))), 320, 168, 10, ink::Dim, Align::Center);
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
    Text("Cincuenta entran, uno sale. Junta mejoras y arma combos.", 42, 114, 10, {216, 208, 240, 255});
    if (ui_.Button(10, {40, 140, 204, 66}, "JUGAR", Look::Primary)) Go(Page::Play);
    if (ui_.Button(12, {40, 224, 98, 24}, "Personaje")) { characterBack_ = Page::Home; Go(Page::Character); }
    if (ui_.Button(13, {146, 224, 98, 24}, "Arsenal")) Go(Page::Arsenal);
    // The other modes and the arena editor need a keyboard.
    if (touch_) { if (ui_.Button(14, {40, 256, 98, 24}, "Controles")) hud_ = true; }
    else if (ui_.Button(14, {40, 256, 98, 24}, "Más modos")) Go(Page::Modes);
    if (ui_.Button(15, {146, 256, 98, 24}, "Opciones")) { optionsBack_ = Page::Home; Go(Page::Options); }
    if (ui_.Button(16, {40, 288, 204, 22}, "Salir")) action_ = Action::Quit;
    LanguageRow(40, 320); NewsButton(262, 256);
#ifdef ARENA_ADMIN
    if (ui_.Button(24, {262, 288, 92, 22}, "Publicar", Look::Tab, true)) { deskNote_.clear(); if (!desk_.Busy()) desk_.state = NewsDesk::State::Idle; Go(Page::Desk); }
#endif
    if (admin_ && ui_.Button(18, {40, 318, 204, 22}, "MODO DE PRUEBA", Look::Tab, true)) { profile_.mode = static_cast<int>(GameMode::Test); Go(Page::Setup); setupStep_ = 1; }
    {   // the rank, always in sight
        const Rank rank = profile_.Rank(); const Rectangle r{262, 140, 92, 108}; const bool over = ui_.Hover(r);
        Panel(r, Alpha(over ? ink::PanelLight : ink::Panel, .85f), over ? ink::Gold : ink::Line); DrawBadge(rank, {r.x + 46, r.y + 38}, 1, over ? 1.4f : .8f);
        Text(RankName(rank).c_str(), r.x + 46, r.y + 70, 10, WHITE, Align::Center); RankBar(rank, {r.x + 10, r.y + 84, 72, 4}); Text("Ranked", r.x + 46, r.y + 93, 10, ink::Gold, Align::Center);
        if (over) ui_.hot = 19;
        if (over && ui_.pressed) { ui_.Click(); ranksBack_ = Page::Home; Go(Page::Ranks); }
    }
    const Identity& me = profile_.me;
    const int pose = PoseIdle + (std::fmod(time_, .9f) > .45f);
    const Color team = kTeamColors[me.color];
    BeginBlendMode(BLEND_ADDITIVE); art_.DrawGlow({450, 200}, 130 + 6 * Wave(time_ * 2), Alpha(team, .35f)); EndBlendMode();
    DrawRectangleRec({382, 280, 136, 6}, Mix(team, {40, 30, 60, 255}, .35f)); DrawRectangleRec({382, 286, 136, 20}, {38, 31, 66, 255}); DrawRectangleRec({390, 306, 120, 5}, {24, 19, 44, 255});
    Hero(me.outfit, me.color, {450, 281}, 7, pose, true);
    Coins(450, 335, Align::Center);
    if (coinsWon_) Text(TextFormat("+%d en tu última partida", coinsWon_), 450, 347, 10, ink::Good, Align::Center);
    Named(me.name.c_str(), true, 450, 291, 10, WHITE, Align::Center);
    Text(TextFormat("%d partidas  ·  %d victorias  ·  %d kills  ·  %d jefes", profile_.matches, profile_.wins, profile_.kills, profile_.bosses), 450, 320, 10, ink::Dim, Align::Center);
    UpdateCloud();
}

bool Coliseum::ArenaCard(int id, int arena, Rectangle r, bool selected, bool active) { return ArenaCard(id, arenas_[arena], arena < static_cast<int>(previews_.size()) ? &previews_[arena] : nullptr, r, selected, active); }

bool Coliseum::ArenaCard(int id, const Arena& arena, const RenderTexture2D* preview, Rectangle r, bool selected, bool active) {
    const bool over = active && ui_.Hover(r);
    const Rectangle b{r.x, r.y - (over ? 1 : 0), r.width, r.height};
    Panel(b, ink::Panel, selected ? ink::Gold : over ? ink::Sky : ink::Line);
    const Rectangle pic{b.x + 3, b.y + 3, b.width - 6, b.height - 34};
    if (preview) DrawTexturePro(preview->texture, {0, 0, static_cast<float>(preview->texture.width), -static_cast<float>(preview->texture.height)}, pic, {}, 0, selected || over ? WHITE : Color{190, 184, 214, 255});
    else { DrawRectangleRec(pic, ink::Night); Text("...", pic.x + pic.width * .5f, pic.y + pic.height * .4f, 10, ink::Dim, Align::Center); }
    Text(arena.map.name.c_str(), b.x + 7, b.y + b.height - 28, 10, selected ? ink::Gold : WHITE);
    Text(arena.tagline.c_str(), b.x + 7, b.y + b.height - 15, 10, ink::Dim);
    if (selected) DrawRectangleLinesEx({b.x - 1, b.y - 1, b.width + 2, b.height + 2}, 1, ink::Gold);
    if (over && ui_.lastHot != id) sfx_.Play(Snd::Hover);
    if (over) ui_.hot = id;
    if (over && ui_.pressed) { ui_.Click(); return true; }
    return false;
}

std::vector<int> Coliseum::Choices(GameMode mode) const {
    std::vector<int> list{kAnyArena};
    if (!IsChaos(mode)) for (int i = 0; i < static_cast<int>(arenas_.size()); ++i) if (Fits(mode, i)) list.push_back(i);
    return list;
}

// The random one shows a different arena every moment.
bool Coliseum::ArenaCard(int id, int arena, GameMode mode, Rectangle r, bool selected, bool active) {
    if (arena >= 0) return ArenaCard(id, arena, r, selected, active);
    static const Arena any = [] { Arena a; a.map.name = "Aleatorio"; a.tagline = "Uno distinto cada partida"; return a; }();
    const int from = IsSmall(mode) ? kBigArenas : 0, n = IsSmall(mode) ? kSmallArenas : kBigArenas; const size_t now = static_cast<size_t>(from + static_cast<int>(time_ * 1.5f) % n);
    const bool hit = ArenaCard(id, any, now < previews_.size() ? &previews_[now] : nullptr, r, selected, active);
    Title("?", r.x + r.width * .5f, r.y + (r.height - 34) * .5f - 18, 40);
    return hit;
}

constexpr const char* kRules[] = {"Cofres, jefes y eventos: el último en pie gana", "Cualquier arma, sin poderes: gana quien llegue a 20 kills", "Rojos contra Azules, con cualquier arma", "Cada kill te da otra arma y otro poder", "Duelo en un mapa chiquito: gana quien llegue a 7 kills", "Dos parejas en un mapa chiquito: ganan los primeros en juntar 12 kills", "100 luchadores en la versión gigante del mapa, por tu rango", "Solo admin: pon lo que quieras"};

// One kind of match in a big box: a place where it is played, who fights and
// the rules.
bool Coliseum::ModeCard(int id, GameMode mode, Rectangle r) {
    struct Look2 { Color color; int arena, people; int sets[3]; };
    static constexpr Look2 looks[] = {{{255, 128, 62, 255}, 3, 3, {0, 41, 7}}, {{236, 74, 84, 255}, 1, 2, {12, 31, 0}}, {{90, 150, 250, 255}, 15, 2, {17, 11, 0}}, {{250, 196, 70, 255}, 12, 2, {2, 27, 0}}, {{80, 210, 170, 255}, kBigArenas, 2, {1, 8, 0}}, {{190, 120, 250, 255}, kBigArenas + 2, 2, {38, 36, 0}}, {{255, 84, 54, 255}, 7, 3, {15, 21, 40}}};
    const Look2& l = looks[static_cast<size_t>(mode)]; const bool over = ui_.Hover(r), wide = r.width > 200;
    const Rectangle b{r.x, r.y - (over ? 2 : 0), r.width, r.height}, pic{b.x + 3, b.y + 3, b.width - 6, wide ? b.height - 44 : 70};
    Panel(b, Mix(ink::Panel, l.color, over ? .22f : .08f), over ? ink::Gold : l.color);
    DrawRectangleRec(pic, Mix(ink::Night, l.color, .25f));
    if (l.arena < static_cast<int>(previews_.size())) {  // cut to the shape of the box, and it moves when looked at
        const Texture2D& t = previews_[static_cast<size_t>(l.arena)].texture; const float W = static_cast<float>(t.width), H = static_cast<float>(t.height), zoom = over ? .88f : 1, w = std::min(W, H * pic.width / pic.height) * zoom, h = w * pic.height / pic.width;
        DrawTexturePro(t, {(W - w) * .5f, (H - h) * .5f, w, -h}, pic, {}, 0, over ? WHITE : Color{168, 160, 196, 255});
    }
    DrawRectangleGradientV(static_cast<int>(pic.x), static_cast<int>(pic.y + pic.height * .3f), static_cast<int>(pic.width), static_cast<int>(pic.height * .7f + 1), Alpha(l.color, 0), Alpha(Mix(l.color, ink::Night, .45f), .85f));
    Clip(pic.x, pic.y, pic.width, pic.height);
    const float mid = pic.x + pic.width * (wide ? .74f : .5f), size = wide ? 2.6f : 1.8f, gap = wide ? 42.0f : 30.0f;
    if (mode == GameMode::Ranked) DrawBadge(profile_.Rank(), {pic.x + pic.width * .74f, pic.y + pic.height * .5f}, 1.4f, over ? 1.6f : 1);
    else for (int k = 0; k < l.people; ++k) {
        const Outfit who = Outfit::Set(l.sets[k]); const bool teams = mode == GameMode::Teams, pairs = mode == GameMode::Pairs; const int colour = teams || pairs ? kTeamInk[k % 2] : k * 2 + 1;
        Hero(who, colour, {mid + (k - (l.people - 1) * .5f) * gap, pic.y + pic.height + 3}, size, over ? PoseRun + static_cast<int>(time_ * 10 + k * 3) % 8 : PoseIdle + (std::fmod(time_ + k * .3f, .9f) > .45f), true);
    }
    EndScissorMode();
    if (wide) { Title(ModeName(mode), pic.x + 10, pic.y + pic.height - 30, 20, Align::Left, WHITE, l.color); Wrapped(kRules[static_cast<int>(mode)], {b.x + 10, b.y + b.height - 35, b.width - 20, 28}, 10, {224, 216, 246, 255}); }
    else { Text(ModeName(mode), b.x + b.width * .5f, b.y + 78, 10, over ? ink::Gold : WHITE, Align::Center); Wrapped(kRules[static_cast<int>(mode)], {b.x + 6, b.y + 92, b.width - 12, b.height - 94}, 10, ink::Dim, Align::Center); }
    if (over && ui_.lastHot != id) sfx_.Play(Snd::Hover);
    if (over) ui_.hot = id;
    if (over && ui_.pressed) { ui_.Click(); return true; }
    return false;
}

// First what to play. Only then, where.
void Coliseum::ModePage() {
    const bool room = picking_; Title("ELIGE EL MODO", 320, 10, 30);
    if (ui_.Button(1, {14, 14, 76, 22}, "< Volver") || Escape()) { if (room) session_.SetLobby(RoomRules()); Go(room ? Page::Lobby : Page::Play); return; }
    int pick = -1;
    if (room) { if (ModeCard(160, GameMode::Chaos, {22, 50, 596, 134})) pick = 0; }
    else { if (ModeCard(166, GameMode::Ranked, {22, 50, 294, 134})) pick = static_cast<int>(GameMode::Ranked); if (ModeCard(160, GameMode::Chaos, {324, 50, 294, 134})) pick = 0; }
    for (int k = 1; k < kRoomModes; ++k) if (ModeCard(160 + k, static_cast<GameMode>(k), {22 + (k - 1) * 121.0f, 194, 112, 154})) pick = k;
    if (admin_ && !room && ui_.Button(167, {532, 14, 86, 22}, "Prueba", Look::Tab)) pick = static_cast<int>(GameMode::Test);
    if (pick >= 0) { profile_.mode = pick; profile_.Even(pick); setupPage_ = 0; setupStep_ = 1; }
}

// Where nobody chooses the map: all of them go by.
void Coliseum::AnyMapStrip(Rectangle r) {
    Panel(r, ink::Panel, ink::Gold); const Rectangle in{r.x + 3, r.y + 3, r.width - 6, r.height - 6}; const float h = in.height, w = h * 2; const int n = std::min<int>(kBigArenas, static_cast<int>(previews_.size()));
    Clip(in.x, in.y, in.width, in.height); DrawRectangleRec(in, ink::Night);
    if (n > 2) { const float way = std::fmod(time_ * 42, (w + 3) * n); for (int i = 0; i < n * 2; ++i) { const float x = in.x + i * (w + 3) - way; if (x > in.x + in.width || x + w < in.x) continue; const Texture2D& t = previews_[static_cast<size_t>(i % n)].texture; DrawTexturePro(t, {0, 0, static_cast<float>(t.width), -static_cast<float>(t.height)}, {x, in.y, w, h}, {}, 0, {196, 188, 220, 255}); } }
    const float band = in.y + h * .5f; DrawRectangleGradientV(static_cast<int>(in.x), static_cast<int>(band - 44), static_cast<int>(in.width), 44, Alpha(ink::Night, 0), Alpha(ink::Night, .85f)); DrawRectangleGradientV(static_cast<int>(in.x), static_cast<int>(band), static_cast<int>(in.width), 50, Alpha(ink::Night, .85f), Alpha(ink::Night, 0));
    EndScissorMode();
    Title("MAPA ALEATORIO", r.x + r.width * .5f, band - 22, 30); Text("Uno distinto cada partida", r.x + r.width * .5f, band + 14, 10, WHITE, Align::Center);
}

void Coliseum::SetupPage() {
    if (!setupStep_) { ModePage(); return; }
    const bool room = picking_;
    auto leave = [&] { const bool back = picking_; if (back) session_.SetLobby(RoomRules()); Go(back ? Page::Lobby : Page::Play); };
    const bool random = IsChaos(static_cast<GameMode>(profile_.mode));
    Title(random ? ModeName(static_cast<GameMode>(profile_.mode)) : room ? "MAPA DE LA SALA" : "ELIGE TU ARENA", 320, 10, 30);
    if (ui_.Button(1, {14, 14, 76, 22}, "< Modos") || Escape()) { setupStep_ = 0; return; }
    int& chosen = profile_.Arena(profile_.mode); if (!Fits(static_cast<GameMode>(profile_.mode), chosen)) chosen = kAnyArena;
    const std::vector<int> list = Choices(static_cast<GameMode>(profile_.mode));
    const int count = static_cast<int>(list.size()), pages = (count + 5) / 6; setupPage_ = std::clamp(setupPage_, 0, pages - 1);
    if (random) AnyMapStrip({22, 62, 596, 208});
    else for (int k = 0; k < 6 && setupPage_ * 6 + k < count; ++k) {
        const int i = list[static_cast<size_t>(setupPage_ * 6 + k)];
        if (ArenaCard(20 + k, i, static_cast<GameMode>(profile_.mode), {22 + (k % 3) * 202.0f, 76 + (k / 3) * 101.0f, 192, 96}, chosen == i, true)) PickArena(i);
    }
    if (!random) Text(ModeName(static_cast<GameMode>(profile_.mode)), 24, 48, 10, WHITE);
    Text(kRules[profile_.mode], random ? 320.0f : 24.0f, random ? 46.0f : 61.0f, 10, ink::Gold, random ? Align::Center : Align::Left);
    const bool test = profile_.mode == static_cast<int>(GameMode::Test);
    if (pages > 1) {
        if (ui_.Button(26, {500, 46, 26, 20}, "<", Look::Normal, false, setupPage_ > 0) || (IsKeyPressed(KEY_LEFT) && setupPage_ > 0)) --setupPage_;
        Text(TextFormat("%d de %d", setupPage_ + 1, pages), 559, 51, 10, ink::Dim, Align::Center);
        if (ui_.Button(27, {592, 46, 26, 20}, ">", Look::Normal, false, setupPage_ + 1 < pages) || (IsKeyPressed(KEY_RIGHT) && setupPage_ + 1 < pages)) ++setupPage_;
    }
    Panel({22, 280, 596, 68}, Alpha(ink::Panel, .92f));
    const bool ranked = Profile::IsRanked(profile_.mode);
    if (ranked) {  // the rank decides how good the bots are
        const Rank rank = profile_.Rank(); DrawBadge(rank, {62, 314}, 1, .7f); Text(RankName(rank).c_str(), 96, 292, 20, WHITE);
        RankBar(rank, {96, 318, 120, 6}); Text(rank.step ? TextFormat("%d de %d puntos", rank.inside, kStepPoints) : TextFormat("Lugar %d de la tabla", profile_.Place()), 96, 330, 10, ink::Dim);
        if (ui_.Button(28, {232, 300, 72, 26}, "Ver tabla")) { profile_.Save(); ranksBack_ = Page::Setup; Go(Page::Ranks); return; }
        Wrapped("Mientras más subes, mejores son los bots.", {318, 292, 112, 44}, 10, ink::Dim);
    } else {
        Text("Dificultad", 34, 288, 10, ink::Dim);
        for (int i = 0; i < 3; ++i) if (ui_.Button(30 + i, {34 + i * 78.0f, 302, 72, 20}, kSkillNames[i], Look::Tab, profile_.skill == i)) profile_.skill = i;
        Text(kSkillBlurbs[profile_.skill], 34, 329, 10, ink::Dim);
    }
    if (ranked) {}
    else if (Profile::IsSmall(profile_.mode)) Wrapped(room ? "Juegan los que caben y los demás ven. Se van turnando." : profile_.mode == static_cast<int>(GameMode::Duel) ? "Tú contra un bot." : "Tú y un bot contra otros dos.", {290, 292, 140, 44}, 10, ink::Dim);
    else if (test) Wrapped("Empiezas solo. Agrega rivales y jefes desde el panel.", {290, 290, 140, 40}, 10, ink::Dim);
    else {
        int& count = profile_.Fighters(profile_.mode); const int step = Profile::Step(profile_.mode), least = Profile::Least(profile_.mode), most = MostFighters(static_cast<GameMode>(profile_.mode));
        Text("Luchadores", 290, 288, 10, ink::Dim);
        if (admin_ && ui_.Button(33, {290, 302, 24, 20}, "-", Look::Normal, false, count > least)) count = std::max(least, count - step);
        Text(TextFormat("%d", count), admin_ ? 339.0f : 302.0f, 303, 20, WHITE, Align::Center);
        if (admin_ && ui_.Button(34, {364, 302, 24, 20}, "+", Look::Normal, false, count < most)) count = std::min(most, count + step);
    }
    if (ui_.Button(35, {440, 292, 164, 40}, room ? "LISTO" : test ? "PROBAR" : "¡A PELEAR!", Look::Primary) || (IsKeyPressed(KEY_ENTER) && !typing_)) { if (room) leave(); else StartOffline(); }
}

void Coliseum::StartOffline() {
    profile_.Save();
    MatchConfig c; c.mode = testing_ ? GameMode::Chaos : static_cast<GameMode>(profile_.mode);
    c.arena = profile_.Arena(static_cast<int>(c.mode)); c.skill = static_cast<BotSkill>(profile_.skill); c.totalFighters = profile_.Fighters(testing_ ? 0 : profile_.mode);
    if (c.arena < 0 || IsChaos(c.mode) || !Fits(c.mode, c.arena)) { Rng rng(static_cast<uint32_t>(GetRandomValue(1, 2000000000))); c.arena = AnyArena(c.mode, rng, lastArena_); }
    lastArena_ = c.arena;
    if (c.mode == GameMode::Test) c.totalFighters = 1;
    if (c.mode == GameMode::Teams) c.totalFighters += c.totalFighters % 2;
    c.seed = static_cast<uint32_t>(GetRandomValue(1, 2000000000));
    if (c.mode == GameMode::Ranked) c.level = RankLevel(profile_.points, profile_.Rank());
    rankT_ = -1;
    session_.StartOffline(testing_ ? editor_.arena : arenas_[c.arena], c, profile_.me);
}

// The three ways to play.
void Coliseum::PlayPage() {
    Header("JUGAR", Page::Home);
    const Outfit& mine = profile_.me.outfit; const int step = PoseIdle + (std::fmod(time_, .9f) > .45f);
    struct Way { const char *name, *text; Color color; Page page; };
    const Way ways[] = {{"OFFLINE", "Tú contra los bots. Eliges mapa, modo y dificultad. No necesitas internet.", {96, 200, 130, 255}, Page::Setup},
        {"ONLINE", "Busca partida con gente de todos lados.", {110, 150, 240, 255}, Page::Online},
        {"CUSTOM", "Crea una sala y pasa el código, o entra a la de un amigo. Hasta 16 jugadores.", {244, 170, 70, 255}, Page::Custom}};
    std::string server; uint16_t door = 0; const bool open = FindServer(server, door);
    for (int i = 0; i < 3; ++i) {
        const Way& w = ways[i]; const bool soon = i == 1 && !open; const Rectangle box{28 + i * 200.0f, 62, 184, 270}; const bool over = ui_.Hover(box);
        const Rectangle r{box.x, box.y - (over ? 2 : 0), box.width, box.height}, pic{r.x + 6, r.y + 6, r.width - 12, 112}; const float mid = r.x + r.width * .5f;
        Panel(r, Mix(ink::Panel, w.color, over ? .16f : .06f), over ? ink::Gold : w.color);
        DrawRectangleRec(pic, Mix(ink::Night, w.color, .22f)); BeginBlendMode(BLEND_ADDITIVE); art_.DrawGlow({mid, pic.y + 70}, 70, Alpha(w.color, soon ? .16f : .42f)); EndBlendMode();
        const float feet = pic.y + 98;
        if (i == 0) Hero(mine, profile_.me.color, {mid, feet}, 3.6f, step, true);
        else for (int k = 0; k < 3; ++k) { const int at = k == 2 ? 0 : k ? 1 : -1; Hero(at ? Outfit::Set(i * 3 + k) : mine, at ? i + k * 3 : profile_.me.color, {mid + at * 46.0f, feet - (at ? 6 : 0)}, at ? 2.2f : 3, at ? PoseIdle + (std::fmod(time_ + k * .3f, .9f) > .45f) : step); }
        if (soon) { DrawRectangleRec(pic, Alpha(ink::Night, .62f)); DrawRectangleRec({pic.x, pic.y + 46, pic.width, 20}, ink::Gold); Text("EN CONSTRUCCIÓN", mid, pic.y + 51, 10, {40, 26, 60, 255}, Align::Center); }
        Title(w.name, mid, r.y + 128, 30);
        Wrapped(soon ? "Muy pronto: buscar partida con gente de todos lados." : w.text, {r.x + 14, r.y + 166, r.width - 28, 54}, 10, ink::Dim, Align::Center);
        if (ui_.Button(10 + i, {r.x + 22, r.y + 226, r.width - 44, 32}, soon ? "Ver" : i == 2 ? "Entrar" : "Jugar", soon ? Look::Normal : Look::Primary) || (over && ui_.pressed)) { Go(w.page); return; }
    }
}

// A match with strangers. It needs the public server; until it exists, the page says so.
void Coliseum::OnlinePage() {
    const bool busy = session_.Connecting(); exit_ = Page::Online;
    Title("ONLINE", 320, 12, 30);
    if (ui_.Button(1, {14, 14, 76, 22}, busy ? "Cancelar" : "< Volver") || Escape()) { if (busy) { session_.Leave(); notice_ = "Conexión cancelada"; } else { Go(Page::Play); return; } }
    std::string server; uint16_t door = 0; const bool open = FindServer(server, door);
    Panel({120, 80, 400, 170}, Mix(ink::Panel, ink::Gold, .06f), ink::Gold);
    if (open) {
        Title("BUSCAR PARTIDA", 320, 92, 20);
        Wrapped("Juega con quien esté en línea. Si falta gente, los bots completan.", {140, 120, 360, 30}, 10, ink::Dim, Align::Center);
        int& mode = findMode_;
        if (ui_.Button(44, {210, 154, 22, 22}, "<", Look::Normal, false, !busy)) mode = (mode + kRoomModes - 1) % kRoomModes;
        if (ui_.Button(45, {408, 154, 22, 22}, ">", Look::Normal, false, !busy)) mode = (mode + 1) % kRoomModes;
        Text(ModeName(static_cast<GameMode>(mode)), 320, 160, 10, ink::Gold, Align::Center);
        if (ui_.Button(46, {220, 194, 200, 36}, busy ? "Conectando..." : "BUSCAR PARTIDA", Look::Primary, false, !busy)) {
            chatSeen_ = 0; notice_ = "Buscando partida...";
            if (!session_.JoinServer(server, door, profile_.me, net::Want::Find, static_cast<GameMode>(mode))) notice_ = session_.error();
        }
    } else {
        Title("EN CONSTRUCCIÓN", 320, 96, 30);
        Wrapped("Aquí vas a buscar partida con gente de todos lados. Se abre cuando esté listo el servidor público.", {150, 138, 340, 40}, 10, WHITE, Align::Center);
        if (ui_.Button(47, {220, 194, 200, 36}, "Jugar con mis amigos", Look::Primary)) { Go(Page::Custom); return; }
    }
    if (!notice_.empty()) { const float w = std::min(560.0f, TextWidth(notice_.c_str()) + 30); DrawRectangleRec({320 - w * .5f, 266, w, 20}, Alpha(ink::Night, .85f)); Text(notice_.c_str(), 320, 271, 10, busy ? ink::Sky : ink::Gold, Align::Center); }
}

// What was chosen the last time, for a room.
MatchConfig Coliseum::RoomRules() {
    MatchConfig c; c.mode = Profile::IsRanked(profile_.mode) ? GameMode::Chaos : static_cast<GameMode>(std::min(profile_.mode, kRoomModes - 1)); const int mode = static_cast<int>(c.mode); profile_.Even(mode);
    c.arena = profile_.Arena(mode); if (IsChaos(c.mode) || !Fits(c.mode, c.arena)) c.arena = kAnyArena;
    c.skill = static_cast<BotSkill>(profile_.skill); c.together = profile_.together; c.totalFighters = std::max(std::min(4, MostFighters(c.mode)), profile_.Fighters(mode));
    return c;
}

// A room between friends: whoever makes the code is the host, in their own PC or phone.
void Coliseum::CustomPage() {
    const bool busy = session_.Connecting(); exit_ = Page::Custom;
    Title("CUSTOM", 320, 12, 30);
    if (ui_.Button(1, {14, 14, 76, 22}, busy ? "Cancelar" : "< Volver") || Escape()) { if (busy) { session_.Leave(); notice_ = "Conexión cancelada"; } else { Go(Page::Play); return; } }
    Text(TextFormat("Entras como %s", Own(profile_.me.name).c_str()), 320, 48, 10, ink::Dim, Align::Center);
    Panel({40, 70, 270, 150});
    Title("CREAR SALA", 175, 82, 20);
    Wrapped("Te damos un código. Mándaselo a tus amigos: caben 16 jugadores contándote.", {56, 112, 238, 40}, 10, ink::Dim, Align::Center);
    if (ui_.Button(40, {75, 172, 200, 34}, "Crear sala", Look::Primary, false, !busy)) {
        if (session_.Open(profile_.me)) { session_.SetLobby(RoomRules()); chatSeen_ = 0; Go(Page::Lobby); return; }
        notice_ = session_.error();
    }
    Panel({330, 70, 270, 150});
    Title("UNIRTE", 465, 82, 20);
    Text("Código que te pasó tu amigo", 465, 112, 10, ink::Dim, Align::Center);
    const bool enter = ui_.TextField(41, {350, 130, 230, 22}, address_, 60, "Por ejemplo K7QM-3XTA", true) || (autoJoin_ > 0 && --autoJoin_ == 0);
    if (ui_.Button(42, {365, 172, 200, 34}, busy ? "Conectando..." : "Unirme", Look::Primary, false, !busy && !address_.empty()) || (enter && !busy)) {
        std::string host, code; uint16_t port = 0;
        const bool isCode = net::Rendezvous::ParseCode(address_, code);
        if (isCode && (code[0] == 'S' || code[0] == '5')) {  // the rooms of the server start with S
            code[0] = 'S'; address_ = code; chatSeen_ = 0; notice_ = "Buscando la sala " + code + "...";
            std::string server; uint16_t door = 0;
            if (!FindServer(server, door)) notice_ = "Esa sala está en el servidor público. Actualiza el juego para entrar";
            else if (!session_.JoinServer(server, door, profile_.me, net::Want::Code, GameMode::Chaos, code)) notice_ = session_.error();
        }
        else if (isCode) { address_ = code; notice_ = "Buscando la sala " + code + "..."; chatSeen_ = 0; if (!session_.JoinRoom(code, profile_.me)) notice_ = session_.error(); }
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
    Clip(static_cast<int>(r.x) + 3, static_cast<int>(r.y) + 3, static_cast<int>(r.width) - 6, static_cast<int>(r.height) - 6);
    for (int i = first; i < static_cast<int>(log.size()); ++i) {
        const std::string who = log[i].sender + ":"; const float y = r.y + 6 + (i - first) * 13.0f;
        // What people write stays as it is; what the game says changes with the language.
        Named(who.c_str(), true, r.x + 7, y, 10, ink::Gold); Named((log[i].sender == "Coliseo" ? Own(log[i].text) : log[i].text).c_str(), log[i].sender != "Coliseo", r.x + 12 + PlainWidth(who.c_str(), 10), y, 10);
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

// Silence somebody here, or tell the server about them.
void Coliseum::PersonButtons(int slot, Rectangle r) {
    const std::string name = session_.Lobby().names[slot]; const bool quiet = session_.muted.count(name) > 0, told = session_.reported >> slot & 1;
    const float h = (r.height - 4) * .5f;
    if (ui_.Button(300 + slot * 2, {r.x, r.y, r.width, h}, quiet ? "Escuchar" : "Silenciar", Look::Normal, quiet)) { if (quiet) session_.muted.erase(name); else session_.muted.insert(name); }
    if (ui_.Button(301 + slot * 2, {r.x, r.y + h + 4, r.width, h}, told ? "Reportado" : "Reportar", Look::Danger, false, !told)) session_.Report(slot);
}

void Coliseum::LobbyPage() {
    const net::NetLobbyUpdate lobby = session_.Lobby();
    const bool local = session_.mode() == Session::Mode::Host, host = session_.Boss(), served = session_.Kind() != net::RoomKind::Friend, open = session_.Kind() == net::RoomKind::Public;
    const int first = served ? lobby.leader : 0;

    Title(open ? "PARTIDA PÚBLICA" : "SALA", 320, 12, 30);
    if (ui_.Button(1, {14, 14, 76, 22}, "Salir") || Escape()) { session_.Leave(); person_ = -1; Go(exit_); return; }
    if (ui_.Button(2, {550, 14, 76, 22}, "Opciones")) { optionsBack_ = Page::Lobby; Go(Page::Options); return; }
    for (int i = 0; i < net::MAX_PLAYERS; ++i) {
        const Rectangle r{22 + (i % 4) * 100.0f, 48 + (i / 4) * 33.0f, 97, 30}; const bool here = (lobby.activePlayerMask >> i) & 1, mine = here && i == lobby.yourSlot;
        const Color team = kTeamColors[lobby.colors[i] % kColorCount];
        Panel(r, here ? Mix(ink::Panel, team, .14f) : Alpha(ink::Panel, .6f), mine ? ink::Gold : here ? team : ink::Line);
        if (!here) { if (person_ == i) person_ = -1; Text(open ? "Bot" : "Libre", r.x + 48, r.y + 10, 10, {112, 104, 150, 255}, Align::Center); continue; }
        Hero(FromWire(lobby.outfits[i]), lobby.colors[i], {r.x + 13, r.y + 26}, 1, PoseIdle + (std::fmod(time_ + i * .2f, .9f) > .45f));
        Clip(static_cast<int>(r.x) + 24, static_cast<int>(r.y), 71, 16); Named(lobby.names[i], true, r.x + 26, r.y + 4, 10); EndScissorMode();
        const bool measured = (i > 0 && local) || (mine && !local);
        if (i == first || mine || !measured) Text(i == first ? "Anfitrión" : mine ? "Tú" : "Listo", r.x + 26, r.y + 17, 10, i == first ? ink::Gold : ink::Good);
        if (served && !mine && ui_.Button(80 + i, {r.x + 74, r.y + 15, 20, 13}, "...")) person_ = person_ == i ? -1 : i;
        if (measured) {
            const int q = session_.Quality(i); const Color c = q >= 3 ? ink::Good : q == 2 ? ink::Gold : ink::Bad;
            for (int b = 0; b < 3; ++b) DrawRectangleRec({r.x + 82 + b * 4, r.y + 24 - b * 3.0f, 3, 3 + b * 3.0f}, b < q ? c : Color{74, 66, 104, 255});
            Text(TextFormat("%d ms", session_.PingOf(i)), r.x + 79, r.y + 17, 10, c, Align::Right);
        }
    }
    if (person_ >= 0) {  // silence or report, in the place of the chat
        Panel({22, 182, 397, 118}, ink::Panel, ink::Gold); Named(lobby.names[person_], true, 220, 194, 10, ink::Gold, Align::Center);
        PersonButtons(person_, {120, 212, 200, 52}); if (ui_.Button(96, {180, 274, 80, 18}, "Cerrar")) person_ = -1;
    } else ChatBox({22, 182, 397, 118}, true);

    // A guest sees the arena the host made; it travels with the room.
    const Arena* theirs = !host && lobby.arena == net::CUSTOM_ARENA ? session_.HostArena() : nullptr;
    if (theirs && guestVersion_ != session_.hostArenaVersion) { if (guestPreview_.id) UnloadRenderTexture(guestPreview_); guestPreview_ = MakePreview(*theirs); guestVersion_ = session_.hostArenaVersion; }
    const int arena = lobby.arena == net::RANDOM_ARENA ? kAnyArena : std::clamp<int>(lobby.arena, 0, static_cast<int>(local ? arenas_.size() : kArenaCount) - 1);
    if (theirs || arena >= 0) theme_ = static_cast<int>(theirs ? theirs->theme : arenas_[static_cast<size_t>(arena)].theme);
    MatchConfig c; c.arena = arena; c.skill = static_cast<BotSkill>(std::min<int>(lobby.skill, 2)); ReadMode(lobby.mode, c); c.totalFighters = std::clamp<int>(lobby.fighters, std::min(4, MostFighters(c.mode)), MostFighters(c.mode));
    const MatchConfig before = c; const bool tiny = IsSmall(c.mode);
    if (theirs) ArenaCard(50, *theirs, &guestPreview_, {428, 52, 190, 122}, false, false);
    else if (!host && lobby.arena == net::CUSTOM_ARENA) { Panel({428, 52, 190, 122}); Text("Recibiendo la arena...", 523, 106, 10, ink::Dim, Align::Center); }
    else ArenaCard(50, arena, c.mode, {428, 52, 190, 122}, false, false);
    if (host) {
        std::vector<int> list = Choices(c.mode); if (!local) list.erase(std::remove_if(list.begin(), list.end(), [](int i) { return i >= kArenaCount; }), list.end());
        const size_t n = list.size(), at = static_cast<size_t>(std::find(list.begin(), list.end(), arena) - list.begin()) % n;
        const bool random = IsChaos(c.mode);
        if (!random && ui_.Button(51, {432, 84, 20, 24}, "<")) c.arena = list[(at + n - 1) % n];
        if (!random && ui_.Button(52, {594, 84, 20, 24}, ">")) c.arena = list[(at + 1) % n];
        if (local && ui_.Button(64, {478, 57, 90, 17}, random ? "Ver modos" : "Ver todos")) { profile_.mode = static_cast<int>(c.mode); Go(Page::Setup); picking_ = true; setupStep_ = random ? 0 : 1; setupPage_ = static_cast<int>(at) / 6; return; }
    }
    Panel({428, 182, 190, 118});
    Text("Modo", 438, 192, 10, ink::Dim); Text(ModeName(c.mode), 538, 192, 10, ink::Gold, Align::Center);
    if (host) {
        const int mode = static_cast<int>(c.mode);
        if (ui_.Button(61, {474, 188, 20, 18}, "<")) c.mode = static_cast<GameMode>((mode + kRoomModes - 1) % kRoomModes);
        if (ui_.Button(62, {584, 188, 20, 18}, ">")) c.mode = static_cast<GameMode>((mode + 1) % kRoomModes);
    }
    Text("Bots", 438, 214, 10, ink::Dim);
    if (host) { for (int i = 0; i < 3; ++i) if (ui_.Button(53 + i, {438 + i * 58.0f, 227, 54, 18}, kSkillNames[i], Look::Tab, static_cast<int>(c.skill) == i)) c.skill = static_cast<BotSkill>(i); }
    else Text(kSkillNames[static_cast<int>(c.skill)], 474, 214, 10);
    Text("Luchadores", 438, 258, 10, ink::Dim);
    if (host && c.mode != before.mode) {  // each kind of match remembers its own
        profile_.mode = static_cast<int>(c.mode); const MatchConfig own = RoomRules(); c.totalFighters = own.totalFighters;
        if (IsSmall(c.mode) != tiny || IsChaos(c.mode) || IsChaos(before.mode)) c.arena = own.arena >= kArenaCount && !local ? kAnyArena : own.arena;
    }
    if (host && admin_ && !IsSmall(c.mode)) {
        const int mode = static_cast<int>(c.mode), step = Profile::Step(mode), least = std::max(4, Profile::Least(mode)), most = MostFighters(c.mode);
        if (ui_.Button(56, {510, 254, 22, 18}, "-", Look::Normal, false, c.totalFighters > least)) c.totalFighters = std::max(least, c.totalFighters - step);
        if (ui_.Button(57, {584, 254, 22, 18}, "+", Look::Normal, false, c.totalFighters < most)) c.totalFighters = std::min(most, c.totalFighters + step);
    }
    Text(TextFormat("%d", c.totalFighters), 558, 253, 20, WHITE, Align::Center);
    if (c.mode == GameMode::Duel || (c.mode == GameMode::Pairs && lobby.playerCount > 4)) Text("Los demás ven y se turnan", 438, 280, 10, ink::Gold);
    else if (HasTeams(c.mode)) {
        const char* sides = c.together ? "Amigos: todos juntos" : "Amigos: repartidos";
        if (!host) Text(sides, 438, 280, 10, ink::Gold); else if (ui_.Button(63, {438, 277, 170, 18}, sides, Look::Tab, c.together)) c.together = profile_.together = !c.together;
    } else
    Text(open ? "Los lugares vacíos son bots" : host ? "Tú eliges las reglas" : "El anfitrión elige las reglas", 438, 280, 10, {112, 104, 150, 255});
    if (host && (c.arena != before.arena || c.skill != before.skill || c.totalFighters != before.totalFighters || c.mode != before.mode || c.together != before.together)) { profile_.mode = static_cast<int>(c.mode); profile_.Arena(profile_.mode) = c.arena; profile_.skill = static_cast<int>(c.skill); profile_.Fighters(profile_.mode) = c.totalFighters; session_.SetLobby(c); }
    if (served && !open) {
        const std::string code = lobby.code;
        Panel({22, 306, 397, 42}, Alpha(ink::Night, .9f), ink::Gold);
        Text("Código de la sala", 32, 312, 10, ink::Dim); Text(code.c_str(), 32, 324, 20, ink::Gold);
        if (ui_.Button(58, {176, 316, 76, 22}, "Copiar", Look::Primary)) { SetClipboardText(code.c_str()); notice_ = "¡Copiado! Mándalo a tus amigos"; status_ = 2.5f; }
        Text(status_ > 0 ? "¡Copiado! Mándalo" : "Sala en el servidor", 262, 313, 10, ink::Good); Text("No depende de tu equipo", 262, 329, 10, {112, 104, 150, 255});
    }
    if (open) {
        const float wait = session_.Wait();
        Panel({22, 306, 596, 42}, Alpha(ink::Night, .9f), ink::Gold);
        Text(lobby.inMatch ? "Hay una partida en curso. Entras en la siguiente" : wait > 0 ? TextFormat("Empieza en %d", static_cast<int>(std::ceil(wait))) : "Empezando...", 34, lobby.inMatch ? 322.0f : 317.0f, lobby.inMatch ? 10 : 20, ink::Gold);
        Text(TextFormat("%d %s, los demás son bots", lobby.playerCount, lobby.playerCount == 1 ? "persona" : "personas"), 606, 322, 10, ink::Dim, Align::Right);
    } else if (served) {
        if (host) { if (ui_.Button(60, {428, 308, 190, 36}, "EMPEZAR", Look::Primary, false, !lobby.inMatch)) { profile_.Save(); session_.HostStart(c); } }
        else Text(lobby.inMatch ? "Partida en curso: entras luego" : "Espera al anfitrión", 523, 322, 10, WHITE, Align::Center);
    } else if (host) {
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
        Text("Caben 16 personas y los demás son bots", 618, 320, 10, ink::Dim, Align::Right);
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
    // Two columns of three, and below them the picture.
    struct Row { const char* label; float* value; };
    float shake = profile_.shake / 100.0f, parts[3]; for (int k = 0; k < 3; ++k) parts[k] = profile_.volume[static_cast<size_t>(k)] / 100.0f;
    const Row rows[6] = {{"Música", &settings_.music}, {"Efectos", &settings_.sfx}, {"Disparos", &parts[0]}, {"Saltos y pasos", &parts[1]}, {"Locutores", &parts[2]}, {"Sacudida", &shake}};
    const int dragging = ui_.drag; const float half = (w - 18) * .5f;
    for (int i = 0; i < 6; ++i) {
        const float rx = x + i % 2 * (half + 18), ry = y + i / 2 * 32; Text(rows[i].label, rx, ry, 10); Text(TextFormat("%d%%", static_cast<int>(std::lround(*rows[i].value * 100))), rx + half, ry, 10, ink::Gold, Align::Right);
        if (ui_.Slider(140 + i, {rx, ry + 15, half, 7}, *rows[i].value, 0, 1)) {
            profile_.shake = static_cast<int>(std::lround(shake * 100)); for (int k = 0; k < 3; ++k) profile_.volume[static_cast<size_t>(k)] = static_cast<int>(std::lround(parts[k] * 100));
            ApplySettings();
        }
    }
    static const char* const names[] = {"Automáticos", "Bajos", "Medios", "Altos"};
    if (ui_.Button(147, {x, y + 98, half, 20}, TextFormat("Gráficos: %s", names[profile_.graphics]))) { profile_.graphics = (profile_.graphics + 1) % 4; profile_.reached = 0; ApplySettings(); profile_.Save(); }
    if (ui_.Button(148, {x + half + 18, y + 98, half, 20}, profile_.meter ? "FPS y ping: Sí" : "FPS y ping: No", Look::Tab, profile_.meter)) { profile_.meter = !profile_.meter; profile_.Save(); }
    if (dragging >= 140 && dragging < 146 && ui_.drag < 0) {  // released: hear how it is now
        settings_.Save(); profile_.Save();
        if (dragging == 142) sfx_.Play(Snd::Rifle, .8f); else if (dragging == 143) sfx_.Play(Snd::Jump, .8f); else if (dragging == 144) sfx_.Speak("quedan_10", 1);
    }
}

void Coliseum::OptionsPage() {
    Title("OPCIONES", 320, 12, 30);
    if (ui_.Button(1, {14, 14, 76, 22}, "< Volver") || Escape()) { Go(optionsBack_); return; }
    Panel({20, 60, 296, 270}); Text("Sonido y pantalla", 36, 72, 10, ink::Gold); Text("Idioma", 36, 278, 10, ink::Gold); LanguageRow(66, 296);
    AudioOptions(36, 92, 264);
    if (kMobile) Text("Los gráficos cambian del todo al volver a abrir", 168, 220, 10, ink::Dim, Align::Center);
    if (touch_) {
        Text("Todo se guarda solo", 168, 262, 10, {112, 104, 150, 255}, Align::Center);
        Panel({330, 60, 270, 200}); Text("Controles", 346, 72, 10, ink::Gold);
        Wrapped("Izquierda: caminar. Hacia abajo te bajas de una plataforma. Derecha: apuntar; empújala hasta el borde para disparar, o dale un toque para tirarle al más cercano.", {346, 92, 238, 60}, 10, ink::Text);
        Wrapped("Toca tu arma para cambiarla. Los extras, Dash y Abrir aparecen cuando los puedes usar.", {346, 158, 238, 40}, 10, ink::Dim);
        if (ui_.Button(116, {346, 214, 238, 30}, "Acomodar los controles", Look::Primary)) hud_ = true;
        return;
    }
    if (ui_.Button(115, {36, 220, 264, 22}, IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE) ? "Pasar a ventana (F11)" : "Pantalla completa (F11)")) ToggleBorderlessWindowed();
    Panel({330, 60, 270, 270}); Text("Controles", 346, 72, 10, ink::Gold);
    static const char* const keys[][2] = {{"A  D", "Moverte"}, {"W / Espacio", "Saltar"}, {"S", "Bajar de una plataforma"}, {"Shift", "Dash"}, {"Clic", "Disparar"}, {"Clic derecho", "Escudo"}, {"E", "Abrir cofre o tomar arma"}, {"B", "Elegir armas (Deathmatch)"}, {"Q / Rueda", "Cambiar de arma"}, {"R", "Recargar"}, {"1  2  3", "Usar extra o elegir poder"}, {"Z  X  C", "Usar tus 3 extras"}, {"Tab", "Tabla y tus números"}, {"T", "Chat en línea"}, {"Esc", "Pausa"}};
    float y = 92; for (const auto& k : keys) { Keycap(k[0], 346, y); Text(k[1], 440, y + 2, 10); y += 16; }
    Text("Todo se guarda solo", 168, 262, 10, {112, 104, 150, 255}, Align::Center);
}

// What is marked, or a line of the list.
void Coliseum::Take(int row) {
    const royale::Match& m = session_.match; const std::vector<int> around = view_.Around(m, session_.me());
    counters_.pick = row >= 0 && row < static_cast<int>(around.size()) ? (around[static_cast<size_t>(row)] < 0 ? uint16_t{0} : m.drops[static_cast<size_t>(around[static_cast<size_t>(row)])].id) : view_.ChosenId(m, session_.me());
    ++counters_.interact;
}

FighterInput Coliseum::ReadControls() {
    FighterInput in = counters_;
    in.aim = view_.ToWorld(ui_.mouse);
    if (touch_) { const Vector2 c = session_.match.fighters[session_.me()].Center(); in.aim = {c.x + lastAim_.x * 160, c.y + lastAim_.y * 160}; }
    if (paused_ || chatting_) return in;
    in.move = static_cast<float>(IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) - static_cast<float>(IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT));
    in.jump = IsKeyDown(KEY_SPACE) || IsKeyDown(KEY_W) || IsKeyDown(KEY_UP); in.down = IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN);
    in.dash = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT); in.fire = ui_.down && fade_ <= 0 && !OverPanel(); in.shield = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
    const bool several = view_.Around(session_.match, session_.me()).size() > 1; const float wheel = GetMouseWheelMove();
    if (several && wheel != 0) view_.Choose(session_.match, wheel < 0 ? 1 : -1);
    if (IsKeyPressed(KEY_E)) Take(-1);
    if (IsKeyPressed(KEY_Q) || (!several && wheel != 0)) ++counters_.swap;
    if (IsKeyPressed(KEY_R)) ++counters_.reload;
    int pocket = -1; for (int i = 0; i < kPockets; ++i) if (IsKeyPressed(i == 0 ? KEY_Z : i == 1 ? KEY_X : KEY_C)) pocket = i;
    if (touch_) { TouchControls(in); if (now_.extra >= 0) pocket = now_.extra; }
    const royale::Match& m = session_.match; const Fighter& f = m.fighters[session_.me()];
    if (m.PickWeapons()) {  // ask again until the host agrees
        for (int h = 0; h < 2 && resend_ <= 0 && f.alive && !m.over; ++h) if (f.weapons[h] != profile_.loadout[h]) { counters_.choice = static_cast<uint8_t>(profile_.loadout[h]); counters_.choiceHand = static_cast<uint8_t>(h); ++counters_.choose; resend_ = .35f; }
    }
    if (view_.watching < 0) for (int i = 0; i < 3; ++i) if (IsKeyPressed(KEY_ONE + i) || IsKeyPressed(KEY_KP_1 + i) || (touch_ && i < offers_ && now_.card == i)) {
        if (f.offers.empty()) pocket = i; else if (!m.PickWeapons()) { counters_.choice = static_cast<uint8_t>(i); ++counters_.choose; }
    }
    if (pocket >= 0 && f.items[static_cast<size_t>(pocket)]) { counters_.pocket = static_cast<uint8_t>(pocket); ++counters_.use; }
    in.interact = counters_.interact; in.pick = counters_.pick; in.swap = counters_.swap; in.reload = counters_.reload; in.choose = counters_.choose; in.choice = counters_.choice; in.choiceHand = counters_.choiceHand; in.use = counters_.use; in.pocket = counters_.pocket;
    return in;
}

void Coliseum::PlayingPage(float dt) {
    royale::Match& m = session_.match; const int me = session_.me(); const Fighter& f = m.fighters[me];
    const bool out = !f.alive && f.respawn <= 0, finished = Finished();
    const GameMode mode = m.config.mode;
    if (!paused_ && !chatting_ && !m.over && ((mode == GameMode::Test && IsKeyPressed(KEY_F1)) || (m.PickWeapons() && f.active && IsKeyPressed(KEY_B)) || now_.panel)) { panel_ = !panel_; ui_.Click(); }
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
    if (m.intro > kCountdown && !session_.Online() && !paused_ && m.intro < kIntro - .4f && (IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER) || ui_.pressed || (touch_ && now_.freePressed))) session_.SkipIntro();
    if (!frozen) {
        const FighterInput in = ReadControls();
        // Once eliminated there is nobody to wait for offline: hold to skip ahead.
        const int speed = out && !m.over && !session_.Online() && (IsKeyDown(KEY_SPACE) || (touch_ && now_.freeTime > .4f)) ? 6 : 1;
        // On a phone the camera looks where the stick points.
        const Vector2 look = touch_ ? Vector2{kViewW * .5f + now_.aim.x * 95, kViewH * .5f + now_.aim.y * 70} : Vector2{ui_.mouse.x * kViewW / kUiW, ui_.mouse.y * kViewH / kUiH};
        // The last instant, in slow motion.
        const float slow = !m.over || m.winner < 0 ? 1 : overTime_ < 2.2f ? .18f : .5f;
        view_.star = m.over ? m.winner : -1; view_.hurry = 1 / slow;
        for (int i = 0; i < speed; ++i) { session_.Update(in, dt * slow);
            for (const Event& e : session_.events) if (e.type == EventType::Kill && e.b == me && e.a >= kContestants && e.a < kMaxFighters && m.fighters[e.a].kind >= K_Brute) ++bossKills_;
            view_.Consume(m, session_.events, me); session_.events.clear(); session_.BeginPicture(); view_.Update(m, me, look, dt * slow); session_.EndPicture(); }
        session_.watch = out ? view_.watching : -1;
        if (m.over) overTime_ += dt;
    }
    if (out && !m.over && IsChaos(mode) && m.time > 1) Collect(m, me, true);  // out for good: paid at once
    if (m.over) {
        Collect(m, me, true); panel_ = false; const bool won = m.Won(me);
        const auto step = [&](int n, float when) { if (victoryStep_ != n || overTime_ < when) return false; ++victoryStep_; return true; };
        if (step(0, .8f)) { sfx_.Play(won ? Snd::Win : Snd::Last); sfx_.Play(Snd::Gong, .5f); }
        if (step(1, 1.9f)) sfx_.Play(won ? Snd::Chant : Snd::Applause, .85f);
        if (step(2, kResultsAt - kCurtain)) sfx_.Play(Snd::Whoosh, .8f);
        if (overTime_ > 1.6f && overTime_ < kResultsAt - kCurtain && !chatting_ && !paused_ && (ui_.pressed || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE))) overTime_ = kResultsAt - kCurtain;
    }
    // How good the connection of each person is, in the corner below the map.
    view_.links.clear();
    if (session_.mode() == Session::Mode::Client) view_.links.push_back({"Tu conexión", session_.Ping(), session_.Quality(me)});
    else if (session_.host()) for (const auto& p : session_.host()->GetPlayers()) if (p.slot > 0) view_.links.push_back({p.name, session_.PingOf(p.slot), session_.Quality(p.slot)});
    if (view_.links.size() > 5) {  // in a full room, the ones that need attention
        std::stable_sort(view_.links.begin(), view_.links.end(), [](const auto& a, const auto& b) { return a.ping > b.ping; }); view_.links.resize(5);
    }
    if (session_.chat.size() != chatSeen_) { chatSeen_ = session_.chat.size(); chatT_ = 8; }
    chatT_ = std::max(0.0f, chatT_ - dt);
}

void Coliseum::PauseMenu() {
    DrawRectangle(0, 0, kUiW, kUiH, Alpha({10, 6, 22, 255}, .62f));
    Title("PAUSA", 320, 42, 30);
    if (session_.Online()) Text("En línea la partida sigue mientras estás aquí", 320, 78, 10, ink::Gold, Align::Center);
    Panel({180, 94, 280, 232});
    if (ui_.Button(120, {226, 108, 188, 30}, "Seguir", Look::Primary)) paused_ = false;

    AudioOptions(196, 146, 248);
    if (touch_) { if (ui_.Button(123, {226, 270, 188, 20}, "Acomodar los controles")) hud_ = true; }
    else if (ui_.Button(121, {226, 270, 188, 20}, IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE) ? "Pasar a ventana" : "Pantalla completa")) ToggleBorderlessWindowed();
    if (session_.Kind() != net::RoomKind::Friend) {  // the people of this room, to silence or report them
        const auto lobby = session_.Lobby(); int k = 0;
        for (int i = 0; i < net::MAX_PLAYERS; ++i) if (((lobby.activePlayerMask >> i) & 1) && i != session_.me()) {
            const Rectangle r{(k % 2 ? 554.0f : 464.0f), 94 + (k / 2) * 58.0f, 86, 54}; ++k;
            Panel(r); Named(lobby.names[i], true, r.x + 43, r.y + 4, 10, WHITE, Align::Center); PersonButtons(i, {r.x + 3, r.y + 16, 80, 34});
        }
    }
    if (ui_.Button(122, {226, 296, 188, 20}, session_.Boss() ? "Terminar partida" : "Salir de la partida", Look::Danger)) {
        paused_ = false;
        if (session_.Boss() && session_.mode() == Session::Mode::Client) { session_.BackToLobby(); return; }  // the server answers and everybody returns
        Collect(session_.match, session_.me(), session_.match.over);
        if (rankT_ >= 0) { session_.Leave(); ranksBack_ = Page::Home; Go(Page::Ranks); return; }
        if (session_.mode() == Session::Mode::Host) { session_.BackToLobby(); Go(Page::Lobby); }
        else { const bool online = session_.Online(); session_.Leave(); Go(online ? exit_ : testing_ ? Page::Editor : Page::Home); testing_ = false; }
    }
}

// The logo of the winner over the slow motion.
void Coliseum::Victory() {
    const royale::Match& m = session_.match; const int me = session_.me(); const Fighter& f = m.fighters[me]; const Fighter& w = m.fighters[m.winner];
    const float t = overTime_; const bool won = m.Won(me), teams = HasTeams(m.config.mode), alone = m.config.mode == GameMode::Duel;
    const std::string champion = "¡GANA " + Own(w.name) + "!";
    const Color main = teams ? kTeamColors[kTeamInk[w.team]] : won ? Color{38, 104, 236, 255} : Color{92, 70, 168, 255}, edge = won ? ink::Gold : Color{190, 206, 255, 255};
    const float bars = 30 * std::min(1.0f, t * 3);
    DrawRectangleRec({0, 0, kUiW, bars}, BLACK); DrawRectangleRec({0, kUiH - bars, kUiW, bars}, BLACK);
    if (t < .3f) DrawRectangle(0, 0, kUiW, kUiH, Alpha(WHITE, 1 - t / .3f));
    if (t < .5f) return;
    const Vector2 at{320, 118}; const float p = std::clamp((t - .5f) / .3f, 0.0f, 1.0f), grow = p < 1 ? 3.2f - 2.2f * p * p : 1 + .10f * std::exp(-(t - .8f) * 7) * std::cos((t - .8f) * 22), show = std::min(1.0f, p * 1.6f);
    auto poly = [](std::initializer_list<Vector2> q, Color c) { const Vector2* v = q.begin(); DrawTriangle(v[0], v[2], v[1], c); DrawTriangle(v[0], v[3], v[2], c); };
    if (t > .8f) {  // rays that turn behind it, and a wave when it lands
        const float a = std::min(1.0f, (t - .8f) * 3);
        BeginBlendMode(BLEND_ADDITIVE);
        for (int k = 0; k < 14; ++k) { const float g = k * PI / 7 + t * .35f, d = .11f; DrawTriangle(at, {at.x + std::cos(g + d) * 420, at.y + std::sin(g + d) * 420}, {at.x + std::cos(g - d) * 420, at.y + std::sin(g - d) * 420}, Alpha(edge, (won ? .13f : .06f) * a)); }
        art_.DrawGlow(at, 210, Alpha(main, .6f * a));
        if (const float r = (t - .8f) * 620; r < 700) DrawRing(at, r, r + 16, 0, 360, 48, Alpha(edge, .7f * (1 - r / 700)));
        EndBlendMode();
    }
    rlPushMatrix(); rlTranslatef(at.x, at.y, 0); rlRotatef(-3.5f, 0, 0, 1); rlScalef(grow, grow, 1);
    const char* word = won ? "¡VICTORIA!" : alone ? champion.c_str() : teams ? (w.team ? "GANAN LOS AZULES" : "GANAN LOS ROJOS") : "TENEMOS CAMPEÓN"; const int size = won ? 60 : 30;
    const float half = TextWidth(word, size) * .5f + 34, h = won ? 42.0f : 27.0f;
    poly({{-half - 14, -h + 8}, {half + 22, -h + 2}, {half + 6, h + 6}, {-half - 28, h + 2}}, Alpha({8, 6, 24, 255}, .8f * show));
    poly({{-half - 8, -h}, {half + 14, -h - 4}, {half, h - 2}, {-half - 20, h - 6}}, Alpha(edge, show));
    poly({{-half - 3, -h + 4}, {half + 8, -h}, {half - 4, h - 6}, {-half - 13, h - 10}}, Alpha(main, show));
    poly({{-half - 3, -h + 4}, {half + 8, -h}, {half + 2, -4}, {-half - 8, -4}}, Alpha(Mix(main, WHITE, .35f), .55f * show));
    // Every letter jumps once when the logo lands.
    OutlinedText(word, 3, -size * .5f + 1, size, Alpha({6, 8, 40, 255}, .7f * show), Align::Center, Alpha({6, 8, 40, 255}, .5f * show));
    OutlinedText(word, 0, -size * .5f - 2, size, Alpha(won ? Color{255, 246, 196, 255} : WHITE, show), Align::Center, Alpha({14, 12, 60, 255}, show));
    rlPopMatrix();
    if (t > 1.1f) {
        const float a = std::min(1.0f, (t - 1.1f) * 4), y = 190 + (1 - a) * 14; std::string line, small;
        if (teams) line = TextFormat("Rojos %d  -  %d Azules", m.TeamScore(0), m.TeamScore(1)); else line = won ? (IsChaos(m.config.mode) ? TextFormat("El último de %d", m.config.totalFighters) : "Llegaste primero a la meta") : Own(w.name);
        small = !f.active ? "" : won ? TextFormat("%d kills", f.kills) : TextFormat("Quedaste en el lugar %d", std::max(1, f.place));
        OutlinedText(line.c_str(), 320, y, 20, Alpha(edge, a), Align::Center); OutlinedText(small.c_str(), 320, y + 24, 10, Alpha(WHITE, a), Align::Center);
        if (coinsWon_ && t > 1.7f) OutlinedText(TextFormat("+%d monedas", coinsWon_), 320, y + 40, 10, Alpha(ink::Gold, std::min(1.0f, (t - 1.7f) * 4)), Align::Center);
    }
    if (won && t > .8f) for (int k = 0; k < 110; ++k) {  // confetti
        const float s = t - .8f - (k % 11) * .07f; if (s < 0) continue;
        const float r1 = std::fmod(k * .6180f, 1.0f), r2 = std::fmod(k * .7548f, 1.0f), side = k % 2 ? 1.0f : -1.0f, x = (k % 2 ? -10.0f : 650.0f) + side * (60 + 330 * r1) * (1 - std::exp(-s * 1.6f)) + std::sin(s * 5 + k) * 6, y = 330 - (150 + 240 * r2) * (1 - std::exp(-s * 2.6f)) * 1.15f + 46 * s * s;
        const float turn = std::fabs(std::sin(s * (5 + 4 * r2) + k)); DrawRectanglePro({x, y, 6, 1 + 4 * turn}, {3, 2}, k * 40 + s * 200, kTeamColors[k % kColorCount]);
    }
    if (t > 2.4f) Text(touch_ ? "Toca para seguir" : "Clic para seguir", 320, kUiH - 20, 10, Alpha(ink::Dim, .8f), Align::Center);
}

// Slanted bands that cover the picture and leave the table behind.
void Coliseum::Curtain() {
    if (!session_.match.over) return;
    const float c = (overTime_ - kResultsAt) / kCurtain + 1; if (c <= 0 || c >= 2) return;
    constexpr int bands = 6; constexpr float tall = 360.0f / bands;
    for (int k = 0; k < bands; ++k) {
        auto ease = [&](float v) { v = std::clamp(v * 1.5f - k * .09f, 0.0f, 1.0f); return v * v * (3 - 2 * v); };
        const float right = -40 + 760 * ease(c), left = c > 1 ? -40 + 760 * ease(c - 1) : -40, y = k * tall;
        if (right <= left) continue;
        DrawRectangleRec({left, y, right - left, tall + 1}, k % 2 ? Color{58, 36, 116, 255} : Color{44, 28, 92, 255});
        DrawRectangleRec({right - 8, y, 8, tall + 1}, ink::Gold); if (c > 1) DrawRectangleRec({left, y, 6, tall + 1}, ink::Gold);
    }
}

void Coliseum::Results() {
    const royale::Match& m = session_.match; const int me = session_.me(); const Fighter& f = m.fighters[me]; const bool won = m.Won(me), teams = HasTeams(m.config.mode);
    DrawRectangle(0, 0, kUiW, kUiH, Alpha({10, 6, 22, 255}, .74f));
    if (m.config.mode == GameMode::Ranked && RankResult()) return;
    if (teams && m.winner >= 0 && !won) Title(m.fighters[m.winner].team ? "GANARON LOS AZULES" : "GANARON LOS ROJOS", 320, 18, 30, Align::Center, WHITE, kTeamColors[kTeamInk[m.fighters[m.winner].team]]);
    else if (won) Title("¡VICTORIA!", 320, 14, 40); else Title(TextFormat("LUGAR %d", std::max(1, f.place)), 320, 14, 40, Align::Center, WHITE, {150, 170, 240, 255});
    Panel({22, 66, 176, 234});
    if (m.winner >= 0) {
        const Fighter& w = m.fighters[m.winner]; const Color team = kTeamColors[w.color];
        Text(IsChaos(m.config.mode) ? "Último en pie" : m.config.mode == GameMode::Duel ? "Ganó el duelo" : teams ? "El mejor del equipo" : "Primer lugar", 110, 76, 10, ink::Gold, Align::Center);
        BeginBlendMode(BLEND_ADDITIVE); art_.DrawGlow({110, 160}, 80, Alpha(team, .5f)); EndBlendMode();
        Hero(w.outfit, w.color, {110, 226 - std::fabs(std::sin(time_ * 4)) * 10}, 5, std::fabs(std::sin(time_ * 4)) > .3f ? PoseJump : PoseIdle);
        Named(w.name.c_str(), true, 110, 240, 20, WHITE, Align::Center);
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
    if (coinsWon_) {  // where every coin comes from
        std::string why; for (const auto& [name, n] : coinLines_) why += (why.empty() ? "" : "    ") + name + " +" + std::to_string(n);
        const std::string total = TextFormat("+%d monedas  (tienes %d)", coinsWon_, profile_.coins);
        DrawRectangleRec({22, 46, 176, 16}, Alpha(ink::Night, .9f)); Text(total.c_str(), 110, 49, 10, ink::Gold, Align::Center);
        Text(why.c_str(), 320, 302, 10, ink::Gold, Align::Center);
        if (giftSlot_ >= 0) { DrawRectangleRec({414, 46, 204, 16}, Alpha(ink::Night, .9f)); Text(GiftText().c_str(), 516, 49, 10, ink::Good, Align::Center); }
    }
    std::vector<int> order; for (int i = 0; i < kContestants; ++i) if (m.fighters[i].active || m.fighters[i].place > 0) order.push_back(i);
    std::sort(order.begin(), order.end(), [&](int a, int b) { const int pa = a == m.winner ? 0 : m.fighters[a].place, pb = b == m.winner ? 0 : m.fighters[b].place; return pa < pb; });
    const int mine = static_cast<int>(std::find(order.begin(), order.end(), me) - order.begin()); constexpr int rows = 11;
    if (static_cast<int>(order.size()) > rows) { if (mine >= rows) order[rows - 1] = me; order.resize(rows); }  // the first ones and you
    y = 92; for (size_t k = 0; k < order.size(); ++k) { const Fighter& o = m.fighters[order[k]]; if (order[k] == me) DrawRectangleRec({418, y - 2, 196, 15}, Alpha(ink::Gold, .25f)); Text(TextFormat("%d", order[k] == me ? mine + 1 : static_cast<int>(k) + 1), 438, y, 10, k ? ink::Dim : ink::Gold, Align::Right); Named(o.name.c_str(), true, 444, y, 10, Mix(kTeamColors[o.color], WHITE, .4f)); Text(TextFormat("%d", o.kills), 560, y, 10, WHITE, Align::Right); Text(TextFormat("%d", static_cast<int>(o.damageDone)), 608, y, 10, WHITE, Align::Right); y += 18; }
    if (session_.mode() == Session::Mode::Offline) {
        if (ui_.Button(130, {208, 312, 196, 34}, "OTRA PARTIDA", Look::Primary) || IsKeyPressed(KEY_ENTER)) { StartOffline(); return; }
        if (ui_.Button(131, {22, 318, 176, 24}, testing_ ? "Volver al editor" : "Menú principal") || Escape()) { session_.Leave(); Go(testing_ ? Page::Editor : Page::Home); testing_ = false; return; }
        if (!testing_ && ui_.Button(132, {414, 318, 204, 24}, IsChaos(m.config.mode) ? "Cambiar modo" : "Cambiar arena")) { const bool where = !IsChaos(session_.match.config.mode); session_.Leave(); Go(Page::Setup); setupStep_ = where; }
    } else if (session_.mode() == Session::Mode::Host) {
        if (ui_.Button(133, {208, 312, 196, 34}, "VOLVER A LA SALA", Look::Primary) || IsKeyPressed(KEY_ENTER)) { session_.BackToLobby(); Go(Page::Lobby); }
    } else {
        if (session_.Boss()) { if (ui_.Button(133, {208, 312, 196, 34}, "VOLVER A LA SALA", Look::Primary) || IsKeyPressed(KEY_ENTER)) session_.BackToLobby(); return; }
        Text(session_.Kind() == net::RoomKind::Public ? "La siguiente partida empieza en un momento" : "Esperando a que el anfitrión vuelva a la sala", 320, 316, 10, WHITE, Align::Center);
        if (ui_.Button(134, {232, 330, 176, 22}, "Salir")) { session_.Leave(); Go(exit_); }
    }
}

float Coliseum::PadWidth() const { return static_cast<float>(GetScreenWidth()) / (Fit(kUiW, kUiH).height / kUiH); }

// The band plays harder the closer the fight is, and everything with a boss.
void Coliseum::Show() {
    sfx_.Update();
    const float dt = GetFrameTime(), loud = settings_.music * sfx_.Duck();
    sfx_.band = !songs_.Has(Scene::Fight);  // the synthesised one, when there are no songs
    if (page_ != Page::Playing) { sfx_.Music(-1, 0); bossT_ = 0; songs_.Update(page_ == Page::Editor ? Scene::Silence : Scene::Menu, loud * .5f, dt); return; }
    const royale::Match& m = session_.match; const int me = view_.watching >= 0 ? view_.watching : session_.me(); const Fighter& f = m.fighters[me]; const Vector2 c = f.Center();
    float heat = f.hurt > 0 || f.muzzle > 0 ? 1.0f : 0.0f, boss = IsChaos(m.config.mode) && m.InPlay() <= 10 ? .7f : 0.0f;
    for (int i = 0; i < kMaxFighters; ++i) {
        const Fighter& e = m.fighters[i]; if (i == me || !e.active || !e.alive || e.hidden) continue;
        const float d = Vector2Distance(e.Center(), c);
        if (IsBoss(e.kind) && d < (IsGiant(e.kind) ? 1100 : 480)) boss = 1;
        if (d < 420) heat = std::max(heat, 1 - d / 700);
    }
    fight_ += (heat - fight_) * std::min(1.0f, GetFrameTime() * (heat > fight_ ? 2.5f : .35f));
    sfx_.Music(static_cast<int>(m.theme), paused_ ? .3f : .62f, fight_, boss);
    bossT_ = boss >= 1 ? 12 : std::max(0.0f, bossT_ - dt);  // its song stays a while after it is gone
    songs_.Update(bossT_ > 0 ? Scene::Boss : Scene::Fight, loud * (paused_ ? .25f : .45f), dt);
}

// Fingers become a pointer for the menus and controls for the match.
void Coliseum::ReadFingers(const std::vector<Finger>* fake, float dt) {
    const Rectangle fit = Fit(kUiW, kUiH); const float unit = fit.height / kUiH, width = PadWidth(), side = (width - kUiW) * .5f;
    std::vector<Finger> fingers;
    if (fake) fingers = *fake;
    else {
        for (int i = 0; i < std::min(GetTouchPointCount(), 10); ++i) { const Vector2 at = GetTouchPosition(i); fingers.push_back({GetTouchPointId(i), {at.x / unit, (at.y - fit.y) / unit}}); }
        if (!kMobile && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) { const Vector2 at = GetMousePosition(); fingers.assign(1, {1, {at.x / unit, (at.y - fit.y) / unit}}); }
    }
    context_ = {}; context_.playing = page_ == Page::Playing && !paused_ && !hud_ && !chatting_ && !session_.match.over;
    if (page_ == Page::Playing) {
        const royale::Match& m = session_.match; const int me = session_.me(); const Fighter& f = m.fighters[me];
        context_.dead = !f.alive; context_.dash = f.stats.dashCharges > 0; for (int k = 0; k < kPockets; ++k) context_.extras[k] = f.items[k] ? f.itemCount[k] : 0;
        context_.paint = [this, &f](int k, Vector2 at, float r) { const float s = std::max(1.0f, std::floor(r / 8)); art_.DrawItem(f.items[k], {at.x - 5.5f * s, at.y - 5.5f * s}, s); }; context_.dashes = f.body.dashes;
        context_.dashFill = 1 - f.body.dashCooldown / (kDashRefill * f.stats.dashCooldown);
        context_.chest = f.alive && m.NearChest(me) >= 0; context_.use = context_.chest || (f.alive && m.NearDrop(me) >= 0);
        context_.panel = !m.over && f.active && (m.config.mode == GameMode::Test || m.PickWeapons()); context_.chat = session_.Online();
        if (panel_) { const Rectangle r = PanelRect(); context_.covered = {r.x + side, r.y, r.width, r.height}; }
        if (!f.offers.empty() && view_.watching < 0) for (int i = 0; i < 3; ++i) { Rectangle r = royale::View::OfferCard(i); r.x += side; if (f.offers.front().perks[i] < P_COUNT) context_.cards.push_back(r); }
        offers_ = static_cast<int>(context_.cards.size());
        const size_t rows = view_.Around(m, me).size(); if (rows > 1 && view_.watching < 0) for (size_t i = 0; i < rows; ++i) { Rectangle r = view_.Row(static_cast<int>(i)); r.x += side; context_.cards.push_back(r); }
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
    if (now_.use) Take(-1);
    if (now_.card >= offers_) Take(now_.card - offers_);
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
    const Rectangle uiRect = Fit(kUiW, kUiH);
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
    if (autoJoin_ > 0 && page_ == Page::Home) Go(Page::Custom);
    if (page_ == Page::Playing && ((wasOnline && !session_.Online()) || (session_.mode() == Session::Mode::Client && !session_.playing()))) Collect(session_.match, session_.me(), session_.match.over);
    if (wasOnline && !session_.Online() && page_ != Page::Home) { const std::string why = session_.error(); Go(exit_); notice_ = why.empty() ? "Se cerró la conexión" : why; session_.ClearError(); }
    if ((page_ == Page::Online || page_ == Page::Custom) && session_.InLobby()) Go(Page::Lobby);
    if (page_ == Page::Setup && picking_ && !session_.InLobby()) Go(exit_);
    if (page_ == Page::Playing && session_.mode() == Session::Mode::Client && !session_.playing()) Go(Page::Lobby);
    auto begin = [&] {
        if (!session_.started) return;
        session_.started = false; view_.Begin(session_.match, session_.me()); Go(Page::Playing);
        paused_ = chatting_ = recorded_ = false; overTime_ = 0; newRecord_ = victoryStep_ = 0; coinLines_.clear(); counters_ = {}; chatT_ = 0;
        bossKills_ = coinsWon_ = 0; giftSlot_ = -1; panelHand_ = 0; resend_ = 0; panel_ = session_.match.config.mode == GameMode::Test;
        sfx_.Play(Snd::Start, .8f); fight_ = 0;
        const GameMode kind = session_.match.config.mode;
        if (kind == GameMode::Ranked) sfx_.Speak("ranked", 4); else if (IsChaos(kind)) { int line = GetRandomValue(1, 3); if (line == 2 && session_.match.config.totalFighters != kCrowd) line = 1; sfx_.Speak(TextFormat("bienvenida_%d", line), 4); } else if (kind == GameMode::Deathmatch) sfx_.Speak("duelo_libre", 4); else if (kind == GameMode::Teams || kind == GameMode::Pairs) sfx_.Speak("equipos", 4); else if (kind == GameMode::Duel) sfx_.Speak("bienvenida_1", 4); else if (kind == GameMode::GunGame) sfx_.Speak("escalera", 4);
    };
    begin(); ReadNews();
    Measure(page_ == Page::Playing ? &session_.match : nullptr);
    if (page_ == Page::Playing) PlayingPage(dt);
    else if (session_.playing() && session_.mode() == Session::Mode::Host) session_.Update({}, dt);
    Show();

    BeginLayer(world_, false);
    const bool match = page_ == Page::Playing;
    if (match) { session_.BeginPicture(); view_.DrawWorld(session_.match, session_.me()); session_.EndPicture(); } else if (page_ == Page::Editor) view_.DrawBackdrop(editor_.arena.theme, {600, 0}, time_); else Background(dt);
    EndLayer(false);
    if (page_ == Page::Setup || page_ == Page::Lobby) EnsurePreview();
    BeginLayer(canvas_, true);
    switch (page_) {
        case Page::Home: { const bool modal = updateT_ >= 0 || updater_.state == UpdateService::State::Installing || newsOpen_; if (modal) ui_.enabled = false; HomePage(); if (updateT_ < 0) NewsBox(); AutoUpdate(dt); break; }
#ifdef ARENA_ADMIN
        case Page::Desk: DeskPage(); break;
#else
        case Page::Desk: break;
#endif
        case Page::Setup: SetupPage(); break;
        case Page::Play: PlayPage(); break;
        case Page::Online: OnlinePage(); break;
        case Page::Custom: CustomPage(); break;
        case Page::Lobby: LobbyPage(); break;
        case Page::Character: CharacterPage(); break;
        case Page::Draw: DrawPage(); break;
        case Page::Ranks: if (!RankResult()) RanksPage(); break;
        case Page::Arsenal: ArsenalPage(); break;
        case Page::Modes: ModesPage(); break;
        case Page::Options: OptionsPage(); break;
        case Page::Editor: EditorPage(dt); break;
        case Page::Playing: {
            const royale::Match& m = session_.match; const Fighter& f = m.fighters[session_.me()];
            const bool results = Finished(), ending = m.over && m.winner >= 0 && !results;
            if (!m.over || (!results && !ending)) view_.DrawHud(m, session_.me(), paused_ || OverPanel() ? Vector2{-50, -50} : !touch_ ? ui_.mouse : now_.aiming ? view_.ToCanvas({f.Center().x + now_.aim.x * 95, f.Center().y + now_.aim.y * 95}) : Vector2{-50, -50}, (IsKeyDown(KEY_TAB) || now_.scores) && !chatting_);
            if (!f.alive && f.respawn <= 0 && !m.over && !paused_) Text(touch_ ? (session_.Online() ? "" : "Deja el dedo puesto para acelerar") : session_.Online() ? "Esc: salir de la partida" : "Mantén Espacio: acelerar     Esc: salir", 320, 290, 10, ink::Dim, Align::Center);
            if (!f.alive && f.respawn <= 0 && !m.over && !paused_ && coinsWon_) Text(TextFormat("Ya ganaste %d monedas en esta partida", coinsWon_), 320, 304, 10, ink::Gold, Align::Center);
            if (session_.Online()) ChatBox({7, 190, 240, 112}, false);
            if (m.PickWeapons() && f.active && !panel_ && !m.over && m.time < 12) Text(touch_ ? "Toca + para elegir tus armas" : "B: elige tus armas", 320, 280, 10, ink::Gold, Align::Center);
            if (panel_ && !results && !paused_) { if (m.config.mode == GameMode::Test) TestPanel(); else WeaponPicker(); }
            if (ending) Victory();
            if (results) Results(); else if (paused_) PauseMenu();
            Curtain();
            break;
        }
    }
    SongNote();
    if (hud_) { ui_.enabled = true; HudEditorDrag(); HudEditor(); }
    ui_.DrawKeyboard();
    if (touch_) {} else if (page_ != Page::Playing || paused_ || OverPanel() || Finished()) {  // arrow pointer
        const Vector2 m{std::floor(ui_.mouse.x), std::floor(ui_.mouse.y)};
        for (int k = 0; k < 11; ++k) DrawRectangleRec({m.x - 1, m.y - 1 + k, std::min(k, 7) + 3.0f, 1}, {12, 9, 24, 255});
        for (int k = 0; k < 8; ++k) DrawRectangleRec({m.x, m.y + k, k + 1.0f, 1}, ui_.hot >= 0 ? ink::Gold : WHITE);
    }
    EndLayer(true);
    begin();  // a button of this frame may have started a match

    BeginDrawing(); ClearBackground(touch_ ? Color{12, 9, 24, 255} : BLACK);
    PresentLayer(world_, uiRect, false, 1, match ? Vector2{static_cast<float>(view_.Width()), static_cast<float>(view_.Height())} : Vector2{kViewW, kViewH}); PresentLayer(canvas_, uiRect, true);
    if (touch_ && (hud_ || context_.playing)) {
        Camera2D units{}; units.offset = {0, uiRect.y}; units.zoom = uiRect.height / kUiH;
        BeginMode2D(units); if (hud_) pad_.DrawEditor(PadWidth()); else pad_.Draw(PadWidth(), context_); EndMode2D();
    }
    if (fade_ > 0) DrawRectangleRec(uiRect, Alpha({12, 8, 26, 255}, fade_ * .85f));
    EndDrawing();
    return action_;
}
}  // namespace ac::app
