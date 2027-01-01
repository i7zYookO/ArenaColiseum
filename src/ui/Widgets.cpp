#include "ui/Widgets.h"

#include "core/Config.h"
#include "render/Assets.h"

#include <cmath>

namespace ac::ui {

static Rectangle ButtonBounds(const Button& b) {
    float scale = std::clamp(buttonScale/1.15f,0.65f,1.0f);
    return {b.rect.x+b.rect.width*(1-scale)/2,b.rect.y+b.rect.height*(1-scale)/2,b.rect.width*scale,b.rect.height*scale};
}

bool UpdateButton(Button& b, const UIContext& ui, bool selected, float dt, bool isModalControl) {
    const bool canInteract = (!ui.modalOpen) || isModalControl;
    b.hot = canInteract && CheckCollisionPointRec(ui.mouse, ButtonBounds(b));
    const float target = (b.hot || selected) ? 1.0f : 0.0f;
    b.hover = ac::math::Damp(b.hover, target, 18.0f, dt);
    return b.hot && ui.mousePressed;
}

void DrawButton(const Button& b, bool selected) {
    const float s = 1.0f;
    Rectangle r = ButtonBounds(b);
    r.x -= (r.width * (s - 1.0f)) * 0.5f;
    r.y -= (r.height * (s - 1.0f)) * 0.5f;
    r.width *= s;
    r.height *= s;

    const float sel = selected ? 0.55f : 0.0f;
    const float w = ac::math::Saturate(std::max(b.hover, sel));

    Color base = Color{66, 57, 116, 255};
    Color hi = Color{104, 88, 168, 255};
    Color fill = ac::math::LerpColor(base, hi, w);
    Color border = ac::math::LerpColor(Color{32, 26, 58, 255}, Color{255, 200, 72, 255}, w);

    // Same bevelled look as the main menus.
    r = {std::floor(r.x), std::floor(r.y), std::floor(r.width), std::floor(r.height)};
    DrawRectangleRec({r.x, r.y + 1, r.width, r.height}, Color{12, 9, 24, 255});
    DrawRectangleRec({r.x + 1, r.y, r.width - 2, r.height}, border);
    DrawRectangleRec({r.x + 2, r.y + 1, r.width - 4, r.height - 2}, Color{(unsigned char)(fill.r / 2), (unsigned char)(fill.g / 2), (unsigned char)(fill.b / 2), 255});
    DrawRectangleRec({r.x + 2, r.y + 1, r.width - 4, r.height - 4}, fill);
    DrawRectangleRec({r.x + 2, r.y + 1, r.width - 4, 1}, Color{(unsigned char)std::min(255, fill.r + 40), (unsigned char)std::min(255, fill.g + 40), (unsigned char)std::min(255, fill.b + 40), 255});

    float fs = 10.0f; // Keep the pixel font legible even with compact buttons.
    const char* label = render::translator ? render::translator(b.text.c_str()) : b.text.c_str();
    if (const float wide = render::measurer ? render::measurer(label, 10) : 0; wide > 0 && render::painter(label, std::floor(r.x + (r.width - wide) * .5f), std::floor(r.y + (r.height - 10) * .5f), 10, ac::math::LerpColor(Color{200,200,210,255},RAYWHITE,w))) return;
    while (fs > 5 && MeasureTextEx(GetFontDefault(),label,fs,1).x > r.width-6) fs -= 0.5f;
    const float tw = MeasureTextEx(GetFontDefault(),label,fs,1).x;
    const int tx = static_cast<int>(std::floor(r.x + (r.width - tw) * 0.5f));
    const int ty = static_cast<int>(std::floor(r.y + (r.height - fs) * 0.5f));
    DrawTextEx(GetFontDefault(),label,{(float)tx,(float)ty},fs,1,ac::math::LerpColor(Color{200,200,210,255},RAYWHITE,w));
}

void DrawTooltip(Vector2 mouse, const char* text) {
    const int fs = 10;
    const int pad = 4;
    const int tw = MeasureText(text, fs);
    Rectangle r{std::floor(mouse.x + 10.0f), std::floor(mouse.y + 8.0f), static_cast<float>(tw + pad * 2), static_cast<float>(fs + pad * 2)};
    if (r.x + r.width > ac::cfg::VIRTUAL_W - 2) r.x = ac::cfg::VIRTUAL_W - 2 - r.width;
    if (r.y + r.height > ac::cfg::VIRTUAL_H - 2) r.y = ac::cfg::VIRTUAL_H - 2 - r.height;
    DrawRectangleRounded(r, 0.18f, 8, Color{18, 16, 22, 240});
    DrawRectangleRoundedLines(r, 0.18f, 8, Color{90, 90, 104, 255});
    DrawText(text, static_cast<int>(r.x) + pad, static_cast<int>(r.y) + pad, fs, Color{210, 210, 220, 255});
}

void DrawPanel(Rectangle r) {
    DrawRectangleRec(r, Color{12, 9, 24, 255});
    DrawRectangleRec({r.x + 1, r.y + 1, r.width - 2, r.height - 2}, Color{88, 78, 142, 255});
    DrawRectangleRec({r.x + 2, r.y + 2, r.width - 4, r.height - 4}, Color{34, 29, 62, 235});
}

void UpdateTextInput(std::string& s, int maxLen) {
    for (int ch = GetCharPressed(); ch > 0; ch = GetCharPressed()) {
        if (ch < 32 || ch > 126) continue;
        if (static_cast<int>(s.size()) >= maxLen) continue;
        s.push_back(static_cast<char>(ch));
    }
    if (IsKeyPressed(KEY_BACKSPACE) && !s.empty()) s.pop_back();
}

namespace {

// Assemble each weapon from tiny rectangles in local space. Drawing the parts
// into the 320x180 render target keeps their edges crisp at every window size.
void DrawWeaponPart(Vector2 pivot, float degrees, float x, float y, float w, float h, Color color) {
    const float radians = degrees * DEG2RAD;
    const float cs = std::cos(radians);
    const float sn = std::sin(radians);
    const float cx = x + w * 0.5f;
    const float cy = y + h * 0.5f;
    const Vector2 center{
        pivot.x + cx * cs - cy * sn,
        pivot.y + cx * sn + cy * cs
    };
    DrawRectanglePro(Rectangle{center.x, center.y, w, h},
                     Vector2{w * 0.5f, h * 0.5f}, degrees, color);
}

void DrawPixelWeapon(game::WeaponType weapon, Vector2 pivot, float degrees, float scale, Color tint) {
    const float alpha = tint.a / 255.0f;
    const Color outline = Fade(Color{20, 19, 28, 255}, alpha);
    const Color metal = ColorTint(Color{92, 96, 112, 255}, tint);
    const Color dark = ColorTint(Color{48, 50, 62, 255}, tint);
    auto part = [&](float x, float y, float w, float h, Color color) {
        DrawWeaponPart(pivot, degrees, x * scale, y * scale, w * scale, h * scale, color);
    };

    switch (weapon) {
    case game::WeaponType::Rifle: {
        const Color body = ColorTint(Color{236, 190, 70, 255}, tint);
        const Color glow = ColorTint(Color{255, 235, 120, 255}, tint);
        part(-3, -3, 18, 6, outline);
        part(-2, -2, 15, 4, body);
        part(12, -1, 5, 2, outline);
        part(13, -0.5f, 4, 1, metal);
        part(-4, -2, 4, 4, dark);
        part(4, 2, 3, 5, outline);
        part(5, 2, 2, 4, dark);
        part(8, 2, 4, 4, outline);
        part(9, 2, 2, 3, metal);
        part(2, -3, 5, 1, glow);
        break;
    }
    case game::WeaponType::Sniper: {
        const Color body = ColorTint(Color{156, 198, 232, 255}, tint);
        const Color lens = ColorTint(Color{108, 232, 255, 255}, tint);
        part(-4, -3, 24, 6, outline);
        part(-2, -2, 15, 4, body);
        part(12, -1, 10, 2, outline);
        part(13, -0.5f, 9, 1, metal);
        part(-5, -2, 5, 4, dark);
        part(3, -5, 8, 3, outline);
        part(4, -4, 6, 2, metal);
        part(9, -4, 1, 2, lens);
        part(3, 2, 3, 5, outline);
        part(4, 2, 2, 4, dark);
        break;
    }
    case game::WeaponType::Shotgun: {
        const Color wood = ColorTint(Color{190, 105, 55, 255}, tint);
        const Color pump = ColorTint(Color{242, 166, 84, 255}, tint);
        part(-5, -4, 21, 8, outline);
        part(-3, -3, 8, 6, wood);
        part(4, -2, 13, 4, metal);
        part(5, 2, 8, 3, outline);
        part(6, 2, 6, 2, pump);
        part(15, -2, 3, 1, ColorTint(Color{180, 184, 198, 255}, tint));
        part(15, 1, 3, 1, ColorTint(Color{180, 184, 198, 255}, tint));
        part(0, 3, 4, 4, outline);
        part(1, 3, 2, 3, dark);
        break;
    }
    case game::WeaponType::Launcher: {
        const Color tube = ColorTint(Color{102, 164, 86, 255}, tint);
        const Color band = ColorTint(Color{177, 203, 104, 255}, tint);
        const Color tip = ColorTint(Color{225, 130, 62, 255}, tint);
        part(-5, -5, 24, 10, outline);
        part(-4, -4, 21, 8, tube);
        part(1, -4, 3, 8, band);
        part(12, -4, 3, 8, band);
        part(17, -3, 3, 6, outline);
        part(17, -2, 2, 4, tip);
        part(-6, -3, 3, 6, dark);
        part(4, 4, 4, 5, outline);
        part(5, 4, 2, 4, dark);
        part(7, -6, 5, 2, outline);
        part(8, -5, 3, 1, metal);
        break;
    }
    }
}

}  // namespace

void DrawWeaponWorld(game::WeaponType w, Vector2 playerCenter, Vector2 aimPoint, Texture2D cosmetic) {
    const float angle = std::atan2(aimPoint.y - playerCenter.y, aimPoint.x - playerCenter.x);
    if (cosmetic.id) {
        bool flip=aimPoint.x<playerCenter.x;
        DrawTexturePro(cosmetic,{0,0,32,flip?-16.0f:16.0f},{playerCenter.x,playerCenter.y,32,16},{8,8},angle*RAD2DEG,WHITE);
    } else DrawPixelWeapon(w, playerCenter, angle * RAD2DEG, 1.0f, WHITE);
}

Vector2 GetWeaponMuzzlePosition(game::WeaponType w, Vector2 playerCenter, Vector2 aimPoint) {
    float length = 17.0f;
    if (w == game::WeaponType::Sniper) length = 22.0f;
    else if (w == game::WeaponType::Shotgun) length = 18.0f;
    else if (w == game::WeaponType::Launcher) length = 20.0f;
    Vector2 direction{aimPoint.x - playerCenter.x, aimPoint.y - playerCenter.y};
    const float magnitude = std::sqrt(direction.x * direction.x + direction.y * direction.y);
    if (magnitude < 0.0001f) direction = Vector2{1, 0};
    else { direction.x /= magnitude; direction.y /= magnitude; }
    return Vector2{playerCenter.x + direction.x * length,
                   playerCenter.y + direction.y * length};
}

void DrawWeaponHUD(game::WeaponType current, Rectangle r, const int* ammo, bool reloading, float reloadProgress) {
    DrawPanel(r);
    const float pad = 4.0f;
    const float gap = 4.0f;
    const float boxW = (r.width - pad * 2 - (game::WEAPON_COUNT - 1) * gap) / game::WEAPON_COUNT;
    const float boxH = r.height - pad * 2;
    const float y = r.y + pad;

    for (int i = 0; i < game::WEAPON_COUNT; i++) {
        const game::WeaponType wt = static_cast<game::WeaponType>(i);
        Rectangle b{r.x + pad + i * (boxW + gap), y, boxW, boxH};
        const bool sel = wt == current;
        const Color fill = sel ? Color{44, 42, 62, 255} : Color{28, 26, 36, 255};
        const Color border = sel ? Color{255, 235, 120, 255} : Color{70, 70, 82, 255};
        DrawRectangleRounded(b, 0.20f, 8, fill);
        DrawRectangleRoundedLines(b, 0.20f, 8, border);

        const char* label = TextFormat("%d", i + 1);
        ac::render::DrawTextShadow(label, static_cast<int>(b.x + 3), static_cast<int>(b.y + 1), 10, Color{210, 210, 220, 255});

        // Reuse the detailed world silhouette at icon scale.
        const float cx = b.x + b.width * 0.55f;
        const float cy = b.y + b.height * 0.55f;
        const Color iconTint = sel ? WHITE : Color{112, 112, 126, 255};
        DrawPixelWeapon(wt, Vector2{std::floor(cx - 4.0f), std::floor(cy)}, 0.0f, 0.55f, iconTint);

        // Ammo count
        if (ammo && sel) {
            const char* ammoText = reloading ? "..." : TextFormat("%d", ammo[i]);
            ac::render::DrawTextShadow(ammoText, static_cast<int>(b.x + b.width - 14), static_cast<int>(b.y + b.height - 9), 10, Color{180, 180, 190, 255});
        }
    }

    // Reload bar
    if (reloading) {
        Rectangle rb{r.x, r.y + r.height + 2, r.width * reloadProgress, 2};
        DrawRectangleRec(rb, Color{255, 235, 120, 200});
    }
}

void DrawHealthBar(int hp, int maxHp, float x, float y, float w, float h) {
    // Background
    DrawRectangleRounded(Rectangle{x - 1, y - 1, w + 2, h + 2}, 0.3f, 6, Color{10, 8, 14, 200});

    // Health fill
    const float frac = static_cast<float>(std::max(0, hp)) / static_cast<float>(maxHp);
    const float fillW = w * frac;

    // Color transitions: green -> yellow -> red
    Color fillColor;
    if (frac > 0.6f) fillColor = Color{60, 210, 130, 255};
    else if (frac > 0.3f) fillColor = Color{255, 220, 80, 255};
    else fillColor = Color{210, 50, 60, 255};

    if (fillW > 0) {
        DrawRectangleRounded(Rectangle{x, y, fillW, h}, 0.3f, 6, fillColor);
    }

    // Border
    DrawRectangleRoundedLines(Rectangle{x - 1, y - 1, w + 2, h + 2}, 0.3f, 6, Color{90, 90, 104, 255});

    // HP text
    const char* txt = TextFormat("%d/%d", std::max(0, hp), maxHp);
    const int tw = MeasureText(txt, 10);
    ac::render::DrawTextShadow(txt, static_cast<int>(x + (w - tw) * 0.5f), static_cast<int>(y + (h - 8) * 0.5f), 10, RAYWHITE);
}

void DrawAmmoDisplay(int current, int max, float x, float y, bool reloading, float reloadProgress) {
    if (reloading) {
        ac::render::DrawTextShadow("RECARGANDO", static_cast<int>(x), static_cast<int>(y), 10, Color{255, 235, 120, 255});
        // Reload progress bar
        DrawRectangle(static_cast<int>(x), static_cast<int>(y + 12), 60, 3, Color{40, 38, 50, 200});
        DrawRectangle(static_cast<int>(x), static_cast<int>(y + 12), static_cast<int>(60 * reloadProgress), 3, Color{255, 235, 120, 255});
    } else {
        Color c = current > 0 ? Color{210, 210, 220, 255} : Color{210, 50, 60, 255};
        ac::render::DrawTextShadow(TextFormat("Ammo: %d/%d", current, max), static_cast<int>(x), static_cast<int>(y), 10, c);
    }
}

}  // namespace ac::ui
