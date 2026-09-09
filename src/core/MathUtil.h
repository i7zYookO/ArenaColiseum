#pragma once

#include "raylib.h"

#include <algorithm>
#include <cmath>

namespace ac::math {

inline float Saturate(float x) { return std::clamp(x, 0.0f, 1.0f); }

inline float Damp(float current, float target, float lambda, float dt) {
    const float t = 1.0f - std::exp(-lambda * dt);
    return current + (target - current) * t;
}

inline float EaseOutCubic(float x) {
    x = Saturate(x);
    const float a = 1.0f - x;
    return 1.0f - a * a * a;
}

inline Color LerpColor(Color a, Color b, float t) {
    t = Saturate(t);
    Color c;
    c.r = static_cast<unsigned char>(a.r + (b.r - a.r) * t);
    c.g = static_cast<unsigned char>(a.g + (b.g - a.g) * t);
    c.b = static_cast<unsigned char>(a.b + (b.b - a.b) * t);
    c.a = static_cast<unsigned char>(a.a + (b.a - a.a) * t);
    return c;
}

}  // namespace ac::math

