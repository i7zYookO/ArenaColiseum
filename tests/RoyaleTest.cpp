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
    explicit Duel(int people = 2) {
        std::vector<PlayerEntry> p(people); for (auto& e : p) { e.active = true; e.name = "P"; }
        MatchConfig c; c.totalFighters = people; c.seed = 9;
        m.Start(Room(), c, p); m.zone.phase = 3; m.zone.timer = 1000; m.chests.clear();
        for (int i = 0; i < people; ++i) { m.fighters[i].body.pos = {200.0f + i * 60, 20 * 16 - 16.0f}; m.fighters[i].invulnerable = 0; in[i].aim = {i ? 0.0f : 900.0f, 20 * 16 - 8.0f}; }
    }
    void Run(float seconds) { for (float t = 0; t < seconds; t += kDt) m.Step(in, kDt); }
    int Count(EventType e) const { int n = 0; for (const auto& x : m.events) n += x.type == e; return n; }
};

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
    { Duel d; float top = 1e9f; auto jump = [&] { top = 1e9f; for (int i = 0; i < 100; ++i) { d.in[0].jump = i % 27 < 26; d.m.Step(d.in, kDt); top = std::min(top, d.m.fighters[0].body.pos.y); } d.in[0].jump = false; d.Run(1); return 304 - top; };
      const float one = jump(); d.m.GivePerk(0, P_Jump); const float two = jump(); d.m.GivePerk(0, P_Jump); const float three = jump(); std::cout << "  saltos " << one << " " << two << " " << three << "\n";
      Require(one > 62 && one < 80 && two > one + 30 && three > two + 20, "single, double and triple jump heights"); }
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

void TestMatches(int rounds) {
    const auto arenas = BuildArenas();
    std::array<FighterInput, kMaxFighters> none{};
    int finals = 0, combos = 0, perks = 0, chests = 0, zoneDeaths = 0, kills = 0, matches = 0;
    double slowest = 0;
    for (int round = 0; round < rounds; ++round) for (size_t a = 0; a < arenas.size(); ++a) {
        Match m; MatchConfig c; c.arena = static_cast<int>(a); c.seed = 100 + round * 31 + static_cast<uint32_t>(a); c.skill = static_cast<BotSkill>((round + a) % 3);
        m.Start(arenas[a], c, {});
        const auto t0 = std::chrono::steady_clock::now(); int steps = 0;
        while (!m.over && m.time < 420) {
            m.Step(none, kDt); ++steps;
            for (const auto& e : m.events) { kills += e.type == EventType::Kill; finals += e.type == EventType::Kill && e.value > 0; zoneDeaths += e.type == EventType::Kill && e.b == 255; combos += e.type == EventType::ComboUnlocked; perks += e.type == EventType::PerkTaken; chests += e.type == EventType::ChestOpen; }
            m.ClearEvents();
            for (const auto& f : m.fighters) if (f.active) Require(std::isfinite(f.body.pos.x) && std::isfinite(f.body.pos.y) && f.body.pos.x > 0 && f.body.pos.y > 0 && f.body.pos.y < m.map.rows.size() * 16.0f, "fighter left the arena");
        }
        slowest = std::max(slowest, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / steps);
        Require(m.over && m.winner >= 0, std::string("match never ended in ") + arenas[a].map.name);
        ++matches;
        std::cout << "  " << arenas[a].map.name << ": gana " << m.fighters[m.winner].name << " a los " << std::lround(m.time) << " s, " << m.fighters[m.winner].kills << " kills\n";
    }
    std::cout << "  " << matches << " partidas: " << kills << " muertes (" << finals << " definitivas, " << zoneDeaths << " por zona), " << chests << " cofres, " << perks << " mejoras, " << combos << " combos, " << slowest << " ms por paso\n";
    Require(chests > matches * 12, "bots open chests");
    Require(combos > matches * 3, "bots reach combos");
    Require(zoneDeaths * 4 < kills, "most deaths come from fights");
    Require(slowest < 4, "a step must fit easily in a frame");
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
        std::cout << "Contenido\n"; TestContent();
        TestRules(); std::cout << "Reglas OK\n";
        TestArenas(); std::cout << "Arenas OK\n";
        TestIdlePlayer();
        TestMatches(argc > 1 ? std::atoi(argv[1]) : 2);
        std::cout << "PASS\n"; return 0;
    } catch (const std::exception& e) { std::cerr << "FAIL: " << e.what() << '\n'; return 1; }
}
