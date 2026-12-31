#include "royale/View.h"

#include "core/Config.h"
#include "raymath.h"
#include "rlgl.h"
#include "world/Collision.h"

#include <algorithm>
#include <cmath>

namespace ac::royale {
namespace {
constexpr Color kElement[] = {{255, 236, 150, 255}, {255, 132, 44, 255}, {150, 232, 255, 255}, {120, 176, 255, 255}, {142, 230, 74, 255}};
Color Dim(Color c, float a) { c.a = static_cast<unsigned char>(c.a * std::clamp(a, 0.0f, 1.0f)); return c; }
Color TeamColor(const Fighter& f) { return kTeamColors[f.color % kColorCount]; }
void Pixel(Vector2 p, float s, Color c) { DrawRectangleRec({std::floor(p.x - s * .5f), std::floor(p.y - s * .5f), std::ceil(s), std::ceil(s)}, c); }
Snd FireSound(const WeaponDef& w) {
    switch (w.cls) {
        case WeaponClass::Pistol: return Snd::Pistol; case WeaponClass::Smg: return Snd::Smg; case WeaponClass::Rifle: return Snd::Rifle;
        case WeaponClass::Shotgun: return Snd::Shotgun; case WeaponClass::Precision: return Snd::Sniper; case WeaponClass::Heavy: return Snd::Heavy;
        case WeaponClass::Explosive: return Snd::Launcher; default: return Snd::Magic;
    }
}
}  // namespace

void BeginLayer(const RenderTexture2D& target, bool transparent) {
    BeginTextureMode(target);
    ClearBackground(transparent ? BLANK : BLACK);
    if (!transparent) return;
    rlSetBlendFactorsSeparate(RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA, RL_ONE, RL_ONE_MINUS_SRC_ALPHA, RL_FUNC_ADD, RL_FUNC_ADD);
    BeginBlendMode(BLEND_CUSTOM_SEPARATE);
}
void EndLayer(bool transparent) { if (transparent) EndBlendMode(); EndTextureMode(); }
void PresentLayer(const RenderTexture2D& layer, Rectangle dest, bool transparent, float alpha) {
    const unsigned char a = static_cast<unsigned char>(255 * std::clamp(alpha, 0.0f, 1.0f));
    if (transparent) BeginBlendMode(BLEND_ALPHA_PREMULTIPLY);
    else { rlSetBlendFactors(RL_ONE, RL_ZERO, RL_FUNC_ADD); BeginBlendMode(BLEND_CUSTOM); }  // ignore leftover alpha
    DrawTexturePro(layer.texture, {0, 0, static_cast<float>(layer.texture.width), -static_cast<float>(layer.texture.height)}, dest, {}, 0, {a, a, a, a});
    EndBlendMode();
}

std::string ZoneText(const Zone& z) {
    if (z.phase >= 6) return "MUERTE SÚBITA";
    const int s = std::max(0, static_cast<int>(std::ceil(z.timer)));
    return (z.shrinking ? "La zona se cierra: " : "Se cierra en: ") + std::to_string(s) + " s";
}

void View::Unload() {
    if (mapRt_.id) UnloadRenderTexture(mapRt_);
    if (mini_.id) UnloadTexture(mini_);
    if (veil_.id) UnloadTexture(veil_);
    mapRt_ = {}; mini_ = {}; veil_ = {};
}

void View::Begin(const Match& m, int me) {
    Unload();
    mapRt_ = art_.BakeMap(m.map, m.theme);
    const int w = world::MapWidth(m.map), h = world::MapHeight(m.map);
    Image img = GenImageColor(w, h, {14, 11, 28, 170});
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        const char t = m.map.rows[y][x];
        if (world::IsSolid(m.map, x, y)) ImageDrawPixel(&img, x, y, {122, 112, 170, 255});
        else if (world::IsPlatform(m.map, x, y)) ImageDrawPixel(&img, x, y, {78, 70, 122, 255});
        else if (t == '~') ImageDrawPixel(&img, x, y, art_.Theme(m.theme).lavaA);
    }
    mini_ = LoadTextureFromImage(img); UnloadImage(img); SetTextureFilter(mini_, TEXTURE_FILTER_POINT);
    particles_.clear(); floating_.clear(); flashes_.clear(); bolts_.clear(); feed_.clear(); banners_.clear(); beams_.clear(); warnings_.clear(); rocks_.clear(); strikes_.clear(); sky_ = veilT_ = slam_ = 0; links.clear();
    anim_ = {}; time_ = shake_ = hurtFlash_ = offerT_ = 0; watching = -1; offersSeen_ = 0;
    streakT_ = heartT_ = 0; streak_ = tick_ = 0; held_ = -1; duel_ = false;
    camera_ = m.fighters[std::max(0, me)].Center();
    const char* goals[] = {"Entra desde la orilla, junta mejoras y sé el último en pie", "Elige cualquier arma. Gana quien llegue a 20 kills", "Cada kill te da otra arma y otro poder. Termina la escalera", "Haz lo que quieras: abre el panel con F1"};
    Say(m.config.mode == GameMode::Chaos ? m.map.name : ModeName(m.config.mode), goals[static_cast<int>(m.config.mode)], ink::Gold, 4);
}

// A block broke: repaint that part of the arena and of the minimap.
void View::Repaint(const Match& m, Vector2 at) {
    const int tx = static_cast<int>(std::floor(at.x / 16)), ty = static_cast<int>(std::floor(at.y / 16));
    if (mapRt_.id) art_.RepaintMap(mapRt_, m.map, m.theme, tx, ty);
    if (!mini_.id) return;
    for (int y = ty - 2; y <= ty + 2; ++y) for (int x = tx - 2; x <= tx + 2; ++x) {
        if (x < 1 || y < 1 || x >= mini_.width - 1 || y >= mini_.height - 1 || m.map.rows[y][x] != '.') continue;
        const Color clear{14, 11, 28, 170};
        UpdateTextureRec(mini_, {static_cast<float>(x), static_cast<float>(y), 1, 1}, &clear);
    }
}

void View::Say(const std::string& title, const std::string& detail, Color color, float seconds) {
    if (banners_.size() > 3) banners_.pop_front();
    banners_.push_back({title, detail, color, seconds, seconds});
}

void View::Burst(Vector2 at, int n, Color color, float speed, float life, float gravity, float size, bool glow) {
    for (int i = 0; i < n && particles_.size() < 900; ++i) {
        const float a = rng_.Unit() * 2 * PI, s = speed * (.25f + rng_.Unit() * .75f), l = life * (.5f + rng_.Unit() * .5f);
        particles_.push_back({at, {std::cos(a) * s, std::sin(a) * s}, Mix(color, WHITE, rng_.Unit() * .3f), l, l, size * (.6f + rng_.Unit() * .7f), gravity, glow});
    }
}

float View::Hear(Vector2 at, float& pan) const {
    const float d = Vector2Distance(at, camera_);
    pan = std::clamp(.5f - (at.x - camera_.x) / 900, .15f, .85f);  // raylib: 1 = left
    return std::clamp(1.15f - d / 460, 0.0f, 1.0f);
}

void View::Consume(const Match& m, const std::vector<Event>& events, int me) {
    for (const Event& e : events) {
        float pan = .5f; const float ear = Hear(e.pos, pan);
        const bool near = Visible(e.pos, 80);
        const float vary = .93f + rng_.Unit() * .14f;
        auto name = [&](int i) { return i >= 0 && i < kMaxFighters ? m.fighters[i].name : std::string("La zona"); };
        const Fighter& actor = m.fighters[std::min<int>(e.a, kMaxFighters - 1)];
        const bool giant = actor.kind == K_Colossus;
        switch (e.type) {
            case EventType::ShotSpawn: {
                if (e.c & 3) { if (e.c & 2) sfx_.Play(Snd::Smg, .25f * ear, 1.6f, pan); break; }
                const WeaponDef& w = Weapon(e.b);
                sfx_.Play(FireSound(w), (e.a == me ? .75f : .5f) * ear, vary * std::clamp(1.25f - w.damage / 160, .7f, 1.3f), pan);
                if (near) {
                    flashes_.push_back({e.pos, 9 + std::min(10.0f, w.damage * .12f), .06f, .06f, Mix(w.main, {255, 230, 150, 255}, .6f), false});
                    if (e.a == me) shake_ = std::max(shake_, std::min(2.6f, w.damage * w.pellets * .018f));
                    if (w.cls != WeaponClass::Exotic && rng_.Chance(.7f)) particles_.push_back({e.pos, {-e.vel.x * .08f + rng_.Signed() * 20, -90 - rng_.Unit() * 50}, {240, 196, 90, 255}, .5f, .5f, 1.6f, 520, false});
                }
                break;
            }
            case EventType::ShotEnd: if (near) Burst(e.pos, 4, {255, 230, 160, 255}, 90, .2f); break;
            case EventType::Blast: {
                const bool pull = e.b == 1;
                if (giant && e.value > 100) shake_ = std::max(shake_, 9 * ear);
                sfx_.Play(Snd::Blast, std::min(1.0f, .45f + e.value / 90) * ear, vary * std::clamp(1.5f - e.value / 90, .7f, 1.4f), pan);
                if (!near) break;
                const Color c = pull ? Color{160, 100, 250, 255} : Color{255, 166, 60, 255};
                flashes_.push_back({e.pos, e.value * 1.15f, .16f, .16f, Mix(c, WHITE, .5f), false});
                flashes_.push_back({e.pos, e.value, .32f, .32f, c, true});
                Burst(e.pos, static_cast<int>(10 + e.value * .4f), c, e.value * 4.2f, .45f, 120, 3, true);
                Burst(e.pos, static_cast<int>(6 + e.value * .2f), {90, 80, 96, 255}, e.value * 2, .8f, -60, 4);
                shake_ = std::max(shake_, std::min(6.0f, e.value * .08f * ear));
                break;
            }
            case EventType::Hit: {
                if (near) {
                    Burst(e.pos, e.c ? 9 : 5, Mix(TeamColor(actor), {255, 70, 80, 255}, .5f), 130, .35f);
                    if (e.value >= 1 && (e.b == me || e.a == me)) floating_.push_back({{e.pos.x + rng_.Signed() * 7, e.pos.y - 14}, std::to_string(static_cast<int>(std::lround(e.value))) + (e.c ? "!" : ""), e.a == me ? ink::Bad : e.c ? ink::Gold : WHITE, .7f, e.c ? 20 : 10});
                }
                if (e.a == me) { hurtFlash_ = std::min(1.0f, hurtFlash_ + .25f + e.value * .015f); shake_ = std::max(shake_, std::min(4.0f, 1 + e.value * .06f)); sfx_.Play(Snd::Hurt, .55f, vary); }
                else if (e.b == me) sfx_.Play(e.c ? Snd::Crit : Snd::Hit, .55f, vary);
                break;
            }
            case EventType::Block: if (near) { Burst(e.pos, 6, {140, 220, 255, 255}, 120, .25f, 100, 2, true); sfx_.Play(Snd::Block, .5f * ear, vary, pan); } anim_[e.a].shield = .15f; break;
            case EventType::Spikes: sfx_.Play(Snd::Whoosh, .5f * ear, vary, pan); if (near) { flashes_.push_back({e.pos, e.value, .22f, .22f, {140, 220, 255, 255}, true}); Burst(e.pos, 14, {190, 236, 255, 255}, 220, .3f, 0, 2, true); } break;
            case EventType::ShieldBreak: sfx_.Play(Snd::Break, .6f * ear, vary, pan); if (near) Burst(e.pos, 16, {140, 220, 255, 255}, 170, .5f); if (e.a == me) floating_.push_back({{e.pos.x, e.pos.y - 22}, "¡Escudo roto!", ink::Sky, 1.1f, 10}); break;
            case EventType::Kill: {
                const int killer = e.b == 255 ? -1 : e.b;
                if (e.a >= kContestants && actor.kind == K_Guard) { if (near) { Burst(e.pos, 22, {120, 118, 146, 255}, 200, .7f, 380, 3); flashes_.push_back({e.pos, 22, .22f, .22f, WHITE, true}); } sfx_.Play(killer == me ? Snd::Hit : Snd::Death, .5f * ear, .8f, pan); break; }
                if (killer != me && e.a != me && m.InPlay() > 30 && !feed_.empty() && feed_.front().life > 5.6f) { if (near) Burst(e.pos, 20, TeamColor(actor), 230, .8f, 380, 3); break; }  // a crowd falls too fast to read
                feed_.push_front({name(killer), actor.name, killer >= 0 ? TeamColor(m.fighters[killer]) : Color{196, 120, 255, 255}, TeamColor(actor), e.c == 255 ? -1 : e.c, 6, killer == me || e.a == me});
                if (feed_.size() > 5) feed_.pop_back();
                if (near) { Burst(e.pos, 34, TeamColor(actor), 230, .8f, 380, 3); Burst(e.pos, 12, WHITE, 120, .5f, 0, 2, true); flashes_.push_back({e.pos, 26, .25f, .25f, WHITE, true}); }
                if (e.a >= kContestants) {
                    Burst(e.pos, 60, RarityColor(Creature(actor.kind).reward), 300, 1.1f, 300, 4, true); flashes_.push_back({e.pos, 90, .5f, .5f, {255, 220, 140, 255}, true}); shake_ = std::max(shake_, 6 * ear);
                    sfx_.Play(Snd::Roar, .8f * ear, .7f, pan);
                    if (killer == me) { Say("¡Derrotaste a " + actor.name + "!", "Toma tu recompensa", RarityColor(Creature(actor.kind).reward), 3); sfx_.Play(Snd::Kill, .9f); }
                    else if (killer >= 0) Say(name(killer) + " derrotó a " + actor.name, "", RarityColor(Creature(actor.kind).reward), 2);
                }
                else if (killer == me && e.a != me) { Say("¡Eliminaste a " + actor.name + "!", e.value > 0 ? "Fuera de la arena. Elige tu mejora" : "Elige tu mejora", ink::Gold, 1.9f); sfx_.Play(Snd::Kill, .8f); shake_ = std::max(shake_, 3.0f);
                    streak_ = streakT_ > 0 ? streak_ + 1 : 1; streakT_ = 6;
                    if (streak_ > 1) { banners_.pop_back(); Say(streak_ == 2 ? "¡DOBLE!" : streak_ == 3 ? "¡TRIPLE!" : streak_ == 4 ? "¡CUÁDRUPLE!" : "¡IMPARABLE!", "Eliminaste a " + actor.name, {255, 120, 90, 255}, 2.2f); sfx_.Play(Snd::Streak, .8f, .9f + .1f * std::min(streak_, 6)); if (m.theme == Theme::Colosseum || streak_ > 2) sfx_.Play(Snd::Cheer, .5f); }
                }
                else if (e.a == me) { sfx_.Play(Snd::Death, .8f); shake_ = 6; }
                else sfx_.Play(Snd::Death, .35f * ear, 1.3f, pan);
                break;
            }
            case EventType::ChestOpen: {
                const Color c = RarityColor(static_cast<Rarity>(std::min<int>(e.c, 4)));
                sfx_.Play(Snd::Chest, .7f * ear, 1 + e.c * .06f, pan);
                if (near) { Burst(e.pos, 24, c, 170, .8f, 160, 2.4f, true); flashes_.push_back({e.pos, 30, .3f, .3f, c, false}); }
                break;
            }
            case EventType::Pickup: sfx_.Play(Snd::Pickup, .6f * ear, 1, pan); if (near) Burst(e.pos, 8, RarityColor(Weapon(e.b).rarity), 90, .4f, 0, 2, true); break;
            case EventType::PerkTaken: if (e.a == me) sfx_.Play(Snd::Perk, .7f); if (near) Burst(e.pos, 14, RarityColor(PerkInfo(e.b).rarity), 100, .7f, -90, 2.2f, true); break;
            case EventType::ComboUnlocked:
                if (e.a == me) { Say(std::string("¡COMBO! ") + ComboInfo(e.b).name, ComboInfo(e.b).effect, {255, 120, 220, 255}, 4); sfx_.Play(Snd::Combo, .9f); }
                if (near) { flashes_.push_back({e.pos, 60, .5f, .5f, {255, 120, 220, 255}, true}); Burst(e.pos, 40, {255, 150, 230, 255}, 200, 1, -40, 2.6f, true); }
                break;
            case EventType::Chain: if (near) bolts_.push_back({e.pos, e.vel, .18f}); sfx_.Play(Snd::Zap, .4f * ear, vary, pan); break;
            case EventType::Hazard: {
                constexpr const char* tips[] = {"", "Mira las marcas rojas del suelo", "¡Sube! Lo de abajo se va a quemar", "¡Busca un lugar alto o te arrastra!", "Todos saltan más y caen lento", "Caen armas del cielo", "El suelo se va a romper",
                    "Aléjate: te levanta por los aires", "Ponte bajo techo: los rayos caen donde ves la marca", "Bajo techo caminas más rápido", "Solo los disparos alumbran", "Nadie ve de lejos", "Nada con las teclas hacia donde quieras ir",
                    "Cabezas gigantes: apunta ahí para hacer críticos", "¡Corre! Se traga todo lo que esté cerca", "Todos corren mucho más rápido"};
                static_assert(std::size(tips) == static_cast<size_t>(HazardKind::Count));
                const int k = std::min<int>(e.a, static_cast<int>(HazardKind::Count) - 1);
                Say(HazardName(static_cast<HazardKind>(k)), touch && k == static_cast<int>(HazardKind::ZeroGravity) ? "Nada con la palanca hacia donde quieras ir" : tips[k], k == 5 || k >= 13 ? ink::Gold : Color{255, 120, 90, 255}, 3.4f);
                sfx_.Play(Snd::Alarm, .7f); if (k == 3) sfx_.Play(Snd::Wave, .7f);
                break;
            }
            case EventType::Meteor: rocks_.push_back({e.pos, e.value, e.value, e.b == 1}); if (e.b != 1) sfx_.Play(Snd::Whoosh, .4f * ear, .6f, pan); break;
            case EventType::Dig:
                Repaint(m, e.pos);
                if (near) { Burst(e.pos, 6 + static_cast<int>(e.value) * 3, Mix(art_.Theme(m.theme).dust, {120, 100, 96, 255}, .5f), 150, .8f, 420, 3.4f); sfx_.Play(Snd::Crumble, .45f * ear, vary, pan); }
                break;
            case EventType::Beam: {
                const Color c = e.a >= kContestants ? Color{255, 120, 60, 255} : Mix(TeamColor(actor), {255, 60, 80, 255}, .5f);
                beams_.push_back({e.pos, e.vel, e.value, .3f, c}); sfx_.Play(Snd::Laser, .75f * ear, vary, pan);
                if (near) { shake_ = std::max(shake_, 3.5f * ear); for (int k = 0; k < 14; ++k) Burst(Vector2Lerp(e.pos, e.vel, rng_.Unit()), 2, c, 90, .5f, -40, 2.4f, true); }
                break;
            }
            case EventType::Warn: warnings_.push_back({e.a, e.b, e.vel, e.value, e.value, giant}); sfx_.Play(Snd::Roar, .6f * ear, 1.1f, pan); break;
            case EventType::Step:
                if (e.a == me) Say(std::string(Weapon(e.b).name), "Arma " + std::to_string(e.c + 1) + " de " + std::to_string(kLadder), RarityColor(Weapon(e.b).rarity), 1.8f);
                else if (e.c == kLadder - 1) Say("¡" + actor.name + " va por la última arma!", "Detenlo", {255, 120, 90, 255}, 2.6f);
                break;
            case EventType::Heal: if (e.b == 1) { sfx_.Play(Snd::Ammo, .6f * ear, 1, pan); if (e.a == me) floating_.push_back({{e.pos.x, e.pos.y - 14}, "+ balas", ink::Gold, .9f, 10}); break; } sfx_.Play(Snd::Heal, .5f * ear, 1, pan); if (near) Burst(e.pos, 10, ink::Good, 70, .6f, -120, 2, true); if (e.a == me) floating_.push_back({{e.pos.x, e.pos.y - 14}, "+25", ink::Good, .9f, 10}); break;
            case EventType::Revive: sfx_.Play(Snd::Combo, .6f * ear, 1.3f, pan); if (near) { flashes_.push_back({e.pos, 50, .5f, .5f, {255, 240, 180, 255}, true}); Burst(e.pos, 30, {255, 240, 180, 255}, 160, .9f, -60, 2.5f, true); } if (e.a == me) Say("¡Segundo aliento!", "Volviste de la muerte", {255, 240, 180, 255}); break;
            case EventType::Respawn:
                if (giant) { Say("¡" + actor.name + "!", "Un jefe gigante cayó en la arena. Rompe todo a su paso", {255, 110, 60, 255}, 4.5f); sfx_.Play(Snd::Roar, 1, .45f); shake_ = std::max(shake_, 8.0f); fists_[0] = fists_[1] = actor.Heart(); break; }
                if (near) { flashes_.push_back({e.pos, 40, .4f, .4f, TeamColor(actor), true}); Burst(e.pos, 20, TeamColor(actor), 130, .7f, -80, 2, true); } if (e.a == me) sfx_.Play(Snd::Pad, .5f); break;
            case EventType::Reload: if (e.a == me) sfx_.Play(Snd::Reload, .45f); break;
            case EventType::ZonePhase: Say(e.a >= 5 ? "¡Círculo final!" : e.a >= 2 ? "¡La zona se mueve!" : "¡La zona se cierra!", e.a >= 5 ? "Ya nadie puede regresar" : "Corre al círculo blanco. Caen cofres dorados", {204, 130, 255, 255}, 3); sfx_.Play(Snd::Zone, .7f); break;
            case EventType::Body: {
                Anim& a = anim_[e.a]; const Vector2 feet{e.pos.x, e.pos.y + 8};
                const float v = (e.a == me ? .5f : .3f) * ear;
                if (e.b & (BE_Jump | BE_WallJump)) { sfx_.Play(Snd::Jump, v, vary, pan); a.squash = -1; if (near) Burst(feet, 4, {220, 210, 200, 255}, 50, .3f, 40); }
                if (e.b & BE_AirJump) { sfx_.Play(Snd::AirJump, v, vary, pan); a.squash = -1; if (near) Burst(feet, 9, {190, 230, 255, 255}, 80, .35f, 60, 2, true); }
                if (e.b & BE_Dash) { sfx_.Play(Snd::Dash, v, vary, pan); if (near) Burst(e.pos, 10, TeamColor(actor), 110, .3f, 0); }
                if (e.b & BE_Land) { sfx_.Play(Snd::Land, v * .7f, vary, pan); a.squash = 1; if (near) Burst(feet, 5, {214, 200, 184, 255}, 60, .3f, 30); }
                if (e.b & BE_Pad) { sfx_.Play(Snd::Pad, v + .1f, vary, pan); a.squash = -1.6f; if (near) Burst(feet, 14, {255, 220, 110, 255}, 130, .4f, 0, 2, true); }
                if (e.b & BE_Lava) { sfx_.Play(Snd::Splash, v + .15f, vary, pan); if (near) Burst(feet, 16, art_.Theme(m.theme).lavaA, 150, .5f, 300, 2.6f, true); }
                break;
            }
            default: break;
        }
    }
}

void View::Update(const Match& m, int me, Vector2 mouse, float dt) {
    time_ += dt;
    int focus = me;
    if (me < 0 || !m.fighters[me].active || (!m.fighters[me].alive && m.fighters[me].respawn <= 0)) {
        if (watching < 0 || !m.fighters[watching].active || !m.fighters[watching].alive) { watching = -1; for (int i = 0; i < kContestants && watching < 0; ++i) if (m.fighters[i].active && m.fighters[i].alive) watching = i; }
        if (watching >= 0) focus = watching;
    } else watching = -1;
    if (focus >= 0) {
        Vector2 want = m.fighters[focus].Center(); want.x -= lean;
        if (focus == me && m.fighters[me].alive) want = Vector2Add(want, {(mouse.x - kViewW * .5f) * .24f, (mouse.y - kViewH * .5f) * .24f});
        const float far = Vector2Distance(want, camera_);
        camera_ = far > 900 ? want : Vector2Lerp(camera_, want, 1 - std::exp(-(far > 200 ? 5.0f : 10.0f) * dt));
    }
    const float w = world::MapWidth(m.map) * 16.0f, h = world::MapHeight(m.map) * 16.0f;
    camera_.x = std::clamp(camera_.x, kViewW * .5f - lean, std::max(kViewW * .5f, w - kViewW * .5f));
    camera_.y = std::clamp(camera_.y, kViewH * .5f, std::max(kViewH * .5f, h - kViewH * .5f));
    shake_ = std::max(0.0f, shake_ - dt * (6 + shake_ * 5)); hurtFlash_ = std::max(0.0f, hurtFlash_ - dt * 2.2f);

    for (int i = 0; i < kMaxFighters; ++i) {
        const Fighter& f = m.fighters[i]; Anim& a = anim_[i];
        if (!f.active || !f.alive) { a.last = f.Center(); continue; }
        if (f.hidden) { a.last = f.Center(); continue; }
        if (f.kind == K_Colossus) {
            const Vector2 c = f.Heart(); const float beat = time_ * 1.7f;
            Vector2 goal[2] = {{c.x - 98, c.y + 26 + 9 * std::sin(beat)}, {c.x + 98, c.y + 26 - 9 * std::sin(beat)}};
            float quick = 6;
            for (const Warning& w : warnings_) if (w.slot == i) {
                const int near = w.aim.x > c.x;
                if (w.kind == S_Fist) { if (w.time > .14f) goal[near] = {w.aim.x, w.aim.y - 165}; else { goal[near] = w.aim; quick = 34; slam_ = .5f; } }
                else if (w.kind == S_Roar || w.kind == S_Hail) { goal[0] = {c.x - 90, c.y - 108}; goal[1] = {c.x + 90, c.y - 108}; }
                else if (w.kind == S_Laser) { goal[0] = {c.x - 62, c.y + 8}; goal[1] = {c.x + 62, c.y + 8}; }
            }
            if ((slam_ -= dt) > 0 && quick < 10) quick = .8f;  // stays on the ground after the blow
            for (int h = 0; h < 2; ++h) fists_[h] = Vector2Distance(fists_[h], c) > 700 ? c : Vector2Lerp(fists_[h], goal[h], 1 - std::exp(-quick * dt));
            const float far = Vector2Distance(c, camera_); if (far < 420) shake_ = std::max(shake_, 1.1f);
            if (Visible(c, 140) && rng_.Chance(.5f)) particles_.push_back({{c.x + rng_.Signed() * 60, c.y + rng_.Signed() * 100}, {rng_.Signed() * 12, -34}, rng_.Chance(.5f) ? kElement[1] : ink::Gold, .8f, .8f, 3, -30, true});
            a.last = c; a.idle += dt; continue;
        }
        if (f.kind >= K_Brute && f.body.onGround && std::fabs(f.body.vel.x) > 14 && std::fmod(time_ + i, .5f) < dt) { float pan = .5f; const float ear = Hear(f.Center(), pan); shake_ = std::max(shake_, 1.2f * ear); sfx_.Play(Snd::Land, .5f * ear, .5f, pan); }
        const float moved = f.Center().x - a.last.x;
        if (std::fabs(moved) < 40) {
            const int stride = static_cast<int>(a.run / 28); a.run += std::fabs(moved);
            float pan = .5f; const float ear = Hear(f.Center(), pan);
            const bool soft = m.theme == Theme::Ice || m.theme == Theme::Jungle || m.theme == Theme::Sky || m.theme == Theme::Desert || m.theme == Theme::Candy;
            if (f.body.onGround && f.body.dashTime <= 0 && static_cast<int>(a.run / 28) != stride) sfx_.Play(soft ? Snd::StepSoft : Snd::Step, (i == me ? .3f : .16f) * ear, .9f + rng_.Unit() * .25f, pan);
        }
        a.idle += dt; a.squash *= std::exp(-11 * dt); a.shield = std::max(0.0f, a.shield - dt); a.last = f.Center();
        if (!Visible(f.Center())) continue;
        a.ghost -= dt;
        if (f.body.dashTime > 0 && a.ghost <= 0) { a.ghost = .025f; particles_.push_back({{f.Center().x, f.Center().y}, {}, TeamColor(f), .18f, .18f, -1.0f - i, 0, false}); }
        const Vector2 at{f.Center().x + rng_.Signed() * 6, f.Center().y + rng_.Signed() * 8};
        if (f.burn > 0 && rng_.Chance(.5f)) particles_.push_back({at, {0, -40}, rng_.Chance(.5f) ? kElement[1] : ink::Gold, .4f, .4f, 3, -60, true});
        if (f.poison > 0 && rng_.Chance(.25f)) particles_.push_back({at, {0, -24}, kElement[4], .6f, .6f, 2.4f, -20, false});
        if (f.adrenaline > 0 && rng_.Chance(.4f)) particles_.push_back({at, {0, -50}, {255, 90, 120, 255}, .35f, .35f, 2, 0, true});
        if (f.stats.dashFire && f.body.dashTime > 0) Burst(f.Center(), 3, kElement[1], 40, .4f, -40, 3, true);
    }
    streakT_ = std::max(0.0f, streakT_ - dt);
    if (me >= 0 && !m.over) {
        const Fighter& f = m.fighters[me];
        const int weapon = f.WeaponId();
        if (f.alive && held_ >= 0 && weapon != held_) sfx_.Play(Snd::Swap, .4f);
        held_ = weapon;
        const bool low = f.alive && f.hp < f.stats.maxHp * .3f;
        if (low && (heartT_ -= dt) <= 0) { sfx_.Play(Snd::Heart, .7f); heartT_ = .45f + 1.4f * f.hp / f.stats.maxHp; }
        if (!low) heartT_ = 0;
        const int left = m.zone.shrinking ? 0 : static_cast<int>(std::ceil(m.zone.timer));  // countdown before the zone moves
        if (left != tick_ && left >= 1 && left <= 3) sfx_.Play(Snd::Tick, .45f, left == 1 ? 1.5f : 1);
        tick_ = left;
        if (m.config.mode != GameMode::Chaos) tick_ = -1;
        if (!duel_ && m.config.mode == GameMode::Chaos && m.InPlay() == 2 && f.alive) { duel_ = true; Say("¡DUELO FINAL!", "Solo quedan dos", {255, 120, 90, 255}, 3); sfx_.Play(Snd::Last, .7f); }
    }
    for (const Shot& s : m.shots) if ((s.blast > 0 || s.element == Element::Fire) && !s.stuck && Visible(s.pos) && rng_.Chance(.45f))
        particles_.push_back({s.pos, {rng_.Signed() * 12, rng_.Signed() * 12}, s.element == Element::Fire ? kElement[1] : Color{190, 180, 190, 255}, .3f, .3f, 2.4f, -30, s.element == Element::Fire});
    for (auto& p : particles_) { p.life -= dt; p.vel.y += p.gravity * dt; p.vel = Vector2Scale(p.vel, std::exp(-2.2f * dt)); p.pos = Vector2Add(p.pos, Vector2Scale(p.vel, dt)); }
    for (auto& f : floating_) { f.life -= dt; f.pos.y -= 26 * dt; }
    for (auto& f : flashes_) f.life -= dt;
    for (auto& b : bolts_) b.life -= dt;
    for (auto& f : feed_) f.life -= dt;
    for (auto& b : beams_) b.life -= dt;
    beams_.erase(std::remove_if(beams_.begin(), beams_.end(), [](const Beam& b) { return b.life <= 0; }), beams_.end());
    for (auto& w : warnings_) w.time -= dt;
    warnings_.erase(std::remove_if(warnings_.begin(), warnings_.end(), [&](const Warning& w) { return w.time <= 0 || !m.fighters[w.slot].alive; }), warnings_.end());
    for (auto& s : strikes_) s.life -= dt;
    strikes_.erase(std::remove_if(strikes_.begin(), strikes_.end(), [](const Strike& s) { return s.life <= 0; }), strikes_.end());
    sky_ = std::max(0.0f, sky_ - dt * 3.2f);
    for (auto& r : rocks_) if (r.bolt) {
        if ((r.time -= dt) > 0) continue;
        float pan = .5f; const float ear = Hear(r.at, pan);
        strikes_.push_back({r.at, .34f, rng_.Range(0, 9999)}); sky_ = std::max(sky_, .25f + .75f * ear); shake_ = std::max(shake_, 5 * ear);
        sfx_.Play(Snd::Zap, .8f * ear, .5f, pan); sfx_.Play(Snd::Blast, .5f * ear, 1.5f, pan);
        if (Visible(r.at, 60)) Burst(r.at, 26, {180, 210, 255, 255}, 240, .5f, 200, 3, true);
    } else { r.time -= dt; if (Visible(r.at, 200) && rng_.Chance(.7f)) { const float t = r.time / r.max; particles_.push_back({{r.at.x + t * 120 + rng_.Signed() * 4, r.at.y - t * 330}, {20, -30}, rng_.Chance(.5f) ? kElement[1] : ink::Gold, .4f, .4f, 4, -40, true}); } }
    rocks_.erase(std::remove_if(rocks_.begin(), rocks_.end(), [](const Rock& r) { return r.time <= 0; }), rocks_.end());
    if (m.hazard.Active() && !m.over) {
        if (m.hazard.kind == HazardKind::Quake || m.hazard.kind == HazardKind::Tsunami) shake_ = std::max(shake_, m.hazard.kind == HazardKind::Quake ? 2.4f : 1.2f);
        if (m.hazard.kind == HazardKind::Tornado) shake_ = std::max(shake_, 2.6f * std::clamp(1.3f - std::fabs(m.TornadoAt().x - camera_.x) / 320, 0.0f, 1.0f));
        if (m.hazard.kind == HazardKind::BlackHole) shake_ = std::max(shake_, 1.8f * std::clamp(1.2f - Vector2Distance(m.hazard.at, camera_) / 460, 0.0f, 1.0f));
        if ((m.hazard.kind == HazardKind::Tornado || m.hazard.kind == HazardKind::Blizzard) && rng_.Chance(dt * 1.6f)) sfx_.Play(Snd::Wave, .22f, .7f + .3f * rng_.Unit());
        if (m.hazard.kind == HazardKind::Turbo) for (int i = 0; i < kMaxFighters; ++i) { const Fighter& f = m.fighters[i]; if (f.active && f.alive && !f.hidden && std::fabs(f.body.vel.x) > 90 && particles_.size() < 700 && Visible(f.Center())) particles_.push_back({{f.Center().x, f.Center().y + rng_.Signed() * 9}, {-f.body.vel.x * .3f, 0}, {255, 206, 90, 255}, .25f, .25f, 2, 0, true}); }
        if (m.hazard.kind == HazardKind::Quake && rng_.Chance(.06f)) sfx_.Play(Snd::Crumble, .4f, .6f);
        if ((m.hazard.kind == HazardKind::LowGravity || m.hazard.kind == HazardKind::ZeroGravity) && particles_.size() < 700) for (int k = 0; k < 2; ++k) particles_.push_back({{camera_.x + rng_.Signed() * 250, camera_.y + 140 * rng_.Signed()}, {0, -26}, {190, 170, 255, 255}, 1.6f, 1.6f, 2, -14, true});
    }
    auto dead = [](const auto& x) { return x.life <= 0; };
    particles_.erase(std::remove_if(particles_.begin(), particles_.end(), dead), particles_.end());
    floating_.erase(std::remove_if(floating_.begin(), floating_.end(), dead), floating_.end());
    flashes_.erase(std::remove_if(flashes_.begin(), flashes_.end(), dead), flashes_.end());
    bolts_.erase(std::remove_if(bolts_.begin(), bolts_.end(), dead), bolts_.end());
    feed_.erase(std::remove_if(feed_.begin(), feed_.end(), dead), feed_.end());
    if (!banners_.empty() && (banners_.front().life -= dt * (banners_.size() > 1 ? 1.8f : 1.0f)) <= 0) banners_.pop_front();
    const size_t offers = me >= 0 ? m.fighters[me].offers.size() : 0;
    offerT_ = offers ? std::min(1.0f, offerT_ + dt * 5) : 0;
}

void View::DrawBackdrop(Theme theme, Vector2 scroll, float time, float w, float h) {
    const ThemeArt& art = art_.Theme(theme);
    DrawRectangleGradientV(0, 0, static_cast<int>(w), static_cast<int>(h), art.skyTop, art.skyBottom);
    constexpr float speed[3] = {.04f, .12f, .26f};
    for (int l = 0; l < 3; ++l) {
        const float x = std::floor(scroll.x * speed[l] + (theme == Theme::Neon || l ? 0 : time * 1.2f)), y = std::floor(std::clamp(scroll.y * speed[l] * .5f, -60.0f, 60.0f));
        const float s = h / 270;
        DrawTexturePro(art.layers[l], {x, 0, w / s, 270}, {0, y > 0 ? 0 : -y, w, h}, {}, 0, WHITE);
        if (y < 0 && l == 2) DrawTexturePro(art.layers[l], {x, 0, w / s, 1}, {0, 0, w, -y}, {}, 0, WHITE);
    }
}

void View::DrawShot(const Match& m, const Shot& s) {
    const WeaponDef& w = Weapon(s.weapon);
    const float r = std::max(1.5f, s.radius), speed = Vector2Length(s.vel);
    const Vector2 d = speed > 1 ? Vector2Scale(s.vel, 1 / speed) : Vector2{1, 0};
    Color c = s.element != Element::None ? kElement[static_cast<int>(s.element)] : s.drone ? ink::Sky : Mix(w.main, {255, 240, 190, 255}, .45f);
    if (w.art == 18 && (w.flags & WF_Split)) c = ColorFromHSV(std::fmod(s.age * 500 + s.id * 40, 360.0f), .6f, 1);
    if (s.crit) c = Mix(c, {255, 90, 90, 255}, .5f);
    if (w.flags & WF_Pull) {
        const float R = r + 5 + std::sin(time_ * 14) * 1.5f;
        DrawCircleV(s.pos, R + 2, Dim({150, 90, 240, 255}, .6f)); DrawCircleV(s.pos, R, {16, 8, 30, 255});
        for (int i = 0; i < 6; ++i) { const float a = time_ * 9 + i * PI / 3; Pixel({s.pos.x + std::cos(a) * (R + 4), s.pos.y + std::sin(a) * (R + 4) * .6f}, 2, {210, 160, 255, 255}); }
    } else if (w.art == 13) {  // spinning blade or boomerang
        const bool saw = w.cls == WeaponClass::Heavy;
        if (saw) { DrawPoly(s.pos, 8, r + 3, time_ * 1100, {40, 34, 54, 255}); DrawPoly(s.pos, 8, r + 2, time_ * 1100, w.main); DrawCircleV(s.pos, r * .4f, w.accent); }
        else { const float a = time_ * 1000; DrawRectanglePro({s.pos.x, s.pos.y, 12, 4}, {2, 2}, a, w.main); DrawRectanglePro({s.pos.x, s.pos.y, 12, 4}, {2, 2}, a + 100, w.accent); }
    } else if (w.art == 16) {  // flame grows and fades
        const float t = std::clamp(s.age / .42f, 0.0f, 1.0f);
        DrawCircleV(s.pos, 2 + t * 6 + r * .3f, Dim(Mix({255, 240, 150, 255}, {226, 60, 34, 255}, t), .95f - t * .6f));
    } else if (s.flags & WF_Mine) {
        DrawCircleV(s.pos, r + 1.5f, {28, 22, 38, 255}); DrawCircleV(s.pos, r + .5f, w.main); Pixel(s.pos, 2, std::fmod(time_, .4f) < .2f ? Color{255, 240, 120, 255} : Color{150, 30, 40, 255});
    } else if (w.blast > 0 && !s.fragment) {  // rockets and grenades
        if (w.gravity > 0) { DrawCircleV(s.pos, r + 1, {28, 22, 38, 255}); DrawCircleV(s.pos, r, w.main); Pixel({s.pos.x - 1, s.pos.y - 1}, 1.5f, WHITE); }
        else { const float a = std::atan2(d.y, d.x) * RAD2DEG; DrawRectanglePro({s.pos.x, s.pos.y, 11, r * 2}, {5, r}, a, {28, 22, 38, 255}); DrawRectanglePro({s.pos.x, s.pos.y, 9, r * 2 - 2}, {4, r - 1}, a, w.main); DrawRectanglePro({s.pos.x, s.pos.y, 3, r * 2 - 2}, {-2, r - 1}, a, w.accent); }
    } else if (w.gravity > 0 && w.cls == WeaponClass::Heavy) {
        DrawCircleV(s.pos, r + 1, {24, 20, 34, 255}); DrawCircleV(s.pos, r, w.main); Pixel({s.pos.x - r * .3f, s.pos.y - r * .3f}, 2, Shade(w.main, .6f));
    } else {
        const float tail = std::min({speed * .032f, 26.0f, s.age * speed});
        DrawLineEx(Vector2Subtract(s.pos, Vector2Scale(d, tail)), s.pos, r * 1.5f, Dim(c, .4f));
        DrawLineEx(Vector2Subtract(s.pos, Vector2Scale(d, tail * .5f)), s.pos, r * 1.7f, c);
        DrawCircleV(s.pos, r, Mix(c, WHITE, .65f));
    }
    (void)m;
}

void View::DrawFighter(const Match& m, int i, int me) {
    const Fighter& f = m.fighters[i]; const Anim& a = anim_[i]; const Body& b = f.body;
    const Vector2 c = f.Center(), feet{std::floor(c.x), std::floor(b.pos.y + kBodySize.y)};
    const bool left = f.aim.x < c.x;
    int frame = PoseIdle + (std::fmod(a.idle, .9f) > .45f);
    if (f.hurt > .08f) frame = PoseHurt;
    else if (b.dashTime > 0) frame = PoseDash;
    else if (b.climbing) frame = PoseClimb + (static_cast<int>(std::fabs(c.y) / 7) & 1);
    else if (!b.onGround) frame = b.vel.y < 0 ? PoseJump : PoseFall;
    else if (std::fabs(b.vel.x) > 14) { int k = static_cast<int>(a.run / 7) % kRunFrames; if ((b.vel.x < 0) != left) k = kRunFrames - 1 - k; frame = PoseRun + k; }
    const float blink = f.invulnerable > 0 && std::fmod(time_, .16f) < .08f ? .45f : 1;
    const float ghost = f.stats.dashGhost && b.dashTime > 0 ? .4f : 1;
    // Squash and stretch by redrawing the sheet with a different aspect.
    const float sy = 1 - a.squash * .11f, sx = 1 + a.squash * .11f;
    const float size = static_cast<float>(kFrameSize), big = f.scale;
    if (f.kind == K_Colossus) { DrawGiant(f); return; }
    if (b.onGround) DrawEllipse(static_cast<int>(feet.x), static_cast<int>(feet.y), 7 * big, 1.6f * big, Dim(BLACK, .3f));
    const Texture2D sheet = art_.Character(f.outfit, f.color);
    Color tint = f.frozen > 0 ? Color{150, 215, 255, 255} : f.poison > 0 ? Color{205, 255, 180, 255} : WHITE;
    for (const Warning& w : warnings_) if (w.slot == i && std::fmod(w.time, .16f) < .08f) tint = Mix(tint, {255, 70, 60, 255}, .7f);
    const bool heads = m.hazard.kind == HazardKind::BigHeads && m.hazard.Active();
    const float neck = heads ? static_cast<float>(NeckRow(frame)) : 0, topY = std::round(feet.y - (size - 1) * sy * big);
    DrawTexturePro(sheet, {frame * size, neck, left ? -size : size, size - neck}, {std::round(feet.x - size * sx * big * .5f), topY + neck * sy * big, size * sx * big, (size - neck) * sy * big}, {}, 0, Dim(tint, blink * ghost));
    if (heads) {  // the same head, more than twice as big, bobbing on its neck
        const float grow = 2.2f * std::min(1.0f, .45f + (m.hazard.total - m.hazard.left) * 2), wobble = std::sin(time_ * 7 + i) * 2 + std::clamp(b.vel.x * .03f, -5.0f, 5.0f);
        DrawTexturePro(sheet, {frame * size, 0, left ? -size : size, neck}, {std::round(feet.x), topY + (neck + 1) * sy * big, size * sx * big * grow, neck * sy * big * grow}, {size * sx * big * grow * .5f, neck * sy * big * grow}, wobble, Dim(f.hurt > .06f ? Color{255, 130, 130, 255} : tint, blink * ghost));
    }
    if (f.hurt > .06f && !heads) art_.DrawCharacter(f.outfit, f.color, frame, feet, left, Dim(WHITE, f.kind >= K_Brute ? .4f : .85f), big, true);
    if (f.frozen > 0) { DrawRectangleRec({feet.x - 8, feet.y - 6, 16, 6}, Dim({170, 230, 255, 255}, .75f)); DrawRectangleRec({feet.x - 8, feet.y - 6, 16, 1}, WHITE); Pixel({feet.x - 5, feet.y - 8}, 3, {200, 242, 255, 255}); Pixel({feet.x + 5, feet.y - 9}, 3, {200, 242, 255, 255}); }

    // Weapon in hand, with recoil.
    const float angle = std::atan2(f.aim.y - c.y - 1, f.aim.x - c.x);
    const float kick = f.muzzle > 0 ? 3.0f : 0;
    float spin = 0;
    if (f.reloadTime > 0 && f.reloadTotal > 0) spin = std::sin(std::clamp(1 - f.reloadTime / f.reloadTotal, 0.0f, 1.0f) * PI) * (left ? -.9f : .9f);
    const Vector2 grip = f.kind >= K_Brute ? f.Heart() : c;
    const Vector2 hand{std::floor(grip.x + (left ? -2 : 2) * big - std::cos(angle) * kick), std::floor(grip.y + 3 * big - std::sin(angle) * kick)};
    if (!f.shieldUp) {
        const float arm = 1 + (big - 1) * .6f;
        if (!f.kind || f.kind == K_Guard) art_.DrawArm(f.outfit, f.color, {feet.x + (left ? 3.0f : -3.0f), feet.y - 11 * sy}, {hand.x + std::cos(angle + spin), hand.y + std::sin(angle + spin)}, 1, Dim(tint, blink * ghost));
        art_.DrawWeapon(f.WeaponId(), hand, angle + spin, arm, Dim(WHITE, blink * ghost), f.outfit.skin);
        if (f.muzzle > .02f) { const float len = art_.WeaponLength(f.WeaponId()) * arm; const Vector2 tip{hand.x + std::cos(angle) * len, hand.y + std::sin(angle) * len}; DrawCircleV(tip, 4, {255, 214, 110, 255}); DrawCircleV(tip, 2, WHITE); }
    }
    if (f.shieldUp) {
        const float half = std::min(3.0f, .85f * f.stats.shieldSize) * RAD2DEG, deg = angle * RAD2DEG, power = f.shield / std::max(1.0f, f.stats.shieldMax);
        const Color sc = Mix({255, 110, 110, 255}, {120, 214, 255, 255}, power);
        const float wob = std::sin(time_ * 10) * .6f, R = 17 + wob + a.shield * 14;
        DrawCircleSector(c, R, deg - half, deg + half, 28, Dim(sc, .2f));
        DrawRing(c, R - 1.5f, R + 1.5f, deg - half, deg + half, 28, Dim(sc, .95f));
        DrawRing(c, R - 3.5f, R - 2.5f, deg - half * .8f, deg + half * .8f, 24, Dim(WHITE, .35f + a.shield * 3));
        if (f.stats.shieldSpikes > 0) for (int k = -2; k <= 2; ++k) { const float t = (deg + k * half * .42f) * DEG2RAD; const Vector2 p{c.x + std::cos(t) * (R + 1), c.y + std::sin(t) * (R + 1)}; DrawLineEx(p, {p.x + std::cos(t) * 5, p.y + std::sin(t) * 5}, 2, WHITE); }
    }
    for (int d = 0; d < std::min(3, f.stats.drones); ++d) {
        const float t = m.time * 2 + d * 2.1f; const Vector2 p{std::floor(c.x + std::cos(t) * 16), std::floor(c.y - 14 + std::sin(t * 2) * 3)};
        DrawRectangleRec({p.x - 4, p.y - 2, 8, 5}, {24, 20, 36, 255}); DrawRectangleRec({p.x - 3, p.y - 1, 6, 3}, TeamColor(f)); Pixel({p.x, p.y + .5f}, 2, {180, 250, 255, 255});
        const float blade = std::fmod(time_, .1f) < .05f ? 3.0f : 5.0f; DrawRectangleRec({p.x - blade, p.y - 4, blade * 2, 1}, {220, 224, 240, 255});
    }
    if (i != me) {
        const float hp = std::clamp(f.hp / f.stats.maxHp, 0.0f, 1.0f);
        const float bar = std::round(20 * (1 + (big - 1) * .8f));
        const Vector2 at{feet.x - std::floor(bar * .5f), feet.y - std::round((heads ? 50 : 28) * big)};
        DrawRectangleRec({at.x - 1, at.y - 1, bar + 2, 4}, {14, 10, 26, 220}); DrawRectangleRec({at.x, at.y, std::ceil(bar * hp), 2}, hp > .5f ? ink::Good : hp > .25f ? ink::Gold : ink::Bad);
        Text(f.name.c_str(), feet.x, at.y - 11, 10, f.kind >= K_Brute ? RarityColor(Creature(f.kind).reward) : f.kind ? Color{255, 150, 140, 255} : f.human ? Mix(TeamColor(f), WHITE, .3f) : Color{214, 208, 232, 255}, Align::Center);
    }
}

void View::DrawWorld(const Match& m, int me) {
    const ThemeArt& art = art_.Theme(m.theme);
    const float mapH = world::MapHeight(m.map) * 16.0f;
    DrawBackdrop(m.theme, {camera_.x, camera_.y - mapH * .6f}, time_);
    DrawRectangle(0, 0, kViewW, kViewH, Dim({16, 12, 32, 255}, .16f));  // push the scenery back

    Camera2D cam{}; cam.zoom = 1; cam.offset = {kViewW * .5f, kViewH * .5f};
    const float s = shake_ * shakeAmount;
    cam.target = {std::floor(camera_.x + rng_.Signed() * s), std::floor(camera_.y + rng_.Signed() * s)};
    const Vector2 corner{cam.target.x - kViewW * .5f, cam.target.y - kViewH * .5f};
    BeginMode2D(cam);
    if (mapRt_.id) DrawTextureRec(mapRt_.texture, {corner.x, mapRt_.texture.height - corner.y - kViewH, kViewW, -static_cast<float>(kViewH)}, corner, WHITE);

    const int x0 = static_cast<int>(corner.x / 16) - 1, y0 = static_cast<int>(corner.y / 16) - 1;
    for (int y = y0; y < y0 + kViewH / 16 + 3; ++y) for (int x = x0; x < x0 + kViewW / 16 + 3; ++x) {
        const char t = world::TileAt(m.map, x, y);
        const float X = x * 16.0f, Y = y * 16.0f;
        if (t == 'J') DrawTextureRec(art.tiles, {(TcPad + (std::fmod(time_, .6f) < .3f)) * 16.0f, 0, 16, 16}, {X, Y}, WHITE);
        if (t != '~') continue;
        const bool surface = world::TileAt(m.map, x, y - 1) != '~';
        DrawRectangleRec({X, Y + (surface ? 4 : 0), 16, surface ? 12.0f : 16.0f}, art.lavaB);
        for (int k = 0; k < 4; ++k) { const float wx = X + k * 4, h = std::round(std::sin(time_ * 2.4f + wx * .11f) * 1.5f); if (surface) { DrawRectangleRec({wx, Y + 3 + h, 4, 5}, art.lavaA); DrawRectangleRec({wx, Y + 3 + h, 4, 1}, art.lavaLight); } }
        const int spot = (x * 7 + y * 13) % 16; if (std::fmod(time_ + spot * .3f, 2.4f) < 1.2f) DrawRectangleRec({X + spot * .7f, Y + 9, 4, 2}, art.lavaA);
        if (surface && rng_.Chance(.004f)) Burst({X + 8, Y + 4}, 3, art.lavaA, 70, .7f, 120, 2.4f, true);
    }

    for (const Chest& c : m.chests) {
        if (!Visible(c.pos)) continue;
        const Color rc = RarityColor(c.rarity);
        const float pulse = .5f + .5f * std::sin(time_ * 3 + c.pos.x);
        if (!c.open) {
            BeginBlendMode(BLEND_ADDITIVE);
            art_.DrawGlow({c.pos.x, c.pos.y}, 26 + pulse * 5, Dim(rc, .45f));
            if (c.rarity == Rarity::Legendary) DrawRectangleGradientV(static_cast<int>(c.pos.x) - 6, static_cast<int>(c.pos.y) - 90, 12, 96, Dim(rc, 0), Dim(rc, .4f));
            EndBlendMode();
        }
        art_.DrawChest(c.rarity, c.open, {std::floor(c.pos.x), c.pos.y + 8 - (!c.open && pulse > .97f ? 1 : 0)}, 1, c.open ? Dim(WHITE, 1 - std::clamp(c.openTime - 5, 0.0f, 1.0f) * .55f) : WHITE);
    }
    for (const Drop& d : m.drops) {
        if (!Visible(d.pos)) continue;
        const Vector2 at{std::floor(d.pos.x), std::floor(d.pos.y - 3 + std::sin(time_ * 3 + d.id) * 2)};
        if (d.weapon == -2) {  // box of bullets
            BeginBlendMode(BLEND_ADDITIVE); art_.DrawGlow(at, 14, Dim(ink::Gold, .5f)); EndBlendMode();
            DrawRectangleRec({at.x - 6, at.y - 4, 12, 9}, {24, 20, 34, 255}); DrawRectangleRec({at.x - 5, at.y - 3, 10, 7}, {104, 122, 74, 255}); DrawRectangleRec({at.x - 5, at.y - 3, 10, 2}, {146, 164, 104, 255});
            for (int k = 0; k < 3; ++k) DrawRectangleRec({at.x - 4 + k * 3, at.y, 2, 3}, ink::Gold);
        } else if (d.weapon < 0) {
            BeginBlendMode(BLEND_ADDITIVE); art_.DrawGlow(at, 14, Dim(ink::Good, .6f)); EndBlendMode();
            DrawRectangleRec({at.x - 5, at.y - 2, 10, 4}, {20, 40, 30, 255}); DrawRectangleRec({at.x - 2, at.y - 5, 4, 10}, {20, 40, 30, 255});
            DrawRectangleRec({at.x - 4, at.y - 1, 8, 2}, ink::Good); DrawRectangleRec({at.x - 1, at.y - 4, 2, 8}, ink::Good);
        } else {
            const Color rc = RarityColor(Weapon(d.weapon).rarity);
            BeginBlendMode(BLEND_ADDITIVE); art_.DrawGlow(at, 18, Dim(rc, .55f)); EndBlendMode();
            art_.DrawWeaponIcon(d.weapon, {at.x - 12, at.y - 6, 24, 12});
        }
    }
    for (const Particle& p : particles_) if (p.size < 0) {
        const int i = static_cast<int>(-p.size - 1); const Fighter& f = m.fighters[std::clamp(i, 0, kMaxFighters - 1)];
        art_.DrawCharacter(f.outfit, f.color, PoseDash, {p.pos.x, p.pos.y + 8}, f.body.facing < 0, Dim(p.color, .55f * p.life / p.max), f.scale, true);
    }
    for (int i = kMaxFighters - 1; i >= 0; --i) { const Fighter& f = m.fighters[i]; if (i != me && f.active && f.alive && !f.hidden && (f.kind == K_Colossus ? Visible(f.Heart(), 260) : Visible(f.Center()))) DrawFighter(m, i, me); }
    if (me >= 0 && m.fighters[me].active && m.fighters[me].alive) DrawFighter(m, me, me);
    for (const Shot& p : m.shots) if (Visible(p.pos)) DrawShot(m, p);
    for (const Particle& p : particles_) if (p.size > 0 && !p.glow) Pixel(p.pos, p.size * (.4f + .6f * p.life / p.max), Dim(p.color, std::min(1.0f, 2 * p.life / p.max)));

    BeginBlendMode(BLEND_ADDITIVE);
    for (const Shot& p : m.shots) if (Visible(p.pos)) { const WeaponDef& w = Weapon(p.weapon); art_.DrawGlow(p.pos, 7 + p.radius * 2.6f, Dim(p.element != Element::None ? kElement[static_cast<int>(p.element)] : Mix(w.main, {255, 220, 150, 255}, .5f), .5f)); }
    for (const Flash& f : flashes_) if (!f.ring) art_.DrawGlow(f.pos, f.radius * 1.4f, Dim(f.color, f.life / f.max));
    for (const Particle& p : particles_) if (p.size > 0 && p.glow) { const float t = p.life / p.max; Pixel(p.pos, p.size * (.4f + .6f * t), Dim(p.color, t * 1.4f)); art_.DrawGlow(p.pos, p.size * 3, Dim(p.color, t * .3f)); }
    for (const Bolt& b : bolts_) {
        Vector2 at = b.a;
        for (int k = 1; k <= 6; ++k) { Vector2 to = Vector2Lerp(b.a, b.b, k / 6.0f); if (k < 6) to = Vector2Add(to, {rng_.Signed() * 7, rng_.Signed() * 7}); DrawLineEx(at, to, 3, Dim({110, 160, 255, 255}, b.life * 4)); DrawLineEx(at, to, 1, Dim(WHITE, b.life * 6)); at = to; }
    }
    EndBlendMode();
    DrawArenaEvent(m, me, corner);
    DrawWeather(m, corner);
    DrawVeil(m, me, corner);
    for (const Flash& f : flashes_) if (f.ring) { const float t = 1 - f.life / f.max, R = f.radius * (.35f + .65f * std::sqrt(t)); DrawRing(f.pos, std::max(0.0f, R - 5 * (1 - t)), R, 0, 360, 36, Dim(Mix(f.color, WHITE, .3f), 1 - t)); }

    // The storm: tinted outside, bright border, and the next circle.
    const Zone& z = m.zone;
    if (z.radius < 3000 && m.config.mode == GameMode::Chaos) {
        const float far = std::max(z.radius + 10, Vector2Distance(cam.target, z.center) + 400);
        DrawRing(z.center, z.radius, far, 0, 360, 128, Dim({112, 38, 178, 255}, .34f));
        BeginBlendMode(BLEND_ADDITIVE);
        DrawRing(z.center, std::max(0.0f, z.radius - 1), z.radius + 3 + std::sin(time_ * 8) * 1.5f, 0, 360, 128, Dim({214, 120, 255, 255}, .85f));
        DrawRing(z.center, z.radius + 3, z.radius + 14, 0, 360, 128, Dim({170, 70, 255, 255}, .22f));
        EndBlendMode();
        if (z.shrinking && z.nextRadius > 1) for (int i = 0; i < 72; ++i) if (i % 2 == 0) DrawRing(z.nextCenter, z.nextRadius - .8f, z.nextRadius + .8f, i * 5 + time_ * 6, i * 5 + 5 + time_ * 6, 2, Dim(WHITE, .7f));
    }
    for (const Floating& f : floating_) OutlinedText(f.text.c_str(), f.pos.x, f.pos.y, f.size, Dim(f.color, f.life * 3), Align::Center);

    // Interaction hint next to the object itself.
    if (me >= 0 && m.fighters[me].alive && !m.over) {
        const int chest = m.NearChest(me), drop = chest < 0 ? m.NearDrop(me) : -1;
        if (chest >= 0 || drop >= 0) {
            const Vector2 at = chest >= 0 ? m.chests[chest].pos : m.drops[drop].pos;
            const char* label = chest >= 0 ? "Abrir" : Weapon(m.drops[drop].weapon).name;
            const Color c = chest >= 0 ? RarityColor(m.chests[chest].rarity) : RarityColor(Weapon(m.drops[drop].weapon).rarity);
            const float key = touch ? 0.0f : 17.0f, w = TextWidth(label) + key, x = std::floor(at.x - w * .5f), y = std::floor(at.y - 40);
            DrawRectangleRec({x - 4, y - 3, w + 8, 20}, Dim(ink::Night, .85f)); DrawRectangleRec({x - 4, y + 16, w + 8, 1}, c);
            if (!touch) Keycap("E", x, y);
            Text(label, x + key, y + 2, 10, c);
        }
    }
    EndMode2D();

    if (hurtFlash_ > 0 || (me >= 0 && m.fighters[me].alive && m.fighters[me].hp < m.fighters[me].stats.maxHp * .3f)) {
        const float a = std::max(hurtFlash_ * .5f, me >= 0 && m.fighters[me].alive && m.fighters[me].hp < m.fighters[me].stats.maxHp * .3f ? .22f + .08f * std::sin(time_ * 6) : 0);
        const Color red = Dim({220, 24, 48, 255}, a), none = Dim(red, 0);
        DrawRectangleGradientV(0, 0, kViewW, 46, red, none); DrawRectangleGradientV(0, kViewH - 46, kViewW, 46, none, red);
        DrawRectangleGradientH(0, 0, 60, kViewH, red, none); DrawRectangleGradientH(kViewW - 60, 0, 60, kViewH, none, red);
    }
    if (m.hazard.Active()) switch (m.hazard.kind) {
        case HazardKind::LowGravity: DrawRectangle(0, 0, kViewW, kViewH, Dim({120, 90, 255, 255}, .08f)); break;
        case HazardKind::ZeroGravity: DrawRectangle(0, 0, kViewW, kViewH, Dim({60, 200, 255, 255}, .09f)); break;
        case HazardKind::Turbo: DrawRectangleGradientH(0, 0, 70, kViewH, Dim({255, 160, 40, 255}, .22f), Dim({255, 160, 40, 255}, 0)); DrawRectangleGradientH(kViewW - 70, 0, 70, kViewH, Dim({255, 160, 40, 255}, 0), Dim({255, 160, 40, 255}, .22f)); break;
        default: break;
    }
    if (sky_ > 0) DrawRectangle(0, 0, kViewW, kViewH, Dim({216, 228, 255, 255}, sky_ * .55f));
    if (me >= 0 && m.fighters[me].alive && m.config.mode == GameMode::Chaos && Vector2Distance(m.fighters[me].Center(), z.center) > z.radius) DrawRectangle(0, 0, kViewW, kViewH, Dim({130, 40, 200, 255}, .12f + .05f * std::sin(time_ * 7)));
}

// Lava that rises, the wave, meteors on their way, lasers and warnings.
void View::DrawArenaEvent(const Match& m, int me, Vector2 corner) {
    const ThemeArt& art = art_.Theme(m.theme);
    const Stats s = m.MovingStats(std::max(0, me));
    if (s.lavaY < corner.y + kViewH + 10) {
        const float top = std::max(s.lavaY, corner.y - 10);
        DrawRectangleGradientV(static_cast<int>(corner.x), static_cast<int>(top), kViewW, static_cast<int>(corner.y + kViewH - top) + 1, Dim(art.lavaA, .72f), Dim(art.lavaB, .9f));
        if (s.lavaY >= corner.y - 10) for (int k = 0; k <= kViewW / 4; ++k) { const float x = std::floor(corner.x / 4) * 4 + k * 4, h = std::round(std::sin(time_ * 2.6f + x * .07f) * 2.4f); DrawRectangleRec({x, s.lavaY - 2 + h, 4, 6}, art.lavaA); DrawRectangleRec({x, s.lavaY - 3 + h, 4, 2}, art.lavaLight); }
        if (particles_.size() < 700 && rng_.Chance(.5f)) particles_.push_back({{corner.x + rng_.Unit() * kViewW, std::max(s.lavaY, corner.y)}, {rng_.Signed() * 20, -90}, art.lavaA, .9f, .9f, 3, 60, true});
    }
    if (s.waveDir) {
        const float front = s.waveX, bottom = corner.y + kViewH; const int columns = static_cast<int>(kWaveWidth / 4);
        for (int k = 0; k <= columns; ++k) {
            const float t = k / static_cast<float>(columns), x = front - s.waveDir * t * kWaveWidth;
            if (x < corner.x - 8 || x > corner.x + kViewW + 8) continue;
            const float crest = s.waveTop - std::sin((1 - t) * PI * .5f) * 40 + std::sin(time_ * 6 + k * .7f) * 4;
            const float left = std::min(x, x - s.waveDir * 4.2f);
            DrawRectangleRec({std::floor(left), std::floor(crest), 5, bottom - crest}, Dim(Mix({64, 168, 236, 255}, {24, 74, 170, 255}, t), .8f * std::min(1.0f, (1 - t) * 2.4f)));
            DrawRectangleRec({std::floor(left), std::floor(crest), 5, 5 - 3 * t}, {232, 250, 255, 255});
            if (k % 4 == 0) DrawRectangleRec({std::floor(left), std::floor(crest + 24 + std::fmod(time_ * 90 + k * 37, 160.0f)), 3, 8}, Dim({200, 238, 255, 255}, .5f));
        }
        if (Visible({front, camera_.y}, 60) && particles_.size() < 800) for (int k = 0; k < 4; ++k) particles_.push_back({{front, s.waveTop + rng_.Unit() * 200}, {s.waveDir * (60 + 80 * rng_.Unit()), -110 * rng_.Unit()}, {210, 242, 255, 255}, .7f, .7f, 3, 300, false});
    }
    for (const Rock& r : rocks_) {
        if (!Visible(r.at, 360)) continue;
        const float t = r.time / r.max, pulse = .5f + .5f * std::sin(time_ * 18);
        if (r.bolt) {  // a thin spark comes down before the real one
            const float top = corner.y - 4;
            DrawRectangleGradientV(static_cast<int>(r.at.x) - 9, static_cast<int>(top), 18, std::max(1, static_cast<int>(r.at.y - top)), Dim({150, 190, 255, 255}, 0), Dim({150, 190, 255, 255}, .18f + .3f * (1 - t)));
            DrawEllipse(static_cast<int>(r.at.x), static_cast<int>(r.at.y), 40 * (1 - t) + 6, 4, Dim({160, 200, 255, 255}, .3f + .3f * pulse)); DrawEllipseLines(static_cast<int>(r.at.x), static_cast<int>(r.at.y), 44, 5, Dim({200, 224, 255, 255}, .9f));
            if (pulse > .5f) for (int k = 0; k < 3; ++k) Pixel({r.at.x + rng_.Signed() * 26, r.at.y - rng_.Unit() * 20}, 2, WHITE);
            continue;
        }
        DrawEllipse(static_cast<int>(r.at.x), static_cast<int>(r.at.y), 52 * (1 - t) + 8, 4, Dim({255, 60, 50, 255}, .3f + .3f * pulse));
        DrawEllipseLines(static_cast<int>(r.at.x), static_cast<int>(r.at.y), 56, 6, Dim({255, 90, 70, 255}, .9f));
        const Vector2 p{r.at.x + t * 120, r.at.y - t * 330};
        DrawLineEx({p.x + 34, p.y - 94}, p, 12, Dim({255, 130, 40, 255}, .35f)); DrawLineEx({p.x + 18, p.y - 50}, p, 8, Dim({255, 210, 90, 255}, .6f));
        DrawPoly(p, 7, 11, time_ * 300, {40, 26, 34, 255}); DrawPoly(p, 7, 9, time_ * 300, {146, 84, 66, 255}); DrawCircleV({p.x - 2, p.y - 2}, 3, {255, 180, 90, 255});
    }
    for (const Warning& w : warnings_) {
        const Fighter& f = m.fighters[w.slot]; const float t = 1 - w.time / w.max; const Vector2 c = f.Heart(); const Color red = Dim({255, 70, 60, 255}, .35f + .5f * t);
        if (f.kind == K_Colossus) {
            if (w.kind == S_Fist) { DrawCircleV(w.aim, 125 * t, Dim(red, .22f)); DrawRing(w.aim, 122, 125, 0, 360, 48, red); DrawRing(w.aim, std::max(0.0f, 125 * t - 2), 125 * t, 0, 360, 48, Dim(red, .7f)); }
            else if (w.kind == S_Laser) { const Vector2 d = Vector2Normalize(Vector2Subtract(w.aim, c)); DrawLineEx(c, Vector2Add(c, Vector2Scale(d, 1000)), 48, Dim(red, .14f + .16f * t)); DrawLineEx(c, Vector2Add(c, Vector2Scale(d, 1000)), 2 + 14 * t, red); }
            else if (w.kind == S_Roar) { DrawRing(c, 400 * t, 403, 0, 360, 64, Dim(red, .12f)); DrawRing(c, 399, 403, 0, 360, 64, red); DrawRing(c, std::max(0.0f, 400 * t - 3), 400 * t, 0, 360, 64, red); }
            else DrawRing(c, 150 * (1 - t) + 20, 150 * (1 - t) + 26, 0, 360, 48, red);
        }
        else if (w.kind == 1) { DrawRing({c.x, f.Center().y + 4}, 94 * t, 96, 0, 360, 40, Dim(red, .35f)); DrawRing({c.x, f.Center().y + 4}, 94, 96, 0, 360, 40, red); }
        else if (w.kind == 3) { const Vector2 d = Vector2Normalize(Vector2Subtract(w.aim, c)); DrawLineEx(c, Vector2Add(c, Vector2Scale(d, 620)), 1 + 5 * t, red); }
        else DrawRing(c, 26 * f.scale * (1 - t) + 6, 26 * f.scale * (1 - t) + 9, 0, 360, 30, red);
    }
    BeginBlendMode(BLEND_ADDITIVE);
    for (const Beam& b : beams_) {
        const float t = b.life / .3f, w = b.width * (.4f + .9f * t);
        DrawLineEx(b.a, b.b, w * 3.4f, Dim(b.color, .3f * t)); DrawLineEx(b.a, b.b, w * 2, Dim(b.color, .8f * t)); DrawLineEx(b.a, b.b, w * .9f, Dim(WHITE, t));
        art_.DrawGlow(b.a, w * 4, Dim(b.color, t)); art_.DrawGlow(b.b, w * 3, Dim(b.color, .6f * t));
    }
    EndBlendMode();
}

void View::DrawMinimap(const Match& m, int me, Rectangle box) {
    if (!mini_.id) return;
    const float s = std::min(box.width / mini_.width, box.height / mini_.height), w = mini_.width * s, h = mini_.height * s;
    const Vector2 o{std::floor(box.x + box.width - w), std::floor(box.y)};
    DrawRectangleRec({o.x - 2, o.y - 2, w + 4, h + 4}, {12, 9, 24, 230}); DrawRectangleRec({o.x - 1, o.y - 1, w + 2, h + 2}, Dim(ink::Line, .8f)); DrawRectangleRec({o.x, o.y, w, h}, {22, 18, 42, 255});
    DrawTexturePro(mini_, {0, 0, static_cast<float>(mini_.width), static_cast<float>(mini_.height)}, {o.x, o.y, w, h}, {}, 0, WHITE);
    auto at = [&](Vector2 p) { return Vector2{o.x + p.x / 16 * s, o.y + p.y / 16 * s}; };
    BeginScissorMode(static_cast<int>(o.x), static_cast<int>(o.y), static_cast<int>(w), static_cast<int>(h));
    for (const Chest& c : m.chests) if (!c.open) Pixel(at(c.pos), c.rarity == Rarity::Legendary ? 3.0f : 2.0f, RarityColor(c.rarity));
    const float k = s / 16;
    if (m.zone.radius < 3000 && m.config.mode == GameMode::Chaos) { DrawRing(at(m.zone.center), m.zone.radius * k, 900, 0, 360, 48, Dim({130, 50, 200, 255}, .45f)); DrawRing(at(m.zone.center), m.zone.radius * k - .5f, m.zone.radius * k + .8f, 0, 360, 48, {214, 130, 255, 255}); }
    { const Stats s2 = m.MovingStats(std::max(0, me)); if (s2.lavaY < 1e8f) DrawRectangleRec({o.x, at({0, s2.lavaY}).y, w, h}, Dim(art_.Theme(m.theme).lavaA, .55f)); if (s2.waveDir) DrawRectangleRec({at({s2.waveX, 0}).x - 1, at({0, s2.waveTop}).y, 3, h}, {120, 210, 255, 255}); }
    if (m.zone.shrinking) DrawRing(at(m.zone.nextCenter), std::max(0.0f, m.zone.nextRadius * k - .6f), m.zone.nextRadius * k + .6f, 0, 360, 48, WHITE);
    if (m.hazard.Active()) {
        if (m.hazard.kind == HazardKind::Tornado) { const float x = at(m.TornadoAt()).x; DrawTriangle({x - 5, o.y}, {x, o.y + h}, {x + 5, o.y}, Dim({226, 226, 236, 255}, .8f)); }
        if (m.hazard.kind == HazardKind::BlackHole) { const Vector2 p = at(m.hazard.at); DrawCircleV(p, 5, {180, 100, 255, 255}); DrawCircleV(p, 3, {10, 6, 20, 255}); }
    }
    for (int i = 0; i < kMaxFighters; ++i) { const Fighter& f = m.fighters[i]; if (i == me || !f.active || !f.alive) continue; if (f.kind == K_Colossus) { const Vector2 p = at(f.Heart()); Pixel(p, 9, {60, 20, 24, 255}); Pixel(p, 7, {255, 110, 50, 255}); continue; } if (me < 0 || !m.fighters[me].alive || f.kind >= K_Brute || Vector2Distance(f.Center(), m.fighters[me].Center()) < 520) Pixel(at(f.Center()), f.kind >= K_Brute ? 5.0f : f.kind ? 2.0f : 3.0f, f.kind >= K_Brute ? RarityColor(Creature(f.kind).reward) : f.kind ? Color{255, 160, 150, 255} : ink::Bad); }
    if (me >= 0 && m.fighters[me].alive) { const Vector2 p = at(m.fighters[me].Center()); Pixel(p, 5, {12, 9, 24, 255}); Pixel(p, 3, WHITE); }
    EndScissorMode();
}

void View::DrawOffers(const Match& m, const Fighter& f) {
    (void)m;
    const Offer& offer = f.offers.front();
    const float ease = 1 - (1 - offerT_) * (1 - offerT_), cw = OfferCard(0).width, ch = OfferCard(0).height, y = OfferCard(0).y + (1 - ease) * 100;
    const std::string head = "ELIGE UNA MEJORA" + (f.offers.size() > 1 ? "  (quedan " + std::to_string(f.offers.size()) + ")" : std::string());
    OutlinedText(head.c_str(), kUiW * .5f, y - 25, 10, ink::Gold, Align::Center);
    for (int i = 0; i < 3; ++i) {
        if (offer.perks[i] >= P_COUNT) continue;
        const int id = offer.perks[i]; const PerkDef& p = PerkInfo(id); const Color rc = RarityColor(p.rarity);
        const Rectangle r{OfferCard(i).x, y, cw, ch};
        Panel(r, Dim(Mix(ink::Panel, rc, .10f), .96f), rc);
        DrawRectangleRec({r.x + 5, r.y + 6, 28, 28}, Dim(ink::Night, .8f));
        art_.DrawPerkIcon(id, {r.x + 8, r.y + 9}, 2, WHITE, rc);
        Text(p.name, r.x + 38, r.y + 6, 10, WHITE);
        const char* const combo = [&]() -> const char* { for (int c = 0; c < C_COUNT; ++c) { const ComboDef& k = ComboInfo(c); if (f.stats.Has(static_cast<Combo>(c))) continue; PerkStacks after = f.perks; ++after[id]; if ((k.a == id || k.b == id) && after[k.a] >= k.needA && after[k.b] >= k.needB) return k.name; } return nullptr; }();
        Text(TextFormat("%s  %d/%d", RarityName(p.rarity), f.perks[id] + 1, p.maxStacks), r.x + 38, r.y + 19, 10, rc);
        Wrapped(p.effect, {r.x + 7, r.y + 38, cw - 12, 24}, 10, {222, 216, 242, 255});
        const char* key = TextFormat("%d", i + 1);
        if (!touch) Keycap(key, r.x + cw - 16, r.y - 6);
        if (combo) { const float w = TextWidth(TextFormat("¡COMBO! %s", combo)) + 10; const Rectangle t{r.x + 4, r.y - 9, w, 13}; DrawRectangleRec(t, {120, 26, 98, 255}); DrawRectangleRec({t.x, t.y, t.width, 1}, {255, 150, 230, 255}); Text(TextFormat("¡COMBO! %s", combo), t.x + 5, t.y + 2, 10, std::fmod(time_, .5f) < .25f ? WHITE : Color{255, 170, 236, 255}); }
    }
}

void View::DrawHud(const Match& m, int me, Vector2 mouse, bool showScores) {
    // Top centre: how many are left and what the zone is doing, or the score.
    const bool chaos = m.config.mode == GameMode::Chaos, test = m.config.mode == GameMode::Test, ladder = m.config.mode == GameMode::GunGame;
    std::string zone = ZoneText(m.zone), left = std::to_string(m.InPlay()) + " en pie";
    if (test) { left = "MODO DE PRUEBA"; zone = touch ? "+: panel" : "F1: panel"; }
    else if (!chaos) {
        const int s = std::max(0, static_cast<int>(std::ceil(m.TimeLimit() - m.time))), lead = m.Leader(), goal = ladder ? kLadder : kDeathmatchKills;
        left = TextFormat("%s   %d:%02d", ModeName(m.config.mode), s / 60, s % 60);
        zone = TextFormat("Tú %d / %d", me >= 0 ? m.fighters[me].kills : 0, goal);
        if (lead >= 0 && lead != me) zone += TextFormat("    %s %d", m.fighters[lead].name.c_str(), m.fighters[lead].kills); else if (lead == me && m.fighters[lead].kills) zone += "    ¡Vas ganando!";
    }
    const float tw = std::max(TextWidth(zone.c_str()), 96.0f) + 20;
    Panel({(kUiW - tw) * .5f, 5, tw, 31}, Dim(ink::Night, .8f), Dim(ink::Line, .8f));
    Text(left.c_str(), kUiW * .5f, 9, 10, ink::Gold, Align::Center);
    Text(zone.c_str(), kUiW * .5f, 21, 10, m.zone.shrinking ? Color{224, 156, 255, 255} : ink::Dim, Align::Center);
    float ty = 39;
    if (chaos && me >= 0 && m.fighters[me].alive) { const bool spare = m.CanReturn(me); Text(spare ? "Te queda una vida extra" : "Última vida", kUiW * .5f, ty, 10, spare ? ink::Good : ink::Bad, Align::Center); ty += 12; }
    if (m.hazard.kind != HazardKind::None && m.hazard.left > 0 && banners_.empty()) DrawRectangleRec({kUiW * .5f - 80, ty - 2, 160, 14}, Dim(ink::Night, .75f));
    if (m.hazard.kind != HazardKind::None && m.hazard.left > 0 && banners_.empty()) Text(m.hazard.warn > 0 ? TextFormat("%s  %d", HazardName(m.hazard.kind), static_cast<int>(std::ceil(m.hazard.warn))) : HazardName(m.hazard.kind), kUiW * .5f, ty, 10, std::fmod(time_, .5f) < .3f ? Color{255, 140, 100, 255} : WHITE, Align::Center);
    // The boss in front of us.
    int boss = -1; float near = 330;
    for (int i = kContestants; i < kMaxFighters; ++i) if (m.fighters[i].active && m.fighters[i].alive && m.fighters[i].kind >= K_Brute) { const float d = Vector2Distance(m.fighters[i].Heart(), camera_) - (m.fighters[i].kind == K_Colossus ? 260 : 0); if (d < near) { near = d; boss = i; } }
    if (boss >= 0 && banners_.empty()) {
        const Fighter& b = m.fighters[boss]; const Color c = RarityColor(Creature(b.kind).reward);
        const float mid = kUiW * .5f + lean * 4 / 3;
        OutlinedText(b.name.c_str(), mid, 65, 10, c, Align::Center); Bar({mid - 90, 78, 180, 7}, b.hp / b.stats.maxHp, c);
    }

    DrawMinimap(m, me, {kUiW - 136, 7, 130, 62});
    linksBottom_ = 78; DrawLinks();
    float fy = linksBottom_;
    for (const Feed& f : feed_) {
        const float a = std::min(1.0f, f.life), vw = TextWidth(f.victim.c_str()), kw = TextWidth(f.killer.c_str()), w = vw + kw + 38;
        const float x = kUiW - 7 - w;
        DrawRectangleRec({x, fy, w, 14}, Dim(f.mine ? Color{92, 40, 72, 255} : ink::Night, .8f * a));
        Text(f.killer.c_str(), x + 4, fy + 2, 10, Dim(Mix(f.ka, WHITE, .25f), a));
        if (f.weapon >= 0) art_.DrawWeaponIcon(f.weapon, {x + kw + 6, fy + 1, 26, 12}, Dim(WHITE, a)); else Text("x", x + kw + 19, fy + 2, 10, Dim(ink::Dim, a), Align::Center);
        Text(f.victim.c_str(), x + kw + 34, fy + 2, 10, Dim(Mix(f.va, WHITE, .25f), a));
        fy += 16;
    }

    if (!banners_.empty()) {
        const Banner& b = banners_.front();
        const float a = std::min({1.0f, b.life * 3, (b.max - b.life) * 8}), y = 62 - (1 - a) * 8;
        const int size = TextWidth(b.title.c_str(), 20) < 400 ? 20 : 10;
        OutlinedText(b.title.c_str(), kUiW * .5f + lean * 4 / 3, y, size, Dim(b.color, a), Align::Center);
        OutlinedText(b.detail.c_str(), kUiW * .5f + lean * 4 / 3, y + 24, 10, Dim(WHITE, a), Align::Center);
    }
    if (me < 0) return;
    const Fighter& f = m.fighters[me];

    // Perks collected so far, combos first.
    float px = 7, py = 7;
    for (int c = 0; c < C_COUNT; ++c) if (f.stats.Has(static_cast<Combo>(c))) {
        const char* n = ComboInfo(c).name; const float w = TextWidth(n) + 8;
        if (px + w > 200) { px = 7; py += 15; }
        DrawRectangleRec({px, py, w, 13}, {120, 26, 98, 230}); DrawRectangleRec({px, py, w, 1}, {255, 150, 230, 255}); Text(n, px + 4, py + 2, 10, {255, 214, 246, 255}); px += w + 3;
    }
    if (px > 7) { px = 7; py += 17; }
    for (int p = 0; p < P_COUNT; ++p) if (f.perks[p]) {
        if (px > 180) { px = 7; py += 18; }
        const Color rc = RarityColor(PerkInfo(p).rarity);
        DrawRectangleRec({px, py, 16, 16}, Dim(ink::Night, .78f)); DrawRectangleRec({px, py + 15, 16, 1}, rc);
        art_.DrawPerkIcon(p, {px + 2, py + 2}, 1, WHITE, rc);
        if (f.perks[p] > 1) OutlinedText(std::to_string(f.perks[p]).c_str(), px + 16, py + 7, 10, ink::Gold, Align::Right);
        px += 18;
    }

    if (f.alive) {
        // Bottom left: health, shield and dashes.
        const float x = healthAt.x, y = healthAt.y;
        Panel({x, y, 172, 40}, Dim(ink::Night, .82f), Dim(ink::Line, .8f));
        BeginScissorMode(static_cast<int>(x) + 3, static_cast<int>(y) + 3, 28, 34);
        art_.DrawCharacter(f.outfit, f.color, PoseIdle, {x + 16, y + 49}, false, WHITE, 2); EndScissorMode();
        const float hp = f.hp / f.stats.maxHp;
        Bar({x + 36, y + 7, 128, 11}, hp, hp > .5f ? Color{70, 200, 106, 255} : hp > .25f ? Color{240, 170, 50, 255} : Color{232, 62, 74, 255});
        Text(TextFormat("%d / %d", static_cast<int>(std::ceil(f.hp)), static_cast<int>(f.stats.maxHp)), x + 100, y + 8, 10, WHITE, Align::Center);
        Bar({x + 36, y + 22, 128, 6}, f.shieldBroken > 0 ? 1 - f.shieldBroken * f.stats.shieldRegen / 7 : f.shield / f.stats.shieldMax, f.shieldBroken > 0 ? Color{120, 116, 150, 255} : Color{74, 172, 246, 255});
        for (int d = 0; d < f.stats.dashCharges; ++d) { const bool ready = d < f.body.dashes; const float fill = ready ? 1 : d == f.body.dashes ? 1 - f.body.dashCooldown / (kDashRefill * f.stats.dashCooldown) : 0; Bar({x + 36 + d * 26.0f, y + 33, 22, 3}, fill, ready ? ink::Gold : Color{150, 120, 60, 255}); }

        // Bottom right: weapons.
        const WeaponDef& w = Weapon(f.WeaponId()); const Color rc = RarityColor(w.rarity);
        const float wx = weaponAt.x, wy = weaponAt.y;
        Panel({wx, wy, 172, 40}, Dim(ink::Night, .82f), Dim(rc, .9f));
        art_.DrawWeaponIcon(f.WeaponId(), {wx + 4, wy + 4, 52, 32}, WHITE, f.outfit.skin);
        Text(w.name, wx + 60, wy + 6, 10, rc);
        const int mag = std::max(1, static_cast<int>(std::lround(w.mag * f.stats.mag)));
        if (f.reloadTime > 0) { Bar({wx + 60, wy + 26, 66, 5}, 1 - f.reloadTime / f.reloadTotal, ink::Gold); Text("Recargando", wx + 60, wy + 16, 10, ink::Dim); }
        else { Text(std::to_string(f.ammo[f.hand]).c_str(), wx + 60, wy + 17, 20, f.ammo[f.hand] * 4 <= mag ? ink::Bad : WHITE); Text(m.EndlessAmmo(me, f.WeaponId()) ? TextFormat("/ %d", mag) : TextFormat("+ %d", f.reserve[f.hand]), wx + 64 + TextWidth(std::to_string(f.ammo[f.hand]).c_str(), 20), wy + 25, 10, ink::Dim); }
        const int other = f.weapons[1 - f.hand];
        DrawRectangleRec({wx + 130, wy + 15, 36, 20}, Dim(ink::Panel, .9f));
        if (other >= 0) { art_.DrawWeaponIcon(other, {wx + 131, wy + 16, 34, 18}, Dim(WHITE, .75f), f.outfit.skin); if (touch) Text("toca", wx + 148, wy + 5, 10, ink::Dim, Align::Center); else Keycap("Q", wx + 153, wy + 6); }
        if (!f.offers.empty()) DrawOffers(m, f);
        else if (time_ < 14 && !touch) {
            std::vector<std::array<const char*, 2>> tips{{"WASD", "Moverte"}, {"Espacio", "Mantén: salto largo"}, {"Clic", "Disparar"}, {"Clic der.", "Escudo"}, {"E", "Abrir / tomar"}, {"R", "Recargar"}};
            if (f.stats.dashCharges) tips.insert(tips.begin() + 2, {"Shift", "Dash"});
            float total = 0; for (auto& t : tips) total += KeycapWidth(t[0]) + TextWidth(t[1]) + 14;
            float tx = (kUiW - total) * .5f; const float a = std::min(1.0f, 14 - time_);
            DrawRectangleRec({tx - 6, 293, total + 4, 19}, Dim(ink::Night, .7f * a));
            if (a > .5f) for (auto& t : tips) { Keycap(t[0], tx, 296); tx += KeycapWidth(t[0]) + 4; Text(t[1], tx, 298, 10); tx += TextWidth(t[1]) + 10; }
        }
        // Crosshair opens with the spread of the weapon.
        const float gap = 4 + w.spread * f.stats.spread * 26 + (f.muzzle > 0 ? 3 : 0);
        for (int k = 0; k < 2; ++k) { const Color c = k ? WHITE : Color{12, 9, 24, 255}; const float t = k ? 1.0f : 3.0f, o = (t - 1) * .5f, l = 5 + o * 2;
            DrawRectangleRec({mouse.x - gap - 5 - o, mouse.y - o, l, t}, c); DrawRectangleRec({mouse.x + gap - o, mouse.y - o, l, t}, c); DrawRectangleRec({mouse.x - o, mouse.y - gap - 5 - o, t, l}, c); DrawRectangleRec({mouse.x - o, mouse.y + gap - o, t, l}, c); }
    } else if (f.active && !m.over) {
        if (f.respawn > 0) {
            OutlinedText("TE ELIMINARON", kUiW * .5f, 142, 20, ink::Bad, Align::Center);
            OutlinedText(TextFormat(m.config.mode == GameMode::Deathmatch ? (touch ? "Regresas en %d. Con + cambias tus armas" : "Regresas en %d. Con B cambias tus armas") : m.config.mode == GameMode::Chaos ? "Regresas en %d. Era tu única vida extra" : "Regresas en %d. Conservas tus mejoras", static_cast<int>(std::ceil(f.respawn))), kUiW * .5f, 168, 10, WHITE, Align::Center);
            if (!f.offers.empty()) DrawOffers(m, f);
        } else {
            Panel({kUiW * .5f - 130, 306, 260, 40}, Dim(ink::Night, .85f));
            Text(TextFormat("Quedaste en el lugar %d", f.place), kUiW * .5f, 311, 10, ink::Gold, Align::Center);
            if (watching >= 0) Text(TextFormat(touch ? "Viendo a %s   (toca a un lado para cambiar)" : "Viendo a %s   (A / D para cambiar)", m.fighters[watching].name.c_str()), kUiW * .5f, 326, 10, WHITE, Align::Center);
        }
    }
    if (showScores) {
        std::vector<int> order; for (int i = 0; i < kContestants; ++i) if (m.fighters[i].active) order.push_back(i);
        std::sort(order.begin(), order.end(), [&](int a, int b) { return m.fighters[a].kills != m.fighters[b].kills ? m.fighters[a].kills > m.fighters[b].kills : m.fighters[a].damageDone > m.fighters[b].damageDone; });
        // The best ones, and always the person who is looking.
        const size_t all = order.size(), rows = 17;
        const int mine = static_cast<int>(std::find(order.begin(), order.end(), me) - order.begin());
        if (all > rows) { if (mine >= static_cast<int>(rows)) order[rows - 1] = me; order.resize(rows); }
        const float h = 34 + order.size() * 17.0f, y = (kUiH - h) * .5f; Panel({170, y, 300, h}, Dim(ink::Panel, .96f));
        Text(all > rows ? TextFormat("LOS MEJORES DE %d", static_cast<int>(all)) : "LUCHADOR", 204, y + 9, 10, ink::Dim); Text("KILLS", 380, y + 9, 10, ink::Dim, Align::Right); Text("DAÑO", 456, y + 9, 10, ink::Dim, Align::Right);
        for (size_t k = 0; k < order.size(); ++k) { const Fighter& o = m.fighters[order[k]]; const float ry = y + 24 + k * 17; const bool in = o.alive || o.respawn > 0;
            if (order[k] == me) { DrawRectangleRec({174, ry - 1, 292, 16}, Dim(ink::Gold, .22f)); if (mine > static_cast<int>(k)) Text(TextFormat("%d.", mine + 1), 184, ry + 2, 10, ink::Gold, Align::Right); }
            BeginScissorMode(178, static_cast<int>(ry) - 1, 24, 15); art_.DrawCharacter(o.outfit, o.color, 0, {190, ry + 21}, false, in ? WHITE : Dim(WHITE, .35f)); EndScissorMode();
            const Color c = in ? ink::Text : Color{112, 104, 140, 255}; Text(o.name.c_str(), 204, ry + 2, 10, c); Text(TextFormat("%d", o.kills), 380, ry + 2, 10, c, Align::Right); Text(TextFormat("%d", static_cast<int>(o.damageDone)), 456, ry + 2, 10, c, Align::Right); }
    }
}
}  // namespace ac::royale
