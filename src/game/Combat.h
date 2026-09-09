#pragma once
#include "entities/Entities.h"
#include "raymath.h"
#include <algorithm>
#include <cmath>

namespace ac::game {
inline void TickShield(float& hp, float& cooldown, float& quiet, float dt) {
    cooldown = std::max(0.0f, cooldown - dt);
    quiet += dt;
    if (hp <= 0 && cooldown <= 0) { hp = 100; quiet = 0; }
    else if (hp > 0 && quiet >= 15) hp = std::min(100.0f, hp + 2 * dt);
}
inline float SegmentDistance(Vector2 p, Vector2 a, Vector2 b) {
    Vector2 ab = Vector2Subtract(b, a);
    float t = Vector2LengthSqr(ab) > 0 ? std::clamp(Vector2DotProduct(Vector2Subtract(p,a),ab) / Vector2LengthSqr(ab),0.0f,1.0f) : 0;
    return Vector2Distance(p, Vector2Add(a, Vector2Scale(ab,t)));
}
inline bool ShieldCoversPoint(Vector2 point, float radius, const ent::Actor& actor, Vector2 aim) {
    Vector2 c = Vector2Add(actor.pos, Vector2Scale(actor.size,0.5f));
    Vector2 d = Vector2Subtract(aim,c);
    d = Vector2LengthSqr(d) < 0.001f ? Vector2{1,0} : Vector2Normalize(d);
    Vector2 perp{-d.y,d.x};
    Vector2 tip = Vector2Add(c,Vector2Scale(d,14));
    Vector2 base = Vector2Add(c,Vector2Scale(d,10));
    return SegmentDistance(point,Vector2Add(base,Vector2Scale(perp,12)),tip) <= radius+3 ||
           SegmentDistance(point,tip,Vector2Add(base,Vector2Scale(perp,-12))) <= radius+3;
}
inline void DamageShield(int damage, float& hp, float& cooldown, float& quiet, bool& active) {
    hp = std::max(0.0f,hp-std::max(0,damage)); quiet = 0;
    if (hp <= 0) { active = false; cooldown = 30; }
}
inline bool HitPlayer(ent::Projectile& shot, int slot, ent::Actor& actor, Vector2 aim,
                      float& hp, float& cooldown, float& quiet, bool& active) {
    if (!actor.alive || shot.life <= 0 || shot.ownerSlot == slot) return false;
    if (active && hp > 0 && ShieldCoversPoint(shot.pos,shot.radius,actor,aim)) {
        DamageShield(shot.damage,hp,cooldown,quiet,active);
    } else if (ent::ProjectileHitsActor(shot,actor)) {
        actor.hp = std::max(0,actor.hp-shot.damage); actor.alive = actor.hp > 0;
        actor.hitT = 0.16f; quiet = 0;
    } else return false;
    shot.life = 0;
    return true;
}
inline bool BlastPlayer(const ent::Explosion& blast, int slot, ent::Actor& actor, Vector2 aim,
                        float& hp, float& cooldown, float& quiet, bool& active) {
    if (!actor.alive || blast.ownerSlot == slot) return false; // preserve rocket jumps
    Vector2 c = Vector2Add(actor.pos,Vector2Scale(actor.size,0.5f));
    Vector2 diff = Vector2Subtract(blast.pos,c);
    if (Vector2Length(diff) >= 72) return false;
    bool front = Vector2DotProduct(diff,Vector2Subtract(aim,c)) > 0;
    if (active && hp > 0 && front) DamageShield(blast.damage,hp,cooldown,quiet,active);
    else { actor.hp = std::max(0,actor.hp-blast.damage); actor.alive = actor.hp > 0; actor.hitT = 0.16f; quiet = 0; }
    return true;
}
}
