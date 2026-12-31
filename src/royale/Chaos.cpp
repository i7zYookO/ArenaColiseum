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
    {"COLOSO ANCESTRAL", 2600, 15, .8f, 1, 3, Rarity::Legendary},
};
constexpr float kHazardLength[] = {0, 12, 19, 0, 16, .6f, 8, 17, 14, 18, 20, 20, 14, 18, 11, 15};
static_assert(std::size(kHazardLength) == static_cast<size_t>(HazardKind::Count));
}  // namespace

const CreatureDef& Creature(int kind) { return kCreatures[std::clamp(kind, 0, K_COUNT - 1)]; }

const char* ModeName(GameMode mode) {
    constexpr const char* names[] = {"Chaos", "Deathmatch", "Gun Game", "Modo de prueba"};
    return names[std::clamp(static_cast<int>(mode), 0, 3)];
}

const char* HazardName(HazardKind kind) {
    constexpr const char* names[] = {"", "¡Lluvia de meteoritos!", "¡Sube la lava!", "¡Tsunami!", "¡Gravedad baja!", "¡Lluvia de botín!", "¡Terremoto!", "¡Tornado!", "¡Tormenta eléctrica!",
        "¡Tormenta de nieve!", "¡Cae la noche!", "¡Neblina!", "¡Gravedad cero!", "¡Cabezones!", "¡Agujero negro!", "¡Turbo!"};
    static_assert(std::size(names) == static_cast<size_t>(HazardKind::Count));
    return names[std::clamp(static_cast<int>(kind), 0, static_cast<int>(HazardKind::Count) - 1)];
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
            const float at = past * kWaveSpeed - 60;
            s.waveDir = hazard.dir; s.waveX = hazard.dir > 0 ? at : w - at; s.waveTop = h * .38f;
            const Vector2 c = f.Center(); const float back = (s.waveX - c.x) * s.waveDir;
            // Whoever is caught travels with the water until a wall stops them.
            if (!f.kind && c.y > s.waveTop && back > 0 && back < kWaveWidth) { s.carry = {hazard.dir * (kWaveSpeed + 70 * (back / kWaveWidth)), c.y > s.waveTop + 60 ? -150.0f : -60.0f}; s.carryRate = 16; }
            break;
        }
        case HazardKind::ZeroGravity: s.gravity = 0; break;
        case HazardKind::Turbo: s.speed *= 1.55f; s.jump *= 1.08f; break;
        case HazardKind::Blizzard: if (!f.kind) s.speed *= Roofed(f.Center()) ? .8f : .52f; break;
        case HazardKind::Tornado: {
            const Vector2 eye = TornadoAt(), c = f.Center(); const float dx = eye.x - c.x, away = std::fabs(dx);
            if (f.kind >= K_Brute) break;
            if (away < kTornadoRadius) {  // inside: up and around
                const float turn = std::sin(past * 5 + c.y * .02f);
                s.carry = {dx * 2.2f + turn * 260 + hazard.dir * 90, c.y > h * .2f ? -330.0f : 60.0f}; s.carryRate = 7;
            } else if (away < kTornadoRadius * 2.6f) { s.carry = {(dx > 0 ? 1 : -1) * 210.0f, f.body.vel.y}; s.carryRate = 5 * (1 - (away - kTornadoRadius) / (kTornadoRadius * 1.6f)); }
            break;
        }
        case HazardKind::BlackHole: {
            const Vector2 d = Vector2Subtract(hazard.at, f.Center()); const float far = Vector2Length(d);
            if (f.kind >= K_Brute || far > kHoleRadius || far < 1) break;
            const float t = 1 - far / kHoleRadius;
            s.carry = Vector2Scale(d, (90 + 330 * t) / far); s.carryRate = 1.2f + 7 * t * t;
            break;
        }
        default: break;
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
    if (f.kind == K_Colossus) return false;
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

void Match::MakeCreature(Fighter& f, int kind) {
    const CreatureDef& c = Creature(kind);
    f.kind = static_cast<uint8_t>(kind); f.name = c.name; f.scale = c.scale; f.outfit = Outfit::Set(kFirstCreatureLook + c.look);
    constexpr uint8_t colors[K_COUNT] = {0, 5, 1, 4, 6, 1};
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
    constexpr int8_t arms[K_COUNT][3] = {{0, 0, 0}, {1, 7, 19}, {20, 21, 31}, {45, 46, 18}, {33, 36, 24}, {45, 45, 45}};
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
    if (drops.size() < 90) drops.push_back({nextId_++, -2, 0, 0, at, {rng.Signed() * 70, -140}, 0});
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
    if (kind == K_Colossus)  // everybody around fought for it
        for (int i = 0; i < kContestants; ++i) if (i != killer && fighters[i].active && fighters[i].alive && Vector2Distance(fighters[i].Center(), f.Heart()) < 520) MakeOffer(i, 4);
    const int rank = kind == K_Colossus ? 5 : kind - K_Brute;  // 0, 1, 2, and the giant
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
    if (f.stats.dig || f.kind >= K_Titan) for (float d = 24; d < length; d += 22) Dig(Vector2Add(from, Vector2Scale(dir, d)), width + 3);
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
    if (f.kind == K_Colossus) { StepColossus(slot, dt); return; }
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

// The giant floats: walls do not stop it, they break. It arrives from above,
// follows whoever is closest and leaves after a while if nobody brings it down.
int Match::SummonColossus(Vector2 near) {
    if (std::all_of(fighters.begin() + kContestants, fighters.end(), [](const Fighter& f) { return f.active; }))
        for (int i = kMaxFighters - 1; i >= kContestants; --i) if (fighters[i].kind == K_Guard) { Remove(i); break; }
    const float h = kBodySize.y * Creature(K_Colossus).scale, w = world::MapWidth(map) * kTile;
    const int slot = Spawn(K_Colossus, {std::clamp(near.x, 140.0f, std::max(141.0f, w - 140)), h + 24});
    if (slot < 0) return slot;
    Fighter& f = fighters[slot];
    f.stats.maxHp = f.hp = Creature(K_Colossus).hp + 90.0f * static_cast<float>(InPlay());
    f.invulnerable = 2.5f; f.home = near; f.special = 4;
    f.droneCooldown = {52, 0, 0};  // time it stays, next blocks to break, next hit by contact
    ++colossi_;
    return slot;
}

void Match::StepColossus(int slot, float dt) {
    Fighter& f = fighters[slot];
    const float w = world::MapWidth(map) * kTile, h = world::MapHeight(map) * kTile, tall = kBodySize.y * f.scale, wide = kBodySize.x * f.scale;
    const Vector2 c = f.Heart();
    int target = -1; float best = 900;
    for (int i = 0; i < kContestants; ++i) if (fighters[i].active && fighters[i].alive) { const float d = Vector2Distance(fighters[i].Center(), c); if (d < best) { best = d; target = i; } }
    f.droneCooldown[0] -= dt;
    if (f.droneCooldown[0] <= 0) {  // enough for today
        f.body.vel = {0, -190}; f.body.pos.y -= 190 * dt; f.windup = 0;
        if (f.body.pos.y < tall * .5f) { f.active = f.alive = false; }
        return;
    }
    // Next to its prey, a little higher.
    Vector2 goal = target >= 0 ? fighters[target].Center() : f.home;
    if (target >= 0) goal.x += goal.x > c.x ? -130.0f : 130.0f;
    goal.y -= 50;
    const float speed = f.windup > 0 ? 14.0f : f.invulnerable > 0 ? 150.0f : 66.0f;
    const Vector2 to = Vector2Subtract(goal, c); const float far = Vector2Length(to);
    const Vector2 want = far > 14 ? Vector2Scale(to, speed / far) : Vector2{};
    f.body.vel = Vector2Lerp(f.body.vel, want, std::min(1.0f, 3 * dt));
    f.body.pos = Vector2Add(f.body.pos, Vector2Scale(f.body.vel, dt));
    f.body.pos.x = std::clamp(f.body.pos.x, wide * .5f + 20, std::max(wide * .5f + 21, w - wide * .5f - 30));
    f.body.pos.y = std::clamp(f.body.pos.y, std::min(tall + 8, h - 60), h - 44);
    f.body.facing = goal.x > c.x ? 1 : -1; f.body.onGround = false;
    if (target >= 0) f.aim = fighters[target].Center();

    if ((f.droneCooldown[1] -= dt) <= 0) {
        f.droneCooldown[1] = .13f;
        Dig({c.x + rng.Signed() * wide * .55f, c.y + rng.Signed() * tall * .52f}, 32);
    }
    if ((f.droneCooldown[2] -= dt) <= 0) {
        f.droneCooldown[2] = .45f;
        const Rectangle box = f.Box();
        for (int i = 0; i < kContestants; ++i) if (fighters[i].active && fighters[i].alive && CheckCollisionRecs(box, fighters[i].Box())) Hurt(i, 13, slot, c, 300, -1);
    }

    if (f.windup > 0) {
        if ((f.windup -= dt) > 0) return;
        const Vector2 at = f.home, dir = Vector2Normalize(Vector2Subtract(at, c));
        switch (f.specialKind) {
            case S_Fist:
                Explode(at, 125, 54, slot, 430, -1);
                for (int k = 0; k < 7; ++k) Dig(k ? Vector2Add(at, Vector2Rotate({0, 56}, k * PI / 3)) : at, 40);
                break;
            case S_Laser: Beam(slot, dir, 1000, 50, 24); break;
            case S_Hail:
                for (int k = 0; k < 16; ++k) {
                    const Vector2 p{std::clamp(at.x + rng.Signed() * 330, 40.0f, w - 40), at.y + 8}; const float wait = .9f + k * .11f;
                    meteors_.push_back({p, wait}); Emit(EventType::Meteor, 0, 0, p, {}, wait);
                }
                break;
            case S_Roar:
                Emit(EventType::Blast, slot, 0, c, {}, 400);
                for (int i = 0; i < kContestants; ++i) {
                    Fighter& o = fighters[i]; const Vector2 d = Vector2Subtract(o.Center(), c); const float len = std::max(1.0f, Vector2Length(d));
                    if (!o.active || !o.alive || len > 420) continue;
                    Push(i, Vector2Add(Vector2Scale(d, 640 / len), {0, -160})); Hurt(i, 16, slot, c, 0, -1);
                }
                for (int i = 0; i < 26; ++i) SpawnShot(slot, f.WeaponId(), Vector2Add(c, Vector2Rotate({0, -90}, i * 2 * PI / 26)), Vector2Rotate({0, -1}, i * 2 * PI / 26), 1, false, false);
                break;
            default: for (int i = 0; i < 3; ++i) Spawn(K_Guard, {std::clamp(at.x + (i - 1) * 60.0f, 40.0f, w - 40), at.y - 4}); break;
        }
        return;
    }
    if ((f.special -= dt) > 0) return;
    if (target < 0) { f.special = .5f; return; }
    constexpr int attacks[] = {S_Fist, S_Fist, S_Laser, S_Laser, S_Hail, S_Roar, S_Roar, S_Summon};
    f.specialKind = attacks[rng.Range(0, 7)];
    f.special = f.hp < f.stats.maxHp * .4f ? 1.5f : 2.4f; f.windup = f.specialKind == S_Hail || f.specialKind == S_Summon ? .8f : 1.25f;
    f.home = fighters[target].Center();
    Emit(EventType::Warn, slot, f.specialKind, c, f.home, f.windup);
}

void Match::StartHazard(HazardKind kind, float warn) {
    if (kind == HazardKind::None || kind >= HazardKind::Count) return;
    const float w = world::MapWidth(map) * kTile;
    hazard = {}; hazard.kind = kind; hazard.warn = std::max(.01f, warn);
    hazard.total = hazard.left = kind == HazardKind::Tsunami ? (w + kWaveWidth + 60) / kWaveSpeed : kHazardLength[static_cast<int>(kind)];
    hazard.dir = rng.Chance(.5f) ? 1 : -1; hazardTick_ = 0; lastHazard_ = static_cast<int>(kind);
    if (kind == HazardKind::Tornado) hazard.at = {80 + rng.Unit() * (w - 160), 0};
    if (kind == HazardKind::BlackHole) { hazard.at = config.mode == GameMode::Chaos ? zone.center : Middle(); hazard.at.y = std::clamp(hazard.at.y - 60, 120.0f, world::MapHeight(map) * kTile - 120); }
    Emit(EventType::Hazard, static_cast<int>(kind), 0, hazard.at, {}, warn);
}

void Match::StepHazard(float dt) {
    for (size_t i = 0; i < meteors_.size();) {
        if ((meteors_[i].time -= dt) > 0) { ++i; continue; }
        const Rock rock = meteors_[i]; meteors_.erase(meteors_.begin() + static_cast<std::ptrdiff_t>(i));
        if (rock.bolt) Explode({rock.at.x, rock.at.y - 6}, 46, 42, -1, 190, -1);
        else Explode({rock.at.x, rock.at.y - 5}, 60, 44, -1, 300, -1, WF_Dig);
    }
    if (hazard.kind == HazardKind::None) {
        if (config.mode != GameMode::Chaos || (nextHazard_ -= dt) > 0) return;
        nextHazard_ = 18 + rng.Unit() * 10;
        std::vector<int> options;  // the ones that have not happened yet, then all of them again
        for (int k = 1; k < static_cast<int>(HazardKind::Count); ++k) if (std::find(pastHazards_.begin(), pastHazards_.end(), k) == pastHazards_.end()) options.push_back(k);
        const int kind = options[rng.Range(0, static_cast<int>(options.size()) - 1)];
        if (pastHazards_.size() > 9) pastHazards_.erase(pastHazards_.begin());
        pastHazards_.push_back(kind);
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
        default: hazardTick_ = 1; break;
    }
    if (hazard.left <= 0) {
        const Hazard last = hazard; hazard = {};
        if (last.kind == HazardKind::BlackHole) Explode(last.at, 170, 40, -1, 520, -1, WF_Dig);  // what it swallowed comes out
    }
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
            creatureT_ = 12;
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
