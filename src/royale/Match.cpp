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


float Approach(float value, float target, float lambda, float dt) { return math::Damp(value, target, lambda, dt); }
Vector2 SafeDirection(Vector2 v) { return Vector2LengthSqr(v) < .0001f ? Vector2{1, 0} : Vector2Normalize(v); }
float Falling(float value, float dt) { return std::max(0.0f, value - dt); }
uint16_t ShotExtra(const Shot& p) {
    return static_cast<uint16_t>(std::clamp(p.bounces, 0, 15) | (std::clamp(static_cast<int>(p.homing * 2), 0, 15) << 4) | (std::clamp(static_cast<int>(p.radius * 8), 1, 255) << 8));
}
// What the pieces of a shot do not inherit.
constexpr uint32_t kNoFragment = WF_Split | WF_Boomerang | WF_Mine | WF_Stick | WF_Fuse | WF_Trail | WF_Teleport | WF_Hook | WF_Vortex | WF_Orbit | WF_Rain;
char TileUnder(const world::Map& map, Vector2 p) {
    return world::TileAt(map, static_cast<int>(std::floor(p.x / kTile)), static_cast<int>(std::floor(p.y / kTile)));
}
bool OnPlatform(const world::Map& map, Vector2 p) { return world::IsPlatform(map, static_cast<int>(std::floor(p.x / kTile)), static_cast<int>(std::floor(p.y / kTile))); }
}  // namespace

uint32_t MoveBody(const world::Map& map, Body& b, const FighterInput& in, const Stats& s, float slow, float dt) {
    // About 7 tiles up and 10 across without any upgrade.
    constexpr float kSpeed = 140, kAir = 1.25f, kFall = 1.3f, kMaxFall = 470, kJump = 412;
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
        --b.dashes; b.dashTime = .14f * s.dashLength; b.vel = {b.facing * 430.0f, 0}; b.climbing = false; events |= BE_Dash;
    }
    if (b.dashTime > 0) { b.dashTime -= dt; if (b.dashTime <= 0) events |= BE_DashEnd; }
    const bool dashing = b.dashTime > 0;

    if (b.climbing) {
        b.vel.y = (in.jump ? -100.0f : in.down ? 110.0f : 0.0f) * s.climb;
        b.vel.x = Approach(b.vel.x, wish * maxSpeed, 26, dt);
        b.jumpBuffer = 0;
    } else if (!dashing) {
        if (std::fabs(b.vel.x) > maxSpeed && (std::fabs(wish) < .01f || std::signbit(b.vel.x) == std::signbit(wish)))
            b.vel.x = Approach(b.vel.x, 0, grounded ? 16.0f : 1.4f, dt);  // keep momentum from dashes and blasts
        else if (std::fabs(wish) > .01f) b.vel.x = Approach(b.vel.x, wish * maxSpeed, grounded ? 26.0f * s.grip : 15.0f, dt);
        else b.vel.x = Approach(b.vel.x, 0, grounded ? 32.0f * s.grip : 7.0f, dt);

        const float jump = -kJump * s.jump * (slow < 1 ? .88f : 1.0f);
        if (b.jumpBuffer > 0) {
            if (b.wallDir) { b.vel = {-b.wallDir * 190.0f, jump * (.9f + .1f * (s.climb - 1))}; b.jumpBuffer = 0; b.wallDir = 0; events |= BE_WallJump; }
            else if (grounded || b.coyote > 0) { b.vel.y = jump; b.jumpBuffer = 0; b.coyote = 0; events |= BE_Jump; }
            else if (b.airJumps > 0) { b.vel.y = jump * .92f * s.airJump; b.jumpBuffer = 0; --b.airJumps; events |= BE_AirJump; }
        }
        float g = b.vel.y >= 0 ? kGravity * kFall * s.fall : kGravity;
        if (b.vel.y >= 0) b.launched = false;
        if (!in.jump && b.vel.y < 0 && !b.launched) g *= 2.3f;  // a tap is a hop, holding is the whole jump
        if (s.gravity <= 0) {  // floating: jump and down push the body, otherwise it drifts
            const float push = in.jump ? -165.0f : in.down ? 165.0f : 0.0f;
            b.vel.y = Approach(b.vel.y, push, push != 0 ? 3.5f : .6f, dt);
        } else b.vel.y = std::min(b.vel.y + g * dt, kMaxFall * s.fall);
        if (b.wallDir) b.vel.y = std::min(b.vel.y, 85.0f / s.climb);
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
    if (ground && !grounded && impact > 60) {
        events |= BE_Land;
        if (s.springy && impact > 170) { b.vel.y = -std::min(560.0f, impact * 1.05f); b.onGround = false; b.airJumps = s.jumps - 1; }
    }

    const Vector2 feet{b.pos.x + kBodySize.x * .5f, b.pos.y + kBodySize.y - 3};
    const char under = TileUnder(map, feet);
    if (under == 'J' && b.vel.y >= 0 && b.dropTime <= 0) { b.vel.y = -640; b.airJumps = s.jumps - 1; b.onGround = false; b.launched = true; b.coyote = b.jumpBuffer = 0; events |= BE_Pad; }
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

const char* BotName(int i) {
    static const char* const kBotNames[kContestants] = {"Bruto", "Lince", "Magma", "Tuerca", "Sombra", "Pixel", "Cobalto", "Nopal", "Rayito", "Chispas",
        "Colmena", "Zafiro", "Tizne", "Trueno", "Ñandú", "Vudú", "Kiwi", "Titán", "Mezcal", "Neblina", "Coyote", "Ajolote", "Canela", "Machete", "Relámpago",
        "Jaguar", "Tlacuache", "Pólvora", "Cascabel", "Obsidiana", "Fénix", "Tornillo", "Panqué", "Chamuco", "Huracán", "Alebrije", "Colibrí", "Cometa", "Grillo", "Tequila",
        "Piraña", "Búho", "Ceniza", "Ámbar", "Lobo", "Dinamita", "Mapache", "Pantera", "Quetzal", "Rufián", "Sable", "Tiburón", "Ultra", "Víbora", "Wasabi",
        "Xolo", "Yunque", "Zorro", "Araña", "Bombón", "Cactus", "Dragón", "Eclipse", "Flecha", "Gavilán", "Halcón", "Iguana", "Jalapeño", "Karma", "Lava",
        "Mango", "Nitro", "Oso", "Pimienta", "Quásar", "Ráfaga", "Salsa", "Tornado", "Uranio", "Volcán", "Atómico", "Yeti", "Zombi", "Aguijón", "Bisonte",
        "Ciclón", "Duende", "Erizo", "Faro", "Gorila", "Hacha", "Imán", "Jabalí", "Kraken", "Limón", "Martillo", "Ninja", "Ogro", "Pulpo", "Rey"};
    return kBotNames[((i % kContestants) + kContestants) % kContestants];
}

void Match::Start(const Arena& arena, const MatchConfig& cfgIn, const std::vector<PlayerEntry>& humans, bool replica) {
    config = cfgIn; theme = arena.theme; replica_ = replica;
    // Who plays: everybody who fits. In the tiny modes the others watch, and the seed says whose turn it is.
    std::vector<int> people, seats; for (int i = 0; i < static_cast<int>(humans.size()); ++i) if (humans[i].active) people.push_back(i);
    const int persons = static_cast<int>(people.size()), least = IsSmall(config.mode) ? MostFighters(config.mode) : config.mode == GameMode::Test ? 1 : 2;
    int total = std::max(cfgIn.totalFighters, config.mode == GameMode::Teams && config.together && persons > 1 ? persons * 2 : persons);  // rivals enough for all the friends
    total = std::clamp(total, least, MostFighters(config.mode)); if (HasTeams(config.mode)) total += total % 2;
    config.totalFighters = total;
    const int first = IsSmall(config.mode) && persons > total ? static_cast<int>(config.seed % static_cast<uint32_t>(persons)) : 0;
    for (int k = 0; k < std::min(total, persons); ++k) seats.push_back(people[static_cast<size_t>((first + k) % persons)]);
    for (int i = 0; static_cast<int>(seats.size()) < total; ++i) if (std::find(people.begin(), people.end(), i) == people.end()) seats.push_back(i);
    std::sort(seats.begin(), seats.end());
    // A crowd gets the whole arena; a few people, only its heart.
    map = config.mode == GameMode::Ranked ? Giant(arena, config.arena).map : MapFor(arena, config.mode == GameMode::Test || (IsChaos(config.mode) && config.totalFighters > 32));
    if (Crossfire() && !IsSmall(config.mode)) {  // the quick modes: a launch pad every few steps, wherever there is air above
        const int wide = world::MapWidth(map), high = world::MapHeight(map);
        for (int y = 14; y < high - 1; ++y) for (int x = 6 + (y * 7) % 11; x < wide - 6; ++x) {
            auto& row = map.rows[static_cast<size_t>(y)]; const std::string& floor = map.rows[static_cast<size_t>(y + 1)];
            bool fits = row[static_cast<size_t>(x)] == '.' && floor.compare(static_cast<size_t>(x - 1), 3, "###") == 0;
            for (int k = 1; fits && k <= 11; ++k) fits = map.rows[static_cast<size_t>(y - k)][static_cast<size_t>(x)] != '#' && map.rows[static_cast<size_t>(y - k)][static_cast<size_t>(x)] != '~';
            for (int k = -9; fits && k <= 9; ++k) if (x + k > 0 && x + k < wide) fits = row[static_cast<size_t>(x + k)] != 'J';
            if (fits) { row[static_cast<size_t>(x)] = 'J'; x += 17; }
        }
    }
    nav.Build(map);
    rng = Rng(cfgIn.seed * 2654435761u + 77u);
    fighters = {}; shots.clear(); chests.clear(); drops.clear(); events.clear();
    time = 0; over = false; intro = config.intro && IsChaos(config.mode) ? kIntro : 0; winner = -1; nextId_ = 1; zone = {}; hazard = {};
    toldLeft_ = 1000; potato_ = 0; wake.clear(); holes_.clear();
    meteors_.clear(); nextHazard_ = 34; hazardTick_ = navOld_ = 0; navNew_ = {}; creatureT_ = 20; lastHazard_ = colossi_ = 0; pastHazards_.clear(); mapEventIn_ = 1; borrowed_ = {};
    tracks.assign(replica ? kMaxFighters : 0, Track{});
    god = endlessAmmo = sleepers = false; lag = {};
    brain_->Reset();

    // Everything below uses only the seed, so clients build the same chests.
    const float w = world::MapWidth(map) * kTile, h = world::MapHeight(map) * kTile;
    const GameMode mode = config.mode;
    std::vector<Vector2> spawns;
    const int room = std::max(total, 12);
    if (IsChaos(mode)) {  // everybody arrives from the edges and fights towards the centre
        spawns = nav.SpreadPoints(room > 30 ? room * 5 / 4 : room * 3, rng);
        auto edge = [&](Vector2 p) { return std::max(std::fabs(p.x / w - .5f), std::fabs(p.y / h - .5f) * .7f); };
        std::stable_sort(spawns.begin(), spawns.end(), [&](Vector2 a, Vector2 b) { return edge(a) > edge(b); });
        spawns.resize(std::min<size_t>(spawns.size(), room));
        for (int i = static_cast<int>(spawns.size()) - 1; i > 0; --i) std::swap(spawns[i], spawns[rng.Range(0, i)]);
    } else spawns = nav.SpreadPoints(room, rng);
    if (IsChaos(mode) || mode == GameMode::Test) {
        const Vector2 middle = Middle();
        const int chestCount = std::clamp(nav.NodeCount() / 42, 16, mode == GameMode::Ranked ? 64 : 34) + std::max(0, total - 12) * 2 / 5;  // a crowd needs more
        std::vector<Vector2> places = nav.SpreadPoints(chestCount, rng, spawns);
        auto far = [&](Vector2 p) { return std::hypot((p.x - middle.x) / w, (p.y - middle.y) / h * .8f); };
        std::stable_sort(places.begin(), places.end(), [&](Vector2 a, Vector2 b) { return far(a) < far(b); });
        // The closer to the centre, the better the chest.
        for (size_t i = 0; i < places.size(); ++i) {
            const float t = far(places[i]), roll = rng.Unit();
            const Rarity r = i < 2 ? Rarity::Legendary : t < .2f ? (roll < .7f ? Rarity::Epic : Rarity::Rare) : t < .34f ? (roll < .25f ? Rarity::Epic : roll < .75f ? Rarity::Rare : Rarity::Common) : (roll < .75f ? Rarity::Common : roll < .97f ? Rarity::Rare : Rarity::Epic);
            chests.push_back({places[i], r, false, 0, false, P_COUNT});
            RollChest(chests.back());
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
    for (int i : people) { fighters[i].name = humans[i].name; fighters[i].outfit = CleanOutfit(humans[i].outfit); fighters[i].color = humans[i].color; }
    for (size_t k = 0; k < seats.size() && k < spawns.size(); ++k) {
        const int i = seats[k];
        Fighter& f = fighters[i];
        const bool person = i < static_cast<int>(humans.size()) && humans[i].active;
        f.active = f.alive = true;
        f.human = person;
        f.name = person ? humans[i].name : BotName(i * 7 + nameShift);
        f.outfit = person ? CleanOutfit(humans[i].outfit) : RandomOutfit(rng);
        f.color = person ? humans[i].color : static_cast<uint8_t>(rng.Range(0, kColorCount - 1));
        f.body.pos = {spawns[k].x - kBodySize.x * .5f, spawns[k].y + 8 - kBodySize.y};
        f.aim = {spawns[k].x + 40, spawns[k].y};
        SetStats(i);
        f.hp = f.stats.maxHp; f.shield = f.stats.shieldMax; f.body.dashes = f.stats.dashCharges;
        f.weapons = {0, -1};
        f.ammo[0] = static_cast<int16_t>(MagSize(f, 0));
        f.invulnerable = 2;
        if (PickWeapons()) {
            f.weapons = {static_cast<int16_t>(rng.Range(1, kWeaponCount - 1)), static_cast<int16_t>(rng.Range(1, kWeaponCount - 1))};
            for (int h = 0; h < 2; ++h) f.ammo[h] = static_cast<int16_t>(Weapon(f.weapons[h]).mag);
        }
        if (Crossfire()) { f.items[0] = I_Hook; f.itemCount[0] = 1; }  // always there, to move faster
    }
    if (HasTeams(mode)) {
        // People first, all together or shared out; the bots complete both sides.
        std::array<int, 2> size{}; int turn = 0;
        for (bool person : {true, false}) for (int i = 0; i < kContestants; ++i) {
            Fighter& f = fighters[i]; if (!f.active || f.human != person) continue;
            f.team = static_cast<uint8_t>(!person ? size[1] < size[0] : config.together && mode != GameMode::Duel ? size[0] >= total / 2 : turn++ % 2);
            ++size[f.team]; f.color = kTeamInk[f.team];
        }
    }
    if (IsChaos(mode)) {  // bosses first, the strongest at the centre
        // A different cast every time: the bigger the arena, the more of them.
        std::vector<int> cast;
        for (int k = K_Brute; k < K_Colossus; ++k) cast.push_back(k);
        for (int i = static_cast<int>(cast.size()) - 1; i > 0; --i) std::swap(cast[static_cast<size_t>(i)], cast[static_cast<size_t>(rng.Range(0, i))]);
        const int bosses = std::clamp(static_cast<int>(w * h / 900000.0f), 3, MostBosses());
        cast.resize(static_cast<size_t>(bosses));
        std::stable_sort(cast.begin(), cast.end(), [](int a, int b) { return Creature(a).hp > Creature(b).hp; });
        for (int i = 0; i < 4; ++i) cast.push_back(K_Guard);
        // One at the centre and each of the others as far as possible from the rest.
        std::vector<Vector2> options = nav.SpreadPoints(60, rng, spawns), homes{Middle()};
        while (homes.size() < cast.size() && !options.empty()) {
            auto room = [&](Vector2 p) { float d = 1e9f; for (Vector2 q : homes) d = std::min(d, Vector2Distance(p, q)); return d; };
            const auto best = std::max_element(options.begin(), options.end(), [&](Vector2 a, Vector2 b) { return room(a) < room(b); });
            homes.push_back(*best); options.erase(best);
        }
        for (size_t i = 0; i < homes.size() && i < cast.size(); ++i) Spawn(cast[i], homes[i]);
        // Simple weapons lying around, so that nobody spends long with the pistol.
        std::vector<Vector2> taken = spawns; for (const Chest& c : chests) taken.push_back(c.pos);
        for (Vector2 p : nav.SpreadPoints(std::clamp(mode == GameMode::Ranked ? total * 7 / 5 : total, 24, 140), rng, taken)) {
            const Rarity r = rng.Chance(.75f) ? Rarity::Common : Rarity::Uncommon; int weapon = 0;
            for (int t = 0; t < 400 && (!weapon || Weapon(weapon).rarity != r); ++t) weapon = rng.Range(1, kWeaponCount - 1);
            DropWeapon(p, weapon, Weapon(weapon).mag, Weapon(weapon).mag); drops.back().vel = {}; drops.back().lasting = true;
        }
        events.clear();
    }
    zone.center = zone.fromCenter = zone.nextCenter = {w * .5f, h * .5f};
    zone.radius = zone.fromRadius = zone.nextRadius = std::sqrt(w * w + h * h) * .5f;
    zone.timer = zone.duration = 60;  // time to look for something better than a pistol
    if (!IsChaos(mode)) { zone.radius = zone.fromRadius = zone.nextRadius = 9000; zone.timer = zone.duration = 1e6f; }
}

void Match::SetStats(int slot) {
    Fighter& f = fighters[slot];
    const Stats before = f.stats;
    f.stats = ComputeStats(f.perks);
    f.stats.maxHp += f.extraHp;
    if (Crossfire()) {  // the quick modes: much more air under the feet
        f.stats.jumps += 1; f.stats.dashCharges += 1; f.stats.dashCooldown *= .28f; f.stats.speed *= 1.2f;
    }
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
    else if (f.weapons[1] == 0) hand = 1;
    else if (!Dry(slot, hand) && Dry(slot, 1 - hand)) hand = 1 - hand;  // then the one without bullets
    if (f.weapons[hand] > 0) DropWeapon(f.Center(), f.weapons[hand], f.ammo[hand], f.reserve[hand]);
    f.weapons[hand] = static_cast<int16_t>(weapon);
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
    ++f.epoch; f.leash = kLeash;
    f.body = {}; f.body.pos = {best.x - kBodySize.x * .5f, best.y + 8 - kBodySize.y};
    f.alive = true; f.respawn = 0; f.hp = f.stats.maxHp; f.shield = f.stats.shieldMax; f.shieldBroken = 0;
    f.burn = f.poison = f.frozen = f.shocked = 0; f.poisonStacks = 0; f.lastHitBy = -1;
    if (IsChaos(config.mode)) { f.weapons = {0, -1}; f.hand = 0; }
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
        const float d = IsGiant(f.kind) ? std::max(0.0f, Vector2Distance(from, f.Heart()) - 60) : Vector2Distance(from, c);
        if (d < range) found[static_cast<size_t>(n++)] = {d, i};
    }
    const auto begin = found.begin(), end = begin + n;
    if (!needSight) { const auto best = std::min_element(begin, end, [](const Near& a, const Near& b) { return a.d < b.d; }); return best == end ? -1 : best->i; }
    std::sort(begin, end, [](const Near& a, const Near& b) { return a.d < b.d; });
    for (auto it = begin; it != end; ++it) if (IsGiant(fighters[it->i].kind) || Sees(from, fighters[it->i].Center())) return it->i;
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

// What is within reach, the closest first, for the list to choose from.
std::vector<int> Match::Reach(int slot) const {
    std::vector<int> all; const Vector2 c = fighters[slot].Center();
    for (size_t i = 0; i < drops.size(); ++i) if ((drops[i].weapon >= 0 || drops[i].Extra()) && drops[i].age > .4f && Vector2Distance(drops[i].pos, c) < kReach) all.push_back(static_cast<int>(i));
    std::sort(all.begin(), all.end(), [&](int a, int b) { return drops[static_cast<size_t>(a)].id < drops[static_cast<size_t>(b)].id; });  // a steady order: the list must not jump
    return all;
}

int Match::NearDrop(int slot) const {
    int best = -1; float bestDistance = kReach;
    for (size_t i = 0; i < drops.size(); ++i) {
        const float d = Vector2Distance(drops[i].pos, fighters[slot].Center());
        if ((drops[i].weapon >= 0 || drops[i].Extra()) && drops[i].age > .4f && d < bestDistance) { best = static_cast<int>(i); bestDistance = d; }
    }
    return best;
}

int Match::RollWeapon(Rarity chest, int luck) {
    constexpr float odds[5][5] = {{48,35,14,3,0}, {27,42,24.5f,6,.5f}, {10,37,38,13.5f,1.5f}, {0,20,46,30,4}, {0,6,36,46,12}};  // a legendary one is an event
    float weights[5]; float total = 0;
    for (int r = 0; r < 5; ++r) { weights[r] = odds[static_cast<int>(chest)][r] * (1 + .15f * luck * r); total += weights[r]; }
    float roll = rng.Unit() * total; int rarity = 0;
    while (rarity < 4 && roll >= weights[rarity]) roll -= weights[rarity++];
    int options[kWeaponCount], n = 0;
    for (int i = 1; i < kWeaponCount; ++i) if (static_cast<int>(Weapon(i).rarity) == rarity) options[n++] = i;
    return options[rng.Range(0, n - 1)];
}

void Match::DropWeapon(Vector2 at, int weapon, int ammo, int reserve) {
    if (drops.size() >= 200) { auto old = std::find_if(drops.begin(), drops.end(), [](const Drop& d) { return !d.lasting; }); drops.erase(old == drops.end() ? drops.begin() : old); }
    drops.push_back({nextId_++, static_cast<int16_t>(weapon), static_cast<int16_t>(ammo), static_cast<int16_t>(reserve), at, {rng.Signed() * 50, -120}, 0});
}

void Match::Choose(int slot, int index) {
    Fighter& f = fighters[slot];
    if (f.offers.empty() || index < 0 || index > 2) return;
    const uint8_t perk = f.offers.front().perks[index];
    if (perk >= P_COUNT) return;
    f.offers.erase(f.offers.begin());
    GivePerk(slot, static_cast<Perk>(perk));
}

void Match::TakeDrop(int slot, int index) {
    const Drop drop = drops[index];
    drops.erase(drops.begin() + index);
    Fighter& f = fighters[slot];
    if (const int item = drop.Extra()) {
        // Pockets full: what was in the first one stays on the ground.
        const bool room = std::any_of(f.items.begin(), f.items.end(), [&](uint8_t k) { return !k || k == item; });
        if (!room) { for (int k = 0; k < f.itemCount[0]; ++k) DropItem(f.Center(), f.items[0]); f.items[0] = 0; f.itemCount[0] = 0; }
        GiveItem(slot, item);
        Emit(EventType::Pickup, slot, item, drop.pos, {}, 0, 1, drop.id);
        return;
    }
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
    if (IsBoss(f.kind)) return;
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
    if (f.going == S_Guard) return len < 20 * f.scale + radius;
    if (len > 19 + 4 * std::min(2.4f, f.stats.shieldSize) + radius) return false;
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
    if (v.stats.dodge > 0 && attacker >= 0 && weapon >= 0 && rng.Chance(v.stats.dodge)) { Emit(EventType::Block, victim, 254, v.Center()); return; }
    if (attacker >= 0 && attacker != victim) amount = Scaled(attacker, victim, amount, fighters[attacker].Center());
    else if (attacker < 0) amount *= v.stats.worldTaken;
    if (weapon >= 0 && Weapon(weapon).blast > 0) amount *= v.stats.blastTaken;
    if (v.going == S_Burrow) amount *= .15f;
    amount *= v.stats.taken;
    if (weapon >= 0 && attacker >= 0 && During(HazardKind::Honor) && !fighters[attacker].kind) amount *= Vector2Distance(fighters[attacker].Center(), v.Center()) < kHonorReach + (v.kind ? 40 : 0) ? 2.2f : .45f;
    if (IsChaos(config.mode) && attacker >= 0 && attacker != victim && !v.kind) {
        amount *= config.pace;
        // A crowd shoots from everywhere. The bots hold back, most of all among
        // themselves, so there is still an arena full of them when the zone closes.
        const float crowd = std::clamp((InPlay() - 8) / 60.0f, 0.0f, 1.0f);
        if (!fighters[attacker].human && v.human) amount *= 1 - .4f * crowd * (config.level < 0 ? 1 : 1.1f - config.level);  // less and less in the high ranks
        else if (!fighters[attacker].human) {  // the arena empties little by little, neither at once nor at the very end
            constexpr float moment[] = {0, 60, 130, 210, 290, 370, 440, 510}, left[] = {1, .93f, .76f, .56f, .38f, .22f, .1f, .02f};
            float share = left[7];
            for (int k = 0; k < 7; ++k) if (time < moment[k + 1]) { share = Lerp(left[k], left[k + 1], (time - moment[k]) / (moment[k + 1] - moment[k])); break; }
            amount *= std::clamp(1 + (InPlay() - config.totalFighters * share) / 12.0f, .08f, 2.6f);
        }
    }
    if (v.stats.sevenLives && v.sevenT <= 0 && v.hp - amount <= 0) {  // not today
        v.sevenT = 60; amount = std::max(0.0f, v.hp - 1); v.invulnerable = 1; Emit(EventType::Revive, victim, 1, v.Center());
    }
    v.hp -= amount; v.hurt = .16f; v.shieldQuiet = 0;
    knock *= v.stats.push;
    if (knock > 0 && !IsBoss(v.kind)) {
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
            if (During(HazardKind::Vampires)) leech += .3f;
            if (leech > 0) Heal(attacker, amount * leech);
            if (weapon >= 0) { React(attacker, When::Hit, v.Center(), victim); if (crit) React(attacker, When::Crit, v.Center(), victim); }
            if (v.stats.thorns > 0 && weapon >= 0) Hurt(attacker, amount * v.stats.thorns, victim, v.Center(), 0, -1);
        }
    }
    if (v.hp <= 0 && v.alive) { Die(victim, attacker >= 0 && attacker != victim ? attacker : v.lastHitBy, weapon); return; }
    if (v.alive && attacker >= 0) React(victim, When::Hurt, v.Center(), attacker);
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
    if (f.kind) {
        const int kind = f.kind; const Vector2 at = f.Center(); const float size = f.scale;
        Loot(slot, killer);
        Emit(EventType::Kill, slot, killer < 0 ? 255 : killer, f.Heart(), {}, 0, weapon < 0 ? 255 : weapon);
        events.back().id = static_cast<uint16_t>(kind);
        if (IsBoss(kind)) Tell(News::BossDown, killer, kind);
        f.alive = f.active = false; f.windup = 0; f.going = 255;
        if (kind == K_Phoenix && size > Creature(kind).scale * .9f) {  // it burns out and comes back smaller, once
            const int again = SummonGiant(at, K_Phoenix);
            if (again >= 0) { Fighter& p = fighters[again]; p.scale *= .72f; p.hp = p.stats.maxHp *= .4f; p.body.pos = {at.x - kBodySize.x * .5f, at.y - kBodySize.y}; }
        }
        if (kind == K_SlimeKing || kind == K_Jelly) for (int i = 0; i < (kind == K_Jelly ? 4 : 2); ++i) Spawn(K_Blob, {at.x + (i - 1) * 16.0f, at.y});
        if (killer >= 0 && IsBoss(kind)) React(killer, When::Kill, at, -1);
        return;
    }
    const bool returns = CanReturn(slot) && !retiring_, chaos = IsChaos(config.mode);
    if (returns && !ReturnsAllowed()) --f.lives;
    if (chaos) f.place = InPlay();
    f.alive = false; f.hp = 0; f.shieldUp = false; ++f.deaths; f.streakKills = 0;
    f.respawn = !returns ? 0.0f : chaos ? 4.0f : config.mode == GameMode::GunGame ? 3.0f : 2.0f;
    if (!returns) f.offers.clear();
    Emit(EventType::Kill, slot, killer < 0 ? 255 : killer, f.Center(), {}, returns ? 0.0f : 1.0f, weapon < 0 ? 255 : weapon);
    if (chaos) for (int h = 0; h < 2; ++h) if (f.weapons[h] > 0) DropWeapon(f.Center(), f.weapons[h], Weapon(f.weapons[h]).mag, f.reserve[h]);
    if (chaos) DropAmmo(f.Center());
    if (chaos || config.mode == GameMode::Test) for (int k = 0; k < kPockets; ++k) if (f.items[k] && f.itemCount[k]) {
        for (int n = 0; n < std::min<int>(2, f.itemCount[k]); ++n) DropItem(f.Center(), f.items[k]);
        f.items[k] = 0; f.itemCount[k] = 0;
    }
    const bool wanted = hazard.kind == HazardKind::Bounty && hazard.who == slot;
    if (wanted) { hazard.left = 0; if (killer >= 0 && !fighters[killer].kind) MakeOffer(killer, 5, Rarity::Epic); }
    if (During(HazardKind::Favor) && killer >= 0 && killer != slot && !fighters[killer].kind && fighters[killer].alive) { Heal(killer, 60); if (const int p = RollPerk(killer, 1); p < P_COUNT && !f.kind) GivePerk(killer, static_cast<Perk>(p)); }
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
        if (HasTeams(config.mode) && !k.kind && TeamScore(k.team) >= TeamGoal()) { Finish(Leader()); return; }
        if (k.alive && !k.kind) {
            ++k.streakKills;
            if (k.kills == 1 && chaos && std::none_of(fighters.begin(), fighters.begin() + kContestants, [&](const Fighter& o) { return &o != &k && o.kills > 0; })) Tell(News::FirstBlood, killer);
            if (k.streakKills % 5 == 0 && k.streakKills <= 25) Tell(News::Streak, killer, k.streakKills);
            // One of the powers of the loser, by chance. With a hundred around, a bot
            // does not get stronger with every single kill.
            if (config.mode == GameMode::Test || (chaos && (k.human || rng.Chance(std::min(1.0f, 20.0f / std::max(1, InPlay())))))) {
                std::vector<int> theirs;
                for (int p = 0; p < P_COUNT; ++p) if (f.perks[p] && k.perks[p] < PerkInfo(p).maxStacks) theirs.push_back(p);
                const int won = theirs.empty() ? RollPerk(killer, 0) : theirs[static_cast<size_t>(rng.Range(0, static_cast<int>(theirs.size()) - 1))];
                if (won < P_COUNT) GivePerk(killer, static_cast<Perk>(won));
            }
            if (k.stats.hpKill > 0 && k.extraHp < 80) { k.extraHp += k.stats.hpKill; SetStats(killer); }
            Heal(killer, k.stats.killHeal);
            if (k.stats.adrenaline) k.adrenaline = 5;
            React(killer, When::Kill, f.Center(), -1);
        }
    }
    if (chaos && !over) {
        const int left = InPlay();
        for (const auto [count, news] : {std::pair{50, News::Left50}, std::pair{25, News::Left25}, std::pair{10, News::Left10}, std::pair{3, News::Left3}})
            if (left <= count && toldLeft_ > count && config.totalFighters > count) { Tell(news, -1, left); toldLeft_ = count; }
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
    if (!IsChaos(config.mode)) {  // places by kills
        std::vector<int> order;
        for (int i = 0; i < kContestants; ++i) if (fighters[i].active) order.push_back(i);
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
            if (Won(a) != Won(b)) return Won(a);
            return a == winner || (b != winner && fighters[a].kills > fighters[b].kills);
        });
        for (size_t k = 0; k < order.size(); ++k) fighters[order[k]].place = static_cast<int>(k) + 1;
    }
    if (winner >= 0) { fighters[winner].place = 1; Tell(News::Champion, winner); }
}

int Match::TeamScore(int team) const {
    int n = 0;
    for (int i = 0; i < kContestants; ++i) if (fighters[i].active && fighters[i].team == team) n += fighters[i].kills;
    return n;
}

int Match::Leader() const {
    int best = -1, side = -1;
    if (HasTeams(config.mode)) {  // the best one of the side that goes ahead
        std::array<float, 2> damage{}; for (int i = 0; i < kContestants; ++i) if (fighters[i].active) damage[fighters[i].team] += fighters[i].damageDone;
        const int a = TeamScore(0), b = TeamScore(1); side = a != b ? b > a : damage[1] > damage[0];
    }
    for (int i = 0; i < kContestants; ++i) if (fighters[i].active && (side < 0 || fighters[i].team == side) && (best < 0 || fighters[i].kills > fighters[best].kills || (fighters[i].kills == fighters[best].kills && fighters[i].damageDone > fighters[best].damageDone))) best = i;
    return best;
}

void Match::SpawnShot(int owner, int weapon, Vector2 at, Vector2 dir, float scale, bool fragment, bool drone, uint32_t also) {
    if (shots.size() >= 900) return;
    const WeaponDef& w = Weapon(weapon);
    const Stats& s = fighters[owner].stats;
    Shot p;
    p.id = nextId_++; p.weapon = static_cast<uint8_t>(weapon); p.owner = static_cast<int8_t>(owner);
    p.pos = p.start = at;
    const bool own = weapon < kWeaponCount;  // what comes from a power does not carry every other power
    p.vel = Vector2Scale(dir, w.speed * (1 + (s.range - 1) * .5f) * (own ? s.shotSpeed : 1.0f) * (fragment && own ? .7f : 1.0f));
    p.radius = w.radius * s.size * (fragment && own ? .7f : 1.0f);
    p.life = w.life * (1 + (s.range - 1) * .6f) * (fragment && own ? .4f : 1.0f);
    p.crit = rng.Chance(During(HazardKind::Criticals) && !fighters[owner].kind ? 1.0f : s.critChance);
    p.damage = w.damage * scale * s.damage * (p.crit ? s.critDamage : 1.0f);
    p.homing = w.homing;
    p.blast = w.blast * (s.Has(C_Bombardier) ? 1.5f : 1.0f) * (fragment && own ? .7f : 1.0f);
    if (p.blast <= 0 && !drone && rng.Chance(s.explosiveChance)) p.blast = 30 * (s.Has(C_Bombardier) ? 1.5f : 1.0f);
    p.knock = w.knock * s.knock;
    p.gravity = w.gravity;
    p.bounces = w.bounces + (own ? s.bounces : 0) + (During(HazardKind::Bouncy) && !(w.flags & (WF_Mine | WF_Stick | WF_Puddle | WF_Boomerang)) ? 3 : 0);
    p.pierce = w.pierce + (own ? s.pierce : 0);
    p.flags = (fragment && own ? w.flags & ~kNoFragment : w.flags) | also;
    if (also & WF_Orbit) { p.life = 2.4f; p.pierce += 4; }
    if (own && !fragment && !drone) {
        if (s.dig) p.flags |= WF_Dig;
        const bool plain = !(w.flags & (WF_Mine | WF_Stick | WF_Fuse | WF_Orbit | WF_Teleport | WF_Hook));
        if (s.ghostShot && plain) p.flags |= WF_Ghost;
        if (s.returning && plain) { p.flags |= WF_Boomerang; p.pierce += 2; }
        if (s.growing) p.flags |= WF_Grow;
        if (s.split > 0 && rng.Chance(s.split)) p.flags |= WF_Split;
        if (s.chainShot > 0 && rng.Chance(s.chainShot)) { p.flags |= WF_Chain; ++p.pierce; }
    }
    if (During(HazardKind::GlassWalls) && !(p.flags & (WF_Mine | WF_Stick | WF_Fuse | WF_Orbit | WF_Teleport | WF_Hook | WF_Puddle))) p.flags |= WF_Ghost;
    p.fragment = fragment; p.drone = drone;
    p.lag = owner < static_cast<int>(lag.size()) && fighters[owner].human ? lag[static_cast<size_t>(owner)] : 0;
    if ((w.flags & WF_Random) ? rng.Chance(w.elementChance) : own && s.randomElement > 0 && rng.Chance(s.randomElement)) p.element = static_cast<Element>(rng.Range(1, 4));
    else if (rng.Chance(w.elementChance)) p.element = w.element;
    else if (rng.Chance(s.fire)) p.element = Element::Fire;
    else if (rng.Chance(s.ice)) p.element = Element::Ice;
    else if (rng.Chance(s.shock)) p.element = Element::Shock;
    else if (rng.Chance(s.poison)) p.element = Element::Poison;
    shots.push_back(p);
    const int flags = (fragment ? 1 : 0) | (drone ? 2 : 0) | (static_cast<int>(p.element) << 2) | (p.crit ? 32 : 0) | (p.blast > 0 ? 64 : 0);
    Emit(EventType::ShotSpawn, owner, weapon, p.pos, p.vel, p.life, flags, p.id);
    events.back().extra = ShotExtra(p);
    for (size_t i = 0; i < kExtraFlags.size(); ++i) if ((p.flags & ~w.flags) & kExtraFlags[i]) events.back().d |= static_cast<uint8_t>(1u << i);
}

void Match::Shoot(int slot) {
    Fighter& f = fighters[slot];
    const int id = f.WeaponId();
    const WeaponDef& w = Weapon(id);
    ++f.shotCount;
    const Vector2 c = f.kind >= K_Brute ? f.Heart() : f.Center(), dir = SafeDirection(Vector2Subtract(f.aim, c));
    // Do not spawn on the far side of a wall the barrel pokes through.
    Vector2 muzzle = Vector2Add(c, Vector2Scale(dir, 12));
    if (!Sees(c, muzzle) || world::CircleHitsSolid(map, muzzle, w.radius)) muzzle = c;
    float scale = 1;
    const float missing = 1 - std::clamp(f.hp / f.stats.maxHp, 0.0f, 1.0f);
    scale *= 1 + f.stats.fury * (f.stats.Has(C_Berserker) && f.adrenaline > 0 ? 1.0f : missing);
    if (f.stats.lastBullet && f.ammo[f.hand] == 1) scale *= 3;
    if (f.stats.firstShot > 0 && f.ammo[f.hand] == MagSize(f, id)) scale *= 1 + f.stats.firstShot;
    const int count = w.pellets + f.stats.extraShots * (w.pellets > 3 ? 2 : 1);
    const float spread = w.spread * f.stats.spread + (count > 1 && w.pellets == 1 ? .05f * (count - 1) : 0);
    for (int i = 0; i < count; ++i) {
        const float fan = count > 1 ? (static_cast<float>(i) / (count - 1) * 2 - 1) * spread + rng.Signed() * spread * .18f : rng.Signed() * spread;
        const Vector2 way = Vector2Rotate(dir, fan);
        if (w.flags & WF_Beam) Beam(slot, way, w.speed * w.life * f.stats.range, w.damage * scale * f.stats.damage * (rng.Chance(f.stats.critChance) ? f.stats.critDamage : 1.0f), w.radius * f.stats.size, id, &muzzle);
        else if (w.flags & WF_Rain) {  // from as high as the ceiling lets it
            const float far = std::min(340.0f, Vector2Distance(f.aim, c));
            Vector2 at = Vector2Add(c, Vector2Scale(dir, far));
            at.x += count > 1 ? (static_cast<float>(i) - (count - 1) * .5f) * 20 + rng.Signed() * 6 : 0;
            const float floor = at.y;
            while (at.y > floor - 170 && !world::IsSolid(map, static_cast<int>(at.x / kTile), static_cast<int>((at.y - 10) / kTile))) at.y -= 8;
            SpawnShot(slot, id, {at.x, at.y - static_cast<float>(i % 2) * 4}, {0, 1}, scale, false, false);
        }
        else SpawnShot(slot, id, muzzle, (w.flags & WF_Orbit) ? Vector2Rotate(dir, i * 2 * PI / count) : way, scale, false, false);
    }
    React(slot, When::Shot, muzzle);
    if (f.stats.doubleShot > 0 && !f.doubling && rng.Chance(f.stats.doubleShot)) { f.doubling = true; const int16_t had = f.ammo[f.hand]; Shoot(slot); f.ammo[f.hand] = had; f.doubling = false; }
    f.muzzle = .06f;
    if (w.flags & WF_Kick) Push(slot, Vector2Scale(dir, -std::min(230.0f, w.damage * w.pellets * 2.1f) * (w.cooldown < .1f ? .25f : 1.0f)));
    if (f.stats.beam && ++f.beamCount >= f.stats.beam) { f.beamCount = 0; Beam(slot, dir, 520, 42 * f.stats.damage * scale, 7 * f.stats.size); }
    if (!PickWeapons() && !(endlessAmmo && slot == 0) && !During(HazardKind::EndlessAmmo) && !(f.stats.Has(C_LeadStorm) && rng.Chance(.3f)) && !(f.stats.freeShot > 0 && rng.Chance(f.stats.freeShot))) --f.ammo[f.hand];
    f.ranDry = Dry(slot, f.hand);
}

void Match::ApplyElement(int victim, Element element, int owner, float damage) {
    Fighter& v = fighters[victim];
    if (!v.alive || element == Element::None || v.invulnerable > 0) return;
    const Stats& s = fighters[owner].stats;
    const float last = s.effectTime * v.stats.effectTaken * (IsBoss(v.kind) ? .7f : 1.0f);
    switch (element) {
        case Element::Fire:
            if (v.frozen > 0 && s.Has(C_ThermalShock)) { v.frozen = 0; Explode(v.Center(), 44, 26 * s.elementPower, owner, 160, -1); }
            v.burn = std::max(v.burn, 3 * last); v.burnOwner = static_cast<int8_t>(owner); v.burnPower = s.elementPower; break;
        case Element::Ice: v.frozen = std::max(v.frozen, 1.5f * std::sqrt(s.elementPower) * last); break;
        case Element::Poison:
            v.poison = std::max(v.poison, 5 * last); v.poisonStacks = std::min(4, v.poisonStacks + 1); v.poisonOwner = static_cast<int8_t>(owner); v.poisonPower = s.elementPower; break;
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
        if ((d > radius + 6 && !(IsGiant(f.kind) && Touches(i, at, radius * .6f))) || (!IsGiant(f.kind) && !Sees(at, c))) continue;
        const float falloff = 1 - .55f * std::clamp(d / radius, 0.0f, 1.0f);
        const Vector2 away = d > 1 ? SafeDirection(Vector2Subtract(c, at)) : Vector2{0, -1};
        if (i == owner) {  // no self damage: explosive jumps are a movement tool
            if (!(flags & WF_Pull)) Push(i, Vector2Scale(Vector2{away.x, away.y - .35f}, knock * 1.5f * falloff));
            continue;
        }
        if (owner >= 0 && !Foes(owner, i)) continue;
        if (f.shieldUp && f.shield > 0 && Blocks(f, Vector2Add(c, Vector2Scale(away, -12)), 0)) {
            f.shield -= damage * falloff * f.stats.blockCost * (owner >= 0 && weapon >= 0 && (Weapon(weapon).flags & WF_Breaker) ? 3.0f : 1.0f); f.shieldQuiet = 0;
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
        if (v.going != S_Guard) v.shield -= p.damage * v.stats.blockCost * (1 + a.stats.breaker) * ((p.flags & WF_Breaker) ? 3.0f : 1.0f);
        v.shieldQuiet = 0;
        Emit(EventType::Block, victim, p.owner, p.pos);
        if (v.stats.bloodShield > 0) Heal(victim, p.damage * v.stats.bloodShield);
        React(victim, When::Block, p.pos, p.owner);
        if (v.going == S_Guard) {  // back to the sender
            Emit(EventType::ShotEnd, victim, 1, p.pos, {}, 0, 0, p.id);
            const Vector2 back = SafeDirection(Vector2Negate(p.vel)); const int weapon = p.weapon; const float strength = .6f;
            p.life = 0; p.blast = 0; p.flags &= ~static_cast<uint32_t>(WF_Split | WF_Teleport | WF_Hook);
            const Vector2 from = p.pos;
            if (!(Weapon(weapon).flags & (WF_Fuse | WF_Stick | WF_Mine | WF_Orbit))) SpawnShot(victim, weapon, from, back, strength, true, true);
            return;
        }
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
            const Vector2 back = SafeDirection(Vector2Subtract(v.aim, v.Center()));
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
    if ((p.flags & WF_Stick) && !p.stuck) {  // now it rides on its victim
        p.stuck = true; p.stuckTo = static_cast<int8_t>(victim); p.vel = {}; p.gravity = 0; p.life = 1.1f;
        return;
    }
    if (p.stuck && (p.flags & WF_Stick)) return;
    float damage = p.damage;
    if ((p.flags & WF_Execute) && v.hp < v.stats.maxHp * .35f) damage *= 2;
    if (!p.crit && a.stats.Has(C_HeadHunter) && v.hp < v.stats.maxHp * .3f) { damage *= a.stats.critDamage; p.crit = true; }
    if (p.flags & WF_Grow) damage *= 1 + std::min(.8f, p.age * 1.1f);
    if (HeadShot(victim, p.pos) && !p.crit) { damage *= std::max(1.8f, a.stats.critDamage); p.crit = true; }  // hard to miss a head like that
    if (a.stats.Has(C_Marksman)) damage *= 1 + .8f * std::clamp(Vector2Distance(p.start, p.pos) / 420, 0.0f, 1.0f);
    if (p.blast <= 0) {
        const Vector2 from = (p.flags & WF_Pull) ? Vector2Add(v.Center(), p.vel) : Vector2Subtract(p.pos, Vector2Scale(SafeDirection(p.vel), 20));
        Hurt(victim, damage, p.owner, from, p.knock, p.weapon, p.crit);
    }
    ApplyElement(victim, p.element, p.owner, damage);
    if (p.blast > 0) { p.life = 0; return; }
    if (p.flags & WF_Puddle) return;
    if (p.pierce > 0) {
        --p.pierce; p.damage *= .85f;
        if (p.flags & WF_Chain) {  // straight to the next one
            const Vector2 from = p.pos;
            const int next = NearestEnemy(from, p.owner, 230, true, p.hitMask);
            if (next >= 0) {
                p.vel = Vector2Scale(SafeDirection(Vector2Subtract(fighters[next].Heart(), from)), std::max(260.0f, Vector2Length(p.vel)));
                p.life = std::max(p.life, .5f);
                Emit(EventType::ShotEnd, p.owner, 0, from, {}, 0, 0, p.id);
                p.id = nextId_++;
                Emit(EventType::ShotSpawn, p.owner, p.weapon, from, p.vel, p.life, (static_cast<int>(p.element) << 2) | (p.crit ? 32 : 0), p.id);
                events.back().extra = ShotExtra(p);
            }
        }
    } else p.life = 0;
}

void Match::SteerShot(Shot& p, float dt) {
    if ((p.flags & WF_Boomerang) && p.age > .55f && p.owner >= 0) {
        if (!p.returning) { p.returning = true; p.hitMask.reset(); }
        const Vector2 to = SafeDirection(Vector2Subtract(fighters[p.owner].Center(), p.pos));
        p.vel = Vector2Lerp(p.vel, Vector2Scale(to, Weapon(p.weapon).speed * 1.1f), std::min(1.0f, 7 * dt));
        return;
    }
    if ((p.flags & WF_Orbit) && p.owner >= 0) {
        constexpr float kTurns = 1.5f;
        const Fighter& o = fighters[p.owner];
        if (p.age < kTurns) {
            const float angle = p.age * 8 + (p.id % 6) * PI / 3, reach = 14 + 26 * std::min(1.0f, p.age * 2.5f);
            p.pos = Vector2Add(o.Center(), Vector2Rotate({reach, 0}, angle));
            if (static_cast<int>(p.age * 2) != static_cast<int>((p.age - dt) * 2)) p.hitMask.reset();
        } else if (!p.returning) {
            p.returning = true; p.hitMask.reset();
            const Vector2 aim = o.alive ? Vector2Subtract(o.aim, p.pos) : p.vel;
            p.vel = Vector2Scale(SafeDirection(aim), std::max(300.0f, Weapon(p.weapon).speed));
        }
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
            if (!Foes(p.owner, i) || !f.active || !f.alive || f.human || IsBoss(f.kind)) continue;  // people feel the final pull
            const Vector2 d = Vector2Subtract(p.pos, f.Center());
            if (Vector2LengthSqr(d) < 80 * 80) f.body.vel = Vector2Add(f.body.vel, Vector2Scale(SafeDirection(d), 620 * dt));
        }
    }
}

bool Match::MoveShot(Shot& p, float dt) {
    if (p.stuck) return true;
    if ((p.flags & WF_Orbit) && !p.returning) return true;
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
    if (p.flags & WF_Spiral) {
        const Vector2 d = SafeDirection(p.vel); const float side = (p.id & 1) ? 1.0f : -1.0f;
        const Vector2 turned = Vector2Add(step, Vector2Scale({-d.y, d.x}, std::cos(p.age * 13) * 190 * side * dt));
        if (!world::CircleHitsSolid(map, Vector2Add(p.pos, turned), std::min(p.radius, 3.0f))) step = turned;
    }
    const float r = std::min(p.radius, 3.0f);  // large shots still fit through doors
    auto blocked = [&](Vector2 at) { return world::CircleHitsSolid(map, at, r); };
    const bool ghost = (p.flags & WF_Boomerang) && p.returning;
    if (ghost || (p.flags & WF_Ghost)) {
        p.pos = Vector2Add(p.pos, step);
        return p.pos.x > -60 && p.pos.y > -400 && p.pos.x < world::MapWidth(map) * kTile + 60 && p.pos.y < world::MapHeight(map) * kTile + 60;
    }
    if ((p.flags & WF_Hook) && p.owner >= 0) {  // it also holds on to the platforms people can jump through
        const Vector2 next = Vector2Add(p.pos, step);
        if (OnPlatform(map, next) && !OnPlatform(map, p.pos) && Vector2Distance(next, fighters[p.owner].Center()) > 26) { p.pos = next; p.stuck = true; return false; }
    }
    const bool hitX = blocked({p.pos.x + step.x, p.pos.y});
    const bool hitY = blocked({p.pos.x, p.pos.y + step.y});
    if (!hitX && !hitY && !blocked(Vector2Add(p.pos, step))) { p.pos = Vector2Add(p.pos, step); return true; }
    if (p.flags & (WF_Mine | WF_Puddle | WF_Stick)) {
        p.stuck = true; p.vel = {}; p.gravity = 0;
        if (p.flags & WF_Stick) p.life = std::min(p.life, 1.1f);
        return true;
    }
    if ((p.flags & WF_Fuse) && p.bounces <= 0) {  // rolls and waits
        if (hitY || !hitX) { p.vel.y = std::fabs(p.vel.y) > 70 ? -p.vel.y * .3f : 0; p.vel.x *= std::max(0.0f, 1 - 5 * dt); }
        if (hitX) p.vel.x = -p.vel.x * .4f;
        return true;
    }
    if (p.flags & WF_Boomerang) { p.age = std::max(p.age, .56f); p.vel = Vector2Negate(p.vel); return true; }
    if (p.bounces <= 0) return false;
    --p.bounces;
    if (hitX || !hitY) p.vel.x = -p.vel.x;
    if (hitY || !hitX) p.vel.y = -p.vel.y * ((p.flags & WF_Fuse) ? .5f : p.gravity > 0 ? .8f : 1.0f);
    if (p.flags & WF_Fuse) p.vel.x *= .75f;
    p.hitMask.reset();
    if (p.owner >= 0 && fighters[p.owner].stats.Has(C_Pinball)) {
        p.damage *= 1.3f;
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
    if ((s.flags & WF_Teleport) && s.owner >= 0 && fighters[s.owner].alive && !fighters[s.owner].kind) Teleport(s.owner, Vector2Subtract(s.pos, Vector2Scale(SafeDirection(s.vel), 9)));
    if ((s.flags & WF_Hook) && s.owner >= 0 && fighters[s.owner].alive) {
        const Vector2 d = Vector2Subtract(s.pos, fighters[s.owner].Center()); const float far = Vector2Length(d);
        const bool deck = s.stuck && OnPlatform(map, s.pos);  // from below it takes one all the way to the top
        const bool held = deck || world::CircleHitsSolid(map, Vector2Add(s.pos, Vector2Scale(SafeDirection(s.vel), 6)), 5) || s.hitMask.any();
        if (far > 20 && held) {
            Emit(EventType::Chain, s.owner, 253, fighters[s.owner].Center(), s.pos);
            Push(s.owner, Vector2Subtract(Vector2{d.x / far * 560, d.y / far * 560 - (deck && d.y < 0 ? 170 : 90)}, Vector2Scale(fighters[s.owner].body.vel, .8f)));
        }
    }
    if ((s.flags & WF_Split) && !s.fragment) {
        const int n = 6;
        const Vector2 at = Vector2Subtract(s.pos, Vector2Scale(SafeDirection(s.vel), 5));
        for (int i = 0; i < n; ++i) SpawnShot(s.owner, s.weapon, at, Vector2Rotate({0, -1}, (i - (n - 1) * .5f) * .75f), .45f, true, false);
        if (s.element == Element::Poison && Weapon(s.weapon).cls == WeaponClass::Grenade) for (int i = 0; i < 4; ++i) SpawnShot(s.owner, W_Toxic, at, Vector2Rotate({0, -1}, (i - 1.5f) * .8f), 1.4f, true, true);
        if (s.element == Element::Fire && Weapon(s.weapon).cls == WeaponClass::Grenade) for (int i = 0; i < 7; ++i) SpawnShot(s.owner, W_Ember, at, Vector2Rotate({0, -1}, (i - 3) * .45f), 3 + rng.Unit() * 3, true, true);
    }
}

void Match::StepShots(float dt) {
    const size_t count = shots.size();
    for (size_t i = 0; i < count; ++i) {
        shots[i].age += dt; shots[i].life -= dt;
        SteerShot(shots[i], dt);
        if (shots[i].stuckTo >= 0) {
            const Fighter& on = fighters[shots[i].stuckTo];
            if (on.active && on.alive) shots[i].pos = {on.Center().x, on.Center().y - 3}; else shots[i].stuckTo = -1;
        }
        if (shots[i].stuck && (shots[i].flags & WF_Mine)) {
            const int touched = shots[i].age > .5f ? NearestEnemy(shots[i].pos, shots[i].owner, 30, false) : -1;
            if (touched >= 0) shots[i].life = 0;
        }
        if ((shots[i].flags & WF_Flak) && shots[i].age > .06f && NearestEnemy(shots[i].pos, shots[i].owner, 30, false) >= 0) shots[i].life = 0;
        if (shots[i].flags & (WF_Puddle | WF_Vortex | WF_Trail)) if ((shots[i].tick -= dt) <= 0) {
            const Shot now = shots[i];
            shots[i].tick = (now.flags & WF_Trail) && !(now.flags & WF_Vortex) ? .13f : (now.flags & WF_Puddle) ? .5f : .28f;
            if (now.flags & WF_Puddle) shots[i].hitMask.reset();
            if ((now.flags & WF_Trail) && !now.fragment && !now.stuck) SpawnShot(now.owner, W_Ember, now.pos, {0, 1}, 1, true, true);
            if (now.flags & WF_Vortex) for (int t = 0; t < kMaxFighters; ++t) {
                Fighter& f = fighters[t];
                if (!f.active || !f.alive || !Foes(now.owner, t)) continue;
                const Vector2 d = Vector2Subtract(now.pos, f.Heart()); const float far = Vector2Length(d);
                if (far > 74 + 5 * f.scale) continue;
                if (far > 8) Push(t, Vector2Scale(d, 95 / far));
                Hurt(t, now.damage * .45f, now.owner, now.pos, 0, now.weapon);
                if (rng.Chance(.35f)) ApplyElement(t, now.element, now.owner, now.damage * .4f);
            }
        }
        const float travel = Vector2Length(shots[i].vel) * dt;
        const int steps = std::clamp(static_cast<int>(std::ceil(travel / 4)), 1, 10);
        bool wall = false, direct = false;
        // Only whoever is close enough to be touched during this step.
        std::array<uint8_t, kMaxFighters> close; int some = 0;
        for (int t = 0; t < kMaxFighters; ++t) {
            const Fighter& f = fighters[t];
            if (!f.active || !f.alive || !Foes(shots[i].owner, t)) continue;
            const float reach = f.kind == K_Dragon ? 9000.0f : travel + shots[i].radius + 24 + 10 * f.scale * f.wide + shots[i].lag * 200; const Vector2 c = f.Heart();
            if (std::fabs(c.x - shots[i].pos.x) < reach && std::fabs(c.y - shots[i].pos.y) < reach + (f.scale > 4 ? 60 : 24)) close[static_cast<size_t>(some++)] = static_cast<uint8_t>(t);
        }
        for (int n = 0; n < steps && shots[i].life > 0 && !wall; ++n) {
            Shot& p = shots[i];
            wall = !MoveShot(p, dt / steps);
            if (p.returning && Vector2Distance(p.pos, fighters[p.owner].Center()) < 12) { p.life = 0; break; }
            for (int k = 0; k < some && shots[i].life > 0; ++k) {
                const int t = close[static_cast<size_t>(k)]; const Fighter& f = fighters[t];
                if (!f.active || !f.alive || !Foes(shots[i].owner, t) || shots[i].hitMask[static_cast<size_t>(t)]) continue;
                const bool body = Touches(t, shots[i].pos, shots[i].radius) || HeadShot(t, shots[i].pos);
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
            if (direct || (shots[i].flags & (WF_Flak | WF_Stick))) Emit(EventType::ShotEnd, 0, 0, shots[i].pos, {}, 0, 0, shots[i].id);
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
    p.flags = p.fragment && e.b < kWeaponCount ? w.flags & ~kNoFragment : w.flags;
    for (size_t i = 0; i < kExtraFlags.size(); ++i) if (e.d & (1u << i)) p.flags |= kExtraFlags[i];
    p.bounces = e.extra & 15; p.homing = ((e.extra >> 4) & 15) * .5f; p.radius = (e.extra >> 8) / 8.0f;
    shots.push_back(p);
}

void Match::EndReplicaShot(uint16_t id) {
    shots.erase(std::remove_if(shots.begin(), shots.end(), [id](const Shot& p) { return p.id == id; }), shots.end());
}

uint32_t Match::AcceptRemoteBody(Fighter& f, const FighterInput& in, float dt) {
    // Dash charges and jumps only matter to the HUD of that player; the host
    // checks that the reported path is possible and derives what happened.
    // Lost packets hide movement, so silence allows a longer jump; standing still does not.
    f.leash = std::min(f.leash + 1000 * dt, kLeash + 1000 * std::min(f.silence, 1.0f));
    if (in.sequence != f.heard) { f.heard = in.sequence; f.silence = 0; } else f.silence += dt;
    if (in.epoch != f.epoch) return 0;  // still describes the body before a respawn
    const float moved = Vector2Distance(in.pos, f.body.pos);
    const auto rock = [&](Vector2 p) { return TileUnder(map, {p.x + kBodySize.x * .5f, p.y + kBodySize.y * .5f}) == '#'; };
    if (moved > f.leash || (rock(in.pos) && !rock(f.body.pos))) { ++f.epoch; return 0; }  // impossible: send it back
    f.leash -= moved;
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
    const float slow = (f.frozen > 0 ? .5f : 1.0f) * (f.shieldUp ? std::min(1.0f, .72f * f.stats.shieldRun) : 1.0f);
    const Vector2 before = f.Center();
    const float fall = f.body.vel.y;
    const uint32_t ev = IsGiant(f.kind) ? 0 : in.remote ? AcceptRemoteBody(f, in, dt) : MoveBody(map, f.body, in, moving, slow, dt);
    if (ev) Emit(EventType::Body, slot, static_cast<int>(ev), f.Center());
    if ((ev & BE_AirJump) && f.stats.Has(C_Kangaroo)) Explode({f.Center().x, f.Center().y + 8}, 42, 18, slot, 40, -1);
    if ((ev & BE_Lava) && f.lavaLock <= 0) { f.lavaLock = .3f; if (!f.kind) Hurt(slot, 16, -1, before, 0, -1); if (!f.alive) return; }
    if ((ev & BE_DashEnd) && f.stats.Has(C_Comet)) Explode(f.Center(), 46, 28, slot, 90, -1);
    if ((ev & BE_Land) && f.stats.Has(C_Meteor) && fall > 300) Explode({f.Center().x, f.Center().y + 6}, 52, 34, slot, 60, -1);
    if (ev & BE_AirJump) React(slot, When::AirJump, {f.Center().x, f.Center().y + 8});
    if (ev & BE_Dash) React(slot, When::Dash, before);
    if ((ev & BE_Land) && fall > 300) React(slot, When::Land, {f.Center().x, f.Center().y + 6});
    StepPowers(slot, dt);
    if (!f.alive) return;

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
    if (!f.kind && !(god && slot == 0) && IsChaos(config.mode) && Vector2Distance(f.Center(), zone.center) > zone.radius) {
        f.hp -= zone.Damage() * f.stats.worldTaken * dt; f.shieldQuiet = 0;
        if (f.hp <= 0) { Die(slot, f.lastHitBy, -1); if (!f.alive) return; }
    }
    if (f.stats.regen > 0) Heal(slot, f.stats.regen * dt);

    if (IsGiant(f.kind)) return;  // they do not use hands
    // Shield
    if (f.shield <= 0 && f.shieldBroken <= 0) { f.shield = 0; f.shieldBroken = 7 * f.stats.shieldPause / f.stats.shieldRegen; Emit(EventType::ShieldBreak, slot, 0, f.Center()); React(slot, When::ShieldBreak, f.Center()); }
    if (!f.kind && During(HazardKind::GoldShields)) { f.shieldBroken = 0; f.shield = std::min(f.stats.shieldMax, std::max(1.0f, f.shield) + 160 * dt); }
    if (!f.kind && During(HazardKind::NoShields)) f.shieldUp = false;
    if (f.shieldBroken > 0) { f.shieldBroken -= dt; if (f.shieldBroken <= 0) { f.shieldBroken = 0; f.shield = f.stats.shieldMax * .5f; } }
    f.shieldQuiet += dt;
    if (f.shield > 0 && (f.shieldQuiet > 3.5f * f.stats.shieldPause || (f.shieldUp && f.stats.Has(C_Fortress)))) f.shield = std::min(f.stats.shieldMax, f.shield + 24 * f.stats.shieldRegen * dt);
    f.shieldUp = in.shield && f.shield > 0 && f.shieldBroken <= 0 && !During(HazardKind::NoShields);

    // Actions
    if (in.choose != f.last.choose) {
        // Deathmatch, alone or in teams: the same button picks any weapon, with the hand in the top bit.
        if (PickWeapons()) { if (in.choice < kWeaponCount) SetWeapon(slot, in.choiceHand & 1, in.choice); }
        else Choose(slot, in.choice);
    }
    if (in.swap != f.last.swap && f.weapons[1 - f.hand] >= 0) {
        f.hand = static_cast<uint8_t>(1 - f.hand); f.reloadTime = 0; f.burstLeft = 0; f.fireCooldown = std::max(f.fireCooldown, .12f);
    }
    if (in.use != f.last.use) UseItem(slot, in.pocket);
    if (!f.alive) return;
    if (in.interact != f.last.interact) {
        int chest = NearChest(slot), drop = NearDrop(slot);
        if (in.pick) for (int i : Reach(slot)) if (drops[static_cast<size_t>(i)].id == in.pick) { drop = i; chest = -1; }  // chosen from the list
        if (chest >= 0) OpenChest(slot, chest); else if (drop >= 0) TakeDrop(slot, drop);
    }
    // Out of bullets for good: pulling the trigger takes the other weapon, or the
    // pistol when that one is empty too. Until then it can be held, and left for another.
    if (Dry(slot, f.hand) && (f.ranDry || (in.fire && (!f.last.fire || !f.human)) || Dry(slot, 1 - f.hand))) {
        const int other = 1 - f.hand;
        if (!Dry(slot, other)) { f.hand = static_cast<uint8_t>(other); f.fireCooldown = std::max(f.fireCooldown, .2f); }
        else { f.weapons[f.hand] = 0; f.ammo[f.hand] = static_cast<int16_t>(MagSize(f, 0)); }
        f.reloadTime = 0; f.burstLeft = 0;
    }
    f.ranDry = false;
    const WeaponDef& w = Weapon(f.WeaponId());
    const int mag = MagSize(f, f.WeaponId());
    const bool endless = EndlessAmmo(slot, f.WeaponId());
    const bool wantsReload = in.reload != f.last.reload && f.ammo[f.hand] < mag && (endless || f.reserve[f.hand] > 0);
    if (f.reloadTime <= 0 && (wantsReload || (f.ammo[f.hand] <= 0 && !Dry(slot, f.hand)))) {
        f.reloadTime = f.reloadTotal = w.reload * f.stats.reload; f.burstLeft = 0;
        Emit(EventType::Reload, slot, 0, f.Center());
        React(slot, When::Reload, f.Center());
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
    const bool eye = f.stats.Has(C_DroneEye);
    for (int d = 0; d < std::min(3, f.stats.drones + (f.supportDrones > 0 ? 2 : 0)); ++d) {
        f.droneCooldown[d] -= dt * (f.stats.Has(C_Swarm) ? 2.0f : 1.0f);
        if (f.droneCooldown[d] > 0) continue;
        const float angle = time * 2 + d * 2.1f;
        const Vector2 at{f.Center().x + std::cos(angle) * 16, f.Center().y - 14 + std::sin(angle * 2) * 3};
        const int t = NearestEnemy(at, slot, eye ? 420.0f : 210.0f, true);
        if (t < 0) continue;
        f.droneCooldown[d] = .95f;
        SpawnShot(slot, 0, at, SafeDirection(Vector2Subtract(fighters[t].Center(), at)), eye ? 1.1f : .6f, false, true);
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
        bool taken = drops[i].age > 60 && !drops[i].lasting;
        if (drops[i].weapon == -2 && drops[i].age > .3f)
            for (int s = 0; s < kContestants && !taken; ++s) {
                Fighter& f = fighters[s];
                if (!f.active || !f.alive || Vector2Distance(f.Center(), drops[i].pos) > 16 * f.stats.magnet) continue;
                if ((f.weapons[0] <= 0 || f.reserve[0] > 600) && (f.weapons[1] <= 0 || f.reserve[1] > 600)) continue;  // nothing to load
                AddReserve(s, 1.5f); taken = true;
                Emit(EventType::Heal, s, 1, drops[i].pos);
            }
        if (drops[i].weapon == -1 && drops[i].age > .3f)
            for (int s = 0; s < kMaxFighters && !taken; ++s) {
                Fighter& f = fighters[s];
                if (!f.active || !f.alive || f.kind || f.hp >= f.stats.maxHp || Vector2Distance(f.Center(), drops[i].pos) > 16 * f.stats.magnet) continue;
                Heal(s, 25); taken = true;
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
        zone.timer = zone.duration = zone.phase >= 6 ? 1e6f : 60.0f;  // a minute of calm between circles
        if (zone.phase < 6) Emit(EventType::ZonePhase, zone.phase, 1, zone.center, {}, zone.radius);
        return;
    }
    if (zone.timer > 0 || zone.phase >= 6) return;
    constexpr float factor[] = {.62f, .62f, .6f, .55f, .5f, 0};
    zone.fromCenter = zone.center; zone.fromRadius = zone.radius;
    zone.nextRadius = zone.radius * factor[zone.phase];
    // Close around a place where people can actually stand.
    const auto& area = nav.MainArea();
    zone.nextCenter = zone.center;
    zone.duration = zone.phase == 5 ? 34.0f : 30 - zone.phase * 2.5f;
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
    if (rng.Chance(.55f) && colossi_ < 3 && std::none_of(fighters.begin(), fighters.end(), [](const Fighter& f) { return f.active && IsGiant(f.kind); })) SummonGiant(zone.nextCenter);
    Emit(EventType::ZonePhase, zone.phase, 0, zone.nextCenter, {}, zone.nextRadius);
    // What was opened stays open: towards the end there is less and less to
    // take. One golden chest falls inside the next circle, worth a fight.
    if (zone.phase < 4 && chests.size() < 120) {
        std::vector<int> inside;
        for (int n : area) { const auto c = nav.Cell(n); if (Vector2Distance({c.x * kTile + 8, c.y * kTile + 8}, zone.nextCenter) < zone.nextRadius * .85f) inside.push_back(n); }
        if (!inside.empty()) {
            const auto c = nav.Cell(inside[rng.Range(0, static_cast<int>(inside.size()) - 1)]);
            chests.push_back({{c.x * kTile + 8, c.y * kTile + 8}, Rarity::Legendary, false, 0, true, P_COUNT});
            RollChest(chests.back());
        }
    }
}

void Match::Step(const std::array<FighterInput, kMaxFighters>& inputs, float dt) {
    if (over) { StepReplica(dt); return; }
    if (intro > 0) { intro = Falling(intro, dt); return; }
    time += dt;
    StepRules(dt);
    for (int i = 0; i < kContestants; ++i) fighters[i].scale = EventScale(i);
    for (int i = 0; i < kMaxFighters && !over; ++i) {
        Fighter& f = fighters[i];
        if (f.active && f.respawn > 0 && (f.respawn -= dt) <= 0) Respawn(i);
        if (!f.active || !f.alive) continue;
        if (f.kind) StepCreature(i, dt);
        if (!f.active || !f.alive) continue;
        FighterInput in = IsGiant(f.kind) ? FighterInput{} : f.human ? inputs[i] : sleepers ? f.last : brain_->Think(*this, i, dt);
        if (!f.human && !f.kind && During(HazardKind::ShortCircuit) && std::fabs(Beat().warn - BeatTime() - .06f) < .16f && (i * 7 + BeatHits()) % 10 < 7) in.jump = true;  // most of them know
        if (!f.human && sleepers) { in.move = 0; in.jump = in.down = in.dash = in.fire = in.shield = false; }
        if (!f.active) continue;
        StepFighter(i, in, dt);
        f.last = in;
    }
    if (!over && !TimeStopped()) StepShots(dt);
    StepWake(dt);
    StepDrops(dt);
    for (Chest& c : chests) if (c.open) c.openTime += dt;
}

void Match::StepReplica(float dt) {
    if (intro > 0) { intro = Falling(intro, dt); return; }
    time += dt;
    for (int i = 0; i < kContestants; ++i) fighters[i].scale = EventScale(i);
    if (!TimeStopped()) for (Shot& p : shots) {
        p.age += dt; p.life -= dt;
        SteerShot(p, dt);
        const int steps = std::clamp(static_cast<int>(std::ceil(Vector2Length(p.vel) * dt / 4)), 1, 10);
        for (int n = 0; n < steps && p.life > 0; ++n) if (!MoveShot(p, dt / steps)) p.life = 0;
    }
    shots.erase(std::remove_if(shots.begin(), shots.end(), [](const Shot& p) { return p.life <= 0; }), shots.end());
    for (Fighter& f : fighters) for (float* t : {&f.hurt, &f.muzzle, &f.invulnerable, &f.burn, &f.poison, &f.frozen, &f.shocked}) *t = Falling(*t, dt);
    for (Drop& d : drops) d.age += dt;
    for (Chest& c : chests) if (c.open) c.openTime += dt;
    StepWake(dt);
    if (zone.shrinking) {
        zone.timer = std::max(0.0f, zone.timer - dt);
        const float t = 1 - std::clamp(zone.timer / zone.duration, 0.0f, 1.0f);
        zone.radius = Lerp(zone.fromRadius, zone.nextRadius, t);
        zone.center = Vector2Lerp(zone.fromCenter, zone.nextCenter, t);
    } else zone.timer = std::max(0.0f, zone.timer - dt);
    if (hazard.warn > 0) hazard.warn -= dt; else hazard.left = std::max(0.0f, hazard.left - dt);
}

}  // namespace ac::royale
