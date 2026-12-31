#pragma once
// On-screen controls for phones: two sticks, two triggers and round buttons.
// Everything is measured in units of 1/360 of the screen height, so the
// controls can use the black bars that wide phones leave beside the picture.
#include "raylib.h"
#include <array>
#include <functional>
#include <string>
#include <vector>
namespace ac::app {

#if defined(ARENA_MOBILE)
inline constexpr bool kMobile = true;
#else
inline constexpr bool kMobile = false;
#endif

struct Finger { int id{0}; Vector2 at{}; };  // in units, from the top left of the screen

class TouchPad {
public:
    enum Control { Move, Aim, Shield, JumpTrigger, Jump, Dash, Use, Reload, Extra1, Extra2, Extra3, Pause, Scores, Panel, Chat, Health, Weapon, Count };
    enum class Anchor { Left, Center, Right };
    struct Place { Anchor anchor; float x, y, size; };  // x from its edge (or the centre); size 1 = as designed
    // What each moment of the match allows.
    struct Context {
        bool playing{true}, dash{false}, use{false}, chest{false}, panel{false}, chat{false}, dead{false}; float dashFill{1}; int dashes{0};
        std::vector<Rectangle> cards;  // upgrades to choose from, in units
        Rectangle covered{};           // a panel over the match: touches there are not for the controls
        std::array<int, 3> extras{};   // how many of each pocket
        std::function<void(int, Vector2, float)> paint;  // draws what a pocket holds
    };
    struct State {
        Vector2 move{}, aim{};  // sticks, length up to 1
        bool aiming{false}, fire{false}, quick{false};  // quick: a tap on the right stick shoots at the nearest rival
        bool jump{false}, down{false}, dash{false}, shield{false}, scores{false};
        bool use{false}, reload{false}, swap{false}, pause{false}, panel{false}, chat{false};  // only on the frame of the touch
        int card{-1}, extra{-1};
        bool free{false}, freePressed{false}; Vector2 freeAt{}; float freeTime{0};  // the first finger that is not on a control
    };

    TouchPad() { Reset(); }
    void Reset();
    void Load(); bool Save() const;
    State Update(const std::vector<Finger>& fingers, float width, const Context& context, float dt);
    void Release() { held_.clear(); quickT_ = 0; }
    void Draw(float width, const Context& context) const;
    // Editor: moves controls with the first finger. Returns the selected one.
    void Edit(Vector2 at, bool pressed, bool down, float width);
    void DrawEditor(float width) const;
    Vector2 Center(int control, float width) const;
    float Radius(int control) const;      // of round controls
    Rectangle Box(int control, float width) const;
    static const char* Name(int control);
    static bool Wide(int control) { return control == Shield || control == JumpTrigger || control == Health || control == Weapon; }

    std::array<Place, Count> places{};
    int selected{-1};
    float opacity{.6f};
    bool assist{true}, lefty{false}, stickJump{false};

private:
    struct Held { int id, control; Vector2 start, at; float time; };  // control -1: free finger
    bool Shown(int control, const Context& context) const;
    int Pick(Vector2 at, float width, const Context& context) const;
    void Round(int control, float width, bool held, Color color, const char* label) const;
    std::vector<Held> held_;
    float quickT_{0};
    Vector2 grab_{};
    std::array<bool, Count> active_{};
    Vector2 moveKnob_{}, aimKnob_{}, moveBase_{}, aimBase_{};
};
}  // namespace ac::app
