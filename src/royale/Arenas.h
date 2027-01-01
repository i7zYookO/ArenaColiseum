#pragma once
#include "world/Map.h"
#include <cstdint>
#include <vector>

namespace ac::royale {

// Extra tiles used by these arenas on top of the classic '#', '=' and '<':
//   'J' launch pad (non solid, sits on a floor)    '~' lava / hazard
enum class Theme : uint8_t { Colosseum, Neon, Jungle, Volcano, Ice, Orbital, Desert, Sky, Haunted, Candy, Ship,
    Harbor, Clock, Farm, Crystal, Circus, Castle, Rail, Lab, Reef, Dojo };
inline constexpr int kThemeCount = 21;
inline constexpr int kBigArenas = 21, kSmallArenas = 5;
inline constexpr int kArenaCount = kBigArenas + kSmallArenas;  // arenas that come with the game, the tiny ones last; custom ones follow

// The part of an arena, in tiles, where a match with few people is played.
struct Heart { int x{0}, y{0}, w{0}, h{0}; };

struct Arena {
    world::Map map;
    Theme theme{Theme::Colosseum};
    std::string tagline;
    Heart heart;
};

std::vector<Arena> BuildArenas();
Arena Giant(const Arena& arena, int index);  // its version for a hundred people
// The whole arena, or only its heart.
world::Map MapFor(const Arena& arena, bool whole);

// Small integer generator so every PC derives the same chests from a seed.
struct Rng {
    uint32_t state{1};
    explicit Rng(uint32_t seed = 1) : state(seed ? seed : 1) {}
    uint32_t Next() { state ^= state << 13; state ^= state >> 17; state ^= state << 5; return state; }
    int Range(int lo, int hi) { return hi <= lo ? lo : lo + static_cast<int>(Next() % static_cast<uint32_t>(hi - lo + 1)); }
    float Unit() { return static_cast<float>(Next() >> 8) / 16777216.0f; }
    float Signed() { return Unit() * 2.0f - 1.0f; }
    bool Chance(float p) { return Unit() < p; }
};

// Where a fighter can stand and how to get from one place to another with a
// single jump. Bots path through it; chests and spawns only use places that
// can be reached from, and can return to, the rest of the arena.
class NavGraph {
public:
    enum class Move : uint8_t { Walk, Drop, Jump, Pad, Climb };
    struct Link { int to; Move move; };

    void Build(const world::Map& map);
    int NodeCount() const { return static_cast<int>(cells_.size()); }
    world::TileCoord Cell(int node) const { return cells_[node]; }
    // Node under a body, looking down until the first floor. -1 when there is none.
    int NodeAt(const world::Map& map, Vector2 center) const;
    const std::vector<Link>& Links(int node) const { return links_[node]; }
    const std::vector<int>& MainArea() const { return main_; }
    // For every node, the next node on the way to target (-1 if unreachable).
    void RouteTo(int target, std::vector<int>& next) const;
    std::vector<Vector2> SpreadPoints(int count, Rng& rng, const std::vector<Vector2>& avoid = {}) const;

private:
    int Index(int x, int y) const { return x < 0 || y < 0 || x >= w_ || y >= h_ ? -1 : grid_[y * w_ + x]; }
    int w_{0}, h_{0};
    std::vector<int> grid_;
    std::vector<world::TileCoord> cells_;
    std::vector<std::vector<Link>> links_;
    std::vector<std::vector<int>> back_;
    std::vector<int> main_;
};

}  // namespace ac::royale
