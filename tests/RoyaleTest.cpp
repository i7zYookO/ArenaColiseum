// Headless checks of the Coliseo mode: content, arenas and complete bot matches.
#include "royale/Match.h"
#include "raymath.h"
#include <chrono>
#include <cmath>
#include <cstring>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
using namespace ac::royale;
namespace {
void Require(bool ok, const std::string& what) { if (!ok) throw std::runtime_error(what); }
constexpr float kDt = 1.0f / 60;

// A flat room with two people facing each other.
Arena Room() {
    Arena a; a.map.name = "Prueba";
    a.map.rows.assign(24, std::string(60, '.'));
    for (auto& r : a.map.rows) r[0] = r[59] = '#';
    a.map.rows[0].assign(60, '#'); a.map.rows[20].assign(60, '#'); a.map.rows[21] = a.map.rows[22] = a.map.rows[23] = a.map.rows[20];
    return a;
}
struct Duel {
    Match m; std::array<FighterInput, kMaxFighters> in{};
    explicit Duel(int people = 2, GameMode mode = GameMode::Chaos) {
        std::vector<PlayerEntry> p(people); for (auto& e : p) { e.active = true; e.name = "P"; }
        MatchConfig c; c.totalFighters = people; c.seed = 9; c.mode = mode; c.pace = 1;
        m.Start(Room(), c, p); for (int i = kContestants; i < kMaxFighters; ++i) m.Remove(i);
        m.zone.phase = 3; for (auto& f : m.fighters) f.lives = 0; m.zone.timer = 1000; m.chests.clear();
        for (int i = 0; i < people; ++i) { m.fighters[i].body.pos = {200.0f + i * 60, 20 * 16 - 16.0f}; m.fighters[i].invulnerable = 0; in[i].aim = {i ? 0.0f : 900.0f, 20 * 16 - 8.0f}; }
    }
    void Run(float seconds) { for (float t = 0; t < seconds; t += kDt) m.Step(in, kDt); }
    int Count(EventType e) const { int n = 0; for (const auto& x : m.events) n += x.type == e; return n; }
};

// What people asked for in 3.3: the weather, the colossus and a single extra life.
void TestWeather() {
    auto walk = [](HazardKind kind) { Duel d(1, GameMode::Test); if (kind != HazardKind::None) d.m.StartHazard(kind, .01f); d.Run(1); const float x = d.m.fighters[0].Center().x; d.in[0].move = 1; d.Run(1.5f); return d.m.fighters[0].Center().x - x; };
    const float normal = walk(HazardKind::None), snow = walk(HazardKind::Blizzard), turbo = walk(HazardKind::Turbo);
    std::cout << "  caminar 1.5 s: normal " << normal << " px, nevada " << snow << ", turbo " << turbo << "\n";
    Require(snow < normal * .8f && snow > normal * .3f, "snow slows down"); Require(turbo > normal * 1.15f, "turbo is faster");
    { Duel d(1, GameMode::Test); d.m.StartHazard(HazardKind::Tsunami, .01f); d.m.hazard.dir = 1; const float x = d.m.fighters[0].Center().x; float far = 0; for (int i = 0; i < 60 * 14 && d.m.hazard.kind == HazardKind::Tsunami; ++i) { d.Run(kDt); far = std::max(far, d.m.fighters[0].Center().x - x); }
      std::cout << "  el tsunami arrastra " << far << " px\n"; Require(far > 150, "the tsunami carries people away"); }
    { Duel d(1, GameMode::Test); const float y = d.m.fighters[0].Center().y; d.m.StartHazard(HazardKind::ZeroGravity, .01f); d.in[0].jump = true; d.Run(1.2f); const float up = y - d.m.fighters[0].Center().y; d.in[0] = {}; d.Run(1.5f);
      std::cout << "  gravedad cero: sube " << up << " px, luego " << y - d.m.fighters[0].Center().y << "\n"; Require(up > 60 && y - d.m.fighters[0].Center().y > 60, "zero gravity keeps people afloat"); }
    { Duel d; for (auto& f : d.m.fighters) f.lives = 0; d.m.zone.phase = 0; d.m.zone.timer = 1000; d.m.fighters[0].lives = 1; d.m.fighters[0].stats.revives = 0;
      d.m.Hurt(0, 9999, 1, {}, 0, 0); Require(!d.m.over && d.m.fighters[0].respawn > 0, "one extra life"); d.Run(5); Require(d.m.fighters[0].alive && d.m.fighters[0].lives == 0, "comes back once");
      d.m.fighters[0].invulnerable = 0; d.m.Hurt(0, 9999, 1, {}, 0, 0); Require(d.m.over && d.m.winner == 1, "the second fall is final"); }
    { Duel d; const auto rows = d.m.map.rows; for (int i = 0; i < 2; ++i) d.m.fighters[i].stats.maxHp = d.m.fighters[i].hp = 9000; const int c = d.m.SummonColossus({400, 200}); Require(c >= kContestants, "the colossus arrives"); d.Run(20);
      Require(d.m.map.rows != rows && d.m.fighters[0].hp + d.m.fighters[1].hp < 17900, "the colossus breaks the map and hurts"); }
    Require(MostFighters(GameMode::Chaos) == 100, "a hundred in Chaos");
}

void TestContent() {
    std::set<std::string> names;
    for (int i = 0; i < kWeaponCount; ++i) {
        const WeaponDef& w = Weapon(i);
        Require(names.insert(w.name).second, std::string("repeated weapon ") + w.name);
        Require(w.damage > 0 && w.cooldown > 0 && w.mag > 0 && w.speed > 0, std::string("weapon numbers ") + w.name);
        Duel d; d.m.GiveWeapon(0, i); d.m.fighters[1].stats.maxHp = 5000; d.m.fighters[1].hp = 5000;
        d.in[0].fire = true; d.in[0].aim = {260, 20 * 16 - 8.0f};
        d.Run(4);
        const float dps = (5000 - d.m.fighters[1].hp) / 4;
        Require(d.m.fighters[0].damageDone > 0 && dps > 0, std::string("weapon cannot hurt: ") + w.name);
        std::cout << "  " << static_cast<int>(w.rarity) << ' ' << w.name << ": " << std::lround(dps) << " dps\n";
    }
    for (int p = 0; p < P_COUNT; ++p) {
        PerkStacks s{}; const Stats base = ComputeStats(s); s[p] = 1; const Stats one = ComputeStats(s);
        Require(std::memcmp(&base, &one, sizeof(Stats)) != 0, std::string("perk does nothing: ") + PerkInfo(p).name);
    }
    for (int c = 0; c < C_COUNT; ++c) {
        PerkStacks s{}; s[ComboInfo(c).a] = ComboInfo(c).needA; Require(!ComputeStats(s).Has(static_cast<Combo>(c)), "combo needs both perks");
        s[ComboInfo(c).b] = ComboInfo(c).needB; Require(ComputeStats(s).Has(static_cast<Combo>(c)), std::string("combo unreachable: ") + ComboInfo(c).name);
        Require(ComboInfo(c).needA <= PerkInfo(ComboInfo(c).a).maxStacks && ComboInfo(c).needB <= PerkInfo(ComboInfo(c).b).maxStacks, "combo above the stack limit");
    }
}

void TestRules() {
    { Duel d; d.in[1].shield = true; d.in[0].fire = true; d.Run(.8f);
      Require(d.m.fighters[1].hp == d.m.fighters[1].stats.maxHp && d.m.fighters[1].shield < 50, "front shield absorbs bullets"); }
    { Duel d; d.in[1].shield = true; d.in[1].aim = {2000, 312}; d.in[0].fire = true; d.Run(.8f);
      Require(d.m.fighters[1].hp < d.m.fighters[1].stats.maxHp, "shield does not cover the back"); }
    { Duel d; for (int i = 0; i < 2; ++i) d.m.GivePerk(1, P_Mirror); d.m.GivePerk(1, P_Bounce); d.in[1].shield = true; d.in[0].fire = true; d.Run(1);
      Require(d.m.fighters[0].hp < d.m.fighters[0].stats.maxHp, "infinite mirror sends bullets back"); }
    { Duel d; d.m.GivePerk(1, P_Revive); d.m.Hurt(1, 500, 0, {}, 0, 0); Require(d.m.fighters[1].alive && !d.m.over, "second wind revives");
      d.m.fighters[1].invulnerable = 0; d.m.Hurt(1, 500, 0, {}, 0, 0);
      Require(!d.m.fighters[1].alive && d.m.over && d.m.winner == 0 && d.m.fighters[0].kills == 1, "last one standing wins"); }
    { Duel d; float top = 1e9f; auto jump = [&] { top = 1e9f; for (int i = 0; i < 135; ++i) { d.in[0].jump = i % 34 < 33; d.m.Step(d.in, kDt); top = std::min(top, d.m.fighters[0].body.pos.y); } d.in[0].jump = false; d.Run(1); return 304 - top; };
      const float one = jump(); d.m.GivePerk(0, P_Jump); const float two = jump(); d.m.GivePerk(0, P_Jump); const float three = jump(); std::cout << "  saltos " << one << " " << two << " " << three << "\n";
      Require(one > 100 && one < 124 && two > one + 60 && three > two + 20, "single, double and triple jump heights"); }
    { auto run = [](int shoes, bool jump) { Duel d; for (int i = 0; i < shoes; ++i) d.m.GivePerk(0, P_Speed); d.m.fighters[1].body.pos.x = 900; d.in[0].move = 1; d.Run(.4f); const float from = d.m.fighters[0].body.pos.x; d.in[0].jump = jump; int n = 0; do { d.m.Step(d.in, kDt); ++n; } while (jump ? !d.m.fighters[0].body.onGround : n < 60); return d.m.fighters[0].body.pos.x - from; };
      const float walk = run(0, false), fast = run(5, false), leap = run(0, true); std::cout << "  por segundo " << walk << ", con zapatillas " << fast << ", salto largo " << leap << "\n";
      Require(walk > 115 && walk < 145 && fast > walk * 1.5f && leap > 9 * 16, "slow start, faster with shoes, long jumps"); }
    { Duel d; d.in[0].dash = true; d.Run(.5f); Require(d.Count(EventType::Body) == 0 || std::fabs(d.m.fighters[0].body.pos.x - 200) < 1, "nobody starts with the dash");
      d.in[0].dash = false; d.m.GivePerk(0, P_DashCharge); d.Run(.1f); d.in[0].dash = true; d.Run(.3f); Require(d.m.fighters[0].body.pos.x > 240 && d.m.fighters[0].body.dashes == 0, "the dash is an upgrade"); }
    { Duel d; for (int i = 0; i < 400; ++i) { d.m.MakeOffer(0, 2); for (int p : d.m.fighters[0].offers.back().perks) Require(p != P_DashCooldown && p != P_DashGhost && p != P_DashFire, "dash upgrades wait for the dash"); d.m.fighters[0].offers.clear(); } }
    for (PerkSort s : {PerkSort::Kind, PerkSort::Name, PerkSort::Rarity}) { std::set<int> seen; int last = 0; for (int p : PerkOrder(s)) { seen.insert(p); if (s == PerkSort::Rarity) { Require(static_cast<int>(PerkInfo(p).rarity) >= last, "sorted by rarity"); last = static_cast<int>(PerkInfo(p).rarity); } } Require(seen.size() == P_COUNT, "every perk is listed once"); }
    Require(PerkOrder(PerkSort::Name)[0] == P_Adrenaline, "sorted by name");
    { Duel d; d.m.chests.push_back({d.m.fighters[0].Center(), Rarity::Rare, false, 0}); ++d.in[0].interact; d.Run(.1f);
      Require(d.m.chests[0].open && d.m.fighters[0].offers.size() == 1, "a chest offers perks");
      const int before = d.m.fighters[0].offers[0].perks[1]; d.in[0].choice = 1; ++d.in[0].choose; d.Run(.1f);
      Require(d.m.fighters[0].perks[before] == 1 && d.m.fighters[0].offers.empty(), "choosing applies the perk");
      Require(!d.m.drops.empty(), "a chest drops a weapon"); }
    { Duel d(3); d.m.GivePerk(0, P_Fire); d.m.GivePerk(0, P_Ice); d.m.fighters[1].frozen = 5; d.m.GiveWeapon(0, 17);
      d.in[0].fire = true; d.in[0].aim = d.m.fighters[1].Center(); d.Run(2); Require(d.Count(EventType::Blast) > 0, "thermal shock explodes"); }
    { Duel d(3); d.m.GivePerk(0, P_Drone); d.Run(3); Require(d.m.fighters[0].damageDone > 0, "drone fights alone"); }
    { Duel d; d.m.zone.radius = 5; d.m.zone.center = {2000, 2000}; d.Run(2); Require(d.m.fighters[0].hp < d.m.fighters[0].stats.maxHp, "outside the zone hurts"); }
}

void TestModes() {
    // Chaos: bullets run out and the weapon gives way to the pistol, which never does.
    { Duel d; d.m.GiveWeapon(0, 7); const int hand = d.m.fighters[0].hand; d.m.fighters[0].reserve[hand] = 5; d.m.fighters[0].ammo[hand] = 3; d.m.fighters[1].stats.maxHp = d.m.fighters[1].hp = 9000;
      d.in[0].fire = true; d.Run(6); Require(d.m.fighters[0].WeaponId() == 0 && d.m.fighters[0].ammo[d.m.fighters[0].hand] >= 0, "out of bullets: back to the pistol"); d.Run(20); Require(d.m.fighters[0].WeaponId() == 0 && d.m.fighters[0].damageDone > 300, "the pistol never runs out"); }
    // Deathmatch: any weapon at any time, endless, and people come back.
    { Duel d(2, GameMode::Deathmatch); d.in[0].choice = 33; ++d.in[0].choose; d.Run(.1f); Require(d.m.fighters[0].weapons[0] == 33, "choose any weapon"); d.in[0].choice = 128 | 14; ++d.in[0].choose; d.Run(.1f); Require(d.m.fighters[0].weapons[1] == 14 && d.m.fighters[0].weapons[0] == 33, "one for each hand");
      Require(d.m.chests.empty(), "no chests in deathmatch"); const int ammo = d.m.fighters[0].ammo[1]; d.in[0].fire = true; d.Run(8); std::cout << "  deathmatch " << ammo << " " << d.m.fighters[0].ammo[1] << " kills " << d.m.fighters[0].kills << " dano " << d.m.fighters[0].damageDone << " fin " << d.m.over << " x " << d.m.fighters[0].Center().x << " " << d.m.fighters[1].Center().x << "\n"; Require(d.m.fighters[0].ammo[1] == ammo && d.m.fighters[0].kills > 0 && d.m.fighters[0].offers.empty() && !d.m.over, "endless bullets and no perks");
      for (int k = d.m.fighters[0].kills; k < kDeathmatchKills; ++k) { d.m.fighters[1].alive = true; d.m.fighters[1].hp = 1; d.m.fighters[1].invulnerable = 0; d.m.Hurt(1, 50, 0, {}, 0, 0); } Require(d.m.over && d.m.winner == 0 && d.m.fighters[1].place == 2, "deathmatch ends with the kills"); }
    // Gun Game: each kill, another weapon and a different power.
    { Duel d(2, GameMode::GunGame); Require(d.m.fighters[0].WeaponId() == 0, "gun game starts with a pistol"); std::set<int> weapons;
      for (int k = 1; k <= kLadder; ++k) { d.m.fighters[1].alive = true; d.m.fighters[1].stats.revives = 0; d.m.fighters[1].hp = 1; d.m.fighters[1].invulnerable = 0; d.m.Hurt(1, 50, 0, {}, 0, 0); if (k < kLadder) { Require(d.m.fighters[0].WeaponId() == d.m.ladder[k], "next weapon of the ladder"); weapons.insert(d.m.ladder[k]); } }
      int powers = 0; for (uint8_t p : d.m.fighters[0].perks) powers += p > 0; Require(weapons.size() == kLadder - 1 && powers == kLadder - 1, "every step is different"); Require(d.m.over && d.m.winner == 0, "finishing the ladder wins"); }
    // Creatures: allied with each other, and the harder the better the reward.
    { int before = 0; for (int kind = K_Guard; kind < K_COUNT; ++kind) { Duel d; const int c = d.m.Spawn(kind, {400, 312}), other = d.m.Spawn(K_Guard, {430, 312}); Require(c >= kContestants && other > c, "room for creatures");
        d.m.fighters[c].invulnerable = d.m.fighters[other].invulnerable = 0; const float hp = d.m.fighters[c].hp; d.m.Hurt(c, 10, other, {}, 0, 0); Require(d.m.fighters[c].hp == hp, "creatures are allies");
        const size_t drops = d.m.drops.size(); d.m.Hurt(c, 5000, 0, {}, 0, 0); const int reward = static_cast<int>(d.m.drops.size() - drops + d.m.fighters[0].offers.size() * 2); Require(!d.m.fighters[c].active && !d.m.over && d.m.fighters[0].kills == 0, "a creature is not a rival"); if (kind > K_Guard) Require(reward > before, "harder boss, better reward"); before = reward; } }
    { Duel d; const int c = d.m.Spawn(K_Titan, {330, 312}); d.m.fighters[0].stats.maxHp = d.m.fighters[0].hp = d.m.fighters[1].stats.maxHp = d.m.fighters[1].hp = 9000; d.Run(25); Require(d.Count(EventType::Warn) >= 3 && d.m.fighters[c].damageDone > 0, "the boss warns and attacks"); }
    // Blocks break, except the frame and the floor under a chest.
    { Duel d; d.m.map.rows[10].replace(5, 30, 30, '#'); d.m.chests.push_back({{20 * 16.0f + 8, 9 * 16.0f + 8}, Rarity::Rare, false, 0});
      Require(d.m.Dig({10 * 16.0f + 8, 10 * 16.0f + 2}, 20) > 0 && d.m.map.rows[10][10] == '.', "a blast opens a hole"); d.m.Dig({20 * 16.0f + 8, 10 * 16.0f + 2}, 40); Require(d.m.map.rows[10][20] == '#', "chests keep their floor"); d.m.Dig({8, 160}, 40); Require(d.m.map.rows[10][0] == '#', "the frame never breaks");
      Match copy; MatchConfig c; c.seed = 9; copy.Start(Room(), c, {}, true); copy.map.rows[10].replace(5, 30, 30, '#'); for (const auto& e : d.m.events) if (e.type == EventType::Dig) copy.BreakTiles(e.pos, e.id | (static_cast<uint32_t>(e.extra) << 16)); Require(copy.map.rows == d.m.map.rows, "guests break the same blocks"); }
    { Duel d; d.m.GivePerk(0, P_Dig); d.in[0].aim = {216, 900}; d.in[0].fire = true; d.Run(6); Require(d.Count(EventType::Dig) > 0, "the digging power breaks blocks with a pistol"); }
    { Duel d; d.m.GivePerk(0, P_Beam); d.m.map.rows[19][14] = '#'; d.m.map.rows[18][14] = '#'; d.in[0].fire = true; d.Run(4); Require(d.Count(EventType::Beam) > 0 && d.m.fighters[0].damageDone > 0, "the laser goes through walls"); }
    // Events of the arena.
    for (int k = 1; k < static_cast<int>(HazardKind::Count); ++k) { Duel d; for (auto& f : d.m.fighters) f.hp = f.stats.maxHp = 9000; const auto rows = d.m.map.rows; const size_t drops = d.m.drops.size(); d.m.StartHazard(static_cast<HazardKind>(k), .5f); const float x = d.m.fighters[0].Center().x; float top = 1e9f;
      for (int i = 0; i < 60 * 14; ++i) { d.in[0].jump = i % 60 < 40; d.m.Step(d.in, kDt); top = std::min(top, d.m.fighters[0].body.pos.y); }
      const float hurt = 9000 - d.m.fighters[0].hp;
      switch (static_cast<HazardKind>(k)) { case HazardKind::Meteors: Require(d.Count(EventType::Meteor) > 20 && hurt > 0, "meteors"); break; case HazardKind::Lava: Require(hurt > 10 && top < 220, "lava rises"); break; case HazardKind::Tsunami: Require(hurt > 0 && std::fabs(d.m.fighters[0].Center().x - x) > 40, "the wave drags"); break;
        case HazardKind::LowGravity: Require(top < 190, "low gravity jumps"); break; case HazardKind::Loot: Require(d.m.drops.size() >= drops + 6, "loot rain"); break; case HazardKind::Quake: Require(d.m.map.rows != rows, "quake breaks floors"); break; default: break; } }
    // Test mode: alone, never ends, everything can be added and removed.
    { Duel d(1, GameMode::Test); d.Run(1); d.m.Hurt(0, 9999, -1, {}, 0, -1); Require(!d.m.over && d.m.fighters[0].respawn > 0, "test mode never ends"); d.Run(3); Require(d.m.fighters[0].alive, "comes back"); d.m.god = true; d.m.Hurt(0, 9999, -1, {}, 0, -1); Require(d.m.fighters[0].alive, "god mode");
      d.m.SetPerk(0, P_Drone, 2); Require(d.m.fighters[0].stats.drones == 2, "add a power"); d.m.SetPerk(0, P_Drone, 0); Require(d.m.fighters[0].stats.drones == 0, "remove a power"); const int bot = d.m.Spawn(K_Contestant, {500, 312}); Require(bot > 0 && bot < kContestants, "add a bot"); d.m.Remove(bot); Require(!d.m.fighters[bot].active, "remove a bot"); d.Run(5); }
}

void TestArenas() {
    for (const Arena& a : BuildArenas()) {
        NavGraph g; g.Build(a.map);
        const std::string name = a.map.name;
        Require(g.MainArea().size() * 100 >= static_cast<size_t>(g.NodeCount()) * 95, name + ": too many unreachable places");
        Require(a.map.rows[0].size() * a.map.rows.size() >= 12000, name + ": arena is not large");
        for (const auto& r : a.map.rows) Require(r.size() == a.map.rows[0].size(), name + ": ragged rows");
        // Same seed, same chests: clients rebuild them instead of downloading.
        Match one, two; MatchConfig c; c.seed = 1234; one.Start(a, c, {}); two.Start(a, c, {}, true);
        Require(one.chests.size() == two.chests.size() && one.chests.size() >= 16, name + ": chests");
        for (size_t i = 0; i < one.chests.size(); ++i) Require(one.chests[i].pos.x == two.chests[i].pos.x && one.chests[i].rarity == two.chests[i].rarity, name + ": chest mismatch");
    }
}

// Events must also work where there is a roof instead of a sky.
void TestShipEvents() {
    const Arena ship = BuildArenas()[kArenaCount - 1];
    Match m; MatchConfig c; c.mode = GameMode::Test; c.totalFighters = 1; c.seed = 5; m.Start(ship, c, {PlayerEntry{"P", 0, 0, true}}); m.drops.clear();
    std::array<FighterInput, kMaxFighters> in{}; std::set<int> decks;
    m.StartHazard(HazardKind::Loot, 0); for (int i = 0; i < 180; ++i) m.Step(in, kDt);
    Require(m.drops.size() >= 6, "loot rain inside the ship");
    for (const Drop& d : m.drops) { Require(m.map.rows[static_cast<size_t>(d.pos.y / 16)][static_cast<size_t>(d.pos.x / 16)] != '#', "loot stuck in a wall"); decks.insert(static_cast<int>(d.pos.y / 96)); }
    Require(decks.size() >= 3, "loot on several decks");
    int meteors = 0; m.god = true; m.hazard = {}; m.StartHazard(HazardKind::Meteors, 0); decks.clear();
    for (int i = 0; i < 600; ++i) { m.ClearEvents(); m.Step(in, kDt); for (const Event& e : m.events) if (e.type == EventType::Meteor) { ++meteors; decks.insert(static_cast<int>(e.pos.y / 96)); } }
    Require(meteors > 20 && decks.size() >= 4, "meteors on several decks");
}

void TestMatches(int rounds, GameMode mode) {
    std::cout << ModeName(mode) << "\n"; int bosses = 0, digs = 0, hazards = 0; double longest = 0;
    const auto arenas = BuildArenas();
    std::array<FighterInput, kMaxFighters> none{};
    int finals = 0, combos = 0, perks = 0, chests = 0, zoneDeaths = 0, kills = 0, matches = 0;
    double slowest = 0;
    for (int round = 0; round < rounds; ++round) for (size_t a = 0; a < arenas.size(); ++a) {
        Match m; MatchConfig c; c.arena = static_cast<int>(a); c.seed = 100 + round * 31 + static_cast<uint32_t>(a); c.skill = static_cast<BotSkill>((round + a) % 3); c.mode = mode;
        m.Start(arenas[a], c, {});
        const auto t0 = std::chrono::steady_clock::now(); int steps = 0;
        while (!m.over && m.time < 500) {
            const auto s0 = std::chrono::steady_clock::now(); m.Step(none, kDt); ++steps; longest = std::max(longest, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - s0).count());
            for (const auto& e : m.events) { bosses += e.type == EventType::Kill && e.a >= kContestants && m.fighters[e.a].kind > K_Guard; digs += e.type == EventType::Dig; hazards += e.type == EventType::Hazard; if (e.type == EventType::Kill && e.a >= kContestants) continue; kills += e.type == EventType::Kill; finals += e.type == EventType::Kill && e.value > 0; zoneDeaths += e.type == EventType::Kill && e.b == 255; combos += e.type == EventType::ComboUnlocked; perks += e.type == EventType::PerkTaken; chests += e.type == EventType::ChestOpen; }
            m.ClearEvents();
            for (const auto& f : m.fighters) if (f.active) Require(std::isfinite(f.body.pos.x) && std::isfinite(f.body.pos.y) && f.body.pos.x > 0 && f.body.pos.y > 0 && f.body.pos.y < m.map.rows.size() * 16.0f, "fighter left the arena");
        }
        slowest = std::max(slowest, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / steps);
        Require(m.over && m.winner >= 0, std::string("match never ended in ") + arenas[a].map.name);
        ++matches;
        std::cout << "  " << arenas[a].map.name << ": gana " << m.fighters[m.winner].name << " a los " << std::lround(m.time) << " s, " << m.fighters[m.winner].kills << " kills\n";
    }
    std::cout << "  " << matches << " partidas: " << kills << " muertes (" << finals << " definitivas, " << zoneDeaths << " por zona), " << chests << " cofres, " << perks << " mejoras, " << combos << " combos, " << slowest << " ms por paso, el peor " << longest << "; jefes caidos " << bosses << ", bloques rotos " << digs << " veces, eventos " << hazards << "\n";
    Require(slowest < 4, "a step must fit easily in a frame");
    if (mode != GameMode::Chaos) { Require(kills > matches * 20, "people fight"); return; }
    Require(bosses > 0 && digs > 0 && hazards >= matches, "the arena takes part");
    Require(chests > matches * 12, "bots open chests");
    Require(combos > matches * 3, "bots reach combos");
    Require(zoneDeaths * 4 < kills, "most deaths come from fights");
}
// Doing nothing must not be a good strategy.
void TestIdlePlayer() {
    const auto arenas = BuildArenas();
    std::array<FighterInput, kMaxFighters> none{};
    int total = 0, count = 0; std::string places;
    for (int round = 0; round < 3; ++round) for (size_t a = 0; a < arenas.size(); ++a) {
        Match m; MatchConfig c; c.arena = static_cast<int>(a); c.seed = 900 + round * 17 + static_cast<uint32_t>(a); c.skill = BotSkill::Medium;
        m.Start(arenas[a], c, {PlayerEntry{"Quieto", 0, 0, true}});
        while (!m.over && m.time < 420) { m.Step(none, kDt); m.ClearEvents(); }
        total += m.fighters[0].place; ++count; places += " " + std::to_string(m.fighters[0].place) + "(" + std::to_string(m.fighters[0].deaths) + ")";
    }
    std::cout << "  jugador quieto, lugar y muertes:" << places << "; promedio " << static_cast<float>(total) / count << "\n";
    Require(total >= count * 6, "an idle player places too well");
}
}  // namespace
int main(int argc, char** argv) {
    try {
        std::cout << std::unitbuf;
        // Each part can run on its own (and at the same time as the others).
        const std::string part = argc > 1 ? argv[1] : "todo"; const bool all = part == "todo"; const int rounds = argc > 2 ? std::atoi(argv[2]) : 2;
        if (part == "quieto") TestIdlePlayer();
        if (part == "chaos") TestMatches(rounds, GameMode::Chaos);
        if (part == "deathmatch") TestMatches(1, GameMode::Deathmatch);
        if (part == "gungame") TestMatches(1, GameMode::GunGame);
        if (!all && part != "reglas") { std::cout << "PASS\n"; return 0; }
        std::cout << "Contenido\n"; TestContent();
        TestRules(); std::cout << "Reglas OK\n";
        TestModes(); TestWeather(); std::cout << "Modos OK\n";
        TestArenas(); TestShipEvents(); std::cout << "Arenas OK\n";
        if (all) { TestIdlePlayer(); TestMatches(rounds, GameMode::Chaos); TestMatches(1, GameMode::Deathmatch); TestMatches(1, GameMode::GunGame); }
        std::cout << "PASS\n"; return 0;
    } catch (const std::exception& e) { std::cerr << "FAIL: " << e.what() << '\n'; return 1; }
}
