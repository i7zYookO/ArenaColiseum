#pragma once

#include "raylib.h"

#include "world/Map.h"

namespace ac::world {

bool IsSolid(const Map& m, int tx, int ty);
bool IsPlatform(const Map& m, int tx, int ty);
bool IsLadder(const Map& m, int tx, int ty);

Rectangle ActorRect(Vector2 pos, Vector2 size);
bool RectOverlapsSolid(const Map& m, Rectangle r);
bool RectOverlapsSolidOrPlatformTop(const Map& m, Rectangle r, float prevFeetY);

void MoveAndCollide(const Map& m, Vector2& pos, Vector2& vel, Vector2 size, bool& onGround, float dt,
                    bool dropDown = false);
void CollideMovingBlocks(Map& m, Vector2& pos, Vector2& vel, Vector2 size, bool& onGround);

bool CircleHitsSolid(const Map& m, Vector2 c, float r);
Vector2 TraceToSolid(const Map& m, Vector2 origin, Vector2 dir, float maxDist, bool& hit);
void ClampToMap(const Map& m, Vector2& pos);
bool IsWalkableFeet(const Map& m, Vector2 pos, Vector2 size);

// Phase 2: wall detection for wall-slide / wall-jump
bool IsTouchingWallLeft(const Map& m, Vector2 pos, Vector2 size);
bool IsTouchingWallRight(const Map& m, Vector2 pos, Vector2 size);

}  // namespace ac::world
