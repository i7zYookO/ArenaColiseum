#pragma once
// Small tools shared by the files that paint the pixel art.
#include "raylib.h"
#include "royale/Art.h"
#include "royale/Layer.h"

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

// Same tools, measured in the units of the world: every unit has 2x2 pixels,
// round shapes use them all, and what is made of steps is rounded by Smooth.
namespace x2 {
inline int Px(float v) { return static_cast<int>(std::lround(v * kArtScale)); }
inline float Unit(int px) { return (px + .5f) / kArtScale - .5f; }  // where the middle of a pixel falls
inline Image Sheet(int w, int h) { return GenImageColor(w * kArtScale, h * kArtScale, BLANK); }
inline void Box(Image& i, float x, float y, float w, float h, Color c) { const int x0 = Px(x), y0 = Px(y); royale::Box(i, x0, y0, Px(x + w) - x0, Px(y + h) - y0, c); }
inline void Put(Image& i, float x, float y, Color c) { Box(i, x, y, 1, 1, c); }
inline Color Get(const Image& i, int x, int y) { return royale::Get(i, x * kArtScale, y * kArtScale); }
// Calls f(px, py, u, v, d) for the pixels of a round shape; u and v go from -1 to 1.
template <class F> void Round(float cx, float cy, float rx, float ry, F&& f) {
    rx += .3f; ry += .3f;
    for (int y = Px(cy - ry); y <= Px(cy + ry) + 1; ++y) for (int x = Px(cx - rx); x <= Px(cx + rx) + 1; ++x) { const float u = (Unit(x) - cx) / rx, v = (Unit(y) - cy) / ry, d = u * u + v * v; if (d <= 1) f(x, y, u, v, d); }
}
inline void Disc(Image& i, float cx, float cy, float rx, float ry, Color c) { Round(cx, cy, rx, ry, [&](int x, int y, float, float, float) { royale::Put(i, x, y, c); }); }
inline void Ball(Image& i, float cx, float cy, float rx, float ry, Color c, int tones = 8, float power = .6f) {
    Round(cx, cy, rx, ry, [&](int x, int y, float u, float v, float d) { const float light = -v * .55f - u * .3f - d * .35f + .12f; royale::Put(i, x, y, Shade(c, std::floor(light * tones) / tones * power)); });
}
// A tube from one point to the other, lit from its upper side when `light` is not 0.
inline void Tube(Image& i, float ax, float ay, float bx, float by, float ra, float rb, Color c, float light = .2f) {
    const float dx = bx - ax, dy = by - ay, l2 = std::max(.0001f, dx * dx + dy * dy), r = std::max(ra, rb) + .3f, l = std::sqrt(l2);
    for (int y = Px(std::min(ay, by) - r); y <= Px(std::max(ay, by) + r) + 1; ++y) for (int x = Px(std::min(ax, bx) - r); x <= Px(std::max(ax, bx) + r) + 1; ++x) {
        const float X = Unit(x), Y = Unit(y), t = std::fmin(1.0f, std::fmax(0.0f, ((X - ax) * dx + (Y - ay) * dy) / l2)), px = X - ax - dx * t, py = Y - ay - dy * t, w = std::max(.45f, ra + (rb - ra) * t) + .2f;
        if (px * px + py * py > w * w) continue;
        // Which side of the tube: the front and the top are the light ones.
        float side = (px * dy - py * dx) / l / w; if (dy < 0 || (dy == 0 && dx < 0)) side = -side;
        royale::Put(i, x, y, Shade(c, side > .35f ? light * .8f : side < -.4f ? -light : 0));
    }
}
inline void Stroke(Image& i, float ax, float ay, float bx, float by, float ra, float rb, Color c) { Tube(i, ax, ay, bx, by, ra, rb, c, .14f); }
inline bool Near(Color a, Color b) { return std::abs(a.r - b.r) + std::abs(a.g - b.g) + std::abs(a.b - b.b) + std::abs(a.a - b.a) < 14; }
// Rounds the steps of everything that was painted in whole units.
inline void Smooth(Image& img, int x0 = 0, int y0 = 0, int w = 0, int h = 0) {
    if (!w) { w = img.width; h = img.height; }
    const Color* now = static_cast<Color*>(img.data); const std::vector<Color> old(now, now + img.width * img.height);
    auto at = [&](int x, int y) { return x < x0 || y < y0 || x >= x0 + w || y >= y0 + h ? BLANK : old[static_cast<size_t>(y * img.width + x)]; };
    for (int y = y0; y + 1 < y0 + h; y += 2) for (int x = x0; x + 1 < x0 + w; x += 2) {
        const Color c = at(x, y); if (!Near(c, at(x + 1, y)) || !Near(c, at(x, y + 1)) || !Near(c, at(x + 1, y + 1))) continue;
        for (int k = 0; k < 4; ++k) {
            const int X = x + k % 2, Y = y + k / 2; const Color flank = at(k % 2 ? x + 2 : x - 1, Y), away = at(k % 2 ? x - 1 : x + 2, Y), over = at(X, k / 2 ? y + 2 : y - 1), under = at(X, k / 2 ? y - 1 : y + 2);
            if (Near(flank, over) && !Near(flank, c) && !Near(flank, away) && !Near(over, under)) royale::Put(img, X, Y, flank);
        }
    }
}
// Light on the upper edge and shadow on the lower one, one pixel wide.
inline void Rim(Image& img, float light = .22f, float dark = .25f) {
    const Color* now = static_cast<Color*>(img.data); const std::vector<Color> old(now, now + img.width * img.height);
    auto solid = [&](int x, int y) { return x >= 0 && y >= 0 && x < img.width && y < img.height && old[static_cast<size_t>(y * img.width + x)].a > 0; };
    for (int y = 0; y < img.height; ++y) for (int x = 0; x < img.width; ++x) if (solid(x, y)) {
        const Color c = old[static_cast<size_t>(y * img.width + x)];
        if (!solid(x, y - 1) || !solid(x - 1, y - 1)) royale::Put(img, x, y, Shade(c, light)); else if (!solid(x, y + 1) || !solid(x + 1, y + 1)) royale::Put(img, x, y, Shade(c, -dark));
    }
}
}  // namespace x2

struct Palette { Color a, b, c, top, topLight, accent, platform, metal; };
struct SkyLook { Color top, bottom, dust, lavaA, lavaB, lavaLight; };
const Palette& ThemePalette(Theme t);
SkyLook ThemeSky(Theme t);
bool Metal(Theme t);
Image BuildTiles(Theme theme);
Image BuildLayer(Theme theme, int layer);  // 0 far .. 2 near, 480x270 units
Image BuildGiantSheet(int kind);           // body of an event boss
Image BuildGiantPart(int kind);            // its hands, wings, tentacles...

}  // namespace ac::royale
