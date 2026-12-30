#pragma once
// All the pixel art of the Coliseo mode, generated in code from small text
// drawings so the game needs no image files.
#include "raylib.h"
#include "royale/Arenas.h"
#include "royale/Content.h"

#include <array>
#include <map>
#include <vector>

namespace ac::royale {

inline constexpr int kCharacterCount = 8;
inline constexpr int kColorCount = 8;
extern const char* const kCharacterNames[kCharacterCount];
extern const char* const kCharacterBlurbs[kCharacterCount];
extern const Color kTeamColors[kColorCount];

// Frames of a character sheet.
enum Pose { PoseIdle = 0, PoseRun = 2, PoseJump = 8, PoseFall = 9, PoseDash = 10, PoseHurt = 11, PoseClimb = 12, PoseCount = 14 };
inline constexpr int kFrameSize = 28;

struct ThemeArt {
    Texture2D tiles{};         // atlas of 16x16 tiles
    std::array<Texture2D, 3> layers{};  // far to near, 480x270, tile horizontally
    Color skyTop{}, skyBottom{}, dust{}, lavaA{}, lavaB{}, lavaLight{};
};

// Atlas cells
enum TileCell { TcFill = 0, TcTop = 4, TcPlatform = 8, TcLadder = 9, TcPad = 10, TcDecor = 12, TcCount = 20 };

class Art {
public:
    void Load();
    void Unload();
    Texture2D Character(int character, int color);
    // Draws a frame with its feet at `feet`.
    void DrawCharacter(int character, int color, int frame, Vector2 feet, bool left, Color tint = WHITE, float scale = 1, bool silhouette = false);
    // The grip of the weapon is placed at `hand` and it points along `angle`.
    void DrawWeapon(int weapon, Vector2 hand, float angle, float scale = 1, Color tint = WHITE);
    void DrawWeaponIcon(int weapon, Rectangle box, Color tint = WHITE);
    float WeaponLength(int weapon) const { return static_cast<float>(weapons_[weapon].width - 6); }
    void DrawPerkIcon(int perk, Vector2 at, float scale, Color main, Color second);
    const ThemeArt& Theme(royale::Theme theme);
    void DrawChest(Rarity rarity, bool open, Vector2 ground, float scale = 1, Color tint = WHITE);
    void DrawGlow(Vector2 at, float radius, Color color);  // call inside additive blending
    // The whole static map in one texture; the caller owns it.
    RenderTexture2D BakeMap(const world::Map& map, royale::Theme theme);
    Texture2D Heart() const { return heart_; }

private:
    std::map<int, Texture2D> characters_;
    std::array<Texture2D, kWeaponCount> weapons_{};
    std::array<ThemeArt, 6> themes_{};
    std::array<bool, 6> themeReady_{};
    Texture2D perks_{}, chests_{}, glow_{}, heart_{}, whiteCharacters_{};
    std::map<int, Texture2D> silhouettes_;
};

Color Mix(Color a, Color b, float t);
Color Shade(Color c, float amount);  // -1 black .. +1 white

}  // namespace ac::royale
