#pragma once

#include "raylib.h"

#include "game/Balance.h"
#include "world/Map.h"

#include <vector>
#include <functional>

namespace ac::ent {

struct Projectile {
    Vector2 pos{};
    Vector2 vel{};
    float radius{};
    int damage{};
    bool fromPlayer{};
    int ownerSlot{-1}; // -1 bot, 0 host/offline, 1..3 clients
    float life{};
};

struct Actor {
    Vector2 pos{};
    Vector2 vel{};
    Vector2 size{12, 14};
    int hp{};
    float shootCd{};
    bool onGround{};
    bool alive{true};
    float hitT{};
    float navTimer{0}, stuckTimer{0};
    Vector2 navTarget{}, previousNavPos{};
    bool hasNavTarget{false};
};

struct Particle {
    Vector2 pos{};
    Vector2 vel{};
    float life{};
    float size{};
    Color color{};
};

struct Pickup {
    Vector2 pos{};
    float radius{6.0f};
    int hpAmount{20};
    bool active{true};
    float floatT{};
};

// Phase 3: Grenade for Launcher weapon
struct Grenade {
    int ownerSlot{0};
    Vector2 pos{};
    Vector2 vel{};
    float radius{3.0f};
    int damage{};
    float life{4.0f};
    bool active{true};
};

struct Explosion {
    int ownerSlot{0};
    int damage{60};
    bool damageApplied{false};
    Vector2 pos{};
    float radius{};
    float life{};
    float maxLife{};
    bool active{true};
};

Rectangle GetActorHitbox(const Actor& a);

void SpawnBots(std::vector<Actor>& bots, const world::Map& map, const game::DifficultyParams& p);
void Shoot(std::vector<Projectile>& projectiles, Vector2 origin, Vector2 dir, float speed, int damage, bool fromPlayer, int ownerSlot = 0);
bool ProjectileHitsActor(const Projectile& p, const Actor& a);

void SpawnBurst(std::vector<Particle>& particles, Vector2 at, Color c, int count, float speedMin, float speedMax);
void UpdateParticles(std::vector<Particle>& particles, float dt);
void DrawParticles(const std::vector<Particle>& particles);

void BotAI(const world::Map& m, Actor& bot, const Actor& player, const game::DifficultyParams& p, float dt);

// Phase 3: Grenade functions
void ShootGrenade(std::vector<Grenade>& grenades, Vector2 origin, Vector2 dir, float speed, int damage, int ownerSlot = 0);
void UpdateGrenades(const world::Map& m, std::vector<Grenade>& grenades, std::vector<Explosion>& explosions,
                    std::vector<Particle>& particles, float dt,
                    const std::function<bool(const Grenade&)>& hitsActor = {});
void UpdateExplosions(std::vector<Explosion>& explosions, std::vector<Actor>& bots, Actor& player,
                      std::vector<Particle>& particles, std::vector<Pickup>& pickups, float dt);
void DrawGrenadeTrajectory(const world::Map& m, Vector2 origin, Vector2 vel, float gravity);

// Phase 4: Endless spawning
void SpawnEndlessBot(std::vector<Actor>& bots, const world::Map& map, float cameraRightX,
                     const game::DifficultyParams& p);

}  // namespace ac::ent
