#pragma once
// The music of the arenas, composed in code: three layers of the same length
// that sound together. The first one never stops, the second comes in when
// there is a fight and the third with a boss or at the end.
#include "raylib.h"
#include <cstdint>
#include <array>
#include <vector>
namespace ac::royale {
inline constexpr int kStems = 3, kMusicRate = 32000;
using Song = std::array<std::vector<int16_t>, kStems>;
Song Compose(int theme);
float SongTempo(int theme);
}  // namespace ac::royale
