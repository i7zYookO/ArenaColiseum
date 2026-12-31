#include "world/Collision.h"
#include "raymath.h"
#include "core/Config.h"

#include <algorithm>
#include <cmath>

namespace ac::world {

bool IsSolid(const Map& m, int tx, int ty) {
    if (tx < 0 || ty < 0) return true;
    if (ty >= MapHeight(m)) return true;
    const auto& row = m.rows[ty];
    if (tx >= static_cast<int>(row.size())) return true;
    return row[tx] == '#';
}

bool IsPlatform(const Map& m, int tx, int ty) {
    if (tx < 0 || ty < 0 || ty >= MapHeight(m)) return false;
    const auto& row = m.rows[ty];
    if (tx >= static_cast<int>(row.size())) return false;
    return row[tx] == '=';
}

bool IsLadder(const Map& m, int tx, int ty) {
    if (tx < 0 || ty < 0 || ty >= MapHeight(m)) return false;
    const auto& row = m.rows[ty];
    if (tx >= static_cast<int>(row.size())) return false;
    return row[tx] == '<';
}

Rectangle ActorRect(Vector2 pos, Vector2 size) { return Rectangle{pos.x, pos.y, size.x, size.y}; }

bool RectOverlapsSolid(const Map& m, Rectangle r) {
    const int left = static_cast<int>(std::floor(r.x / cfg::TILE));
    const int right = static_cast<int>(std::floor((r.x + r.width - 0.001f) / cfg::TILE));
    const int top = static_cast<int>(std::floor(r.y / cfg::TILE));
    const int bottom = static_cast<int>(std::floor((r.y + r.height - 0.001f) / cfg::TILE));

    for (int ty = top; ty <= bottom; ty++) {
        for (int tx = left; tx <= right; tx++) {
            if (IsSolid(m, tx, ty)) return true;
        }
    }
    return false;
}

bool RectOverlapsSolidOrPlatformTop(const Map& m, Rectangle r, float prevFeetY) {
    const int left = static_cast<int>(std::floor(r.x / cfg::TILE));
    const int right = static_cast<int>(std::floor((r.x + r.width - 0.001f) / cfg::TILE));
    const int top = static_cast<int>(std::floor(r.y / cfg::TILE));
    const int bottom = static_cast<int>(std::floor((r.y + r.height - 0.001f) / cfg::TILE));

    for (int ty = top; ty <= bottom; ty++) {
        for (int tx = left; tx <= right; tx++) {
            if (IsSolid(m, tx, ty)) return true;
            if (IsPlatform(m, tx, ty)) {
                float platTop = static_cast<float>(ty * cfg::TILE);
                if (prevFeetY <= platTop + 2.0f) return true;
            }
        }
    }
    return false;
}

void MoveAndCollide(const Map& m, Vector2& pos, Vector2& vel, Vector2 size, bool& onGround, float dt,
                    bool dropDown) {
    onGround = false;

    // Pushing out goes against the speed; a body that was already inside a wall
    // would be pushed forever, so there is a limit and then it stays put.
    constexpr int kMaxPush = 64;
    int push = 0;
    // X axis — platforms are never solid horizontally
    Vector2 next = pos;
    next.x += vel.x * dt;
    if (RectOverlapsSolid(m, ActorRect(next, size))) {
        const float dir = vel.x > 0 ? 1.0f : -1.0f;
        while (RectOverlapsSolid(m, ActorRect(next, size)) && ++push < kMaxPush) next.x -= dir;
        if (push >= kMaxPush) next.x = pos.x;
        push = 0;
        vel.x = 0;
    }

    // Y axis
    float prevFeetY = next.y + size.y;
    next.y += vel.y * dt;

    if (vel.y >= 0 && !dropDown) {
        // Falling or stationary — check solids AND platforms
        if (RectOverlapsSolidOrPlatformTop(m, ActorRect(next, size), prevFeetY)) {
            const float dir = vel.y > 0 ? 1.0f : -1.0f;
            while (RectOverlapsSolidOrPlatformTop(m, ActorRect(next, size), prevFeetY) && ++push < kMaxPush) next.y -= dir;
            if (push >= kMaxPush) next.y = pos.y;
            else if (vel.y > 0) {  // feet exactly on the tile: left a little above, the body would fall and land forever
                const float floorY = std::ceil((next.y + size.y - .001f) / cfg::TILE) * cfg::TILE;
                if (floorY - next.y - size.y < 1.01f) next.y = floorY - size.y;
            }
            if (vel.y > 0) onGround = true;
            vel.y = 0;
        }
    } else {
        // Rising or dropping down — only check true solids
        if (RectOverlapsSolid(m, ActorRect(next, size))) {
            const float dir = vel.y > 0 ? 1.0f : -1.0f;
            while (RectOverlapsSolid(m, ActorRect(next, size)) && ++push < kMaxPush) next.y -= dir;
            if (push >= kMaxPush) next.y = pos.y;
            if (vel.y > 0) onGround = true;
            vel.y = 0;
        }
    }

    pos = next;
}

void CollideMovingBlocks(Map& m, Vector2& pos, Vector2& vel, Vector2 size, bool& onGround) {
    for (auto& mb : m.movingBlocks) {
        Vector2 delta = Vector2Subtract(mb.currentOffset, mb.prevOffset);
        for (const auto& tc : mb.tiles) {
            float tx = static_cast<float>(tc.x * cfg::TILE) + mb.currentOffset.x;
            float ty = static_cast<float>(tc.y * cfg::TILE) + mb.currentOffset.y;
            Rectangle tileR = {tx, ty, static_cast<float>(cfg::TILE), static_cast<float>(cfg::TILE)};
            Rectangle actorR = {pos.x, pos.y, size.x, size.y};

            if (!CheckCollisionRecs(actorR, tileR)) continue;

            float overlapL = (actorR.x + actorR.width) - tileR.x;
            float overlapR = (tileR.x + tileR.width) - actorR.x;
            float overlapT = (actorR.y + actorR.height) - tileR.y;
            float overlapB = (tileR.y + tileR.height) - actorR.y;

            float minX = std::min(overlapL, overlapR);
            float minY = std::min(overlapT, overlapB);

            if (minX < minY) {
                pos.x += (overlapL < overlapR) ? -overlapL : overlapR;
                vel.x = 0;
            } else {
                if (overlapT < overlapB) {
                    pos.y = tileR.y - size.y;
                    onGround = true;
                    pos.x += delta.x;  // carry horizontally
                } else {
                    pos.y = tileR.y + static_cast<float>(cfg::TILE);
                }
                vel.y = 0;
            }
        }
    }
}

bool CircleHitsSolid(const Map& m, Vector2 c, float r) {
    const Rectangle box{c.x - r, c.y - r, 2 * r, 2 * r};
    return RectOverlapsSolid(m, box);
}

Vector2 TraceToSolid(const Map& m, Vector2 origin, Vector2 dir, float maxDist, bool& hit) {
    hit = false;
    if (Vector2LengthSqr(dir) < 0.0001f) return origin;
    dir = Vector2Normalize(dir);

    const float step = 3.0f;
    Vector2 prev = origin;
    for (float t = step; t <= maxDist; t += step) {
        Vector2 p = Vector2Add(origin, Vector2Scale(dir, t));
        const int tx = static_cast<int>(std::floor(p.x / cfg::TILE));
        const int ty = static_cast<int>(std::floor(p.y / cfg::TILE));
        if (IsSolid(m, tx, ty)) {
            hit = true;
            return prev;
        }
        prev = p;
    }
    return Vector2Add(origin, Vector2Scale(dir, maxDist));
}

void ClampToMap(const Map& m, Vector2& pos) {
    const float maxX = static_cast<float>(MapWidth(m) * cfg::TILE - 1);
    const float maxY = static_cast<float>(MapHeight(m) * cfg::TILE - 1);
    pos.x = std::clamp(pos.x, 0.0f, maxX);
    pos.y = std::clamp(pos.y, 0.0f, maxY);
}

bool IsWalkableFeet(const Map& m, Vector2 pos, Vector2 size) {
    Rectangle r{pos.x, pos.y + size.y + 1.0f, size.x, 2.0f};
    return RectOverlapsSolid(m, r);
}

bool IsTouchingWallLeft(const Map& m, Vector2 pos, Vector2 size) {
    // Check a thin rect on the left side of the actor
    Rectangle r{pos.x - 2.0f, pos.y + 2.0f, 2.0f, size.y - 4.0f};
    return RectOverlapsSolid(m, r);
}

bool IsTouchingWallRight(const Map& m, Vector2 pos, Vector2 size) {
    // Check a thin rect on the right side of the actor
    Rectangle r{pos.x + size.x, pos.y + 2.0f, 2.0f, size.y - 4.0f};
    return RectOverlapsSolid(m, r);
}

}  // namespace ac::world
