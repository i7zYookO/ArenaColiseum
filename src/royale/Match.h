#pragma once
// Simulation of a Coliseo match. No window, audio or sockets: the host (or an
// offline game) calls Step(); a network client only calls StepReplica() between
// snapshots. Both are drawn by the same renderer.
#include "royale/Arenas.h"
#include "royale/Content.h"

#include <algorithm>
#include <array>
#include <bitset>
#include <cstdint>
#include <future>
#include <memory>
#include <string>
#include <vector>

namespace ac::royale {

inline constexpr int kContestants = 100;  // people and bots who can win
inline constexpr int kMaxFighters = 124;  // plus the creatures of the arena
using Mask = std::bitset<kMaxFighters>;
inline constexpr Vector2 kBodySize{10, 16};
inline constexpr float kDashRefill = 6.0f;  // seconds per charge without any power

struct FighterInput {
    uint32_t sequence{0};  // of the packet this came in
    uint16_t pick{0};      // with interact: the id of the drop chosen, 0 = the closest
    float move{0};
    bool jump{false}, down{false}, dash{false}, fire{false}, shield{false};
    Vector2 aim{};
    // Counters instead of edges: a lost packet cannot swallow a key press.
    uint8_t interact{0}, swap{0}, reload{0}, choose{0};
    uint8_t choice{0};             // which offer; Deathmatch: which weapon
    uint8_t choiceHand{0};         // Deathmatch: for which hand
    uint8_t use{0}, pocket{0};     // counter, and which extra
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
    bool launched{false};       // a pad threw it: all the way up, with or without the key
    int facing{1}, airJumps{0}, wallDir{0}, dashes{0};
    float coyote{0}, jumpBuffer{0}, dashTime{0}, dashCooldown{0}, dropTime{0};
    Vector2 Center() const { return {pos.x + kBodySize.x * .5f, pos.y + kBodySize.y * .5f}; }
};

// Shared by the host, bots and client prediction so they always agree.
uint32_t MoveBody(const world::Map& map, Body& body, const FighterInput& in, const Stats& stats, float slow, float dt);

struct Offer { std::array<uint8_t, 3> perks{}; };

enum class GameMode : uint8_t { Chaos, Deathmatch, Teams, GunGame, Duel, Pairs, Ranked, Test };
inline constexpr int kModeCount = 7;  // the ones everybody can play
inline constexpr int kRoomModes = 6;  // the ones of a room between friends: nobody climbs in rank with them
// Ranked is Chaos with a hundred, in arenas several times larger.
constexpr bool IsChaos(GameMode mode) { return mode == GameMode::Chaos || mode == GameMode::Ranked; }
// One against one and two against two: a fixed number of people in a tiny arena.
constexpr bool IsSmall(GameMode mode) { return mode == GameMode::Duel || mode == GameMode::Pairs; }
constexpr bool HasTeams(GameMode mode) { return mode == GameMode::Teams || IsSmall(mode); }
inline constexpr int kAnyArena = -1;  // a different one every time
constexpr bool Fits(GameMode mode, int arena) { return arena < 0 || mode == GameMode::Test || IsSmall(mode) == (arena >= kBigArenas && arena < kArenaCount); }
inline int AnyArena(GameMode mode, Rng& rng, int last = kAnyArena) {
    const int from = IsSmall(mode) ? kBigArenas : 0, to = IsSmall(mode) ? kArenaCount - 1 : kBigArenas - 1;
    int arena; do arena = rng.Range(from, to); while (arena == last);
    return arena;
}
inline constexpr int kCrowd = 50;     // how many play Chaos; only the admin edition can change it
inline constexpr int kLadder = 15;   // kills that win a Gun Game
inline constexpr int kDeathmatchKills = 20;
const char* ModeName(GameMode mode);
const char* BotName(int i);  // one for each contestant, then they repeat
inline constexpr const char* kTeamNames[2] = {"Rojos", "Azules"};
inline constexpr uint8_t kTeamInk[2] = {1, 2};  // their colours, among the ones of the fighters
// Chaos is a crowd; the modes that count kills need room to come back.
constexpr int MostFighters(GameMode mode) { return mode == GameMode::Duel ? 2 : mode == GameMode::Pairs ? 4 : IsChaos(mode) || mode == GameMode::Test ? kContestants : 30; }
constexpr int Crowd(GameMode mode) { return mode == GameMode::Ranked ? kContestants : mode == GameMode::Chaos ? kCrowd : std::min(12, MostFighters(mode)); }

// Enemies that belong to the arena. They never win and never fight each other.
enum Kind : uint8_t {
    K_Contestant,
    K_Guard, K_Skeleton, K_Bat, K_Copy, K_Blob,  // the small ones
    K_Brute, K_Queen, K_Titan,                   // bosses
    K_Golem, K_Necromancer, K_Ninja, K_Wasp, K_Knight, K_Witch, K_Robot, K_Minotaur, K_Pirate, K_Yeti, K_Crow,
    K_TimeMage, K_Crab, K_Clown, K_Vampire, K_Samurai, K_Scorpion, K_Electra, K_SlimeKing, K_Executioner,
    K_Colossus,                                  // bosses of an event
    K_Skull, K_Dragon, K_Eye, K_Phoenix, K_Sun, K_Moon, K_Ufo, K_Kraken, K_Spider, K_Jelly,
    K_Reaper, K_Hydra, K_Mecha, K_Whale,         // 5.0
    K_COUNT
};
constexpr bool IsBoss(int kind) { return kind >= K_Brute; }
constexpr bool IsGiant(int kind) { return kind >= K_Colossus; }
enum Special : uint8_t {
    S_Ring, S_Stomp, S_Summon, S_Laser, S_Fist, S_Hail, S_Roar,
    S_Spiral, S_Rain, S_Charge, S_Blink, S_Clones, S_Mines, S_Pull, S_Nova, S_Spikes, S_Skulls, S_Guard, S_Bats, S_Fan, S_Cross, S_Balls,
    S_Dive, S_Storm, S_Burrow, S_Slash, S_Puddles, S_Cannons, S_Slow, S_Bubbles, S_Boulders, S_Missiles, S_Drain,
    S_Clap, S_Breath, S_Gaze, S_Tentacles, S_Abduct, S_Eggs, S_Flares, S_Shards, S_Slam, S_Feathers, S_Ink, S_COUNT
};
struct CreatureDef {
    const char* name;
    const char* hint;      // what it does, for the menus and the announcement
    float hp, scale, damage, speed;
    int look;
    Rarity reward;
    uint8_t color;
    std::array<uint8_t, 3> arms;
    std::array<uint8_t, 5> attacks;
    float pause;           // seconds between attacks
    bool flies;
    float wide;            // giants: how many times wider than a person of that height
};
const CreatureDef& Creature(int kind);

constexpr int kMostBosses = 5;
constexpr float kReach = 30;   // pixels to what lies on the ground
constexpr float kLeash = 200;  // pixels a person can move at once
struct Fighter {
    bool active{false}, alive{false}, human{false};
    std::string name;
    Outfit outfit;
    uint8_t color{0}, kind{0}, team{0};
    float scale{1}, wide{1};
    Vector2 home{};
    uint8_t going{255};            // the attack that lasts, and for how long
    float goingT{0}, goingTick{0}, goingA{0};
    float rage{0}, view{0};        // seconds left
    std::array<uint8_t, kPockets> items{}, itemCount{};
    float itemLock{0}, supportDrones{0}, sevenT{0};
    int streakKills{0}, shotCount{0};
    float extraHp{0};              // won with kills
    std::array<float, kReactions> clocks{};
    bool lowSeen{false}, doubling{false}, sweating{false};
    bool ranDry{false};            // that was the last bullet of this weapon
    float special{4}, windup{0};  // boss attacks: time to the next one, and warning before it lands
    int specialKind{0};
    Body body;
    Vector2 aim{};
    float hp{100}, shield{50}, shieldQuiet{0}, shieldBroken{0};
    bool shieldUp{false};
    std::array<int16_t, 2> weapons{0, -1};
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
    float leash{kLeash}, silence{0};  // how far a person can still have moved, and seconds without news of them
    uint32_t heard{0};
    Vector2 nest{};  // creatures: the place they never go far from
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
    Rectangle Box() const { const float w = kBodySize.x * scale * wide, h = kBodySize.y * scale; return {body.pos.x + (kBodySize.x - w) * .5f, body.pos.y + kBodySize.y - h, w, h}; }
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
    float tick{0};
    int8_t stuckTo{-1};
};

struct Chest { Vector2 pos{}; Rarity rarity{Rarity::Common}; bool open{false}; float openTime{0}; bool late{false}; uint8_t perk{P_COUNT}; };

struct Drop {
    uint16_t id{0};
    int16_t weapon{-1};  // -1 = healing orb, -2 = ammunition, below: an extra
    int16_t ammo{0}, reserve{-1};  // -1: as many as a new one
    Vector2 pos{}, vel{};
    float age{0};
    bool lasting{false};  // part of the arena since the beginning
    int Extra() const { return weapon <= -10 ? -10 - weapon : 0; }
    static int16_t OfItem(int item) { return static_cast<int16_t>(-10 - item); }
};

struct Zone {
    Vector2 center{}, nextCenter{}, fromCenter{};
    float radius{4000}, nextRadius{4000}, fromRadius{4000};
    float timer{0}, duration{1};
    int phase{0};
    bool shrinking{false};
    bool Shown() const { return phase > 0 || shrinking; }  // until then it is the whole arena
    float Damage() const { return 3.0f + 2.5f * static_cast<float>(phase); }
};

// What the arena does to everybody in Chaos.
enum class HazardKind : uint8_t { None, Meteors, Lava, Tsunami, LowGravity, Loot, Quake, Tornado, Storm, Blizzard, Night, Fog, ZeroGravity, BigHeads, BlackHole, Turbo,
    // 4.0
    AcidRain, HeatWave, Wind, HeavyGravity, Ice, Geysers,
    DoubleDamage, HealRain, EndlessAmmo, GoldShields, ChestFever, Vampires, DashFever, Bouncy, Criticals, PowerRain, Pinata, Trampoline,
    Airstrike, Invasion, SkyLasers, HotPotato, Bounty, Tiny, Graveyard, NoShields,
    // 5.0: one for each arena, in the order of the themes (MapEvents.cpp)
    Favor, ShortCircuit, Plants, Eruption, Avalanche, Pulse, Sandworm, Updraft, SoulSwap, SugarRush, Airlock,
    SharkTide, TimeStop, CowRain, GlassWalls, MagicAct, ArrowVolley, GhostTrain, Mutation, Jellyfish, Honor,
    Count };
constexpr HazardKind MapEvent(Theme theme) { return static_cast<HazardKind>(static_cast<int>(HazardKind::Favor) + static_cast<int>(theme)); }
constexpr bool IsMapEvent(HazardKind kind) { return kind >= HazardKind::Favor && kind < HazardKind::Count; }
enum class HazardGroup : uint8_t { Weather, Good, Bad, Map, Count };
HazardGroup HazardGroupOf(HazardKind kind);
const char* HazardGroupName(HazardGroup g);
const char* HazardHint(HazardKind kind);
struct Hazard {
    HazardKind kind{HazardKind::None};
    float warn{0}, left{0}, total{1};  // seconds until it starts, and until it ends
    int dir{1};
    Vector2 at{};  // where it happens, for the ones with a place
    int who{-1};   // the one with the bomb, or with a price on their head
    bool Active() const { return kind != HazardKind::None && warn <= 0; }
};
const char* HazardName(HazardKind kind);
inline constexpr float kWaveWidth = 280, kWaveSpeed = 330, kTornadoRadius = 105, kHoleRadius = 430;
struct MapBeat { float warn{0}, every{0}; };
inline constexpr float kTrainLong = 620, kTrainTall = 62, kPulseReach = 540, kAirlockReach = 640, kAirlockDoor = 30, kUpdraftWide = 46, kHonorReach = 85;
inline constexpr Vector2 kJellyCell{250, 190};

enum class EventType : uint8_t {
    ShotSpawn, ShotEnd, Blast, Hit, Block, Kill, ChestOpen, Pickup, PerkTaken, ComboUnlocked,
    Impulse, Chain, Body, ShieldBreak, Heal, Revive, Reload, ZonePhase, Spikes, Respawn, Hazard, Meteor, Dig, Beam, Warn, UseItem, Attack, Announce, Step
};
// Things that only the announcers say.
enum class News : uint8_t { BossDown, Left50, Left25, Left10, Left3, FirstBlood, ChestsBack, Streak, Champion, EventBoss, Count };

struct Event {
    EventType type{};
    uint8_t a{0}, b{0}, c{0};
    uint16_t id{0};
    Vector2 pos{}, vel{};
    float value{0};
    uint16_t extra{0};  // ShotSpawn: bounces, homing and size for the viewers
    uint8_t d{0};       // ShotSpawn: flags that the weapon alone does not have, see kExtraFlags
};

// The flags of a shot that powers may add, in the order they travel.
inline constexpr std::array<uint32_t, 6> kExtraFlags{WF_Ghost, WF_Boomerang, WF_Grow, WF_Orbit, WF_Mine, WF_Spiral};

enum class BotSkill : uint8_t { Easy, Medium, Hard };
constexpr float BotLevel(BotSkill skill) { return .25f + .25f * static_cast<float>(skill); }  // 0 = has never played, 1 = a champion

struct MatchConfig {
    int arena{0};
    uint32_t seed{1};
    BotSkill skill{BotSkill::Medium};
    float level{-1};  // ranked: how good the bots are, from 0 to 1; below 0, what the skill says
    int totalFighters{kCrowd};
    GameMode mode{GameMode::Chaos};
    bool together{true};  // Teams: all the people on the same side, against bots
    bool intro{false};    // everybody takes their place and counts to three before the fight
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

inline constexpr float kIntro = 7.0f, kCountdown = 3.0f;  // everybody lands, and then three, two, one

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
    bool ReturnsAllowed() const { return !over && !IsChaos(config.mode); }
    bool CanReturn(int slot) const { return ReturnsAllowed() || (!over && zone.phase < 5 && fighters[slot].lives > 0); }
    bool Contestant(int slot) const { return fighters[slot].active && !fighters[slot].kind; }
    int Leader() const;            // most kills, for the modes that count them
    bool Crossfire() const { return PickWeapons() || config.mode == GameMode::GunGame; }
    bool PickWeapons() const { return config.mode == GameMode::Deathmatch || HasTeams(config.mode); }  // any weapon, at any time
    float TimeLimit() const { return config.mode == GameMode::Deathmatch ? 300.0f : config.mode == GameMode::Teams ? 420.0f : IsSmall(config.mode) ? 240.0f : config.mode == GameMode::GunGame ? 480.0f : 0.0f; }
    int MostBosses() const { return config.mode == GameMode::Ranked ? kMostBosses + 3 : kMostBosses; }
    int TeamScore(int team) const;
    int TeamGoal() const { return config.mode == GameMode::Duel ? 7 : config.mode == GameMode::Pairs ? 12 : std::clamp(config.totalFighters * 4, 30, 80); }  // kills between all of them
    bool Won(int slot) const { return winner >= 0 && slot >= 0 && (slot == winner || (HasTeams(config.mode) && fighters[slot].active && fighters[slot].team == fighters[winner].team)); }
    // Nothing to shoot with in that hand, not even in the bag.
    bool Dry(int slot, int hand) const { const Fighter& f = fighters[slot]; const auto h = static_cast<size_t>(hand); return f.weapons[h] < 0 || (f.ammo[h] <= 0 && f.reserve[h] <= 0 && !EndlessAmmo(slot, f.weapons[h])); }
    bool EndlessAmmo(int slot, int weapon) const { return !IsChaos(config.mode) || weapon == 0 || fighters[slot].kind || endlessAmmo || During(HazardKind::EndlessAmmo); }
    bool During(HazardKind kind) const { return hazard.kind == kind && hazard.Active() && hazard.left > 0; }
    Stats MovingStats(int slot) const;  // with adrenaline and the event of the arena

    void MakeCreature(Fighter& f, int kind);
    static Outfit RandomOutfit(Rng& rng);
    // Used by the rules and by the test mode of the admin edition.
    int Spawn(int kind, Vector2 at);  // -1 when there is no room
    void Remove(int slot);
    void MakeOffer(int slot, int quality, Rarity least = Rarity::Common);
    int RollPerk(int slot, int quality, Rarity least = Rarity::Common, const bool* used = nullptr);  // P_COUNT when there is nothing left
    void GiveItem(int slot, int item, int count = 1);
    void SetItem(int slot, int pocket, int item, int count);
    void CloseChests();
    void SetPerk(int slot, Perk perk, int stacks);
    void SetWeapon(int slot, int hand, int weapon);
    void StartHazard(HazardKind kind, float warn = 3);
    int SummonGiant(Vector2 near, int kind = K_COUNT);  // K_COUNT: any
    bool Touches(int slot, Vector2 p, float radius) const;  // the body or any of its pieces

    // The dragon is as long as the path it flew.
    std::vector<Vector2> wake;
    void StepWake(float dt);
    static constexpr int kDragonPieces = 26;
    Vector2 DragonPiece(int i) const;
    bool InWave(Vector2 p) const;
    Vector2 TornadoAt() const;           // foot of the tornado
    bool Roofed(Vector2 p) const;        // something solid overhead
    // The event that only this arena has.
    float Past() const { return hazard.total - hazard.left; }
    float Across() const;                // how wide the arena is
    MapBeat Beat() const;
    float BeatTime() const;
    int BeatHits() const;
    bool TimeStopped() const;            // the shots hang in the air
    float TideY() const;
    float SnowX() const;
    float TrainX() const;
    float UpdraftX(int k) const;
    Vector2 JellyIn(int cx, int cy) const;
    Vector2 JellyNear(Vector2 p) const;
    float EventScale(int slot) const;
    bool HeadShot(int slot, Vector2 p) const;  // only while heads are huge
    int Dig(Vector2 at, float radius);   // blocks broken
    void BreakTiles(Vector2 at, uint32_t mask, bool back = false);  // what Dig decided; guests repeat it
    Vector2 Middle() const;              // best place at the centre of the arena
    bool god{false}, endlessAmmo{false}, sleepers{false};  // test mode
    std::array<float, 16> lag{};  // seconds that each person sees the others late
    int NearestEnemy(Vector2 from, int self, float range, bool needSight, const Mask& ignore = {}) const;
    bool Foes(int a, int b) const {
        if (a == b || (a >= 0 && fighters[a].kind && fighters[b].kind)) return false;
        return !HasTeams(config.mode) || a < 0 || fighters[a].kind || fighters[b].kind || fighters[a].team != fighters[b].team;
    }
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
    float intro{0};  // what is left of the entrance; until it ends nobody can move
    bool over{false};
    int winner{-1};
    Rng rng{1};

    // Index of what "interact" would take, or -1.
    int NearChest(int slot) const;
    int NearDrop(int slot) const;
    std::vector<int> Reach(int slot) const;
    int Bosses() const;  // the ordinary ones that are alive
    void ClearEvents() { events.clear(); }

private:
    friend class BotBrain;
    friend struct Probe;  // the tests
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
    void SpawnShot(int owner, int weapon, Vector2 at, Vector2 dir, float damageScale, bool fragment, bool drone, uint32_t also = 0);
    // Powers and extras.
    void React(int slot, When when, Vector2 at, int other = -1, float amount = 0);
    void Do(int slot, Act act, float power, Vector2 at, int other, int stacks);
    void StepPowers(int slot, float dt);
    void UseItem(int slot, int pocket);
    void Heal(int slot, float amount);
    void Teleport(int slot, Vector2 at);
    float Scaled(int attacker, int victim, float damage, Vector2 from) const;  // powers that depend on the situation
    void RollChest(Chest& chest);
    void DropItem(Vector2 at, int item);
    int RollItem(int quality);
    void Tell(News news, int a, int b = 0) { Emit(EventType::Announce, static_cast<int>(news), a < 0 ? 255 : a, {}, {}, 0, b); }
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

    void Beam(int slot, Vector2 dir, float length, float damage, float width, int weapon = -1, const Vector2* origin = nullptr);
    void Perform(int slot, int special, Vector2 target);
    void StepGoing(int slot, float dt);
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
    void StepGiant(int slot, float dt);
    int toldLeft_{1000};
    float potato_{0};
    struct Borrowed { int16_t weapon{-1}, ammo{0}, reserve{0}, given{-1}; };
    std::array<std::array<Borrowed, 2>, kContestants> borrowed_{};
    std::array<float, kMaxFighters> touchedAt_{};
    int beatHits_{0}, beatTurns_{0}, mapEventIn_{1};
    float mapTick_{0};
    void StartMapEvent();
    void StepMapEvent(const std::vector<int>& people, float dt);
    void MoveInMapEvent(const Fighter& f, Stats& s) const;
    void GiveBack();
    // look: 0 meteor, 1 lightning, 2 spikes, 3 tentacle, 4 geyser, 5 bomb, 7 plant, 8 fire, 9 worm, 10 cow, -1 nothing
    struct Rock { Vector2 at; float time; bool bolt{false}; int owner{-1}; int look{0}; float radius{60}, damage{44}; };
    int lastGiant_{0};
    std::vector<Rock> meteors_;
    struct Hole { Vector2 at; uint32_t mask; float left; };
    std::vector<Hole> holes_;  // blocks that come back after a while
    void StepHoles(float dt);
    float nextHazard_{30}, hazardTick_{0}, navOld_{0}, navWait_{0}, creatureT_{20};
    std::shared_future<std::shared_ptr<NavGraph>> navNew_;
    int lastHazard_{0}, colossi_{0};
    std::vector<int> pastHazards_;
    std::unique_ptr<class BotBrain> brain_;
};

// The keys that take a body from one place of the map to the next one.
void FollowLink(const world::Map& map, const NavGraph& nav, const Body& body, int from, int to, NavGraph::Move move, float& jumpRelease, FighterInput& in);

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
        float lootAfter{0}, roamT{0}, itemT{0};
        Vector2 roam{};
        Vector2 wobble{}, lastPos{}, heading{};
        // Going up and down in the same place is noticed and given up.
        float watchT{0}, x0{0}, x1{0}, turnY{0}, calmT{0}, holdT{0}, stepT{9}, stepX{0};
        int turns{0}, way{0}, stepWay{0};
        // What it is after, and for how long it will not change its mind.
        enum class Aim : uint8_t { None, Chest, Drop, Enemy, Roam } after{Aim::None};
        int afterId{-1};
        float keepT{0};
        FighterInput in{};
    };
    // Many bots head for the same places: each route is worked out once.
    std::shared_ptr<const Route> RouteFor(const Match& m, int goal);
    std::array<State, kMaxFighters> states_{};
    struct Known { int goal; float time; std::shared_ptr<const Route> route; };
    std::vector<Known> known_;
};

}  // namespace ac::royale
