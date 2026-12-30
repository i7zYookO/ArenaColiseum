#pragma once
// Simulation of a Coliseo match. No window, audio or sockets: the host (or an
// offline game) calls Step(); a network client only calls StepReplica() between
// snapshots. Both are drawn by the same renderer.
#include "royale/Arenas.h"
#include "royale/Content.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ac::royale {

inline constexpr int kMaxFighters = 12;
inline constexpr Vector2 kBodySize{10, 16};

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
    int facing{1}, airJumps{0}, wallDir{0}, dashes{1};
    float coyote{0}, jumpBuffer{0}, dashTime{0}, dashCooldown{0}, dropTime{0};
    Vector2 Center() const { return {pos.x + kBodySize.x * .5f, pos.y + kBodySize.y * .5f}; }
};

// Shared by the host, bots and client prediction so they always agree.
uint32_t MoveBody(const world::Map& map, Body& body, const FighterInput& in, const Stats& stats, float slow, float dt);

struct Offer { std::array<uint8_t, 3> perks{}; };

struct Fighter {
    bool active{false}, alive{false}, human{false};
    std::string name;
    uint8_t character{0}, color{0};
    Body body;
    Vector2 aim{};
    float hp{100}, shield{50}, shieldQuiet{0}, shieldBroken{0};
    bool shieldUp{false};
    std::array<int8_t, 2> weapons{0, -1};
    std::array<int16_t, 2> ammo{0, 0};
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
    uint16_t hitMask{0};
    bool crit{false}, returning{false}, stuck{false}, fragment{false}, drone{false};
};

struct Chest { Vector2 pos{}; Rarity rarity{Rarity::Common}; bool open{false}; float openTime{0}; };

struct Drop {
    uint16_t id{0};
    int8_t weapon{-1};  // -1 = healing orb
    int16_t ammo{0};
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

enum class EventType : uint8_t {
    ShotSpawn, ShotEnd, Blast, Hit, Block, Kill, ChestOpen, Pickup, PerkTaken, ComboUnlocked,
    Impulse, Chain, Body, ShieldBreak, Heal, Revive, Reload, ZonePhase, Spikes, Respawn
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
    int totalFighters{kMaxFighters};
};

struct PlayerEntry { std::string name; uint8_t character{0}, color{0}; bool active{false}; };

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
    bool ReturnsAllowed() const { return zone.phase < 3 && !over; }
    int NearestEnemy(Vector2 from, int self, float range, bool needSight, uint16_t ignore = 0) const;
    bool Sees(Vector2 a, Vector2 b) const;
    void SetStats(int slot);

    MatchConfig config;
    Theme theme{Theme::Colosseum};
    world::Map map;
    NavGraph nav;
    std::array<Fighter, kMaxFighters> fighters{};
    std::vector<Shot> shots;
    std::vector<Chest> chests;
    std::vector<Drop> drops;
    Zone zone;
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
    void DropWeapon(Vector2 at, int weapon, int ammo);
    void MakeOffer(int slot, int quality);
    void Choose(int slot, int index);
    void Respawn(int slot);
    void Die(int slot, int killer, int weapon);
    void StepZone(float dt);
    void StepDrops(float dt);
    int RollWeapon(Rarity chest, int luck);
    void Push(int slot, Vector2 impulse);
    void Emit(EventType type, int a, int b, Vector2 pos, Vector2 vel = {}, float value = 0, int c = 0, uint16_t id = 0) {
        events.push_back({type, static_cast<uint8_t>(a), static_cast<uint8_t>(b), static_cast<uint8_t>(c), id, pos, vel, value});
    }
    int MagSize(const Fighter& f, int weapon) const;

    bool replica_{false}, retiring_{false};
    uint16_t nextId_{1};
    std::unique_ptr<class BotBrain> brain_;
};

// Decides the input of every bot.
class BotBrain {
public:
    void Reset();
    FighterInput Think(Match& m, int slot, float dt);
private:
    struct State {
        std::vector<int> route;
        int goalNode{-1}, fromNode{-1}, toNode{-1};
        NavGraph::Move move{NavGraph::Move::Walk};
        float replan{0}, react{0}, wobbleT{0}, stuck{0}, linkTime{0}, shieldT{0}, jumpRelease{0}, strafeT{0};
        int target{-1}, strafe{1};
        Vector2 wobble{}, lastPos{};
        FighterInput in{};
    };
    std::array<State, kMaxFighters> states_{};
};

}  // namespace ac::royale
