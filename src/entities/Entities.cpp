#include "entities/Entities.h"
#include "raylib.h"
#include "raymath.h"
#include "core/Config.h"
#include "core/MathUtil.h"
#include "world/Collision.h"

#include <algorithm>
#include <cmath>

namespace ac::ent {

Rectangle GetActorHitbox(const Actor& a) { return Rectangle{a.pos.x, a.pos.y, a.size.x, a.size.y}; }

void SpawnBots(std::vector<Actor>& bots, const world::Map& map, const game::DifficultyParams& p) {
    bots.clear();
    for (int i = 0; i < p.botCount; i++) {
        const Vector2 spawn = map.botSpawns[i % map.botSpawns.size()];
        Actor b;
        b.pos = spawn;
        b.vel = Vector2{0, 0};
        b.size = Vector2{12, 14};
        b.hp = p.botHp;
        b.shootCd = static_cast<float>(i) * 0.2f;
        b.onGround = false;
        b.alive = true;
        bots.push_back(b);
    }
}

void Shoot(std::vector<Projectile>& projectiles, Vector2 origin, Vector2 dir, float speed, int damage, bool fromPlayer, int ownerSlot) {
    if (Vector2LengthSqr(dir) < 0.0001f) return;
    dir = Vector2Normalize(dir);

    Projectile p;
    p.pos = origin;
    p.vel = Vector2Scale(dir, speed);
    p.radius = 2.0f;
    p.damage = damage;
    p.fromPlayer = fromPlayer;
    p.ownerSlot = fromPlayer ? ownerSlot : -1;
    p.life = 2.25f;
    projectiles.push_back(p);
}

bool ProjectileHitsActor(const Projectile& p, const Actor& a) {
    if (!a.alive) return false;
    return CheckCollisionCircleRec(p.pos, p.radius, GetActorHitbox(a));
}

void SpawnBurst(std::vector<Particle>& particles, Vector2 at, Color c, int count, float speedMin, float speedMax) {
    for (int i = 0; i < count; i++) {
        const float a = static_cast<float>(GetRandomValue(0, 359)) * (PI / 180.0f);
        const float sp = static_cast<float>(GetRandomValue(static_cast<int>(speedMin * 1000), static_cast<int>(speedMax * 1000))) / 1000.0f;
        Particle p;
        p.pos = at;
        p.vel = Vector2{std::cos(a) * sp, std::sin(a) * sp};
        p.life = static_cast<float>(GetRandomValue(250, 650)) / 1000.0f;
        p.size = static_cast<float>(GetRandomValue(1, 3));
        p.color = c;
        particles.push_back(p);
    }
}

void UpdateParticles(std::vector<Particle>& particles, float dt) {
    for (auto& p : particles) {
        p.life -= dt;
        if (p.life <= 0.0f) continue;
        p.pos = Vector2Add(p.pos, Vector2Scale(p.vel, dt));
        p.vel = Vector2Scale(p.vel, std::exp(-5.0f * dt));
    }
    particles.erase(std::remove_if(particles.begin(), particles.end(), [](const Particle& p) { return p.life <= 0.0f; }), particles.end());
}

void DrawParticles(const std::vector<Particle>& particles) {
    for (const auto& p : particles) {
        const float t = ac::math::Saturate(p.life / 0.65f);
        Color c = p.color;
        c.a = static_cast<unsigned char>(static_cast<float>(c.a) * ac::math::EaseOutCubic(t));
        DrawRectangleV(Vector2{std::floor(p.pos.x), std::floor(p.pos.y)}, Vector2{p.size, p.size}, c);
    }
}

// Phase 4: Improved AI with cliff detection and gap jumping
void BotAI(const world::Map& m, Actor& bot, const Actor& player, const game::DifficultyParams& p, float dt) {
    if (!bot.alive) return;

    bot.navTimer -= dt;
    if (bot.navTimer <= 0) {
        bot.navTimer=0.25f; bot.hasNavTarget=false;
        if (Vector2Distance(bot.pos,bot.previousNavPos)<2) bot.stuckTimer+=0.25f; else bot.stuckTimer=0;
        bot.previousNavPos=bot.pos;
        // Search reachable landing surfaces, not just walls directly in front.
        if (player.pos.y < bot.pos.y-20 || bot.stuckTimer>0.75f) {
            float best=1e30f;
            int bx=(int)(bot.pos.x/ac::cfg::TILE), feet=(int)((bot.pos.y+bot.size.y)/ac::cfg::TILE);
            for(int y=std::max(1,feet-3);y<=feet;++y) for(int x=std::max(0,bx-4);x<=bx+4;++x) {
                if (!(world::IsSolid(m,x,y)||world::IsPlatform(m,x,y)) || world::IsSolid(m,x,y-1) || world::IsSolid(m,x,y-2)) continue;
                Vector2 landing{(float)x*ac::cfg::TILE+2,(float)y*ac::cfg::TILE-bot.size.y};
                if (landing.y>=bot.pos.y-8 || std::abs(landing.x-bot.pos.x)>64) continue;
                float cost=std::abs(landing.x-player.pos.x)+1.5f*std::abs(landing.y-player.pos.y)+0.2f*std::abs(landing.x-bot.pos.x);
                if (cost<best) { best=cost; bot.navTarget=landing; bot.hasNavTarget=true; }
            }
        }
    }
    Vector2 target=bot.hasNavTarget?bot.navTarget:player.pos;
    const float dx=target.x-bot.pos.x, dy=target.y-bot.pos.y;
    float wish=0;
    float range=bot.hasNavTarget?4.0f:85.0f;
    if (std::abs(dx)>range) wish=dx>0?1.0f:-1.0f;
    else if (!bot.hasNavTarget && std::abs(dx)<45 && std::abs(dy)<24) wish=dx>0?-1.0f:1.0f;

    const float maxSpeed = 74.0f;
    const float gravity = 780.0f;
    const float fallMult = 1.40f;
    const float jumpVel = -305.0f;

    const float accelGround = 24.0f;
    const float accelAir = 10.0f;
    const float brakeGround = 28.0f;
    const float brakeAir = 12.0f;

    const float lambdaAccel = bot.onGround ? accelGround : accelAir;
    const float lambdaBrake = bot.onGround ? brakeGround : brakeAir;

    const float desired = wish * maxSpeed;
    const bool hasInput = std::abs(wish) > 0.01f;
    bot.vel.x = hasInput ? ac::math::Damp(bot.vel.x, desired, lambdaAccel, dt) : ac::math::Damp(bot.vel.x, 0.0f, lambdaBrake, dt);

    const float g = bot.vel.y >= 0.0f ? gravity * fallMult : gravity;
    bot.vel.y += g * dt;
    bot.vel.y = std::min(bot.vel.y, 520.0f);

    const float frontX = bot.pos.x + (wish > 0 ? bot.size.x + 2.0f : -2.0f);
    const float footY = bot.pos.y + bot.size.y - 2.0f;
    const int tx = static_cast<int>(std::floor(frontX / ac::cfg::TILE));
    const int ty = static_cast<int>(std::floor(footY / ac::cfg::TILE));

    const bool obstacle = world::IsSolid(m, tx, ty) || world::IsSolid(m, tx, ty - 1);
    const bool hasGround = world::IsWalkableFeet(m, bot.pos, bot.size);

    // Cliff detection: check if there's ground ahead (2 tiles forward, 1-3 tiles down)
    const int lookAheadX = tx + (wish > 0 ? 1 : -1);
    const int feetTileY = static_cast<int>(std::floor((bot.pos.y + bot.size.y) / ac::cfg::TILE));
    bool cliffAhead = true;
    for (int checkY = feetTileY; checkY <= feetTileY + 3 && checkY < world::MapHeight(m); checkY++) {
        if ((world::IsSolid(m, lookAheadX, checkY) || world::IsPlatform(m, lookAheadX, checkY))) { cliffAhead = false; break; }
    }

    // Gap detection: check if there's ground after a gap (up to 4 tiles wide)
    bool canJumpGap = false;
    if (cliffAhead && bot.onGround) {
        for (int gapW = 1; gapW <= 4; gapW++) {
            const int farX = lookAheadX + (wish > 0 ? gapW : -gapW);
            for (int checkY = feetTileY - 1; checkY <= feetTileY + 1; checkY++) {
                if ((world::IsSolid(m, farX, checkY) || world::IsPlatform(m, farX, checkY))) { canJumpGap = true; break; }
            }
            if (canJumpGap) break;
        }
    }

    // Platform pursuit: if player is above, look for climbable geometry
    bool shouldJumpForPlatform = false;
    if (bot.onGround && dy < -8) {
        // Player is above - check if there's a wall/block to climb
        if (obstacle || bot.hasNavTarget) shouldJumpForPlatform = true;
    }

    if (bot.onGround && hasGround && obstacle) {
        bot.vel.y = jumpVel;
    } else if (bot.onGround && canJumpGap) {
        bot.vel.y = jumpVel;
    } else if (bot.onGround && shouldJumpForPlatform) {
        bot.vel.y = jumpVel;
    } else if (bot.onGround && cliffAhead && hasInput) {
        // Stop at cliff edge if can't jump the gap
        bot.vel.x = 0;
    } else if (bot.onGround && GetRandomValue(0, 1800) == 0) {
        bot.vel.y = jumpVel;
    }

    float remaining=dt; bool grounded=false;
    bool drop=player.pos.y>bot.pos.y+40 && world::IsPlatform(m,(int)((bot.pos.x+6)/ac::cfg::TILE),feetTileY);
    if(drop) bot.pos.y+=2;
    while(remaining>0) {
        float h=std::min(remaining,1.0f/120); bool g=false;
        world::MoveAndCollide(m,bot.pos,bot.vel,bot.size,g,h,drop); grounded|=g; remaining-=h;
    }
    bot.onGround=grounded;
    world::ClampToMap(m, bot.pos);

    (void)p;
}

// Phase 3: Grenade functions
void ShootGrenade(std::vector<Grenade>& grenades, Vector2 origin, Vector2 dir, float speed, int damage, int ownerSlot) {
    if (Vector2LengthSqr(dir) < 0.0001f) return;
    dir = Vector2Normalize(dir);

    Grenade g;
    g.pos = origin;
    g.vel = Vector2Scale(dir, speed);
    g.radius = 3.0f;
    g.damage = damage;
    g.ownerSlot = ownerSlot;
    g.life = 4.0f;
    g.active = true;
    grenades.push_back(g);
}

void UpdateGrenades(const world::Map& m, std::vector<Grenade>& grenades, std::vector<Explosion>& explosions,
                    std::vector<Particle>& particles, float dt, const std::function<bool(const Grenade&)>& hitsActor) {
    const float grenadeGravity = 420.0f;

    for (auto& g : grenades) {
        if (!g.active) continue;
        g.life -= dt;


        // Apply gravity
        g.vel.y += grenadeGravity * dt;

        bool impact = g.life <= 0;
        int steps=std::max(1,(int)std::ceil(Vector2Length(g.vel)*dt));
        Vector2 step=Vector2Scale(g.vel,dt/steps);
        for(int n=0;n<steps && !impact;++n) {
            g.pos=Vector2Add(g.pos,step);
            impact=world::CircleHitsSolid(m,g.pos,g.radius) || (hitsActor && hitsActor(g));
        }
        if (impact) {
            // Explode
            Explosion ex;
            ex.pos = g.pos;
            ex.ownerSlot = g.ownerSlot;
            ex.damage = g.damage;
            ex.radius = 0.0f;
            ex.life = 0.35f;
            ex.maxLife = 0.35f;
            ex.active = true;
            explosions.push_back(ex);

            SpawnBurst(particles, g.pos, Color{255, 160, 60, 255}, 24, 40.0f, 160.0f);
            SpawnBurst(particles, g.pos, Color{255, 220, 80, 255}, 12, 20.0f, 100.0f);

            g.active = false;
        }
    }
    grenades.erase(std::remove_if(grenades.begin(), grenades.end(), [](const Grenade& g) { return !g.active; }), grenades.end());
}

void UpdateExplosions(std::vector<Explosion>& explosions, std::vector<Actor>& bots, Actor& player,
                      std::vector<Particle>& particles, std::vector<Pickup>& pickups, float dt) {
    const float maxExpRadius = 72.0f;       // was 48 — much bigger blast radius
    const float knockbackForce = 520.0f;    // was 380 — stronger push


    for (auto& ex : explosions) {
        if (!ex.active) continue;
        ex.life -= dt;
        if (ex.life <= 0.0f) { ex.active = false; continue; }

        // Expand radius
        const float t = 1.0f - (ex.life / ex.maxLife);
        ex.radius = maxExpRadius * ac::math::EaseOutCubic(t);

        // Only apply effects on first frame (when t is small)
        if (!ex.damageApplied) {
            ex.damageApplied = true;
            // Damage bots in radius + knockback
            for (auto& b : bots) {
                if (!b.alive) continue;
                Vector2 bc = {b.pos.x + b.size.x * 0.5f, b.pos.y + b.size.y * 0.5f};
                Vector2 diff = Vector2Subtract(bc, ex.pos);
                float dist = Vector2Length(diff);
                if (dist < maxExpRadius) {
                    b.hp -= ex.damage;
                    if (b.hp <= 0) {
                        b.alive = false;
                        if(GetRandomValue(1, 100) <= 20) {
                            pickups.push_back({b.pos, 6.0f, 20, true, 0.0f});
                        }
                    }
                    b.hitT = 0.16f;
                    // Knockback
                    Vector2 kb = dist > 0.001f ? Vector2Normalize(diff) : Vector2{0, -1};
                    float factor = std::pow(1.0f - (dist / maxExpRadius), 0.6f);  // softer falloff
                    b.vel = Vector2Add(b.vel, Vector2Scale(kb, knockbackForce * factor));
                    SpawnBurst(particles, bc, Color{255, 180, 120, 255}, 8, 30.0f, 100.0f);
                }
            }

            // Player: NO damage, only knockback (Rocket Jump!)
            if (player.alive) {
                Vector2 pc = {player.pos.x + player.size.x * 0.5f, player.pos.y + player.size.y * 0.5f};
                Vector2 diff = Vector2Subtract(pc, ex.pos);
                float dist = Vector2Length(diff);
                if (dist < maxExpRadius) {
                    Vector2 kb = dist > 0.001f ? Vector2Normalize(diff) : Vector2{0, -1};
                    float factor = std::pow(1.0f - (dist / maxExpRadius), 0.6f);  // softer falloff
                    player.vel = Vector2Add(player.vel, Vector2Scale(kb, knockbackForce * factor * 1.8f));  // was 1.3
                }
            }
        }
    }
    explosions.erase(std::remove_if(explosions.begin(), explosions.end(), [](const Explosion& e) { return !e.active; }), explosions.end());
}

// FIX: Use same timestep as game (1/60) for accurate trajectory preview
void DrawGrenadeTrajectory(const world::Map& m, Vector2 origin, Vector2 vel, float gravity) {
    const float step = 1.0f / 60.0f;  // match game timestep
    Vector2 pos = origin;
    Vector2 v = vel;
    const int maxSteps = 120;  // 2 seconds of preview
    for (int i = 0; i < maxSteps; i++) {
        Vector2 prev = pos;
        v.y += gravity * step;
        pos = Vector2Add(pos, Vector2Scale(v, step));

        if (world::CircleHitsSolid(m, pos, 3.0f)) {
            DrawLineEx(prev, pos, 2.0f, Color{255, 255, 255, 150});
            DrawCircleV(pos, 3.0f, Color{255, 255, 255, 200});
            break;
        }

        unsigned char alpha = static_cast<unsigned char>(std::max(10, 180 - i));
        DrawLineEx(prev, pos, 2.0f, Color{255, 255, 255, alpha});
    }
}

// Phase 4: spawn bot outside screen
void SpawnEndlessBot(std::vector<Actor>& bots, const world::Map& map, float cameraRightX,
                     const game::DifficultyParams& p) {
    Actor b;
    // Spawn to the right of camera
    float spawnX = cameraRightX + static_cast<float>(GetRandomValue(20, 80));
    // Find ground level at that X
    int tileX = static_cast<int>(spawnX / ac::cfg::TILE);
    int spawnTileY = 10; // default
    for (int ty = 0; ty < world::MapHeight(map); ty++) {
        if (world::IsSolid(map, tileX, ty) || world::IsPlatform(map,tileX,ty)) {
            spawnTileY = ty - 1;
            break;
        }
    }
    b.pos = Vector2{spawnX, static_cast<float>(spawnTileY * ac::cfg::TILE - 14)};
    b.vel = Vector2{0, 0};
    b.size = Vector2{12, 14};
    b.hp = p.botHp;
    b.shootCd = static_cast<float>(GetRandomValue(0, 100)) / 100.0f;
    b.onGround = false;
    b.alive = true;
    bots.push_back(b);
}

}  // namespace ac::ent
