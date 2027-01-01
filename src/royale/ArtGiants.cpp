// The bosses of the events, too big for the sheet of the fighters.
#include "royale/ArtKit.h"
#include "royale/Match.h"

#include <algorithm>
#include <array>

namespace ac::royale {
namespace x2 {
namespace {
// Old stone: rounded blocks lit from above, moss, and cracks where the fire inside shows.
Image Framed(Image img);
float StoneNoise(int x, int y) { uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return ((h ^ (h >> 16)) & 1023) / 1023.0f; }
void Boulder(Image& img, float cx, float cy, float rx, float ry, float square, Color base, int seed) {
    for (int j = Px(cy - ry); j <= Px(cy + ry) + 1; ++j) for (int i = Px(cx - rx); i <= Px(cx + rx) + 1; ++i) {
        const float X = Unit(i), Y = Unit(j), u = (X - cx) / rx, v = (Y - cy) / ry, d = std::pow(std::fabs(u), square) + std::pow(std::fabs(v), square);
        if (d > 1) continue;
        const int x = static_cast<int>(std::floor(X)), y = static_cast<int>(std::floor(Y));
        // Cells of an irregular grid are the slabs; their borders are the joints.
        float best = 1e9f, second = 1e9f; int slab = 0;
        const int gx = x / 17, gy = y / 14;
        for (int b = gy - 1; b <= gy + 1; ++b) for (int a = gx - 1; a <= gx + 1; ++a) {
            const float px = (a + .2f + .6f * StoneNoise(a + seed, b)) * 17, py = (b + .2f + .6f * StoneNoise(a, b + seed)) * 14, e = (px - X) * (px - X) + (py - Y) * (py - Y);
            if (e < best) { second = best; best = e; slab = a * 7 + b * 13; } else if (e < second) second = e;
        }
        const float joint = std::sqrt(second) - std::sqrt(best);
        float light = -.28f * v - .16f * u - .3f * d * d * d + .1f * (StoneNoise(slab, seed) - .5f) + (StoneNoise(x / 2, y / 2) - .5f) * .07f + (StoneNoise(i / 2, j) - .5f) * .05f;
        light = std::floor(light * 14) / 14;  // few tones, like the rest of the art
        Color c = Shade(base, std::clamp(light, -.75f, .5f));
        if (joint < .5f) c = Shade(base, -.8f); else if (joint < 1.2f) c = Shade(base, -.6f);
        else if (joint < 2.0f && light > -.2f) c = Shade(c, .2f);
        if (joint > 2.5f && StoneNoise(i, j) > .985f) c = Shade(c, -.3f);  // pores
        if (joint < 1.1f && StoneNoise(slab + 5, seed + 2) > .68f) c = joint < .45f ? Color{255, 226, 120, 255} : Color{255, 122, 44, 255};
        if (v < -.35f && joint > 1.2f && StoneNoise(i / 3, j / 2) > .5f + .5f * (v + 1)) c = Shade({86, 138, 74, 255}, light + (StoneNoise(i, j / 2) > .7f ? .16f : 0));
        royale::Put(img, i, j, c);
    }
}
Image BuildGiant() {
    Image img = Sheet(150, 240);
    const Color stone{122, 116, 142, 255}, dark{92, 86, 116, 255}, gold{236, 180, 74, 255}, fire{255, 122, 44, 255};
    // Loose rocks that follow it instead of legs.
    Boulder(img, 75, 188, 34, 15, 2.6f, dark, 3); Boulder(img, 60, 211, 16, 11, 2.4f, dark, 9); Boulder(img, 92, 210, 13, 9, 2.4f, dark, 4); Boulder(img, 76, 229, 9, 7, 2.2f, dark, 6);
    Boulder(img, 75, 152, 44, 26, 3, dark, 2);                                                   // belly
    Boulder(img, 75, 116, 60, 36, 3.2f, stone, 1);                                               // chest
    Boulder(img, 22, 96, 21, 24, 2.6f, stone, 7); Boulder(img, 128, 96, 21, 24, 2.6f, stone, 8);  // shoulders
    for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 3; ++k) for (int y = 0; y < 14 - k * 2; ++y) Box(img, 75 + s * (46 + k * 9) - (6 - y / 3) / 2, 74 + k * 4 - y + 2, std::max(1, 6 - y / 2), 1, y > 9 ? Shade(gold, .3f) : Shade(gold, -.1f * k));  // spikes
    Boulder(img, 75, 52, 32, 33, 3.4f, stone, 5);                                                // head
    for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 40; ++k) {                              // horns
        const float t = k / 39.0f, x = 75 + s * (28 + 26 * std::sin(t * 1.9f)), y = 40 - 34 * t - 4 * std::sin(t * 3), r = 7.5f * (1 - t) + 1;
        for (int b = static_cast<int>(-r); b <= r; ++b) for (int a = static_cast<int>(-r); a <= r; ++a) if (a * a + b * b <= r * r) Put(img, static_cast<int>(x) + a, static_cast<int>(y) + b, Shade({226, 214, 186, 255}, (k / 5 % 2 ? -.22f : 0) - b * .05f + t * .1f));
    }
    // Brow, burning eyes, nose and teeth.
    for (int s = -1; s <= 1; s += 2) {
        for (int k = 0; k < 22; ++k) Box(img, 75 + s * (5 + k) - (s < 0), 46 - k / 4, 1, 7, Shade(stone, k % 6 == 5 ? -.6f : -.42f));
        for (int y = 0; y < 9; ++y) for (int x = 0; x < 16 - y; ++x) Put(img, 75 + s * (7 + x + y / 3) - (s < 0), 52 + y - x / 5, y == 0 ? Color{60, 24, 30, 255} : x > 4 && x < 10 && y > 2 && y < 6 ? Color{255, 250, 200, 255} : y < 7 ? Color{255, 196, 70, 255} : fire);
    }
    Box(img, 72, 54, 6, 11, Shade(stone, -.2f)); Box(img, 72, 54, 2, 11, Shade(stone, .15f)); Box(img, 71, 64, 8, 2, Shade(stone, -.6f));
    Box(img, 54, 69, 42, 11, {44, 20, 30, 255}); Box(img, 56, 72, 38, 5, fire); Box(img, 58, 73, 34, 2, {255, 214, 100, 255});
    for (int k = 0; k < 7; ++k) { Box(img, 55 + k * 6, 69, 4, k % 3 == 1 ? 6 : 4, {236, 226, 198, 255}); Box(img, 57 + k * 6, 76, 4, 4, {206, 192, 164, 255}); }
    // Collar and the core it shoots from.
    for (int k = -34; k <= 34; ++k) { const int y = 84 + static_cast<int>(8 * (1 - (k * k) / 1156.0f)); Box(img, 75 + k, y, 1, 6, k % 8 == 0 ? Shade(gold, -.45f) : gold); Put(img, 75 + k, y, Shade(gold, .4f)); Put(img, 75 + k, y + 5, Shade(gold, -.4f)); }
    for (int y = -21; y <= 21; ++y) for (int x = -21; x <= 21; ++x) {
        const float d = std::sqrt(static_cast<float>(x * x + y * y)); if (d > 21) continue;
        const Color c = d > 18 ? Shade(gold, y < 0 ? .1f : -.35f) : d > 15.5f ? Color{48, 24, 34, 255} : Mix({255, 250, 210, 255}, {238, 82, 40, 255}, std::floor(d / 3) / 5);
        Put(img, 75 + x, 120 + y, c);
    }
    return Framed(img);
}
Image BuildFist() {
    Image img = Sheet(64, 60);
    const Color stone{128, 122, 148, 255};
    Boulder(img, 32, 30, 28, 23, 3.4f, stone, 11);
    for (int k = 0; k < 4; ++k) Boulder(img, 12 + k * 13.5f, 43, 7.5f, 13, 2.8f, Shade(stone, .06f), 13 + k);
    for (int x = 7; x < 58; ++x) { Box(img, x, 10, 1, 7, x % 9 == 0 ? Color{150, 104, 44, 255} : Color{236, 180, 74, 255}); Put(img, x, 10, {255, 226, 150, 255}); }
    return Framed(img);
}
// A ball of bone, scales or light with grain, lit from above.
void Mass(Image& img, float cx, float cy, float rx, float ry, Color base, float square, float grain, int seed) {
    for (int j = Px(cy - ry); j <= Px(cy + ry) + 1; ++j) for (int i = Px(cx - rx); i <= Px(cx + rx) + 1; ++i) {
        const float u = (Unit(i) - cx) / rx, v = (Unit(j) - cy) / ry, d = std::pow(std::fabs(u), square) + std::pow(std::fabs(v), square);
        if (d > 1) continue;
        // Light from above, a second softer one from below and a grain in two sizes.
        const float light = -.34f * v - .2f * u - .34f * d * d + .12f + (d > .8f && v > .2f ? .1f : 0) + ((StoneNoise(i / 5 + seed, j / 5) - .5f) * .7f + (StoneNoise(i / 2, j / 2 + seed) - .5f) * .5f) * grain;
        royale::Put(img, i, j, Shade(base, std::clamp(std::floor(light * 15) / 15, -.7f, .55f)));
    }
}
void Teeth(Image& img, int x, int y, int count, int step, int h, bool down, Color c) {
    for (int k = 0; k < count; ++k) for (int i = 0; i < h; ++i) { const int w = std::max(1, (step - 1) * (h - i) / h); Box(img, x + k * step + (step - w) / 2, down ? y + i : y - i, w, 1, i < h / 3 ? Shade(c, .2f) : c); }
}
constexpr Color kBone{232, 222, 192, 255}, kDark{34, 18, 40, 255};

Image Skull() {
    Image img = Sheet(126, 144);
    Mass(img, 63, 118, 34, 24, Shade(kBone, -.1f), 3, .1f, 4);             // jaw
    Box(img, 36, 104, 54, 12, kDark); Box(img, 40, 106, 46, 8, {255, 110, 40, 255}); Box(img, 44, 108, 38, 4, {255, 214, 100, 255});
    Mass(img, 63, 56, 58, 52, kBone, 2.5f, .12f, 1);                       // cranium
    Mass(img, 63, 88, 38, 20, kBone, 3, .1f, 2);
    for (int s = -1; s <= 1; s += 2) {                                      // cheekbones and eyes
        Mass(img, 63 + s * 40.0f, 82, 16, 10, Shade(kBone, .05f), 2.2f, .08f, 7);
        for (int y = -19; y <= 19; ++y) for (int x = -19; x <= 19; ++x) {
            const float slant = y + x * s * -.32f; if (x * x + y * y > 19 * 19 || slant < -13) continue;
            const float d = std::sqrt(static_cast<float>(x * x + (y - 2) * (y - 2)));
            Put(img, 63 + s * 27 + x, 62 + y, d < 4 ? Color{240, 255, 230, 255} : d < 7 ? Color{120, 255, 150, 255} : d < 10 ? Color{40, 150, 90, 255} : kDark);
        }
    }
    for (int y = 0; y < 15; ++y) { const int w = 2 + y / 2; Box(img, 63 - w, 76 + y, w * 2, 1, y > 11 ? Shade(kBone, -.4f) : kDark); } Box(img, 62, 76, 2, 13, Shade(kBone, -.2f));
    Teeth(img, 34, 102, 8, 7, 9, true, Shade(kBone, .15f)); Teeth(img, 38, 120, 7, 7, 8, false, Shade(kBone, -.02f));
    for (int k = 0; k < 26; ++k) { const int x = 84 + k / 2 + (k / 5 % 2) * 3, y = 10 + k; Box(img, x, y, 2, 1, Shade(kBone, -.62f)); if (k == 14) for (int i = 0; i < 9; ++i) Put(img, x - i, y + i / 2, Shade(kBone, -.62f)); }
    for (int k = 0; k < 5; ++k) for (int y = 0; y < 16 - std::abs(k - 2) * 3; ++y) Box(img, 37 + k * 13 - (4 - y / 4) / 2, 12 - y + std::abs(k - 2) * 3, std::max(1, 5 - y / 3), 1, y > 10 ? Color{255, 240, 170, 255} : Color{236, 180, 74, 255});  // broken crown
    Box(img, 30, 12, 66, 6, {236, 180, 74, 255}); Box(img, 30, 12, 66, 1, {255, 232, 150, 255}); for (int k = 0; k < 5; ++k) Disc(img, 38.0f + k * 12.5f, 15, 2, 2, k % 2 ? Color{90, 220, 240, 255} : Color{226, 60, 90, 255});
    return img;
}
Image SkullHand() {
    Image img = Sheet(70, 66);
    Mass(img, 32, 40, 20, 18, kBone, 2.8f, .1f, 3);
    for (int k = 0; k < 4; ++k) { const float x = 16 + k * 11.0f, top = 6 + std::fabs(k - 1.4f) * 4; Stroke(img, x, 32, x + (k - 1.5f) * 2, top + 13, 4, 3.4f, Shade(kBone, .02f)); Stroke(img, x + (k - 1.5f) * 2, top + 11, x + (k - 1.5f) * 3, top, 3.6f, 1.6f, Shade(kBone, .14f)); Disc(img, x + (k - 1.5f) * 2, top + 12, 4, 3, Shade(kBone, -.2f)); }
    Stroke(img, 46, 46, 60, 34, 4.4f, 3.4f, kBone); Stroke(img, 60, 34, 64, 24, 3.4f, 1.8f, Shade(kBone, .1f));
    for (int k = 0; k < 3; ++k) Box(img, 20 + k * 10, 34, 2, 16, Shade(kBone, -.4f));
    Box(img, 20, 56, 24, 6, {236, 180, 74, 255}); Box(img, 20, 56, 24, 1, {255, 232, 150, 255});
    return img;
}
Image DragonHead() {
    Image img = Sheet(78, 62);
    const Color jade{40, 178, 120, 255}, belly{250, 214, 120, 255}, mane{236, 72, 60, 255};
    for (int k = 0; k < 9; ++k) { const float a = 1.9f + k * .3f; Stroke(img, 26, 32, 26 + 26 * std::cos(a), 32 + 27 * std::sin(a) * (k % 2 ? 1 : .85f), 6, 1, k % 2 ? mane : Color{255, 150, 60, 255}); }  // mane
    Mass(img, 30, 30, 20, 18, jade, 2.4f, .12f, 1);
    Mass(img, 54, 34, 21, 10, jade, 2.6f, .1f, 2);        // snout
    Mass(img, 52, 45, 19, 6, Shade(jade, -.12f), 2.6f, .08f, 3);
    Box(img, 40, 40, 32, 3, kDark); Teeth(img, 42, 40, 6, 5, 5, true, {250, 246, 226, 255}); Teeth(img, 44, 46, 5, 5, 4, false, {250, 246, 226, 255});
    Disc(img, 70, 29, 4, 3.4f, Shade(jade, .2f)); Box(img, 71, 29, 2, 2, kDark);
    Disc(img, 38, 22, 6.4f, 5.4f, {255, 240, 150, 255}); Box(img, 39, 19, 2, 7, kDark); Box(img, 31, 15, 14, 3, Shade(jade, -.45f)); Box(img, 38, 17, 8, 2, Shade(jade, -.45f));
    for (int s = 0; s < 2; ++s) { const float x = 24 + s * 9.0f; Stroke(img, x, 16, x - 9, 6, 2.6f, 2, {240, 206, 120, 255}); Stroke(img, x - 9, 6, x - 14, 1, 2, 1, {255, 236, 170, 255}); Stroke(img, x - 7, 8, x - 2, 1, 1.6f, 1, {255, 236, 170, 255}); }  // antlers
    for (int k = 0; k < 24; ++k) { Box(img, 70 - k / 8, 34 + k, 1, 1, belly); Box(img, 62 - k / 3, 36 + k * 9 / 10, 2, 1, belly); }  // whiskers
    for (int k = 0; k < 8; ++k) Stroke(img, 34 + k * 2.0f, 48, 28 + k * 2.4f, 58 - std::abs(k - 3), 1.6f, 1, k % 2 ? WHITE : Color{226, 236, 226, 255});  // beard
    return img;
}
Image DragonPart() {  // one ring of the body, top is up
    Image img = Sheet(40, 40);
    const Color jade{40, 178, 120, 255};
    for (int y = 0; y < 9; ++y) Box(img, 20 - (y + 1) / 2 - 1, 1 + y, y + 2, 1, y < 4 ? Color{255, 200, 90, 255} : Color{236, 72, 60, 255});
    Mass(img, 20, 22, 15, 14, jade, 2.2f, 0, 1);
    for (int y = 10; y < 28; y += 4) for (int x = 6 + (y / 4 % 2) * 3; x < 34; x += 6) if (Get(img, x + 1, y).a) { Box(img, x, y, 4, 1, Shade(jade, -.35f)); Put(img, x + 1, y - 1, Shade(jade, .35f)); }
    for (int y = 28; y < 37; ++y) for (int x = 0; x < 40; ++x) if (Get(img, x, y).a) Put(img, x, y, y % 3 == 0 ? Color{204, 150, 70, 255} : Color{250, 214, 120, 255});
    return img;
}
Image CosmicEye() {
    Image img = Sheet(124, 124);
    for (int k = 0; k < 12; ++k) { const float a = k * PI / 6 + .26f; Stroke(img, 62 + 46 * std::cos(a), 62 + 46 * std::sin(a), 62 + 60 * std::cos(a + .12f), 62 + 60 * std::sin(a + .12f), 5, 1, k % 2 ? Color{126, 60, 196, 255} : Color{92, 40, 160, 255}); }
    Mass(img, 62, 62, 52, 52, {92, 46, 158, 255}, 2, .16f, 1);
    Mass(img, 62, 62, 44, 40, {246, 238, 250, 255}, 2, 0, 1);
    for (int k = 0; k < 14; ++k) { float x = 62 + 42 * std::cos(k * .449f), y = 62 + 38 * std::sin(k * .449f); for (int i = 0; i < 16; ++i) { x += (62 - x) * .045f + (StoneNoise(k, i) - .5f) * 3; y += (62 - y) * .045f + (StoneNoise(i, k) - .5f) * 3; Box(img, static_cast<int>(x), static_cast<int>(y), i < 6 ? 2 : 1, 1, {226, 90, 130, 255}); } }
    return img;
}
Image Iris() {
    Image img = Sheet(48, 48);
    for (int y = -23; y <= 23; ++y) for (int x = -23; x <= 23; ++x) {
        const float d = std::sqrt(static_cast<float>(x * x + y * y)); if (d > 23) continue;
        const float ray = StoneNoise(static_cast<int>((std::atan2(static_cast<float>(y), static_cast<float>(x)) + 4) * 9), 3);
        const Color c = d > 21 ? Color{40, 24, 84, 255} : d < 9 ? Color{12, 6, 24, 255} : Mix({120, 250, 255, 255}, {52, 70, 210, 255}, std::clamp((d - 9) / 12 + ray * .4f - .2f, 0.0f, 1.0f));
        Put(img, 24 + x, 24 + y, c);
    }
    Disc(img, 17, 16, 4, 4, WHITE); Disc(img, 30, 31, 2, 2, {210, 240, 255, 255});
    return img;
}
Image Phoenix() {  // body, looks to the right; the wings go apart
    Image img = Sheet(84, 118);
    const Color fire{250, 122, 40, 255}, gold{255, 206, 84, 255}, red{214, 48, 50, 255};
    for (int k = 0; k < 5; ++k) { const float a = 1.9f + k * .22f; Stroke(img, 40, 66, 40 + 46 * std::cos(a), 66 + 48 * std::sin(a), 5, 2, k % 2 ? gold : red); Disc(img, 40 + 47 * std::cos(a), 66 + 48 * std::sin(a), 5, 5, gold); Disc(img, 40 + 47 * std::cos(a), 66 + 48 * std::sin(a), 2.4f, 2.4f, {80, 220, 240, 255}); }
    Mass(img, 42, 54, 21, 25, fire, 2.1f, .1f, 1); Mass(img, 47, 60, 13, 17, gold, 2, .08f, 2);
    Stroke(img, 48, 38, 54, 24, 10, 9, fire); Mass(img, 56, 20, 13, 12, fire, 2.1f, .06f, 3);
    for (int k = 0; k < 5; ++k) Stroke(img, 52 - k * 2.0f, 12, 42 - k * 5.0f, 2 + k * 4.0f, 3, 1, k % 2 ? gold : red);  // crest
    for (int k = 0; k < 14; ++k) Box(img, 67 + k, 18 + k / 3, 1, std::max(1, 7 - k / 2), k < 3 ? Color{214, 140, 40, 255} : Color{255, 226, 120, 255});
    Disc(img, 60, 18, 3.4f, 3, WHITE); Box(img, 60, 17, 2, 3, kDark); Box(img, 56, 13, 9, 2, red);
    for (int s = 0; s < 2; ++s) { Stroke(img, 38 + s * 10.0f, 76, 42 + s * 11.0f, 90, 2, 1.6f, gold); for (int t = -1; t <= 1; ++t) Stroke(img, 42 + s * 11.0f, 90, 44 + s * 11.0f + t * 5, 96, 1.4f, 1, gold); }
    return img;
}
Image PhoenixWing() {  // hangs from its right end
    Image img = Sheet(84, 72);
    const Color inks[4] = {{214, 48, 50, 255}, {250, 122, 40, 255}, {255, 170, 60, 255}, {255, 226, 120, 255}};
    for (int row = 0; row < 3; ++row) for (int k = 0; k < 9 - row; ++k) { const float x = 76 - k * 8.4f, y = 14 + k * .6f + row * 5, len = (46 - row * 13) * (1 - k * .035f), a = 1.75f + k * .11f; Stroke(img, x, y, x + len * std::cos(a), y + len * std::sin(a), 5, 2, inks[std::min(3, row + (k % 2))]); }
    Stroke(img, 78, 14, 34, 7, 6, 5, inks[1]); Stroke(img, 34, 7, 8, 16, 5, 2, inks[1]); Stroke(img, 78, 12, 34, 5, 2, 2, inks[3]);
    return img;
}
Image FaceBall(bool sun) {
    Image img = Sheet(132, 132);
    const Color base = sun ? Color{255, 176, 46, 255} : Color{166, 178, 214, 255};
    Mass(img, 66, 66, 62, 62, base, 2, sun ? .2f : .1f, 5);
    if (!sun) for (const auto& [x, y, r] : {std::array<int, 3>{30, 40, 11}, {100, 34, 8}, {104, 92, 13}, {40, 104, 9}, {74, 16, 6}, {16, 72, 6}}) { Disc(img, x + .0f, y + .0f, r + .0f, r + .0f, Shade(base, -.28f)); Disc(img, x + 1.5f, y + 2.0f, r - 2.0f, r - 2.0f, Shade(base, -.14f)); }
    else for (int k = 0; k < 9; ++k) { const float a = k * .7f; Stroke(img, 66 + 52 * std::cos(a), 66 + 52 * std::sin(a), 66 + 44 * std::cos(a + .35f), 66 + 44 * std::sin(a + .35f), 3, 1, {236, 96, 34, 255}); }
    const Color ink = sun ? Color{120, 30, 24, 255} : Color{34, 32, 76, 255}, eye = sun ? Color{255, 250, 210, 255} : Color{150, 240, 255, 255};
    for (int s = -1; s <= 1; s += 2) {
        for (int y = 0; y < 17; ++y) for (int x = 0; x < 28 - y; ++x) { const int px = 66 + s * (10 + x) - (s < 0), py = 50 + y - x / 3; Put(img, px, py, y < 3 ? Shade(ink, -.3f) : ink); if (y > 4 && y < 14 && x > 5 && x < 18) Put(img, px, py, x > 9 && x < 14 && y > 6 ? ink : eye); }
        for (int k = 0; k < 30; ++k) Box(img, 66 + s * (8 + k) - (s < 0), 45 - k / 3, 1, 5, Shade(base, -.5f));
    }
    for (int k = -30; k <= 30; ++k) { const int y = 88 + (sun ? -(k * k) / 90 + 8 : (k * k) / 80); Box(img, 66 + k, y, 1, 12, ink); }
    for (int k = -4; k <= 3; ++k) { const int x = 66 + k * 7, y = 88 + (sun ? -((k * 7) * (k * 7)) / 90 + 8 : (k * k * 49) / 80); Box(img, x, y, 5, 4, eye); Box(img, x + 2, y + 9, 4, 3, eye); }
    if (sun) Teeth(img, 58, 70, 2, 8, 6, true, Shade(base, -.35f)); else Box(img, 62, 66, 8, 12, Shade(base, -.2f));
    return img;
}
Image Flare() {
    Image img = Sheet(30, 44);
    for (int y = 0; y < 42; ++y) { const float t = y / 41.0f, w = 13 * std::pow(t, .8f), bend = 3 * std::sin(t * 5); for (int x = static_cast<int>(-w); x <= w; ++x) Put(img, 15 + static_cast<int>(bend) + x, 1 + y, std::fabs(x) < w * .4f ? Color{255, 240, 150, 255} : std::fabs(x) < w * .75f ? Color{255, 170, 50, 255} : Color{236, 86, 34, 255}); }
    return img;
}
Image Saucer() {
    Image img = Sheet(174, 86);
    const Color hull{150, 160, 190, 255}, neon{120, 255, 170, 255};
    Mass(img, 87, 30, 38, 28, {96, 200, 226, 255}, 2.1f, 0, 1);        // dome with its pilot
    Disc(img, 87, 36, 13, 14, {112, 206, 100, 255}); Disc(img, 81, 34, 4, 6, kDark); Disc(img, 93, 34, 4, 6, kDark); Put(img, 80, 31, WHITE); Put(img, 92, 31, WHITE);
    for (int k = 0; k < 22; ++k) Put(img, 62 + k / 4, 34 - k, {226, 250, 255, 255}); Box(img, 63, 14, 3, 12, {226, 250, 255, 255});
    Mass(img, 87, 55, 85, 17, hull, 2.4f, .05f, 2); Mass(img, 87, 50, 60, 9, Shade(hull, .2f), 2.6f, .03f, 3); Mass(img, 87, 70, 44, 12, Shade(hull, -.3f), 2.4f, .05f, 4);
    for (int k = 0; k < 9; ++k) { const float x = 15 + k * 18.0f, y = 57 + 3 * std::sin(k * PI / 8); Disc(img, x, y, 4.4f, 3.6f, kDark); Disc(img, x, y, 3, 2.4f, k % 2 ? neon : Color{255, 206, 84, 255}); }
    Mass(img, 87, 79, 22, 6, neon, 2.4f, 0, 1); for (int k = 0; k < 5; ++k) Box(img, 30 + k * 28, 47, 14, 1, Shade(hull, -.4f));
    return img;
}
Image Kraken() {
    Image img = Sheet(126, 142);
    const Color skin{150, 62, 148, 255}, pale{236, 150, 190, 255};
    for (int k = 0; k < 6; ++k) Stroke(img, 26 + k * 15.0f, 108, 14 + k * 19.6f, 136, 10, 5, Shade(skin, k % 2 ? -.12f : -.24f));
    Mass(img, 63, 56, 50, 54, skin, 2.2f, .16f, 1); Mass(img, 63, 100, 46, 24, skin, 2.6f, .1f, 2);
    for (const auto& [x, y, r] : {std::array<int, 3>{44, 20, 7}, {78, 16, 5}, {92, 40, 8}, {28, 46, 5}, {62, 34, 4}, {98, 66, 4}}) Disc(img, x + .0f, y + .0f, r + .0f, r * .8f, Shade(skin, .22f));
    for (int s = -1; s <= 1; s += 2) { Disc(img, 63 + s * 24.0f, 82, 16, 15, {250, 226, 110, 255}); Disc(img, 63 + s * 24.0f, 83, 13, 12, {255, 246, 170, 255}); Box(img, 63 + s * 24 - 10, 81, 21, 5, kDark); for (int k = 0; k < 32; ++k) Box(img, 63 + s * (8 + k) - (s < 0), 72 - k / 4, 1, 7, Shade(skin, -.42f)); }
    Disc(img, 63, 112, 11, 9, kDark); for (int y = 0; y < 9; ++y) { Box(img, 63 - (9 - y) / 2, 106 + y, 10 - y, 1, {250, 202, 84, 255}); } for (int y = 0; y < 5; ++y) Box(img, 60 + y / 2, 119 - y, 7 - y, 1, {204, 150, 60, 255});
    for (int k = 0; k < 6; ++k) Disc(img, 15 + k * 19.2f, 134, 2.4f, 2.4f, pale);
    return img;
}
Image Spider() {
    Image img = Sheet(130, 96);
    const Color fur{58, 48, 82, 255}, red{230, 62, 70, 255};
    Mass(img, 44, 42, 42, 38, fur, 2.1f, .3f, 1);
    for (int y = -14; y <= 14; ++y) { const int w = std::abs(y) + 1; Box(img, 42 - w / 2, 38 + y, w, 1, red); } Box(img, 24, 58, 36, 2, Shade(fur, .25f)); Box(img, 30, 66, 24, 2, Shade(fur, .25f));
    Mass(img, 92, 58, 25, 23, Shade(fur, .08f), 2.2f, .24f, 2);
    for (const auto& [x, y, r] : {std::array<int, 3>{98, 52, 6}, {111, 54, 5}, {90, 44, 3}, {102, 40, 3}, {111, 44, 3}, {87, 54, 2}, {105, 63, 2}, {96, 63, 2}}) { Disc(img, x + .0f, y + .0f, r + 1.0f, r + 1.0f, kDark); Disc(img, x + .0f, y + .0f, r + .0f, r + .0f, red); Put(img, x - 1, y - r / 2, WHITE); if (r > 4) Put(img, x - 2, y - r / 2, WHITE); }
    for (int s = 0; s < 2; ++s) { Stroke(img, 98 + s * 12.0f, 74, 102 + s * 12.0f, 88, 4, 1.4f, {226, 214, 190, 255}); Stroke(img, 98 + s * 12.0f, 72, 99 + s * 12.0f, 78, 5, 4, Shade(fur, -.2f)); }
    for (int k = 0; k < 40; ++k) { const float a = k * .157f; Put(img, 44 + static_cast<int>(43 * std::cos(a)), 42 + static_cast<int>(39 * std::sin(a)), Shade(fur, -.2f)); }
    return img;
}
Image Jelly() {
    Image img = Sheet(140, 132);
    const Color goo{92, 214, 110, 255};
    for (int y = 0; y < 128; ++y) for (int x = 0; x < 140; ++x) {
        const float v = (y - 74) / (y < 74 ? 66.0f : 56.0f), u = (x - 70) / (66.0f + (y > 74 ? (y - 74) * .04f : 0)), d = std::pow(std::fabs(u), y < 74 ? 2.2f : 3.2f) + std::pow(std::fabs(v), y < 74 ? 2.1f : 5.0f);
        if (d > 1) continue;
        const float light = std::floor((-.3f * v - .16f * u + (d > .8f ? -.25f : .06f)) * 8) / 8; Color c = Shade(goo, light); c.a = d > .8f ? 250 : 224; Put(img, x, y + 2, c);
    }
    Disc(img, 40, 36, 13, 8, {226, 255, 220, 240}); Disc(img, 26, 54, 4, 6, {226, 255, 220, 240});
    for (const auto& [x, y, r] : {std::array<int, 3>{30, 98, 6}, {112, 44, 7}, {104, 104, 5}, {56, 112, 4}, {118, 78, 4}}) { Disc(img, x + .0f, y + .0f, r + .0f, r + .0f, Shade(goo, .3f)); Disc(img, x + .5f, y + .5f, r - 1.6f, r - 1.6f, Shade(goo, -.08f)); }
    for (int s = -1; s <= 1; s += 2) { Disc(img, 74 + s * 22.0f, 66, 11, 13, WHITE); Disc(img, 77 + s * 22.0f, 68, 6, 8, kDark); Put(img, 75 + s * 22, 63, WHITE); Box(img, 74 + s * 22, 63, 2, 3, WHITE); for (int k = 0; k < 24; ++k) Box(img, 74 + s * (9 + k), 53 - k / 4, 1, 4, Shade(goo, -.6f)); }
    for (int k = -26; k <= 26; ++k) { const int y = 94 - k * k / 70; Box(img, 74 + k, y - 4, 1, 13 - k * k / 90, {30, 76, 52, 255}); } Teeth(img, 54, 86, 5, 8, 6, true, WHITE);
    for (int k = 0; k < 5; ++k) for (int y = 0; y < 14 - (k % 2) * 5; ++y) Box(img, 44 + k * 13 - (5 - y / 3) / 2, 13 - y + (k == 0 || k == 4 ? 3 : 0), std::max(1, 5 - y / 3), 1, {250, 202, 84, 255});
    Box(img, 40, 11, 60, 6, {250, 202, 84, 255}); Box(img, 40, 11, 60, 1, {255, 240, 170, 255});
    return img;
}
Image Reaper() {  // hood, bones and a cloak in rags; the scythe goes apart
    Image img = Sheet(120, 150);
    const Color cloth{52, 44, 78, 255}, inside{14, 8, 24, 255}, soul{110, 236, 255, 255};
    for (int y = 40; y < 146; ++y) {  // the cloak opens downwards and ends in rags
        const float q = (y - 40) / 106.0f, half = 24 + 28 * std::sqrt(q);
        for (int x = static_cast<int>(60 - half); x <= 60 + half; ++x) {
            const int rag = 146 - static_cast<int>(26 * std::fabs(std::sin(x * .24f)) + 10 * StoneNoise(x / 3, 2)); if (y > rag) continue;
            const float fold = std::sin((x - 60) * .3f / (1 + q)) * .22f, side = (60 - x) / half * .16f;
            Put(img, x, y, Shade(cloth, std::floor((fold + side - q * .2f + .05f) * 9) / 9));
        }
    }
    for (int s = -1; s <= 1; s += 2) Mass(img, 60 + s * 32.0f, 62, 18, 15, Shade(cloth, .06f), 2.2f, .1f, 3);     // shoulders
    Mass(img, 60, 36, 33, 34, Shade(cloth, .08f), 2.2f, .1f, 1); for (int k = 0; k < 14; ++k) Box(img, 56 - k / 2, 4 - k / 5 + k, 10 + k, 1, Shade(cloth, .2f));  // hood
    Mass(img, 60, 42, 23, 25, inside, 2.2f, 0, 1);
    Mass(img, 60, 41, 16, 15, kBone, 2.3f, .08f, 2); Mass(img, 60, 54, 10, 8, Shade(kBone, -.06f), 2.6f, .06f, 2);
    for (int s = -1; s <= 1; s += 2) { Disc(img, 60 + s * 7.0f, 41, 5.4f, 6, kDark); Disc(img, 60 + s * 7.0f, 42, 2.6f, 3, soul); Put(img, 60 + s * 7, 41, WHITE); }
    Box(img, 59, 47, 3, 5, kDark); for (int k = 0; k < 5; ++k) Box(img, 52 + k * 4, 55, 2, 5, kDark);
    for (int k = -20; k <= 20; ++k) { const int y = 70 + (400 - k * k) / 70; Box(img, 60 + k, y, 1, 4, k % 5 ? Color{206, 168, 84, 255} : Color{130, 96, 44, 255}); }  // chain with its charm
    Disc(img, 60, 82, 7, 7, {206, 168, 84, 255}); Disc(img, 60, 82, 4.5f, 4.5f, soul); Disc(img, 59, 81, 1.6f, 1.6f, WHITE);
    for (int k = 0; k < 4; ++k) { Box(img, 51, 94 + k * 7, 18, 2, Shade(kBone, -.1f - k * .06f)); } Box(img, 59, 90, 3, 32, Shade(kBone, -.2f));   // ribs
    return img;
}
Image Scythe() {  // held by the middle
    Image img = Sheet(104, 150);
    Stroke(img, 58, 20, 50, 146, 3, 3, {104, 74, 56, 255}); Stroke(img, 57, 20, 49, 146, 1, 1, {156, 116, 80, 255});
    for (int k = 0; k <= 400; ++k) {  // the blade, a crescent
        const float q = k / 400.0f, a = -1.25f - q * 1.75f, r = 54, w = 11 * std::sin(std::min(1.0f, (1 - q) * 1.15f + .02f) * PI * .5f);
        const float x = 50 + std::cos(a) * r * .95f, y = 62 + std::sin(a) * r;
        for (float d = 0; d < w; d += .4f) { const float ix = x - std::cos(a) * d, iy = y - std::sin(a) * d; Put(img, static_cast<int>(ix), static_cast<int>(iy), d < 2 ? Color{150, 160, 184, 255} : d > w - 2.4f ? Color{230, 255, 255, 255} : Color{196, 208, 226, 255}); }
    }
    Disc(img, 58, 18, 7, 7, {206, 168, 84, 255}); Disc(img, 58, 18, 4, 4, {110, 236, 255, 255});
    for (int k = 0; k < 3; ++k) Box(img, 48 + k % 2, 78 + k * 5, 9, 3, {70, 52, 96, 255});
    return img;
}
Image Hydra() {  // only the body: the necks are drawn alive
    Image img = Sheet(140, 92);
    const Color scale{70, 158, 84, 255}, belly{226, 222, 140, 255};
    for (int k = 0; k < 22; ++k) { const float q = k / 21.0f; Mass(img, 22 - 16 * std::sin(q * 2.4f), 60 - q * 46, 12 - q * 9, 12 - q * 9, scale, 2, .1f, 4); }  // tail
    Mass(img, 74, 48, 56, 36, scale, 2.2f, .14f, 1); Mass(img, 82, 62, 42, 20, belly, 2.4f, .05f, 2);
    for (int k = 0; k < 6; ++k) for (int x = 44; x < 122; ++x) if (const int y = 50 + k * 6; Get(img, x, y).a && Get(img, x, y).r > 190) Put(img, x, y, Shade(belly, -.28f));
    for (int k = 0; k < 7; ++k) for (int i = 0; i < 12; ++i) Box(img, 30 + k * 12 - (12 - i) / 4, 22 - static_cast<int>(8 * std::sin(k * .5f)) - i + 4, std::max(1, (12 - i) / 2), 1, i > 7 ? Color{250, 226, 120, 255} : Color{44, 110, 70, 255});
    for (int k = 0; k < 2; ++k) { Mass(img, 48 + k * 52.0f, 76, 15, 14, Shade(scale, -.06f), 2.3f, .1f, 5); for (int i = 0; i < 3; ++i) Box(img, 40 + k * 52 + i * 7, 86, 4, 5, {250, 246, 226, 255}); }
    return img;
}
Image HydraHead() {  // looks to the right, the neck arrives from the left
    Image img = Sheet(66, 48);
    const Color scale{84, 176, 94, 255};
    for (int k = 0; k < 5; ++k) Stroke(img, 20, 18, 4 + k * 3.0f, 2 + k * 5.0f - (k == 2 ? 3 : 0), 3, 1, k % 2 ? Color{250, 226, 120, 255} : Color{206, 84, 120, 255});
    Mass(img, 24, 22, 18, 16, scale, 2.3f, .12f, 1); Mass(img, 44, 20, 19, 9, scale, 2.5f, .1f, 2); Mass(img, 42, 35, 17, 6, Shade(scale, -.16f), 2.6f, .08f, 3);
    Box(img, 30, 27, 30, 5, {110, 30, 60, 255}); Teeth(img, 32, 27, 6, 5, 5, true, {250, 246, 226, 255}); Teeth(img, 34, 34, 5, 5, 4, false, {250, 246, 226, 255});
    Disc(img, 30, 15, 6, 5, {255, 226, 90, 255}); Box(img, 31, 12, 2, 7, kDark); Box(img, 24, 8, 14, 3, Shade(scale, -.45f)); Disc(img, 58, 15, 2, 2, kDark); Put(img, 29, 13, WHITE);
    Stroke(img, 58, 31, 64, 33, 1.4f, 1, {236, 70, 110, 255});
    return img;
}
Image Mecha() {
    Image img = Sheet(140, 134);
    const Color steel{160, 52, 62, 255}, grey{122, 130, 152, 255}, neon{255, 226, 96, 255};
    auto plate = [&](int x, int y, int w, int h, Color c) { for (int b = 0; b < h; ++b) for (int a = 0; a < w; ++a) { if ((a < 3 || a >= w - 3) && (b < 3 || b >= h - 3) && std::min(a, w - 1 - a) + std::min(b, h - 1 - b) < 3) continue; Put(img, x + a, y + b, b < 2 ? Shade(c, .35f) : a < 2 ? Shade(c, .15f) : b >= h - 3 ? Shade(c, -.4f) : a >= w - 3 ? Shade(c, -.25f) : c); } for (int s = 0; s < 4; ++s) Put(img, x + (s % 2 ? w - 6 : 5), y + (s / 2 ? h - 6 : 5), Shade(c, -.5f)); };
    for (int s = -1; s <= 1; s += 2) { plate(s < 0 ? 42 : 76, 106, 22, 15, grey); for (int k = 0; k < 9; ++k) Box(img, (s < 0 ? 53 : 87) - (9 - k), 121 + k, (9 - k) * 2, 1, k < 3 ? Color{255, 250, 200, 255} : k < 6 ? neon : Color{255, 130, 50, 255}); }  // jets
    plate(40, 84, 60, 24, grey); for (int k = 0; k < 6; ++k) Box(img, 46 + k * 8, 90, 5, 12, {34, 30, 48, 255});
    plate(28, 44, 84, 44, steel); plate(8, 36, 30, 32, Shade(steel, .08f)); plate(102, 36, 30, 32, Shade(steel, .08f));
    for (int s = 0; s < 2; ++s) { for (int k = 0; k < 6; ++k) Disc(img, 14.0f + s * 94 + (k % 3) * 9, 45.0f + (k / 3) * 10, 3.4f, 3.4f, k % 2 ? Color{34, 30, 48, 255} : Color{60, 54, 76, 255}); }   // missile tubes
    Disc(img, 70, 66, 15, 15, {34, 30, 48, 255}); Disc(img, 70, 66, 12, 12, neon); Disc(img, 70, 66, 8, 8, {255, 250, 210, 255}); for (int k = 0; k < 8; ++k) Stroke(img, 70 + 12 * std::cos(k * PI / 4), 66 + 12 * std::sin(k * PI / 4), 70 + 15 * std::cos(k * PI / 4), 66 + 15 * std::sin(k * PI / 4), 1.4f, 1, grey);
    plate(46, 12, 48, 36, grey); Box(img, 50, 22, 40, 11, {24, 20, 36, 255}); for (int s = -1; s <= 1; s += 2) { Box(img, 70 + s * 10 - 6, 25, 12, 5, {255, 76, 70, 255}); Box(img, 70 + s * 10 - 3, 26, 5, 2, {255, 226, 200, 255}); }
    for (int k = 0; k < 5; ++k) Box(img, 56 + k * 6, 38, 4, 6, {34, 30, 48, 255});
    for (int k = 0; k < 5; ++k) for (int y = 0; y < 15 - std::abs(k - 2) * 3; ++y) Box(img, 50 + k * 10 - (5 - y / 3) / 2, 12 - y, std::max(1, 5 - y / 3), 1, y > 9 ? Color{255, 244, 180, 255} : Color{236, 180, 74, 255});  // crown
    Box(img, 46, 11, 48, 4, {236, 180, 74, 255});
    for (int s = -1; s <= 1; s += 2) { Box(img, 70 + s * 26 - 1, 2, 2, 18, grey); Disc(img, 70 + s * 26.0f, 2, 2.4f, 2.4f, {255, 76, 70, 255}); }
    return img;
}
Image MechaFist() {
    Image img = Sheet(64, 60);
    const Color steel{160, 52, 62, 255}, grey{122, 130, 152, 255};
    Mass(img, 32, 20, 20, 15, grey, 4, .04f, 1); Mass(img, 32, 36, 28, 18, steel, 4, .05f, 2);
    for (int k = 0; k < 4; ++k) Mass(img, 11 + k * 14.0f, 47, 7, 11, Shade(grey, .1f), 3.4f, .04f, 3);
    for (int x = 8; x < 57; x += 2) Box(img, x, 27, 1, 4, x % 8 < 4 ? Color{255, 206, 70, 255} : kDark); Disc(img, 32, 37, 5, 5, kDark); Disc(img, 32, 37, 3, 3, {255, 226, 96, 255});
    return img;
}
Image Whale() {  // looks to the right; the night is on its back
    Image img = Sheet(196, 96);
    const Color skin{44, 64, 138, 255}, belly{196, 214, 244, 255};
    for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 24; ++k) { const float q = k / 23.0f; Mass(img, 26 - q * 18, 46 + s * q * 20 - 6 * q, 9 - q * 5, 7 - q * 4, skin, 2, .05f, 2); }   // tail
    for (int k = 0; k < 30; ++k) { const float q = k / 29.0f; Mass(img, 28 + q * 50, 46 + q * 2, 8 + q * 22, 8 + q * 22, skin, 2, .04f, 1); }
    Mass(img, 124, 48, 66, 38, skin, 2.4f, .06f, 1);
    for (int y = 50; y < 90; ++y) for (int x = 60; x < 192; ++x) if (Get(img, x, y).a && y > 56 + (190 - x) * .06f + 3 * std::sin(x * .05f)) Put(img, x, y, (y - 52) % 6 == 0 ? Shade(belly, -.3f) : Shade(belly, .1f - (y - 56) * .012f));
    for (int k = 0; k < 42; ++k) { const int x = 40 + static_cast<int>(StoneNoise(k, 7) * 140), y = 14 + static_cast<int>(StoneNoise(k, 8) * 38); if (!Get(img, x, y).a) continue; const Color c = k % 3 ? WHITE : Color{255, 226, 130, 255}; Put(img, x, y, c); if (k % 5 == 0) { Put(img, x - 1, y, c); Put(img, x + 1, y, c); Put(img, x, y - 1, c); Put(img, x, y + 1, c); } }
    const int star[6][2] = {{92, 24}, {108, 18}, {122, 28}, {138, 22}, {150, 34}, {126, 42}};  // a constellation
    for (int k = 0; k < 5; ++k) Stroke(img, static_cast<float>(star[k][0]), static_cast<float>(star[k][1]), static_cast<float>(star[k + 1][0]), static_cast<float>(star[k + 1][1]), .6f, .6f, {130, 170, 240, 255}); for (const auto& p : star) Disc(img, static_cast<float>(p[0]), static_cast<float>(p[1]), 2, 2, {255, 240, 170, 255});
    for (int k = 0; k < 40; ++k) Box(img, 186 - k, 60 + (k > 30 ? (k - 30) / 2 : k / 12), 1, 2, Shade(skin, -.55f));   // mouth
    Disc(img, 150, 54, 6, 5.4f, {230, 240, 255, 255}); Disc(img, 151, 54, 3.6f, 4, kDark); Put(img, 150, 52, WHITE); Box(img, 143, 47, 15, 2, Shade(skin, -.5f));
    for (int k = 0; k < 22; ++k) { const float q = k / 21.0f; Mass(img, 112 - q * 22, 70 + q * 20, 10 - q * 6, 7 - q * 4, Shade(skin, -.08f), 2, .04f, 3); }   // fin
    Mass(img, 140, 12, 8, 3, Shade(skin, -.4f), 2, 0, 1);
    return img;
}
Image Soft(Image img) { Smooth(img); return img; }
Image Framed(Image img) { Smooth(img); Rim(img); royale::Outline(img, 0, 0, img.width, img.height); return img; }
}  // namespace
}  // namespace x2

Image BuildGiantSheet(int kind) {
    using namespace x2;
    switch (kind) {
        case K_Skull: return Framed(Skull());
        case K_Dragon: return Framed(DragonHead());
        case K_Eye: return Framed(CosmicEye());
        case K_Phoenix: return Framed(Phoenix());
        case K_Sun: return Soft(FaceBall(true));
        case K_Moon: return Framed(FaceBall(false));
        case K_Ufo: return Framed(Saucer());
        case K_Kraken: return Framed(Kraken());
        case K_Spider: return Framed(Spider());
        case K_Jelly: return Framed(Jelly());
        case K_Reaper: return Framed(Reaper());
        case K_Hydra: return Framed(Hydra());
        case K_Mecha: return Framed(Mecha());
        case K_Whale: return Framed(Whale());
        default: return BuildGiant();
    }
}
Image BuildGiantPart(int kind) {
    using namespace x2;
    switch (kind) {
        case K_Skull: return Framed(SkullHand());
        case K_Dragon: return Framed(DragonPart());
        case K_Eye: return Soft(Iris());
        case K_Phoenix: return Framed(PhoenixWing());
        case K_Sun: return Soft(Flare());
        case K_Reaper: return Framed(Scythe());
        case K_Hydra: return Framed(HydraHead());
        case K_Mecha: return Framed(MechaFist());
        default: return BuildFist();
    }
}

}  // namespace ac::royale
