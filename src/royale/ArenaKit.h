#pragma once
// Pieces that the arenas of the game are built with.
#include "royale/Arenas.h"

#include <algorithm>
#include <cstdlib>

namespace ac::royale {

struct Builder {
    std::vector<std::string> rows;
    int w, h;
    Builder(int width, int height) : rows(height, std::string(width, '.')), w(width), h(height) {
        Fill(0, 0, w, 1); Fill(0, 0, 1, h); Fill(w - 1, 0, 1, h); Fill(0, h - 2, w, 2);
    }
    void Fill(int x, int y, int rw, int rh, char c = '#') {
        for (int yy = std::max(0, y); yy < std::min(h, y + rh); ++yy)
            for (int xx = std::max(0, x); xx < std::min(w, x + rw); ++xx) rows[yy][xx] = c;
    }
    void Clear(int x, int y, int rw, int rh) { Fill(x, y, rw, rh, '.'); }
    void Plat(int x, int y, int len) { Fill(x, y, len, 1, '='); }
    void Pad(int x, int y) { if (x > 0 && y > 0 && x < w && y < h) rows[y][x] = 'J'; }
    // Mirrors the left half onto the right one.
    void Mirror() {
        for (auto& row : rows) for (int x = 0; x < w / 2; ++x) row[w - 1 - x] = row[x];
    }
    // A hollow building: thin walls, platforms every four tiles and open doors.
    void Building(int x, int y, int bw, int bh) {
        Fill(x, y, bw, bh);
        Clear(x + 1, y + 1, bw - 2, bh - 1);
        for (int fy = y + bh - 4; fy > y + 1; fy -= 4) Plat(x + 1, fy, bw - 2);
        for (int fy = y + bh; fy > y + 3; fy -= 8) {
            Clear(x, fy - 3, 1, 3);
            Clear(x + bw - 1, fy - 3, 1, 3);
        }
        Plat(x + bw / 2 - 2, y, 4);  // hatch to the roof
    }
};

// Corridors under the ground, joined to the surface by shafts with platforms.
inline void Tunnel(Builder& b, int x, int y, int len, int high = 5) { b.Clear(x, y - high + 1, len, high); }
inline void Shaft(Builder& b, int x, int top, int bottom, int wide = 5) {
    b.Clear(x, top, wide, bottom - top + 1);
    for (int y = top; y <= bottom; y += 4) b.Plat(x, y, wide);
}
// Fills open air with ledges every four rows, so no place becomes a dead end.
inline void Scatter(Builder& b, uint32_t seed, int x0, int x1, int top, int bottom, int density) {
    Rng rng(seed);
    for (int y = bottom, row = 0; y >= top; y -= 4, ++row)
        for (int x = x0 + (row % 2 ? 5 : 0); x < x1; x += 11) {
            if (rng.Range(0, 99) >= density) continue;
            const int len = rng.Range(6, 9), at = x + rng.Range(0, 2);
            bool open = at + len < x1;
            for (int yy = y - 3; yy <= y + 2 && open; ++yy) for (int xx = at - 1; xx <= at + len && open; ++xx)
                open = yy > 0 && yy < b.h && xx > 0 && xx < b.w && b.rows[yy][xx] == '.';
            if (open) b.Plat(at, y, len);
        }
}

// What the surroundings of an arena are made of.
enum class Place { Rome, City, Jungle, Rocks, Peaks, Station, Desert, Clouds, Graves, Sweets, Harbor, Clock, Farm, Crystal, Circus, Castle, Rail, Lab, Reef, Dojo };

Arena Finish(Builder& b, const char* name, const char* tagline, Theme theme, int spawnX, Heart heart = {});
Arena Grow(const Builder& core, int side, int up, int ground, Place place, uint32_t seed, const char* name, const char* tagline, Theme theme, int spawnX);
void AddWorlds(std::vector<Arena>& arenas);
void AddLedges(std::vector<Arena>& arenas);
void AddRests(std::vector<Arena>& arenas);
void AddGiantSteps(Arena& arena, int index);
Arena CrystalCaves(int w = 376, int h = 140);

}  // namespace ac::royale
