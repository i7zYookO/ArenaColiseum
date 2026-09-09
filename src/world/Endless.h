#pragma once

#include "world/Map.h"

namespace ac::world {

struct EndlessState {
    int generatedUpToTileX{0};
    int seed{42};
    float spawnTimer{0.0f};
    int score{0};
    float distanceTraveled{0.0f};
    float startX{0.0f};
};

void InitEndless(Map& map, EndlessState& state);
void UpdateEndless(Map& map, EndlessState& state, float playerWorldX);

}  // namespace ac::world
