#pragma once
// Drawing helpers and widgets for the 640x360 interface canvas.
#include "raylib.h"
#include "royale/Sfx.h"
#include <string>
namespace ac::royale {
inline constexpr int kUiW = 640, kUiH = 360;
namespace ink {
inline constexpr Color Night{17, 14, 34, 255}, Panel{34, 29, 62, 255}, PanelLight{54, 47, 94, 255}, Line{88, 78, 142, 255};
inline constexpr Color Text{244, 240, 255, 255}, Dim{168, 160, 204, 255}, Gold{255, 200, 72, 255}, GoldDark{196, 112, 38, 255};
inline constexpr Color Good{92, 222, 132, 255}, Bad{250, 84, 92, 255}, Sky{98, 196, 255, 255};
}
enum class Align { Left, Center, Right };
float TextWidth(const char* text, int size = 10);
void Text(const char* text, float x, float y, int size = 10, Color color = ink::Text, Align align = Align::Left);
void OutlinedText(const char* text, float x, float y, int size, Color color, Align align = Align::Left, Color outline = {14, 10, 26, 255});
// Two-tone lettering with a thick contour, for titles.
void Title(const char* text, float x, float y, int size, Align align = Align::Center, Color top = {255, 236, 150, 255}, Color bottom = {250, 138, 52, 255});
// Splits on spaces. Returns the height used.
float Wrapped(const std::string& text, Rectangle box, int size, Color color, Align align = Align::Left);
void Panel(Rectangle r, Color fill = ink::Panel, Color border = ink::Line);
void Bar(Rectangle r, float value, Color color, Color back = {24, 20, 44, 255});
void Keycap(const char* key, float x, float y);
float KeycapWidth(const char* key);

enum class Look { Normal, Primary, Danger, Tab };
struct Ui {
    Vector2 mouse{};
    bool pressed{false}, down{false}, enabled{true};
    float time{0}, dt{0};
    Sfx* sfx{nullptr};
    // Immediate-mode button: draws itself and reports the click.
    bool Button(int id, Rectangle r, const char* text, Look look = Look::Normal, bool selected = false, bool active = true);
    bool Slider(int id, Rectangle r, float& value, float lo, float hi);
    bool Hover(Rectangle r) const { return enabled && CheckCollisionPointRec(mouse, r); }
    bool TextField(int id, Rectangle r, std::string& text, size_t max, const char* placeholder, bool address = false);
    void Click() { if (sfx) sfx->Play(Snd::Click); }
    int focus{-1};       // text field being edited
    float hover[160]{};  // eased hover amount per id
    int hot{-1}, lastHot{-1}, drag{-1};
};
}  // namespace ac::royale
