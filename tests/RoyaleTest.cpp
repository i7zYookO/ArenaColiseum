// Headless checks of the Coliseo mode: content, arenas and complete bot matches.
#include "world/Collision.h"
#include "app/Rank.h"
#include "royale/Match.h"
#include "raymath.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
using namespace ac;
using namespace ac::royale;
namespace ac::royale { struct Probe {
    static void Shot(Match& m, Vector2 at, Vector2 way) { m.SpawnShot(0, 0, at, way, 1, false, true); }
    static void Drop(Match& m, Vector2 at) { m.DropWeapon(at, 2, 9); }
}; }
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
    { Duel d; const auto rows = d.m.map.rows; for (int i = 0; i < 2; ++i) d.m.fighters[i].stats.maxHp = d.m.fighters[i].hp = 9000; const int c = d.m.SummonGiant({400, 200}, K_Colossus); Require(c >= kContestants, "the colossus arrives"); d.Run(20);
      Require(d.m.map.rows != rows && d.m.fighters[0].hp + d.m.fighters[1].hp < 17900, "the colossus breaks the map and hurts"); }
    Require(MostFighters(GameMode::Chaos) == 100, "a hundred in Chaos");
}

// What people asked for in 5.0.
void TestFive() {
    using ac::app::RankOf; using ac::app::Tier;
    for (int i = 0; i < kWeaponCount; ++i) Require(Weapon(i).homing <= 0 || Weapon(i).rarity == Rarity::Legendary, std::string("only the legendary ones follow people: ") + Weapon(i).name);
    Require(kBaseShield == 250, "the shield lasts 250");
    { Duel d(1, GameMode::Test); Fighter& f = d.m.fighters[0]; int rifle = 1; while (Weapon(rifle).mag < 10) ++rifle; f.weapons = {0, static_cast<int16_t>(rifle)}; f.ammo[1] = f.reserve[1] = 0; f.hand = 0; ++d.in[0].swap; d.Run(1.5f); Require(f.hand == 1, "an empty weapon can be picked");
      Probe::Drop(d.m, f.Center()); d.Run(.5f); ++d.in[0].interact; d.Run(.3f); Require(f.weapons[1] == 2 && f.weapons[0] == 0, "and changed for another one"); }
    { Duel d(1, GameMode::Test); int hook = 0; while (!(Weapon(hook).flags & WF_Hook)) ++hook; for (int x = 5; x < 30; ++x) d.m.map.rows[14][static_cast<size_t>(x)] = '='; Require(world::IsPlatform(d.m.map, 12, 14), "a platform");
      d.m.SetWeapon(0, 0, hook); const Vector2 c = d.m.fighters[0].Center(); d.in[0].aim = {c.x, c.y - 200}; d.Run(.6f); d.in[0].fire = true; d.Run(.1f); d.in[0].fire = false; float top = 1e9f; for (int i = 0; i < 60; ++i) { d.Run(kDt); top = std::min(top, d.m.fighters[0].Center().y); } std::cout << "  el gancho sube " << c.y - top << " px hasta una plataforma\n"; Require(c.y - top > 50, "the hook holds on to platforms"); }
    { Match m; MatchConfig c; c.totalFighters = kCrowd; c.seed = 5; c.intro = true; m.Start(BuildArenas()[0], c, {}); std::array<FighterInput, kMaxFighters> in{}; for (int i = 0; i < 60; ++i) m.Step(in, kDt); Require(m.time == 0 && m.intro > 5 && m.InPlay() == kCrowd, "everybody waits for the count");
      for (int i = 0; i < 60 * 7; ++i) m.Step(in, kDt); Require(m.intro <= 0 && m.time > .5f, "and then it begins"); }
    Require(RankOf(0, 101).tier == Tier::Iron && RankOf(0, 101).step == 1 && RankOf(1799, 90).tier == Tier::Diamond && RankOf(1799, 90).step == 3 && RankOf(1900, 60).tier == Tier::Hell && RankOf(2400, 4).tier == Tier::Heaven, "the ranks"); Require(ac::app::PointsFor(RankOf(0, 101), 1, 100, 5, 0, 0).total > 40 && ac::app::PointsFor(RankOf(1500, 90), 80, 100, 0, 0, 0).total < -10, "winning and losing points");
    for (int k = 0; k < 30; ++k) Require(ac::app::PointsFor(RankOf(0, 101), 1, 100, k + 1, 1, 3000).total > ac::app::PointsFor(RankOf(0, 101), 1, 100, k, 1, 3000).total, "every kill of a victory counts");
    Require(ac::app::PointsFor(RankOf(0, 101), 1, 100, 12, 3, 3000).total > ac::app::PointsFor(RankOf(0, 101), 1, 100, 12, 1, 3000).total && ac::app::PointsFor(RankOf(0, 101), 1, 100, 12, 1, 6000).total > ac::app::PointsFor(RankOf(0, 101), 1, 100, 12, 1, 3000).total, "bosses and damage count");
    // The event that only one arena has. It comes soon, and only its own.
    { const auto arenas = BuildArenas(); Match m; MatchConfig c; c.totalFighters = 20; c.seed = 3; m.Start(arenas[6], c, {}); m.god = true; std::array<FighterInput, kMaxFighters> in{}; bool own = false; for (int i = 0; i < 60 * 130 && !m.over; ++i) { m.Step(in, kDt); if (IsMapEvent(m.hazard.kind)) { Require(m.hazard.kind == MapEvent(arenas[6].theme), "the event of another arena"); own = true; } } Require(own, "the event of the arena comes soon"); }
    struct With : Duel { explicit With(HazardKind kind, int people = 2) : Duel(people, GameMode::Test) { for (int i = 0; i < people; ++i) m.fighters[i].stats.maxHp = m.fighters[i].hp = 5000; m.StartHazard(kind, .01f); } };
    auto lost = [](const Duel& d, int i = 0) { return 5000 - d.m.fighters[i].hp; };
    for (HazardKind k : {HazardKind::ShortCircuit, HazardKind::Plants, HazardKind::Eruption, HazardKind::Avalanche, HazardKind::Pulse, HazardKind::Sandworm, HazardKind::SharkTide, HazardKind::CowRain, HazardKind::ArrowVolley, HazardKind::GhostTrain, HazardKind::Jellyfish}) {
        With d(k); for (int i = 0; i < 60 * 30 && d.m.hazard.kind != HazardKind::None; ++i) { if (k == HazardKind::Jellyfish) { const Vector2 j = d.m.JellyNear({300, 200}); d.m.fighters[0].body.pos = {j.x - 6, j.y - 8}; } d.Run(kDt); }
        std::cout << "  " << HazardName(k) << " quita " << lost(d) << " y " << lost(d, 1) << "\n"; Require(lost(d) + lost(d, 1) > 10 && d.m.hazard.kind == HazardKind::None, std::string("it hurts and ends: ") + HazardName(k)); }
    { With d(HazardKind::ShortCircuit); for (int i = 0; i < 60 * 15; ++i) { d.in[0].jump = d.m.Beat().warn - d.m.BeatTime() < .2f && d.m.BeatTime() < d.m.Beat().warn + .15f; d.Run(kDt); } Require(lost(d) < 1 && lost(d, 1) > 40, "whoever jumps in time is safe"); }
    { With d(HazardKind::ArrowVolley); d.in[0].shield = true; d.in[0].aim = {d.m.fighters[0].Center().x, 0}; d.Run(15); Require(lost(d) < 1 && lost(d, 1) > 30, "the shield stops the arrows"); }
    { With d(HazardKind::Avalanche); for (int x = 1; x < 59; ++x) d.m.map.rows[14][static_cast<size_t>(x)] = '#'; d.Run(6); Require(lost(d) + lost(d, 1) < 1, "under a roof there is no snow"); }
    { With d(HazardKind::Updraft, 1); const float y = d.m.fighters[0].Center().y; float top = y; for (int i = 0; i < 60 * 4; ++i) { d.m.fighters[0].body.pos.x = d.m.UpdraftX(0) - 6; d.Run(kDt); top = std::min(top, d.m.fighters[0].Center().y); } Require(y - top > 120, "the wind lifts people"); }
    { With d(HazardKind::SoulSwap); const float a = d.m.fighters[0].Center().x, b = d.m.fighters[1].Center().x; d.Run(1.8f); Require(std::fabs(d.m.fighters[0].Center().x - b) < 12 && std::fabs(d.m.fighters[1].Center().x - a) < 12, "they change places"); }
    { With d(HazardKind::TimeStop); d.Run(2.5f); Probe::Shot(d.m, {100, 200}, {1, 0}); d.Run(.3f); const float x = d.m.shots.back().pos.x; d.Run(1.2f); Require(!d.m.shots.empty() && std::fabs(d.m.shots.back().pos.x - x) < 1, "the shots hang in the air"); d.Run(1.2f); Require(d.m.shots.empty() || d.m.shots.back().pos.x > x + 20, "and then go on"); }
    { With d(HazardKind::MagicAct); d.m.SetWeapon(0, 0, 3); d.m.fighters[0].ammo[0] = 2; bool other = false; for (int i = 0; i < 60 * 19; ++i) { d.Run(kDt); other |= d.m.fighters[0].weapons[0] != 3; } Require(other && d.m.fighters[0].weapons[0] == 3, "the magician gives the weapon back"); }
    { With d(HazardKind::Honor); d.Run(.1f); d.m.Hurt(0, 10, 1, {}, 0, 0); const float near = lost(d); d.m.fighters[1].body.pos.x = 700; d.m.Hurt(0, 10, 1, {}, 0, 0); Require(near > (lost(d) - near) * 3, "honour is fought up close"); }
    { With d(HazardKind::Airlock); d.Run(.1f); d.m.hazard.at = d.m.fighters[0].Center(); d.Run(.3f); Require(lost(d) > 20, "the airlock swallows people"); }
    { With d(HazardKind::GlassWalls); d.Run(.1f); Probe::Shot(d.m, {100, 200}, {1, 0}); Require(d.m.shots.back().flags & WF_Ghost, "the shots go through walls"); }
    { With d(HazardKind::Favor); d.m.fighters[0].hp = 100; d.Run(.1f); d.m.fighters[1].lives = 1; d.m.Hurt(1, 99999, 0, {}, 0, 0); Require(d.m.fighters[0].hp > 140, "the crowd heals whoever wins"); }
    { With d(HazardKind::Mutation); d.Run(.1f); Require(d.m.fighters[0].scale != 1 && d.m.fighters[1].scale != 1, "everybody changes size"); d.Run(21); Require(d.m.fighters[0].scale == 1, "and goes back"); }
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
        bool reacts = false; for (const Reaction& r : kReactionTable) reacts |= r.perk == p;
        Require(reacts || std::memcmp(&base, &one, sizeof(Stats)) != 0, std::string("perk does nothing: ") + PerkInfo(p).name);
        static std::set<std::string> perks; Require(perks.insert(PerkInfo(p).name).second, std::string("repeated perk ") + PerkInfo(p).name);
    }
    for (int c = 0; c < C_COUNT; ++c) {
        PerkStacks s{}; s[ComboInfo(c).a] = ComboInfo(c).needA; Require(!ComputeStats(s).Has(static_cast<Combo>(c)), "combo needs both perks");
        s[ComboInfo(c).b] = ComboInfo(c).needB; Require(ComputeStats(s).Has(static_cast<Combo>(c)), std::string("combo unreachable: ") + ComboInfo(c).name);
        Require(ComboInfo(c).needA <= PerkInfo(ComboInfo(c).a).maxStacks && ComboInfo(c).needB <= PerkInfo(ComboInfo(c).b).maxStacks, "combo above the stack limit");
    }
}

void TestRules() {
    { Duel d; d.in[1].shield = true; d.in[0].fire = true; d.Run(.8f);
      Require(d.m.fighters[1].hp == d.m.fighters[1].stats.maxHp && d.m.fighters[1].shield < kBaseShield, "front shield absorbs bullets"); }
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
    // One dash for everybody: slow to come back, faster with its power.
    { auto refill = [](int boots) { Duel d; for (int i = 0; i < boots; ++i) d.m.GivePerk(0, P_DashCooldown); d.m.fighters[1].body.pos.x = 900; d.in[0].dash = true; d.Run(.3f); Require(d.m.fighters[0].body.pos.x > 240 && d.m.fighters[0].body.dashes == 0, "everybody has one dash");
        float t = 0; d.in[0].dash = false; while (d.m.fighters[0].body.dashes == 0 && t < 20) { d.Run(.1f); t += .1f; } return t; };
      const float slow = refill(0), quick = refill(2); std::cout << "  dash: vuelve en " << slow << " s, con dos poderes " << quick << "\n"; Require(slow > 4.5f && quick < slow * .75f, "powers bring the dash back sooner"); }
    // Extras: three pockets, used by pressing their key.
    { Duel d; d.m.GiveItem(0, I_Medkit); d.m.GiveItem(0, I_Frag); d.m.GiveItem(0, I_Bubble); d.m.fighters[0].hp = 40; const float shield = d.m.fighters[0].shield; (void)shield;
      d.in[0].pocket = 0; ++d.in[0].use; d.Run(3); Require(d.m.fighters[0].hp > 90 && d.m.fighters[0].items[0] == 0, "the medkit heals once"); d.in[0].aim = d.m.fighters[1].Center(); d.in[0].pocket = 1; ++d.in[0].use; d.Run(4); Require(d.m.fighters[0].damageDone > 0, "the grenade explodes"); }
    { for (int item = 1; item < I_COUNT; ++item) { Duel d; d.m.GiveItem(0, item); Require(d.m.fighters[0].items[0] == item, "in the pocket"); d.in[0].aim = {260, 250}; ++d.in[0].use; d.m.fighters[0].hp = 50; d.m.fighters[0].shield = 5; d.Run(1); Require(d.Count(EventType::UseItem) == 1, std::string("extra does nothing: ") + ItemInfo(item).name); } }
    for (PerkSort s : {PerkSort::Kind, PerkSort::Name, PerkSort::Rarity}) { std::set<int> seen; int last = 0; for (int p : PerkOrder(s)) { seen.insert(p); if (s == PerkSort::Rarity) { Require(static_cast<int>(PerkInfo(p).rarity) >= last, "sorted by rarity"); last = static_cast<int>(PerkInfo(p).rarity); } } Require(seen.size() == P_COUNT, "every perk is listed once"); }
    for (int k = 1; k < P_COUNT; ++k) { const unsigned char a = PerkInfo(PerkOrder(PerkSort::Name)[k - 1]).name[0], b = PerkInfo(PerkOrder(PerkSort::Name)[k]).name[0]; Require(a >= 128 || b >= 128 || a <= b, "sorted by name"); }
    { Duel d; d.m.chests.push_back({d.m.fighters[0].Center(), Rarity::Rare, false, 0}); ++d.in[0].interact; d.Run(.1f);
      int powers = 0; for (uint8_t p : d.m.fighters[0].perks) powers += p;
      Require(d.m.chests[0].open && d.m.fighters[0].offers.empty() && powers == 1, "a chest gives one power, without choosing");
      Require(!d.m.drops.empty(), "a chest drops a weapon"); d.m.CloseChests(); Require(!d.m.chests[0].open, "chests close again"); }
    { Duel d; const int c = d.m.Spawn(K_Robot, {400, 312}); d.m.fighters[c].invulnerable = 0; d.m.Hurt(c, 99999, 0, {}, 0, 0); Require(d.m.fighters[0].offers.size() == 1, "a boss lets choose");
      const int before = d.m.fighters[0].offers[0].perks[1]; d.in[0].choice = 1; ++d.in[0].choose; d.Run(.1f); Require(d.m.fighters[0].perks[before] == 1 && d.m.fighters[0].offers.empty(), "choosing applies the perk"); }
    { Duel d; const int c = d.m.SummonGiant({400, 200}, K_Skull); d.m.fighters[c].invulnerable = 0; d.m.Hurt(c, 999999, 0, {}, 0, 0); Require(!d.m.fighters[0].offers.empty(), "an event boss lets choose"); for (int p : d.m.fighters[0].offers[0].perks) Require(PerkInfo(p).rarity >= Rarity::Epic, "event bosses give the greatest powers"); }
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
    { Duel d(2, GameMode::Deathmatch); d.in[0].choice = 33; ++d.in[0].choose; d.Run(.1f); Require(d.m.fighters[0].weapons[0] == 33, "choose any weapon"); d.in[0].choice = 140; d.in[0].choiceHand = 1; ++d.in[0].choose; d.Run(.1f); Require(d.m.fighters[0].weapons[1] == 140 && d.m.fighters[0].weapons[0] == 33, "one for each hand");
      Require(d.m.chests.empty(), "no chests in deathmatch"); const int ammo = d.m.fighters[0].ammo[1]; d.in[0].fire = true; d.Run(8); std::cout << "  deathmatch " << ammo << " " << d.m.fighters[0].ammo[1] << " kills " << d.m.fighters[0].kills << " dano " << d.m.fighters[0].damageDone << " fin " << d.m.over << " x " << d.m.fighters[0].Center().x << " " << d.m.fighters[1].Center().x << "\n"; Require(d.m.fighters[0].ammo[1] == ammo && d.m.fighters[0].kills > 0 && d.m.fighters[0].offers.empty() && !d.m.over, "endless bullets and no perks");
      for (int k = d.m.fighters[0].kills; k < kDeathmatchKills; ++k) { d.m.fighters[1].alive = true; d.m.fighters[1].hp = 1; d.m.fighters[1].invulnerable = 0; d.m.Hurt(1, 50, 0, {}, 0, 0); } Require(d.m.over && d.m.winner == 0 && d.m.fighters[1].place == 2, "deathmatch ends with the kills"); }
    // Gun Game: each kill, another weapon and a different power.
    { Duel d(2, GameMode::Teams); d.m.fighters[0].team = 0; d.m.fighters[1].team = 0; d.m.fighters[0].invulnerable = d.m.fighters[1].invulnerable = 0; const float hp = d.m.fighters[1].hp; d.m.Hurt(1, 20, 0, {0, 0}, 0, -1); Require(d.m.fighters[1].hp == hp, "friends do not hurt each other");
      d.m.fighters[1].team = 1; d.m.Hurt(1, 20, 0, {0, 0}, 0, -1); Require(d.m.fighters[1].hp < hp || d.m.fighters[1].shield < 1000, "rivals do"); }
    { Duel d(2, GameMode::GunGame); Require(d.m.fighters[0].WeaponId() == 0, "gun game starts with a pistol"); std::set<int> weapons;
      for (int k = 1; k <= kLadder; ++k) { d.m.fighters[1].alive = true; d.m.fighters[1].stats.revives = 0; d.m.fighters[1].hp = 1; d.m.fighters[1].invulnerable = 0; d.m.Hurt(1, 50, 0, {}, 0, 0); if (k < kLadder) { Require(d.m.fighters[0].WeaponId() == d.m.ladder[k], "next weapon of the ladder"); weapons.insert(d.m.ladder[k]); } }
      int powers = 0; for (uint8_t p : d.m.fighters[0].perks) powers += p > 0; Require(weapons.size() == kLadder - 1 && powers == kLadder - 1, "every step is different"); Require(d.m.over && d.m.winner == 0, "finishing the ladder wins"); }
    // Creatures: allied with each other, and the harder the better the reward.
    { for (int kind = K_Guard; kind < K_COUNT; ++kind) { Duel d; const bool big = IsGiant(kind); const int c = big ? d.m.SummonGiant({400, 200}, kind) : d.m.Spawn(kind, {400, 312}), other = d.m.Spawn(K_Guard, {430, 312}); Require(c >= kContestants && other >= kContestants, "room for creatures");
        d.m.fighters[c].invulnerable = d.m.fighters[other].invulnerable = 0; const float hp = d.m.fighters[c].hp; d.m.Hurt(c, 10, other, {}, 0, 0); Require(d.m.fighters[c].hp == hp, "creatures are allies");
        const size_t drops = d.m.drops.size(); d.m.Hurt(c, 999999, 0, {}, 0, 0); if (kind == K_Phoenix) d.m.fighters[c].invulnerable = 0, d.m.Hurt(c, 999999, 0, {}, 0, 0); Require((!d.m.fighters[c].active || d.m.fighters[c].kind != kind) && !d.m.over && d.m.fighters[0].kills == 0, std::string("a creature is not a rival ") + Creature(kind).name);
        Require(IsBoss(kind) == !d.m.fighters[0].offers.empty(), std::string("only bosses let choose: ") + Creature(kind).name); if (IsBoss(kind)) Require(d.m.drops.size() > drops, "bosses leave loot"); } }
    // Every boss, one by one, has to warn, attack and hurt.
    for (int kind = K_Brute; kind < K_COUNT; ++kind) { Duel d; auto strong = [&] { for (int i = 0; i < 2; ++i) d.m.fighters[i].stats.maxHp = d.m.fighters[i].hp = 9000; }; strong(); const int c = IsGiant(kind) ? d.m.SummonGiant({400, 200}, kind) : d.m.Spawn(kind, {330, 312});
        d.Run(40); std::set<int> kinds; for (const auto& e : d.m.events) if (e.type == EventType::Warn && e.a == c) kinds.insert(e.b);
        const float hurt = 18000 - d.m.fighters[0].hp - d.m.fighters[1].hp; std::cout << "  " << Creature(kind).name << ": " << std::lround(hurt) << " de dano en 40 s, " << kinds.size() << " ataques, " << d.m.shots.size() << " balas\n";
        Require(kinds.size() >= 2 && hurt > 40, std::string("the boss warns and attacks: ") + Creature(kind).name); }
    // Blocks break, except the frame and the floor under a chest.
    { Duel d; d.m.map.rows[10].replace(5, 30, 30, '#'); d.m.chests.push_back({{20 * 16.0f + 8, 9 * 16.0f + 8}, Rarity::Rare, false, 0});
      Require(d.m.Dig({10 * 16.0f + 8, 10 * 16.0f + 2}, 20) > 0 && d.m.map.rows[10][10] == '.', "a blast opens a hole"); d.m.Dig({20 * 16.0f + 8, 10 * 16.0f + 2}, 40); Require(d.m.map.rows[10][20] == '#', "chests keep their floor"); d.m.Dig({8, 160}, 40); Require(d.m.map.rows[10][0] == '#', "the frame never breaks");
      Match copy; MatchConfig c; c.seed = 9; copy.Start(Room(), c, {}, true); copy.map.rows[10].replace(5, 30, 30, '#'); for (const auto& e : d.m.events) if (e.type == EventType::Dig) copy.BreakTiles(e.pos, e.id | (static_cast<uint32_t>(e.extra) << 16), e.a != 0); Require(copy.map.rows == d.m.map.rows, "guests break the same blocks"); }
    { Duel d; d.m.map.rows[10].replace(5, 30, 30, '#'); d.m.map.rows[12].replace(5, 30, 30, '='); d.m.Dig({10 * 16.0f + 8, 10 * 16.0f + 2}, 20); Require(!d.m.Dig({10 * 16.0f + 8, 12 * 16.0f + 2}, 40) || d.m.map.rows[12][10] == '=', "platforms never break");
      d.Run(12); Require(d.m.map.rows[10][10] == '#', "what broke grows back"); }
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
    const auto all = BuildArenas(); Require(all.size() == static_cast<size_t>(kArenaCount), "how many arenas there are");
    for (int i = kBigArenas; i < kArenaCount; ++i) {  // the tiny ones: every place reached, and the same on both sides
        const Arena& a = all[static_cast<size_t>(i)]; NavGraph g; g.Build(a.map); const size_t w = a.map.rows[0].size();
        Require(g.MainArea().size() * 100 >= static_cast<size_t>(g.NodeCount()) * 95, a.map.name + ": too many unreachable places"); Require(w <= 60 && a.map.rows.size() <= 30, a.map.name + ": not tiny");
        for (const auto& r : a.map.rows) { Require(r.size() == w, a.map.name + ": ragged rows"); for (size_t x = 0; x < w; ++x) Require(r[x] == r[w - 1 - x], a.map.name + ": one side is better"); }
    }
    for (int i = 0; i < kBigArenas; ++i) { const Arena& a = all[static_cast<size_t>(i)];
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

// Pictures of the arenas, to look at them: 3 pixels per tile.
std::vector<Arena> Giants() { std::vector<Arena> all = BuildArenas(); all.resize(static_cast<size_t>(kBigArenas)); for (size_t i = 0; i < all.size(); ++i) all[i] = Giant(all[i], static_cast<int>(i)); return all; }
void DrawMaps(const std::string& dir, bool giants) {
    int i = 0;
    for (const Arena& a : giants ? Giants() : BuildArenas()) for (bool whole : {true, false}) {
        const auto map = MapFor(a, whole); const int w = static_cast<int>(map.rows[0].size()), h = static_cast<int>(map.rows.size());
        NavGraph g; g.Build(map); std::vector<char> ok(static_cast<size_t>(w) * h, 0); for (int n : g.MainArea()) { const auto c = g.Cell(n); ok[c.y * w + c.x] = 1; }
        std::cout << "  " << a.map.name << (whole ? " " : " (centro) ") << w << "x" << h << " sitios " << g.NodeCount() << " alcanzables " << g.MainArea().size() * 100 / std::max(1, g.NodeCount()) << "%\n";
        if (!whole) continue;
        Image img = GenImageColor(w * 3, h * 3, {24, 22, 40, 255});
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) { const char t = map.rows[y][x];
            if (t == '#') ImageDrawRectangle(&img, x * 3, y * 3, 3, 3, {146, 132, 178, 255}); else if (t == '=') ImageDrawRectangle(&img, x * 3, y * 3, 3, 1, {236, 200, 120, 255}); else if (t == 'J') ImageDrawRectangle(&img, x * 3, y * 3 + 1, 3, 2, {90, 240, 150, 255}); else if (t == '~') ImageDrawRectangle(&img, x * 3, y * 3, 3, 3, {240, 96, 60, 255}); }
        for (int n = 0; n < g.NodeCount(); ++n) { const auto c = g.Cell(n); if (!ok[c.y * w + c.x]) ImageDrawRectangle(&img, c.x * 3, c.y * 3 + 1, 3, 2, RED); }
        ExportImage(img, (dir + "/mapa" + (i < 10 ? "0" : "") + std::to_string(i) + ".png").c_str()); UnloadImage(img); ++i;
    }
}

// Finds the ledges that are missing for every place to be reached and left, and
// writes them down for the game (which only has to add them).
void FindLedges(const std::string& file, bool giants) {
    std::ofstream out(file, std::ios::binary); auto arenas = giants ? Giants() : BuildArenas(); int total = 0;
    for (size_t a = 0; a < arenas.size(); ++a) for (int pass = 0; pass < 14; ++pass) {
        const bool whole = pass % 2 == 0; Arena& arena = arenas[a]; if (!whole && arena.heart.w < 20) continue;
        const auto map = MapFor(arena, whole); const int ox = whole ? 0 : arena.heart.x, oy = whole ? 0 : arena.heart.y, w = static_cast<int>(map.rows[0].size()), h = static_cast<int>(map.rows.size());
        NavGraph g; g.Build(map); const int n = g.NodeCount();
        std::vector<int> grid(static_cast<size_t>(w) * h, -1), comp(n, -1); for (int i = 0; i < n; ++i) grid[g.Cell(i).y * w + g.Cell(i).x] = i;
        for (int i : g.MainArea()) comp[i] = 0;
        std::vector<std::vector<int>> sides(n); for (int i = 0; i < n; ++i) for (const auto& l : g.Links(i)) if (comp[i] && comp[l.to]) { sides[i].push_back(l.to); sides[l.to].push_back(i); }
        int groups = 0;
        for (int s = 0; s < n; ++s) if (comp[s] < 0) {
            std::vector<int> group{s}; comp[s] = ++groups; for (size_t k = 0; k < group.size(); ++k) for (int t : sides[group[k]]) if (comp[t] < 0) { comp[t] = groups; group.push_back(t); }
            if (group.size() < 3) continue;
            // The shortest way in the air to a place that is connected: down or up, then sideways.
            struct { int cost{1 << 20}, x{0}, y{0}, ty{0}, tx{0}; } best;
            auto air = [&](int x, int y) { return x > 0 && y > 0 && x < w - 1 && y < h - 1 && map.rows[y][x] != '#' && map.rows[y][x] != '~'; };
            for (size_t k = 0; k < group.size(); k += 1 + group.size() / 40) { const auto c = g.Cell(group[k]);
                for (int dir : {1, -1}) for (int y = c.y; std::abs(y - c.y) < 60 && air(c.x, y); y += dir) for (int side : {1, -1}) for (int x = c.x; std::abs(x - c.x) < 26 && air(x, y); x += side) {
                    const int cost = std::abs(y - c.y) + std::abs(x - c.x) * 2; if (cost >= best.cost) break;
                    const int t = grid[y * w + x]; if (t >= 0 && comp[t] == 0) { best.cost = cost; best.x = c.x; best.y = c.y; best.tx = x; best.ty = y; break; } } }
            if (best.cost >= 1 << 20) continue;
            auto ledge = [&](int x, int y, int len) { x = std::clamp(x, 1, w - 2 - len); if (y < 3 || y > h - 4) return; bool any = false; for (int k = 0; k < len; ++k) if (map.rows[y][x + k] == '.') { arena.map.rows[y + oy][x + k + ox] = '='; any = true; }
                if (any) { out << "{" << a << "," << len << "," << x + ox << "," << y + oy << "},"; if (++total % 8 == 0) out << "\n"; } };
            const int dir = best.ty > best.y ? 1 : -1; int k = 0;
            for (int y = best.y + dir * 4; dir > 0 ? y < best.ty - 1 : y > best.ty + 1; y += dir * 4) ledge(best.x - (k++ % 2 ? 4 : 0), y + 1, 5);
            const int side = best.tx > best.x ? 1 : -1; for (int x = best.x + side * 5; side > 0 ? x < best.tx - 3 : x > best.tx + 3; x += side * 7) ledge(x - 2, best.ty + 1, 4);
            if (best.cost < 9) ledge(best.x + side * 2 - 1, (best.y + best.ty) / 2 + 1, 3);
        }
        if (pass > 11) std::cout << "  " << arena.map.name << (whole ? "" : " (centro)") << ": " << g.MainArea().size() * 100 / n << "%\n";
    }
    std::cout << total << " escalones\n";
}

// Where a fall is long and there is nothing to stand on, a solid block helps.
// Only the ones that can be reached stay. Run it with an empty ArenaRests.inc.
void FindRests(const std::string& file, bool giants) {
    std::ofstream out(file, std::ios::binary); auto arenas = giants ? Giants() : BuildArenas(); int total = 0;
    for (size_t a = 0; a < arenas.size(); ++a) {
        auto& rows = arenas[a].map.rows; const int w = static_cast<int>(rows[0].size()), h = static_cast<int>(rows.size());
        struct Rest { int x, y, len; }; std::vector<Rest> rests;
        auto empty = [&](int x, int y, int len) {
            if (x < 6 || y < 8 || x + len > w - 6 || y > h - 14) return false;
            for (int yy = y - 5; yy <= y + 4; ++yy) for (int xx = x - 3; xx < x + len + 3; ++xx) if (rows[yy][xx] != '.') return false;
            int deep = 0; for (int yy = y + 1; yy < h && rows[yy][x + len / 2] == '.'; ++yy) ++deep;
            return deep >= 9;
        };
        auto near = [&](int x, int y, int len) {  // something to jump from
            for (int yy = y - 2; yy <= y + 6 && yy < h; ++yy) for (int xx = std::max(0, x - 8); xx < std::min(w, x + len + 8); ++xx) if ((rows[yy][xx] == '#' || rows[yy][xx] == '=') && rows[yy - 1][xx] == '.') return true;
            return false;
        };
        for (int round = 0; round < 3; ++round) for (int y = h - 15, k = 0; y > 8; y -= 6, ++k) for (int x = 6 + (k % 2) * 9; x < w / 2; x += 18) {
            const int len = 6 + (x / 9 + k) % 3;
            for (int side : {x, w - x - len}) if (empty(side, y, len) && near(side, y, len)) { for (int i = 0; i < len; ++i) rows[y][side + i] = '#'; rests.push_back({side, y, len}); }
        }
        for (int pass = 0; pass < 4; ++pass) {  // out with what nobody can reach
            NavGraph g; g.Build(arenas[a].map); std::set<std::pair<int, int>> ok; for (int n : g.MainArea()) { const auto c = g.Cell(n); ok.insert({c.x, c.y}); }
            rests.erase(std::remove_if(rests.begin(), rests.end(), [&](const Rest& r) { if (ok.count({r.x + r.len / 2, r.y - 1})) return false; for (int i = 0; i < r.len; ++i) rows[r.y][r.x + i] = '.'; return true; }), rests.end());
        }
        // Some of the thin platforms that float alone become solid, unless a way is lost.
        const size_t added = rests.size(); int seen = 0;
        auto share = [&] { NavGraph g; g.Build(arenas[a].map); return static_cast<double>(g.MainArea().size()) / g.NodeCount(); };
        double before = share();
        for (int y = 8; y < h - 10; ++y) for (int x = 6; x < w / 2; ++x) if (rows[y][x] == '=' && rows[y][x - 1] != '=') {
            int len = 0; while (rows[y][x + len] == '=') ++len;
            auto alone = [&](int x0) { for (int yy = y - 3; yy <= y + 3; ++yy) for (int xx = x0 - 2; xx < x0 + len + 2; ++xx) if ((yy != y || xx < x0 || xx >= x0 + len) && rows[yy][xx] != '.') return false; for (int i = 0; i < len; ++i) if (rows[y][x0 + i] != '=') return false; return true; };
            if (len < 4 || len > 10 || !alone(x) || ++seen % 6) continue;
            for (int side : {x, w - x - len}) if (alone(side)) {
                for (int i = 0; i < len; ++i) rows[y][side + i] = '#';
                if (const double now = share(); now < before - .001) { for (int i = 0; i < len; ++i) rows[y][side + i] = '='; } else { before = now; rests.push_back({side, y, len}); }
            }
        }
        for (const Rest& r : rests) { out << "{" << a << "," << r.len << "," << r.x << "," << r.y << "},"; if (++total % 8 == 0) out << "\n"; }
        NavGraph g; g.Build(arenas[a].map); std::cout << "  " << arenas[a].map.name << ": " << added << " apoyos nuevos y " << rests.size() - added << " que ahora son solidos, " << g.MainArea().size() * 100 / g.NodeCount() << "%\n";
    }
    std::cout << total << " apoyos\n";
}

// Events must also work where there is a roof instead of a sky.
void TestShipEvents() {
    const Arena ship = BuildArenas()[kBigArenas - 1];
    Match m; MatchConfig c; c.mode = GameMode::Test; c.totalFighters = 1; c.seed = 5; m.Start(ship, c, {PlayerEntry{"P", {}, 0, true}}); m.drops.clear();
    std::array<FighterInput, kMaxFighters> in{}; std::set<int> decks;
    m.StartHazard(HazardKind::Loot, 0); for (int i = 0; i < 180; ++i) m.Step(in, kDt);
    Require(m.drops.size() >= 6, "loot rain inside the ship");
    for (const Drop& d : m.drops) { Require(m.map.rows[static_cast<size_t>(d.pos.y / 16)][static_cast<size_t>(d.pos.x / 16)] != '#', "loot stuck in a wall"); decks.insert(static_cast<int>(d.pos.y / 96)); }
    Require(decks.size() >= 3, "loot on several decks");
    int meteors = 0; m.god = true; m.hazard = {}; m.StartHazard(HazardKind::Meteors, 0); decks.clear();
    for (int i = 0; i < 600; ++i) { m.ClearEvents(); m.Step(in, kDt); for (const Event& e : m.events) if (e.type == EventType::Meteor) { ++meteors; decks.insert(static_cast<int>(e.pos.y / 96)); } }
    Require(meteors > 20 && decks.size() >= 4, "meteors on several decks");
}

void TestMatches(int rounds, GameMode mode, int slice = 0, int slices = 1) {
    // How many others are on the screen of each one, by moments of the match.
    std::array<double, 4> seen{}, crowded{}; std::array<int, 4> looks{};
    std::cout << ModeName(mode) << "\n"; int bosses = 0, digs = 0, hazards = 0; double longest = 0;
    const auto arenas = BuildArenas();
    std::array<FighterInput, kMaxFighters> none{};
    int finals = 0, combos = 0, perks = 0, chests = 0, zoneDeaths = 0, kills = 0, matches = 0;
    double slowest = 0; int most = 0; std::array<int, 4> together{}; std::array<int, 2> armed{};
    for (int round = 0; round < rounds; ++round) for (size_t a = slice; a < arenas.size(); a += slices) {
        if (!Fits(mode, static_cast<int>(a))) continue;
        Match m; MatchConfig c; c.arena = static_cast<int>(a); if (IsChaos(mode)) c.totalFighters = Crowd(mode); c.seed = 100 + round * 31 + static_cast<uint32_t>(a); c.skill = static_cast<BotSkill>((round + a) % 3); c.mode = mode;
        m.Start(arenas[a], c, {});
        const auto t0 = std::chrono::steady_clock::now(); int steps = 0; std::string line;
        while (!m.over && m.time < 800) {
            const auto s0 = std::chrono::steady_clock::now(); m.Step(none, kDt); ++steps; longest = std::max(longest, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - s0).count());
            for (const auto& e : m.events) { bosses += e.type == EventType::Kill && e.a >= kContestants && IsBoss(m.fighters[e.a].kind); digs += e.type == EventType::Dig; hazards += e.type == EventType::Hazard; if (e.type == EventType::Kill && e.a >= kContestants) continue; kills += e.type == EventType::Kill; finals += e.type == EventType::Kill && e.value > 0; zoneDeaths += e.type == EventType::Kill && e.b == 255; combos += e.type == EventType::ComboUnlocked; perks += e.type == EventType::PerkTaken; chests += e.type == EventType::ChestOpen; }
            m.ClearEvents();
            if (IsChaos(mode) && steps % 60 == 0) {
                most = std::max(most, m.Bosses());
                for (int i = 0; i < kContestants; ++i) if (m.fighters[i].active && m.fighters[i].alive) {
                    int beside = 0; for (int k = kContestants; k < kMaxFighters; ++k) { const Fighter& b = m.fighters[k]; beside += b.active && b.alive && IsBoss(b.kind) && !IsGiant(b.kind) && std::fabs(b.Center().x - m.fighters[i].Center().x) < 260 && std::fabs(b.Center().y - m.fighters[i].Center().y) < 150; }
                    together[std::min(beside, 3)] += 1;
                }
                if (steps == 1800) for (int i = 0; i < kContestants; ++i) if (m.fighters[i].active && m.fighters[i].alive) { ++armed[m.fighters[i].weapons[0] > 0 || m.fighters[i].weapons[1] > 0]; }
                if (steps % 3600 == 0) line += " " + std::to_string(m.InPlay()) + "/" + std::to_string(static_cast<int>(m.zone.radius));
                const int when = m.time < 15 ? 0 : m.time < 45 ? 1 : m.time < 90 ? 2 : 3;
                for (int i = 0; i < kContestants; ++i) if (m.fighters[i].active && m.fighters[i].alive) { int near = 0; const Vector2 p = m.fighters[i].Center();
                    for (int k = 0; k < kContestants; ++k) near += k != i && m.fighters[k].active && m.fighters[k].alive && std::fabs(m.fighters[k].Center().x - p.x) < 218 && std::fabs(m.fighters[k].Center().y - p.y) < 123;
                    seen[when] += near; crowded[when] += near > 6; ++looks[when]; }
            }
            for (const auto& f : m.fighters) if (f.active) Require(std::isfinite(f.body.pos.x) && std::isfinite(f.body.pos.y) && f.body.pos.x > 0 && f.body.pos.y > 0 && f.body.pos.y < m.map.rows.size() * 16.0f, "fighter left the arena");
        }
        slowest = std::max(slowest, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / steps);
        Require(m.over && m.winner >= 0, std::string("match never ended in ") + arenas[a].map.name);
        ++matches;
        std::cout << "  " << arenas[a].map.name << ": gana " << m.fighters[m.winner].name << " a los " << std::lround(m.time) << " s, " << m.fighters[m.winner].kills << " kills; vivos/zona cada 60 s:" << line << "\n";
    }
    std::cout << "  " << matches << " partidas: " << kills << " muertes (" << finals << " definitivas, " << zoneDeaths << " por zona), " << chests << " cofres, " << perks << " mejoras, " << combos << " combos, " << slowest << " ms por paso, el peor " << longest << "; jefes caidos " << bosses << ", bloques rotos " << digs << " veces, eventos " << hazards << "\n";
    if (IsChaos(mode)) for (int k = 0; k < 4; ++k) std::cout << "  rivales en pantalla " << (k == 0 ? "0-15 s" : k == 1 ? "15-45 s" : k == 2 ? "45-90 s" : "despues") << ": " << seen[k] / std::max(1, looks[k]) << ", con mas de 6: " << 100 * crowded[k] / std::max(1, looks[k]) << "%\n";
    if (IsChaos(mode)) {
        const int looks4 = std::max(1, together[0] + together[1] + together[2] + together[3]);
        std::cout << "  jefes a la vez: " << most << "; en pantalla uno " << 100.0 * together[1] / looks4 << "%, dos " << 100.0 * together[2] / looks4 << "%, tres " << 100.0 * together[3] / looks4 << "%; con arma a los 30 s: " << 100 * armed[1] / std::max(1, armed[0] + armed[1]) << "%\n";
        Require(most <= kMostBosses + 3 * (mode == GameMode::Ranked), "too many bosses"); Require(together[3] * 500 < looks4, "bosses in a bunch");
    }
    Require(slowest < 4, "a step must fit easily in a frame");
    if (!IsChaos(mode)) { Require(kills > matches * (IsSmall(mode) ? 5 : 20), "people fight"); return; }
    Require(bosses > 0 && digs > 0 && hazards >= matches, "the arena takes part");
    Require(chests > matches * 12, "bots open chests");
    Require(combos > matches * 2, "bots reach combos");
    Require(zoneDeaths * 4 < kills, "most deaths come from fights");
}
// Whoever stands still does not tremble: always on the ground, at the same place.
void TestStanding() {
    const auto arenas = BuildArenas(); std::array<FighterInput, kMaxFighters> in{}; std::string bad;
    for (size_t a = 0; a < arenas.size(); ++a) for (uint32_t seed = 1; seed < 9; ++seed) {
        Match m; MatchConfig c; c.arena = static_cast<int>(a); c.mode = GameMode::Test; c.totalFighters = 1; c.seed = seed * 71;
        m.Start(arenas[a], c, {PlayerEntry{"Quieto", {}, 0, true}}); m.god = true;
        for (int i = 0; i < 240; ++i) m.Step(in, kDt);
        const Vector2 at = m.fighters[0].body.pos; int air = 0, moved = 0;
        for (int i = 0; i < 240; ++i) { m.Step(in, kDt); air += !m.fighters[0].body.onGround; moved += Vector2Distance(at, m.fighters[0].body.pos) > .01f; }
        if (air || moved) bad += " " + std::to_string(a) + ":" + std::to_string(seed) + "(" + std::to_string(air) + "," + std::to_string(moved) + ")'" + ac::world::TileAt(m.map, static_cast<int>(m.fighters[0].Center().x / 16), static_cast<int>(m.fighters[0].Center().y / 16) + 1) + "'";
    }
    Require(bad.empty(), "somebody trembles while standing:" + bad);
}
// Who plays when there are more people, or fewer, than places.
void TestSeats() {
    const auto arenas = BuildArenas();
    auto crowd = [](std::vector<int> slots) { std::vector<PlayerEntry> p(16); for (int s : slots) p[static_cast<size_t>(s)] = {"P" + std::to_string(s), {}, 0, true}; return p; };
    auto start = [&](Match& m, GameMode mode, std::vector<int> slots, uint32_t seed, int total, bool together, bool replica = false) { MatchConfig c; c.mode = mode; c.arena = IsSmall(mode) ? kBigArenas : 0; c.seed = seed; c.totalFighters = total; c.together = together; m.Start(arenas[static_cast<size_t>(c.arena)], c, crowd(slots), replica); };
    auto count = [](const Match& m, bool human) { int n = 0; for (int i = 0; i < kContestants; ++i) n += m.fighters[i].active && m.fighters[i].human == human; return n; };
    { Match m; start(m, GameMode::Duel, {0, 5}, 7, 2, true); Require(m.fighters[0].active && m.fighters[5].active && m.fighters[0].team != m.fighters[5].team && count(m, false) == 0, "two people, one on each side, whatever their places"); }
    { Match m; start(m, GameMode::Duel, {0}, 7, 2, true); Require(count(m, true) == 1 && count(m, false) == 1, "alone: a bot"); }
    { std::array<int, 16> played{}; for (uint32_t s = 0; s < 5; ++s) { Match m, copy; start(m, GameMode::Duel, {0, 1, 2, 4, 9}, 1000 + s, 2, true); start(copy, GameMode::Duel, {0, 1, 2, 4, 9}, 1000 + s, 2, true, true); Require(count(m, true) == 2, "only two");
        for (int i = 0; i < 16; ++i) { played[static_cast<size_t>(i)] += m.fighters[i].active; Require(m.fighters[i].active == copy.fighters[i].active && m.fighters[i].team == copy.fighters[i].team, "every PC agrees on who plays"); } }
      for (int i : {0, 1, 2, 4, 9}) Require(played[static_cast<size_t>(i)] == 2, "everybody gets a turn"); }
    { Match m; start(m, GameMode::Pairs, {0, 1, 2}, 7, 4, true); int red = 0, blue = 0; for (const auto& f : m.fighters) if (f.active) ++(f.team ? blue : red); Require(red == 2 && blue == 2 && count(m, true) == 3, "pairs"); }
    { std::vector<int> all; for (int i = 0; i < 16; ++i) all.push_back(i);
      for (GameMode mode : {GameMode::Chaos, GameMode::Deathmatch, GameMode::Teams, GameMode::GunGame}) for (bool together : {true, false}) { Match m; start(m, mode, all, 7, 4, together); Require(count(m, true) == 16, std::string("sixteen people play ") + ModeName(mode));
        if (mode == GameMode::Teams) { int red = 0, blue = 0; for (const auto& f : m.fighters) if (f.active) ++(f.team ? blue : red); Require(red == blue, "even teams"); } } }
}
// Doing nothing must not be a good strategy.
void TestIdlePlayer() {
    const auto arenas = BuildArenas();
    std::array<FighterInput, kMaxFighters> none{};
    int total = 0, count = 0; std::string places;
    for (int round = 0; round < 1; ++round) for (size_t a = 0; a < static_cast<size_t>(kBigArenas); ++a) {
        Match m; MatchConfig c; c.arena = static_cast<int>(a); c.seed = 900 + round * 17 + static_cast<uint32_t>(a); c.skill = BotSkill::Medium;
        m.Start(arenas[a], c, {PlayerEntry{"Quieto", {}, 0, true}});
        while (!m.over && m.time < 720) { m.Step(none, kDt); m.ClearEvents(); }
        total += m.fighters[0].place; ++count; places += " " + std::to_string(m.fighters[0].place) + "(" + std::to_string(m.fighters[0].deaths) + ")";
    }
    std::cout << "  jugador quieto, lugar y muertes:" << places << "; promedio " << static_cast<float>(total) / count << "\n";
    Require(total >= count * 6, "an idle player places too well");
}
// Every step that the paths promise can be taken by a body without powers.
void TestLinks(int arenas, int every) {
    const auto all = BuildArenas(); const Stats plain; long tried = 0, failed = 0; std::array<std::array<int, 2>, 18> byRise{}; std::array<std::array<int, 2>, 5> byMove{};
    for (int a = 0; a < kBigArenas; a += std::max(1, kBigArenas / arenas)) {
        const ac::world::Map map = MapFor(all[static_cast<size_t>(a)], true); NavGraph nav; nav.Build(map); int turn = 0; long here = 0, bad = 0;
        for (int from = 0; from < nav.NodeCount(); ++from) for (const auto& link : nav.Links(from)) {
            if (link.move == NavGraph::Move::Walk || link.move == NavGraph::Move::Climb || ++turn % every) continue;
            const auto s = nav.Cell(from), t = nav.Cell(link.to);
            Body b; b.pos = {s.x * 16.0f + 8 - kBodySize.x * .5f, s.y * 16.0f + 16 - kBodySize.y - .01f}; b.onGround = true; float release = 0; bool ok = false;
            for (int k = 0; k < 110 && !ok; ++k) {
                FighterInput in; release -= 1.0f / 60; FollowLink(map, nav, b, from, link.to, link.move, release, in);
                MoveBody(map, b, in, plain, 1, 1.0f / 60);
                const int at = nav.NodeAt(map, b.Center()); const auto cell = at < 0 ? s : nav.Cell(at);
                const bool rest = b.onGround || b.climbing || ac::world::TileAt(map, cell.x, cell.y) == 'J';
                ok = rest && k > 3 && cell.y == t.y && std::abs(cell.x - t.x) <= 1 && std::fabs(b.Center().y - (cell.y * 16 + 8)) < 12;
            }
            ++here; ++byMove[static_cast<size_t>(link.move)][0]; const size_t rise = static_cast<size_t>(std::clamp(s.y - t.y + 3, 0, 17)); ++byRise[rise][0];
            if (!ok) {
                ++bad; ++byMove[static_cast<size_t>(link.move)][1]; ++byRise[rise][1];
            }
        }
        tried += here; failed += bad;
    }
    std::cout << "  saltos que no salen: " << 100.0 * failed / std::max(1l, tried) << " % de " << tried << "; por subida (-3 en adelante):"; for (const auto& r : byRise) std::cout << " " << (r[0] ? 100 * r[1] / r[0] : 0); std::cout << "; por tipo:"; for (const auto& r : byMove) std::cout << " " << r[0] << "/" << (r[0] ? 100 * r[1] / r[0] : 0) << "%"; std::cout << "\n";
    Require(failed * 20 < tried, "the paths promise jumps that nobody can make");
}
// Nobody spends the match going up and down between the same two platforms.
void TestYoyo(int arenas) {
    const auto all = BuildArenas(); float stuck = 0, alive = 0; int worst = 0; float worstShare = 0;
    for (int a = 0; a < kBigArenas; a += std::max(1, kBigArenas / arenas)) {
        MatchConfig c; c.arena = a; c.seed = 900u + static_cast<uint32_t>(a); c.mode = GameMode::Chaos; c.totalFighters = 50;
        Match m; m.Start(all[static_cast<size_t>(a)], c, {}); std::array<FighterInput, kMaxFighters> inputs{};
        struct Trace { float x0{0}, x1{0}, turn{0}, t{0}; int turns{0}, way{0}; };
        std::array<Trace, kContestants> trace{}; float here = 0, lived = 0;
        for (int k = 0; k < 60 * 75 && !m.over; ++k) {
            m.Step(inputs, (1.0f / 60)); m.events.clear();
            bool bouncy = false;  // events that throw everybody around do not count
            for (const HazardKind h : {HazardKind::Trampoline, HazardKind::LowGravity, HazardKind::ZeroGravity, HazardKind::Lava, HazardKind::Tsunami, HazardKind::Tornado, HazardKind::BlackHole, HazardKind::Geysers, HazardKind::DashFever, HazardKind::HeavyGravity, HazardKind::Wind}) bouncy |= m.hazard.Active() && m.hazard.kind == h;
            for (int i = 0; i < kContestants; ++i) {
                const Fighter& f = m.fighters[i]; Trace& t = trace[i]; if (!f.active || !f.alive || bouncy) { t = {}; continue; }
                const Vector2 p = f.Center();
                if (t.t <= 0) { t = {p.x, p.x, p.y, 0, 0, 0}; }
                t.t += (1.0f / 60); t.x0 = std::min(t.x0, p.x); t.x1 = std::max(t.x1, p.x);
                if (std::fabs(p.y - t.turn) > 34) { const int way = p.y > t.turn ? 1 : -1; if (way != t.way) { ++t.turns; t.way = way; } t.turn = p.y; }
                else if ((t.way > 0 && p.y > t.turn) || (t.way < 0 && p.y < t.turn)) t.turn = p.y;
                if (t.t >= 6) { lived += 1; if (t.turns >= 5 && t.x1 - t.x0 < 90) here += 1; t = {}; }
            }
        }
        stuck += here; alive += lived; if (here / std::max(1.0f, lived) > worstShare) { worstShare = here / lived; worst = a; }
    }
    std::cout << "  subir y bajar en el mismo lugar: " << 100 * stuck / alive << " % del tiempo; peor mapa " << all[static_cast<size_t>(worst)].map.name << " con " << 100 * worstShare << " %\n";
    Require(stuck / alive < .012f, "bots keep going up and down between two platforms");
}
}  // namespace
int main(int argc, char** argv) {
    try {
        std::cout << std::unitbuf;
        // Each part can run on its own (and at the same time as the others).
        const std::string part = argc > 1 ? argv[1] : "todo"; const bool all = part == "todo"; const int rounds = argc > 2 ? std::atoi(argv[2]) : 2;
        if (part == "nuevo") TestFive();
        if (part == "parado") TestStanding();
        if (part == "quieto") TestIdlePlayer();
        if (part == "duelos") { TestSeats(); TestMatches(3, GameMode::Duel); TestMatches(3, GameMode::Pairs); }
        if (part == "enlaces") TestLinks(argc > 2 ? std::atoi(argv[2]) : 7, argc > 3 ? std::atoi(argv[3]) : 23);
        if (part == "vaiven") TestYoyo(argc > 2 ? std::atoi(argv[2]) : 7);
        if (part == "escalones") FindLedges(argc > 2 ? argv[2] : "ArenaLedges.inc", argc > 3);
        if (part == "apoyos") FindRests(argc > 2 ? argv[2] : "ArenaRests.inc", argc > 3);
        if (part == "mapas") { SetTraceLogLevel(LOG_NONE); DrawMaps(argc > 2 ? argv[2] : ".", argc > 3); }
        if (part == "chaos") TestMatches(argc > 4 ? rounds : 1, GameMode::Chaos, argc > 3 ? std::atoi(argv[3]) : 0, argc > 4 ? std::atoi(argv[4]) : 1);
        if (part == "ranked") TestMatches(1, GameMode::Ranked, argc > 2 ? std::atoi(argv[2]) : 0, argc > 3 ? std::atoi(argv[3]) : 1);
        if (part == "deathmatch") TestMatches(1, GameMode::Deathmatch);
        if (part == "gungame") TestMatches(1, GameMode::GunGame);
        if (part == "equipos") TestMatches(1, GameMode::Teams);
        if (!all && part != "reglas") { std::cout << "PASS\n"; return 0; }
        std::cout << "Contenido\n"; TestContent();
        TestRules(); std::cout << "Reglas OK\n";
        TestModes(); TestWeather(); TestFive(); std::cout << "Modos OK\n";
        TestArenas(); TestShipEvents(); std::cout << "Arenas OK\n";
        if (all) { TestIdlePlayer(); TestMatches(rounds, GameMode::Chaos); TestMatches(1, GameMode::Deathmatch); TestMatches(1, GameMode::GunGame); }
        std::cout << "PASS\n"; return 0;
    } catch (const std::exception& e) { std::cerr << "FAIL: " << e.what() << '\n'; return 1; }
}
