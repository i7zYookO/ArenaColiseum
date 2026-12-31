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
float Falling(float value, float dt) { return std::max(0.0f, value - dt); }
uint16_t ShotExtra(const Shot& p) {
    return static_cast<uint16_t>(std::clamp(p.bounces, 0, 15) | (std::clamp(static_cast<int>(p.homing * 2), 0, 15) << 4) | (std::clamp(static_cast<int>(p.radius * 8), 1, 255) << 8));
}
char TileUnder(const world::Map& map, Vector2 p) {
    return world::TileAt(map, static_cast<int>(std::floor(p.x / kTile)), static_cast<int>(std::floor(p.y / kTile)));
}
}  // namespace

uint32_t MoveBody(const world::Map& map, Body& b, const FighterInput& in, const Stats& s, float slow, float dt) {
    // About 7 tiles up and 10 across without any upgrade.
    constexpr float kSpeed = 130, kAir = 1.25f, kFall = 1.3f, kMaxFall = 470, kJump = 412;
    const float kGravity = 740 * s.gravity;
    uint32_t events = 0;
    const float wish = std::clamp(in.move, -1.0f, 1.0f);
    if (wish > .01f) b.facing = 1; else if (wish < -.01f) b.facing = -1;
    const float maxSpeed = kSpeed * s.speed * slow * (b.onGround || b.climbing ? 1.0f : kAir);
    const bool jumpPressed = in.jump && !b.jumpHeld;
    const bool dashPressed = in.dash && !b.dashHeld;
    b.jumpHeld = in.jump; b.dashHeld = in.dash;
    const Vector2 center = b.Center();

    // Dash charges refill one by one.
    if (b.dashes < s.dashCharges) {
        b.dashCooldown -= dt;
        if (b.dashCooldown <= 0) { ++b.dashes; b.dashCooldown = kDashRefill * s.dashCooldown; }
    } else { b.dashes = s.dashCharges; b.dashCooldown = b.dashes ? kDashRefill * s.dashCooldown : 0; }  // the first one is ready at once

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
        if (!in.jump && b.vel.y < 0) g *= 2.3f;  // a tap is a hop, holding is the whole jump
        if (s.gravity <= 0) {  // floating: jump and down push the body, otherwise it drifts
            const float push = in.jump ? -165.0f : in.down ? 165.0f : 0.0f;
            b.vel.y = Approach(b.vel.y, push, push != 0 ? 3.5f : .6f, dt);
        } else b.vel.y = std::min(b.vel.y + g * dt, kMaxFall);
        if (b.wallDir) b.vel.y = std::min(b.vel.y, 85.0f);
        if (s.glide && in.jump && b.vel.y > 55) b.vel.y = Approach(b.vel.y, 55, 14, dt);
    }

    if (s.carryRate > 0) {  // water and wind are stronger than the legs
        b.vel.x = Approach(b.vel.x, s.carry.x, s.carryRate, dt);
        if (!(s.carry.y < 0 && b.vel.y < s.carry.y)) b.vel.y = Approach(b.vel.y, s.carry.y, s.carryRate, dt);
        if (s.carryRate > 5) b.climbing = false;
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
    if ((under == '~' || feet.y > s.lavaY) && b.vel.y >= -50) { b.vel.y = -430; b.airJumps = s.jumps - 1; b.onGround = false; events |= BE_Lava; }
    return events;
}

void Track::Add(const Point& p) {
    if (count && p.time <= points[static_cast<size_t>(count) - 1].time) return;
    if (count == static_cast<int>(points.size())) { std::move(points.begin() + 1, points.end(), points.begin()); --count; }
    points[static_cast<size_t>(count++)] = p;
}

bool Track::At(double time, Point& out) const {
    if (!count) return false;
    int k = count - 1;
    while (k > 0 && points[static_cast<size_t>(k)].time > time) --k;
    out = points[static_cast<size_t>(k)];
    if (k == count - 1) {  // nothing newer yet: keep going a little
        const float ahead = std::clamp(static_cast<float>(time - out.time), 0.0f, .12f);
        out.pos = Vector2Add(out.pos, Vector2Scale(out.vel, ahead));
        return true;
    }
    if (time <= out.time) return true;
    const Point& b = points[static_cast<size_t>(k) + 1];
    if (Vector2Distance(out.pos, b.pos) > 120) return true;  // it was moved, not walking
    const float t = static_cast<float>((time - out.time) / (b.time - out.time));
    out.pos = Vector2Lerp(out.pos, b.pos, t); out.vel = Vector2Lerp(out.vel, b.vel, t);
    float turn = std::fmod(b.angle - out.angle + 3 * PI, 2 * PI) - PI; if (turn < -PI) turn += 2 * PI;
    out.angle += turn * t;
    return true;
}

Match::Match() : brain_(std::make_unique<BotBrain>()) {}
Match::~Match() = default;

int Match::MagSize(const Fighter& f, int weapon) const {
    return std::max(1, static_cast<int>(std::lround(Weapon(weapon).mag * f.stats.mag)));
}

Outfit Match::RandomOutfit(Rng& rng) {
    const int set = rng.Range(0, kCharacterCount - 1), other = rng.Range(0, kCharacterCount - 1), legs = rng.Range(0, kCharacterCount - 1), skin = rng.Range(0, kSkinCount * 2);
    Outfit o = Outfit::Set(set);
    if (rng.Chance(.5f)) { o.chest = static_cast<uint8_t>(other); o.legs = static_cast<uint8_t>(legs); }
    o.skin = static_cast<uint8_t>(skin < kSkinCount ? skin : 0);
    return o;
}

void Match::Start(const Arena& arena, const MatchConfig& cfgIn, const std::vector<PlayerEntry>& humans, bool replica) {
    static const char* const kBotNames[kContestants] = {"Bruto", "Lince", "Magma", "Tuerca", "Sombra", "Pixel", "Cobalto", "Nopal", "Rayito", "Chispas",
        "Colmena", "Zafiro", "Tizne", "Trueno", "Ñandú", "Vudú", "Kiwi", "Titán", "Mezcal", "Neblina", "Coyote", "Ajolote", "Canela", "Machete", "Relámpago",
        "Jaguar", "Tlacuache", "Pólvora", "Cascabel", "Obsidiana", "Fénix", "Tornillo", "Panqué", "Chamuco", "Huracán", "Alebrije", "Colibrí", "Cometa", "Grillo", "Tequila",
        "Piraña", "Búho", "Ceniza", "Ámbar", "Lobo", "Dinamita", "Mapache", "Pantera", "Quetzal", "Rufián", "Sable", "Tiburón", "Ultra", "Víbora", "Wasabi",
        "Xolo", "Yunque", "Zorro", "Araña", "Bombón", "Cactus", "Dragón", "Eclipse", "Flecha", "Gavilán", "Halcón", "Iguana", "Jalapeño", "Karma", "Lava",
        "Mango", "Nitro", "Oso", "Pimienta", "Quásar", "Ráfaga", "Salsa", "Tornado", "Uranio", "Volcán", "Atómico", "Yeti", "Zombi", "Aguijón", "Bisonte",
        "Ciclón", "Duende", "Erizo", "Faro", "Gorila", "Hacha", "Imán", "Jabalí", "Kraken", "Limón", "Martillo", "Ninja", "Ogro", "Pulpo", "Rey"};
    config = cfgIn; theme = arena.theme; map = arena.map; replica_ = replica;
    nav.Build(map);
    rng = Rng(cfgIn.seed * 2654435761u + 77u);
    fighters = {}; shots.clear(); chests.clear(); drops.clear(); events.clear();
    time = 0; over = false; winner = -1; nextId_ = 1; zone = {}; hazard = {};
    meteors_.clear(); nextHazard_ = 30; hazardTick_ = navOld_ = 0; creatureT_ = 20; lastHazard_ = colossi_ = 0; pastHazards_.clear();
    tracks.assign(replica ? kMaxFighters : 0, Track{});
    god = endlessAmmo = sleepers = false; lag = {};
    brain_->Reset();

    // Everything below uses only the seed, so clients build the same chests.
    const float w = world::MapWidth(map) * kTile, h = world::MapHeight(map) * kTile;
    const GameMode mode = config.mode;
    std::vector<Vector2> spawns;
    const int total = std::clamp(cfgIn.totalFighters, mode == GameMode::Test ? 1 : 2, MostFighters(mode)), room = std::max(total, 12);
    if (mode == GameMode::Chaos) {  // everybody arrives from the edges and fights towards the centre
        spawns = nav.SpreadPoints(room > 30 ? room * 5 / 4 : room * 3, rng);
        auto edge = [&](Vector2 p) { return std::max(std::fabs(p.x / w - .5f), std::fabs(p.y / h - .5f) * .7f); };
        std::stable_sort(spawns.begin(), spawns.end(), [&](Vector2 a, Vector2 b) { return edge(a) > edge(b); });
        spawns.resize(std::min<size_t>(spawns.size(), room));
        for (int i = static_cast<int>(spawns.size()) - 1; i > 0; --i) std::swap(spawns[i], spawns[rng.Range(0, i)]);
    } else spawns = nav.SpreadPoints(room, rng);
    if (mode == GameMode::Chaos || mode == GameMode::Test) {
        const Vector2 middle = Middle();
        const int chestCount = std::clamp(nav.NodeCount() / 42, 16, 34) + std::max(0, total - 12) * 2 / 5;  // a crowd needs more
        std::vector<Vector2> places = nav.SpreadPoints(chestCount, rng, spawns);
        auto far = [&](Vector2 p) { return std::hypot((p.x - middle.x) / w, (p.y - middle.y) / h * .8f); };
        std::stable_sort(places.begin(), places.end(), [&](Vector2 a, Vector2 b) { return far(a) < far(b); });
        // The closer to the centre, the better the chest.
        for (size_t i = 0; i < places.size(); ++i) {
            const float t = far(places[i]), roll = rng.Unit();
            const Rarity r = i < 2 ? Rarity::Legendary : t < .2f ? (roll < .7f ? Rarity::Epic : Rarity::Rare) : t < .34f ? (roll < .25f ? Rarity::Epic : roll < .75f ? Rarity::Rare : Rarity::Common) : (roll < .75f ? Rarity::Common : roll < .97f ? Rarity::Rare : Rarity::Epic);
            chests.push_back({places[i], r, false, 0, false});
        }
    }
    // Gun Game: the same ladder for everybody, better and better.
    constexpr Rarity steps[kLadder] = {Rarity::Common, Rarity::Common, Rarity::Common, Rarity::Uncommon, Rarity::Uncommon, Rarity::Uncommon, Rarity::Uncommon, Rarity::Rare, Rarity::Rare, Rarity::Rare, Rarity::Rare, Rarity::Epic, Rarity::Epic, Rarity::Epic, Rarity::Legendary};
    for (int i = 0; i < kLadder; ++i) {
        std::vector<uint8_t> options;
        for (int k = 1; k < kWeaponCount; ++k) if (Weapon(k).rarity == steps[i] && std::find(ladder.begin(), ladder.begin() + i, k) == ladder.begin() + i) options.push_back(static_cast<uint8_t>(k));
        ladder[i] = i ? options[rng.Range(0, static_cast<int>(options.size()) - 1)] : 0;
    }
    const int nameShift = rng.Range(0, kContestants - 1);
    for (int i = 0; i < total && i < static_cast<int>(spawns.size()); ++i) {
        Fighter& f = fighters[i];
        const bool person = i < static_cast<int>(humans.size()) && humans[i].active;
        f.active = f.alive = true;
        f.human = person;
        f.name = person ? humans[i].name : kBotNames[(i * 7 + nameShift) % kContestants];
        f.outfit = person ? CleanOutfit(humans[i].outfit) : RandomOutfit(rng);
        f.color = person ? humans[i].color : static_cast<uint8_t>(rng.Range(0, kColorCount - 1));
        f.body.pos = {spawns[i].x - kBodySize.x * .5f, spawns[i].y + 8 - kBodySize.y};
        f.aim = {spawns[i].x + 40, spawns[i].y};
        f.stats = ComputeStats(f.perks);
        f.hp = f.stats.maxHp; f.shield = f.stats.shieldMax;
        f.weapons = {0, -1};
        f.ammo[0] = static_cast<int16_t>(MagSize(f, 0));
        f.invulnerable = 2;
        if (mode == GameMode::Deathmatch) {
            f.weapons = {static_cast<int8_t>(rng.Range(1, kWeaponCount - 1)), static_cast<int8_t>(rng.Range(1, kWeaponCount - 1))};
            for (int k = 0; k < 2; ++k) f.ammo[k] = Weapon(f.weapons[k]).mag;
        }
    }
    if (mode == GameMode::Chaos) {  // bosses first, the strongest at the centre
        std::vector<Vector2> homes = nav.SpreadPoints(7, rng, spawns);
        homes.insert(homes.begin(), Middle());
        constexpr int kinds[] = {K_Titan, K_Queen, K_Brute, K_Guard, K_Guard, K_Guard, K_Guard, K_Guard};
        for (size_t i = 0; i < homes.size() && i < std::size(kinds); ++i) Spawn(kinds[i], homes[i]);
        events.clear();
    }
    zone.center = zone.fromCenter = zone.nextCenter = {w * .5f, h * .5f};
    zone.radius = zone.fromRadius = zone.nextRadius = std::sqrt(w * w + h * h) * .5f;
    zone.timer = zone.duration = 30;
    if (mode != GameMode::Chaos) { zone.radius = zone.fromRadius = zone.nextRadius = 4000; zone.timer = zone.duration = 1e6f; }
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
    for (int k = 0; k < 2; ++k) if (weapon > 0 && f.weapons[k] == weapon) {  // the same one again: more bullets
        f.reserve[k] = static_cast<int16_t>(std::min(9999, f.reserve[k] + MagSize(f, weapon) * 2)); return;
    }
    int hand = f.hand;
    if (f.weapons[0] == 0 && f.weapons[1] >= 0) hand = 0;     // the starter pistol goes first
    else if (f.weapons[1] < 0) hand = 1;
    else if (f.weapons[hand] > 0) DropWeapon(f.Center(), f.weapons[hand], f.ammo[hand], f.reserve[hand]);
    f.weapons[hand] = static_cast<int8_t>(weapon);
    f.reserve[hand] = static_cast<int16_t>(MagSize(f, weapon) * 3);
    f.ammo[hand] = static_cast<int16_t>(MagSize(f, weapon));
    f.hand = static_cast<uint8_t>(hand);
    f.reloadTime = 0; f.burstLeft = 0; f.fireCooldown = std::max(f.fireCooldown, .15f);
}

int Match::AliveCount() const {
    return static_cast<int>(std::count_if(fighters.begin(), fighters.end(), [](const Fighter& f) { return f.active && f.alive && !f.kind; }));
}

int Match::InPlay() const {
    return static_cast<int>(std::count_if(fighters.begin(), fighters.end(), [](const Fighter& f) { return f.active && !f.kind && (f.alive || f.respawn > 0); }));
}

void Match::Respawn(int slot) {
    Fighter& f = fighters[slot];
    const auto& area = nav.MainArea();
    Vector2 best = f.Center(); float bestScore = -1e9f;
    for (int t = 0; t < 40 && !area.empty(); ++t) {
        const auto c = nav.Cell(area[rng.Range(0, static_cast<int>(area.size()) - 1)]);
        const Vector2 p{c.x * kTile + 8, c.y * kTile + 8};
        float score = 600;
        for (int i = 0; i < kMaxFighters; ++i) if (Foes(slot, i) && fighters[i].active && fighters[i].alive) score = std::min(score, Vector2Distance(p, fighters[i].Center()));
        const Vector2 safe = zone.shrinking ? zone.nextCenter : zone.center;
        score -= std::max(0.0f, Vector2Distance(p, safe) - (zone.shrinking ? zone.nextRadius : zone.radius) * .8f) * 3;
        if (score > bestScore) { bestScore = score; best = p; }
    }
    ++f.epoch; f.remoteGap = 0;
    f.body = {}; f.body.pos = {best.x - kBodySize.x * .5f, best.y + 8 - kBodySize.y};
    f.alive = true; f.respawn = 0; f.hp = f.stats.maxHp; f.shield = f.stats.shieldMax; f.shieldBroken = 0;
    f.burn = f.poison = f.frozen = f.shocked = 0; f.poisonStacks = 0; f.lastHitBy = -1;
    if (config.mode == GameMode::Chaos) { f.weapons = {0, -1}; f.hand = 0; }
    for (int k = 0; k < 2; ++k) if (f.weapons[k] >= 0) f.ammo[k] = static_cast<int16_t>(MagSize(f, f.weapons[k]));
    f.reloadTime = 0; f.burstLeft = 0; f.invulnerable = 2;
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

int Match::NearestEnemy(Vector2 from, int self, float range, bool needSight, const Mask& ignore) const {
    // Nearest first, so that the line of sight is only checked for who matters.
    struct Near { float d; int i; };
    std::array<Near, kMaxFighters> found; int n = 0;
    for (int i = 0; i < kMaxFighters; ++i) {
        const Fighter& f = fighters[i];
        if (!f.active || !f.alive || f.hidden || !Foes(self, i) || ignore[static_cast<size_t>(i)]) continue;
        const Vector2 c = f.Center();
        if (std::fabs(c.x - from.x) > range + 80 || std::fabs(c.y - from.y) > range + 240) continue;
        const float d = f.kind == K_Colossus ? std::max(0.0f, Vector2Distance(from, f.Heart()) - 60) : Vector2Distance(from, c);
        if (d < range) found[static_cast<size_t>(n++)] = {d, i};
    }
    const auto begin = found.begin(), end = begin + n;
    if (!needSight) { const auto best = std::min_element(begin, end, [](const Near& a, const Near& b) { return a.d < b.d; }); return best == end ? -1 : best->i; }
    std::sort(begin, end, [](const Near& a, const Near& b) { return a.d < b.d; });
    for (auto it = begin; it != end; ++it) if (fighters[it->i].kind == K_Colossus || Sees(from, fighters[it->i].Center())) return it->i;
    return -1;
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

void Match::DropWeapon(Vector2 at, int weapon, int ammo, int reserve) {
    if (drops.size() >= 90) drops.erase(drops.begin());
    drops.push_back({nextId_++, static_cast<int8_t>(weapon), static_cast<int16_t>(ammo), static_cast<int16_t>(reserve), at, {rng.Signed() * 50, -120}, 0});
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
            if ((p == P_DashCooldown || p == P_DashGhost || p == P_DashFire) && !f.stats.dashCharges) continue;  // they improve a dash that is not there yet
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
    if (rng.Chance(.6f)) DropAmmo({chest.pos.x, chest.pos.y - 6});
    if (rng.Chance(.35f)) drops.push_back({nextId_++, -1, 0, 0, {chest.pos.x, chest.pos.y - 6}, {rng.Signed() * 70, -150}, 0});
    const int quality = static_cast<int>(chest.rarity) / 2;
    MakeOffer(slot, quality);
    if (chest.rarity == Rarity::Legendary) MakeOffer(slot, 3);
    if (f.stats.looter) { f.hp = std::min(f.stats.maxHp, f.hp + 25); f.shield = f.stats.shieldMax; f.shieldBroken = 0; }
}

void Match::TakeDrop(int slot, int index) {
    const Drop drop = drops[index];
    drops.erase(drops.begin() + index);
    Fighter& f = fighters[slot];
    const bool had = f.weapons[0] == drop.weapon || f.weapons[1] == drop.weapon;
    GiveWeapon(slot, drop.weapon);
    if (!had) {
        f.ammo[f.hand] = std::max<int16_t>(drop.ammo, 1);
        if (drop.reserve >= 0) f.reserve[f.hand] = drop.reserve;
    }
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
    if (attacker >= 0 && attacker != victim && !Foes(attacker, victim)) return;
    if (god && victim == 0) return;
    if (v.stats.dashGhost && v.body.dashTime > 0) return;
    amount *= v.stats.taken;
    if (config.mode == GameMode::Chaos && attacker >= 0 && attacker != victim && !v.kind) {
        amount *= config.pace;
        // A crowd shoots from everywhere. The bots hold back, most of all among
        // themselves, so there is still an arena full of them when the zone closes.
        const float crowd = std::clamp((InPlay() - 8) / 60.0f, 0.0f, 1.0f);
        if (!fighters[attacker].human) amount *= 1 - (v.human ? .4f : .74f) * crowd;
    }
    v.hp -= amount; v.hurt = .16f; v.shieldQuiet = 0;
    if (knock > 0 && v.kind < K_Brute) {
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
    if (f.kind) { Loot(slot, killer); Emit(EventType::Kill, slot, killer < 0 ? 255 : killer, f.Heart(), {}, 0, weapon < 0 ? 255 : weapon); f.alive = f.active = false; f.windup = 0; return; }
    const bool returns = CanReturn(slot) && !retiring_, chaos = config.mode == GameMode::Chaos;
    if (returns && !ReturnsAllowed()) --f.lives;
    if (chaos) f.place = InPlay();
    f.alive = false; f.hp = 0; f.shieldUp = false; ++f.deaths;
    f.respawn = !returns ? 0.0f : chaos ? 4.0f : config.mode == GameMode::GunGame ? 3.0f : 2.0f;
    if (!returns) f.offers.clear();
    Emit(EventType::Kill, slot, killer < 0 ? 255 : killer, f.Center(), {}, returns ? 0.0f : 1.0f, weapon < 0 ? 255 : weapon);
    if (chaos) for (int h = 0; h < 2; ++h) if (f.weapons[h] > 0) DropWeapon(f.Center(), f.weapons[h], Weapon(f.weapons[h]).mag, f.reserve[h]);
    if (chaos) DropAmmo(f.Center());
    drops.push_back({nextId_++, -1, 0, 0, f.Center(), {rng.Signed() * 60, -140}, 0});
    if (killer >= 0 && killer != slot) {
        Fighter& k = fighters[killer];
        if (!k.kind) ++k.kills;
        if (config.mode == GameMode::GunGame && !k.kind) {
            if (k.kills >= kLadder) { Finish(killer); return; }
            SetWeapon(killer, 0, ladder[k.kills]);
            // Every kill brings a different power: new ones first.
            std::vector<uint8_t> fresh, more;
            for (int p = 0; p < P_COUNT; ++p) if (p != P_Looter && p != P_Luck && k.perks[p] < PerkInfo(p).maxStacks) (k.perks[p] ? more : fresh).push_back(static_cast<uint8_t>(p));
            const auto& from = fresh.empty() ? more : fresh;
            if (!from.empty()) GivePerk(killer, static_cast<Perk>(from[rng.Range(0, static_cast<int>(from.size()) - 1)]));
            Emit(EventType::Step, killer, ladder[k.kills], k.Center(), {}, 0, k.kills);
        }
        if (config.mode == GameMode::Deathmatch && k.kills >= kDeathmatchKills) { Finish(killer); return; }
        if (k.alive && !k.kind) {
            // With a hundred around, a bot does not get stronger with every single kill.
            if (config.mode == GameMode::Test || (chaos && (k.human || rng.Chance(std::min(1.0f, 20.0f / std::max(1, InPlay())))))) MakeOffer(killer, 2);
            k.hp = std::min(k.stats.maxHp, k.hp + k.stats.killHeal);
            if (k.stats.adrenaline) k.adrenaline = 5;
        }
    }
    if (config.mode != GameMode::Test && InPlay() <= 1) {
        int last = slot;  // two fighters can fall in the same blast; the last one to die wins
        for (int i = 0; i < kContestants; ++i) if (fighters[i].active && (fighters[i].alive || fighters[i].respawn > 0)) last = i;
        Finish(last);
    }
}

void Match::Retire(int slot) {
    Fighter& f = fighters[slot];
    if (!f.active) return;
    if (!f.alive && f.respawn <= 0) return;
    f.stats.revives = 0; f.alive = true;
    retiring_ = true; Die(slot, -1, -1); retiring_ = false;
}

void Match::Finish(int winnerSlot) {
    if (over) return;
    over = true; winner = winnerSlot;
    if (config.mode != GameMode::Chaos) {  // places by kills
        std::vector<int> order;
        for (int i = 0; i < kContestants; ++i) if (fighters[i].active) order.push_back(i);
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return a == winner || (b != winner && fighters[a].kills > fighters[b].kills); });
        for (size_t k = 0; k < order.size(); ++k) fighters[order[k]].place = static_cast<int>(k) + 1;
    }
    if (winner >= 0) fighters[winner].place = 1;
}

int Match::Leader() const {
    int best = -1;
    for (int i = 0; i < kContestants; ++i) if (fighters[i].active && (best < 0 || fighters[i].kills > fighters[best].kills || (fighters[i].kills == fighters[best].kills && fighters[i].damageDone > fighters[best].damageDone))) best = i;
    return best;
}

void Match::SpawnShot(int owner, int weapon, Vector2 at, Vector2 dir, float scale, bool fragment, bool drone) {
    if (shots.size() >= 700) return;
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
    if (s.dig && !drone) p.flags |= WF_Dig;
    p.fragment = fragment; p.drone = drone;
    p.lag = owner < static_cast<int>(lag.size()) && fighters[owner].human ? lag[static_cast<size_t>(owner)] : 0;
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
    const Vector2 c = f.kind >= K_Brute ? f.Heart() : f.Center(), dir = SafeDirection(Vector2Subtract(f.aim, c));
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
    if (f.stats.beam && ++f.beamCount >= f.stats.beam) { f.beamCount = 0; Beam(slot, dir, 520, 42 * f.stats.damage * scale, 7 * f.stats.size); }
    if (config.mode != GameMode::Deathmatch && !(endlessAmmo && slot == 0) && !(f.stats.Has(C_LeadStorm) && rng.Chance(.3f))) --f.ammo[f.hand];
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
    Mask visited; visited.set(static_cast<size_t>(from)); visited.set(static_cast<size_t>(owner));
    Vector2 at = fighters[from].Center();
    for (int i = 0; i < s.chain; ++i) {
        const int next = NearestEnemy(at, owner, 100, true, visited);
        if (next < 0) break;
        visited.set(static_cast<size_t>(next));
        const Vector2 to = fighters[next].Center();
        Emit(EventType::Chain, owner, next, at, to);
        if (super) fighters[next].frozen = std::max(fighters[next].frozen, 1.2f);
        Hurt(next, damage * (super ? 2.0f : 1.0f), owner, at, 0, -1);
        at = to;
    }
}

void Match::Explode(Vector2 at, float radius, float damage, int owner, float knock, int weapon, uint32_t flags) {
    Emit(EventType::Blast, owner < 0 ? 255 : owner, (flags & WF_Pull) ? 1 : 0, at, {}, radius);
    if ((flags & WF_Dig) || (owner >= 0 && fighters[owner].stats.dig)) Dig(at, std::min(radius * .62f, 40.0f));
    for (int i = 0; i < kMaxFighters; ++i) {
        Fighter& f = fighters[i];
        if (!f.active || !f.alive) continue;
        const Vector2 c = f.kind >= K_Brute ? f.Heart() : f.Center();
        const float d = std::max(0.0f, Vector2Distance(at, c) - 8 * (f.scale - 1));
        if (d > radius + 6 || (f.kind != K_Colossus && !Sees(at, c))) continue;
        const float falloff = 1 - .55f * std::clamp(d / radius, 0.0f, 1.0f);
        const Vector2 away = d > 1 ? SafeDirection(Vector2Subtract(c, at)) : Vector2{0, -1};
        if (i == owner) {  // no self damage: explosive jumps are a movement tool
            if (!(flags & WF_Pull)) Push(i, Vector2Scale(Vector2{away.x, away.y - .35f}, knock * 1.5f * falloff));
            continue;
        }
        if (owner >= 0 && !Foes(owner, i)) continue;
        if (f.shieldUp && f.shield > 0 && Blocks(f, Vector2Add(c, Vector2Scale(away, -12)), 0)) {
            f.shield -= damage * falloff; f.shieldQuiet = 0;
            Emit(EventType::Block, i, owner < 0 ? 255 : owner, c);
            continue;
        }
        const bool pull = (flags & WF_Pull) != 0;
        Hurt(i, damage * falloff, owner, pull ? Vector2Add(c, away) : at, knock * falloff, weapon);
    }
}

void Match::HitWithShot(Shot& p, int victim) {
    Fighter& v = fighters[victim];
    Fighter& a = fighters[p.owner];
    p.hitMask.set(static_cast<size_t>(victim));
    if (Blocks(v, p.pos, p.radius)) {
        v.shield -= p.damage; v.shieldQuiet = 0;
        Emit(EventType::Block, victim, p.owner, p.pos);
        if (v.stats.Has(C_SpikeWall) && v.spikeLock <= 0) {
            v.spikeLock = .5f;
            Emit(EventType::Spikes, victim, 0, v.Center(), {}, 60);
            for (int i = 0; i < kMaxFighters; ++i)
                if (Foes(victim, i) && fighters[i].active && fighters[i].alive && Vector2Distance(fighters[i].Center(), v.Center()) < 60)
                    Hurt(i, 24, victim, v.Center(), 120, -1);
        }
        if (v.shield > 0 && p.blast <= 0 && rng.Chance(v.stats.mirror)) {
            const bool perfect = v.stats.Has(C_InfiniteMirror);
            const float speed = Vector2Length(p.vel);
            Vector2 back = Vector2Negate(SafeDirection(p.vel));
            if (perfect) { const int t = NearestEnemy(v.Center(), victim, 420, true); if (t >= 0) back = SafeDirection(Vector2Subtract(fighters[t].Center(), v.Center())); }
            else back = SafeDirection(Vector2Subtract(v.aim, v.Center()));
            p.owner = static_cast<int8_t>(victim); p.vel = Vector2Scale(back, speed); p.hitMask.reset(); p.hitMask.set(static_cast<size_t>(victim));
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
    if (HeadShot(victim, p.pos) && !p.crit) { damage *= std::max(1.8f, a.stats.critDamage); p.crit = true; }  // hard to miss a head like that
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
        if (!p.returning) { p.returning = true; p.hitMask.reset(); }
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
            if (!Foes(p.owner, i) || !f.active || !f.alive || f.human || f.kind >= K_Brute) continue;  // people feel the final pull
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
    p.hitMask.reset();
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
        const float travel = Vector2Length(shots[i].vel) * dt;
        const int steps = std::clamp(static_cast<int>(std::ceil(travel / 4)), 1, 10);
        bool wall = false, direct = false;
        // Only whoever is close enough to be touched during this step.
        std::array<uint8_t, kMaxFighters> close; int some = 0;
        for (int t = 0; t < kMaxFighters; ++t) {
            const Fighter& f = fighters[t];
            if (!f.active || !f.alive || !Foes(shots[i].owner, t)) continue;
            const float reach = travel + shots[i].radius + 24 + 10 * f.scale + shots[i].lag * 200; const Vector2 c = f.Heart();
            if (std::fabs(c.x - shots[i].pos.x) < reach && std::fabs(c.y - shots[i].pos.y) < reach + (f.scale > 4 ? 60 : 24)) close[static_cast<size_t>(some++)] = static_cast<uint8_t>(t);
        }
        for (int n = 0; n < steps && shots[i].life > 0 && !wall; ++n) {
            Shot& p = shots[i];
            wall = !MoveShot(p, dt / steps);
            if (p.returning && Vector2Distance(p.pos, fighters[p.owner].Center()) < 12) { p.life = 0; break; }
            for (int k = 0; k < some && shots[i].life > 0; ++k) {
                const int t = close[static_cast<size_t>(k)]; const Fighter& f = fighters[t];
                if (!f.active || !f.alive || !Foes(shots[i].owner, t) || shots[i].hitMask[static_cast<size_t>(t)]) continue;
                const bool body = CheckCollisionCircleRec(shots[i].pos, shots[i].radius, f.Box()) || HeadShot(t, shots[i].pos);
                const Rectangle box = f.Box();
                const bool seen = shots[i].lag > 0 && !body && CheckCollisionCircleRec(shots[i].pos, shots[i].radius, {box.x - f.body.vel.x * shots[i].lag, box.y - f.body.vel.y * shots[i].lag, box.width, box.height});
                if (!body && !seen && !Blocks(f, shots[i].pos, shots[i].radius)) continue;
                HitWithShot(shots[i], t);  // may push new shots through elements or combos
                direct = true;
            }
        }
        if (wall) {
            shots[i].life = 0;
            if ((shots[i].flags & WF_Dig) && shots[i].blast <= 0 && (Weapon(shots[i].weapon).flags & WF_Dig || rng.Chance(.4f)))
                Dig(Vector2Add(shots[i].pos, Vector2Scale(SafeDirection(shots[i].vel), 8)), (Weapon(shots[i].weapon).flags & WF_Dig) ? 14.0f : 9.0f);
        }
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
    const Stats moving = MovingStats(slot);
    const float slow = (f.frozen > 0 ? .5f : 1.0f) * (f.shieldUp ? .72f : 1.0f);
    const Vector2 before = f.Center();
    const float fall = f.body.vel.y;
    const uint32_t ev = f.kind == K_Colossus ? 0 : in.remote ? AcceptRemoteBody(f, in, dt) : MoveBody(map, f.body, in, moving, slow, dt);
    if (ev) Emit(EventType::Body, slot, static_cast<int>(ev), f.Center());
    if ((ev & BE_AirJump) && f.stats.Has(C_Kangaroo)) Explode({f.Center().x, f.Center().y + 8}, 42, 18, slot, 40, -1);
    if ((ev & BE_Lava) && f.lavaLock <= 0) { f.lavaLock = .3f; if (!f.kind) Hurt(slot, 16, -1, before, 0, -1); if (!f.alive) return; }
    if ((ev & BE_DashEnd) && f.stats.Has(C_Comet)) Explode(f.Center(), 46, 28, slot, 90, -1);
    if ((ev & BE_Land) && f.stats.Has(C_Meteor) && fall > 300) Explode({f.Center().x, f.Center().y + 6}, 52, 34, slot, 60, -1);

    // Bodies against bodies: dash trail, stomp and spiked shield.
    const bool touches = (f.body.dashTime > 0 && f.stats.dashFire) || (f.stats.stomp > 0 && f.stompLock <= 0 && fall > 120) || (f.shieldUp && f.stats.shieldSpikes > 0 && f.contactLock <= 0);
    for (int i = 0; i < kMaxFighters && touches; ++i) {
        Fighter& o = fighters[i];
        if (!o.active || !o.alive || !Foes(slot, i)) continue;
        if (f.body.dashTime > 0 && f.stats.dashFire && Vector2Distance(o.Center(), f.Center()) < 18 && o.burn < 2.5f) {
            ApplyElement(i, Element::Fire, slot, 0); Hurt(i, 12, slot, before, 60, -1);
        }
        if (f.stats.stomp > 0 && f.stompLock <= 0 && fall > 120 && CheckCollisionRecs(f.Box(), o.Box()) && before.y < o.Center().y - 5) {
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
    if (!f.kind && !(god && slot == 0) && config.mode == GameMode::Chaos && Vector2Distance(f.Center(), zone.center) > zone.radius) {
        f.hp -= zone.Damage() * dt; f.shieldQuiet = 0;
        if (f.hp <= 0) { Die(slot, f.lastHitBy, -1); if (!f.alive) return; }
    }
    f.hp = std::min(f.stats.maxHp, f.hp + f.stats.regen * dt);

    if (f.kind == K_Colossus) return;  // it does not use hands
    // Shield
    if (f.shield <= 0 && f.shieldBroken <= 0) { f.shield = 0; f.shieldBroken = 7 / f.stats.shieldRegen; Emit(EventType::ShieldBreak, slot, 0, f.Center()); }
    if (f.shieldBroken > 0) { f.shieldBroken -= dt; if (f.shieldBroken <= 0) { f.shieldBroken = 0; f.shield = f.stats.shieldMax * .5f; } }
    f.shieldQuiet += dt;
    if (f.shield > 0 && (f.shieldQuiet > 3.5f || (f.shieldUp && f.stats.Has(C_Fortress)))) f.shield = std::min(f.stats.shieldMax, f.shield + 9 * f.stats.shieldRegen * dt);
    f.shieldUp = in.shield && f.shield > 0 && f.shieldBroken <= 0;

    // Actions
    if (in.choose != f.last.choose) {
        // Deathmatch: the same button picks any weapon, with the hand in the top bit.
        if (config.mode == GameMode::Deathmatch) { if ((in.choice & 127) < kWeaponCount) SetWeapon(slot, in.choice >> 7, in.choice & 127); }
        else Choose(slot, in.choice);
    }
    if (in.swap != f.last.swap && f.weapons[1 - f.hand] >= 0) {
        f.hand = static_cast<uint8_t>(1 - f.hand); f.reloadTime = 0; f.burstLeft = 0; f.fireCooldown = std::max(f.fireCooldown, .12f);
    }
    if (in.interact != f.last.interact) {
        const int chest = NearChest(slot), drop = NearDrop(slot);
        if (chest >= 0) OpenChest(slot, chest); else if (drop >= 0) TakeDrop(slot, drop);
    }
    // Out of bullets for good: take the other weapon, or go back to the pistol.
    if (f.ammo[f.hand] <= 0 && f.reserve[f.hand] <= 0 && !EndlessAmmo(slot, f.WeaponId())) {
        const int other = 1 - f.hand;
        if (f.weapons[other] >= 0 && (f.ammo[other] > 0 || f.reserve[other] > 0 || EndlessAmmo(slot, f.weapons[other]))) { f.hand = static_cast<uint8_t>(other); f.fireCooldown = std::max(f.fireCooldown, .2f); }
        else { f.weapons[f.hand] = 0; f.ammo[f.hand] = static_cast<int16_t>(MagSize(f, 0)); }
        f.reloadTime = 0; f.burstLeft = 0;
    }
    const WeaponDef& w = Weapon(f.WeaponId());
    const int mag = MagSize(f, f.WeaponId());
    const bool endless = EndlessAmmo(slot, f.WeaponId());
    const bool wantsReload = in.reload != f.last.reload && f.ammo[f.hand] < mag && (endless || f.reserve[f.hand] > 0);
    if (f.reloadTime <= 0 && (wantsReload || f.ammo[f.hand] <= 0)) {
        f.reloadTime = f.reloadTotal = w.reload * f.stats.reload; f.burstLeft = 0;
        Emit(EventType::Reload, slot, 0, f.Center());
    }
    if (f.reloadTime > 0) { f.reloadTime -= dt; if (f.reloadTime <= 0) {
        f.reloadTime = 0;
        const int load = endless ? mag - f.ammo[f.hand] : std::clamp<int>(f.reserve[f.hand], 0, std::max(0, mag - f.ammo[f.hand]));
        f.ammo[f.hand] = static_cast<int16_t>(f.ammo[f.hand] + load); if (!endless) f.reserve[f.hand] = static_cast<int16_t>(f.reserve[f.hand] - load);
    } }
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
        if (drops[i].weapon == -2 && drops[i].age > .3f)
            for (int s = 0; s < kContestants && !taken; ++s) {
                Fighter& f = fighters[s];
                if (!f.active || !f.alive || Vector2Distance(f.Center(), drops[i].pos) > 16) continue;
                if ((f.weapons[0] <= 0 || f.reserve[0] > 600) && (f.weapons[1] <= 0 || f.reserve[1] > 600)) continue;  // nothing to load
                AddReserve(s, 1.5f); taken = true;
                Emit(EventType::Heal, s, 1, drops[i].pos);
            }
        if (drops[i].weapon == -1 && drops[i].age > .3f)
            for (int s = 0; s < kMaxFighters && !taken; ++s) {
                Fighter& f = fighters[s];
                if (!f.active || !f.alive || f.kind || f.hp >= f.stats.maxHp || Vector2Distance(f.Center(), drops[i].pos) > 16) continue;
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
    zone.duration = zone.phase == 5 ? 34.0f : 24 - zone.phase * 2.0f;
    // At first the next circle is inside this one. Later it moves elsewhere,
    // never faster than people can run, and the last one closes on the move.
    const bool roams = zone.phase >= 2;
    const float reach = roams ? std::min(zone.radius + 160, zone.duration * 46) : std::max(20.0f, zone.radius - zone.nextRadius) * .8f;
    float bestMove = -1;
    for (int t = 0; t < 60 && !area.empty(); ++t) {
        const auto c = nav.Cell(area[rng.Range(0, static_cast<int>(area.size()) - 1)]);
        const Vector2 p{c.x * kTile + 8, c.y * kTile + 8};
        const float d = Vector2Distance(p, zone.center);
        if (d > reach) continue;
        if (!roams) { zone.nextCenter = p; break; }
        const float good = std::min(d, reach * .8f) + rng.Unit() * 60;
        if (good > bestMove) { bestMove = good; zone.nextCenter = p; }
    }
    zone.shrinking = true;
    zone.timer = zone.duration;
    // Every closing may wake up something enormous.
    if (rng.Chance(.4f) && colossi_ < 2 && std::none_of(fighters.begin(), fighters.end(), [](const Fighter& f) { return f.active && f.kind == K_Colossus; })) SummonColossus(zone.nextCenter);
    Emit(EventType::ZonePhase, zone.phase, 0, zone.nextCenter, {}, zone.nextRadius);
    // Golden chests fall inside the next circle: a reason to fight for it.
    if (zone.phase < 4 && chests.size() < 120) {
        std::vector<int> inside;
        for (int n : area) { const auto c = nav.Cell(n); if (Vector2Distance({c.x * kTile + 8, c.y * kTile + 8}, zone.nextCenter) < zone.nextRadius * .85f) inside.push_back(n); }
        for (int k = 0; k < 2 && !inside.empty(); ++k) {
            const auto c = nav.Cell(inside[rng.Range(0, static_cast<int>(inside.size()) - 1)]);
            chests.push_back({{c.x * kTile + 8, c.y * kTile + 8}, Rarity::Legendary, false, 0, true});
        }
    }
}

void Match::Step(const std::array<FighterInput, kMaxFighters>& inputs, float dt) {
    if (over) { StepReplica(dt); return; }
    time += dt;
    StepRules(dt);
    for (int i = 0; i < kMaxFighters && !over; ++i) {
        Fighter& f = fighters[i];
        if (f.active && f.respawn > 0 && (f.respawn -= dt) <= 0) Respawn(i);
        if (!f.active || !f.alive) continue;
        if (f.kind) StepCreature(i, dt);
        if (!f.active || !f.alive) continue;
        FighterInput in = f.kind == K_Colossus ? FighterInput{} : f.human ? inputs[i] : sleepers ? f.last : brain_->Think(*this, i, dt);
        if (!f.human && sleepers) { in.move = 0; in.jump = in.down = in.dash = in.fire = in.shield = false; }
        if (!f.active) continue;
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
    if (hazard.warn > 0) hazard.warn -= dt; else hazard.left = std::max(0.0f, hazard.left - dt);
}

}  // namespace ac::royale
