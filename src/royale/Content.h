#pragma once
// Data for the Coliseo mode: weapons, stackable perks and the combos they unlock.
#include "raylib.h"
#include <array>
#include <cstdint>
#include <string>

namespace ac::royale {

inline constexpr int kCharacterCount = 16;
inline constexpr int kColorCount = 8;

// Everybody shares one body. The clothes are parts of the sets (0 to 15 and
// 17 to 66), the plain ones (kBasePart) or drawn by the player (kOwnPart). They never help.
inline constexpr int kBasePart = kCharacterCount, kPartCount = kBasePart + 51, kFirstCreatureLook = 100, kOwnPart = 255, kSkinCount = 9;
inline constexpr int kBackCount = 17, kTrailCount = 27;  // 0 is nothing
inline constexpr int kSpriteW = 14, kSpriteH = 13, kHeadRows = 9;  // then the chest; two more letters colour the leg and the boot
inline constexpr int kSpriteLetters = kSpriteW * kSpriteH + 2;
struct Outfit {
    uint8_t head{kBasePart}, chest{kBasePart}, legs{kBasePart}, skin{0};
    uint8_t back{0}, trail{0};  // 0: nothing
    std::string sprite;
    static Outfit Set(int id) { const uint8_t i = static_cast<uint8_t>(id); return {i, i, i, 0, 0, 0, {}}; }
    bool operator==(const Outfit& o) const { return head == o.head && chest == o.chest && legs == o.legs && skin == o.skin && back == o.back && trail == o.trail && sprite == o.sprite; }
    bool operator!=(const Outfit& o) const { return !(*this == o); }
};
extern const char* const kSpriteInks;  // letters a drawing may use, '.' first
Outfit CleanOutfit(Outfit o);          // fixes whatever comes from a file or the network

inline constexpr float kBaseHp = 200, kBaseShield = 250;

enum class Rarity : uint8_t { Common, Uncommon, Rare, Epic, Legendary };
enum class WeaponClass : uint8_t { Pistol, Smg, Rifle, MachineGun, Shotgun, Precision, Heavy, Explosive, Grenade, Thrown, Energy, Exotic, Count };
enum class Element : uint8_t { None, Fire, Ice, Shock, Poison };

enum WeaponFlag : uint32_t {
    WF_Boomerang = 1u << 0,  // returns to its owner and hits again
    WF_Split     = 1u << 1,  // breaks into fragments when it ends
    WF_Mine      = 1u << 2,  // sticks to terrain and waits for a target
    WF_Wave      = 1u << 3,  // weaves up and down
    WF_Grow      = 1u << 4,  // gets bigger and stronger with distance
    WF_Accel     = 1u << 5,  // starts slow and accelerates
    WF_Kick      = 1u << 6,  // recoil pushes the shooter (air mobility)
    WF_Pull      = 1u << 7,  // drags targets instead of pushing them
    WF_Leech     = 1u << 8,  // heals the shooter
    WF_Dig       = 1u << 9,  // breaks the blocks of the arena
    WF_Spiral    = 1u << 10, // turns around its own line
    WF_Rain      = 1u << 11, // falls from above the place it was aimed at
    WF_Chain     = 1u << 12, // jumps to another enemy after a hit
    WF_Teleport  = 1u << 13, // takes its owner to where it ends
    WF_Hook      = 1u << 14, // pulls its owner to where it ends
    WF_Ghost     = 1u << 15, // terrain does not stop it
    WF_Orbit     = 1u << 16, // circles its owner before leaving
    WF_Trail     = 1u << 17, // drops embers on its way
    WF_Random    = 1u << 18, // a different element every time
    WF_Execute   = 1u << 19, // much stronger against the badly hurt
    WF_Breaker   = 1u << 20, // three times the damage to shields
    WF_Stick     = 1u << 21, // sticks to people and terrain, then explodes
    WF_Fuse      = 1u << 22, // rolls until its time is over
    WF_Puddle    = 1u << 23, // lies on the ground hurting whoever steps on it
    WF_Vortex    = 1u << 24, // pulls and hurts everybody around while it flies
    WF_Beam      = 1u << 25, // a ray that arrives at once
    WF_Flak      = 1u << 26, // explodes next to an enemy, no need to touch
};

struct WeaponDef {
    const char* name;
    const char* blurb;
    WeaponClass cls;
    Rarity rarity;
    float damage;      // per pellet
    float cooldown;    // seconds between trigger pulls
    float speed;       // px/s
    int pellets;
    float spread;      // radians, half angle
    int mag;
    float reload;
    float radius;      // projectile size
    float life;        // seconds; together with speed this is the range
    float gravity;
    int bounces;
    int pierce;
    float knock;
    float blast;       // explosion radius, 0 = none
    int burst;         // shots per trigger pull
    Element element;
    float elementChance;
    float homing;      // turn rate, radians/s; only the legendary ones have it
    uint32_t flags;
    uint8_t art;       // silhouette used by the renderer
    Color main, accent;
};

inline constexpr int kWeaponCount = 150;
// Projectiles that powers, extras and creatures use; nobody carries them.
enum ShotKind : int {
    W_Shard = kWeaponCount, W_Missile, W_Meteor, W_Mine, W_Ember, W_Toxic, W_Frag, W_IceBomb, W_Molotov, W_Sticky, W_Gas, W_Pearl,
    W_Bone, W_Feather, W_Snowball, W_Bubble, W_Ball, W_Bat, W_Crescent, W_Skull, W_Cannon, W_Sting, W_Flame, W_Light, W_Ink, W_Web,
    W_Slime, W_Moon, W_Hook, kShotKinds
};
const WeaponDef& Weapon(int id);
const std::array<uint8_t, kWeaponCount>& WeaponOrder();  // by type and rarity
float WeaponDps(const WeaponDef& w);  // damage per second counting reloads

enum Perk : uint8_t {
    P_FireRate, P_Damage, P_Range, P_Bounce, P_Pierce, P_Multishot, P_Mag, P_Reload, P_BigShots, P_Crit,
    P_CritDamage, P_LaserSight, P_Explosive, P_Knock, P_Accuracy,
    P_Fire, P_Ice, P_Shock, P_Poison, P_Element, P_Chain,
    P_ShieldCap, P_ShieldSize, P_ShieldRegen, P_Mirror, P_ShieldSpikes,
    P_Jump, P_JumpHeight, P_Speed, P_DashCooldown, P_DashCharge, P_DashGhost, P_DashFire, P_Glide, P_Stomp,
    P_Health, P_Regen, P_Vampire, P_Armor, P_Thorns, P_Revive, P_KillHeal, P_Adrenaline,
    P_Luck, P_Looter, P_Drone, P_Fury, P_LastBullet, P_Beam, P_Dig,
    // Attack
    P_ShotSpeed, P_Sniper, P_Brawler, P_Airborne, P_Still, P_Runner, P_FirstShot, P_Execute, P_BossHunter, P_FreeShot,
    P_Breaker, P_Barrage, P_MissileShot, P_BackShot, P_GhostShot, P_Return, P_ChainShot, P_Grow, P_Split, P_HeavyBore,
    P_LightBore, P_Needle, P_Glass, P_CritBlast, P_Streak, P_ReloadBlast, P_DoubleShot,
    // Element
    P_FireAura, P_IceAura, P_Storm, P_PoisonCloud, P_FireKill, P_IceKill, P_ShockKill, P_RandomElement, P_Opportunist, P_FireJump,
    P_IceShield, P_FireShield, P_Antidote, P_LongEffects, P_Meteor,
    // Shield
    P_ShieldBurst, P_PlanB, P_ShieldKill, P_ShieldRun, P_Counter, P_BloodShield, P_QuickShield, P_Tower, P_FullShield, P_ShieldTough,
    P_Emergency, P_BlockRing,
    // Mobility
    P_DashLong, P_DashBlast, P_DashReload, P_DashHeal, P_DashMine, P_DashKill, P_Feather, P_Climb, P_TripleJump, P_LandBlast,
    P_HurtSpeed, P_LowHpSpeed, P_Roller, P_Rocket, P_Slip,
    // Survival
    P_HpKill, P_BandAid, P_LowRegen, P_QuietRegen, P_Muscle, P_Tank, P_Dodge, P_BombVest, P_ThornBurst, P_HitHeal,
    P_Feast, P_SevenLives, P_Suit, P_HurtRage,
    // Utility
    P_View, P_FarView, P_Magnet, P_ItemPower, P_ItemSlot, P_ItemKill, P_AmmoKill, P_AmmoTime, P_ChestPerk, P_ChestItem,
    P_DroneMissile, P_Orbital, P_MineDropper, P_Allround, P_Gambler, P_LastStand, P_Radar,
    P_COUNT
};

enum class PerkGroup : uint8_t { Attack, Element, Shield, Mobility, Survival, Utility, Count };

struct PerkDef {
    const char* name;
    const char* effect;
    PerkGroup group;
    Rarity rarity;
    uint8_t maxStacks;
};
const PerkDef& PerkInfo(int id);
// Ways to list the perks: by kind (as they are declared), by name or by rarity.
enum class PerkSort : uint8_t { Kind, Name, Rarity };
const std::array<uint8_t, P_COUNT>& PerkOrder(PerkSort sort);

enum Combo : uint8_t {
    C_Pinball, C_LeadStorm, C_Bombardier, C_ThermalShock, C_Superconductor, C_Plague, C_NightVampire,
    C_Fortress, C_InfiniteMirror, C_Comet, C_Kangaroo, C_Meteor, C_Berserker, C_Marksman, C_Swarm,
    C_SpikeWall, C_Immortal, C_Inferno,
    C_HeadHunter, C_PerfectStorm, C_Avalanche, C_Volcano, C_Bastion, C_Lightning, C_TitanBody, C_HumanGun, C_CrystalGiant,
    C_Arsenal, C_DroneEye, C_EndlessCarom,
    C_COUNT
};
static_assert(C_COUNT <= 32, "the combos travel in 32 bits");

struct ComboDef {
    const char* name;
    const char* effect;
    Perk a, b;
    uint8_t needA, needB;
};
const ComboDef& ComboInfo(int id);

using PerkStacks = std::array<uint8_t, P_COUNT>;

// What many powers do: when something happens, something else follows.
enum class When : uint8_t { Shot, Hit, Crit, Kill, Hurt, Block, ShieldBreak, Dash, AirJump, Land, Reload, LowHp, Timer };
enum class Act : uint8_t {
    Ring, Missile, Back, Blast, Burn, Freeze, Bolt, Embers, Toxic, Meteor, Heal, HealPart, Shield, Untouchable, Speed, Rage, Ammo, Reserve,
    Mine, Dashes, Item, Orbit, FreezeThem, BurnThem
};
struct Reaction {
    Perk perk;
    When when;
    float every;   // Shot: how many shots; Timer: seconds; the others: chance
    Act act;
    float power;   // damage, seconds or amount, for one stack
    float rest;    // seconds before it can happen again
};
inline constexpr int kReactions = 39;
extern const std::array<Reaction, kReactions> kReactionTable;

// The things for the three extra pockets.
enum Item : uint8_t {
    I_None, I_Bandage, I_Medkit, I_Battery, I_Frag, I_IceBomb, I_Molotov, I_Sticky, I_Gas, I_Spring, I_Pearl, I_Adrenaline, I_Bubble,
    I_Drones, I_Flare, I_Scope, I_Hook, I_COUNT
};
enum class ItemGroup : uint8_t { Healing, Grenade, Mobility, Support, Count };
struct ItemDef { const char* name; const char* effect; ItemGroup group; Rarity rarity; int shot; Color main; };
const ItemDef& ItemInfo(int id);
const char* ItemGroupName(ItemGroup g);
inline constexpr int kPockets = 3, kPocketStack = 3;

// Everything the simulation needs, derived from the stacks. Recomputed only when a perk changes.
struct Stats {
    float damage{1}, fireRate{1}, reload{1}, mag{1}, range{1}, size{1}, spread{1}, knock{1};
    int bounces{0}, pierce{0}, extraShots{0};
    float critChance{0.04f}, critDamage{1.8f};
    float explosiveChance{0};
    float fire{0}, ice{0}, shock{0}, poison{0}, elementPower{1};
    int chain{2};
    float shieldMax{kBaseShield}, shieldSize{1.5f}, shieldRegen{1}, mirror{0}, shieldSpikes{0};
    int jumps{1};
    float jump{1}, speed{1}, dashCooldown{1};
    int dashCharges{1};  // everybody has one, slow to come back
    bool dashGhost{false}, dashFire{false}, glide{false};
    float stomp{0};
    float maxHp{kBaseHp}, regen{0}, vampire{0}, taken{1}, thorns{0}, killHeal{0};
    int revives{0};
    bool adrenaline{false}, looter{false}, lastBullet{false};
    int luck{0}, drones{0};
    float fury{0};
    int beam{0};             // a laser every this many shots, 0 = never
    bool dig{false};
    float shotSpeed{1}, farDamage{0}, nearDamage{0}, airDamage{0}, stillDamage{0}, runDamage{0}, firstShot{0}, execute{0}, bossDamage{0};
    float freeShot{0}, breaker{0}, chainShot{0}, split{0}, doubleShot{0}, streak{0}, randomElement{0}, opportunist{0};
    bool ghostShot{false}, returning{false}, growing{false};
    float effectTaken{1}, effectTime{1};
    float shieldRun{1}, bloodShield{0}, shieldPause{1}, fullShield{0}, blockCost{1};
    float dashLength{1}, fall{1}, climb{1}, lowSpeed{0}, push{1}, airJump{1};
    float hpKill{0}, healing{1}, lowRegen{0}, quietRegen{0}, muscle{0}, dodge{0}, blastTaken{1}, worldTaken{1};
    bool sevenLives{false};
    float view{1}, magnet{1}, itemPower{1}, chestPerk{0}, lastStand{0};
    int pocket{kPocketStack};
    bool chestItem{false}, radar{false};
    // World around the fighter, filled by the match while an event lasts.
    float grip{1};           // floor made of ice
    bool springy{false};     // the floor throws everybody up again
    float gravity{1}, lavaY{1e9f}, waveX{0}, waveTop{1e9f};
    int waveDir{0};
    Vector2 carry{};         // speed that wind and water force on the body
    float carryRate{0};      // how strongly, 0 = nothing
    uint32_t combos{0};
    bool Has(Combo c) const { return (combos >> c) & 1u; }
};
Stats ComputeStats(const PerkStacks& stacks);
float WeaponRange(const WeaponDef& w);  // px

const char* RarityName(Rarity r);
Color RarityColor(Rarity r);
const char* WeaponClassName(WeaponClass c);
const char* WeaponClassPlural(WeaponClass c);
const char* PerkGroupName(PerkGroup g);
Color PerkGroupColor(PerkGroup g);

}  // namespace ac::royale
