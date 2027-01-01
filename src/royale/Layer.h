#pragma once
// The pictures are measured in the same units as always, and painted with
// twice as many pixels. Everything that deals with real pixels is here.
#include "raylib.h"

#include <cmath>

namespace ac::royale {
inline constexpr int kArtScale = 2;   // pixels of the drawings for each unit
inline int canvasScale = kArtScale;   // pixels of the canvases for each unit; 1 on phones that cannot keep up
inline int layerScale = 1;            // of what is being painted right now

inline RenderTexture2D LoadLayer(int w, int h) { RenderTexture2D t = LoadRenderTexture(w * canvasScale, h * canvasScale); SetTextureFilter(t.texture, TEXTURE_FILTER_BILINEAR); return t; }
// Only this box gets painted, until EndScissorMode.
inline void Clip(float x, float y, float w, float h) {
    const auto px = [](float v) { return static_cast<int>(std::floor(v * layerScale)); };
    BeginScissorMode(px(x), px(y), px(w), px(h));
}
// To the nearest pixel, which can be half a unit.
inline float Snap(float v) { return std::floor(v * layerScale) / layerScale; }
// The box of a drawing, given in units.
inline Rectangle Art2(float x, float y, float w, float h) { return {x * kArtScale, y * kArtScale, w * kArtScale, h * kArtScale}; }
inline float WideOf(const Texture2D& t) { return static_cast<float>(t.width) / kArtScale; }
inline float TallOf(const Texture2D& t) { return static_cast<float>(t.height) / kArtScale; }
}  // namespace ac::royale
