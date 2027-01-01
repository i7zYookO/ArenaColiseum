// What makes the arena dangerous by itself: events of the map, blocks that
// break, and the rules that differ between modes.
#include "royale/Match.h"

#include "core/Config.h"
#include "raymath.h"
#include "world/Collision.h"

#include <algorithm>
#include <cmath>

namespace ac::royale {
namespace {
constexpr float kTile = static_cast<float>(cfg::TILE);
using HG = HazardGroup;
struct HazardDef { const char* name; const char* hint; HazardGroup group; float length; };
constexpr HazardDef kHazards[] = {
    {"", "", HG::Weather, 0},
    {"¡Lluvia de meteoritos!", "Mira la marca del suelo y quítate", HG::Weather, 12},
    {"¡Sube la lava!", "Súbete a lo más alto", HG::Weather, 19},
    {"¡Tsunami!", "Ponte por encima de la ola", HG::Weather, 0},
    {"¡Gravedad baja!", "Saltas mucho más y caes despacio", HG::Weather, 16},
    {"¡Lluvia de botín!", "Caen armas buenas y munición", HG::Good, .6f},
    {"¡Terremoto!", "El suelo se rompe bajo tus pies", HG::Weather, 8},
    {"¡Tornado!", "Te levanta y te arrastra", HG::Weather, 17},
    {"¡Tormenta eléctrica!", "Los rayos avisan antes de caer", HG::Weather, 14},
    {"¡Tormenta de nieve!", "Bajo techo caminas mejor", HG::Weather, 18},
    {"¡Cae la noche!", "Solo ves lo que tienes cerca", HG::Weather, 20},
    {"¡Neblina!", "Casi no se ve a lo lejos", HG::Weather, 20},
    {"¡Gravedad cero!", "Salta y agáchate para nadar en el aire", HG::Weather, 14},
    {"¡Cabezones!", "Apunta a la cabeza: es enorme", HG::Bad, 18},
    {"¡Agujero negro!", "Corre en dirección contraria", HG::Weather, 11},
    {"¡Turbo!", "Todos corren muchísimo", HG::Good, 15},
    {"¡Lluvia ácida!", "Busca un techo", HG::Weather, 14},
    {"¡Ola de calor!", "No te quedes quieto o te quemas", HG::Weather, 15},
    {"¡Ventarrón!", "El viento te empuja a ti y a las balas", HG::Weather, 15},
    {"¡Gravedad pesada!", "Los saltos cuestan el doble", HG::Weather, 14},
    {"¡Todo es hielo!", "El suelo resbala", HG::Weather, 17},
    {"¡Géiseres!", "El suelo escupe vapor hacia arriba", HG::Weather, 15},
    {"¡Doble de daño!", "Todo pega el doble, para bien y para mal", HG::Good, 15},
    {"¡Lluvia de vida!", "Todos se curan poco a poco", HG::Good, 11},
    {"¡Balas infinitas!", "Nadie gasta munición", HG::Good, 16},
    {"¡Escudos de oro!", "El escudo se llena solo", HG::Good, 14},
    {"¡Fiebre de cofres!", "Todos los cofres se volvieron a cerrar", HG::Good, 1},
    {"¡Hora de vampiros!", "Pegar te cura", HG::Good, 15},
    {"¡Fiebre de dash!", "El dash vuelve al instante", HG::Good, 16},
    {"¡Balas saltarinas!", "Todas las balas rebotan", HG::Good, 16},
    {"¡Todo es crítico!", "Cada bala es un golpe crítico", HG::Good, 12},
    {"¡Lluvia de poder!", "Un poder gratis para cada quien", HG::Good, 1},
    {"¡Piñata!", "Caen curas, granadas y más", HG::Good, 6},
    {"¡Suelo de trampolín!", "Caer te lanza otra vez hacia arriba", HG::Good, 15},
    {"¡Bombardeo!", "Una fila de bombas cruza la arena", HG::Bad, 11},
    {"¡Invasión!", "Guardias por todas partes", HG::Bad, 5},
    {"¡Láseres del cielo!", "Las líneas avisan dónde van a caer", HG::Bad, 14},
    {"¡Papa caliente!", "Toca a alguien para pasarle la bomba", HG::Bad, 22},
    {"¡Se busca!", "Hay premio épico por cazar al líder", HG::Bad, 28},
    {"¡Todos chiquitos!", "Más pequeños, más difíciles de pegar", HG::Bad, 17},
    {"¡Noche de muertos!", "Los esqueletos salen de la tierra", HG::Bad, 14},
    {"¡Sin escudos!", "Los escudos no funcionan", HG::Bad, 12},
    // Only in their own arena, in the order of the themes
    {"¡Favor del público!", "Cada eliminación te cura y te da un poder", HG::Map, 22},
    {"¡Cortocircuito!", "Salta cuando el piso se ilumine", HG::Map, 15},
    {"¡Plantas carnívoras!", "Salen del suelo. No te quedes encima", HG::Map, 16},
    {"¡Erupción!", "El suelo escupe lava y te prende fuego", HG::Map, 16},
    {"¡Avalancha!", "Métete bajo techo o quedas congelado", HG::Map, 0},
    {"¡Pulso orbital!", "Cúbrete detrás de una pared", HG::Map, 19},
    {"¡Gusano de arena!", "Si la arena tiembla, corre", HG::Map, 17},
    {"¡Corrientes de aire!", "Métete en una columna de viento y vuela", HG::Map, 20},
    {"¡Cambio de almas!", "Cada pocos segundos cambias de lugar con alguien", HG::Map, 18},
    {"¡Fiebre de azúcar!", "Primero vuelas, luego te da el bajón", HG::Map, 18},
    {"¡Compuerta abierta!", "Si el vacío te traga, sales por otro lado", HG::Map, 15},
    {"¡Marea de tiburones!", "Sal del agua antes de que te muerdan", HG::Map, 19},
    {"¡El tiempo se detiene!", "Las balas se congelan en el aire y luego siguen", HG::Map, 19},
    {"¡Lluvia de vacas!", "Caen del cielo y algunas dejan curación", HG::Map, 16},
    {"¡Paredes de cristal!", "Todas las balas atraviesan las paredes", HG::Map, 17},
    {"¡Acto de magia!", "Tu arma cambia sola. Al final te la devuelven", HG::Map, 18},
    {"¡Lluvia de flechas!", "Busca techo o levanta el escudo hacia arriba", HG::Map, 16},
    {"¡Tren fantasma!", "Atraviesa todo. Quítate de la vía", HG::Map, 15},
    {"¡Mutación!", "Unos crecen y pegan más, otros se encogen", HG::Map, 20},
    {"¡Medusas eléctricas!", "Suben flotando. No las toques", HG::Map, 18},
    {"¡Duelo de honor!", "De cerca pegas el doble, de lejos casi nada", HG::Map, 17},
};
static_assert(static_cast<int>(HazardKind::Count) - static_cast<int>(HazardKind::Favor) == kThemeCount && static_cast<int>(HazardKind::Count) <= 127);
static_assert(std::size(kHazards) == static_cast<size_t>(HazardKind::Count));
const HazardDef& Info(HazardKind kind) { return kHazards[std::clamp(static_cast<int>(kind), 0, static_cast<int>(HazardKind::Count) - 1)]; }
}  // namespace

HazardGroup HazardGroupOf(HazardKind kind) { return Info(kind).group; }
const char* HazardHint(HazardKind kind) { return Info(kind).hint; }
const char* HazardGroupName(HazardGroup g) { constexpr const char* names[] = {"Clima", "Buenos", "Malos", "De mapa"}; return names[static_cast<int>(g)]; }

const char* ModeName(GameMode mode) {
    constexpr const char* names[] = {"Chaos", "Deathmatch", "Equipos", "Gun Game", "1 contra 1", "2 contra 2", "Ranked Chaos", "Modo de prueba"};
    return names[std::clamp(static_cast<int>(mode), 0, 7)];
}

const char* HazardName(HazardKind kind) { return Info(kind).name; }

Stats Match::MovingStats(int slot) const {
    const Fighter& f = fighters[slot];
    Stats s = f.stats;
    if (f.adrenaline > 0) s.speed *= 1.3f;
    if (s.lowSpeed > 0) s.speed *= 1 + s.lowSpeed * std::clamp(1.25f * (1 - f.hp / std::max(1.0f, s.maxHp)), 0.0f, 1.0f);
    if (f.kind && Creature(f.kind).flies && !IsGiant(f.kind)) s.gravity = 0;
    if (f.going == S_Charge || f.going == S_Dive) s.speed = 3;
    if (!hazard.Active() || hazard.left <= 0) return s;
    const float w = world::MapWidth(map) * kTile, h = world::MapHeight(map) * kTile, past = hazard.total - hazard.left;
    switch (hazard.kind) {
        case HazardKind::LowGravity: s.gravity = .42f; break;
        case HazardKind::Lava: s.lavaY = h - h * .36f * std::min({1.0f, past / 7, hazard.left / 4}); break;
        case HazardKind::Tsunami: {
            const float at = past * kWaveSpeed - 60;
            s.waveDir = hazard.dir; s.waveX = hazard.dir > 0 ? at : w - at; s.waveTop = h * .38f;
            const Vector2 c = f.Center(); const float back = (s.waveX - c.x) * s.waveDir;
            // Whoever is caught travels with the water until a wall stops them.
            if (!f.kind && c.y > s.waveTop && back > 0 && back < kWaveWidth) { s.carry = {hazard.dir * (kWaveSpeed + 70 * (back / kWaveWidth)), c.y > s.waveTop + 60 ? -150.0f : -60.0f}; s.carryRate = 16; }
            break;
        }
        case HazardKind::ZeroGravity: s.gravity = 0; break;
        case HazardKind::Turbo: s.speed *= 1.55f; s.jump *= 1.08f; break;
        case HazardKind::HeavyGravity: if (s.gravity > 0) { s.gravity = 1.65f; s.jump *= 1.02f; } break;
        case HazardKind::Ice: s.grip = .07f; s.speed *= 1.12f; break;
        case HazardKind::Trampoline: if (!f.kind) s.springy = true; break;
        case HazardKind::Tiny: if (!f.kind) s.speed *= 1.1f; break;
        case HazardKind::DashFever: if (!f.kind) { s.dashCharges = std::max(1, s.dashCharges); s.dashCooldown = .06f; } break;
        case HazardKind::Wind: {
            if (IsBoss(f.kind)) break;
            const float gust = .6f + .4f * std::sin(past * 2.2f);
            const bool in = Roofed(f.Center());
            s.carry = {f.body.vel.x + hazard.dir * 190.0f * gust, f.body.vel.y}; s.carryRate = in ? .8f : f.body.onGround ? 2.2f : 4.2f;
            break;
        }
        case HazardKind::Blizzard: if (!f.kind) s.speed *= Roofed(f.Center()) ? .8f : .52f; break;
        case HazardKind::Tornado: {
            const Vector2 eye = TornadoAt(), c = f.Center(); const float dx = eye.x - c.x, away = std::fabs(dx);
            if (IsBoss(f.kind)) break;
            if (away < kTornadoRadius) {  // inside: up and around
                const float turn = std::sin(past * 5 + c.y * .02f);
                s.carry = {dx * 2.2f + turn * 260 + hazard.dir * 90, c.y > h * .2f ? -330.0f : 60.0f}; s.carryRate = 7;
            } else if (away < kTornadoRadius * 2.6f) { s.carry = {(dx > 0 ? 1 : -1) * 210.0f, f.body.vel.y}; s.carryRate = 5 * (1 - (away - kTornadoRadius) / (kTornadoRadius * 1.6f)); }
            break;
        }
        case HazardKind::BlackHole: {
            const Vector2 d = Vector2Subtract(hazard.at, f.Center()); const float far = Vector2Length(d);
            if (IsBoss(f.kind) || far > kHoleRadius || far < 1) break;
            const float t = 1 - far / kHoleRadius;
            s.carry = Vector2Scale(d, (90 + 330 * t) / far); s.carryRate = 1.2f + 7 * t * t;
            break;
        }
        default: MoveInMapEvent(f, s); break;
    }
    return s;
}

bool Match::InWave(Vector2 p) const {
    if (hazard.kind != HazardKind::Tsunami || !hazard.Active()) return false;
    const float at = (hazard.total - hazard.left) * kWaveSpeed - 60, x = hazard.dir > 0 ? at : world::MapWidth(map) * kTile - at, back = (x - p.x) * hazard.dir;
    return p.y > world::MapHeight(map) * kTile * .38f && back > 0 && back < kWaveWidth;
}

// It walks from one side to the other and comes back.
Vector2 Match::TornadoAt() const {
    const float w = world::MapWidth(map) * kTile, h = world::MapHeight(map) * kTile, room = w - 160;
    float at = std::fmod(std::max(0.0f, (hazard.dir > 0 ? hazard.at.x : w - hazard.at.x) - 80) + (hazard.total - hazard.left) * 135, room * 2);
    if (at > room) at = room * 2 - at;
    return {80 + (hazard.dir > 0 ? at : room - at), h - 32};
}

bool Match::Roofed(Vector2 p) const {
    const int x = static_cast<int>(p.x / kTile), y = static_cast<int>(p.y / kTile);
    for (int k = 1; k <= 12 && y - k > 0; ++k) if (world::IsSolid(map, x, y - k)) return true;
    return false;
}

bool Match::HeadShot(int slot, Vector2 p) const {
    if (hazard.kind != HazardKind::BigHeads || !hazard.Active()) return false;
    const Fighter& f = fighters[slot]; const float s = f.scale, feet = f.body.pos.y + kBodySize.y;
    if (IsGiant(f.kind)) return false;
    return std::fabs(p.x - f.Center().x) < 13 * s && p.y < feet - 10 * s && p.y > feet - 36 * s;
}

Vector2 Match::Middle() const {
    const float w = world::MapWidth(map) * kTile, h = world::MapHeight(map) * kTile;
    Vector2 best{w * .5f, h * .5f}; float distance = 1e18f;
    for (int n : nav.MainArea()) {
        const auto c = nav.Cell(n); const Vector2 p{c.x * kTile + 8, c.y * kTile + 8};
        if (!world::IsSolid(map, c.x, c.y + 1)) continue;
        const float d = Vector2DistanceSqr(p, {w * .5f, h * .5f});
        if (d < distance) { distance = d; best = p; }
    }
    return best;
}

void Match::SetPerk(int slot, Perk perk, int stacks) {
    if (perk >= P_COUNT) return;
    fighters[slot].perks[perk] = static_cast<uint8_t>(std::clamp<int>(stacks, 0, PerkInfo(perk).maxStacks));
    SetStats(slot);
}

void Match::SetWeapon(int slot, int hand, int weapon) {
    Fighter& f = fighters[slot];
    if (weapon < 0 && hand == 0) weapon = 0;  // nobody is left without a weapon
    f.weapons[hand] = static_cast<int16_t>(weapon);
    if (weapon < 0) { f.hand = 0; return; }
    f.ammo[hand] = static_cast<int16_t>(MagSize(f, weapon)); f.reserve[hand] = static_cast<int16_t>(f.ammo[hand] * 3);
    f.hand = static_cast<uint8_t>(hand); f.reloadTime = 0; f.burstLeft = 0; f.fireCooldown = std::max(f.fireCooldown, .15f);
}

void Match::DropAmmo(Vector2 at) {
    if (Crossfire()) return;
    if (drops.size() < 200) drops.push_back({nextId_++, -2, 0, 0, at, {rng.Signed() * 70, -140}, 0});
}

void Match::AddReserve(int slot, float mags) {
    Fighter& f = fighters[slot];
    for (int k = 0; k < 2; ++k) if (f.weapons[k] > 0) f.reserve[k] = static_cast<int16_t>(std::min(9999, f.reserve[k] + std::max(2, static_cast<int>(MagSize(f, f.weapons[k]) * mags))));
}

// Only the solid blocks break: platforms always hold, and what broke grows back,
// so there is always somewhere to stand.
int Match::Dig(Vector2 at, float radius) {
    const int w = world::MapWidth(map), h = world::MapHeight(map);
    const int cx = static_cast<int>(std::floor(at.x / kTile)), cy = static_cast<int>(std::floor(at.y / kTile));
    uint32_t mask = 0; int count = 0;
    for (int dy = -2; dy <= 2; ++dy) for (int dx = -2; dx <= 2; ++dx) {
        const int x = cx + dx, y = cy + dy;
        if (x < 2 || y < 2 || x >= w - 2 || y >= h - 2) continue;  // the arena keeps its frame
        const char t = map.rows[y][x];
        if (t != '#') continue;
        const Vector2 near{std::clamp(at.x, x * kTile, x * kTile + kTile), std::clamp(at.y, y * kTile, y * kTile + kTile)};
        if (Vector2Distance(near, at) > radius * .62f) continue;
        if (map.rows[y - 1][x] == 'J') continue;
        const bool chest = std::any_of(chests.begin(), chests.end(), [&](const Chest& c) { return !c.open && static_cast<int>(std::floor(c.pos.y / kTile)) + 1 == y && std::fabs(c.pos.x - (x * kTile + 8)) < 14; });
        if (chest) continue;
        mask |= 1u << ((dy + 2) * 5 + dx + 2); ++count;
    }
    if (!mask) return 0;
    const Vector2 middle{cx * kTile + 8, cy * kTile + 8};
    BreakTiles(middle, mask);
    Emit(EventType::Dig, 0, 0, middle, {}, static_cast<float>(count), 0, static_cast<uint16_t>(mask & 0xffff));
    events.back().extra = static_cast<uint16_t>(mask >> 16);
    holes_.push_back({middle, mask, 9});
    return count;
}

void Match::StepHoles(float dt) {
    for (size_t i = 0; i < holes_.size();) {
        Hole& hole = holes_[i];
        if ((hole.left -= dt) > 0) { ++i; continue; }
        // Never on top of somebody, nor of something on the ground.
        uint32_t free = 0;
        for (int k = 0; k < 25; ++k) if ((hole.mask >> k) & 1u) {
            const Vector2 c{hole.at.x + (k % 5 - 2) * kTile, hole.at.y + (k / 5 - 2) * kTile};
            const bool busy = std::any_of(fighters.begin(), fighters.end(), [&](const Fighter& f) { return f.active && f.alive && !IsGiant(f.kind) && std::fabs(f.Heart().x - c.x) < 22 + 6 * f.scale && std::fabs(f.Heart().y - c.y) < 26 + 10 * f.scale; })
                || std::any_of(drops.begin(), drops.end(), [&](const Drop& d) { return Vector2Distance(d.pos, c) < 16; }) || std::any_of(chests.begin(), chests.end(), [&](const Chest& d) { return Vector2Distance(d.pos, c) < 18; });
            if (!busy) free |= 1u << k;
        }
        if (free) {
            BreakTiles(hole.at, free, true); hole.mask &= ~free;
            Emit(EventType::Dig, 1, 0, hole.at, {}, 0, 0, static_cast<uint16_t>(free & 0xffff)); events.back().extra = static_cast<uint16_t>(free >> 16);
        }
        if (hole.mask) { hole.left = 1; ++i; } else { hole = holes_.back(); holes_.pop_back(); }
    }
}

void Match::BreakTiles(Vector2 at, uint32_t mask, bool back) {
    const int w = world::MapWidth(map), h = world::MapHeight(map);
    const int cx = static_cast<int>(std::floor(at.x / kTile)), cy = static_cast<int>(std::floor(at.y / kTile));
    for (int k = 0; k < 25; ++k) {
        const int x = cx + k % 5 - 2, y = cy + k / 5 - 2;
        if (((mask >> k) & 1u) && x > 0 && y > 0 && x < w - 1 && y < h - 1) map.rows[y][x] = back ? '#' : '.';
    }
    if (navOld_ <= 0) navOld_ = 1.2f;
}

void Match::Beam(int slot, Vector2 dir, float length, float damage, float width, int weapon, const Vector2* origin) {
    const Fighter& f = fighters[slot];
    const Vector2 from = origin ? *origin : IsBoss(f.kind) ? f.Heart() : f.Center();
    // The one of a weapon stops at a wall; the one of a power or a boss does not.
    if (weapon >= 0 && !f.stats.ghostShot) for (float d = 0; d < length; d += 5) if (world::CircleHitsSolid(map, Vector2Add(from, Vector2Scale(dir, d)), 1.5f)) {
        length = d;
        if (Weapon(weapon).flags & WF_Dig) Dig(Vector2Add(from, Vector2Scale(dir, d + 8)), 14);
        break;
    }
    Vector2 to = Vector2Add(from, Vector2Scale(dir, length));
    if (weapon >= 0 && Weapon(weapon).pierce == 0) {  // up to the first one it meets
        float first = length;
        for (int i = 0; i < kMaxFighters; ++i) {
            const Fighter& o = fighters[i];
            if (!o.active || !o.alive || !Foes(slot, i)) continue;
            const Vector2 d = Vector2Subtract(o.Heart(), from); const float along = Vector2DotProduct(d, dir);
            if (along > 0 && along < first && std::fabs(d.x * dir.y - d.y * dir.x) < width + 7 * o.scale) first = along;
        }
        length = std::min(length, first + 4); to = Vector2Add(from, Vector2Scale(dir, length));
    }
    Emit(EventType::Beam, slot, weapon < 0 ? 255 : weapon, from, to, width);
    if (weapon < 0 && (f.stats.dig || f.kind == K_Titan || f.kind == K_Colossus || f.kind == K_Robot || f.kind == K_Sun)) for (float d = 24; d < length; d += 22) Dig(Vector2Add(from, Vector2Scale(dir, d)), width + 3);
    const Stats s = f.stats;
    for (int i = 0; i < kMaxFighters; ++i) {
        Fighter& o = fighters[i];
        if (!o.active || !o.alive || !Foes(slot, i)) continue;
        const Vector2 c = o.Heart(), d = Vector2Subtract(c, from);
        const float along = Vector2DotProduct(d, dir), side = std::fabs(d.x * dir.y - d.y * dir.x);
        const float body = o.kind == K_Dragon ? 0 : 7 * o.scale * std::max(1.0f, o.wide * .8f);
        bool hit = along >= 0 && along <= length + body && side <= width + body;
        if (o.kind == K_Dragon) for (float d2 = 0; d2 < length && !hit; d2 += 14) hit = Touches(i, Vector2Add(from, Vector2Scale(dir, d2)), width);
        if (!hit) continue;
        if (Blocks(o, Vector2Subtract(o.Center(), Vector2Scale(dir, 14)), width)) {
            if (o.going != S_Guard) o.shield -= damage * o.stats.blockCost * (1 + s.breaker);
            o.shieldQuiet = 0; Emit(EventType::Block, i, slot, o.Center());
            React(i, When::Block, o.Center(), slot);
            continue;
        }
        Hurt(i, damage, slot, from, weapon < 0 ? 140.0f : Weapon(weapon).knock, weapon);
        if (weapon >= 0 && o.alive) {
            const WeaponDef& def = Weapon(weapon);
            if (rng.Chance(def.elementChance)) ApplyElement(i, (def.flags & WF_Random) ? static_cast<Element>(rng.Range(1, 4)) : def.element, slot, damage);
        }
        if (rng.Chance(s.fire)) ApplyElement(i, Element::Fire, slot, damage);
        if (rng.Chance(s.ice)) ApplyElement(i, Element::Ice, slot, damage);
        if (rng.Chance(s.shock)) ApplyElement(i, Element::Shock, slot, damage);
        if (rng.Chance(s.poison)) ApplyElement(i, Element::Poison, slot, damage);
    }
}

void Match::StartHazard(HazardKind kind, float warn) {
    if (kind == HazardKind::None || kind >= HazardKind::Count) return;
    const float w = world::MapWidth(map) * kTile;
    hazard = {}; hazard.kind = kind; hazard.warn = std::max(.01f, warn);
    hazard.total = hazard.left = kind == HazardKind::Tsunami ? (w + kWaveWidth + 60) / kWaveSpeed : Info(kind).length;
    hazard.dir = rng.Chance(.5f) ? 1 : -1; hazardTick_ = 0; lastHazard_ = static_cast<int>(kind);
    if (kind == HazardKind::HotPotato || kind == HazardKind::Bounty) {
        std::vector<int> people;
        for (int i = 0; i < kContestants; ++i) if (fighters[i].active && fighters[i].alive) people.push_back(i);
        if (!people.empty()) {
            hazard.who = people[static_cast<size_t>(rng.Range(0, static_cast<int>(people.size()) - 1))];
            if (kind == HazardKind::Bounty) for (int i : people) if (fighters[i].kills > fighters[hazard.who].kills) hazard.who = i;
        }
        potato_ = 0;
    }
    if (kind == HazardKind::Airstrike) hazard.at = {zone.center.x, 0};
    if (kind == HazardKind::Tornado) hazard.at = {80 + rng.Unit() * (w - 160), 0};
    if (kind == HazardKind::BlackHole) { hazard.at = IsChaos(config.mode) ? zone.center : Middle(); hazard.at.y = std::clamp(hazard.at.y - 60, 120.0f, world::MapHeight(map) * kTile - 120); }
    GiveBack();
    if (IsMapEvent(kind)) StartMapEvent();
    Emit(EventType::Hazard, static_cast<int>(kind), hazard.who < 0 ? 255 : hazard.who, hazard.at, {}, warn);
}

void Match::StepHazard(float dt) {
    for (size_t i = 0; i < meteors_.size();) {
        if ((meteors_[i].time -= dt) > 0) { ++i; continue; }
        const Rock rock = meteors_[i]; meteors_.erase(meteors_.begin() + static_cast<std::ptrdiff_t>(i));
        const bool mine = rock.owner < 0 || !fighters[rock.owner].alive;
        const int owner = mine ? -1 : rock.owner;
        if (rock.bolt) Explode({rock.at.x, rock.at.y - 6}, 46, rock.owner < 0 ? 42.0f : rock.damage, owner, 190, -1);
        else if (rock.look == 0) Explode({rock.at.x, rock.at.y - 5}, 60, 44, owner, 300, -1, WF_Dig);
        else if (rock.look == 5) Explode({rock.at.x, rock.at.y - 5}, rock.radius, rock.damage, owner, 320, -1, WF_Dig);
        else if (rock.look == 10) {  // a cow; now and then it brings something for the wounds
            Explode({rock.at.x, rock.at.y - 5}, rock.radius, rock.damage, owner, 420, -1);
            if (rng.Chance(.4f)) { if (rng.Chance(.5f)) drops.push_back({nextId_++, -1, 0, 0, {rock.at.x, rock.at.y - 14}, {rng.Signed() * 60, -150}, 0}); else DropItem({rock.at.x, rock.at.y - 14}, RollItem(0)); }
        } else if (rock.look == 6) { const Vector2 sky{rock.at.x, rock.at.y - 420}; Emit(EventType::Beam, 255, 0, sky, rock.at, 10); for (int i = 0; i < kContestants; ++i) { Fighter& f = fighters[i]; if (f.active && f.alive && std::fabs(f.Center().x - rock.at.x) < 17 && f.Center().y < rock.at.y + 10 && f.Center().y > sky.y) Hurt(i, rock.damage, -1, sky, 60, -1); } }
        else {  // from the ground up: spikes, tentacles, geysers, or the end of a pull
            if (rock.look < 0) Emit(EventType::Blast, owner < 0 ? 255 : owner, 0, rock.at, {}, rock.radius);
            for (int i = 0; i < kContestants; ++i) {
                Fighter& f = fighters[i];
                if (!f.active || !f.alive) continue;
                const Vector2 d = Vector2Subtract(f.Center(), rock.at);
                const float height = rock.look == 8 ? 130.0f : rock.look == 9 ? 150.0f : rock.look == 7 ? 62.0f : rock.look == 4 ? 150.0f : rock.look == 3 ? 78.0f : rock.look == 2 ? 34.0f : rock.radius;
                const bool inside = rock.look < 0 ? Vector2Length(d) < rock.radius : std::fabs(d.x) < rock.radius * .6f && d.y < 12 && d.y > -height;
                if (!inside) continue;
                Push(i, {d.x * 2, rock.look == 4 || rock.look == 9 ? -520.0f : -260.0f});
                Hurt(i, rock.damage, owner, rock.at, 0, -1);
                if (rock.look == 8 && f.alive) { f.burn = std::max(f.burn, 2.2f); f.burnOwner = -1; }
            }
            if (rock.look == 9) for (int k = -1; k <= 1; ++k) Dig({rock.at.x + k * 22.0f, rock.at.y + 8}, 20);
        }
    }
    if (hazard.kind == HazardKind::None) {
        if (!IsChaos(config.mode) || (nextHazard_ -= dt) > 0) return;
        nextHazard_ = 15 + rng.Unit() * 9;
        std::vector<int> options;  // the ones that have not happened yet, then all of them again
        for (int k = 1; k < static_cast<int>(HazardKind::Favor); ++k) if (std::find(pastHazards_.begin(), pastHazards_.end(), k) == pastHazards_.end()) options.push_back(k);
        if (zone.phase >= 2 && options.size() > 1) options.erase(std::remove(options.begin(), options.end(), static_cast<int>(HazardKind::ChestFever)), options.end());  // enough loot by then
        // Good and bad ones take turns, more or less.
        int kind = options[rng.Range(0, static_cast<int>(options.size()) - 1)];
        for (int t = 0; t < 3 && !pastHazards_.empty() && HazardGroupOf(static_cast<HazardKind>(kind)) == HazardGroupOf(static_cast<HazardKind>(pastHazards_.back())); ++t) kind = options[rng.Range(0, static_cast<int>(options.size()) - 1)];
        if (InPlay() < 6 && (kind == static_cast<int>(HazardKind::Bounty) || kind == static_cast<int>(HazardKind::Invasion))) kind = static_cast<int>(HazardKind::DoubleDamage);
        if (--mapEventIn_ < 0) { mapEventIn_ = 3; kind = static_cast<int>(MapEvent(theme)); }  // the second of the match is the one of the arena, and then one of every four
        if (pastHazards_.size() > 24) pastHazards_.erase(pastHazards_.begin());
        pastHazards_.push_back(kind);
        StartHazard(static_cast<HazardKind>(kind));
        return;
    }
    if (hazard.warn > 0) { hazard.warn -= dt; return; }
    hazard.left -= dt; hazardTick_ -= dt;
    std::vector<int> people;
    for (int i = 0; i < kContestants; ++i) if (fighters[i].active && fighters[i].alive) people.push_back(i);
    if (IsMapEvent(hazard.kind) && hazard.left > 0) StepMapEvent(people, dt);
    const float w = world::MapWidth(map) * kTile;
    // First floor under the open sky of that column.
    auto ground = [&](float x) {
        const int tx = std::clamp(static_cast<int>(x / kTile), 2, world::MapWidth(map) - 3), h = world::MapHeight(map);
        auto floor = [&](int y) { return !world::IsSolid(map, tx, y - 1) && (world::IsSolid(map, tx, y) || world::IsPlatform(map, tx, y)); };
        int y = 2; while (y < h - 1 && !floor(y)) ++y;
        // Under a roof there is no sky: any deck will do.
        if (world::IsSolid(map, tx, 1)) { const int first = y; y = rng.Range(2, h - 2); while (y > first && !floor(y)) --y; y = std::max(y, first); }
        return Vector2{tx * kTile + 8, y * kTile};
    };
    if (hazardTick_ <= 0) switch (hazard.kind) {
        case HazardKind::Storm:
        case HazardKind::Meteors: {
            // Most of them fall near somebody, on the floor or platform of that height.
            const bool bolt = hazard.kind == HazardKind::Storm;
            const float crowd = 12 / std::clamp(static_cast<float>(people.size()), 12.0f, 48.0f);
            hazardTick_ = (bolt ? .3f : .22f) * crowd;
            Vector2 at = ground(std::clamp(rng.Unit() * w, 40.0f, w - 40));
            if (!people.empty() && rng.Chance(.75f)) {
                const Vector2 c = fighters[people[rng.Range(0, static_cast<int>(people.size()) - 1)]].Center();
                const int tx = std::clamp(static_cast<int>((c.x + rng.Signed() * 170) / kTile), 2, world::MapWidth(map) - 3), rows = world::MapHeight(map);
                for (int y = std::max(1, static_cast<int>(c.y / kTile) - 3), k = 0; y < rows && k < 16; ++y, ++k)
                    if (!world::IsSolid(map, tx, y - 1) && (world::IsSolid(map, tx, y) || world::IsPlatform(map, tx, y))) { at = {tx * kTile + 8.0f, y * static_cast<float>(kTile)}; break; }
            }
            const float wait = bolt ? .95f : 1.15f;
            meteors_.push_back({at, wait, bolt}); Emit(EventType::Meteor, 0, bolt ? 1 : 0, at, {}, wait);
            break;
        }
        case HazardKind::Tsunami:
            hazardTick_ = .4f;
            for (int i : people) if (InWave(fighters[i].Center())) Hurt(i, 5, -1, fighters[i].Center(), 0, -1);
            break;
        case HazardKind::Tornado: {
            hazardTick_ = .4f;
            const Vector2 eye = TornadoAt();
            for (int i : people) if (std::fabs(fighters[i].Center().x - eye.x) < kTornadoRadius) Hurt(i, 5, -1, fighters[i].Center(), 0, -1);
            for (int k = 0; k < 2; ++k) Dig({eye.x + rng.Signed() * 60, eye.y * (.25f + .75f * rng.Unit())}, 13);
            break;
        }
        case HazardKind::BlackHole:
            hazardTick_ = .3f;
            for (int i : people) if (Vector2Distance(fighters[i].Center(), hazard.at) < 40) Hurt(i, 11, -1, fighters[i].Center(), 0, -1);
            Dig(Vector2Add(hazard.at, {rng.Signed() * 90, rng.Signed() * 90}), 16);
            break;
        case HazardKind::Quake:
            hazardTick_ = .42f;
            for (int k = 0; k < 4 && !people.empty(); ++k) { const Vector2 c = fighters[people[rng.Range(0, static_cast<int>(people.size()) - 1)]].Center(); Dig({c.x + rng.Signed() * 110, c.y + 14 + rng.Unit() * 30}, 12); }
            break;
        case HazardKind::Loot:
            hazardTick_ = 100;
            for (int k = 0; k < 9; ++k) {
                const Vector2 at = ground(40 + rng.Unit() * (w - 80));
                Vector2 sky{at.x, at.y - 12};
                while (sky.y > std::max(40.0f, at.y - 200) && !world::IsSolid(map, static_cast<int>(sky.x / kTile), static_cast<int>((sky.y - 14) / kTile))) sky.y -= 8;
                if (k < 5) { const int weapon = RollWeapon(Rarity::Epic, 1); DropWeapon(sky, weapon, Weapon(weapon).mag); drops.back().vel = {}; } else DropAmmo(sky);
            }
            break;
        case HazardKind::AcidRain:
            hazardTick_ = .5f;
            for (int i : people) if (!Roofed(fighters[i].Center())) Hurt(i, 4.5f, -1, fighters[i].Center(), 0, -1);
            break;
        case HazardKind::HeatWave:
            hazardTick_ = .5f;
            for (int i : people) {
                Fighter& f = fighters[i];
                if (std::fabs(f.body.vel.x) + std::fabs(f.body.vel.y) < 25 && !f.sweating) f.sweating = true;
                else if (std::fabs(f.body.vel.x) + std::fabs(f.body.vel.y) < 25) { Hurt(i, 7, -1, f.Center(), 0, -1); if (f.alive) { f.burn = std::max(f.burn, .6f); f.burnOwner = -1; } }
                else f.sweating = false;
            }
            break;
        case HazardKind::Wind:
            hazardTick_ = .05f;
            for (Shot& p : shots) if (!p.stuck) p.vel.x += hazard.dir * 9.0f;
            break;
        case HazardKind::Geysers:
        case HazardKind::Airstrike:
        case HazardKind::SkyLasers: {
            if (people.empty()) break;
            const float crowd = 12 / std::clamp(static_cast<float>(people.size()), 12.0f, 48.0f);
            const Vector2 c = fighters[people[rng.Range(0, static_cast<int>(people.size()) - 1)]].Center();
            auto below = [&](float x) {
                const int tx = std::clamp(static_cast<int>(x / kTile), 2, world::MapWidth(map) - 3), rows = world::MapHeight(map); int y = std::clamp(static_cast<int>(c.y / kTile) - 2, 1, rows - 2);
                for (int k = 0; k < 16 && y < rows - 1 && (world::IsSolid(map, tx, y - 1) || (!world::IsSolid(map, tx, y) && !world::IsPlatform(map, tx, y))); ++k) ++y;
                return Vector2{tx * kTile + 8, y * kTile};
            };
            if (hazard.kind == HazardKind::Geysers) {
                hazardTick_ = .3f * crowd;
                const Vector2 at = below(c.x + rng.Signed() * 150);
                meteors_.push_back({at, 1.0f, false, -1, 4, 26, 18}); Emit(EventType::Meteor, 0, 4, at, {}, 1.0f);
            } else if (hazard.kind == HazardKind::Airstrike) {  // a line of bombs over somebody
                hazardTick_ = 1.5f * crowd;
                for (int k = 0; k < 7; ++k) {
                    const Vector2 at = below(c.x + (k - 3) * 48.0f * hazard.dir); const float wait = 1.0f + k * .13f;
                    meteors_.push_back({at, wait, false, -1, 5, 52, 36}); Emit(EventType::Meteor, 0, 5, at, {}, wait);
                }
            } else {
                hazardTick_ = .55f * crowd;
                const Vector2 at = below(c.x + rng.Signed() * 110 + fighters[people.front()].body.vel.x * .2f);
                meteors_.push_back({at, 1.1f, false, -1, 6, 24, 40}); Emit(EventType::Meteor, 0, 6, at, {}, 1.1f);
            }
            break;
        }
        case HazardKind::HealRain:
            hazardTick_ = .5f;
            for (int i : people) Heal(i, 5);
            break;
        case HazardKind::ChestFever:
            hazardTick_ = 100; CloseChests(); Tell(News::ChestsBack, -1);
            break;
        case HazardKind::PowerRain:
            hazardTick_ = 100;
            for (int i : people) { const int p = RollPerk(i, 1); if (p < P_COUNT) GivePerk(i, static_cast<Perk>(p)); }
            break;
        case HazardKind::Pinata: {
            hazardTick_ = .16f;
            if (people.empty()) break;
            const Vector2 c = fighters[people[rng.Range(0, static_cast<int>(people.size()) - 1)]].Center();
            Vector2 sky{std::clamp(c.x + rng.Signed() * 150, 40.0f, w - 40), c.y};
            while (sky.y > std::max(40.0f, c.y - 130) && !world::IsSolid(map, static_cast<int>(sky.x / kTile), static_cast<int>((sky.y - 14) / kTile))) sky.y -= 8;
            DropItem(sky, RollItem(1)); drops.back().vel = {};
            break;
        }
        case HazardKind::Invasion:
        case HazardKind::Graveyard: {
            const bool bones = hazard.kind == HazardKind::Graveyard;
            hazardTick_ = bones ? 1.0f : .5f;
            if (std::count_if(fighters.begin() + kContestants, fighters.end(), [](const Fighter& f) { return f.active && f.alive && !IsBoss(f.kind); }) >= 8) break;
            const auto& area = nav.MainArea();
            for (int t = 0; t < 20 && !area.empty(); ++t) {
                const auto cell = nav.Cell(area[rng.Range(0, static_cast<int>(area.size()) - 1)]); const Vector2 p{cell.x * kTile + 8, cell.y * kTile + 8};
                const int close = NearestEnemy(p, kContestants, 260, false);
                if (Vector2Distance(p, zone.center) > zone.radius || close < 0 || Vector2Distance(fighters[close].Center(), p) < 90) continue;
                Spawn(bones ? K_Skeleton : K_Guard, p); break;
            }
            break;
        }
        case HazardKind::HotPotato: {
            hazardTick_ = 0;
            if (hazard.who < 0 || !fighters[hazard.who].alive) {
                if (people.empty()) break;
                hazard.who = people[rng.Range(0, static_cast<int>(people.size()) - 1)]; potato_ = 0;
            }
            Fighter& f = fighters[hazard.who];
            hazard.at = f.Center();
            potato_ += dt;
            if (potato_ > .5f) for (int i : people) if (i != hazard.who && Vector2Distance(fighters[i].Center(), f.Center()) < 26) { hazard.who = i; potato_ = 0; Emit(EventType::Hazard, static_cast<int>(hazard.kind), i, fighters[i].Center(), {}, 0); break; }
            break;
        }
        case HazardKind::Bounty:
            hazardTick_ = 0;
            if (hazard.who >= 0 && fighters[hazard.who].alive) hazard.at = fighters[hazard.who].Center(); else hazard.left = 0;
            break;
        default: hazardTick_ = 1; break;
    }
    if (hazard.left <= 0) {
        const Hazard last = hazard; hazard = {}; GiveBack();
        if (last.kind == HazardKind::BlackHole) Explode(last.at, 170, 40, -1, 520, -1, WF_Dig);  // what it swallowed comes out
        if (last.kind == HazardKind::HotPotato && last.who >= 0) {
            Explode(last.at, 95, 70, -1, 420, -1, WF_Dig);
            if (fighters[last.who].alive) Hurt(last.who, 90, -1, last.at, 0, -1);
        }
        if (last.kind == HazardKind::Bounty && last.who >= 0 && fighters[last.who].alive) MakeOffer(last.who, 3, Rarity::Rare);  // survived
    }
}

void Match::StepRules(float dt) {
    const bool chaos = IsChaos(config.mode);
    if (TimeLimit() > 0 && time >= TimeLimit()) { Finish(Leader()); return; }
    StepHoles(dt);
    // The paths after something breaks are worked out aside, so that the match
    // does not stop for a moment; they arrive always at the same instant.
    if (navNew_.valid()) { if ((navWait_ -= dt) <= 0) { nav = std::move(*navNew_.get()); navNew_ = {}; brain_->Replan(); } }
    else if (navOld_ > 0 && (navOld_ -= dt) <= 0) {
        navWait_ = .6f;
        navNew_ = std::async(std::launch::async, [copy = map] { auto fresh = std::make_shared<NavGraph>(); fresh->Build(copy); return fresh; }).share();
    }
    if (chaos) {
        const int before = zone.phase;
        StepZone(dt);
        // Reinforcements while the arena is still large.
        if (zone.phase != before && (zone.phase == 2 || zone.phase == 3)) {
            const auto& area = nav.MainArea();
            // The ones the storm left behind make room for others.
            for (int i = kContestants; i < kMaxFighters; ++i) { const Fighter& f = fighters[static_cast<size_t>(i)]; if (f.active && f.alive && IsBoss(f.kind) && !IsGiant(f.kind) && Vector2Distance(f.nest, zone.center) > zone.radius + 200) Remove(i); }
            for (int t = 0; t < 30 && Bosses() < MostBosses() - 1 && !area.empty(); ++t) {
                const auto c = nav.Cell(area[rng.Range(0, static_cast<int>(area.size()) - 1)]); const Vector2 p{c.x * kTile + 8, c.y * kTile + 8};
                const bool alone = std::none_of(fighters.begin() + kContestants, fighters.end(), [&](const Fighter& f) { return f.active && f.alive && IsBoss(f.kind) && !IsGiant(f.kind) && Vector2Distance(f.nest, p) < 560; });
                if (alone && Vector2Distance(p, zone.center) < zone.radius * .8f) { Spawn(rng.Range(K_Brute, K_Colossus - 1), p); break; }
            }
        }
        if ((creatureT_ -= dt) <= 0) {
            creatureT_ = 12;
            int guards = 0; for (const Fighter& f : fighters) guards += f.active && f.kind == K_Guard;
            const auto& area = nav.MainArea();
            for (int t = 0; t < 30 && guards < 3 && zone.phase < 4 && !area.empty(); ++t) {
                const auto c = nav.Cell(area[rng.Range(0, static_cast<int>(area.size()) - 1)]); const Vector2 p{c.x * kTile + 8, c.y * kTile + 8};
                if (Vector2Distance(p, zone.center) < zone.radius * .9f && NearestEnemy(p, kContestants, 260, false) < 0) { Spawn(K_Guard, p); break; }
            }
        }
    }
    StepHazard(dt);
}

}  // namespace ac::royale
