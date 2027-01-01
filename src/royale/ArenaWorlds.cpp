// The surroundings of every arena and the ten big worlds. Everything here is made
// of small structures that stand on a floor, chosen by the style of the place.
#include "royale/ArenaKit.h"

#include "core/Config.h"

#include <cmath>
#include <utility>

namespace ac::royale {
namespace {

void Disc(Builder& b, int cx, int cy, int rx, int ry, char c = '#') {
    for (int dy = -ry; dy <= ry; ++dy) for (int dx = -rx; dx <= rx; ++dx)
        if (dx * dx * ry * ry + dy * dy * rx * rx <= rx * rx * ry * ry) b.Fill(cx + dx, cy + dy, 1, 1, c);
}
int Four(int v) { return std::max(4, v / 4 * 4); }

// x, w: the piece of floor; g: first solid row under it; high: how tall it may be.
struct Spot { int x, w, g, high; };

// Steps at both sides, a cave under them and a chimney to the top.
void Mound(Builder& b, Rng& r, Spot s) {
    const int levels = std::clamp(std::min(s.high / 4 - 1, (s.w - 8) / 4), 1, 9), lean = r.Range(0, 1);
    for (int i = 0; i < levels; ++i) b.Fill(s.x + i * 2 + (lean ? i / 2 : 0), s.g - 4 * (i + 1), s.w - i * 4 + (lean ? 0 : i / 2), 4);
    if (levels < 3) return;
    b.Clear(s.x, s.g - 4, s.w + levels, 4);
    const int cx = s.x + s.w / 2 - 2;
    Shaft(b, cx, s.g - levels * 4, s.g - 1, 4);
    if (levels > 5) b.Clear(s.x + 6, s.g - 16, s.w - 12, 4), Shaft(b, cx, s.g - levels * 4, s.g - 1, 4), b.Plat(s.x + 2, s.g - 12, 6), b.Plat(s.x + s.w - 7, s.g - 12, 6);
}
void Tree(Builder& b, Rng& r, Spot s) {
    const int top = Four(std::min(s.high - 2, r.Range(20, 44))), x = s.x + s.w / 2 - 1;
    b.Fill(x, s.g - top, 3, top - 4);
    for (int y = 4, side = r.Range(0, 1); y <= top; y += 4, ++side) {
        b.Plat(side % 2 ? x + 3 : x - 7, s.g - y, 7);
        if (y % 8 == 0) b.Plat(side % 2 ? x - 5 : x + 3, s.g - y, 5);
    }
    b.Plat(x - 6, s.g - top - 1, 15);
}
void House(Builder& b, Rng& r, Spot s, bool roof) {
    const int bw = std::min(s.w, r.Range(13, 20)), bh = Four(std::min(s.high - (roof ? 8 : 2), r.Range(12, 46))), x = s.x + (s.w - bw) / 2;
    if (bh < 8) return;
    b.Building(x, s.g - bh, bw, bh);
    if (!roof) return;
    for (int i = 0; i < std::min(6, bw / 2 - 3); ++i) b.Fill(x + i, s.g - bh - 1 - i, bw - i * 2, 1);
    b.Clear(x + bw / 2 - 2, s.g - bh - 6, 4, 7); b.Plat(x + bw / 2 - 2, s.g - bh, 4); b.Plat(x + bw / 2 - 3, s.g - bh - 4, 6);
}
void Columns(Builder& b, Rng& r, Spot s) {
    const int h = Four(std::min(s.high - 2, r.Range(12, 24)));
    for (int x = s.x + 3; x + 4 < s.x + s.w; x += 9) {
        const int top = h - 4 * r.Range(0, 2);
        b.Fill(x, s.g - top, 2, top - 4);
        for (int y = 4; y < top; y += 4) b.Plat(x - 3, s.g - y, 8);
        b.Plat(x - 4, s.g - top - 1, 10);
    }
}
// A road on top of arches.
void Aqueduct(Builder& b, Rng& r, Spot s) {
    const int h = Four(std::min(s.high - 4, r.Range(12, 20)));
    b.Fill(s.x, s.g - h, s.w, 2);
    for (int x = s.x + 1; x < s.x + s.w - 2; x += 10) {
        b.Fill(x, s.g - h + 2, 2, h - 6);
        for (int y = 4; y < h; y += 4) b.Plat(x + 3, s.g - y, 5);
        b.Plat(x + 4, s.g - h, 4);
    }
    b.Fill(s.x + s.w / 3, s.g - h - 2, 2, 2); b.Fill(s.x + s.w * 2 / 3, s.g - h - 2, 2, 2);
}
void Capsule(Builder& b, Rng& r, Spot s) {
    const int w = std::min(18, s.w - 2), x = s.x + (s.w - w) / 2;
    for (int y = s.g - 14, deck = 0; y > s.g - s.high + 6 && deck < 3; y -= 18, ++deck) {
        b.Fill(x, y, w, 12); b.Clear(x + 1, y + 1, w - 2, 10);
        b.Clear(x, y + 7, 1, 4); b.Clear(x + w - 1, y + 7, 1, 4);
        b.Plat(x + 2, y + 7, 5); b.Plat(x + w - 9, y + 4, 6); b.Plat(x + 5, y, 5); b.Plat(x + 5, y + 11, 5);
        if (r.Chance(.5f)) b.Fill(x + w / 2, y + 9, 2, 2);
        b.Plat(x - 4, y + 11, 4); b.Plat(x + w, y + 11, 4); b.Plat(x + 2, y - 4, 7);
    }
}
void Island(Builder& b, int x, int y, int w, int deep) {
    for (int i = 0; i < deep; ++i) { const int in = i * i / 3 + (i > 0); if (w - in * 2 > 1) b.Fill(x + in, y + i, w - in * 2, 1); }
}
void Cake(Builder& b, Rng& r, Spot s) {
    const int tiers = std::clamp(std::min(s.high / 8, s.w / 8), 1, 4);
    for (int i = 0; i < tiers; ++i) {
        const int x = s.x + 2 + i * 3, w = s.w - 4 - i * 6, y = s.g - 8 * (i + 1);
        b.Fill(x, y, w, 8); b.Clear(x, y + 3, w, 5); b.Plat(x + w - 1, y + 4, 4); b.Plat(x - 3, y + 4, 4);
        b.Fill(x + w / 2 + r.Range(-3, 3), y + 6, 2, 2);
        b.Clear(x + w / 2 - 2, y, 4, 3); b.Plat(x + w / 2 - 2, y, 4); b.Plat(x + w / 2 - 3, y + 4, 6);
    }
}
void Lollipop(Builder& b, Rng& r, Spot s) {
    const int x = s.x + s.w / 2, top = s.g - Four(std::min(s.high - 8, r.Range(20, 36)));
    for (int y = s.g - 4; y > top + 7; y -= 4) b.Plat(x + ((s.g - y) / 4 % 2 ? 1 : -6), y, 6);
    b.Fill(x, top + 4, 1, s.g - top - 8); Disc(b, x, top, 7, 5);
}
// Containers piled up: run through them or over them.
void Containers(Builder& b, Rng& r, Spot s) {
    for (int x = s.x; x + 11 <= s.x + s.w; x += 13) {
        const int high = std::min(s.high / 5, r.Range(1, 5));
        for (int k = 0; k < high; ++k) {
            const int at = x + (k % 2 ? 2 : 0), y = s.g - 5 * (k + 1);
            b.Fill(at, y, 11, 5); b.Clear(at, y + 1, 11, 4 - (k ? 1 : 0));
            if (r.Chance(.4f)) b.Fill(at + 5, y + 2, 1, k ? 2 : 3), b.Clear(at + 5, y + 1, 1, 2);
            b.Plat(at + (k % 2 ? 1 : 7), y, 3);
        }
    }
}
void Crane(Builder& b, Rng& r, Spot s) {
    const int h = Four(std::min(s.high - 6, r.Range(28, 48))), x = s.x + s.w / 2 + r.Range(-4, 4);
    for (int y = 4; y <= h; y += 4) b.Plat(x - (y % 8 ? 1 : 5), s.g - y, 7);
    b.Fill(x, s.g - h - 1, 2, h - 6 > 0 ? h - 4 : 1);
    b.Fill(s.x, s.g - h - 2, s.w, 1); b.Fill(s.x, s.g - h - 1, 2, 3);
    for (int y = h - 8; y > 10; y -= 9) b.Fill(s.x + 1, s.g - y, 7, 2);
}
void Galleon(Builder& b, Rng& r, Spot s) {
    const int w = std::min(s.w, 34), x = s.x + (s.w - w) / 2, deck = s.g - 9;
    for (int i = 0; i < 9; ++i) b.Fill(x + 8 - i, deck + 8 - i, w - 16 + i * 2 - (i > 5 ? 2 : 0), 1);
    b.Clear(x + 6, deck + 2, w - 12, 5); b.Plat(x + 12, deck, 4); b.Plat(x + 11, deck + 4, 6); b.Clear(x + 12, deck + 1, 4, 2);
    b.Clear(x + 2, deck + 3, 5, 4); b.Clear(x + w - 8, deck + 3, 7, 4); b.Plat(x - 2, deck + 7, 7); b.Plat(x + w - 5, deck + 7, 7); b.Plat(x - 3, deck + 3, 5); b.Plat(x + w - 3, deck + 3, 6);
    b.Fill(x + w - 9, deck - 5, 8, 1); b.Fill(x + w - 9, deck - 4, 1, 1); b.Plat(x + w - 14, deck - 4, 5);
    const int mast = Four(std::min(s.high - 12, r.Range(20, 30)));
    for (int m : {x + 9, x + w - 14}) for (int y = 4; y <= mast; y += 4) b.Plat(m - (y % 8 ? 5 : 1), deck - y, y % 8 ? 6 : 7);
}
void Gears(Builder& b, Rng& r, Spot s) {
    for (int y = s.g - 9, k = 0; y > s.g - s.high + 8; y -= 15, ++k) {
        const int rad = r.Range(5, 7), cx = s.x + rad + 2 + (k % 2 ? std::max(0, s.w - rad * 2 - 5) : 0);
        Disc(b, cx, y, rad, rad); Disc(b, cx, y, rad - 3, rad - 3, '.');
        b.Clear(cx - rad, y - 1, rad * 2 + 1, 3); b.Plat(cx - 2, y - rad, 5); b.Plat(cx - 2, y + 2, 5);
        b.Fill(cx - rad - 1, y, 1, 1); b.Fill(cx + rad + 1, y, 1, 1);
        for (int p = 0; p < 4; ++p) b.Plat(s.x + (k % 2 ? 1 : s.w / 2 + 2) + (p % 2) * 4, y + 6 - p * 4, 7);
    }
}
void Silo(Builder& b, Rng& r, Spot s) {
    const int h = Four(std::min(s.high - 6, r.Range(24, 44))), x = s.x + (s.w - 10) / 2;
    b.Building(x, s.g - h, 10, h);
    b.Fill(x + 1, s.g - h - 1, 8, 1); b.Fill(x + 2, s.g - h - 2, 6, 1); b.Clear(x + 3, s.g - h - 2, 4, 3); b.Plat(x + 3, s.g - h, 4);
    for (int y = 4; y < h; y += 8) b.Plat(x - 5, s.g - y, 5), b.Plat(x + 10, s.g - y - 4, 5);
}
void Windmill(Builder& b, Rng& r, Spot s) {
    const int h = Four(std::min(s.high - 14, r.Range(20, 28))), x = s.x + (s.w - 12) / 2, cx = x + 6, cy = s.g - h - 2;
    if (h < 12) return House(b, r, s, true);
    b.Building(x, s.g - h, 12, h);
    b.Fill(cx - 1, cy - 1, 3, 2);
    for (int k = 2; k < 12; ++k) { if (k % 3) continue; for (int q : {-1, 1}) { b.Plat(cx + q * k - 2, cy - k, 5); if (k > 3) b.Plat(cx + q * (k + 3) - 2, cy + k, 4); } }
}
void Tent(Builder& b, Rng& r, Spot s) {
    const int w = std::min(s.w, 34) / 2 * 2, x = s.x + (s.w - w) / 2, h = std::min(w / 2 - 2, s.high - 8);
    for (int i = 0; i < h; ++i) { b.Fill(x + i, s.g - 6 - i, 3, 1); b.Fill(x + w - 3 - i, s.g - 6 - i, 3, 1); }
    b.Clear(x + w / 2 - 2, s.g - 6 - h, 4, 2); b.Plat(x + w / 2 - 3, s.g - 5 - h, 6);
    for (int y = 4, k = 0; y < h + 4; y += 4, ++k) { const int in = std::max(2, y - 3); b.Plat(x + (k % 2 ? w / 2 + 1 : in + 2), s.g - y, std::max(4, w / 2 - in - 3)); if (r.Chance(.6f)) b.Plat(x + (k % 2 ? in + 3 : w - in - 7), s.g - y, 4); }
    b.Fill(x, s.g - 5, 2, 1); b.Fill(x + w - 2, s.g - 5, 2, 1);
}
void Ferris(Builder& b, Rng& r, Spot s) {
    const int rad = std::min({(s.w - 6) / 2, (s.high - 8) / 2, 18}), cx = s.x + s.w / 2, cy = s.g - rad - 5;
    if (rad < 8) return Columns(b, r, s);
    constexpr int turn[15] = {1000, 866, 500, 0, -500, -866, -1000, -866, -500, 0, 500, 866, 1000, 866, 500};  // whole numbers: the same map on every device
    for (int k = 0; k < 12; ++k) b.Plat(cx + (turn[k] * rad + 50500) / 1000 - 50 - 2, cy + (turn[(k + 9) % 12] * rad + 50500) / 1000 - 50, 5);
    b.Fill(cx - 2, cy - 1, 5, 2);
    for (int y = cy + 3, k = 0; y < s.g - 2; y += 4, ++k) b.Plat(cx + (k % 2 ? 0 : -6), y, 7);
    for (int y = cy - 4, k = 0; y > cy - rad + 2; y -= 4, ++k) b.Plat(cx + (k % 2 ? -7 : 1), y, 7);
}
void Rampart(Builder& b, Rng& r, Spot s) {
    const int h = Four(std::min(s.high - 4, r.Range(12, 20)));
    b.Fill(s.x, s.g - h, s.w, h);
    for (int y = s.g - h + 3; y < s.g; y += 8) b.Clear(s.x, y, s.w, 5);
    b.Clear(s.x, s.g - 5, s.w, 5);
    for (int x : {s.x + 3, s.x + s.w - 8}) for (int y = s.g - 4; y >= s.g - h; y -= 4) { b.Clear(x, y - 1, 5, 4); b.Plat(x, y, 5); }
    for (int x = s.x; x < s.x + s.w - 1; x += 4) if (b.rows[std::max(1, s.g - h)][std::min(b.w - 1, x)] == '#') b.Fill(x, s.g - h - 1, 2, 1);
}
void Keep(Builder& b, Rng& r, Spot s) {
    const int h = Four(std::min(s.high - 8, r.Range(28, 48))), w = std::min(s.w - 4, r.Range(15, 21)), x = s.x + (s.w - w) / 2;
    if (h < 12) return Rampart(b, r, s);
    b.Building(x, s.g - h, w, h);
    b.Fill(x - 2, s.g - h, 3, 2); b.Fill(x + w - 1, s.g - h, 3, 2);
    for (int k = x - 2; k < x + w + 2; k += 4) if (k < x + w / 2 - 3 || k > x + w / 2 + 2) b.Fill(k, s.g - h - 1, 2, 1);
    for (int y = 8; y < h - 4; y += 8) { b.Fill(x + w / 2, s.g - y - 3, 1, 3); b.Plat(x - 5, s.g - y - 4, 5); b.Plat(x + w, s.g - y, 5); }
}
// Trains one over another, on their bridges.
void Wagons(Builder& b, Rng& r, Spot s) {
    for (int y = s.g, k = 0; y > s.g - s.high + 8 && k < 3; y -= 13, ++k) {
        if (k) { b.Fill(s.x, y, s.w, 1); for (int x = s.x + 4; x < s.x + s.w - 4; x += 12) { b.Plat(x, y, 4); b.Plat(x - 1, y + 4, 6); b.Plat(x + 1, y + 8, 6); } }
        for (int x = s.x + r.Range(0, 4); x + 15 <= s.x + s.w; x += 17) {
            if (r.Chance(.18f)) continue;
            b.Fill(x, y - 7, 15, 7); b.Clear(x, y - 6, 15, 5); b.Fill(x, y - 6, 1, 2); b.Fill(x + 14, y - 6, 1, 2);
            b.Clear(x, y - 1, 15, 1); b.Plat(x + 5, y - 7, 4); b.Plat(x + 4, y - 3, 6);
            if (r.Chance(.5f)) b.Fill(x + 11, y - 2, 2, 2);
        }
    }
}
// A block of rooms with doors and hatches.
void Rooms(Builder& b, Rng& r, Spot s) {
    const int cols = std::max(1, s.w / 14), floors = std::clamp(std::min(r.Range(2, 5), s.high / 8), 1, 5), w = cols * 14 + 1;
    b.Fill(s.x, s.g - floors * 8, w, floors * 8);
    for (int f = 0; f < floors; ++f) for (int c = 0; c < cols; ++c) {
        const int x = s.x + 1 + c * 14, y = s.g - f * 8 - 7;
        b.Clear(x, y, 13, 7 - (f ? 0 : 0)); if (f) b.Fill(x, y + 7, 13, 1);
        b.Clear(x + 13, y + 3, 1, 4); if (c == 0) b.Clear(x - 1, y + 3, 1, 4);
        const int hatch = x + ((c + f) % 2 ? 2 : 7);
        b.Clear(hatch, y - 1, 4, 1); b.Plat(hatch, y - 1, 4); b.Plat(hatch - 1, y + 3, 6);
        const int other = x + ((c + f) % 2 ? 8 : 1);
        if (f) { const int down = x + ((c + f - 1) % 2 ? 2 : 7); b.Clear(down, y + 7, 4, 1); b.Plat(down, y + 7, 4); }
        if (r.Chance(.5f)) b.Fill(other + 1, y + 5, 2, 2); else b.Fill(other + 2, y + 6, 3, 1);
    }
}
void Coral(Builder& b, Rng& r, Spot s) {
    for (int x = s.x + 4; x + 6 < s.x + s.w; x += 13) {
        const int h = Four(std::min(s.high - 4, r.Range(12, 32)));
        b.Fill(x, s.g - h, 2, h - 4);
        for (int y = 4, k = r.Range(0, 1); y <= h; y += 4, ++k) {
            const int arm = r.Range(4, 6), at = k % 2 ? x + 2 : x - arm;
            b.Plat(at, s.g - y, arm); if (y % 8 == 0) b.Fill(k % 2 ? at + arm - 1 : at, s.g - y - 2, 1, 2);
        }
        Disc(b, x, s.g - h - 1, 4, 1); b.Plat(x + (r.Chance(.5f) ? 5 : -8), s.g - h, 5);
    }
}
void Dome(Builder& b, Rng& r, Spot s) {
    const int rx = std::min(s.w / 2 - 1, 15), ry = std::min({rx, s.high - 4, 14}), cx = s.x + s.w / 2;
    for (int dy = 0; dy <= ry; ++dy) for (int dx = -rx; dx <= rx; ++dx) {
        const float d = static_cast<float>(dx * dx) / (rx * rx) + static_cast<float>(dy * dy) / (ry * ry);
        if (d <= 1.02f && d > .74f) b.Fill(cx + dx, s.g - 1 - dy, 1, 1);
    }
    b.Clear(cx - rx, s.g - 5, 5, 5); b.Clear(cx + rx - 4, s.g - 5, 5, 5);
    b.Clear(cx - 2, s.g - 1 - ry, 5, 4); b.Plat(cx - 2, s.g - 1 - ry, 5);
    for (int y = 4, k = r.Range(0, 1); y < ry; y += 4, ++k) b.Plat(cx + (k % 2 ? -7 : 0), s.g - 1 - y, 8);
    b.Fill(cx - 1, s.g - 2, 3, 2);
}
void Pagoda(Builder& b, Rng& r, Spot s) {
    const int floors = std::clamp(std::min((s.high - 4) / 8, r.Range(2, 5)), 1, 5);
    int w = std::min(s.w - 8, 22) / 2 * 2;
    for (int f = 0; f < floors; ++f, w = std::max(10, w - 4)) {
        const int x = s.x + (s.w - w) / 2, y = s.g - 8 * (f + 1);
        b.Fill(x - 3, y, w + 6, 1); b.Fill(x - 4, y - 1, 2, 1); b.Fill(x + w + 2, y - 1, 2, 1);  // the roof turns up at its ends
        b.Fill(x, y + 1, 1, 3); b.Fill(x + w - 1, y + 1, 1, 3);
        const int hatch = x + (f % 2 ? 2 : w - 6);
        b.Plat(hatch, y, 4); b.Plat(hatch - 1, y + 4, 6); b.Plat(f % 2 ? x - 6 : x + w + 2, y + 4, 5);
    }
}
void Torii(Builder& b, Rng& r, Spot s) {
    for (int x = s.x + 2; x + 14 < s.x + s.w + 3; x += 17) {
        const int h = Four(std::min(s.high - 4, r.Range(12, 20)));
        b.Fill(x + 1, s.g - h, 2, h - 5); b.Fill(x + 10, s.g - h, 2, h - 5); b.Fill(x - 2, s.g - h - 1, 17, 1);
        for (int y = 4; y < h; y += 4) b.Plat(x + (y % 8 ? 3 : 4), s.g - y, y % 8 ? 7 : 5);
        b.Plat(x + 5, s.g - h - 1, 3);
    }
}
void Bamboo(Builder& b, Rng& r, Spot s) {
    for (int x = s.x + 3, k = 0; x + 3 < s.x + s.w; x += 7, ++k) {
        const int h = Four(std::min(s.high - 3, r.Range(16, 40)));
        for (int y = 4 + (k % 2 ? 0 : 0); y <= h; y += 4) if ((y / 4 + k) % 3) b.Plat(x - 2, s.g - y - (k % 2), 5);
        b.Fill(x, s.g - h, 1, std::max(1, h - 5));
    }
}
void Meadow(Builder& b, Rng& r, Spot s) {  // open ground: low cover and something to jump on
    for (int x = s.x + 2; x + 4 < s.x + s.w; x += r.Range(8, 12)) { const int h = r.Range(1, 2); b.Fill(x, s.g - h, r.Range(2, 4), h); }
    b.Pad(s.x + s.w / 2, s.g - 1);
}

using Maker = void (*)(Builder&, Rng&, Spot);
void Flat(Builder& b, Rng& r, Spot s) { House(b, r, s, false); }
void Gable(Builder& b, Rng& r, Spot s) { House(b, r, s, true); }

struct Piece { Maker make; int lo, hi; };
std::vector<Piece> PiecesOf(Place p) {
    switch (p) {
        case Place::Rome: return {{Aqueduct, 32, 42}, {Columns, 27, 38}, {Mound, 30, 40}, {Keep, 20, 24}, {Meadow, 14, 20}};
        case Place::City: return {{Flat, 16, 20}, {Flat, 16, 20}, {Rooms, 30, 44}, {Crane, 26, 32}, {Meadow, 12, 18}};
        case Place::Jungle: return {{Tree, 18, 22}, {Mound, 28, 38}, {Tree, 18, 22}, {Columns, 20, 28}, {Meadow, 12, 16}};
        case Place::Rocks: return {{Mound, 28, 40}, {Aqueduct, 32, 42}, {Mound, 24, 30}, {Columns, 20, 28}, {Containers, 26, 27}};
        case Place::Peaks: return {{Mound, 32, 44}, {Dome, 26, 32}, {Mound, 28, 36}, {Gable, 16, 20}, {Tree, 18, 20}};
        case Place::Station: return {{Capsule, 26, 28}, {Rooms, 30, 44}, {Capsule, 26, 28}, {Dome, 28, 32}};
        case Place::Desert: return {{Mound, 32, 44}, {Columns, 20, 30}, {Flat, 16, 20}, {Aqueduct, 32, 40}, {Meadow, 14, 20}};
        case Place::Clouds: return {{Windmill, 20, 24}, {Gable, 16, 20}, {Columns, 20, 28}, {Tree, 18, 22}, {Meadow, 12, 18}};
        case Place::Graves: return {{Gable, 18, 22}, {Tree, 16, 20}, {Rampart, 26, 34}, {Mound, 26, 32}, {Meadow, 12, 18}};
        case Place::Sweets: return {{Cake, 28, 36}, {Lollipop, 16, 18}, {Gable, 16, 20}, {Dome, 24, 30}, {Lollipop, 16, 18}};
        case Place::Harbor: return {{Containers, 26, 40}, {Galleon, 38, 40}, {Crane, 28, 34}, {Gable, 16, 20}, {Containers, 26, 27}};
        case Place::Clock: return {{Gears, 24, 30}, {Keep, 20, 24}, {Rooms, 30, 44}, {Gears, 24, 30}, {Silo, 20, 22}};
        case Place::Farm: return {{Gable, 18, 22}, {Silo, 20, 22}, {Windmill, 24, 28}, {Mound, 28, 36}, {Tree, 18, 22}, {Meadow, 16, 24}};
        case Place::Crystal: return {{Mound, 28, 36}, {Coral, 26, 30}, {Columns, 20, 28}};
        case Place::Circus: return {{Tent, 32, 36}, {Ferris, 34, 42}, {Tent, 28, 32}, {Wagons, 34, 36}, {Columns, 20, 28}, {Meadow, 14, 20}};
        case Place::Castle: return {{Keep, 22, 26}, {Rampart, 28, 40}, {Gable, 16, 20}, {Rampart, 28, 34}, {Tree, 18, 20}};
        case Place::Rail: return {{Wagons, 36, 54}, {Gable, 18, 22}, {Wagons, 36, 54}, {Silo, 20, 22}, {Crane, 28, 34}};
        case Place::Lab: return {{Rooms, 44, 58}, {Silo, 20, 22}, {Rooms, 30, 44}, {Capsule, 26, 28}, {Containers, 26, 27}};
        case Place::Reef: return {{Coral, 27, 40}, {Dome, 28, 32}, {Galleon, 38, 40}, {Coral, 27, 40}, {Mound, 28, 34}};
        default: return {{Pagoda, 26, 32}, {Torii, 19, 36}, {Bamboo, 24, 36}, {Pagoda, 26, 32}, {Tree, 18, 22}, {Mound, 28, 34}};
    }
}

// Fills a strip of ground with pieces, a small street between each two.
void Settle(Builder& b, Rng& r, Place place, int x0, int x1, int g, int high) {
    const auto pieces = PiecesOf(place);
    int last = -1;
    for (int x = x0; x < x1 - 14;) {
        int k = r.Range(0, static_cast<int>(pieces.size()) - 1);
        if (k == last) k = (k + 1) % static_cast<int>(pieces.size());
        last = k;
        const int w = std::min(r.Range(pieces[k].lo, pieces[k].hi), x1 - x);
        if (w >= pieces[k].lo) pieces[k].make(b, r, {x, w, g, high}); else Meadow(b, r, {x, w, g, high});
        const int street = r.Range(4, 8);
        if (x + w + street < x1) b.Pad(x + w + street / 2, g - 1);
        x += w + street;
    }
}
// Floating neighbourhoods, so the sky has places to go to.
void Heights(Builder& b, Rng& r, Place place, int x0, int x1, int g, int top) {
    const bool hard = place == Place::Station || place == Place::Lab || place == Place::City || place == Place::Clock || place == Place::Rail;
    for (int y = g - r.Range(48, 54); y > top + 22; y -= r.Range(38, 44)) {
        for (int x = x0 + r.Range(2, 14); x < x1 - 24;) {
            const int w = std::min(r.Range(24, 42), x1 - x), at = y + r.Range(-4, 4);
            if (hard) { b.Fill(x, at, w, 2); for (int k = x + 3; k + 4 < x + w; k += 11) b.Plat(k, at, 4), b.Clear(k, at + 1, 4, 1); }
            else { Island(b, x, at, w, r.Range(4, 7)); }
            Settle(b, r, place, x + 1, x + w - 1, at, 24);
            x += w + r.Range(9, 18);
        }
    }
}
// Tunnels under the ground with a way up every now and then.
void Cellars(Builder& b, Rng& r, int x0, int x1, int g, int floor) {
    for (int y = floor - 1; y - 6 > g; y -= 8) {
        Tunnel(b, x0, y, x1 - x0, 5);
        for (int x = x0 + r.Range(10, 20); x < x1 - 8; x += r.Range(18, 30)) { const int h = r.Range(2, 3); b.Fill(x, y - h + 1, r.Range(2, 3), h); }
    }
    for (int x = x0 + r.Range(6, 14); x < x1 - 8; x += r.Range(26, 38)) Shaft(b, x, g, floor - 1, 5);
}
// Air that nobody can reach becomes rock.
void Seal(Builder& b, int x, int y) {
    std::vector<char> open(static_cast<size_t>(b.w) * b.h, 0); std::vector<std::pair<int, int>> stack{{x, y}};
    while (!stack.empty()) {
        const auto [cx, cy] = stack.back(); stack.pop_back();
        if (cx < 0 || cy < 0 || cx >= b.w || cy >= b.h || open[cy * b.w + cx] || b.rows[cy][cx] == '#') continue;
        open[cy * b.w + cx] = 1;
        stack.push_back({cx + 1, cy}); stack.push_back({cx - 1, cy}); stack.push_back({cx, cy + 1}); stack.push_back({cx, cy - 1});
    }
    for (int yy = 1; yy < b.h - 1; ++yy) for (int xx = 1; xx < b.w - 1; ++xx) if (!open[yy * b.w + xx]) b.rows[yy][xx] = '#';
}

struct World { const char* name; const char* tagline; Theme theme; Place place; int w, h, ground; uint32_t seed; };

// A whole world: the same pieces, with something unique in the middle.
Arena Make(const World& v, void (*heart)(Builder&, Rng&, int cx, int g)) {
    Builder b(v.w, v.h); Rng r(v.seed);
    const int floor = b.h - 2, g = floor - v.ground, half = b.w / 2;
    if (v.ground) { b.Fill(1, g, b.w - 2, v.ground); Cellars(b, r, 3, half + 1, g, floor); }
    Settle(b, r, v.place, 3, half - 34, g, 42);
    Heights(b, r, v.place, 2, half - 26, g, 4);
    Scatter(b, v.seed + 3, 2, half - 2, 9, g - 5, 58);
    b.Mirror();
    b.Clear(half - 30, 1, 60, g - 1);
    heart(b, r, half, g);
    Scatter(b, v.seed + 5, half - 32, half + 32, 9, g - 5, 64);
    for (int x : {half - 31, half + 31}) b.Pad(x, g - 1);
    Seal(b, half - 31, g - 2);
    return Finish(b, v.name, v.tagline, v.theme, 20, {half - 92, std::max(0, b.h - 96), 184, std::min(96, b.h)});
}

void HarborHeart(Builder& b, Rng& r, int cx, int g) {  // the great ship, with its hold and three masts
    for (int i = 0; i < 13; ++i) b.Fill(cx - 27 + (12 - i), g - 1 - i, 54 - (12 - i) * 2, 1);
    b.Clear(cx - 20, g - 11, 40, 5); b.Clear(cx - 14, g - 5, 28, 4); b.Clear(cx - 27, g - 11, 8, 4); b.Clear(cx + 19, g - 11, 8, 4);
    for (int x : {cx - 10, cx + 6}) Shaft(b, x, g - 13, g - 2, 4);
    b.Plat(cx - 30, g - 4, 8); b.Plat(cx + 22, g - 4, 8); b.Plat(cx - 31, g - 8, 5); b.Plat(cx + 26, g - 8, 5);
    b.Fill(cx + 14, g - 18, 14, 1); b.Fill(cx - 27, g - 16, 6, 1); b.Plat(cx + 8, g - 17, 6); b.Plat(cx + 18, g - 18, 4);
    for (int m : {cx - 16, cx, cx + 16}) for (int y = 18, k = 0; y < 62; y += 4, ++k) b.Plat(m - (k % 2 ? 6 : 1), g - y - 4, 7);
    b.Fill(cx - 3, g - 68, 7, 1); (void)r;
}
void ClockHeart(Builder& b, Rng& r, int cx, int g) {  // the tower: two gears, the dial and the bell
    b.Building(cx - 13, g - 56, 26, 56);
    for (int y = 12; y < 50; y += 16) { Disc(b, cx, g - y, 5, 4); b.Clear(cx - 1, g - y, 3, 1); }
    for (int i = 0; i < 7; ++i) b.Fill(cx - 15 + i, g - 57 - i, 30 - i * 2, 1);
    b.Clear(cx - 3, g - 64, 6, 9); b.Plat(cx - 3, g - 56, 6); b.Plat(cx - 4, g - 60, 8); b.Fill(cx - 2, g - 72, 4, 3); b.Plat(cx - 6, g - 66, 4); b.Plat(cx + 2, g - 68, 5);
    for (int q : {-1, 1}) { Disc(b, cx + q * 23, g - 30, 6, 6); Disc(b, cx + q * 23, g - 30, 3, 3, '.'); b.Clear(cx + q * 23 - 6, g - 31, 13, 3); b.Plat(cx + q * 23 - 2, g - 28, 5); }
    (void)r;
}
void FarmHeart(Builder& b, Rng& r, int cx, int g) {  // the big red barn and the giant pumpkin on its roof
    b.Building(cx - 18, g - 24, 36, 24);
    for (int i = 0; i < 9; ++i) b.Fill(cx - 20 + i * 2, g - 25 - i, 40 - i * 4, 1);
    b.Clear(cx - 12, g - 28, 24, 4); b.Clear(cx - 3, g - 34, 6, 7); b.Plat(cx - 3, g - 28, 6); b.Plat(cx - 4, g - 32, 8); b.Plat(cx - 10, g - 24, 4); b.Plat(cx + 6, g - 24, 4);
    Disc(b, cx, g - 47, 9, 6); Disc(b, cx, g - 47, 6, 4, '.'); b.Clear(cx - 10, g - 48, 21, 3); b.Plat(cx - 2, g - 53, 5); b.Plat(cx - 3, g - 45, 6);
    b.Fill(cx - 28, g - 3, 6, 3); b.Fill(cx + 22, g - 3, 6, 3); (void)r;
}
void CircusHeart(Builder& b, Rng& r, int cx, int g) {  // the main tent, with its trapezes
    Tent(b, r, {cx - 25, 50, g, 60});
    for (int i = 0; i < 22; ++i) { b.Fill(cx - 28 + i, g - 8 - i, 3, 1); b.Fill(cx + 25 - i, g - 8 - i, 3, 1); }
    for (int y = 6; y < 28; y += 4) { const int in = std::max(3, y - 5); b.Plat(cx - 24 + in, g - y, 5); b.Plat(cx + 19 - in, g - y, 5); }
    b.Plat(cx - 4, g - 30, 8); b.Fill(cx - 7, g - 38, 14, 1); b.Plat(cx - 2, g - 38, 4); b.Plat(cx - 6, g - 34, 12);
}
void CastleHeart(Builder& b, Rng& r, int cx, int g) {  // throne room between two towers
    b.Building(cx - 26, g - 44, 12, 44); b.Building(cx + 14, g - 44, 12, 44); b.Building(cx - 13, g - 28, 26, 28);
    for (int x = cx - 27; x < cx + 27; x += 4) b.Fill(x, g - ((x > cx - 14 && x < cx + 12) ? 29 : 45), 2, 1);
    b.Plat(cx - 14, g - 36, 28); b.Plat(cx - 14, g - 44, 28); b.Fill(cx - 3, g - 2, 6, 2); b.Fill(cx - 2, g - 4, 1, 2); b.Fill(cx + 1, g - 4, 1, 2);
    b.Clear(cx - 2, g - 29, 4, 1); (void)r;
}
void RailHeart(Builder& b, Rng& r, int cx, int g) {  // the grand station: platforms and a locomotive on the roof
    b.Building(cx - 26, g - 20, 52, 20); Wagons(b, r, {cx - 26, 52, g - 21, 12});
    Disc(b, cx, g - 40, 7, 6); Disc(b, cx, g - 40, 4, 3, '.'); b.Clear(cx - 8, g - 41, 17, 3); b.Plat(cx - 2, g - 46, 5); b.Plat(cx - 2, g - 38, 5);
    b.Plat(cx - 20, g - 34, 9); b.Plat(cx + 11, g - 34, 9);
}
void LabHeart(Builder& b, Rng& r, int cx, int g) {  // the reactor
    Rooms(b, r, {cx - 29, 28, g, 34}); Rooms(b, r, {cx + 1, 28, g, 34});
    b.Fill(cx - 12, g - 60, 24, 2); Disc(b, cx, g - 50, 10, 9); Disc(b, cx, g - 50, 7, 6, '.'); b.Clear(cx - 11, g - 51, 23, 3); b.Plat(cx - 3, g - 47, 7); b.Plat(cx - 2, g - 59, 5); b.Plat(cx - 2, g - 41, 5); b.Clear(cx - 2, g - 43, 5, 2); b.Clear(cx - 2, g - 58, 5, 2); b.Plat(cx - 2, g - 55, 5);
}
void ReefHeart(Builder& b, Rng& r, int cx, int g) {  // the palace under the great dome
    const int rx = 28, ry = 30;
    for (int dy = 0; dy <= ry; ++dy) for (int dx = -rx; dx <= rx; ++dx) { const float d = static_cast<float>(dx * dx) / (rx * rx) + static_cast<float>(dy * dy) / (ry * ry); if (d <= 1.02f && d > .86f) b.Fill(cx + dx, g - 1 - dy, 1, 1); }
    b.Clear(cx - rx, g - 6, 6, 6); b.Clear(cx + rx - 5, g - 6, 6, 6); b.Clear(cx - 3, g - 32, 7, 6); b.Plat(cx - 3, g - 31, 7); b.Plat(cx - 4, g - 27, 9);
    Pagoda(b, r, {cx - 13, 26, g, 22}); b.Clear(cx - 24, g - 18, 4, 4); b.Clear(cx + 21, g - 18, 4, 4); b.Plat(cx - 25, g - 14, 8); b.Plat(cx + 18, g - 14, 8); b.Plat(cx - 22, g - 10, 6); b.Plat(cx + 17, g - 10, 6);
}
void DojoHeart(Builder& b, Rng& r, int cx, int g) {  // the pagoda of seven roofs
    for (int f = 0, w = 40; f < 7; ++f, w -= 4) {
        const int x = cx - w / 2, y = g - 8 * (f + 1);
        b.Fill(x - 4, y, w + 8, 1); b.Fill(x - 5, y - 1, 2, 1); b.Fill(x + w + 3, y - 1, 2, 1); b.Fill(x, y + 1, 1, 3); b.Fill(x + w - 1, y + 1, 1, 3);
        for (int hatch : {f % 2 ? x + 3 : cx - 6, f % 2 ? x + w - 7 : cx + 2}) { b.Plat(hatch, y, 4); b.Plat(hatch - 1, y + 4, 6); }
        b.Plat(x - 8, y + 4, 5); b.Plat(x + w + 3, y + 4, 5);
        if (f % 2 == 0) b.Fill(cx - 1, y + 6, 2, 2);
    }
    b.Fill(cx - 1, g - 64, 2, 7); (void)r;
}

}  // namespace

// Crystal is different: everything is rock, and people live in its bubbles.
Arena CrystalCaves(int w, int h) {
    Builder b(w, h); Rng r(88117);
    const int half = b.w / 2;
    b.Fill(0, 0, b.w, b.h);
    struct Cave { int x, y, rx, ry; };
    std::vector<Cave> caves;
    for (int row = 0; row < h / 27; ++row) for (int col = 0; col < (w / 2 + 10) / 31; ++col) {
        const Cave c{16 + col * 31 + (row % 2 ? 13 : 0) + r.Range(-3, 3), 17 + row * 26 + r.Range(-2, 2), r.Range(14, 18), r.Range(9, 12)};
        if (c.x - c.rx < 2 || c.x > half + 6) continue;
        caves.push_back(c);
    }
    auto tunnel = [&](const Cave& a, const Cave& c) {  // walks a brush of six from one cave to the other
        const int n = std::max(std::abs(a.x - c.x), std::abs(a.y - c.y));
        for (int i = 0; i <= n; ++i) b.Clear(a.x + (c.x - a.x) * i / n - 3, a.y + (c.y - a.y) * i / n - 3, 6, 6);
    };
    for (const Cave& c : caves) Disc(b, c.x, c.y, c.rx, c.ry, '.');
    for (size_t i = 0; i < caves.size(); ++i) for (size_t k = i + 1; k < caves.size(); ++k) {
        const int dx = std::abs(caves[i].x - caves[k].x), dy = std::abs(caves[i].y - caves[k].y);
        if ((dy < 9 && dx < 44) || (dy > 16 && dy < 34 && dx < 22 && r.Chance(.8f))) tunnel(caves[i], caves[k]);
    }
    b.Fill(0, 0, b.w, 1); b.Fill(0, 0, 1, b.h); b.Fill(0, b.h - 2, b.w, 2);
    // Crystals: floors, points from above and columns from below.
    for (const Cave& c : caves) {
        for (int k = 0; k < 3; ++k) { const int x = c.x + r.Range(-c.rx + 4, c.rx - 5), h = r.Range(2, 4); for (int i = 0; i < h; ++i) b.Fill(x + i / 2, c.y - c.ry + i, 3 - i / 2, 1); }
        if (r.Chance(.6f)) b.Fill(c.x + r.Range(-6, 4), c.y + c.ry - 3, 2, 3);
        b.Pad(c.x + r.Range(-3, 3), c.y + c.ry - 1);
    }
    for (int y = b.h - 6; y > 6; y -= 4) for (int x = 3 + (y / 4 % 2 ? 5 : 0); x < half; x += 10) if (r.Chance(.8f)) {
        const int len = r.Range(5, 7); bool open = true;
        for (int yy = y - 2; yy <= y + 1 && open; ++yy) for (int xx = x; xx < x + len && open; ++xx) open = xx < b.w && b.rows[yy][xx] == '.';
        if (open) b.Plat(x, y, len);
    }
    // Every spot of the map needs a step: ledges on the sides of the shafts too.
    for (int y = b.h - 8; y > 6; y -= 4) for (int x = 2; x < half - 4; ++x) if (b.rows[y][x] == '.' && b.rows[y][x - 1] == '#') {
        int len = 0; while (len < 8 && b.rows[y][x + len] == '.') ++len;
        if (len >= 3 && len < 8) b.Plat(x, y, std::min(len, 4));
    }
    b.Mirror();
    Seal(b, caves.front().x, caves.front().y);
    return Finish(b, "Cavernas de Cristal", "Burbujas de roca y túneles", Theme::Crystal, 20, {half - 92, b.h - 96, 184, 96});
}

Arena Finish(Builder& b, const char* name, const char* tagline, Theme theme, int spawnX, Heart heart) {
    Arena a;
    a.map.name = name;
    a.map.rows = std::move(b.rows);
    a.map.playerSpawn = {static_cast<float>(spawnX * cfg::TILE), static_cast<float>((b.h - 4) * cfg::TILE)};
    a.map.botSpawns = {a.map.playerSpawn};
    a.theme = theme;
    a.tagline = tagline;
    a.heart = heart;
    return a;
}

// Puts an arena in the middle of a much larger one of the same kind.
Arena Grow(const Builder& c, int side, int up, int ground, Place place, uint32_t seed, const char* name, const char* tagline, Theme theme, int spawnX) {
    Builder b(c.w + side * 2, c.h + up); Rng r(seed);
    const int floor = b.h - 2, g = floor - ground;
    if (ground) b.Fill(1, g, b.w - 2, ground);
    for (int y = 1; y < c.h; ++y) for (int x = 0; x < c.w; ++x) {
        const char t = c.rows[y][x == 0 ? 1 : x == c.w - 1 ? c.w - 2 : x];
        b.rows[y + up][x + side] = (x == 0 || x == c.w - 1) && t == 'J' ? '.' : t;
    }
    // If the old one ended in a cliff, steps go down from it, with its galleries.
    int edge = g;
    for (int y = up + 2; y + 3 < g; ++y) if (c.rows[y - up][1] == '#' && c.rows[y - up + 1][1] == '#' && c.rows[y - up + 2][1] == '#') { edge = y; break; }
    const int steps = (g - edge + 3) / 4, slope = steps * 4;
    for (int i = 0; i < steps; ++i) b.Fill(side - (i + 1) * 4, edge + i * 4 + 4, 4, std::max(0, g - edge - i * 4 - 4));
    for (int y = edge + 4; y < g; ++y) if (c.rows[y - up][1] != '#') for (int x = side - slope; x < side; ++x) b.rows[y][x] = c.rows[y - up][1] == '=' && x > side - 5 ? '=' : '.';
    if (ground > 7) Cellars(b, r, 3, side + 5, g, floor);
    Settle(b, r, place, 3, side - slope - 3, g, std::min(42, g - 8));
    Heights(b, r, place, 2, side - 4, g, 4);
    b.Pad(side - slope - 2, g - 1);
    Scatter(b, seed + 1, 2, side - 1, 9, g - 5, 58);
    for (auto& row : b.rows) for (int x = 0; x < side; ++x) row[b.w - 1 - x] = row[x];
    if (up > 12) {
        if (up > 30) Heights(b, r, place, side, side + c.w, up + 40, 4);
        Scatter(b, seed + 2, side - 1, side + c.w + 1, 9, up + 6, 60);
    }
    Seal(b, side - slope - 2, g - 2);
    return Finish(b, name, tagline, theme, spawnX, {side, up, c.w, c.h});
}

world::Map MapFor(const Arena& a, bool whole) {
    const Heart& h = a.heart;
    if (whole || h.w < 20) return a.map;
    world::Map m = a.map;
    m.rows.clear();
    for (int y = h.y; y < h.y + h.h; ++y) m.rows.push_back(a.map.rows[y].substr(static_cast<size_t>(h.x), static_cast<size_t>(h.w)));
    m.rows.front().assign(m.rows.front().size(), '#');
    for (auto& row : m.rows) row.front() = row.back() = '#';
    m.playerSpawn = {static_cast<float>(h.w / 2 * cfg::TILE), static_cast<float>((h.h - 4) * cfg::TILE)};
    m.botSpawns = {m.playerSpawn};
    return m;
}

// Steps that were missing to reach every place, found by "ArenaRoyaleTest escalones".
void AddLedges(std::vector<Arena>& arenas) {
    struct Ledge { uint8_t arena, len; int16_t x, y; };
    static constexpr Ledge ledges[] = {
#include "royale/ArenaLedges.inc"
    };
    for (const Ledge& l : ledges) {
        auto& rows = arenas[l.arena].map.rows;
        for (int x = l.x; x < l.x + l.len; ++x) if (rows[l.y][x] == '.') rows[l.y][x] = '=';
    }
}

// Solid blocks in the middle of the big falls, found by "ArenaRoyaleTest apoyos".
void AddRests(std::vector<Arena>& arenas) {
    struct Rest { uint8_t arena, len; int16_t x, y; };
    static constexpr Rest rests[] = {
#include "royale/ArenaRests.inc"
        {255, 0, 0, 0}};
    for (const Rest& r : rests) if (r.arena < arenas.size()) for (int x = r.x; x < r.x + r.len; ++x) arenas[r.arena].map.rows[r.y][x] = '#';
}

// The same two kinds of help for the giant ones.
void AddGiantSteps(Arena& arena, int index) {
    struct Step { uint8_t arena, len; int16_t x, y; };
    static constexpr Step ledges[] = {
#include "royale/GiantLedges.inc"
        {255, 0, 0, 0}};
    static constexpr Step rests[] = {
#include "royale/GiantRests.inc"
        {255, 0, 0, 0}};
    auto& rows = arena.map.rows;
    for (const Step& s : ledges) if (s.arena == index) for (int x = s.x; x < s.x + s.len; ++x) if (rows[s.y][x] == '.') rows[s.y][x] = '=';
    for (const Step& s : rests) if (s.arena == index) for (int x = s.x; x < s.x + s.len; ++x) rows[s.y][x] = '#';
}

void AddWorlds(std::vector<Arena>& arenas) {
    arenas.push_back(Make({"Puerto Pirata", "Muelles, grúas y un galeón gigante", Theme::Harbor, Place::Harbor, 392, 128, 0, 5011}, HarborHeart));
    arenas.push_back(Make({"Torre del Reloj", "Engranes que nunca se detienen", Theme::Clock, Place::Clock, 368, 140, 0, 5023}, ClockHeart));
    arenas.push_back(Make({"Granja Loca", "Graneros, molinos y una calabaza", Theme::Farm, Place::Farm, 400, 126, 10, 5039}, FarmHeart));
    arenas.push_back(CrystalCaves());
    arenas.push_back(Make({"Gran Circo", "Carpas, trapecios y una gran rueda", Theme::Circus, Place::Circus, 384, 130, 0, 5051}, CircusHeart));
    arenas.push_back(Make({"Castillo Real", "Murallas, torres y mazmorras", Theme::Castle, Place::Castle, 400, 138, 18, 5077}, CastleHeart));
    arenas.push_back(Make({"Cementerio de Trenes", "Vagones apilados en tres vías", Theme::Rail, Place::Rail, 408, 126, 10, 5081}, RailHeart));
    arenas.push_back(Make({"Laboratorio 51", "Salas, ductos y un reactor", Theme::Lab, Place::Lab, 376, 138, 18, 5099}, LabHeart));
    arenas.push_back(Make({"Ciudad Sumergida", "Domos y corales bajo el mar", Theme::Reef, Place::Reef, 392, 134, 0, 5101}, ReefHeart));
    arenas.push_back(Make({"Templo del Dragón", "Pagodas entre bosques de bambú", Theme::Dojo, Place::Dojo, 400, 140, 10, 5113}, DojoHeart));
}

}  // namespace ac::royale
