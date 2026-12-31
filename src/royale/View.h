#pragma once
// Draws a match: world, effects and heads-up display. Reads the simulation, never changes it.
#include "royale/Art.h"
#include "royale/Match.h"
#include "royale/Sfx.h"
#include "royale/Ui.h"
#include <deque>
#include <string>
#include <vector>
namespace ac::royale {
inline constexpr int kViewW = 480, kViewH = 270;
class View {
public:
    View(Art& art, Sfx& sfx) : art_(art), sfx_(sfx) {}
    ~View() { Unload(); }
    void Begin(const Match& m, int me);
    void Unload();
    // Turns simulation events into particles, sounds and messages.
    void Consume(const Match& m, const std::vector<Event>& events, int me);
    void Update(const Match& m, int me, Vector2 mouse, float dt);
    void DrawWorld(const Match& m, int me);
    void DrawHud(const Match& m, int me, Vector2 mouse, bool showScores);
    void DrawBackdrop(Theme theme, Vector2 scroll, float time, float w = kViewW, float h = kViewH);
    void DrawMinimap(const Match& m, int me, Rectangle box);
    Vector2 ToWorld(Vector2 screen) const { return {screen.x + camera_.x - kViewW * .5f, screen.y + camera_.y - kViewH * .5f}; }
    Vector2 ToCanvas(Vector2 world) const { return {(world.x - camera_.x + kViewW * .5f) * 640 / kViewW, (world.y - camera_.y + kViewH * .5f) * 360 / kViewH}; }
    static Rectangle OfferCard(int i) { return {99 + i * 150.0f, 242, 142, 66}; }
    bool touch{false};  // played with fingers: no keys on screen
    Vector2 healthAt{8, 314}, weaponAt{460, 314};  // corners of the two panels below, on the canvas
    float lean{0};     // moves the picture to the right when a panel covers the left
    int watching{-1};  // who the camera follows after being eliminated
    // The corner that tells how good the connection is: one line per person.
    struct Link { std::string name; int ping; int quality; };
    std::vector<Link> links;
    float shakeAmount{1};
    void Say(const std::string& title, const std::string& detail, Color color, float seconds = 2.6f);
private:
    struct Particle { Vector2 pos, vel; Color color; float life, max, size, gravity; bool glow; };
    struct Floating { Vector2 pos; std::string text; Color color; float life; int size; };
    struct Flash { Vector2 pos; float radius, life, max; Color color; bool ring; };
    struct Bolt { Vector2 a, b; float life; };
    struct Feed { std::string killer, victim; Color ka, va; int weapon; float life; bool mine; };
    struct Banner { std::string title, detail; Color color; float life, max; };
    struct Anim { float run{0}, squash{0}, idle{0}, ghost{0}, shield{0}; Vector2 last{}; bool ground{true}; };
    void Burst(Vector2 at, int n, Color color, float speed, float life, float gravity = 300, float size = 2, bool glow = false);
    void DrawFighter(const Match& m, int i, int me);
    void DrawShot(const Match& m, const Shot& s);
    void DrawOffers(const Match& m, const Fighter& f);
    bool Visible(Vector2 p, float margin = 40) const { return std::abs(p.x - camera_.x) < kViewW * .5f + margin && std::abs(p.y - camera_.y) < kViewH * .5f + margin; }
    float Hear(Vector2 at, float& pan) const;
    Art& art_; Sfx& sfx_;
    RenderTexture2D mapRt_{}; Texture2D mini_{};
    Vector2 camera_{}, aim_{};
    float time_{0}, shake_{0}, hurtFlash_{0}, offerT_{0}, stepT_{0};
    Rng rng_{99};
    std::vector<Particle> particles_; std::vector<Floating> floating_; std::vector<Flash> flashes_; std::vector<Bolt> bolts_;
    std::deque<Feed> feed_; std::deque<Banner> banners_;
    std::array<Anim, kMaxFighters> anim_{};
    size_t offersSeen_{0};
    struct Beam { Vector2 a, b; float width, life; Color color; };
    struct Warning { int slot, kind; Vector2 aim; float time, max; bool giant; };
    struct Rock { Vector2 at; float time, max; bool bolt; };
    struct Strike { Vector2 at; float life; int seed; };
    std::vector<Strike> strikes_;
    Vector2 fists_[2]{}; float slam_{0};  // hands of the giant and how long the blow lasts
    Texture2D veil_{};                    // darkness or fog, one pixel for each 4 of the picture
    float sky_{0}, veilT_{0};             // flash of lightning; how thick the veil is
    HazardKind veilKind_{HazardKind::None};
    void DrawGiant(const Fighter& f);
    void DrawWeather(const Match& m, Vector2 corner);  // inside the world
    void DrawVeil(const Match& m, int me, Vector2 corner);
    void DrawLinks();
    float linksBottom_{78};
    std::vector<Beam> beams_; std::vector<Warning> warnings_; std::vector<Rock> rocks_;
    void DrawArenaEvent(const Match& m, int me, Vector2 corner);
    void Repaint(const Match& m, Vector2 at);
    float streakT_{0}, heartT_{0}; int streak_{0}, held_{-1}, tick_{0}; bool duel_{false};
};
// Layers are drawn to low resolution canvases and enlarged. Interface pixels are
// stored premultiplied so translucent panels keep their look.
void BeginLayer(const RenderTexture2D& target, bool transparent);
void EndLayer(bool transparent);
void PresentLayer(const RenderTexture2D& layer, Rectangle dest, bool transparent, float alpha = 1);

// Nice text for the current zone state.
std::string ZoneText(const Zone& zone);
}  // namespace ac::royale
