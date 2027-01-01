// The entrance of a Chaos match: the whole arena from above while everybody
// lands in their place, and then three, two, one.
#include "royale/View.h"
#include "royale/Ui.h"
#include "raymath.h"
#include <cmath>
namespace ac::royale {
namespace {
constexpr float kSeen = kIntro - kCountdown, kZoom = .55f;  // of the board; the last part goes down to the player
constexpr float kFall = .42f;
// When each one touches the floor: in waves, with the player of this screen at the end.
float Landing(int i, int me) {
    if (i == me) return kSeen - kZoom - .55f;
    const float t = static_cast<float>((static_cast<uint32_t>(i) * 2654435761u >> 16) & 1023) / 1023.0f;
    return .5f + t * (kSeen - kZoom - 1.5f) + (i >= kContestants ? .25f : 0);
}
Color Veil(Color c, float a) { c.a = static_cast<unsigned char>(std::clamp(c.a * a, 0.0f, 255.0f)); return c; }
}  // namespace

bool View::OnBoard(const Match& m) const { return m.intro > kCountdown && mini_.id && star < 0; }

// The board goes on the canvas of the world, so it is as sharp as the arena.
void View::DrawBoard(const Match& m, int me) {
    const float now = kIntro - m.intro, W = static_cast<float>(vw_), H = static_cast<float>(vh_);
    DrawBackdrop(m.theme, {now * 40, 0}, time_, W, H);
    DrawRectangle(0, 0, vw_, vh_, Veil({14, 10, 28, 255}, .42f));
    const float dive = std::clamp((now - (kSeen - kZoom)) / kZoom, 0.0f, 1.0f), ease = dive * dive;
    const float w = static_cast<float>(mini_.width), h = static_cast<float>(mini_.height), fit = std::min((W - 16) / w, (H - 62) / h), s = fit * (1 + ease * (16 / fit - 1));
    const Vector2 middle{w * .5f, h * .5f}, mine = me >= 0 ? Vector2Scale(m.fighters[me].Center(), 1 / 16.0f) : middle, eye = Vector2Lerp(middle, mine, std::min(1.0f, dive * 1.6f));
    const Vector2 o{W * .5f - eye.x * s, H * .5f + 10 * (1 - dive) - eye.y * s};
    DrawRectangleRec({o.x - 2, o.y - 2, w * s + 4, h * s + 4}, {12, 9, 24, 255}); DrawRectangleLinesEx({o.x - 2, o.y - 2, w * s + 4, h * s + 4}, 1, ink::Gold);
    DrawTexturePro(mini_, {0, 0, w, h}, {o.x, o.y, w * s, h * s}, {}, 0, WHITE);
    const auto at = [&](Vector2 p) { return Vector2{o.x + p.x / 16 * s, o.y + p.y / 16 * s}; };
    const float body = std::clamp(.42f * s / 1.2f, .42f, 1.0f);
    BeginBlendMode(BLEND_ADDITIVE);  // the trails of the ones who are falling, and the flash of the ones who arrive
    for (int i = 0; i < kMaxFighters; ++i) {
        const Fighter& f = m.fighters[i]; if (!f.active || !f.alive) continue;
        const float t = now - Landing(i, me); if (t < -kFall) continue;
        const Vector2 p = at({f.Center().x, f.body.pos.y + kBodySize.y}); const Color c = i == me ? ink::Gold : f.kind ? Color{255, 90, 70, 255} : kTeamColors[f.color & 7];
        if (t < 0) { const float y = p.y + t / kFall * (p.y + 30); DrawRectangleGradientV(static_cast<int>(p.x) - 1, static_cast<int>(y) - 46, i == me ? 4 : 2, 44, Veil(c, 0), Veil(c, .9f)); }
        else if (t < .45f) { const float k = t / .45f; DrawRing(p, 12 * k, 12 * k + 2 * (1 - k) + .5f, 0, 360, 20, Veil(c, 1 - k)); if (Lights()) art_.DrawGlow(p, 15, Veil(c, .7f * (1 - k))); }
    }
    EndBlendMode();
    for (int i = kMaxFighters - 1; i >= 0; --i) {
        const Fighter& f = m.fighters[i]; if (!f.active || !f.alive || i == me) continue;
        const float t = now - Landing(i, me); if (t < -kFall) continue;
        Vector2 p = at({f.Center().x, f.body.pos.y + kBodySize.y}); if (t < 0) p.y += t / kFall * (p.y + 30);
        art_.DrawCharacter(f.outfit, f.color, t < 0 ? PoseFall : PoseIdle, p, p.x > W * .5f, WHITE, body * (f.kind >= K_Brute ? 1.5f : 1));
    }
    if (me >= 0 && m.fighters[me].active) {
        const Fighter& f = m.fighters[me]; const float t = now - Landing(me, me);
        if (t >= -kFall) {
            Vector2 p = at({f.Center().x, f.body.pos.y + kBodySize.y}); if (t < 0) p.y += t / kFall * (p.y + 30);
            art_.DrawCharacter(f.outfit, f.color, t < 0 ? PoseFall : PoseIdle, p, p.x > W * .5f, WHITE, body * 1.5f);
            const float y = p.y - 40 * body * 1.5f - 3 + std::sin(time_ * 9) * 1.5f; if (t >= 0 && dive <= 0) for (int k = 0; k < 5; ++k) DrawRectangleRec({p.x - 5 + k, y + k, 10.0f - 2 * k, 1}, ink::Gold);
        }
    }
    if (dive > .7f) DrawRectangle(0, 0, vw_, vh_, Veil(WHITE, (dive - .7f) / .3f));
}

// What is written over the entrance, on the canvas of the interface.
void View::DrawIntro(const Match& m, int me) {
    const float now = kIntro - m.intro, middle = kUiW * .5f;
    if (OnBoard(m)) {
        int here = 0, all = 0; for (int i = 0; i < kContestants; ++i) if (m.fighters[i].active) { ++all; here += now >= Landing(i, me); }
        const float out = std::clamp((now - (kSeen - kZoom)) / .25f, 0.0f, 1.0f); if (out >= 1) return;
        const float drop = std::max(0.0f, 1 - now * 4) * 40 + out * 60;
        Title(m.map.name.c_str(), middle, 8 - drop, 30);
        OutlinedText(TextFormat("%d de %d en su lugar", here, all), middle, 41 - drop, 10, here == all ? ink::Gold : Color{226, 220, 246, 255}, Align::Center);
        return;
    }
    const int n = static_cast<int>(std::ceil(m.intro)); if (n < 1) return;
    const float t = static_cast<float>(n) - m.intro, grow = t < .14f ? 2.2f - t / .14f * 1.2f : 1;  // falls from above and stays
    static constexpr Color top[3] = {{255, 120, 96, 255}, {255, 214, 110, 255}, {150, 240, 170, 255}}, low[3] = {{206, 44, 52, 255}, {238, 140, 40, 255}, {48, 168, 96, 255}};
    const int size = static_cast<int>(std::lround(60 * grow / 10)) * 10;
    DrawRectangleGradientH(0, 62, kUiW / 2, 84, Veil({10, 7, 22, 255}, 0), Veil({10, 7, 22, 255}, .55f)); DrawRectangleGradientH(kUiW / 2, 62, kUiW / 2, 84, Veil({10, 7, 22, 255}, .55f), Veil({10, 7, 22, 255}, 0));
    Title(TextFormat("%d", n), middle, 97 - size * .5f, size, Align::Center, top[3 - n], low[3 - n]);
    OutlinedText("Prepárate", middle, 140, 10, WHITE, Align::Center);
}

// The sounds of the entrance, and the moment when it ends.
void View::HearIntro(const Match& m, int me, float dt) {
    const float now = kIntro - m.intro, before = introAt_; introAt_ = std::max(introAt_, now);
    if (m.intro > kCountdown) {
        landT_ = std::max(0.0f, landT_ - dt);
        for (int i = 0; i < kMaxFighters; ++i) if (m.fighters[i].active && before < Landing(i, me) && now >= Landing(i, me)) {
            if (i == me) { sfx_.Play(Snd::Gong, .6f); shake_ = 4; } else if (landT_ <= 0) { sfx_.Play(Snd::Land, .5f, .8f + .5f * rng_.Unit(), .2f + .6f * rng_.Unit()); landT_ = .05f; }
        }
        introN_ = 4; return;
    }
    const int n = static_cast<int>(std::ceil(m.intro));
    if (n == introN_) return;
    introN_ = n;
    if (n >= 1 && n <= 3) { sfx_.Play(Snd::Tick, 1, 1); sfx_.Play(Snd::Gong, .35f, 1.5f); sfx_.Speak(TextFormat("cuenta_%d", n), 5); }
    else if (n == 0) { sfx_.Play(Snd::Start, 1); sfx_.Play(Snd::Cheer, .7f); sfx_.Speak("cuenta_0", 5); shake_ = std::max(shake_, 3.0f); }
}
}  // namespace ac::royale
