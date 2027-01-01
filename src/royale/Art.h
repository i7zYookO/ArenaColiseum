#pragma once
// All the pixel art of the Coliseo mode, generated in code from small text
// drawings so the game needs no image files.
#include "raylib.h"
#include "royale/Arenas.h"
#include "royale/Layer.h"
#include "royale/Content.h"

#include <array>
#include <map>
#include <vector>

namespace ac::royale {

extern const char* const kCharacterNames[kCharacterCount];
extern const char* const kCharacterBlurbs[kCharacterCount];
extern const Color kTeamColors[kColorCount];

// Frames of a character sheet.
enum Pose { PoseIdle = 0, PoseRun = 2, PoseJump = 10, PoseFall = 11, PoseDash = 12, PoseHurt = 13, PoseClimb = 14, PoseCount = 16 };
inline constexpr int kRunFrames = PoseJump - PoseRun;
inline constexpr int kFrameSize = 32;
int NeckRow(int frame);  // first row of the sheet below the head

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
    Texture2D Character(const Outfit& outfit, int color);
    // Draws a frame with its feet at `feet`.
    void DrawCharacter(const Outfit& outfit, int color, int frame, Vector2 feet, bool left, Color tint = WHITE, float scale = 1, bool silhouette = false);
    // The arm that holds the weapon, from the shoulder to the hand.
    void DrawArm(const Outfit& outfit, int color, Vector2 shoulder, Vector2 hand, float scale, Color tint = WHITE);
    // A boss of an event: its body, or what it moves apart (a fist, a wing...).
    Texture2D Giant(int kind, bool part);
    // The grip of the weapon is placed at `hand` and it points along `angle`.
    void DrawWeapon(int weapon, Vector2 hand, float angle, float scale = 1, Color tint = WHITE, int skin = 0);
    void DrawWeaponIcon(int weapon, Rectangle box, Color tint = WHITE, int skin = 0);
    float WeaponLength(int weapon) const { return WideOf(weapons_[weapon]) - 6; }
    void DrawPerkIcon(int perk, Vector2 at, float scale, Color main, Color second);
    void DrawItem(int item, Vector2 at, float scale, Color tint = WHITE);  // 11x11
    const ThemeArt& Theme(royale::Theme theme);
    void DrawChest(Rarity rarity, bool open, Vector2 ground, float scale = 1, Color tint = WHITE);
    void DrawGlow(Vector2 at, float radius, Color color);  // call inside additive blending
    // A piece of the static map, measured in tiles; the caller owns it.
    RenderTexture2D BakeMap(const world::Map& map, royale::Theme theme, int x, int y, int w, int h);
    // Repaints only the surroundings of a tile that changed, in a piece that starts at left, top.
    void RepaintMap(const RenderTexture2D& baked, int left, int top, const world::Map& map, royale::Theme theme, int tileX, int tileY);
    Texture2D Heart() const { return heart_; }

private:
    void PaintMap(const RenderTexture2D& rt, int left, int top, const world::Map& map, royale::Theme theme, int x0, int y0, int x1, int y1);
    Texture2D WeaponTexture(int weapon, int skin);
    std::map<std::string, Texture2D> characters_, silhouettes_;
    std::map<int, Texture2D> skins_, giants_;
    std::array<Texture2D, kWeaponCount> weapons_{};
    std::array<ThemeArt, kThemeCount> themes_{};
    std::array<bool, kThemeCount> themeReady_{};
    Texture2D perks_{}, items_{}, chests_{}, glow_{}, heart_{}, whiteCharacters_{};
};
const char* SkinName(int skin);
Color InkColor(char letter, int color);     // of a drawing; '.' is transparent
std::string SpriteOf(const Outfit& outfit);  // any outfit as a drawing that can be edited

Color Mix(Color a, Color b, float t);
Color Shade(Color c, float amount);  // -1 black .. +1 white

}  // namespace ac::royale
