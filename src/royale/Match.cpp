#include "royale/Match.h"

#include "core/Config.h"
#include "core/MathUtil.h"
#include "raymath.h"
#include "world/Collision.h"

#include <algorithm>
#include <cmath>

namespace ac::royale {
namespace {
constexpr float kTile = static_cast<float>(cfg::TILE);
constexpr float kHumanOfferLimit = 6;

float Approach(float value, float target, float lambda, float dt) { return math::Damp(value, target, lambda, dt); }
Vector2 SafeDirection(Vector2 v) { return Vector2LengthSqr(v) < .0001f ? Vector2{1, 0} : Vector2Normalize(v); }
Rectangle BodyRect(const Body& b) { return {b.pos.x, b.pos.y, kBodySize.x, kBodySize.y}; }
float Falling(float value, float dt) { return std::max(0.0f, value - dt); }
uint16_t ShotExtra(const Shot& p) {
    return static_cast<uint16_t>(std::clamp(p.bounces, 0, 15) | (std::clamp(static_cast<int>(p.homing * 2), 0, 15) << 4) | (std::clamp(static_cast<int>(p.radius * 8), 1, 255) << 8));
}
char TileUnder(const world::Map& map, Vector2 p) {
    return world::TileAt(map, static_cast<int>(std::floor(p.x / kTile)), static_cast<int>(std::floor(p.y / kTile)));
}
}  // namespace

uint32_t MoveBody(const world::Map& map, Body& b, const FighterInput& in, const Stats& s, float slow, float dt) {
    constexpr float kSpeed = 132, kGravity = 740, kFall = 1.35f, kMaxFall = 470, kJump = 325;
    uint32_t events = 0;
    const float wish = std::clamp(in.move, -1.0f, 1.0f);
    if (wish > .01f) b.facing = 1; else if (wish < -.01f) b.facing = -1;
    const float maxSpeed = kSpeed * s.speed * slow;
    const bool jumpPressed = in.jump && !b.jumpHeld;
    const bool dashPressed = in.dash && !b.dashHeld;
    b.jumpHeld = in.jump; b.dashHeld = in.dash;
    const Vector2 center = b.Center();

    // Dash charges refill one by one.
    if (b.dashes < s.dashCharges) {
        b.dashCooldown -= dt;
        if (b.dashCooldown <= 0) { ++b.dashes; b.dashCooldown = 1.1f * s.dashCooldown; }
    } else { b.dashes = s.dashCharges; b.dashCooldown = 1.1f * s.dashCooldown; }

    const int tx = static_cast<int>(std::floor(center.x / kTile)), ty = static_cast<int>(std::floor(center.y / kTile));
    const bool ladder = world::IsLadder(map, tx, ty);
    if (!ladder) b.climbing = false;
    else if (in.jump && b.vel.y >= 0 && !b.climbing) { b.climbing = true; b.airJumps = s.jumps - 1; }

    b.dropTime = Falling(b.dropTime, dt);
    if (in.down && b.onGround) {
        const int feet = static_cast<int>(std::floor((b.pos.y + kBodySize.y + 1) / kTile));
        const int left = static_cast<int>(std::floor(b.pos.x / kTile)), right = static_cast<int>(std::floor((b.pos.x + kBodySize.x - .01f) / kTile));
        if (!world::IsSolid(map, left, feet) && !world::IsSolid(map, right, feet)) { b.dropTime = .16f; b.pos.y += 1; b.onGround = false; b.coyote = 0; }
    }

    const bool grounded = b.onGround;
    if (grounded) { b.coyote = .10f; b.airJumps = s.jumps - 1; } else b.coyote = Falling(b.coyote, dt);
    b.jumpBuffer = jumpPressed ? .11f : Falling(b.jumpBuffer, dt);

    b.wallDir = 0;
    if (!grounded && b.vel.y > 0 && !b.climbing) {
        if (wish < -.01f && world::IsTouchingWallLeft(map, b.pos, kBodySize)) b.wallDir = -1;
        if (wish > .01f && world::IsTouchingWallRight(map, b.pos, kBodySize)) b.wallDir = 1;
    }

    if (dashPressed && b.dashes > 0 && b.dashTime <= 0) {
        --b.dashes; b.dashTime = .14f; b.vel = {b.facing * 430.0f, 0}; b.climbing = false; events |= BE_Dash;
    }
    if (b.dashTime > 0) { b.dashTime -= dt; if (b.dashTime <= 0) events |= BE_DashEnd; }
    const bool dashing = b.dashTime > 0;

    if (b.climbing) {
        b.vel.y = in.jump ? -92.0f : in.down ? 100.0f : 0.0f;
        b.vel.x = Approach(b.vel.x, wish * maxSpeed, 26, dt);
        b.jumpBuffer = 0;
    } else if (!dashing) {
        if (std::fabs(b.vel.x) > maxSpeed && (std::fabs(wish) < .01f || std::signbit(b.vel.x) == std::signbit(wish)))
            b.vel.x = Approach(b.vel.x, 0, grounded ? 16.0f : 1.4f, dt);  // keep momentum from dashes and blasts
        else if (std::fabs(wish) > .01f) b.vel.x = Approach(b.vel.x, wish * maxSpeed, grounded ? 26.0f : 15.0f, dt);
        else b.vel.x = Approach(b.vel.x, 0, grounded ? 32.0f : 7.0f, dt);

        const float jump = -kJump * s.jump * (slow < 1 ? .88f : 1.0f);
        if (b.jumpBuffer > 0) {
            if (b.wallDir) { b.vel = {-b.wallDir * 190.0f, jump * .9f}; b.jumpBuffer = 0; b.wallDir = 0; events |= BE_WallJump; }
            else if (grounded || b.coyote > 0) { b.vel.y = jump; b.jumpBuffer = 0; b.coyote = 0; events |= BE_Jump; }
            else if (b.airJumps > 0) { b.vel.y = jump * .92f; b.jumpBuffer = 0; --b.airJumps; events |= BE_AirJump; }
        }
        float g = b.vel.y >= 0 ? kGravity * kFall : kGravity;
        if (!in.jump && b.vel.y < 0 && b.vel.y > -360 * s.jump) g *= 1.85f;
        b.vel.y = std::min(b.vel.y + g * dt, kMaxFall);
        if (b.wallDir) b.vel.y = std::min(b.vel.y, 85.0f);
        if (s.glide && in.jump && b.vel.y > 55) b.vel.y = Approach(b.vel.y, 55, 14, dt);
    }

    const float impact = b.vel.y;
    bool ground = false;
    for (float left = dt; left > 0;) {
        const float h = std::min(left, 1.0f / 120); left -= h;
        bool g = false;
        world::MoveAndCollide(map, b.pos, b.vel, kBodySize, g, h, b.dropTime > 0);
        ground |= g;
    }
    b.onGround = ground;
    if (ground && !grounded && impact > 60) events |= BE_Land;

    const Vector2 feet{b.pos.x + kBodySize.x * .5f, b.pos.y + kBodySize.y - 3};
    const char under = TileUnder(map, feet);
    if (under == 'J' && b.vel.y >= 0 && b.dropTime <= 0) { b.vel.y = -640; b.airJumps = s.jumps - 1; b.onGround = false; events |= BE_Pad; }
    if (under == '~' && b.vel.y >= -50) { b.vel.y = -430; b.airJumps = s.jumps - 1; b.onGround = false; events |= BE_Lava; }
    return events;
}

Match::Match() : brain_(std::make_unique<BotBrain>()) {}
Match::~Match() = default;

int Match::MagSize(const Fighter& f, int weapon) const {
    return std::max(1, static_cast<int>(std::lround(Weapon(weapon).mag * f.stats.mag)));
}

void Match::Start(const Arena& arena, const MatchConfig& cfgIn, const std::vector<PlayerEntry>& humans, bool replica) {
    static const char* const kBotNames[] = {"Bruto", "Lince", "Magma", "Tuerca", "Sombra", "Pixel", "Cobalto", "Nopal",
        "Rayito", "Chispas", "Colmena", "Zafiro", "Tizne", "Trueno", "Ñandú", "Vudú", "Kiwi", "Titán", "Mezcal", "Neblina"};
    config = cfgIn; theme = arena.theme; map = arena.map; replica_ = replica;
    nav.Build(map);
    rng = Rng(cfgIn.seed * 2654435761u + 77u);
    fighters = {}; shots.clear(); chests.clear(); drops.clear(); events.clear();
    time = 0; over = false; winner = -1; nextId_ = 1; zone = {};
    brain_->Reset();

    // Everything below uses only the seed, so clients build the same chests.
    const std::vector<Vector2> spawns = nav.SpreadPoints(kMaxFighters, rng);
    const int chestCount = std::clamp(nav.NodeCount() / 42, 16, 34);
    for (const Vector2& p : nav.SpreadPoints(chestCount, rng, spawns)) {
        const float roll = rng.Unit();
        chests.push_back({p, roll < .55f ? Rarity::Common : roll < .85f ? Rarity::Rare : Rarity::Epic, false, 0});
    }
    const int nameShift = rng.Range(0, 19);
    const int total = std::clamp(cfgIn.totalFighters, 2, kMaxFighters);
    for (int i = 0; i < total && i < static_cast<int>(spawns.size()); ++i) {
        Fighter& f = fighters[i];
        const bool person = i < static_cast<int>(humans.size()) && humans[i].active;
        f.active = f.alive = true;
        f.human = person;
        f.name = person ? humans[i].name : kBotNames[(i * 7 + nameShift) % 20];
        f.character = person ? humans[i].character : static_cast<uint8_t>(rng.Range(0, kCharacterCount - 1));
        f.color = person ? humans[i].color : static_cast<uint8_t>(rng.Range(0, kColorCount - 1));
        f.body.pos = {spawns[i].x - kBodySize.x * .5f, spawns[i].y + 8 - kBodySize.y};
        f.aim = {spawns[i].x + 40, spawns[i].y};
        f.stats = ComputeStats(f.perks);
        f.hp = f.stats.maxHp; f.shield = f.stats.shieldMax;
        f.weapons = {0, -1};
        f.ammo[0] = static_cast<int16_t>(MagSize(f, 0));
        f.invulnerable = 2;
    }
    const float w = world::MapWidth(map) * kTile, h = world::MapHeight(map) * kTile;
    zone.center = zone.fromCenter = zone.nextCenter = {w * .5f, h * .5f};
    zone.radius = zone.fromRadius = zone.nextRadius = std::sqrt(w * w + h * h) * .5f;
    zone.timer = zone.duration = 30;
}

void Match::SetStats(int slot) {
    Fighter& f = fighters[slot];
    const Stats before = f.stats;
    f.stats = ComputeStats(f.perks);
    if (replica_) return;
    f.hp = std::min(f.stats.maxHp, f.hp + std::max(0.0f, f.stats.maxHp - before.maxHp));
    f.shield = std::min(f.stats.shieldMax, f.shield + std::max(0.0f, f.stats.shieldMax - before.shieldMax));
    for (int c = 0; c < C_COUNT; ++c)
        if (f.stats.Has(static_cast<Combo>(c)) && !before.Has(static_cast<Combo>(c))) Emit(EventType::ComboUnlocked, slot, c, f.Center());
}

void Match::GivePerk(int slot, Perk perk) {
    Fighter& f = fighters[slot];
    if (perk >= P_COUNT || f.perks[perk] >= PerkInfo(perk).maxStacks) return;
    ++f.perks[perk];
    Emit(EventType::PerkTaken, slot, perk, f.Center());
    SetStats(slot);
}

void Match::GiveWeapon(int slot, int weapon) {
    Fighter& f = fighters[slot];
    int hand = f.hand;
    if (f.weapons[0] == 0 && f.weapons[1] >= 0) hand = 0;     // the starter pistol goes first
    else if (f.weapons[1] < 0) hand = 1;
    else if (f.weapons[hand] > 0) DropWeapon(f.Center(), f.weapons[hand], f.ammo[hand]);
    f.weapons[hand] = static_cast<int8_t>(weapon);
    f.ammo[hand] = static_cast<int16_t>(MagSize(f, weapon));
    f.hand = static_cast<uint8_t>(hand);
    f.reloadTime = 0; f.burstLeft = 0; f.fireCooldown = std::max(f.fireCooldown, .15f);
}

int Match::AliveCount() const {
    return static_cast<int>(std::count_if(fighters.begin(), fighters.end(), [](const Fighter& f) { return f.active && f.alive; }));
}

int Match::InPlay() const {
    return static_cast<int>(std::count_if(fighters.begin(), fighters.end(), [](const Fighter& f) { return f.active && (f.alive || f.respawn > 0); }));
}

void Match::Respawn(int slot) {
    Fighter& f = fighters[slot];
    const auto& area = nav.MainArea();
    Vector2 best = f.Center(); float bestScore = -1e9f;
    for (int t = 0; t < 40 && !area.empty(); ++t) {
        const auto c = nav.Cell(area[rng.Range(0, static_cast<int>(area.size()) - 1)]);
        const Vector2 p{c.x * kTile + 8, c.y * kTile + 8};
        float score = 600;
        for (int i = 0; i < kMaxFighters; ++i) if (i != slot && fighters[i].active && fighters[i].alive) score = std::min(score, Vector2Distance(p, fighters[i].Center()));
        const Vector2 safe = zone.shrinking ? zone.nextCenter : zone.center;
        score -= std::max(0.0f, Vector2Distance(p, safe) - (zone.shrinking ? zone.nextRadius : zone.radius) * .8f) * 3;
        if (score > bestScore) { bestScore = score; best = p; }
    }
    ++f.epoch; f.remoteGap = 0;
    f.body = {}; f.body.pos = {best.x - kBodySize.x * .5f, best.y + 8 - kBodySize.y};
    f.alive = true; f.respawn = 0; f.hp = f.stats.maxHp; f.shield = f.stats.shieldMax; f.shieldBroken = 0;
    f.burn = f.poison = f.frozen = f.shocked = 0; f.poisonStacks = 0; f.lastHitBy = -1;
    f.weapons = {0, -1}; f.hand = 0; f.ammo[0] = static_cast<int16_t>(MagSize(f, 0)); f.reloadTime = 0; f.burstLeft = 0; f.invulnerable = 2;
    Emit(EventType::Respawn, slot, 0, f.Center());
}

bool Match::Sees(Vector2 a, Vector2 b) const {
    const Vector2 d = Vector2Subtract(b, a);
    const float len = Vector2Length(d);
    const int steps = std::max(1, static_cast<int>(len / 6));
    for (int i = 1; i < steps; ++i) {
        const Vector2 p = Vector2Add(a, Vector2Scale(d, static_cast<float>(i) / steps));
        if (world::IsSolid(map, static_cast<int>(std::floor(p.x / kTile)), static_cast<int>(std::floor(p.y / kTile)))) return false;
    }
    return true;
}

int Match::NearestEnemy(Vector2 from, int self, float range, bool needSight, uint16_t ignore) const {
    int best = -1; float bestDistance = range * range;
    for (int i = 0; i < kMaxFighters; ++i) {
        const Fighter& f = fighters[i];
        if (i == self || !f.active || !f.alive || ((ignore >> i) & 1u)) continue;
        const float d = Vector2DistanceSqr(from, f.Center());
        if (d < bestDistance && (!needSight || Sees(from, f.Center()))) { best = i; bestDistance = d; }
    }
    return best;
}

int Match::NearChest(int slot) const {
    int best = -1; float bestDistance = 26;
    for (size_t i = 0; i < chests.size(); ++i) {
        const float d = Vector2Distance(chests[i].pos, fighters[slot].Center());
        if (!chests[i].open && d < bestDistance) { best = static_cast<int>(i); bestDistance = d; }
    }
    return best;
}

int Match::NearDrop(int slot) const {
    int best = -1; float bestDistance = 24;
    for (size_t i = 0; i < drops.size(); ++i) {
        const float d = Vector2Distance(drops[i].pos, fighters[slot].Center());
        if (drops[i].weapon >= 0 && drops[i].age > .4f && d < bestDistance) { best = static_cast<int>(i); bestDistance = d; }
    }
    return best;
}

int Match::RollWeapon(Rarity chest, int luck) {
    constexpr float odds[5][5] = {{46,34,16,4,0}, {25,40,25,8,2}, {8,32,38,17,5}, {0,12,40,34,14}, {0,0,20,44,36}};
    float weights[5]; float total = 0;
    for (int r = 0; r < 5; ++r) { weights[r] = odds[static_cast<int>(chest)][r] * (1 + .15f * luck * r); total += weights[r]; }
    float roll = rng.Unit() * total; int rarity = 0;
    while (rarity < 4 && roll >= weights[rarity]) roll -= weights[rarity++];
    int options[kWeaponCount], n = 0;
    for (int i = 1; i < kWeaponCount; ++i) if (static_cast<int>(Weapon(i).rarity) == rarity) options[n++] = i;
    return options[rng.Range(0, n - 1)];
}

void Match::DropWeapon(Vector2 at, int weapon, int ammo) {
    if (drops.size() >= 32) drops.erase(drops.begin());
    drops.push_back({nextId_++, static_cast<int8_t>(weapon), static_cast<int16_t>(ammo), at, {rng.Signed() * 50, -120}, 0});
}

void Match::MakeOffer(int slot, int quality) {
    Fighter& f = fighters[slot];
    if (f.offers.size() >= kHumanOfferLimit) return;
    Offer offer; int found = 0; bool used[P_COUNT] = {};
    while (found < 3) {
        float weights[P_COUNT]; float total = 0;
        for (int p = 0; p < P_COUNT; ++p) {
            weights[p] = 0;
            if (used[p] || f.perks[p] >= PerkInfo(p).maxStacks) continue;
            constexpr float base[] = {40, 26, 13, 6, 3};
            const int r = static_cast<int>(PerkInfo(p).rarity);
            float w = base[r] * (1 + .28f * r * (quality + f.stats.luck));
            // Favour what completes a combo: synergies are the point of the mode.
            for (int c = 0; c < C_COUNT; ++c) {
                const ComboDef& combo = ComboInfo(c);
                if (f.stats.Has(static_cast<Combo>(c))) continue;
                if ((combo.a == p && f.perks[combo.b] >= combo.needB) || (combo.b == p && f.perks[combo.a] >= combo.needA)) { w *= 2.6f; break; }
            }
            weights[p] = w; total += w;
        }
        if (total <= 0) break;
        float roll = rng.Unit() * total; int p = 0;
        while (p < P_COUNT - 1 && (weights[p] <= 0 || roll >= weights[p])) roll -= weights[p++];
        while (weights[p] <= 0) --p;
        used[p] = true; offer.perks[found++] = static_cast<uint8_t>(p);
    }
    if (!found) return;
    while (found < 3) offer.perks[found++] = P_COUNT;  // nothing left to improve
    f.offers.push_back(offer);
}

void Match::Choose(int slot, int index) {
    Fighter& f = fighters[slot];
    if (f.offers.empty() || index < 0 || index > 2) return;
    const uint8_t perk = f.offers.front().perks[index];
    if (perk >= P_COUNT) return;
    f.offers.erase(f.offers.begin());
    GivePerk(slot, static_cast<Perk>(perk));
}

void Match::OpenChest(int slot, int index) {
    Chest& chest = chests[index];
    Fighter& f = fighters[slot];
    chest.open = true;
    Emit(EventType::ChestOpen, slot, index, chest.pos, {}, 0, static_cast<int>(chest.rarity));
    const int weapon = RollWeapon(chest.rarity, f.stats.luck);
    DropWeapon({chest.pos.x, chest.pos.y - 6}, weapon, Weapon(weapon).mag);
    if (rng.Chance(.35f)) drops.push_back({nextId_++, -1, 0, {chest.pos.x, chest.pos.y - 6}, {rng.Signed() * 70, -150}, 0});
    MakeOffer(slot, static_cast<int>(chest.rarity) / 2);
    if (f.stats.looter) { f.hp = std::min(f.stats.maxHp, f.hp + 25); f.shield = f.stats.shieldMax; f.shieldBroken = 0; }
}

void Match::TakeDrop(int slot, int index) {
    const Drop drop = drops[index];
    drops.erase(drops.begin() + index);
    GiveWeapon(slot, drop.weapon);
    fighters[slot].ammo[fighters[slot].hand] = std::max<int16_t>(drop.ammo, 1);
    Emit(EventType::Pickup, slot, drop.weapon, drop.pos, {}, 0, 0, drop.id);
}

void Match::Push(int slot, Vector2 impulse) {
    Fighter& f = fighters[slot];
    f.body.vel = Vector2Add(f.body.vel, impulse);
    const float speed = Vector2Length(f.body.vel);
    if (speed > 900) f.body.vel = Vector2Scale(f.body.vel, 900 / speed);
    // People move themselves on their own PC, so the push has to travel.
    if (f.human) Emit(EventType::Impulse, slot, 0, f.Center(), impulse);
}

bool Match::Blocks(const Fighter& f, Vector2 point, float radius) const {
    if (!f.shieldUp || f.shield <= 0) return false;
    const Vector2 c = f.Center(), d = Vector2Subtract(point, c);
    const float len = Vector2Length(d);
    if (len > 18 + radius) return false;
    const float halfAngle = std::min(3.0f, .85f * f.stats.shieldSize);
    const float dot = Vector2DotProduct(SafeDirection(d), SafeDirection(Vector2Subtract(f.aim, c)));
    return std::acos(std::clamp(dot, -1.0f, 1.0f)) <= halfAngle;
}

void Match::Hurt(int victim, float amount, int attacker, Vector2 from, float knock, int weapon, bool crit) {
    Fighter& v = fighters[victim];
    if (!v.active || !v.alive || v.invulnerable > 0 || amount <= 0 || over) return;
    if (v.stats.dashGhost && v.body.dashTime > 0) return;
    amount *= v.stats.taken;
    v.hp -= amount; v.hurt = .16f; v.shieldQuiet = 0;
    if (knock > 0) {
        Vector2 d = SafeDirection(Vector2Subtract(v.Center(), from));
        d.y = std::min(d.y, 0.0f) - .25f;
        Push(victim, Vector2Scale(d, knock));
    }
    Emit(EventType::Hit, victim, attacker < 0 ? 255 : attacker, v.Center(), {}, amount, crit ? 1 : 0);
    if (attacker >= 0 && attacker != victim) {
        Fighter& a = fighters[attacker];
        v.lastHitBy = static_cast<int8_t>(attacker);
        a.damageDone += amount;
        if (a.alive) {
            float leech = a.stats.vampire * (crit && a.stats.Has(C_NightVampire) ? 3.0f : 1.0f);
            if (weapon >= 0 && (Weapon(weapon).flags & WF_Leech)) leech += .25f;
            a.hp = std::min(a.stats.maxHp, a.hp + amount * leech);
            if (v.stats.thorns > 0 && weapon >= 0) Hurt(attacker, amount * v.stats.thorns, victim, v.Center(), 0, -1);
        }
    }
    if (v.hp <= 0 && v.alive) Die(victim, attacker >= 0 && attacker != victim ? attacker : v.lastHitBy, weapon);
}

void Match::Die(int slot, int killer, int weapon) {
    Fighter& f = fighters[slot];
    if (f.revivesUsed < f.stats.revives) {
        ++f.revivesUsed;
        const bool full = f.stats.Has(C_Immortal);
        f.hp = f.stats.maxHp * (full ? 1.0f : .4f); f.invulnerable = full ? 3.0f : 1.2f;
        f.burn = f.poison = f.frozen = 0;
        Emit(EventType::Revive, slot, 0, f.Center());
        return;
    }
    const bool returns = ReturnsAllowed() && !retiring_;
    f.place = InPlay();
    f.alive = false; f.hp = 0; f.shieldUp = false; ++f.deaths;
    f.respawn = returns ? 4.0f : 0.0f;
    if (!returns) f.offers.clear();
    Emit(EventType::Kill, slot, killer < 0 ? 255 : killer, f.Center(), {}, returns ? 0.0f : 1.0f, weapon < 0 ? 255 : weapon);
    for (int h = 0; h < 2; ++h) if (f.weapons[h] > 0) DropWeapon(f.Center(), f.weapons[h], Weapon(f.weapons[h]).mag);
    drops.push_back({nextId_++, -1, 0, f.Center(), {rng.Signed() * 60, -140}, 0});
    if (killer >= 0 && killer != slot) {
        Fighter& k = fighters[killer];
        ++k.kills;
        if (k.alive) {
            MakeOffer(killer, 2);
            k.hp = std::min(k.stats.maxHp, k.hp + k.stats.killHeal);
            if (k.stats.adrenaline) k.adrenaline = 5;
        }
    }
    if (InPlay() <= 1) {
        over = true;
        for (int i = 0; i < kMaxFighters; ++i) if (fighters[i].active && (fighters[i].alive || fighters[i].respawn > 0)) { winner = i; fighters[i].place = 1; }
        // Two fighters can fall in the same blast; the last one to die wins.
        if (winner < 0) { winner = slot; f.place = 1; }
    }
}

void Match::Retire(int slot) {
    Fighter& f = fighters[slot];
    if (!f.active) return;
    if (!f.alive && f.respawn <= 0) return;
    f.stats.revives = 0; f.alive = true;
    retiring_ = true; Die(slot, -1, -1); retiring_ = false;
}

void Match::SpawnShot(int owner, int weapon, Vector2 at, Vector2 dir, float scale, bool fragment, bool drone) {
    if (shots.size() >= 420) return;
    const WeaponDef& w = Weapon(weapon);
    const Stats& s = fighters[owner].stats;
    Shot p;
    p.id = nextId_++; p.weapon = static_cast<uint8_t>(weapon); p.owner = static_cast<int8_t>(owner);
    p.pos = p.start = at;
    p.vel = Vector2Scale(dir, w.speed * (1 + (s.range - 1) * .5f) * (fragment ? .7f : 1.0f));
    p.radius = w.radius * s.size * (fragment ? .7f : 1.0f);
    p.life = w.life * (1 + (s.range - 1) * .6f) * (fragment ? .4f : 1.0f);
    p.crit = rng.Chance(s.critChance);
    p.damage = w.damage * scale * s.damage * (p.crit ? s.critDamage : 1.0f);
    p.homing = w.homing + s.homing;
    p.blast = w.blast * (s.Has(C_Bombardier) ? 1.5f : 1.0f) * (fragment ? .7f : 1.0f);
    if (p.blast <= 0 && !drone && rng.Chance(s.explosiveChance)) p.blast = 30 * (s.Has(C_Bombardier) ? 1.5f : 1.0f);
    p.knock = w.knock * s.knock;
    p.gravity = w.gravity;
    p.bounces = w.bounces + s.bounces;
    p.pierce = w.pierce + s.pierce;
    p.flags = fragment ? w.flags & ~static_cast<uint32_t>(WF_Split | WF_Boomerang | WF_Mine) : w.flags;
    p.fragment = fragment; p.drone = drone;
    if (rng.Chance(w.elementChance)) p.element = w.element;
    else if (rng.Chance(s.fire)) p.element = Element::Fire;
    else if (rng.Chance(s.ice)) p.element = Element::Ice;
    else if (rng.Chance(s.shock)) p.element = Element::Shock;
    else if (rng.Chance(s.poison)) p.element = Element::Poison;
    shots.push_back(p);
    const int flags = (fragment ? 1 : 0) | (drone ? 2 : 0) | (static_cast<int>(p.element) << 2) | (p.crit ? 32 : 0) | (p.blast > 0 ? 64 : 0);
    Emit(EventType::ShotSpawn, owner, weapon, p.pos, p.vel, p.life, flags, p.id);
    events.back().extra = ShotExtra(p);
}

void Match::Shoot(int slot) {
    Fighter& f = fighters[slot];
    const int id = f.WeaponId();
    const WeaponDef& w = Weapon(id);
    const Vector2 c = f.Center(), dir = SafeDirection(Vector2Subtract(f.aim, c));
    // Do not spawn on the far side of a wall the barrel pokes through.
    Vector2 muzzle = Vector2Add(c, Vector2Scale(dir, 12));
    if (!Sees(c, muzzle) || world::CircleHitsSolid(map, muzzle, w.radius)) muzzle = c;
    float scale = 1;
    const float missing = 1 - std::clamp(f.hp / f.stats.maxHp, 0.0f, 1.0f);
    scale *= 1 + f.stats.fury * (f.stats.Has(C_Berserker) && f.adrenaline > 0 ? 1.0f : missing);
    if (f.stats.lastBullet && f.ammo[f.hand] == 1) scale *= 3;
    const int count = w.pellets + f.stats.extraShots * (w.pellets > 3 ? 2 : 1);
    const float spread = w.spread * f.stats.spread + (count > 1 && w.pellets == 1 ? .05f * (count - 1) : 0);
    for (int i = 0; i < count; ++i) {
        const float fan = count > 1 ? (static_cast<float>(i) / (count - 1) * 2 - 1) * spread + rng.Signed() * spread * .18f : rng.Signed() * spread;
        SpawnShot(slot, id, muzzle, Vector2Rotate(dir, fan), scale, false, false);
    }
    f.muzzle = .06f;
    if (w.flags & WF_Kick) Push(slot, Vector2Scale(dir, -std::min(230.0f, w.damage * w.pellets * 2.1f) * (w.cooldown < .1f ? .25f : 1.0f)));
    if (!(f.stats.Has(C_LeadStorm) && rng.Chance(.3f))) --f.ammo[f.hand];
}

void Match::ApplyElement(int victim, Element element, int owner, float damage) {
    Fighter& v = fighters[victim];
    if (!v.alive || element == Element::None) return;
    const Stats& s = fighters[owner].stats;
    switch (element) {
        case Element::Fire:
            if (v.frozen > 0 && s.Has(C_ThermalShock)) { v.frozen = 0; Explode(v.Center(), 44, 26 * s.elementPower, owner, 160, -1); }
            v.burn = 3; v.burnOwner = static_cast<int8_t>(owner); v.burnPower = s.elementPower; break;
        case Element::Ice: v.frozen = std::max(v.frozen, 1.5f * std::sqrt(s.elementPower)); break;
        case Element::Poison:
            v.poison = 5; v.poisonStacks = std::min(4, v.poisonStacks + 1); v.poisonOwner = static_cast<int8_t>(owner); v.poisonPower = s.elementPower; break;
        case Element::Shock: v.shocked = .3f; ChainShock(victim, owner, std::max(6.0f, damage * .4f) * s.elementPower); break;
        default: break;
    }
}

void Match::ChainShock(int from, int owner, float damage) {
    const Stats& s = fighters[owner].stats;
    const bool super = s.Has(C_Superconductor);
    uint16_t visited = static_cast<uint16_t>((1u << from) | (1u << owner));
    Vector2 at = fighters[from].Center();
    for (int i = 0; i < s.chain; ++i) {
        const int next = NearestEnemy(at, owner, 100, true, visited);
        if (next < 0) break;
        visited |= static_cast<uint16_t>(1u << next);
        const Vector2 to = fighters[next].Center();
        Emit(EventType::Chain, owner, next, at, to);
        if (super) fighters[next].frozen = std::max(fighters[next].frozen, 1.2f);
        Hurt(next, damage * (super ? 2.0f : 1.0f), owner, at, 0, -1);
        at = to;
    }
}

void Match::Explode(Vector2 at, float radius, float damage, int owner, float knock, int weapon, uint32_t flags) {
    Emit(EventType::Blast, owner, (flags & WF_Pull) ? 1 : 0, at, {}, radius);
    for (int i = 0; i < kMaxFighters; ++i) {
        Fighter& f = fighters[i];
        if (!f.active || !f.alive) continue;
        const Vector2 c = f.Center();
        const float d = Vector2Distance(at, c);
        if (d > radius + 6 || !Sees(at, c)) continue;
        const float falloff = 1 - .55f * std::clamp(d / radius, 0.0f, 1.0f);
        const Vector2 away = d > 1 ? SafeDirection(Vector2Subtract(c, at)) : Vector2{0, -1};
        if (i == owner) {  // no self damage: explosive jumps are a movement tool
            if (!(flags & WF_Pull)) Push(i, Vector2Scale(Vector2{away.x, away.y - .35f}, knock * 1.5f * falloff));
            continue;
        }
        if (f.shieldUp && f.shield > 0 && Blocks(f, Vector2Add(c, Vector2Scale(away, -12)), 0)) {
            f.shield -= damage * falloff; f.shieldQuiet = 0;
            Emit(EventType::Block, i, owner, c);
            continue;
        }
        const bool pull = (flags & WF_Pull) != 0;
        Hurt(i, damage * falloff, owner, pull ? Vector2Add(c, away) : at, knock * falloff, weapon);
    }
}

void Match::HitWithShot(Shot& p, int victim) {
    Fighter& v = fighters[victim];
    Fighter& a = fighters[p.owner];
    p.hitMask |= static_cast<uint16_t>(1u << victim);
    if (Blocks(v, p.pos, p.radius)) {
        v.shield -= p.damage; v.shieldQuiet = 0;
        Emit(EventType::Block, victim, p.owner, p.pos);
        if (v.stats.Has(C_SpikeWall) && v.spikeLock <= 0) {
            v.spikeLock = .5f;
            Emit(EventType::Spikes, victim, 0, v.Center(), {}, 60);
            for (int i = 0; i < kMaxFighters; ++i)
                if (i != victim && fighters[i].active && fighters[i].alive && Vector2Distance(fighters[i].Center(), v.Center()) < 60)
                    Hurt(i, 24, victim, v.Center(), 120, -1);
        }
        if (v.shield > 0 && p.blast <= 0 && rng.Chance(v.stats.mirror)) {
            const bool perfect = v.stats.Has(C_InfiniteMirror);
            const float speed = Vector2Length(p.vel);
            Vector2 back = Vector2Negate(SafeDirection(p.vel));
            if (perfect) { const int t = NearestEnemy(v.Center(), victim, 420, true); if (t >= 0) back = SafeDirection(Vector2Subtract(fighters[t].Center(), v.Center())); }
            else back = SafeDirection(Vector2Subtract(v.aim, v.Center()));
            p.owner = static_cast<int8_t>(victim); p.vel = Vector2Scale(back, speed); p.hitMask = static_cast<uint16_t>(1u << victim);
            p.damage *= perfect ? 2.0f : 1.0f; p.life = std::max(p.life, .7f); p.returning = false;
            p.pos = Vector2Add(v.Center(), Vector2Scale(back, 14));
            // Clients replace the old bullet with the reflected one.
            Emit(EventType::ShotEnd, victim, 1, p.pos, {}, 0, 0, p.id);
            p.id = nextId_++;
            Emit(EventType::ShotSpawn, victim, p.weapon, p.pos, p.vel, p.life, static_cast<int>(p.element) << 2, p.id);
            events.back().extra = ShotExtra(p);
            return;
        }
        if (v.stats.mirror > 0 || p.blast <= 0) { p.blast = 0; p.flags &= ~static_cast<uint32_t>(WF_Split); }
        p.life = 0;
        return;
    }
    if (v.invulnerable > 0 || (v.stats.dashGhost && v.body.dashTime > 0)) return;
    float damage = p.damage;
    if (p.flags & WF_Grow) damage *= 1 + std::min(.8f, p.age * 1.1f);
    if (a.stats.Has(C_Marksman)) damage *= 1 + .8f * std::clamp(Vector2Distance(p.start, p.pos) / 420, 0.0f, 1.0f);
    if (p.blast <= 0) {
        const Vector2 from = (p.flags & WF_Pull) ? Vector2Add(v.Center(), p.vel) : Vector2Subtract(p.pos, Vector2Scale(SafeDirection(p.vel), 20));
        Hurt(victim, damage, p.owner, from, p.knock, p.weapon, p.crit);
    }
    ApplyElement(victim, p.element, p.owner, damage);
    if (p.blast > 0) { p.life = 0; return; }
    if (p.pierce > 0) { --p.pierce; p.damage *= .85f; } else p.life = 0;
}

void Match::SteerShot(Shot& p, float dt) {
    if ((p.flags & WF_Boomerang) && p.age > .55f && p.owner >= 0) {
        if (!p.returning) { p.returning = true; p.hitMask = 0; }
        const Vector2 to = SafeDirection(Vector2Subtract(fighters[p.owner].Center(), p.pos));
        p.vel = Vector2Lerp(p.vel, Vector2Scale(to, Weapon(p.weapon).speed * 1.1f), std::min(1.0f, 7 * dt));
        return;
    }
    if (p.homing > 0 && !p.stuck) {
        const int t = NearestEnemy(p.pos, p.owner, 170, false, p.hitMask);
        if (t >= 0) {
            const float speed = Vector2Length(p.vel);
            const Vector2 now = SafeDirection(p.vel), want = SafeDirection(Vector2Subtract(fighters[t].Center(), p.pos));
            const float angle = std::atan2(now.x * want.y - now.y * want.x, Vector2DotProduct(now, want));
            if (std::fabs(angle) < 1.9f) p.vel = Vector2Scale(Vector2Rotate(now, std::clamp(angle, -p.homing * dt, p.homing * dt)), speed);
        }
    }
    if ((p.flags & WF_Accel) && Vector2Length(p.vel) < 900) p.vel = Vector2Scale(p.vel, 1 + 2.2f * dt);
    if (p.flags & WF_Grow) p.radius = std::min(p.radius + 4.5f * dt, 14.0f);
    if (p.flags & WF_Pull) {
        for (int i = 0; i < kMaxFighters && !replica_; ++i) {
            Fighter& f = fighters[i];
            if (i == p.owner || !f.active || !f.alive || f.human) continue;  // people feel the final pull
            const Vector2 d = Vector2Subtract(p.pos, f.Center());
            if (Vector2LengthSqr(d) < 80 * 80) f.body.vel = Vector2Add(f.body.vel, Vector2Scale(SafeDirection(d), 620 * dt));
        }
    }
}

bool Match::MoveShot(Shot& p, float dt) {
    if (p.stuck) return true;
    p.vel.y += p.gravity * dt;
    Vector2 step = Vector2Scale(p.vel, dt);
    if (p.flags & WF_Wave) {
        const Vector2 d = SafeDirection(p.vel);
        const float wave = std::cos(p.age * 15) * 150 * dt;
        // Rise first, and slide along the floor instead of dying on it.
        const float side = d.x >= 0 ? -1.0f : 1.0f;
        const Vector2 waved = Vector2Add(step, {-d.y * wave * side, d.x * wave * side});
        if (!world::CircleHitsSolid(map, Vector2Add(p.pos, waved), std::min(p.radius, 3.0f))) step = waved;
    }
    const float r = std::min(p.radius, 3.0f);  // large shots still fit through doors
    auto blocked = [&](Vector2 at) { return world::CircleHitsSolid(map, at, r); };
    const bool ghost = (p.flags & WF_Boomerang) && p.returning;
    if (ghost) { p.pos = Vector2Add(p.pos, step); return true; }
    const bool hitX = blocked({p.pos.x + step.x, p.pos.y});
    const bool hitY = blocked({p.pos.x, p.pos.y + step.y});
    if (!hitX && !hitY && !blocked(Vector2Add(p.pos, step))) { p.pos = Vector2Add(p.pos, step); return true; }
    if (p.flags & WF_Mine) { p.stuck = true; p.vel = {}; p.gravity = 0; return true; }
    if (p.flags & WF_Boomerang) { p.age = std::max(p.age, .56f); p.vel = Vector2Negate(p.vel); return true; }
    if (p.bounces <= 0) return false;
    --p.bounces;
    if (hitX || !hitY) p.vel.x = -p.vel.x;
    if (hitY || !hitX) p.vel.y = -p.vel.y * (p.gravity > 0 ? .8f : 1.0f);
    p.hitMask = 0;
    if (p.owner >= 0 && fighters[p.owner].stats.Has(C_Pinball)) {
        p.damage *= 1.3f;
        const int t = NearestEnemy(p.pos, p.owner, 260, true);
        if (t >= 0) p.vel = Vector2Scale(SafeDirection(Vector2Subtract(fighters[t].Center(), p.pos)), Vector2Length(p.vel));
    }
    return true;
}

void Match::EndShot(Shot& p) {
    // May add shots and invalidate references: work on a copy.
    const Shot s = p;
    if (s.blast > 0) {
        const float grow = (s.flags & WF_Grow) ? 1 + std::min(.8f, s.age * 1.1f) : 1.0f;
        Explode(s.pos, s.blast, s.damage * grow, s.owner, std::max(s.knock, 120.0f), s.weapon, s.flags);
    }
    if ((s.flags & WF_Split) && !s.fragment) {
        const int n = 6;
        const Vector2 at = Vector2Subtract(s.pos, Vector2Scale(SafeDirection(s.vel), 5));
        for (int i = 0; i < n; ++i) SpawnShot(s.owner, s.weapon, at, Vector2Rotate({0, -1}, (i - (n - 1) * .5f) * .75f), .45f, true, false);
    }
}

void Match::StepShots(float dt) {
    const size_t count = shots.size();
    for (size_t i = 0; i < count; ++i) {
        shots[i].age += dt; shots[i].life -= dt;
        SteerShot(shots[i], dt);
        if (shots[i].stuck) {
            const int near = shots[i].age > .5f ? NearestEnemy(shots[i].pos, shots[i].owner, 30, false) : -1;
            if (near >= 0) shots[i].life = 0;
        }
        const int steps = std::clamp(static_cast<int>(std::ceil(Vector2Length(shots[i].vel) * dt / 4)), 1, 10);
        bool wall = false, direct = false;
        for (int n = 0; n < steps && shots[i].life > 0 && !wall; ++n) {
            Shot& p = shots[i];
            wall = !MoveShot(p, dt / steps);
            if (p.returning && Vector2Distance(p.pos, fighters[p.owner].Center()) < 12) { p.life = 0; break; }
            for (int t = 0; t < kMaxFighters && shots[i].life > 0; ++t) {
                const Fighter& f = fighters[t];
                if (t == shots[i].owner || !f.active || !f.alive || ((shots[i].hitMask >> t) & 1u)) continue;
                const bool body = CheckCollisionCircleRec(shots[i].pos, shots[i].radius, BodyRect(f.body));
                if (!body && !Blocks(f, shots[i].pos, shots[i].radius)) continue;
                HitWithShot(shots[i], t);  // may push new shots through elements or combos
                direct = true;
            }
        }
        if (wall) shots[i].life = 0;
        if (shots[i].life <= 0) {
            if (direct) Emit(EventType::ShotEnd, 0, 0, shots[i].pos, {}, 0, 0, shots[i].id);
            EndShot(shots[i]);
            shots[i].life = 0;
        }
    }
    shots.erase(std::remove_if(shots.begin(), shots.end(), [](const Shot& p) { return p.life <= 0; }), shots.end());
}

void Match::SpawnReplicaShot(const Event& e) {
    const WeaponDef& w = Weapon(e.b);
    Shot p;
    p.id = e.id; p.weapon = e.b; p.owner = static_cast<int8_t>(std::min<int>(e.a, kMaxFighters - 1));
    p.pos = p.start = e.pos; p.vel = e.vel; p.life = e.value; p.gravity = w.gravity;
    p.fragment = e.c & 1; p.drone = (e.c & 2) != 0; p.element = static_cast<Element>((e.c >> 2) & 7); p.crit = (e.c & 32) != 0; p.blast = (e.c & 64) ? std::max(30.0f, w.blast) : 0;
    p.flags = p.fragment ? w.flags & ~static_cast<uint32_t>(WF_Split | WF_Boomerang | WF_Mine) : w.flags;
    p.bounces = e.extra & 15; p.homing = ((e.extra >> 4) & 15) * .5f; p.radius = (e.extra >> 8) / 8.0f;
    shots.push_back(p);
}

void Match::EndReplicaShot(uint16_t id) {
    shots.erase(std::remove_if(shots.begin(), shots.end(), [id](const Shot& p) { return p.id == id; }), shots.end());
}

uint32_t Match::AcceptRemoteBody(Fighter& f, const FighterInput& in, float dt) {
    // Dash charges and jumps only matter to the HUD of that player; the host
    // checks that the reported path is possible and derives what happened.
    f.remoteGap = std::min(f.remoteGap + dt, 1.0f);
    if (in.epoch != f.epoch) return 0;  // still describes the body before a respawn
    const float moved = Vector2Distance(in.pos, f.body.pos);
    if (moved > 40 + 1000 * f.remoteGap) { ++f.epoch; return 0; }  // impossible: send it back
    if (moved > .01f) f.remoteGap = 0;
    const bool wasDashing = f.body.dashTime > 0;
    f.body.pos = in.pos; f.body.vel = in.vel;
    world::ClampToMap(map, f.body.pos);
    f.body.onGround = in.ground; f.body.climbing = in.climbing; f.body.dashTime = in.dashing ? .05f : 0;
    if (in.move > .01f) f.body.facing = 1; else if (in.move < -.01f) f.body.facing = -1;
    uint32_t ev = 0;
    constexpr uint32_t bits[6] = {BE_Jump, BE_AirJump, BE_Dash, BE_Land, BE_Pad, BE_Lava};
    for (int i = 0; i < 6; ++i) if (in.moves[i] != f.moves[i]) { ev |= bits[i]; f.moves[i] = in.moves[i]; }
    if (wasDashing && !in.dashing) ev |= BE_DashEnd;
    return ev;
}

void Match::StepFighter(int slot, const FighterInput& in, float dt) {
    Fighter& f = fighters[slot];
    f.aim = in.aim;
    for (float* t : {&f.hurt, &f.muzzle, &f.adrenaline, &f.invulnerable, &f.frozen, &f.shocked, &f.stompLock, &f.spikeLock, &f.contactLock, &f.lavaLock, &f.fireCooldown}) *t = Falling(*t, dt);

    // Movement
    Stats moving = f.stats;
    if (f.adrenaline > 0) moving.speed *= 1.3f;
    const float slow = (f.frozen > 0 ? .5f : 1.0f) * (f.shieldUp ? .72f : 1.0f);
    const Vector2 before = f.Center();
    const float fall = f.body.vel.y;
    const uint32_t ev = in.remote ? AcceptRemoteBody(f, in, dt) : MoveBody(map, f.body, in, moving, slow, dt);
    if (ev) Emit(EventType::Body, slot, static_cast<int>(ev), f.Center());
    if ((ev & BE_AirJump) && f.stats.Has(C_Kangaroo)) Explode({f.Center().x, f.Center().y + 8}, 42, 18, slot, 40, -1);
    if ((ev & BE_Lava) && f.lavaLock <= 0) { f.lavaLock = .3f; Hurt(slot, 16, -1, before, 0, -1); if (!f.alive) return; }
    if ((ev & BE_DashEnd) && f.stats.Has(C_Comet)) Explode(f.Center(), 46, 28, slot, 90, -1);
    if ((ev & BE_Land) && f.stats.Has(C_Meteor) && fall > 300) Explode({f.Center().x, f.Center().y + 6}, 52, 34, slot, 60, -1);

    // Bodies against bodies: dash trail, stomp and spiked shield.
    for (int i = 0; i < kMaxFighters; ++i) {
        Fighter& o = fighters[i];
        if (i == slot || !o.active || !o.alive) continue;
        if (f.body.dashTime > 0 && f.stats.dashFire && Vector2Distance(o.Center(), f.Center()) < 18 && o.burn < 2.5f) {
            ApplyElement(i, Element::Fire, slot, 0); Hurt(i, 12, slot, before, 60, -1);
        }
        if (f.stats.stomp > 0 && f.stompLock <= 0 && fall > 120 && CheckCollisionRecs(BodyRect(f.body), BodyRect(o.body)) && before.y < o.Center().y - 5) {
            f.stompLock = .35f; f.body.vel.y = -260;
            if (f.human) Emit(EventType::Impulse, slot, 1, f.Center(), {0, -260});
            Hurt(i, f.stats.stomp, slot, before, 40, -1);
        }
        if (f.shieldUp && f.stats.shieldSpikes > 0 && f.contactLock <= 0 && Blocks(f, o.Center(), 8)) {
            f.contactLock = .4f; Hurt(i, f.stats.shieldSpikes, slot, f.Center(), 170, -1);
        }
        if (!f.alive) return;
    }

    // Lasting effects tick twice a second.
    f.burn = Falling(f.burn, dt); f.poison = Falling(f.poison, dt);
    if (f.poison <= 0) f.poisonStacks = 0;
    f.elementTick += dt;
    if (f.elementTick >= .5f) {
        f.elementTick -= .5f;
        if (f.burn > 0 && f.burnOwner >= 0) {
            const int owner = f.burnOwner;
            Hurt(slot, 3.6f * f.burnPower, owner, f.Center(), 0, -1);
            if (fighters[owner].stats.Has(C_Inferno))
                for (int i = 0; i < kMaxFighters; ++i)
                    if (i != slot && i != owner && fighters[i].active && fighters[i].alive && fighters[i].burn <= 0 && Vector2Distance(fighters[i].Center(), f.Center()) < 56) ApplyElement(i, Element::Fire, owner, 0);
        }
        if (f.alive && f.poison > 0 && f.poisonOwner >= 0) {
            const int owner = f.poisonOwner;
            Hurt(slot, 1.7f * f.poisonStacks * f.poisonPower, owner, f.Center(), 0, -1);
            if (fighters[owner].stats.Has(C_Plague))
                for (int i = 0; i < kMaxFighters; ++i)
                    if (i != slot && i != owner && fighters[i].active && fighters[i].alive && fighters[i].poison <= 0 && Vector2Distance(fighters[i].Center(), f.Center()) < 64) ApplyElement(i, Element::Poison, owner, 0);
        }
        if (!f.alive) return;
    }
    if (Vector2Distance(f.Center(), zone.center) > zone.radius) {
        f.hp -= zone.Damage() * dt; f.shieldQuiet = 0;
        if (f.hp <= 0) { Die(slot, f.lastHitBy, -1); if (!f.alive) return; }
    }
    f.hp = std::min(f.stats.maxHp, f.hp + f.stats.regen * dt);

    // Shield
    if (f.shield <= 0 && f.shieldBroken <= 0) { f.shield = 0; f.shieldBroken = 7 / f.stats.shieldRegen; Emit(EventType::ShieldBreak, slot, 0, f.Center()); }
    if (f.shieldBroken > 0) { f.shieldBroken -= dt; if (f.shieldBroken <= 0) { f.shieldBroken = 0; f.shield = f.stats.shieldMax * .5f; } }
    f.shieldQuiet += dt;
    if (f.shield > 0 && (f.shieldQuiet > 3.5f || (f.shieldUp && f.stats.Has(C_Fortress)))) f.shield = std::min(f.stats.shieldMax, f.shield + 9 * f.stats.shieldRegen * dt);
    f.shieldUp = in.shield && f.shield > 0 && f.shieldBroken <= 0;

    // Actions
    if (in.choose != f.last.choose) Choose(slot, in.choice);
    if (in.swap != f.last.swap && f.weapons[1 - f.hand] >= 0) {
        f.hand = static_cast<uint8_t>(1 - f.hand); f.reloadTime = 0; f.burstLeft = 0; f.fireCooldown = std::max(f.fireCooldown, .12f);
    }
    if (in.interact != f.last.interact) {
        const int chest = NearChest(slot), drop = NearDrop(slot);
        if (chest >= 0) OpenChest(slot, chest); else if (drop >= 0) TakeDrop(slot, drop);
    }
    const WeaponDef& w = Weapon(f.WeaponId());
    const int mag = MagSize(f, f.WeaponId());
    const bool wantsReload = in.reload != f.last.reload && f.ammo[f.hand] < mag;
    if (f.reloadTime <= 0 && (wantsReload || f.ammo[f.hand] <= 0)) {
        f.reloadTime = f.reloadTotal = w.reload * f.stats.reload; f.burstLeft = 0;
        Emit(EventType::Reload, slot, 0, f.Center());
    }
    if (f.reloadTime > 0) { f.reloadTime -= dt; if (f.reloadTime <= 0) { f.reloadTime = 0; f.ammo[f.hand] = static_cast<int16_t>(mag); } }
    const float rate = f.stats.fireRate * (f.adrenaline > 0 ? 1.3f : 1.0f);
    if (f.burstLeft > 0) {
        f.burstDelay -= dt;
        if (f.burstDelay <= 0 && f.ammo[f.hand] > 0 && !f.shieldUp) { Shoot(slot); --f.burstLeft; f.burstDelay = .06f / rate; }
    } else if (in.fire && !f.shieldUp && f.reloadTime <= 0 && f.fireCooldown <= 0 && f.ammo[f.hand] > 0) {
        f.fireCooldown = w.cooldown / rate; f.burstLeft = w.burst - 1; f.burstDelay = .06f / rate;
        f.invulnerable = 0;
        Shoot(slot);
    }

    // Drones
    for (int d = 0; d < std::min(3, f.stats.drones); ++d) {
        f.droneCooldown[d] -= dt * (f.stats.Has(C_Swarm) ? 2.0f : 1.0f);
        if (f.droneCooldown[d] > 0) continue;
        const float angle = time * 2 + d * 2.1f;
        const Vector2 at{f.Center().x + std::cos(angle) * 16, f.Center().y - 14 + std::sin(angle * 2) * 3};
        const int t = NearestEnemy(at, slot, 210, true);
        if (t < 0) continue;
        f.droneCooldown[d] = .95f;
        SpawnShot(slot, 0, at, SafeDirection(Vector2Subtract(fighters[t].Center(), at)), .6f, false, true);
    }
}

void Match::StepDrops(float dt) {
    for (Drop& d : drops) {
        d.age += dt;
        d.vel.y = std::min(d.vel.y + 620 * dt, 380.0f);
        const Vector2 next{d.pos.x + d.vel.x * dt, d.pos.y + d.vel.y * dt};
        const int tx = static_cast<int>(std::floor(d.pos.x / kTile)), oldRow = static_cast<int>(std::floor((d.pos.y + 6) / kTile)), row = static_cast<int>(std::floor((next.y + 6) / kTile));
        const bool lands = d.vel.y > 0 && (world::IsSolid(map, tx, row) || (row > oldRow && world::IsPlatform(map, tx, row)));
        if (lands) { d.vel = {}; d.pos.y = row * kTile - 6.01f; }
        else { d.pos.y = next.y; if (!world::CircleHitsSolid(map, {next.x, d.pos.y}, 3)) d.pos.x = next.x; else d.vel.x = 0; if (world::CircleHitsSolid(map, d.pos, 2) && d.vel.y < 0) d.vel.y = 0; }
    }
    if (replica_) return;
    for (size_t i = 0; i < drops.size();) {
        bool taken = drops[i].age > 60;
        if (drops[i].weapon < 0 && drops[i].age > .3f)
            for (int s = 0; s < kMaxFighters && !taken; ++s) {
                Fighter& f = fighters[s];
                if (!f.active || !f.alive || f.hp >= f.stats.maxHp || Vector2Distance(f.Center(), drops[i].pos) > 16) continue;
                f.hp = std::min(f.stats.maxHp, f.hp + 25); taken = true;
                Emit(EventType::Heal, s, 0, drops[i].pos);
            }
        if (taken) drops.erase(drops.begin() + static_cast<std::ptrdiff_t>(i)); else ++i;
    }
}

void Match::StepZone(float dt) {
    zone.timer -= dt;
    if (zone.shrinking) {
        const float t = 1 - std::clamp(zone.timer / zone.duration, 0.0f, 1.0f);
        zone.radius = Lerp(zone.fromRadius, zone.nextRadius, t);
        zone.center = Vector2Lerp(zone.fromCenter, zone.nextCenter, t);
        if (zone.timer > 0) return;
        zone.shrinking = false; ++zone.phase;
        zone.timer = zone.duration = zone.phase >= 6 ? 1e6f : 16.0f;
        return;
    }
    if (zone.timer > 0 || zone.phase >= 6) return;
    constexpr float factor[] = {.62f, .62f, .6f, .55f, .5f, 0};
    zone.fromCenter = zone.center; zone.fromRadius = zone.radius;
    zone.nextRadius = zone.radius * factor[zone.phase];
    // Close around a place where people can actually stand.
    const auto& area = nav.MainArea();
    zone.nextCenter = zone.center;
    for (int t = 0; t < 40 && !area.empty(); ++t) {
        const auto c = nav.Cell(area[rng.Range(0, static_cast<int>(area.size()) - 1)]);
        const Vector2 p{c.x * kTile + 8, c.y * kTile + 8};
        if (Vector2Distance(p, zone.center) <= std::max(20.0f, zone.radius - zone.nextRadius) * .8f) { zone.nextCenter = p; break; }
    }
    zone.shrinking = true;
    zone.timer = zone.duration = 24 - zone.phase * 2.0f;
    Emit(EventType::ZonePhase, zone.phase, 0, zone.nextCenter, {}, zone.nextRadius);
    // Golden chests fall inside the next circle: a reason to fight for it.
    if (zone.phase < 4 && chests.size() < 60) {
        std::vector<int> inside;
        for (int n : area) { const auto c = nav.Cell(n); if (Vector2Distance({c.x * kTile + 8, c.y * kTile + 8}, zone.nextCenter) < zone.nextRadius * .85f) inside.push_back(n); }
        for (int k = 0; k < 2 && !inside.empty(); ++k) {
            const auto c = nav.Cell(inside[rng.Range(0, static_cast<int>(inside.size()) - 1)]);
            chests.push_back({{c.x * kTile + 8, c.y * kTile + 8}, Rarity::Legendary, false, 0});
        }
    }
}

void Match::Step(const std::array<FighterInput, kMaxFighters>& inputs, float dt) {
    if (over) { StepReplica(dt); return; }
    time += dt;
    StepZone(dt);
    for (int i = 0; i < kMaxFighters && !over; ++i) {
        Fighter& f = fighters[i];
        if (f.active && f.respawn > 0 && (f.respawn -= dt) <= 0) Respawn(i);
        if (!f.active || !f.alive) continue;
        const FighterInput in = f.human ? inputs[i] : brain_->Think(*this, i, dt);
        StepFighter(i, in, dt);
        f.last = in;
    }
    if (!over) StepShots(dt);
    StepDrops(dt);
    for (Chest& c : chests) if (c.open) c.openTime += dt;
}

void Match::StepReplica(float dt) {
    time += dt;
    for (Shot& p : shots) {
        p.age += dt; p.life -= dt;
        SteerShot(p, dt);
        const int steps = std::clamp(static_cast<int>(std::ceil(Vector2Length(p.vel) * dt / 4)), 1, 10);
        for (int n = 0; n < steps && p.life > 0; ++n) if (!MoveShot(p, dt / steps)) p.life = 0;
    }
    shots.erase(std::remove_if(shots.begin(), shots.end(), [](const Shot& p) { return p.life <= 0; }), shots.end());
    for (Fighter& f : fighters) for (float* t : {&f.hurt, &f.muzzle, &f.invulnerable, &f.burn, &f.poison, &f.frozen, &f.shocked}) *t = Falling(*t, dt);
    for (Drop& d : drops) d.age += dt;
    for (Chest& c : chests) if (c.open) c.openTime += dt;
    if (zone.shrinking) {
        zone.timer = std::max(0.0f, zone.timer - dt);
        const float t = 1 - std::clamp(zone.timer / zone.duration, 0.0f, 1.0f);
        zone.radius = Lerp(zone.fromRadius, zone.nextRadius, t);
        zone.center = Vector2Lerp(zone.fromCenter, zone.nextCenter, t);
    } else zone.timer = std::max(0.0f, zone.timer - dt);
}

}  // namespace ac::royale
