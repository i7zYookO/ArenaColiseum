#pragma once
// The ranks of Ranked Chaos: eighteen steps of a hundred points and, above
// them, two that depend on the place in the table.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
namespace ac::app {
enum class Tier { Iron, Copper, Silver, Gold, Platinum, Diamond, Hell, Heaven };
inline constexpr int kTierCount = 8, kSteps = 18, kStepPoints = 100, kTop = kSteps * kStepPoints;  // from here on, by place
inline constexpr int kTableSize = 100, kHeavenPlaces = 10;
inline constexpr const char* kTierNames[kTierCount] = {"Iron", "Copper", "Silver", "Gold", "Platinum", "Diamond", "Hell", "Heaven"};

struct Rank {
    Tier tier{Tier::Iron};
    int step{1};     // 1, 2 or 3; 0 in Hell and Heaven
    int inside{0};   // points towards the next one
    int Level() const { return static_cast<int>(tier) * 3 + std::max(0, step - 1); }  // to compare two of them
};

// The table of the practice season: a hundred bots that win and lose points
// every time somebody plays. Everybody with the same number of matches sees the same.
inline int RivalPoints(int i, int matches) {
    const float wave = std::sin(static_cast<float>(matches) * (.31f + .07f * static_cast<float>(i % 5)) + static_cast<float>(i) * 2.4f);
    return 2500 - i * 23 / 2 + static_cast<int>(std::lround(wave * 22));
}
inline int PlaceOf(int points, int matches) { int place = 1; for (int i = 0; i < kTableSize; ++i) place += RivalPoints(i, matches) > points; return place; }

inline Rank RankOf(int points, int place) {
    points = std::max(0, points);
    if (points >= kTop) return {place <= kHeavenPlaces ? Tier::Heaven : Tier::Hell, 0, points - kTop};
    const int n = points / kStepPoints;
    return {static_cast<Tier>(n / 3), n % 3 + 1, points % kStepPoints};
}

// What a match is worth. The higher the rank, the more it costs to play.
// Every part keeps growing in a good match, so that no two of them pay the same.
struct Points { int place{0}, kills{0}, bosses{0}, damage{0}, rank{0}, total{0}; };
inline Points PointsFor(const Rank& rank, int place, int people, int kills, int bosses, float damage) {
    const float at = static_cast<float>(place) / static_cast<float>(std::max(2, people)); Points p;
    p.place = place == 1 ? 40 : place <= 3 ? 32 : at <= .10f ? 24 : at <= .25f ? 14 : at <= .50f ? 5 : at <= .75f ? -8 : -18;
    p.kills = std::min(40, std::min(kills, 10) * 2 + std::max(0, kills - 10)); p.bosses = std::min(25, bosses * 5);
    p.damage = std::min(20, static_cast<int>(damage / 400)); p.rank = -static_cast<int>(rank.tier) * 3;
    const int won = p.place + p.kills + p.bosses + p.damage + p.rank;
    p.total = at <= .10f ? std::max(8, won) : rank.tier == Tier::Iron ? std::max(-5, won) : won; return p;
}
// How good the bots of that match are, from 0 to 1.
inline float RankLevel(int points, const Rank& rank) { return rank.tier == Tier::Heaven ? 1.0f : rank.tier == Tier::Hell ? .92f : .05f + .81f * static_cast<float>(points) / kTop; }
std::string RankName(const Rank& rank);
}  // namespace ac::app
