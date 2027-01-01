#pragma once

#include "raylib.h"

namespace ac::render {

struct Assets {
    Texture2D tile{};
    Texture2D player{};
    Texture2D bot{};
    Texture2D bulletPlayer{};
    Texture2D bulletBot{};
    Texture2D grenade{};
    Texture2D ladder{};
    Texture2D platform{};
    Texture2D movingTile{};

    // Sound effects
    Sound sfxShootRifle{};
    Sound sfxShootSniper{};
    Sound sfxShootShotgun{};
    Sound sfxShootGrenade{};
    Sound sfxHit{};
    Sound sfxJump{};
    Sound sfxPickup{};
    Sound sfxMenuBlip{};
    Music menuMusic{};
    bool menuMusicLoaded{false};

    void Load();
    void Unload();
};

Texture2D MakePixelTexture(int w, int h, Color a, Color b);
Texture2D MakeDudeTexture(Color body, Color accent);
Texture2D MakeBulletTexture(Color c);

// The application puts here its languages.
inline const char* (*translator)(const char*) = nullptr; inline bool (*painter)(const char*, float, float, int, Color) = nullptr;
inline float (*measurer)(const char*, int) = nullptr;  // 0: the usual letters
void DrawTextShadow(const char* text, int x, int y, int fontSize, Color fg);

}  // namespace ac::render
