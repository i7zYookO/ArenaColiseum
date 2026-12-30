#include "app/Coliseum.h"
#include "raymath.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstring>

#ifndef ARENA_VERSION_STRING
#define ARENA_VERSION_STRING "desarrollo"
#endif

namespace ac::app {
using namespace royale;
namespace {
constexpr const char* kSkillNames[3] = {"Tranquila", "Reñida", "Brutal"};
constexpr const char* kSkillBlurbs[3] = {"Rivales lentos y con mala puntería", "Rivales que esquivan y buscan cofres", "Rivales rápidos que no perdonan"};
Color Alpha(Color c, float a) { c.a = static_cast<unsigned char>(c.a * std::clamp(a, 0.0f, 1.0f)); return c; }
float Wave(float t) { return .5f + .5f * std::sin(t); }
Rectangle Fit(float w, float h) {
    const float s = std::max(.01f, std::min(GetScreenWidth() / w, GetScreenHeight() / h));
    return {(GetScreenWidth() - w * s) * .5f, (GetScreenHeight() - h * s) * .5f, w * s, h * s};
}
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
    profile_.Load(); address_ = profile_.address;
    art_.Load(); sfx_.Load(); ui_.sfx = &sfx_;
    world_ = LoadRenderTexture(kViewW, kViewH); canvas_ = LoadRenderTexture(kUiW, kUiH);
    SetTextureFilter(world_.texture, TEXTURE_FILTER_POINT); SetTextureFilter(canvas_.texture, TEXTURE_FILTER_POINT);
    theme_ = profile_.arena; ApplySettings();
}

void Coliseum::Unload() {
    session_.Leave(); view_.Unload();
    for (auto& p : previews_) UnloadRenderTexture(p);
    previews_.clear();
    if (world_.id) UnloadRenderTexture(world_);
    if (canvas_.id) UnloadRenderTexture(canvas_);
    world_ = canvas_ = {};
    sfx_.Unload(); art_.Unload();
}

void Coliseum::ApplySettings() { sfx_.master = settings_.sfx; view_.shakeAmount = profile_.shake / 100.0f; }

void Coliseum::Go(Page page) { page_ = page; fade_ = 1; ui_.focus = -1; ui_.drag = -1; notice_.clear(); }

// Thumbnails are made one per frame, so opening the menu never stalls.
void Coliseum::EnsurePreview() {
    if (previews_.size() >= arenas_.size()) return;
    const Arena& arena = arenas_[previews_.size()];
    RenderTexture2D full = art_.BakeMap(arena.map, arena.theme), small = LoadRenderTexture(264, 132);
    SetTextureFilter(full.texture, TEXTURE_FILTER_BILINEAR);
    BeginLayer(small, false);
    view_.DrawBackdrop(arena.theme, {600, 0}, 0, 264, 132);
    const float W = static_cast<float>(full.texture.width), H = static_cast<float>(full.texture.height), w = std::min(W, 900.0f), h = w * .5f;
    DrawTexturePro(full.texture, {(W - w) * .5f, std::max(0.0f, H * .30f - (H - h) * .0f - 40), w, -h}, {0, 0, 264, 132}, {}, 0, WHITE);
    EndLayer(false);
    UnloadRenderTexture(full);
    previews_.push_back(small);
}

void Coliseum::Background(float dt) {
    (void)dt;
    const Theme theme = arenas_[theme_].theme;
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

void Coliseum::Hero(int character, int color, Vector2 feet, float scale, int pose, bool weapon) {
    DrawEllipse(static_cast<int>(feet.x), static_cast<int>(feet.y), 9 * scale, 2.2f * scale, Alpha(BLACK, .4f));
    art_.DrawCharacter(character, color, pose, feet, false, WHITE, scale);
    if (weapon) { static constexpr int show[8] = {21, 5, 40, 44, 30, 35, 25, 12}; art_.DrawWeapon(show[character % 8] % kWeaponCount, {feet.x + 2 * scale, feet.y - 6 * scale}, -.12f + .05f * std::sin(time_ * 2), scale); }
}

void Coliseum::UpdateCloud() {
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

void Coliseum::HomePage() {
    const float bob = std::sin(time_ * 1.6f) * 2;
    Title("ARENA", 40, 24 + bob, 30, Align::Left, {255, 255, 255, 255}, {190, 182, 226, 255});
    Title("COLISEUM", 40, 54 + bob, 50, Align::Left);
    Text("Doce entran. Junta mejoras, arma combos y sobrevive.", 42, 114, 10, {216, 208, 240, 255});
    if (ui_.Button(10, {40, 136, 204, 38}, "JUGAR", Look::Primary)) Go(Page::Setup);
    if (ui_.Button(11, {40, 182, 204, 32}, "EN LÍNEA")) Go(Page::Online);
    if (ui_.Button(12, {40, 224, 98, 24}, "Personaje")) { characterBack_ = Page::Home; Go(Page::Character); }
    if (ui_.Button(13, {146, 224, 98, 24}, "Arsenal")) Go(Page::Arsenal);
    if (ui_.Button(14, {40, 256, 98, 24}, "Más modos")) Go(Page::Modes);
    if (ui_.Button(15, {146, 256, 98, 24}, "Opciones")) { optionsBack_ = Page::Home; Go(Page::Options); }
    if (ui_.Button(16, {40, 288, 204, 22}, "Salir")) action_ = Action::Quit;
#ifdef ARENA_ADMIN
    if (ui_.Button(17, {40, 318, 204, 20}, "Admin: skins")) action_ = Action::Cosmetics;
#endif
    const Identity& me = profile_.me;
    const int pose = PoseIdle + (std::fmod(time_, .9f) > .45f);
    const Color team = kTeamColors[me.color];
    BeginBlendMode(BLEND_ADDITIVE); art_.DrawGlow({450, 200}, 130 + 6 * Wave(time_ * 2), Alpha(team, .35f)); EndBlendMode();
    DrawRectangleRec({382, 280, 136, 6}, Mix(team, {40, 30, 60, 255}, .35f)); DrawRectangleRec({382, 286, 136, 20}, {38, 31, 66, 255}); DrawRectangleRec({390, 306, 120, 5}, {24, 19, 44, 255});
    Hero(me.character, me.color, {450, 281}, 7, pose, true);
    Text(me.name.c_str(), 450, 291, 10, WHITE, Align::Center);
    Text(TextFormat("%s  ·  %d partidas  ·  %d victorias  ·  %d kills", kCharacterNames[me.character], profile_.matches, profile_.wins, profile_.kills), 450, 320, 10, ink::Dim, Align::Center);
    UpdateCloud();
}

bool Coliseum::ArenaCard(int id, int arena, Rectangle r, bool selected, bool active) {
    const bool over = active && ui_.Hover(r);
    const Rectangle b{r.x, r.y - (over ? 1 : 0), r.width, r.height};
    Panel(b, ink::Panel, selected ? ink::Gold : over ? ink::Sky : ink::Line);
    const Rectangle pic{b.x + 3, b.y + 3, b.width - 6, b.height - 34};
    if (arena < static_cast<int>(previews_.size())) DrawTexturePro(previews_[arena].texture, {0, 0, 264, -132}, pic, {}, 0, selected || over ? WHITE : Color{190, 184, 214, 255});
    else { DrawRectangleRec(pic, ink::Night); Text("...", pic.x + pic.width * .5f, pic.y + pic.height * .4f, 10, ink::Dim, Align::Center); }
    Text(arenas_[arena].map.name.c_str(), b.x + 7, b.y + b.height - 28, 10, selected ? ink::Gold : WHITE);
    Text(arenas_[arena].tagline, b.x + 7, b.y + b.height - 15, 10, ink::Dim);
    if (selected) DrawRectangleLinesEx({b.x - 1, b.y - 1, b.width + 2, b.height + 2}, 1, ink::Gold);
    if (over && ui_.lastHot != id) sfx_.Play(Snd::Hover);
    if (over) ui_.hot = id;
    if (over && ui_.pressed) { ui_.Click(); return true; }
    return false;
}

void Coliseum::SetupPage() {
    EnsurePreview();
    Header("ELIGE TU ARENA", Page::Home);
    for (int i = 0; i < static_cast<int>(arenas_.size()); ++i)
        if (ArenaCard(20 + i, i, {22 + (i % 3) * 202.0f, 52 + (i / 3) * 112.0f, 192, 104}, profile_.arena == i)) { profile_.arena = i; theme_ = i; }
    Panel({22, 280, 596, 68}, Alpha(ink::Panel, .92f));
    Text("Dificultad", 34, 288, 10, ink::Dim);
    for (int i = 0; i < 3; ++i) if (ui_.Button(30 + i, {34 + i * 78.0f, 302, 72, 20}, kSkillNames[i], Look::Tab, profile_.skill == i)) profile_.skill = i;
    Text(kSkillBlurbs[profile_.skill], 34, 329, 10, ink::Dim);
    Text("Rivales", 290, 288, 10, ink::Dim);
    if (ui_.Button(33, {290, 302, 24, 20}, "-", Look::Normal, false, profile_.fighters > 2)) --profile_.fighters;
    Text(TextFormat("%d", profile_.fighters - 1), 336, 303, 20, WHITE, Align::Center);
    if (ui_.Button(34, {358, 302, 24, 20}, "+", Look::Normal, false, profile_.fighters < kMaxFighters)) ++profile_.fighters;
    if (ui_.Button(35, {440, 292, 164, 40}, "¡A PELEAR!", Look::Primary) || (IsKeyPressed(KEY_ENTER) && !typing_)) StartOffline();
}

void Coliseum::StartOffline() {
    profile_.Save();
    MatchConfig c; c.arena = profile_.arena; c.skill = static_cast<BotSkill>(profile_.skill); c.totalFighters = profile_.fighters;
    c.seed = static_cast<uint32_t>(GetRandomValue(1, 2000000000));
    session_.StartOffline(arenas_[c.arena], c, profile_.me);
}

void Coliseum::OnlinePage() {
    const bool busy = session_.Connecting();
    Title("EN LÍNEA", 320, 12, 30);
    if (ui_.Button(1, {14, 14, 76, 22}, busy ? "Cancelar" : "< Volver") || Escape()) { if (busy) { session_.Leave(); notice_ = "Conexión cancelada"; } else Go(Page::Home); }
    Text(TextFormat("Entras como %s", profile_.me.name.c_str()), 320, 48, 10, ink::Dim, Align::Center);

    Panel({40, 70, 270, 150});
    Title("CREAR SALA", 175, 82, 20);
    Wrapped("Tu PC lleva la partida. Pásales tu dirección a tus amigos y empieza cuando estén listos.", {56, 112, 238, 40}, 10, ink::Dim, Align::Center);
    if (ui_.Button(40, {75, 172, 200, 34}, "Crear sala", Look::Primary, false, !busy)) {
        if (session_.Open(profile_.me)) { MatchConfig c; c.arena = profile_.arena; c.skill = static_cast<BotSkill>(profile_.skill); c.totalFighters = std::max(4, profile_.fighters); session_.SetLobby(c); chatSeen_ = 0; Go(Page::Lobby); return; }
        notice_ = session_.error();
    }
    Panel({330, 70, 270, 150});
    Title("UNIRTE", 465, 82, 20);
    Text("Dirección de quien creó la sala", 465, 112, 10, ink::Dim, Align::Center);
    const bool enter = ui_.TextField(41, {350, 130, 230, 22}, address_, 60, "Por ejemplo 100.64.0.12", true);
    if (ui_.Button(42, {365, 172, 200, 34}, busy ? "Conectando..." : "Unirme", Look::Primary, false, !busy && !address_.empty()) || (enter && !busy)) {
        std::string host; uint16_t port = 0;
        if (!ParseEndpoint(address_, host, port)) notice_ = "Esa dirección no está completa. Ejemplo: 192.168.1.20";
        else { profile_.address = address_; profile_.Save(); notice_ = "Buscando la sala en " + address_ + "..."; chatSeen_ = 0; if (!session_.Join(host, port, profile_.me)) notice_ = session_.error(); }
    }
    if (!notice_.empty()) { const float w = std::min(560.0f, TextWidth(notice_.c_str()) + 30); DrawRectangleRec({320 - w * .5f, 230, w, 20}, Alpha(ink::Night, .85f)); Text(notice_.c_str(), 320, 235, 10, busy ? ink::Sky : ink::Gold, Align::Center); }
    Panel({40, 260, 560, 84}, Alpha(ink::Panel, .85f));
    Text("¿Qué dirección uso?", 54, 268, 10, ink::Gold);
    Text("Misma casa:", 54, 285, 10, WHITE); Text("la dirección \"Casa\" que ve quien crea la sala.", 134, 285, 10, ink::Dim);
    Text("Otra red:", 54, 301, 10, WHITE); Text("abran Tailscale en las dos PCs y usen la dirección \"Tailscale\".", 134, 301, 10, ink::Dim);
    Text("Con túnel:", 54, 317, 10, WHITE); Text("también sirve un nombre con puerto, como sala.ejemplo.net:12345.", 134, 317, 10, ink::Dim);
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
        const Rectangle r{22 + i * 101.0f, 52, 94, 122}; const bool here = (lobby.activePlayerMask >> i) & 1, mine = here && i == lobby.yourSlot;
        const Color team = kTeamColors[lobby.colors[i] % kColorCount];
        Panel(r, here ? Mix(ink::Panel, team, .14f) : Alpha(ink::Panel, .6f), mine ? ink::Gold : here ? team : ink::Line);
        if (!here) { Text("Libre", r.x + 47, r.y + 52, 10, {112, 104, 150, 255}, Align::Center); Text("(entra un bot)", r.x + 47, r.y + 66, 10, {92, 84, 126, 255}, Align::Center); continue; }
        Hero(lobby.characters[i], lobby.colors[i], {r.x + 47, r.y + 86}, 3, PoseIdle + (std::fmod(time_ + i * .2f, .9f) > .45f));
        Text(lobby.names[i], r.x + 47, r.y + 93, 10, WHITE, Align::Center);
        Text(i == 0 ? "Anfitrión" : mine ? "Tú" : "Listo", r.x + 47, r.y + 107, 10, i == 0 ? ink::Gold : ink::Good, Align::Center);
    }
    ChatBox({22, 182, 397, 118}, true);

    const int arena = std::clamp<int>(lobby.arena, 0, static_cast<int>(arenas_.size()) - 1); theme_ = arena;
    MatchConfig c; c.arena = arena; c.skill = static_cast<BotSkill>(std::min<int>(lobby.skill, 2)); c.totalFighters = std::clamp<int>(lobby.fighters, 4, kMaxFighters);
    const MatchConfig before = c;
    ArenaCard(50, arena, {428, 52, 190, 122}, false, false);
    if (host) {
        const int count = static_cast<int>(arenas_.size());
        if (ui_.Button(51, {432, 84, 20, 24}, "<")) c.arena = (arena + count - 1) % count;
        if (ui_.Button(52, {594, 84, 20, 24}, ">")) c.arena = (arena + 1) % count;
    }
    Panel({428, 182, 190, 118});
    Text("Bots", 438, 190, 10, ink::Dim);
    if (host) { for (int i = 0; i < 3; ++i) if (ui_.Button(53 + i, {438 + i * 58.0f, 204, 54, 18}, kSkillNames[i], Look::Tab, static_cast<int>(c.skill) == i)) c.skill = static_cast<BotSkill>(i); }
    else Text(kSkillNames[static_cast<int>(c.skill)], 438, 206, 10);
    Text("Luchadores en total", 438, 232, 10, ink::Dim);
    if (host) {
        if (ui_.Button(56, {438, 246, 22, 18}, "-", Look::Normal, false, c.totalFighters > 4)) --c.totalFighters;
        if (ui_.Button(57, {494, 246, 22, 18}, "+", Look::Normal, false, c.totalFighters < kMaxFighters)) ++c.totalFighters;
    }
    Text(TextFormat("%d", c.totalFighters), 477, 245, 20, WHITE, Align::Center);
    Text(host ? "Tú eliges las reglas" : "El anfitrión elige las reglas", 438, 280, 10, {112, 104, 150, 255});
    if (host) {
        if (c.arena != before.arena || c.skill != before.skill || c.totalFighters != before.totalFighters) { profile_.arena = c.arena; profile_.skill = static_cast<int>(c.skill); profile_.fighters = c.totalFighters; session_.SetLobby(c); }
        const std::string home = session_.host()->GetLanIP(), tail = session_.host()->GetTailscaleIP();
        float x = 22;
        for (const auto& [label, ip] : {std::pair<const char*, std::string>{"Casa", home}, {"Tailscale", tail}}) {
            const std::string text = std::string(label) + ": " + (ip.empty() ? "apagado" : ip); const float w = TextWidth(text.c_str()) + (ip.empty() ? 14 : 72);
            DrawRectangleRec({x, 312, w, 26}, Alpha(ink::Night, .8f)); Text(text.c_str(), x + 7, 320, 10, ip.empty() ? ink::Dim : ink::Sky);
            if (!ip.empty() && ui_.Button(58 + (label[0] == 'T'), {x + w - 58, 316, 52, 18}, "Copiar")) { SetClipboardText(ip.c_str()); notice_ = std::string("Copiaste la dirección ") + label; status_ = 2.5f; }
            x += w + 8;
        }
        if (status_ > 0) Text(notice_.c_str(), 22, 343, 10, ink::Good);
        if (ui_.Button(60, {428, 308, 190, 36}, "EMPEZAR", Look::Primary)) { c.seed = static_cast<uint32_t>(GetRandomValue(1, 2000000000)); profile_.Save(); session_.HostStart(c); }
    } else {
        const char* text = lobby.inMatch ? "Hay una partida en curso. Entras en la siguiente" : "Esperando a que el anfitrión empiece";
        Text((std::string(text) + std::string(1 + static_cast<int>(time_ * 2) % 3, '.')).c_str(), 22, 320, 10, WHITE);
        Text(TextFormat("Conexión: %d ms", session_.Ping()), 618, 320, 10, session_.Ping() < 90 ? ink::Good : ink::Gold, Align::Right);
    }
}

void Coliseum::CharacterPage() {
    Header("TU LUCHADOR", characterBack_);
    Identity& me = profile_.me;
    Panel({22, 54, 210, 284}, Alpha(ink::Panel, .92f));
    BeginBlendMode(BLEND_ADDITIVE); art_.DrawGlow({127, 160}, 90, Alpha(kTeamColors[me.color], .4f)); EndBlendMode();
    // Loops through every animation.
    const float t = std::fmod(time_, 6.0f); int pose = PoseIdle + (std::fmod(time_, .9f) > .45f); float lift = 0;
    if (t > 2 && t < 4.4f) pose = PoseRun + static_cast<int>(time_ * 11) % 6;
    else if (t >= 4.4f && t < 5.4f) { const float j = t - 4.4f; pose = j < .5f ? PoseJump : PoseFall; lift = std::sin(j * PI) * 26; }
    Hero(me.character, me.color, {127, 232 - lift}, 6, pose, t < 2);
    Text(kCharacterNames[me.character], 127, 246, 20, WHITE, Align::Center);
    Wrapped(kCharacterBlurbs[me.character], {36, 272, 182, 30}, 10, ink::Dim, Align::Center);
    Text("Solo cambia el aspecto", 127, 318, 10, {112, 104, 150, 255}, Align::Center);
    for (int i = 0; i < kCharacterCount; ++i) {
        const Rectangle r{246 + (i % 4) * 94.0f, 54 + (i / 4) * 84.0f, 86, 76}; const bool sel = i == me.character, over = ui_.Hover(r);
        Panel(r, sel ? ink::PanelLight : ink::Panel, sel ? ink::Gold : over ? ink::Sky : ink::Line);
        art_.DrawCharacter(i, me.color, over || sel ? PoseRun + static_cast<int>(time_ * 11) % 6 : 0, {r.x + 43, r.y + 56}, false, WHITE, 2);
        Text(kCharacterNames[i], r.x + 43, r.y + 61, 10, sel ? ink::Gold : WHITE, Align::Center);
        if (over && ui_.pressed) { me.character = static_cast<uint8_t>(i); ui_.Click(); }
    }
    Text("Color", 246, 230, 10, ink::Dim);
    for (int i = 0; i < kColorCount; ++i) {
        const Rectangle r{246 + i * 46.0f, 244, 38, 24}; const bool sel = i == me.color;
        DrawRectangleRec({r.x - 2, r.y - 2, r.width + 4, r.height + 4}, sel ? WHITE : ui_.Hover(r) ? ink::Sky : Color{12, 9, 24, 255});
        DrawRectangleRec(r, kTeamColors[i]); DrawRectangleRec({r.x, r.y, r.width, 4}, Shade(kTeamColors[i], .35f)); DrawRectangleRec({r.x, r.y + 20, r.width, 4}, Shade(kTeamColors[i], -.35f));
        if (ui_.Hover(r) && ui_.pressed) { me.color = static_cast<uint8_t>(i); ui_.Click(); }
    }
    Text("Nombre", 246, 284, 10, ink::Dim);
    ui_.TextField(70, {246, 298, 180, 22}, me.name, 16, "Tu nombre");
    if (ui_.Button(71, {436, 297, 86, 24}, "Al azar")) { me.character = static_cast<uint8_t>(GetRandomValue(0, 7)); me.color = static_cast<uint8_t>(GetRandomValue(0, 7)); }
    if (ui_.Button(72, {530, 297, 88, 24}, "Listo", Look::Primary)) Go(characterBack_);
    if (page_ != Page::Character) {
        while (!me.name.empty() && me.name.back() == ' ') me.name.pop_back();
        while (!me.name.empty() && me.name.front() == ' ') me.name.erase(0, 1);
        if (me.name.empty()) me.name = "Jugador";
        profile_.Save();
    }
}

void Coliseum::ArsenalPage() {
    Header("ARSENAL", Page::Home);
    static const char* const tabs[3] = {"50 armas", "48 mejoras", "18 combos"};
    for (int i = 0; i < 3; ++i) if (ui_.Button(80 + i, {170 + i * 102.0f, 48, 96, 20}, tabs[i], Look::Tab, tab_ == i)) tab_ = i;
    static int picked[3] = {0, 0, 0};
    const Rectangle side{446, 78, 172, 268};
    if (tab_ < 2) {
        const int count = tab_ ? static_cast<int>(P_COUNT) : kWeaponCount, cols = tab_ ? 8 : 7; const float cw = tab_ ? 51 : 59, ch = tab_ ? 44 : 33;
        for (int i = 0; i < count; ++i) {
            const Rectangle r{22 + (i % cols) * cw, 78 + (i / cols) * ch, cw - 5, ch - 5}; const bool over = ui_.Hover(r);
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
        {"EDITOR", "Construye tus mapas con bloques, escaleras y plataformas móviles, y pruébalos al momento.", "Abrir editor", Action::Editor, {255, 180, 72, 255}}};
    for (int i = 0; i < 3; ++i) {
        const Rectangle r{30 + i * 197.0f, 70, 186, 230}; Panel(r, Mix(ink::Panel, modes[i].color, .08f), Mix(ink::Line, modes[i].color, .5f));
        BeginBlendMode(BLEND_ADDITIVE); art_.DrawGlow({r.x + 93, r.y + 56}, 56, Alpha(modes[i].color, .4f)); EndBlendMode();
        const int who[3] = {0, 1, 2}, pose[3] = {PoseIdle, PoseRun + static_cast<int>(time_ * 11) % 6, PoseJump};
        art_.DrawCharacter(who[i], i * 2, pose[i], {r.x + 93, r.y + 92}, false, WHITE, 3);
        Title(modes[i].name, r.x + 93, r.y + 106, 20, Align::Center, WHITE, modes[i].color);
        Wrapped(modes[i].text, {r.x + 14, r.y + 136, 158, 60}, 10, {214, 206, 238, 255}, Align::Center);
        if (ui_.Button(100 + i, {r.x + 23, r.y + 196, 140, 24}, modes[i].button, Look::Primary)) action_ = modes[i].action;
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
    if (ui_.Button(115, {56, 208, 238, 26}, IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE) ? "Pasar a ventana (F11)" : "Pantalla completa (F11)")) ToggleBorderlessWindowed();
    Panel({330, 60, 270, 270}); Text("Controles", 346, 72, 10, ink::Gold);
    static const char* const keys[][2] = {{"A  D", "Moverte"}, {"W / Espacio", "Saltar"}, {"S", "Bajar de una plataforma"}, {"Shift", "Dash"}, {"Clic", "Disparar"}, {"Clic derecho", "Escudo"}, {"E", "Abrir cofre o tomar arma"}, {"Q / Rueda", "Cambiar de arma"}, {"R", "Recargar"}, {"1  2  3", "Elegir mejora"}, {"Tab", "Tabla de luchadores"}, {"T", "Chat en línea"}, {"Esc", "Pausa"}};
    float y = 92; for (const auto& k : keys) { Keycap(k[0], 346, y); Text(k[1], 440, y + 2, 10); y += 18; }
    Text("Todo se guarda solo", 175, 244, 10, {112, 104, 150, 255}, Align::Center);
}

FighterInput Coliseum::ReadControls() {
    FighterInput in = counters_;
    in.aim = view_.ToWorld({ui_.mouse.x * kViewW / kUiW, ui_.mouse.y * kViewH / kUiH});
    if (paused_ || chatting_) return in;
    in.move = static_cast<float>(IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) - static_cast<float>(IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT));
    in.jump = IsKeyDown(KEY_SPACE) || IsKeyDown(KEY_W) || IsKeyDown(KEY_UP); in.down = IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN);
    in.dash = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT); in.fire = ui_.down && fade_ <= 0; in.shield = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
    if (IsKeyPressed(KEY_E)) ++counters_.interact;
    if (IsKeyPressed(KEY_Q) || GetMouseWheelMove() != 0) ++counters_.swap;
    if (IsKeyPressed(KEY_R)) ++counters_.reload;
    if (view_.watching < 0) for (int i = 0; i < 3; ++i) if (IsKeyPressed(KEY_ONE + i) || IsKeyPressed(KEY_KP_1 + i)) { counters_.choice = static_cast<uint8_t>(i); ++counters_.choose; }
    in.interact = counters_.interact; in.swap = counters_.swap; in.reload = counters_.reload; in.choose = counters_.choose; in.choice = counters_.choice;
    return in;
}

void Coliseum::PlayingPage(float dt) {
    royale::Match& m = session_.match; const int me = session_.me(); const Fighter& f = m.fighters[me];
    const bool out = !f.alive && f.respawn <= 0, finished = m.over && overTime_ > 2.2f;
    if (chatting_ && IsKeyPressed(KEY_ESCAPE)) { chatting_ = false; chatText_.clear(); ui_.focus = -1; }
    else if (IsKeyPressed(KEY_ESCAPE) && !finished) { paused_ = !paused_; ui_.focus = ui_.drag = -1; }
    else if (IsKeyPressed(KEY_T) && session_.Online() && !paused_ && !chatting_) { chatting_ = true; while (GetCharPressed() > 0) {} }
    if (out && !m.over && !chatting_) {
        const int step = IsKeyPressed(KEY_D) - IsKeyPressed(KEY_A);
        for (int k = 1; step && k <= kMaxFighters; ++k) { const int i = ((view_.watching < 0 ? me : view_.watching) + step * k + kMaxFighters * 2) % kMaxFighters; if (m.fighters[i].active && m.fighters[i].alive) { view_.watching = i; break; } }
    }
    const bool frozen = paused_ && !session_.Online();
    if (!frozen) {
        const FighterInput in = ReadControls();
        // Once eliminated there is nobody to wait for offline: hold to skip ahead.
        const int speed = out && !m.over && !session_.Online() && IsKeyDown(KEY_SPACE) ? 6 : 1;
        for (int i = 0; i < speed; ++i) { session_.Update(in, dt); view_.Consume(m, session_.events, me); session_.events.clear(); view_.Update(m, me, {ui_.mouse.x * kViewW / kUiW, ui_.mouse.y * kViewH / kUiH}, dt); }
        if (m.over) overTime_ += dt;
    }
    if (m.over && !recorded_) {
        recorded_ = true; ++profile_.matches; profile_.kills += f.kills; const bool won = m.winner == me; profile_.wins += won;
        newRecord_ = f.kills > profile_.best && f.kills > 0; profile_.best = std::max(profile_.best, f.kills); profile_.Save();
        sfx_.Play(won ? Snd::Win : Snd::Zone); view_.Say(won ? "¡VICTORIA!" : m.winner >= 0 ? "Ganó " + m.fighters[m.winner].name : "Nadie quedó en pie", won ? "Eres el último en pie" : TextFormat("Quedaste en el lugar %d", std::max(1, f.place)), won ? ink::Gold : ink::Sky, 3);
    }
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
    if (ui_.Button(121, {226, 260, 188, 20}, IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE) ? "Pasar a ventana" : "Pantalla completa")) ToggleBorderlessWindowed();
    if (ui_.Button(122, {226, 288, 188, 20}, session_.mode() == Session::Mode::Host ? "Terminar partida" : "Salir de la partida", Look::Danger)) {
        paused_ = false;
        if (session_.mode() == Session::Mode::Host) { session_.BackToLobby(); Go(Page::Lobby); }
        else { const bool online = session_.Online(); session_.Leave(); Go(online ? Page::Online : Page::Home); }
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
        Text("Último en pie", 110, 76, 10, ink::Gold, Align::Center);
        BeginBlendMode(BLEND_ADDITIVE); art_.DrawGlow({110, 160}, 80, Alpha(team, .5f)); EndBlendMode();
        Hero(w.character, w.color, {110, 226 - std::fabs(std::sin(time_ * 4)) * 10}, 5, std::fabs(std::sin(time_ * 4)) > .3f ? PoseJump : PoseIdle);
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
    std::vector<int> order; for (int i = 0; i < kMaxFighters; ++i) if (m.fighters[i].active || m.fighters[i].place > 0) order.push_back(i);
    std::sort(order.begin(), order.end(), [&](int a, int b) { const int pa = a == m.winner ? 0 : m.fighters[a].place, pb = b == m.winner ? 0 : m.fighters[b].place; return pa < pb; });
    y = 92; for (size_t k = 0; k < order.size(); ++k) { const Fighter& o = m.fighters[order[k]]; if (order[k] == me) DrawRectangleRec({418, y - 2, 196, 15}, Alpha(ink::Gold, .25f)); Text(TextFormat("%d", static_cast<int>(k) + 1), 436, y, 10, k ? ink::Dim : ink::Gold, Align::Right); Text(o.name.c_str(), 443, y, 10, Mix(kTeamColors[o.color], WHITE, .4f)); Text(TextFormat("%d", o.kills), 560, y, 10, WHITE, Align::Right); Text(TextFormat("%d", static_cast<int>(o.damageDone)), 608, y, 10, WHITE, Align::Right); y += 17; }
    if (session_.mode() == Session::Mode::Offline) {
        if (ui_.Button(130, {208, 312, 196, 34}, "OTRA PARTIDA", Look::Primary) || IsKeyPressed(KEY_ENTER)) { StartOffline(); return; }
        if (ui_.Button(131, {22, 318, 176, 24}, "Menú principal") || Escape()) { session_.Leave(); Go(Page::Home); return; }
        if (ui_.Button(132, {414, 318, 204, 24}, "Cambiar arena")) { session_.Leave(); Go(Page::Setup); }
    } else if (session_.mode() == Session::Mode::Host) {
        if (ui_.Button(133, {208, 312, 196, 34}, "VOLVER A LA SALA", Look::Primary) || IsKeyPressed(KEY_ENTER)) { session_.BackToLobby(); Go(Page::Lobby); }
    } else {
        Text("Esperando a que el anfitrión vuelva a la sala", 320, 316, 10, WHITE, Align::Center);
        if (ui_.Button(134, {232, 330, 176, 22}, "Salir")) { session_.Leave(); Go(Page::Online); }
    }
}

Coliseum::Action Coliseum::Frame(float dt, const Pointer* fake) {
    time_ += dt; action_ = Action::None;
    fade_ = std::max(0.0f, fade_ - dt * 5); status_ = std::max(0.0f, status_ - dt);
    typing_ = ui_.focus >= 0;
    const Rectangle uiRect = Fit(kUiW, kUiH), worldRect = Fit(kViewW, kViewH);
    Pointer p;
    if (fake) p = *fake;
    else { const Vector2 at = GetMousePosition(); p = {{(at.x - uiRect.x) * kUiW / uiRect.width, (at.y - uiRect.y) * kUiH / uiRect.height}, IsMouseButtonPressed(MOUSE_BUTTON_LEFT), IsMouseButtonDown(MOUSE_BUTTON_LEFT)}; }
    ui_.mouse = {std::clamp(p.at.x, 0.0f, kUiW - 1.0f), std::clamp(p.at.y, 0.0f, kUiH - 1.0f)};
    ui_.pressed = p.pressed; ui_.down = p.down; ui_.dt = dt; ui_.time = time_; ui_.lastHot = ui_.hot; ui_.hot = -1; ui_.enabled = true;

    // The session decides when matches begin and end, for hosts and guests alike.
    const bool wasOnline = session_.Online();
    session_.Poll();
    if (wasOnline && !session_.Online() && page_ != Page::Home) { const std::string why = session_.error(); Go(Page::Online); notice_ = why.empty() ? "Se cerró la conexión" : why; session_.ClearError(); }
    if (page_ == Page::Online && session_.InLobby()) Go(Page::Lobby);
    if (page_ == Page::Playing && session_.mode() == Session::Mode::Client && !session_.playing()) Go(Page::Lobby);
    auto begin = [&] {
        if (!session_.started) return;
        session_.started = false; view_.Begin(session_.match, session_.me()); Go(Page::Playing);
        paused_ = chatting_ = recorded_ = false; overTime_ = 0; newRecord_ = 0; counters_ = {}; chatT_ = 0;
        sfx_.Play(Snd::Zone, .6f, 1.4f);
    };
    begin();
    if (page_ == Page::Playing) PlayingPage(dt);
    else if (session_.playing() && session_.mode() == Session::Mode::Host) session_.Update({}, dt);

    BeginLayer(world_, false);
    const bool match = page_ == Page::Playing;
    if (match) view_.DrawWorld(session_.match, session_.me()); else Background(dt);
    EndLayer(false);
    BeginLayer(canvas_, true);
    switch (page_) {
        case Page::Home: HomePage(); break;
        case Page::Setup: SetupPage(); break;
        case Page::Online: OnlinePage(); break;
        case Page::Lobby: LobbyPage(); break;
        case Page::Character: CharacterPage(); break;
        case Page::Arsenal: ArsenalPage(); break;
        case Page::Modes: ModesPage(); break;
        case Page::Options: OptionsPage(); break;
        case Page::Playing: {
            const royale::Match& m = session_.match; const Fighter& f = m.fighters[session_.me()];
            const bool results = m.over && overTime_ > 2.2f;
            if (!results) view_.DrawHud(m, session_.me(), paused_ ? Vector2{-50, -50} : ui_.mouse, IsKeyDown(KEY_TAB) && !chatting_);
            if (!f.alive && f.respawn <= 0 && !m.over && !paused_) Text(session_.Online() ? "Esc: salir de la partida" : "Mantén Espacio: acelerar     Esc: salir", 320, 290, 10, ink::Dim, Align::Center);
            if (session_.Online()) ChatBox({7, 190, 240, 112}, false);
            if (results) Results(); else if (paused_) PauseMenu();
            break;
        }
    }
    if (page_ != Page::Playing || paused_ || (session_.match.over && overTime_ > 2.2f)) {  // arrow pointer
        const Vector2 m{std::floor(ui_.mouse.x), std::floor(ui_.mouse.y)};
        for (int k = 0; k < 11; ++k) DrawRectangleRec({m.x - 1, m.y - 1 + k, std::min(k, 7) + 3.0f, 1}, {12, 9, 24, 255});
        for (int k = 0; k < 8; ++k) DrawRectangleRec({m.x, m.y + k, k + 1.0f, 1}, ui_.hot >= 0 ? ink::Gold : WHITE);
    }
    EndLayer(true);
    begin();  // a button of this frame may have started a match

    BeginDrawing(); ClearBackground(BLACK);
    PresentLayer(world_, worldRect, false); PresentLayer(canvas_, uiRect, true);
    if (fade_ > 0) DrawRectangleRec(uiRect, Alpha({12, 8, 26, 255}, fade_ * .85f));
    EndDrawing();
    return action_;
}
}  // namespace ac::app
