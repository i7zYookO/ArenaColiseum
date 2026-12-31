// What makes the arena dangerous by itself: creatures and bosses, events of the
// map, blocks that break, and the rules that differ between modes.
#include "royale/Match.h"

#include "core/Config.h"
#include "raymath.h"
#include "world/Collision.h"

#include <algorithm>
#include <cmath>

namespace ac::royale {
namespace {
constexpr float kTile = static_cast<float>(cfg::TILE);
constexpr CreatureDef kCreatures[K_COUNT] = {
    {"", 0, 1, 1, 1, 0, Rarity::Common},
    {"Guardia", 80, 1, .55f, .8f, 0, Rarity::Common},
    {"El Bruto", 420, 1.7f, .8f, .72f, 1, Rarity::Rare},
    {"Reina de Plasma", 620, 1.9f, .8f, .8f, 2, Rarity::Epic},
    {"Titán del Caos", 1000, 2.4f, .8f, .6f, 3, Rarity::Legendary},
};
enum Special { S_Ring, S_Stomp, S_Summon, S_Laser };
}  // namespace

const CreatureDef& Creature(int kind) { return kCreatures[std::clamp(kind, 0, K_COUNT - 1)]; }

const char* ModeName(GameMode mode) {
    constexpr const char* names[] = {"Chaos", "Deathmatch", "Gun Game", "Modo de prueba"};
    return names[std::clamp(static_cast<int>(mode), 0, 3)];
}

const char* HazardName(HazardKind kind) {
    constexpr const char* names[] = {"", "¡Lluvia de meteoritos!", "¡Sube la lava!", "¡Tsunami!", "¡Gravedad baja!", "¡Lluvia de botín!", "¡Terremoto!"};
    return names[std::clamp(static_cast<int>(kind), 0, 6)];
}

Stats Match::MovingStats(int slot) const {
    const Fighter& f = fighters[slot];
    Stats s = f.stats;
    if (f.adrenaline > 0) s.speed *= 1.3f;
    if (!hazard.Active() || hazard.left <= 0) return s;
    const float w = world::MapWidth(map) * kTile, h = world::MapHeight(map) * kTile, past = hazard.total - hazard.left;
    switch (hazard.kind) {
        case HazardKind::LowGravity: s.gravity = .42f; break;
        case HazardKind::Lava: s.lavaY = h - h * .36f * std::min({1.0f, past / 7, hazard.left / 4}); break;
        case HazardKind::Tsunami: {
            const float at = past / hazard.total * (w + 260) - 130;
            s.waveDir = hazard.dir; s.waveX = hazard.dir > 0 ? at : w - at; s.waveTop = h * .42f;
            break;
        }
        default: break;
    }
    return s;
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

void Match::MakeCreature(Fighter& f, int kind) {
    const CreatureDef& c = Creature(kind);
    f.kind = static_cast<uint8_t>(kind); f.name = c.name; f.scale = c.scale; f.outfit = Outfit::Set(kFirstCreatureLook + c.look);
    constexpr uint8_t colors[K_COUNT] = {0, 5, 1, 4, 6};
    f.color = colors[kind];
    f.stats = Stats{}; f.stats.maxHp = c.hp; f.stats.damage = c.damage; f.stats.speed = c.speed; f.stats.critChance = 0;
    f.stats.shieldMax = 0; f.shield = 0;
    if (kind >= K_Brute) { f.stats.jumps = 2; f.stats.jump = 1.1f; }
}

int Match::Spawn(int kind, Vector2 at) {
    const int first = kind ? kContestants : 0, last = kind ? kMaxFighters : kContestants;
    int slot = -1;
    for (int i = first; i < last && slot < 0; ++i) if (!fighters[i].active) slot = i;
    if (slot < 0) return -1;
    Fighter& f = fighters[slot];
    const uint8_t epoch = f.epoch; f = Fighter{}; f.epoch = static_cast<uint8_t>(epoch + 1);
    f.active = f.alive = true;
    if (kind) MakeCreature(f, kind);
    else {
        f.name = "Bot " + std::to_string(slot);
        f.outfit = RandomOutfit(rng); f.color = static_cast<uint8_t>(rng.Range(0, kColorCount - 1));
        f.stats = ComputeStats(f.perks); f.shield = f.stats.shieldMax;
    }
    constexpr int8_t arms[K_COUNT][3] = {{0, 0, 0}, {1, 7, 19}, {20, 21, 31}, {45, 46, 18}, {33, 36, 24}};
    f.weapons = {arms[kind][rng.Range(0, 2)], -1};
    f.ammo[0] = static_cast<int16_t>(MagSize(f, f.weapons[0]));
    f.hp = f.stats.maxHp; f.invulnerable = 1; f.special = 3; f.home = at;
    f.body.pos = {at.x - kBodySize.x * .5f, at.y + 8 - kBodySize.y};
    f.aim = {at.x + 40, at.y};
    Emit(EventType::Respawn, slot, 0, f.Center());
    return slot;
}

void Match::Remove(int slot) {
    if (slot > 0) fighters[slot].active = fighters[slot].alive = false;
}

void Match::SetPerk(int slot, Perk perk, int stacks) {
    if (perk >= P_COUNT) return;
    fighters[slot].perks[perk] = static_cast<uint8_t>(std::clamp<int>(stacks, 0, PerkInfo(perk).maxStacks));
    SetStats(slot);
}

void Match::SetWeapon(int slot, int hand, int weapon) {
    Fighter& f = fighters[slot];
    if (weapon < 0 && hand == 0) weapon = 0;  // nobody is left without a weapon
    f.weapons[hand] = static_cast<int8_t>(weapon);
    if (weapon < 0) { f.hand = 0; return; }
    f.ammo[hand] = static_cast<int16_t>(MagSize(f, weapon)); f.reserve[hand] = static_cast<int16_t>(f.ammo[hand] * 3);
    f.hand = static_cast<uint8_t>(hand); f.reloadTime = 0; f.burstLeft = 0; f.fireCooldown = std::max(f.fireCooldown, .15f);
}

void Match::DropAmmo(Vector2 at) {
    if (config.mode == GameMode::Deathmatch || config.mode == GameMode::GunGame) return;
    if (drops.size() < 40) drops.push_back({nextId_++, -2, 0, 0, at, {rng.Signed() * 70, -140}, 0});
}

void Match::AddReserve(int slot, float mags) {
    Fighter& f = fighters[slot];
    for (int k = 0; k < 2; ++k) if (f.weapons[k] > 0) f.reserve[k] = static_cast<int16_t>(std::min(9999, f.reserve[k] + std::max(2, static_cast<int>(MagSize(f, f.weapons[k]) * mags))));
}

// The harder the enemy, the better what it leaves.
void Match::Loot(int slot, int killer) {
    const Fighter& f = fighters[slot];
    const Vector2 at = f.Center();
    const int kind = f.kind;
    if (kind == K_Guard) {
        DropAmmo(at);
        if (rng.Chance(.4f)) drops.push_back({nextId_++, -1, 0, 0, at, {rng.Signed() * 60, -140}, 0});
        if (rng.Chance(.35f)) { const int w = RollWeapon(Rarity::Common, 0); DropWeapon(at, w, Weapon(w).mag); }
        if (killer >= 0 && rng.Chance(.6f)) MakeOffer(killer, 0);
        return;
    }
    const int rank = kind - K_Brute;  // 0, 1, 2
    for (int i = 0; i < 1 + rank; ++i) { const int w = RollWeapon(static_cast<Rarity>(std::min(4, 2 + rank)), 2 + rank); DropWeapon({at.x + rng.Signed() * 14, at.y - 6}, w, Weapon(w).mag); }
    for (int i = 0; i < 2 + rank; ++i) DropAmmo(at);
    for (int i = 0; i < 2; ++i) drops.push_back({nextId_++, -1, 0, 0, at, {rng.Signed() * 90, -170}, 0});
    if (killer >= 0) {
        for (int i = 0; i < 2 + rank; ++i) MakeOffer(killer, 2 + rank * 2);
        Fighter& k = fighters[killer]; k.shield = k.stats.shieldMax; k.shieldBroken = 0;
    }
}

int Match::Dig(Vector2 at, float radius) {
    const int w = world::MapWidth(map), h = world::MapHeight(map);
    const int cx = static_cast<int>(std::floor(at.x / kTile)), cy = static_cast<int>(std::floor(at.y / kTile));
    uint32_t mask = 0; int count = 0;
    for (int dy = -2; dy <= 2; ++dy) for (int dx = -2; dx <= 2; ++dx) {
        const int x = cx + dx, y = cy + dy;
        if (x < 2 || y < 2 || x >= w - 2 || y >= h - 2) continue;  // the arena keeps its frame
        const char t = map.rows[y][x];
        if (t != '#' && t != '=') continue;
        const Vector2 near{std::clamp(at.x, x * kTile, x * kTile + kTile), std::clamp(at.y, y * kTile, y * kTile + kTile)};
        if (Vector2Distance(near, at) > radius * .8f) continue;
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
    return count;
}

void Match::BreakTiles(Vector2 at, uint32_t mask) {
    const int w = world::MapWidth(map), h = world::MapHeight(map);
    const int cx = static_cast<int>(std::floor(at.x / kTile)), cy = static_cast<int>(std::floor(at.y / kTile));
    for (int k = 0; k < 25; ++k) {
        const int x = cx + k % 5 - 2, y = cy + k / 5 - 2;
        if (((mask >> k) & 1u) && x > 0 && y > 0 && x < w - 1 && y < h - 1) map.rows[y][x] = '.';
    }
    if (navOld_ <= 0) navOld_ = 1.2f;
}

void Match::Beam(int slot, Vector2 dir, float length, float damage, float width) {
    const Fighter& f = fighters[slot];
    const Vector2 from = f.kind >= K_Brute ? f.Heart() : f.Center(), to = Vector2Add(from, Vector2Scale(dir, length));
    Emit(EventType::Beam, slot, 0, from, to, width);
    if (f.stats.dig || f.kind == K_Titan) for (float d = 24; d < length; d += 22) Dig(Vector2Add(from, Vector2Scale(dir, d)), width + 3);
    const Stats s = f.stats;
    for (int i = 0; i < kMaxFighters; ++i) {
        Fighter& o = fighters[i];
        if (!o.active || !o.alive || !Foes(slot, i)) continue;
        const Vector2 c = o.Heart(), d = Vector2Subtract(c, from);
        const float along = Vector2DotProduct(d, dir), side = std::fabs(d.x * dir.y - d.y * dir.x);
        if (along < 0 || along > length || side > width + 7 * o.scale) continue;
        Hurt(i, damage, slot, from, 140, -1);
        if (rng.Chance(s.fire)) ApplyElement(i, Element::Fire, slot, damage);
        if (rng.Chance(s.ice)) ApplyElement(i, Element::Ice, slot, damage);
        if (rng.Chance(s.shock)) ApplyElement(i, Element::Shock, slot, damage);
        if (rng.Chance(s.poison)) ApplyElement(i, Element::Poison, slot, damage);
    }
}

// Attacks of the bosses. They always warn first and stand still meanwhile.
void Match::StepCreature(int slot, float dt) {
    Fighter& f = fighters[slot];
    if (f.kind < K_Brute || sleepers) return;
    if (f.windup > 0) {
        f.windup -= dt;
        if (f.windup > 0) return;
        const Vector2 c = f.Heart(), dir = Vector2Normalize(Vector2Subtract(f.home, c));  // locked when it warned
        f.home = c;
        switch (f.specialKind) {
            case S_Ring: for (int i = 0; i < 14; ++i) SpawnShot(slot, f.WeaponId(), Vector2Add(c, Vector2Rotate({0, -8}, i * 2 * PI / 14)), Vector2Rotate({0, -1}, i * 2 * PI / 14), .8f, false, false); break;
            case S_Stomp: Explode({f.Center().x, f.Center().y + 4}, 96, 38, slot, 330, -1); break;
            case S_Summon: for (int i = 0; i < 2; ++i) Spawn(K_Guard, {f.Center().x, f.body.pos.y + kBodySize.y - 8}); break;
            case S_Laser: Beam(slot, dir, 620, 46, 9); break;
        }
        return;
    }
    f.special -= dt;
    if (f.special > 0) return;
    const int target = NearestEnemy(f.Heart(), slot, 330, true);
    if (target < 0) { f.special = .4f; return; }
    const bool close = Vector2Distance(fighters[target].Center(), f.Center()) < 95;
    switch (f.kind) {
        case K_Brute: f.specialKind = close ? S_Stomp : S_Ring; break;
        case K_Queen: f.specialKind = rng.Chance(.5f) ? S_Ring : S_Laser; break;
        default: f.specialKind = close ? S_Stomp : rng.Range(0, 3); break;
    }
    f.special = f.kind == K_Titan ? 3.6f : 4.6f; f.windup = .85f;
    f.home = fighters[target].Center();
    Emit(EventType::Warn, slot, f.specialKind, f.Heart(), f.home, f.windup);
}

void Match::StartHazard(HazardKind kind, float warn) {
    if (kind == HazardKind::None || kind >= HazardKind::Count) return;
    constexpr float length[] = {0, 12, 19, 0, 16, .6f, 8};
    hazard = {}; hazard.kind = kind; hazard.warn = std::max(.01f, warn);
    hazard.total = hazard.left = kind == HazardKind::Tsunami ? (world::MapWidth(map) * kTile + 260) / 330 : length[static_cast<int>(kind)];
    hazard.dir = rng.Chance(.5f) ? 1 : -1; hazardTick_ = 0; lastHazard_ = static_cast<int>(kind);
    Emit(EventType::Hazard, static_cast<int>(kind), 0, {}, {}, warn);
}

void Match::StepHazard(float dt) {
    for (size_t i = 0; i < meteors_.size();) {
        if ((meteors_[i].time -= dt) > 0) { ++i; continue; }
        const Vector2 at = meteors_[i].at; meteors_.erase(meteors_.begin() + static_cast<std::ptrdiff_t>(i));
        Explode({at.x, at.y - 5}, 60, 44, -1, 300, -1, WF_Dig);
    }
    if (hazard.kind == HazardKind::None) {
        if (config.mode != GameMode::Chaos || (nextHazard_ -= dt) > 0) return;
        nextHazard_ = 26 + rng.Unit() * 12;
        int kind = rng.Range(1, static_cast<int>(HazardKind::Count) - 2);
        if (kind >= lastHazard_) ++kind;  // never the same one twice
        StartHazard(static_cast<HazardKind>(kind));
        return;
    }
    if (hazard.warn > 0) { hazard.warn -= dt; return; }
    hazard.left -= dt; hazardTick_ -= dt;
    std::vector<int> people;
    for (int i = 0; i < kContestants; ++i) if (fighters[i].active && fighters[i].alive) people.push_back(i);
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
        case HazardKind::Meteors: {
            // Most of them fall near somebody, on the floor or platform of that height.
            hazardTick_ = .22f;
            Vector2 at = ground(std::clamp(rng.Unit() * w, 40.0f, w - 40));
            if (!people.empty() && rng.Chance(.75f)) {
                const Vector2 c = fighters[people[rng.Range(0, static_cast<int>(people.size()) - 1)]].Center();
                const int tx = std::clamp(static_cast<int>((c.x + rng.Signed() * 170) / kTile), 2, world::MapWidth(map) - 3), rows = world::MapHeight(map);
                for (int y = std::max(1, static_cast<int>(c.y / kTile) - 3), k = 0; y < rows && k < 16; ++y, ++k)
                    if (!world::IsSolid(map, tx, y - 1) && (world::IsSolid(map, tx, y) || world::IsPlatform(map, tx, y))) { at = {tx * kTile + 8.0f, y * static_cast<float>(kTile)}; break; }
            }
            meteors_.push_back({at, 1.15f}); Emit(EventType::Meteor, 0, 0, at, {}, 1.15f);
            break;
        }
        case HazardKind::Tsunami:
            hazardTick_ = .4f;
            for (int i : people) { const Stats s = MovingStats(i); const Vector2 c = fighters[i].Center(); const float back = (s.waveX - c.x) * s.waveDir; if (c.y > s.waveTop && back > 0 && back < 130) Hurt(i, 9, -1, c, 0, -1); }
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
        default: hazardTick_ = 1; break;
    }
    if (hazard.left <= 0) hazard = {};
}

void Match::StepRules(float dt) {
    const bool chaos = config.mode == GameMode::Chaos;
    if (TimeLimit() > 0 && time >= TimeLimit()) { Finish(Leader()); return; }
    if (navOld_ > 0 && (navOld_ -= dt) <= 0) { nav.Build(map); brain_->Replan(); }
    if (chaos) {
        const int before = zone.phase;
        StepZone(dt);
        // Reinforcements while the arena is still large.
        if (zone.phase != before && (zone.phase == 2 || zone.phase == 3)) {
            const auto& area = nav.MainArea();
            for (int t = 0; t < 30 && !area.empty(); ++t) {
                const auto c = nav.Cell(area[rng.Range(0, static_cast<int>(area.size()) - 1)]); const Vector2 p{c.x * kTile + 8, c.y * kTile + 8};
                if (Vector2Distance(p, zone.center) < zone.radius * .6f) { Spawn(zone.phase == 2 ? K_Brute : K_Queen, p); break; }
            }
        }
        if ((creatureT_ -= dt) <= 0) {
            creatureT_ = 14;
            int guards = 0; for (const Fighter& f : fighters) guards += f.active && f.kind == K_Guard;
            const auto& area = nav.MainArea();
            for (int t = 0; t < 30 && guards < 5 && zone.phase < 4 && !area.empty(); ++t) {
                const auto c = nav.Cell(area[rng.Range(0, static_cast<int>(area.size()) - 1)]); const Vector2 p{c.x * kTile + 8, c.y * kTile + 8};
                if (Vector2Distance(p, zone.center) < zone.radius * .9f && NearestEnemy(p, kContestants, 260, false) < 0) { Spawn(K_Guard, p); break; }
            }
        }
    }
    StepHazard(dt);
}

}  // namespace ac::royale
