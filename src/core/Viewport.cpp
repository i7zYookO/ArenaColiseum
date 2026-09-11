#include "core/Viewport.h"

#include "core/Config.h"

#include <algorithm>
#include <cmath>

namespace ac {

Viewport ComputeViewport(int windowW, int windowH) {
    const float sx = static_cast<float>(windowW) / static_cast<float>(cfg::VIRTUAL_W);
    const float sy = static_cast<float>(windowH) / static_cast<float>(cfg::VIRTUAL_H);
    // Use all available pixels while preserving the virtual 16:9 canvas.
    // Point filtering keeps the pixel-art edges crisp at fractional scales.
    const float scale = std::max(0.01f, std::min(sx, sy));
    const float usedW = static_cast<float>(cfg::VIRTUAL_W) * scale;
    const float usedH = static_cast<float>(cfg::VIRTUAL_H) * scale;
    const float ox = (static_cast<float>(windowW) - usedW) * 0.5f;
    const float oy = (static_cast<float>(windowH) - usedH) * 0.5f;

    Viewport vp;
    vp.dest = Rectangle{ox, oy, usedW, usedH};
    vp.scale = scale;
    return vp;
}

Vector2 GetMouseVirtual(const Viewport& vp) {
    Vector2 m = GetMousePosition();
    m.x = (m.x - vp.dest.x) / vp.scale;
    m.y = (m.y - vp.dest.y) / vp.scale;
    return m;
}

}  // namespace ac
