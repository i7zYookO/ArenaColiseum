#include "royale/Arenas.h"

#include "core/Config.h"
#include "world/Collision.h"

#include <algorithm>
#include <climits>
#include <cstdlib>

namespace ac::royale {
namespace {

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

Arena Finish(Builder& b, const char* name, const char* tagline, Theme theme, int spawnX) {
    Arena a;
    a.map.name = name;
    a.map.rows = std::move(b.rows);
    a.map.playerSpawn = {static_cast<float>(spawnX * cfg::TILE), static_cast<float>((b.h - 4) * cfg::TILE)};
    a.map.botSpawns = {a.map.playerSpawn};
    a.theme = theme;
    a.tagline = tagline;
    return a;
}

Arena GoldenColosseum() {
    Builder b(176, 72);
    const int floor = b.h - 2;
    // Stands: wide steps with a gallery running underneath.
    for (int i = 0; i < 9; ++i) b.Fill(1, floor - 4 * (i + 1), 46 - i * 5, 4);
    b.Clear(1, floor - 4, 46, 4);
    b.Clear(1, floor - 14, 24, 5);
    b.Clear(9, floor - 9, 4, 5); b.Plat(8, floor - 4, 6); b.Plat(9, floor - 8, 4);
    b.Clear(25, floor - 14, 6, 2);
    // Columns and balconies over the sand.
    for (int x : {54, 66, 78}) {
        b.Fill(x, floor - 12, 2, 9);
        b.Plat(x - 4, floor - 4, 10);
        b.Plat(x - 4, floor - 8, 10);
        b.Plat(x - 5, floor - 13, 12);
    }
    b.Plat(48, floor - 21, 14); b.Plat(66, floor - 25, 12); b.Plat(50, floor - 29, 14);
    b.Plat(64, floor - 33, 14); b.Plat(46, floor - 37, 18);
    for (int i = 0; i < 4; ++i) b.Plat(60 + i * 2, floor - 17 - i * 4, 6);
    b.Pad(50, floor - 1); b.Pad(73, floor - 1);
    // Emperor's box.
    b.Fill(80, floor - 40, 8, 2); b.Plat(74, floor - 36, 8);
    b.Fill(4, floor - 48, 14, 2); b.Plat(18, floor - 44, 10); b.Plat(30, floor - 41, 15); b.Plat(6, floor - 40, 10);
    b.Mirror();
    b.Plat(80, floor - 4, 16); b.Plat(82, floor - 8, 12); b.Plat(80, floor - 17, 16); b.Plat(82, floor - 13, 12);
    b.Plat(80, floor - 21, 16); b.Pad(88, floor - 1);
    return Finish(b, "Coliseo Dorado", "Gradas, galerías y arena abierta", Theme::Colosseum, 60);
}

Arena NeonCity() {
    Builder b(196, 84);
    const int floor = b.h - 2;
    struct T { int x, w, h; };
    for (T t : {T{8,18,32}, T{34,16,48}, T{58,22,24}, T{88,20,60}, T{116,18,36}, T{142,16,52}, T{166,20,28}})
        b.Building(t.x, floor - t.h, t.w, t.h);
    // Walkways between towers, offset so that every gap offers several heights.
    for (int i = 0; i < 7; ++i) {
        const int x[] = {26, 50, 80, 108, 134, 158, 186};
        const int gap[] = {8, 8, 8, 8, 8, 8, 8};
        for (int k = 0; k < 13; ++k) if ((k + i) % 3) b.Plat(x[i] + (k % 2 ? 0 : 3), floor - 4 - k * 4, gap[i] - 3);
        b.Pad(x[i] + 3, floor - 1);
    }
    b.Plat(60, floor - 28, 18); b.Plat(56, floor - 32, 8); b.Plat(70, floor - 36, 12); b.Plat(58, floor - 40, 10); b.Plat(72, floor - 44, 12);
    b.Plat(12, floor - 36, 10); b.Plat(18, floor - 40, 12); b.Plat(118, floor - 40, 12); b.Plat(126, floor - 44, 12);
    b.Plat(168, floor - 32, 14); b.Plat(160, floor - 36, 10); b.Plat(172, floor - 40, 10);
    b.Pad(68, floor - 25); b.Pad(176, floor - 29); b.Pad(16, floor - 33);
    return Finish(b, "Ciudad Neón", "Torres huecas unidas por pasarelas", Theme::Neon, 30);
}

Arena JungleTemple() {
    Builder b(180, 84);
    const int floor = b.h - 2;
    // Stepped pyramid with chambers inside.
    for (int i = 0; i < 11; ++i) b.Fill(56 + i * 3, floor - 4 * (i + 1), 34 - i * 3 + 1, 4);
    b.Clear(62, floor - 4, 28, 4);
    b.Clear(68, floor - 12, 22, 5); b.Clear(76, floor - 24, 14, 6);
    b.Clear(56, floor - 4, 8, 4);
    b.Clear(82, floor - 40, 8, 38);
    for (int y = floor - 4; y > floor - 44; y -= 4) b.Plat(82, y, 8);
    b.Clear(60, floor - 12, 10, 4); b.Clear(70, floor - 22, 8, 4);
    // Giant trees: a trunk with branches at both sides.
    for (int x : {10, 28, 45}) {
        const int top = x == 28 ? 44 : 34;
        b.Fill(x, floor - top, 3, top - 4);
        for (int y = 4, side = 0; y <= top; y += 4, ++side) {
            b.Plat(side % 2 ? x + 3 : x - 7, floor - y, 7);
            if (y % 8 == 0) b.Plat(side % 2 ? x - 5 : x + 3, floor - y, 5);
        }
        b.Plat(x - 6, floor - top - 1, 15);
    }
    b.Plat(17, floor - 30, 9); b.Plat(35, floor - 26, 8); b.Plat(36, floor - 40, 9);
    b.Plat(52, floor - 37, 9); b.Plat(63, floor - 41, 8); b.Plat(56, floor - 46, 10); b.Plat(70, floor - 48, 12);
    b.Plat(44, floor - 50, 12); b.Plat(30, floor - 53, 11);
    b.Pad(20, floor - 1); b.Pad(38, floor - 1); b.Pad(58, floor - 1);
    b.Mirror();
    b.Fill(84, floor - 45, 12, 1, '='); b.Pad(90, floor - 1);
    return Finish(b, "Templo de la Selva", "Una pirámide entre árboles gigantes", Theme::Jungle, 20);
}

Arena VolcanoForge() {
    Builder b(188, 76);
    const int floor = b.h - 2;
    // Rock shelves above lava lakes.
    b.Fill(1, floor - 6, 26, 6); b.Fill(1, floor - 14, 12, 8); b.Clear(3, floor - 10, 11, 4); b.Plat(10, floor - 10, 6);
    b.Fill(27, floor - 1, 24, 1, '~');
    b.Fill(36, floor - 8, 5, 8); b.Plat(29, floor - 8, 5); b.Plat(43, floor - 9, 6);
    b.Fill(51, floor - 10, 20, 10); b.Clear(55, floor - 5, 12, 4); b.Clear(51, floor - 5, 5, 4); b.Plat(63, floor - 10, 3); b.Clear(63, floor - 9, 3, 5); b.Plat(63, floor - 5, 3);
    b.Fill(71, floor - 1, 23, 1, '~');
    b.Plat(73, floor - 6, 6); b.Plat(82, floor - 9, 6); b.Plat(76, floor - 13, 7);
    // Chains of anvils (solid cover) and hanging bridges.
    for (int lvl = 0; lvl < 8; ++lvl) {
        const int y = floor - 17 - lvl * 5;
        const int shift = lvl % 2 ? 9 : 0;
        for (int x = 6 + shift; x < 88; x += 18) {
            b.Plat(x, y + 1, 11);
            if ((x / 18 + lvl) % 3 == 0) b.Fill(x + 4, y - 1, 3, 2);
        }
        for (int x = 1 + shift; x < 90; x += 18) b.Plat(x, y + 4, 5);
    }
    b.Pad(22, floor - 7); b.Pad(53, floor - 11); b.Pad(38, floor - 9);
    b.Mirror();
    b.Fill(90, floor - 4, 8, 4); b.Plat(88, floor - 13, 12); b.Pad(94, floor - 5);
    return Finish(b, "Forja Volcánica", "Puentes colgantes sobre lava", Theme::Volcano, 10);
}

Arena FrozenPeaks() {
    Builder b(156, 104);
    const int floor = b.h - 2;
    // Two mountains made of shelves; the valley between them climbs in zigzag.
    for (int i = 0; i < 20; ++i) {
        const int half = 26 - i;
        b.Fill(36 - half, floor - 4 * (i + 1), half * 2, 4);
    }
    // Caves crossing the mountain at three heights.
    for (int k = 0; k < 3; ++k) {
        const int y = floor - 4 - k * 20;
        b.Clear(8, y, 56, 4);
        b.Clear(34 + (k % 2 ? -10 : 8), y - 16, 4, 17);
        for (int yy = y; yy > y - 17; yy -= 4) b.Plat(34 + (k % 2 ? -10 : 8), yy, 4);
    }
    // Ledges beside the cave mouths, so both slopes can be climbed outside.
    for (int k = 1; k < 3; ++k) {
        const int half = 26 - 5 * k;
        b.Plat(36 - half - 4, floor - 4 - k * 20, 5); b.Plat(36 + half - 1, floor - 4 - k * 20, 5);
    }
    for (int lvl = 0; lvl < 21; ++lvl) {
        const int y = floor - 4 - lvl * 4;
        b.Plat(lvl % 2 ? 66 : 72, y, 8);
        if (lvl > 6 && lvl % 3 == 0) b.Plat(56 + lvl % 5, y, 7);
        if (lvl > 8 && lvl % 2 == 0) b.Plat(2 + lvl % 4, y, 8 + lvl / 3);
        if (lvl > 11) b.Plat(lvl % 2 ? 12 : 20, y, 7);
    }
    b.Fill(60, floor - 60, 6, 2); b.Fill(4, floor - 72, 8, 2);
    b.Pad(68, floor - 1); b.Pad(8, floor - 1); b.Pad(64, floor - 1); b.Pad(62, floor - 61);
    b.Mirror();
    b.Fill(74, floor - 88, 8, 2);
    return Finish(b, "Cumbres Heladas", "La más alta: dos montañas y un abismo", Theme::Ice, 70);
}

Arena OrbitalStation() {
    Builder b(208, 72);
    const int floor = b.h - 2;
    // Modules joined by corridors on three decks.
    for (int deck = 0; deck < 3; ++deck) {
        const int y = floor - 12 - deck * 18;
        for (int m = 0; m < 4; ++m) {
            const int x = 5 + m * 26 + (deck % 2 ? 10 : 0);
            if (x + 18 > 104) continue;
            b.Fill(x, y, 18, 12); b.Clear(x + 1, y + 1, 16, 10);
            b.Clear(x, y + 7, 1, 4); b.Clear(x + 17, y + 7, 1, 4);
            b.Plat(x + 3, y + 7, 5); b.Plat(x + 9, y + 4, 6);
            b.Plat(x + 6, y, 6); b.Plat(x + 6, y + 11, 6);
            if (m % 2 == deck % 2) b.Fill(x + 8, y + 9, 2, 2);
            b.Plat(x + 18, y + 11, 8); b.Plat(x + 20, y + 3, 5); b.Plat(x + 19, y + 7, 4);
            b.Plat(x + 1, y - 4, 5); b.Plat(x + 11, y - 4, 6);
        }
    }
    b.Plat(1, floor - 4, 4); b.Plat(1, floor - 20, 5); b.Plat(1, floor - 24, 12); b.Plat(1, floor - 16, 4); b.Plat(1, floor - 8, 4); b.Plat(1, floor - 12, 4); b.Plat(1, floor - 28, 8);
    b.Pad(28, floor - 1); b.Pad(80, floor - 1); b.Pad(54, floor - 1);
    b.Mirror();
    for (int y = floor - 4, i = 0; y > floor - 60; y -= 4, ++i) b.Plat(i % 2 ? 98 : 104, y, 7);
    b.Pad(103, floor - 1);
    return Finish(b, "Estación Orbital", "Módulos y pasillos en tres cubiertas", Theme::Orbital, 20);
}

}  // namespace

std::vector<Arena> BuildArenas() {
    std::vector<Arena> arenas;
    arenas.push_back(GoldenColosseum());
    arenas.push_back(NeonCity());
    arenas.push_back(JungleTemple());
    arenas.push_back(VolcanoForge());
    arenas.push_back(FrozenPeaks());
    arenas.push_back(OrbitalStation());
    return arenas;
}

void NavGraph::Build(const world::Map& map) {
    w_ = world::MapWidth(map); h_ = world::MapHeight(map);
    grid_.assign(static_cast<size_t>(w_) * h_, -1);
    cells_.clear(); links_.clear(); main_.clear();
    auto solid = [&](int x, int y) { return world::IsSolid(map, x, y); };
    auto lava = [&](int x, int y) { return world::TileAt(map, x, y) == '~'; };
    auto floorAt = [&](int x, int y) { return solid(x, y) || world::IsPlatform(map, x, y); };
    for (int y = 1; y < h_ - 1; ++y) for (int x = 1; x < w_ - 1; ++x) {
        if (solid(x, y) || lava(x, y) || lava(x, y + 1)) continue;
        if (!floorAt(x, y + 1) && !world::IsLadder(map, x, y)) continue;
        grid_[y * w_ + x] = static_cast<int>(cells_.size());
        cells_.push_back({x, y});
    }
    const int n = NodeCount();
    links_.assign(n, {}); back_.assign(n, {});
    auto fallFrom = [&](int x, int y) {
        for (; y < h_ && !solid(x, y); ++y) { if (lava(x, y)) return -1; if (Index(x, y) >= 0) return Index(x, y); }
        return -1;
    };
    auto columnFree = [&](int x, int from, int to) {
        for (int y = std::min(from, to); y <= std::max(from, to); ++y) if (solid(x, y)) return false;
        return true;
    };
    auto rowFree = [&](int y, int from, int to) {
        for (int x = std::min(from, to); x <= std::max(from, to); ++x) if (solid(x, y)) return false;
        return true;
    };
    for (int i = 0; i < n; ++i) {
        const auto c = cells_[i];
        std::vector<Link>& out = links_[i];
        auto add = [&](int to, Move move) {
            if (to < 0 || to == i) return;
            for (const Link& l : out) if (l.to == to) return;
            out.push_back({to, move});
        };
        for (int d : {-1, 1}) {
            if (solid(c.x + d, c.y)) continue;
            const int side = Index(c.x + d, c.y);
            add(side >= 0 ? side : fallFrom(c.x + d, c.y), Move::Walk);
        }
        if (world::IsPlatform(map, c.x, c.y + 1)) add(fallFrom(c.x, c.y + 1), Move::Drop);
        if (world::IsLadder(map, c.x, c.y)) { add(Index(c.x, c.y - 1), Move::Climb); add(Index(c.x, c.y + 1), Move::Climb); }
        const bool pad = world::TileAt(map, c.x, c.y) == 'J';
        for (int up = -3; up <= (pad ? 13 : 4); ++up) {
            const int reach = pad ? 6 : up >= 4 ? 2 : up >= 1 ? 4 : 5;
            for (int dx = -reach; dx <= reach; ++dx) {
                const int to = Index(c.x + dx, c.y - up);
                if (to < 0 || (up == 0 && std::abs(dx) < 2) || (up <= 0 && dx == 0)) continue;
                const int ty = c.y - up;
                // Either rise first and then move across, or arc one tile above both ends.
                const int crest = std::min(c.y, ty) - (up < 4 ? 1 : 0);
                const bool clear = columnFree(c.x, c.y, crest) && rowFree(crest, c.x, c.x + dx) && columnFree(c.x + dx, crest, ty);
                const bool low = columnFree(c.x, c.y, ty) && rowFree(ty, c.x, c.x + dx);
                if (clear || (up > 0 && low)) add(to, pad && up > 4 ? Move::Pad : Move::Jump);
            }
        }
    }
    for (int i = 0; i < n; ++i) for (const Link& l : links_[i]) back_[l.to].push_back(i);

    // Largest area where any two places reach each other: forward and backward
    // floods from a few seeds, keeping the best intersection.
    std::vector<char> taken(n, 0);
    for (int seed = 0; seed < n; ++seed) {
        if (taken[seed]) continue;
        std::vector<char> fwd(n, 0), bwd(n, 0);
        std::vector<int> stack{seed}; fwd[seed] = 1;
        while (!stack.empty()) { int v = stack.back(); stack.pop_back(); for (const Link& l : links_[v]) if (!fwd[l.to]) { fwd[l.to] = 1; stack.push_back(l.to); } }
        stack.push_back(seed); bwd[seed] = 1;
        while (!stack.empty()) { int v = stack.back(); stack.pop_back(); for (int p : back_[v]) if (!bwd[p]) { bwd[p] = 1; stack.push_back(p); } }
        std::vector<int> area;
        for (int v = 0; v < n; ++v) if (fwd[v] && bwd[v]) { taken[v] = 1; area.push_back(v); }
        if (area.size() > main_.size()) main_ = std::move(area);
        if (static_cast<int>(main_.size()) * 2 > n) break;
    }
}

int NavGraph::NodeAt(const world::Map& map, Vector2 center) const {
    const int x = static_cast<int>(center.x) / cfg::TILE;
    for (int y = static_cast<int>(center.y) / cfg::TILE; y < h_; ++y) {
        if (Index(x, y) >= 0) return Index(x, y);
        if (world::IsSolid(map, x, y)) break;
    }
    // Standing on the very edge of a floor: the centre is already past it.
    const int y = static_cast<int>(center.y) / cfg::TILE;
    if (Index(x - 1, y) >= 0) return Index(x - 1, y);
    return Index(x + 1, y);
}

void NavGraph::RouteTo(int target, std::vector<int>& next) const {
    next.assign(cells_.size(), -1);
    if (target < 0 || target >= NodeCount()) return;
    std::vector<int> queue{target};
    next[target] = target;
    for (size_t i = 0; i < queue.size(); ++i)
        for (int p : back_[queue[i]]) if (next[p] < 0) { next[p] = queue[i]; queue.push_back(p); }
}

std::vector<Vector2> NavGraph::SpreadPoints(int count, Rng& rng, const std::vector<Vector2>& avoid) const {
    std::vector<Vector2> points;
    if (main_.empty()) return points;
    std::vector<int> options;
    for (int node : main_) {
        const auto c = cells_[node];
        // Prefer real floors: not a ladder or a pad, with room on both sides.
        if (Index(c.x - 1, c.y) >= 0 && Index(c.x + 1, c.y) >= 0) options.push_back(node);
    }
    if (options.empty()) options = main_;
    std::vector<int> best(options.size(), INT_MAX);
    auto lower = [&](int x, int y) {
        for (size_t i = 0; i < options.size(); ++i) {
            const auto c = cells_[options[i]];
            best[i] = std::min(best[i], (c.x - x) * (c.x - x) + (c.y - y) * (c.y - y));
        }
    };
    for (const Vector2& p : avoid) lower(static_cast<int>(p.x) / cfg::TILE, static_cast<int>(p.y) / cfg::TILE);
    for (int k = 0; k < count; ++k) {
        // Best of a random sample: evenly spread, but different on every seed.
        int pick = -1;
        for (int t = 0; t < 24; ++t) {
            const int i = rng.Range(0, static_cast<int>(options.size()) - 1);
            if (pick < 0 || best[i] > best[pick]) pick = i;
        }
        const auto c = cells_[options[pick]];
        points.push_back({c.x * cfg::TILE + 8.0f, c.y * cfg::TILE + 8.0f});
        lower(c.x, c.y);
    }
    return points;
}

}  // namespace ac::royale
