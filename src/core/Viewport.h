#pragma once

#include "raylib.h"

namespace ac {

struct Viewport {
    Rectangle dest{};
    float scale{};
};

Viewport ComputeViewport(int windowW, int windowH);
Vector2 GetMouseVirtual(const Viewport& vp);

}  // namespace ac

