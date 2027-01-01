#include "render/Assets.h"
#include "raylib.h"

#include <algorithm>

namespace ac::render {

Texture2D MakePixelTexture(int w, int h, Color a, Color b) {
    Image img = GenImageColor(w, h, BLANK);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            const bool checker = ((x / 2) + (y / 2)) % 2 == 0;
            ImageDrawPixel(&img, x, y, checker ? a : b);
        }
    }
    Texture2D t = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(t, TEXTURE_FILTER_POINT);
    return t;
}

Texture2D MakeDudeTexture(Color body, Color accent) {
    Image img = GenImageColor(16, 16, BLANK);
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            if (x < 3 || x > 12 || y < 2 || y > 14) continue;
            ImageDrawPixel(&img, x, y, body);
        }
    }
    for (int y = 6; y <= 8; y++) {
        ImageDrawPixel(&img, 6, y, accent);
        ImageDrawPixel(&img, 9, y, accent);
    }
    for (int x = 6; x <= 9; x++) ImageDrawPixel(&img, x, 4, accent);

    Texture2D t = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(t, TEXTURE_FILTER_POINT);
    return t;
}

Texture2D MakeBulletTexture(Color c) {
    Image img = GenImageColor(4, 4, c);
    Texture2D t = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(t, TEXTURE_FILTER_POINT);
    return t;
}

static Texture2D MakeGrenadeTexture() {
    Image img = GenImageColor(6, 6, BLANK);
    // Draw a small grenade shape
    for (int y = 1; y < 5; y++)
        for (int x = 1; x < 5; x++)
            ImageDrawPixel(&img, x, y, Color{120, 180, 90, 255});
    ImageDrawPixel(&img, 2, 0, Color{80, 80, 80, 255});
    ImageDrawPixel(&img, 3, 0, Color{80, 80, 80, 255});
    Texture2D t = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(t, TEXTURE_FILTER_POINT);
    return t;
}

static Texture2D MakeLadderTexture() {
    Image img = GenImageColor(16, 16, BLANK);
    Color rail{160, 130, 50, 255};
    Color rung{200, 170, 70, 255};
    // Vertical rails
    for (int y = 0; y < 16; y++) {
        ImageDrawPixel(&img, 3, y, rail);
        ImageDrawPixel(&img, 4, y, rail);
        ImageDrawPixel(&img, 11, y, rail);
        ImageDrawPixel(&img, 12, y, rail);
    }
    // Horizontal rungs
    for (int x = 3; x <= 12; x++) {
        ImageDrawPixel(&img, x, 3, rung);
        ImageDrawPixel(&img, x, 4, rung);
        ImageDrawPixel(&img, x, 11, rung);
        ImageDrawPixel(&img, x, 12, rung);
    }
    Texture2D t = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(t, TEXTURE_FILTER_POINT);
    return t;
}

static Texture2D MakePlatformTexture() {
    Image img = GenImageColor(16, 16, BLANK);
    Color top{100, 160, 220, 255};
    Color body{80, 130, 180, 120};
    // Solid top strip
    for (int x = 0; x < 16; x++) {
        ImageDrawPixel(&img, x, 0, top);
        ImageDrawPixel(&img, x, 1, top);
        ImageDrawPixel(&img, x, 2, top);
    }
    // Faded body with dashes
    for (int y = 3; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            if ((x + y) % 4 == 0) ImageDrawPixel(&img, x, y, body);
        }
    }
    Texture2D t = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(t, TEXTURE_FILTER_POINT);
    return t;
}

static Texture2D MakeMovingTileTexture() {
    Image img = GenImageColor(16, 16, BLANK);
    Color a{220, 140, 50, 255};
    Color b{190, 110, 40, 255};
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            const bool checker = ((x / 2) + (y / 2)) % 2 == 0;
            ImageDrawPixel(&img, x, y, checker ? a : b);
        }
    }
    // Arrow indicator in center
    Color arrow{255, 220, 100, 255};
    for (int x = 4; x <= 11; x++) ImageDrawPixel(&img, x, 7, arrow);
    for (int x = 4; x <= 11; x++) ImageDrawPixel(&img, x, 8, arrow);
    ImageDrawPixel(&img, 10, 5, arrow);
    ImageDrawPixel(&img, 11, 6, arrow);
    ImageDrawPixel(&img, 11, 9, arrow);
    ImageDrawPixel(&img, 10, 10, arrow);
    Texture2D t = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(t, TEXTURE_FILTER_POINT);
    return t;
}

static void LoadOptional(Texture2D& t, const char* path) {
    if (!FileExists(path)) return;
    Texture2D nt = LoadTexture(path);
    if (nt.id == 0) return;
    SetTextureFilter(nt, TEXTURE_FILTER_POINT);
    if (t.id != 0) UnloadTexture(t);
    t = nt;
}

void Assets::Load() {
    tile = MakePixelTexture(16, 16, Color{70, 70, 82, 255}, Color{55, 55, 66, 255});
    player = MakeDudeTexture(Color{60, 210, 130, 255}, Color{20, 40, 30, 255});
    bot = MakeDudeTexture(Color{210, 80, 90, 255}, Color{40, 20, 20, 255});
    bulletPlayer = MakeBulletTexture(Color{255, 235, 120, 255});
    bulletBot = MakeBulletTexture(Color{140, 200, 255, 255});
    grenade = MakeGrenadeTexture();
    ladder = MakeLadderTexture();
    platform = MakePlatformTexture();
    movingTile = MakeMovingTileTexture();

    LoadOptional(tile, "assets/tile.png");
    LoadOptional(player, "assets/player.png");
    LoadOptional(bot, "assets/bot.png");
    LoadOptional(bulletPlayer, "assets/bullet_player.png");
    LoadOptional(bulletBot, "assets/bullet_bot.png");

    // Load sound effects
    InitAudioDevice();
    if (FileExists("media/sfx/Bfxr/ShootRiffle.wav")) sfxShootRifle = LoadSound("media/sfx/Bfxr/ShootRiffle.wav");
    if (FileExists("media/sfx/Bfxr/ShootSniper.wav")) sfxShootSniper = LoadSound("media/sfx/Bfxr/ShootSniper.wav");
    if (FileExists("media/sfx/Bfxr/ShootShotgun1.wav")) sfxShootShotgun = LoadSound("media/sfx/Bfxr/ShootShotgun1.wav");
    if (FileExists("media/sfx/Bfxr/ShootGrenadeShooter.wav")) sfxShootGrenade = LoadSound("media/sfx/Bfxr/ShootGrenadeShooter.wav");
    if (FileExists("media/sfx/Bfxr/Hit.wav")) sfxHit = LoadSound("media/sfx/Bfxr/Hit.wav");
    if (FileExists("media/sfx/Bfxr/Jump.wav")) sfxJump = LoadSound("media/sfx/Bfxr/Jump.wav");
    if (FileExists("media/sfx/Bfxr/Pickup.wav")) sfxPickup = LoadSound("media/sfx/Bfxr/Pickup.wav");
    if (FileExists("media/sfx/Bfxr/BlipSelectionsMenus.wav")) sfxMenuBlip = LoadSound("media/sfx/Bfxr/BlipSelectionsMenus.wav");
    if (FileExists("media/sfx/MenuSong.mp3")) {
        menuMusic = LoadMusicStream("media/sfx/MenuSong.mp3");
        menuMusicLoaded = true;
    }
}

void Assets::Unload() {
    // Unload sounds
    if (sfxShootRifle.frameCount > 0) UnloadSound(sfxShootRifle);
    if (sfxShootSniper.frameCount > 0) UnloadSound(sfxShootSniper);
    if (sfxShootShotgun.frameCount > 0) UnloadSound(sfxShootShotgun);
    if (sfxShootGrenade.frameCount > 0) UnloadSound(sfxShootGrenade);
    if (sfxHit.frameCount > 0) UnloadSound(sfxHit);
    if (sfxJump.frameCount > 0) UnloadSound(sfxJump);
    if (sfxPickup.frameCount > 0) UnloadSound(sfxPickup);
    if (sfxMenuBlip.frameCount > 0) UnloadSound(sfxMenuBlip);
    if (menuMusicLoaded) UnloadMusicStream(menuMusic);
    CloseAudioDevice();

    // Unload textures
    if (movingTile.id) UnloadTexture(movingTile);
    if (platform.id) UnloadTexture(platform);
    if (ladder.id) UnloadTexture(ladder);
    if (grenade.id) UnloadTexture(grenade);
    if (bulletBot.id) UnloadTexture(bulletBot);
    if (bulletPlayer.id) UnloadTexture(bulletPlayer);
    if (bot.id) UnloadTexture(bot);
    if (player.id) UnloadTexture(player);
    if (tile.id) UnloadTexture(tile);
    movingTile = {};
    platform = {};
    ladder = {};
    grenade = {};
    bulletBot = {};
    bulletPlayer = {};
    bot = {};
    player = {};
    tile = {};
}

const char* (*translator)(const char*) = nullptr;
bool (*painter)(const char*, float, float, int, Color) = nullptr;
void DrawTextShadow(const char* text, int x, int y, int fontSize, Color fg) {
    // Raylib's built-in bitmap font loses whole pixel strokes below its native
    // 10 px size when the low-resolution canvas is enlarged to the window.
    const float readableSize = static_cast<float>(std::max(fontSize, 10)); if (translator) text = translator(text);
    if (painter && painter(text, static_cast<float>(x), static_cast<float>(y), static_cast<int>(readableSize), fg)) return;
    DrawTextEx(GetFontDefault(), text, {(float)x + 1, (float)y + 1}, readableSize, 1,
               ColorAlpha(BLACK, 0.75f));
    DrawTextEx(GetFontDefault(), text, {(float)x, (float)y}, readableSize, 1, fg);
}

}  // namespace ac::render
