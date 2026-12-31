#pragma once
// Small tools shared by the files that paint the pixel art.
#include "raylib.h"
#include "royale/Art.h"

#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

namespace ac::royale {

inline constexpr Color kOutline{20, 14, 30, 255};

inline Texture2D Upload(Image& img) {
    Texture2D t = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(t, TEXTURE_FILTER_POINT);
    return t;
}
inline bool Inside(const Image& i, int x, int y) { return x >= 0 && y >= 0 && x < i.width && y < i.height; }
inline Color Get(const Image& i, int x, int y) { return Inside(i, x, y) ? static_cast<Color*>(i.data)[y * i.width + x] : BLANK; }
inline void Put(Image& i, int x, int y, Color c) { if (Inside(i, x, y)) static_cast<Color*>(i.data)[y * i.width + x] = c; }
inline void Box(Image& i, int x, int y, int w, int h, Color c) { for (int b = 0; b < h; ++b) for (int a = 0; a < w; ++a) Put(i, x + a, y + b, c); }

// Dark contour around everything drawn so far in the cell.
inline void Outline(Image& img, int cx, int cy, int w, int h, Color color = kOutline) {
    std::vector<std::pair<int, int>> add;
    for (int y = cy; y < cy + h; ++y) for (int x = cx; x < cx + w; ++x) {
        if (Get(img, x, y).a) continue;
        auto solid = [&](int a, int b) { return a >= cx && b >= cy && a < cx + w && b < cy + h && Get(img, a, b).a > 0; };
        if (solid(x - 1, y) || solid(x + 1, y) || solid(x, y - 1) || solid(x, y + 1)) add.push_back({x, y});
    }
    for (auto [x, y] : add) Put(img, x, y, color);
}
// Repeatable noise, 0 to 1.
inline float Noise(int x, int y, int seed) {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u + static_cast<uint32_t>(seed) * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return static_cast<float>((h ^ (h >> 16)) & 0xffffu) / 65535.0f;
}
inline void Disc(Image& i, float cx, float cy, float rx, float ry, Color c) {
    for (int y = static_cast<int>(std::floor(cy - ry)); y <= cy + ry; ++y) for (int x = static_cast<int>(std::floor(cx - rx)); x <= cx + rx; ++x) {
        const float u = (x - cx) / rx, v = (y - cy) / ry; if (u * u + v * v <= 1) Put(i, x, y, c);
    }
}
// A ball lit from above, in a few flat tones.
inline void Ball(Image& i, float cx, float cy, float rx, float ry, Color c, int tones = 5, float power = .55f) {
    for (int y = static_cast<int>(std::floor(cy - ry)); y <= cy + ry; ++y) for (int x = static_cast<int>(std::floor(cx - rx)); x <= cx + rx; ++x) {
        const float u = (x - cx) / rx, v = (y - cy) / ry, d = u * u + v * v; if (d > 1) continue;
        const float light = -v * .55f - u * .3f - d * .35f + .12f;
        Put(i, x, y, Shade(c, std::floor(light * tones) / tones * power));
    }
}
inline void Stroke(Image& i, float ax, float ay, float bx, float by, float ra, float rb, Color c) {
    const int n = static_cast<int>(std::max(std::fabs(bx - ax), std::fabs(by - ay))) + 1;
    for (int k = 0; k <= n; ++k) { const float t = static_cast<float>(k) / n, r = ra + (rb - ra) * t; Disc(i, ax + (bx - ax) * t, ay + (by - ay) * t, std::max(.5f, r), std::max(.5f, r), c); }
}

struct Palette { Color a, b, c, top, topLight, accent, platform, metal; };
struct SkyLook { Color top, bottom, dust, lavaA, lavaB, lavaLight; };
const Palette& ThemePalette(Theme t);
SkyLook ThemeSky(Theme t);
bool Metal(Theme t);
Image BuildTiles(Theme theme);
Image BuildLayer(Theme theme, int layer);  // 0 far .. 2 near, 480x270
Image BuildGiantSheet(int kind);           // body of an event boss
Image BuildGiantPart(int kind);            // its hands, wings, tentacles...

}  // namespace ac::royale
