#pragma once
// Arenas made by players: text files, also sent as they are to guests.
#include "royale/Arenas.h"
#include <filesystem>
#include <string>
#include <vector>
namespace ac::royale {
inline constexpr int kMinArenaW = 60, kMaxArenaW = 420, kMinArenaH = 34, kMaxArenaH = 150;
extern const char* const kThemeNames[kThemeCount];

Arena BlankArena(int w, int h, Theme theme);
// A complete playable arena from a seed: ground, towers, ledges and pads.
Arena RandomArena(uint32_t seed, int w, int h, Theme theme);

std::string EncodeArena(const Arena& arena);
// Accepts only well formed arenas: files and packets come from other people.
bool DecodeArena(const std::string& text, Arena& arena);

// What stops the arena from being playable, or empty. `lost` receives the
// places nobody could return from.
std::string CheckArena(const Arena& arena, std::vector<world::TileCoord>* lost = nullptr);

struct CustomArena { Arena arena; std::filesystem::path file; };
std::vector<CustomArena> LoadArenas(const std::filesystem::path& folder);
// The file name comes from the arena name. Returns an empty path on failure.
std::filesystem::path SaveArena(const Arena& arena, const std::filesystem::path& folder);
}  // namespace ac::royale
