#pragma once

#include "raylib.h"

#include "core/MathUtil.h"
#include "game/Balance.h"

#include <string>

namespace ac::ui {

inline float buttonScale = 1.0f;


struct UIContext {
    Vector2 mouse{};
    bool mousePressed{};
    bool modalOpen{};
};

struct Button {
    Rectangle rect{};
    std::string text;
    float hover{};
    bool hot{};
};

bool UpdateButton(Button& b, const UIContext& ui, bool selected, float dt, bool isModalControl = false);
void DrawButton(const Button& b, bool selected);
void DrawTooltip(Vector2 mouse, const char* text);
void DrawPanel(Rectangle r);
void UpdateTextInput(std::string& s, int maxLen);

void DrawWeaponWorld(game::WeaponType w, Vector2 playerCenter, Vector2 aimPoint, Texture2D cosmetic = {});
Vector2 GetWeaponMuzzlePosition(game::WeaponType w, Vector2 playerCenter, Vector2 aimPoint);
void DrawWeaponHUD(game::WeaponType current, Rectangle r, const int* ammo = nullptr, bool reloading = false, float reloadProgress = 0.0f);

// Phase 3: HUD elements
void DrawHealthBar(int hp, int maxHp, float x, float y, float w, float h);
void DrawAmmoDisplay(int current, int max, float x, float y, bool reloading, float reloadProgress);

}  // namespace ac::ui
