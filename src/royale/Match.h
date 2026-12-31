#pragma once
// Simulation of a Coliseo match. No window, audio or sockets: the host (or an
// offline game) calls Step(); a network client only calls StepReplica() between
// snapshots. Both are drawn by the same renderer.
#include "royale/Arenas.h"
#include "royale/Content.h"

#include <array>
#include <bitset>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ac::royale {

inline constexpr int kContestants = 100;  // people and bots who can win
inline constexpr int kMaxFighters = 112;  // plus the creatures of the arena
using Mask = std::bitset<kMaxFighters>;
inline constexpr Vector2 kBodySize{10, 16};
inline constexpr float kDashRefill = 2.0f;  // seconds per charge

struct FighterInput {
    float move{0};
    bool jump{false}, down{false}, dash{false}, fire{false}, shield{false};
    Vector2 aim{};
    // Counters instead of edges: a lost packet cannot swallow a key press.
    uint8_t interact{0}, swap{0}, reload{0}, choose{0};
    uint8_t choice{0};
    // Filled by the network host: this fighter already moved on its own PC.
    bool remote{false}, ground{false}, dashing{false}, climbing{false};
    uint8_t epoch{0};
    Vector2 pos{}, vel{};
    std::array<uint8_t, 6> moves{};  // counters: jump, air jump, dash, land, pad, lava
};

enum BodyEvent : uint32_t {
    BE_Jump = 1, BE_AirJump = 2, BE_Dash = 4, BE_Land = 8, BE_Pad = 16, BE_WallJump = 32, BE_DashEnd = 64, BE_Lava = 128,
};

struct Body {
    Vector2 pos{}, vel{};       // top-left corner
    bool onGround{false}, jumpHeld{false}, dashHeld{false}, climbing{false};
    int facing{1}, airJumps{0}, wallDir{0}, dashes{0};
    float coyote{0}, jumpBuffer{0}, dashTime{0}, dashCooldown{0}, dropTime{0};
    Vector2 Center() const { return {pos.x + kBodySize.x * .5f, pos.y + kBodySize.y * .5f}; }
};

// Shared by the host, bots and client prediction so they always agree.
uint32_t MoveBody(const world::Map& map, Body& body, const FighterInput& in, const Stats& stats, float slow, float dt);

struct Offer { std::array<uint8_t, 3> perks{}; };

enum class GameMode : uint8_t { Chaos, Deathmatch, GunGame, Test };
inline constexpr int kModeCount = 3;  // the ones everybody can play
inline constexpr int kLadder = 15;   // kills that win a Gun Game
inline constexpr int kDeathmatchKills = 20;
const char* ModeName(GameMode mode);
// Chaos is a crowd; the modes that count kills need room to come back.
constexpr int MostFighters(GameMode mode) { return mode == GameMode::Chaos || mode == GameMode::Test ? kContestants : 30; }

// Enemies that belong to the arena. They never win and never fight each other.
enum Kind : uint8_t { K_Contestant, K_Guard, K_Brute, K_Queen, K_Titan, K_Colossus, K_COUNT };
enum Special : uint8_t { S_Ring, S_Stomp, S_Summon, S_Laser, S_Fist, S_Hail, S_Roar };
struct CreatureDef { const char* name; float hp, scale, damage, speed; int look; Rarity reward; };
const CreatureDef& Creature(int kind);

struct Fighter {
    bool active{false}, alive{false}, human{false};
    std::string name;
    Outfit outfit;
    uint8_t color{0}, kind{0};
    float scale{1};
    Vector2 home{};
    float special{4}, windup{0};  // boss attacks: time to the next one, and warning before it lands
    int specialKind{0};
    Body body;
    Vector2 aim{};
    float hp{100}, shield{50}, shieldQuiet{0}, shieldBroken{0};
    bool shieldUp{false};
    std::array<int8_t, 2> weapons{0, -1};
    std::array<int16_t, 2> ammo{0, 0}, reserve{0, 0};
    int beamCount{0};
    uint8_t lives{1};  // Chaos: how many times this fighter can come back
    uint8_t hand{0};
    float fireCooldown{0}, reloadTime{0}, reloadTotal{1}, burstDelay{0};
    int burstLeft{0};
    PerkStacks perks{};
    Stats stats{};
    std::vector<Offer> offers;
    float burn{0}, poison{0}, frozen{0}, shocked{0}, elementTick{0};
    int poisonStacks{0};
    int8_t burnOwner{-1}, poisonOwner{-1}, lastHitBy{-1};
    float burnPower{1}, poisonPower{1};
    uint8_t epoch{0};  // changes whenever the host moves the body by itself
    float remoteGap{0};
    Vector2 net{};  // last position the host reported, on guests
    bool hidden{false};  // guests: too far away for the host to tell where exactly
    std::array<uint8_t, 6> moves{};
    float respawn{0};  // seconds until this fighter returns (early game only)
    int deaths{0};
    float adrenaline{0}, invulnerable{0}, hurt{0}, muzzle{0}, stompLock{0}, spikeLock{0}, contactLock{0}, lavaLock{0};
    std::array<float, 3> droneCooldown{};
    int revivesUsed{0}, kills{0}, place{0};
    float damageDone{0};
    FighterInput last{};
    int WeaponId() const { return weapons[hand]; }
    Vector2 Center() const { return body.Center(); }
    // Middle of the drawing: bosses are taller than the box they walk with.
    Vector2 Heart() const { const Vector2 c = body.Center(); return {c.x, c.y - kBodySize.y * .5f * (scale - 1)}; }
    Rectangle Box() const { const float w = kBodySize.x * scale, h = kBodySize.y * scale; return {body.pos.x + (kBodySize.x - w) * .5f, body.pos.y + kBodySize.y - h, w, h}; }
};

struct Shot {
    uint16_t id{0};
    uint8_t weapon{0};
    int8_t owner{-1};
    Vector2 pos{}, vel{}, start{};
    float radius{2}, damage{0}, life{1}, age{0}, homing{0}, blast{0}, knock{0}, gravity{0};
    int bounces{0}, pierce{0};
    uint32_t flags{0};
    Element element{Element::None};
    Mask hitMask;
    bool crit{false}, returning{false}, stuck{false}, fragment{false}, drone{false};
    float lag{0};  // shots of guests also hit what they were seeing when they fired
};

struct Chest { Vector2 pos{}; Rarity rarity{Rarity::Common}; bool open{false}; float openTime{0}; bool late{false}; };

struct Drop {
    uint16_t id{0};
    int8_t weapon{-1};  // -1 = healing orb, -2 = ammunition
    int16_t ammo{0}, reserve{-1};  // -1: as many as a new one
    Vector2 pos{}, vel{};
    float age{0};
};

struct Zone {
    Vector2 center{}, nextCenter{}, fromCenter{};
    float radius{4000}, nextRadius{4000}, fromRadius{4000};
    float timer{0}, duration{1};
    int phase{0};
    bool shrinking{false};
    float Damage() const { return 3.0f + 2.5f * static_cast<float>(phase); }
};

// What the arena does to everybody in Chaos.
enum class HazardKind : uint8_t { None, Meteors, Lava, Tsunami, LowGravity, Loot, Quake, Tornado, Storm, Blizzard, Night, Fog, ZeroGravity, BigHeads, BlackHole, Turbo, Count };
struct Hazard {
    HazardKind kind{HazardKind::None};
    float warn{0}, left{0}, total{1};  // seconds until it starts, and until it ends
    int dir{1};
    Vector2 at{};  // where it happens, for the ones with a place
    bool Active() const { return kind != HazardKind::None && warn <= 0; }
};
const char* HazardName(HazardKind kind);
inline constexpr float kWaveWidth = 280, kWaveSpeed = 330, kTornadoRadius = 105, kHoleRadius = 430;

enum class EventType : uint8_t {
    ShotSpawn, ShotEnd, Blast, Hit, Block, Kill, ChestOpen, Pickup, PerkTaken, ComboUnlocked,
    Impulse, Chain, Body, ShieldBreak, Heal, Revive, Reload, ZonePhase, Spikes, Respawn, Hazard, Meteor, Dig, Beam, Warn, Step
};

struct Event {
    EventType type{};
    uint8_t a{0}, b{0}, c{0};
    uint16_t id{0};
    Vector2 pos{}, vel{};
    float value{0};
    uint16_t extra{0};  // ShotSpawn: bounces, homing and size for the viewers
};

enum class BotSkill : uint8_t { Easy, Medium, Hard };

struct MatchConfig {
    int arena{0};
    uint32_t seed{1};
    BotSkill skill{BotSkill::Medium};
    int totalFighters{kContestants};
    GameMode mode{GameMode::Chaos};
    float pace{.68f};  // damage between contestants in Chaos: longer fights than in the quick modes
};

struct PlayerEntry { std::string name; Outfit outfit; uint8_t color{0}; bool active{false}; };

// Where the others were, as the host told it: guests draw them a moment later,
// between two known places, so a late packet does not show.
struct Track {
    struct Point { double time{0}; Vector2 pos{}, vel{}; float angle{0}; uint8_t flags{0}; };
    std::array<Point, 16> points{};
    int count{0};
    void Add(const Point& p);
    bool At(double time, Point& out) const;
};

class Match {
public:
    Match();
    ~Match();
    // Humans take the first slots; bots fill the rest. replica = network client.
    void Start(const Arena& arena, const MatchConfig& config, const std::vector<PlayerEntry>& humans, bool replica = false);
    void Step(const std::array<FighterInput, kMaxFighters>& inputs, float dt);
    void StepReplica(float dt);
    void SpawnReplicaShot(const Event& event);
    void EndReplicaShot(uint16_t id);
    int MagOf(int slot) const { return MagSize(fighters[slot], fighters[slot].WeaponId()); }

    // A disconnected person leaves the match; their loot stays.
    void Retire(int slot);
    void GivePerk(int slot, Perk perk);
    void GiveWeapon(int slot, int weapon);
    void Hurt(int victim, float amount, int attacker, Vector2 from, float knock, int weapon, bool crit = false);
    void Shoot(int slot);
    int AliveCount() const;
    int InPlay() const;  // alive or about to return
    // Chaos: a single extra life. The other modes: always.
    bool ReturnsAllowed() const { return !over && config.mode != GameMode::Chaos; }
    bool CanReturn(int slot) const { return ReturnsAllowed() || (!over && zone.phase < 5 && fighters[slot].lives > 0); }
    bool Contestant(int slot) const { return fighters[slot].active && !fighters[slot].kind; }
    int Leader() const;            // most kills, for the modes that count them
    float TimeLimit() const { return config.mode == GameMode::Deathmatch ? 300.0f : config.mode == GameMode::GunGame ? 480.0f : 0.0f; }
    bool EndlessAmmo(int slot, int weapon) const { return config.mode != GameMode::Chaos || weapon == 0 || fighters[slot].kind || endlessAmmo; }
    Stats MovingStats(int slot) const;  // with adrenaline and the event of the arena

    void MakeCreature(Fighter& f, int kind);
    static Outfit RandomOutfit(Rng& rng);
    // Used by the rules and by the test mode of the admin edition.
    int Spawn(int kind, Vector2 at);  // -1 when there is no room
    void Remove(int slot);
    void MakeOffer(int slot, int quality);
    void SetPerk(int slot, Perk perk, int stacks);
    void SetWeapon(int slot, int hand, int weapon);
    void StartHazard(HazardKind kind, float warn = 3);
    int SummonColossus(Vector2 near);
    bool InWave(Vector2 p) const;
    Vector2 TornadoAt() const;           // foot of the tornado
    bool Roofed(Vector2 p) const;        // something solid overhead
    bool HeadShot(int slot, Vector2 p) const;  // only while heads are huge
    int Dig(Vector2 at, float radius);   // blocks broken
    void BreakTiles(Vector2 at, uint32_t mask);  // what Dig decided; guests repeat it
    Vector2 Middle() const;              // best place at the centre of the arena
    bool god{false}, endlessAmmo{false}, sleepers{false};  // test mode
    std::array<float, 16> lag{};  // seconds that each person sees the others late
    int NearestEnemy(Vector2 from, int self, float range, bool needSight, const Mask& ignore = {}) const;
    bool Foes(int a, int b) const { return a != b && !(a >= 0 && fighters[a].kind && fighters[b].kind); }
    bool Sees(Vector2 a, Vector2 b) const;
    void SetStats(int slot);

    MatchConfig config;
    Theme theme{Theme::Colosseum};
    world::Map map;
    NavGraph nav;
    std::array<Fighter, kMaxFighters> fighters{};
    std::vector<Track> tracks;  // only on guests
    std::vector<Shot> shots;
    std::vector<Chest> chests;
    std::vector<Drop> drops;
    Zone zone;
    Hazard hazard;
    std::array<uint8_t, kLadder> ladder{};

    std::vector<Event> events;  // since the last ClearEvents()
    float time{0};
    bool over{false};
    int winner{-1};
    Rng rng{1};

    // Index of what "interact" would take, or -1.
    int NearChest(int slot) const;
    int NearDrop(int slot) const;
    void ClearEvents() { events.clear(); }

private:
    friend class BotBrain;
    uint32_t AcceptRemoteBody(Fighter& f, const FighterInput& in, float dt);
    void StepFighter(int slot, const FighterInput& in, float dt);
    void StepShots(float dt);
    bool MoveShot(Shot& shot, float dt);  // false when it ends on terrain
    void SteerShot(Shot& shot, float dt);
    void EndShot(Shot& shot);
    void HitWithShot(Shot& shot, int victim);
    bool Blocks(const Fighter& f, Vector2 point, float radius) const;
    void Explode(Vector2 at, float radius, float damage, int owner, float knock, int weapon, uint32_t flags = 0);
    void ApplyElement(int victim, Element element, int owner, float damage);
    void ChainShock(int from, int owner, float damage);
    void SpawnShot(int owner, int weapon, Vector2 at, Vector2 dir, float damageScale, bool fragment, bool drone);
    void OpenChest(int slot, int chest);
    void TakeDrop(int slot, int drop);
    void DropWeapon(Vector2 at, int weapon, int ammo, int reserve = -1);
    void Choose(int slot, int index);
    void Respawn(int slot);
    void Die(int slot, int killer, int weapon);
    void StepZone(float dt);
    void StepHazard(float dt);
    void StepCreature(int slot, float dt);
    void StepRules(float dt);

    void Beam(int slot, Vector2 dir, float length, float damage, float width);
    void Loot(int slot, int killer);
    void Finish(int winnerSlot);
    void DropAmmo(Vector2 at);
    void AddReserve(int slot, float mags);
    void StepDrops(float dt);
    int RollWeapon(Rarity chest, int luck);
    void Push(int slot, Vector2 impulse);
    void Emit(EventType type, int a, int b, Vector2 pos, Vector2 vel = {}, float value = 0, int c = 0, uint16_t id = 0) {
        events.push_back({type, static_cast<uint8_t>(a), static_cast<uint8_t>(b), static_cast<uint8_t>(c), id, pos, vel, value});
    }
    int MagSize(const Fighter& f, int weapon) const;

    bool replica_{false}, retiring_{false};
    uint16_t nextId_{1};
    void StepColossus(int slot, float dt);
    struct Rock { Vector2 at; float time; bool bolt{false}; };
    std::vector<Rock> meteors_;
    float nextHazard_{30}, hazardTick_{0}, navOld_{0}, creatureT_{20};
    int lastHazard_{0}, colossi_{0};
    std::vector<int> pastHazards_;
    std::unique_ptr<class BotBrain> brain_;
};

// Decides the input of every bot.
class BotBrain {
public:
    void Reset();
    void Replan();  // the arena changed: forget every route
    FighterInput Think(Match& m, int slot, float dt);
private:
    using Route = std::vector<int>;
    struct State {
        std::shared_ptr<const Route> route;
        int goalNode{-1}, fromNode{-1}, toNode{-1};
        NavGraph::Move move{NavGraph::Move::Walk};
        float replan{0}, react{0}, wobbleT{0}, stuck{0}, linkTime{0}, shieldT{0}, jumpRelease{0}, strafeT{0}, look{0};
        int target{-1}, strafe{1};
        Vector2 wobble{}, lastPos{}, heading{};
        FighterInput in{};
    };
    // Many bots head for the same places: each route is worked out once.
    std::shared_ptr<const Route> RouteFor(const Match& m, int goal);
    std::array<State, kMaxFighters> states_{};
    struct Known { int goal; float time; std::shared_ptr<const Route> route; };
    std::vector<Known> known_;
};

}  // namespace ac::royale
