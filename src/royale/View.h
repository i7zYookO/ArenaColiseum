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
inline constexpr int kViewW = 480, kViewH = 270;        // scenery and menus
inline constexpr int kBaseViewW = 434;                  // what a fighter sees without powers
inline constexpr int kChunk = 32;                       // tiles of a painted piece of the arena
inline constexpr int kMaxViewW = 720, kMaxViewH = 406;  // size of the canvas of the world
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
    bool OnBoard(const Match& m) const;  // the entrance, seen from above
    void DrawBackdrop(Theme theme, Vector2 scroll, float time, float w = kViewW, float h = kViewH);
    int Width() const { return vw_; }   // part of the canvas in use: grows with the powers of the eyes
    int Height() const { return vh_; }
    void DrawMinimap(const Match& m, int me, Rectangle box);
    // Between the canvas of the interface and the arena.
    Vector2 ToWorld(Vector2 canvas) const { return {(canvas.x / kUiW - .5f) * vw_ + camera_.x, (canvas.y / kUiH - .5f) * vh_ + camera_.y}; }
    Vector2 ToCanvas(Vector2 world) const { return {((world.x - camera_.x) / vw_ + .5f) * kUiW, ((world.y - camera_.y) / vh_ + .5f) * kUiH}; }
    // What a trail looks like, for the wardrobe: it runs away from `at` to the left.
    static void SampleTrail(int trail, Vector2 at, float time, float scale, Color team);
    static Rectangle OfferCard(int i) { return {99 + i * 150.0f, 242, 142, 66}; }
    bool touch{false};  // played with fingers: no keys on screen
    Vector2 healthAt{8, 314}, weaponAt{460, 314};  // corners of the two panels below, on the canvas
    int star{-1};      // the winner, while the victory is shown: the camera goes there
    float hurry{1};    // the camera does not slow down with the match
    float lean{0};     // moves the picture to the right when a panel covers the left
    int watching{-1};  // who the camera follows after being eliminated
    // The corner that tells how good the connection is: one line per person.
    struct Link { std::string name; int ping; int quality; };
    std::vector<Link> links;
    float shakeAmount{1};
    int detail{2};     // 2: everything, 1: fewer lights and less rain, 0: only what matters to play
    std::string meter; // pictures per second and connection, next to the map
    // What is within reach: the chest is -1, the rest are positions in the list
    // of drops. With more than one there is a list to choose from.
    std::vector<int> Around(const Match& m, int me) const;
    int Chosen(const Match& m, const std::vector<int>& around);  // place in that list, the closest until somebody moves it
    void Choose(const Match& m, int step);
    uint16_t ChosenId(const Match& m, int me);  // 0: the chest, or nothing
    static constexpr int kRows = 5;
    Rectangle Row(int i) const { const float h = touch ? 25.0f : 20.0f; return {386, 118 + i * (h + 2), 172, h}; }
    void Say(const std::string& title, const std::string& detail, Color color, float seconds = 2.6f);
private:
    struct Particle { Vector2 pos, vel; Color color; float life, max, size, gravity; bool glow; uint8_t shape{0}; };
    struct Floating { Vector2 pos; std::string text; Color color; float life; int size; };
    struct Flash { Vector2 pos; float radius, life, max; Color color; bool ring; };
    struct Bolt { Vector2 a, b; float life; };
    struct Feed { std::string killer, victim; Color ka, va; int weapon; float life; bool mine; };
    struct Banner { std::string title, detail; Color color; float life, max; };
    struct Anim { float run{0}, squash{0}, idle{0}, ghost{0}, shield{0}, trail{0}, slam{0}, wing{0}; Vector2 last{}, rest{}, hands[2]{}; bool ground{true}; };
    struct Chunk { int x, y; double used; RenderTexture2D rt; };
    void Burst(Vector2 at, int n, Color color, float speed, float life, float gravity = 300, float size = 2, bool glow = false);
    void DrawFighter(const Match& m, int i, int me);
    void DrawShot(const Match& m, const Shot& s);
    void DrawBoard(const Match& m, int me);
    void DrawIntro(const Match& m, int me);
    void HearIntro(const Match& m, int me, float dt);
    float landT_{0}, introAt_{0}; int introN_{0};
    void DrawOffers(const Match& m, const Fighter& f);
    void DrawFound(const Match& m, int me);  // large card of what E would take
    void DrawStats(const Fighter& f, float x, float y);
    static void DrawShape(const Particle& p);
    void LeaveTrail(const Fighter& f, Anim& a, float dt);
    void BakeAround(const Match& m);
    bool Visible(Vector2 p, float margin = 40) const { return std::abs(p.x - camera_.x) < vw_ * .5f + margin && std::abs(p.y - camera_.y) < vh_ * .5f + margin; }
    float Hear(Vector2 at, float& pan) const;
    int anchorMe_{-1}, chosen_{-1};  // -1: the closest; 0: the chest; otherwise the id of the drop
    bool Lights() const { return detail > 0; }
    int Few(int n) const { return detail > 1 ? n : detail ? n * 3 / 5 : n * 3 / 10; }
    const Fighter* anchor_{nullptr};  // first fighter of the match being drawn
    Art& art_; Sfx& sfx_;
    std::vector<Chunk> chunks_; Texture2D mini_{};  // the arena, painted by pieces when somebody gets there
    int vw_{kBaseViewW}, vh_{kBaseViewW * 9 / 16}; float zoom_{1};
    Vector2 camera_{}, aim_{};
    float time_{0}, shake_{0}, hurtFlash_{0}, offerT_{0}, stepT_{0};
    Rng rng_{99};
    std::vector<Particle> particles_; std::vector<Floating> floating_; std::vector<Flash> flashes_; std::vector<Bolt> bolts_;
    std::deque<Feed> feed_; std::deque<Banner> banners_;
    std::array<Anim, kMaxFighters> anim_{};
    size_t offersSeen_{0};
    struct Beam { Vector2 a, b; float width, life; Color color; };
    struct Warning { int slot, kind; Vector2 aim; float time, max; bool giant; };
    struct Rock { Vector2 at; float time, max; int look; };
    struct Strike { Vector2 at; float life, max; int seed, look; };
    struct Gained { int perk; float life; };
    std::vector<Gained> gained_; float lootedT_{0};  // powers that just arrived, shown one moment
    std::vector<Strike> strikes_;

    Texture2D veil_{};                    // darkness or fog, one pixel for each 4 of the picture
    float sky_{0}, veilT_{0};             // flash of lightning; how thick the veil is
    HazardKind veilKind_{HazardKind::None};
    void DrawGiant(const Match& m, int slot);
    void MoveGiant(const Match& m, int slot, float dt);
    void DrawWeather(const Match& m, Vector2 corner);  // inside the world
    void MoveMapEvent(const Match& m, float dt);       // the event that only this arena has
    void DrawMapEvent(const Match& m, int me, Vector2 corner);
    bool DrawMapRock(const Rock& r);
    void DrawMapStrike(const Strike& s);
    int beatSeen_{-1};
    void DrawVeil(const Match& m, int me, Vector2 corner);
    void DrawLinks();
    float linksBottom_{78};
    std::vector<Beam> beams_; std::vector<Warning> warnings_; std::vector<Rock> rocks_;
    void DrawArenaEvent(const Match& m, int me, Vector2 corner);
    void Repaint(const Match& m, Vector2 at);
    struct Skull { Vector2 pos; float life; bool big; }; std::vector<Skull> skulls_;  // where my rivals fell
    float hitT_{0}, killT_{0}, countT_{0};  // the sight when a shot lands and when it was the last one, and the counter
    float streakT_{0}, heartT_{0}, crowdT_{6}; int streak_{0}, held_{-1}, tick_{0}; bool duel_{false};
};
// Layers are drawn to low resolution canvases and enlarged. Interface pixels are
// stored premultiplied so translucent panels keep their look.
// Inside, everything is measured in units (see Layer.h).
void BeginLayer(const RenderTexture2D& target, bool transparent);
void EndLayer(bool transparent);
// `used`: how much of the canvas has something, from its top left, in units.
void PresentLayer(const RenderTexture2D& layer, Rectangle dest, bool transparent, float alpha = 1, Vector2 used = {});

// Nice text for the current zone state.
std::string ZoneText(const Zone& zone);
}  // namespace ac::royale
