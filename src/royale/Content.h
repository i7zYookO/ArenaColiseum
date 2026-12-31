#pragma once
// Data for the Coliseo mode: weapons, stackable perks and the combos they unlock.
#include "raylib.h"
#include <array>
#include <cstdint>
#include <string>

namespace ac::royale {

inline constexpr int kCharacterCount = 16;
inline constexpr int kColorCount = 8;

// Everybody shares one body. The clothes are parts of the sets (0 to 15), the
// plain ones (kBasePart) or drawn by the player (kOwnPart). They never help.
inline constexpr int kBasePart = kCharacterCount, kFirstCreatureLook = kBasePart + 1, kOwnPart = 255, kSkinCount = 9;
inline constexpr int kSpriteW = 14, kSpriteH = 13, kHeadRows = 9;  // then the chest; two more letters colour the leg and the boot
inline constexpr int kSpriteLetters = kSpriteW * kSpriteH + 2;
struct Outfit {
    uint8_t head{kBasePart}, chest{kBasePart}, legs{kBasePart}, skin{0};
    std::string sprite;
    static Outfit Set(int id) { const uint8_t i = static_cast<uint8_t>(id); return {i, i, i, 0, {}}; }
    bool operator==(const Outfit& o) const { return head == o.head && chest == o.chest && legs == o.legs && skin == o.skin && sprite == o.sprite; }
    bool operator!=(const Outfit& o) const { return !(*this == o); }
};
extern const char* const kSpriteInks;  // letters a drawing may use, '.' first
Outfit CleanOutfit(Outfit o);          // fixes whatever comes from a file or the network

enum class Rarity : uint8_t { Common, Uncommon, Rare, Epic, Legendary };
enum class WeaponClass : uint8_t { Pistol, Smg, Rifle, Shotgun, Precision, Heavy, Explosive, Exotic };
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
    float homing;      // turn rate, radians/s
    uint32_t flags;
    uint8_t art;       // silhouette used by the renderer
    Color main, accent;
};

inline constexpr int kWeaponCount = 50;
const WeaponDef& Weapon(int id);

enum Perk : uint8_t {
    P_FireRate, P_Damage, P_Range, P_Bounce, P_Pierce, P_Multishot, P_Mag, P_Reload, P_BigShots, P_Crit,
    P_CritDamage, P_Homing, P_Explosive, P_Knock, P_Accuracy,
    P_Fire, P_Ice, P_Shock, P_Poison, P_Element, P_Chain,
    P_ShieldCap, P_ShieldSize, P_ShieldRegen, P_Mirror, P_ShieldSpikes,
    P_Jump, P_JumpHeight, P_Speed, P_DashCooldown, P_DashCharge, P_DashGhost, P_DashFire, P_Glide, P_Stomp,
    P_Health, P_Regen, P_Vampire, P_Armor, P_Thorns, P_Revive, P_KillHeal, P_Adrenaline,
    P_Luck, P_Looter, P_Drone, P_Fury, P_LastBullet, P_Beam, P_Dig,
    P_COUNT
};

enum class PerkGroup : uint8_t { Attack, Element, Shield, Mobility, Survival, Utility };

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
    C_COUNT
};

struct ComboDef {
    const char* name;
    const char* effect;
    Perk a, b;
    uint8_t needA, needB;
};
const ComboDef& ComboInfo(int id);

using PerkStacks = std::array<uint8_t, P_COUNT>;

// Everything the simulation needs, derived from the stacks. Recomputed only when a perk changes.
struct Stats {
    float damage{1}, fireRate{1}, reload{1}, mag{1}, range{1}, size{1}, spread{1}, knock{1};
    int bounces{0}, pierce{0}, extraShots{0};
    float critChance{0.04f}, critDamage{1.8f};
    float homing{0}, explosiveChance{0};
    float fire{0}, ice{0}, shock{0}, poison{0}, elementPower{1};
    int chain{2};
    float shieldMax{50}, shieldSize{1}, shieldRegen{1}, mirror{0}, shieldSpikes{0};
    int jumps{1};
    float jump{1}, speed{1}, dashCooldown{1};
    int dashCharges{0};  // nobody starts with the dash
    bool dashGhost{false}, dashFire{false}, glide{false};
    float stomp{0};
    float maxHp{150}, regen{0}, vampire{0}, taken{1}, thorns{0}, killHeal{0};
    int revives{0};
    bool adrenaline{false}, looter{false}, lastBullet{false};
    int luck{0}, drones{0};
    float fury{0};
    int beam{0};             // a laser every this many shots, 0 = never
    bool dig{false};
    // World around the fighter, filled by the match while an event lasts.
    float gravity{1}, lavaY{1e9f}, waveX{0}, waveTop{1e9f};
    int waveDir{0};
    Vector2 carry{};         // speed that wind and water force on the body
    float carryRate{0};      // how strongly, 0 = nothing
    uint32_t combos{0};
    bool Has(Combo c) const { return (combos >> c) & 1u; }
};
Stats ComputeStats(const PerkStacks& stacks);

const char* RarityName(Rarity r);
Color RarityColor(Rarity r);
const char* WeaponClassName(WeaponClass c);
const char* PerkGroupName(PerkGroup g);
Color PerkGroupColor(PerkGroup g);

}  // namespace ac::royale
