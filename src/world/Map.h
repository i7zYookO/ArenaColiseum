#pragma once

#include "raylib.h"

#include <string>
#include <vector>

namespace ac::world {

struct TileCoord {
    int x, y;
};

struct MovingBlock {
    std::vector<TileCoord> tiles;   // tile positions in editor grid
    Vector2 endOffset{64.0f, 0.0f}; // world-space offset from start to end
    float speed{40.0f};             // pixels per second
    // Runtime state
    Vector2 currentOffset{};
    Vector2 prevOffset{};
    float t{0.0f};
    int dir{1};
};

struct Map {
    std::string name;
    std::vector<std::string> rows;
    Vector2 playerSpawn{};
    std::vector<Vector2> botSpawns;
    std::vector<MovingBlock> movingBlocks;
};

int MapWidth(const Map& m);
int MapHeight(const Map& m);
char TileAt(const Map& m, int tx, int ty);

Map MakeBlankMap(std::string name);
void StampDefaultFloor(Map& m);
std::vector<Map> BuildMaps();
void DrawMapPreview(const Map& m, Rectangle rect);

void CropMap(Map& m);
void PadMapForEditor(Map& m);

// Moving block helpers
void FindMovingGroups(Map& m);
void InitMovingBlocksRuntime(Map& m);
void UpdateMovingBlocks(Map& m, float dt);
Vector2 GetGroupCenter(const MovingBlock& mb);

}  // namespace ac::world
