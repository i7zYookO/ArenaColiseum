// What the event of each arena looks like.
#include "royale/View.h"

#include "raymath.h"
#include "world/Collision.h"

#include <algorithm>
#include <cmath>

namespace ac::royale {
namespace {
Color Dim(Color c, float a) { c.a = static_cast<unsigned char>(c.a * std::clamp(a, 0.0f, 1.0f)); return c; }
float Hash(int n) { uint32_t h = static_cast<uint32_t>(n) * 2654435761u; h = (h ^ (h >> 15)) * 2246822519u; return ((h ^ (h >> 13)) & 4095) / 4095.0f; }
float Wrap(float v, float size) { v = std::fmod(v, size); return v < 0 ? v + size : v; }
void Pixel(Vector2 p, float s, Color c) { DrawRectangleRec({std::floor(p.x - s * .5f), std::floor(p.y - s * .5f), std::ceil(s), std::ceil(s)}, c); }
constexpr Color kInk{20, 14, 30, 255};

void Cow(Vector2 p, float turn, float a) {  // pixel cow that spins as it falls
    const float c = std::cos(turn), s = std::sin(turn);
    auto box = [&](float x, float y, float w, float h, Color k) {
        const Vector2 m{x + w * .5f, y + h * .5f}; DrawRectanglePro({p.x + m.x * c - m.y * s, p.y + m.x * s + m.y * c, w, h}, {w * .5f, h * .5f}, turn * RAD2DEG, Dim(k, a));
    };
    box(-17, -9, 30, 17, kInk); for (float x : {-15.0f, -8.0f, 3.0f, 9.0f}) box(x - 1, 6, 5, 11, kInk); box(10, -13, 14, 13, kInk);
    for (float x : {-15.0f, -8.0f, 3.0f, 9.0f}) { box(x, 6, 3, 7, {240, 236, 226, 255}); box(x, 13, 3, 3, {70, 54, 60, 255}); }
    box(-16, -8, 28, 15, {246, 242, 232, 255}); box(-13, -7, 8, 7, {52, 44, 56, 255}); box(-1, -2, 7, 8, {52, 44, 56, 255}); box(-6, 5, 7, 3, {250, 170, 180, 255});
    box(11, -12, 12, 11, {246, 242, 232, 255}); box(17, -5, 7, 5, {250, 170, 180, 255}); box(18, -4, 1.5f, 2, {150, 70, 90, 255}); box(21, -4, 1.5f, 2, {150, 70, 90, 255});
    box(16, -10, 2.5f, 3, kInk); box(10, -15, 3, 4, {226, 206, 150, 255}); box(18, -15, 3, 4, {226, 206, 150, 255}); box(-19, -8, 3, 10, {246, 242, 232, 255}); box(-19, 1, 3, 4, {52, 44, 56, 255});
}
}  // namespace

// On the ground, before it comes out.
bool View::DrawMapRock(const Rock& r) {
    const float t = r.time / r.max, pulse = .5f + .5f * std::sin(time_ * 18); const int x = static_cast<int>(r.at.x), y = static_cast<int>(r.at.y);
    switch (r.look) {
        case 7:  // leaves that open
            DrawEllipse(x, y, 20, 4, Dim({60, 170, 60, 255}, .5f + .3f * pulse));
            for (int k = -2; k <= 2; ++k) DrawLineEx({r.at.x + k * 3.0f, r.at.y}, {r.at.x + k * 9.0f * (1 - t * .5f), r.at.y - (12 - std::abs(k) * 3) * (1 - t) - 2}, 3, k % 2 ? Color{70, 150, 60, 255} : Color{120, 210, 80, 255});
            DrawEllipseLines(x, y, 24, 5, Dim({240, 90, 130, 255}, .5f + .5f * pulse)); return true;
        case 8:
            DrawEllipse(x, y, 24 * (1 - t) + 6, 5, Dim({255, 120, 30, 255}, .5f + .4f * pulse)); DrawEllipseLines(x, y, 25, 5, Dim({255, 210, 90, 255}, .9f));
            for (int k = 0; k < 4; ++k) Pixel({r.at.x + rng_.Signed() * 16, r.at.y - rng_.Unit() * (6 + 26 * (1 - t))}, 2, k % 2 ? Color{255, 200, 80, 255} : Color{255, 110, 40, 255}); return true;
        case 9:  // the sand swells and trembles
            for (int k = -5; k <= 5; ++k) { const float h = (1 - t) * (16 - k * k * .5f) + 2 * std::sin(time_ * 40 + k); DrawRectangleRec({std::floor(r.at.x + k * 9 - 5), std::floor(r.at.y - h), 10, h + 2}, k % 2 ? Color{222, 180, 110, 255} : Color{238, 200, 130, 255}); }
            DrawEllipseLines(x, y, 58, 7, Dim({255, 90, 60, 255}, .5f + .5f * pulse)); DrawEllipseLines(x, y, 59, 8, Dim({255, 90, 60, 255}, .5f + .5f * pulse));
            for (int k = 0; k < 5; ++k) Pixel({r.at.x + rng_.Signed() * 50, r.at.y - rng_.Unit() * 20}, 2, {250, 222, 160, 255}); return true;
        case 10:
            DrawEllipse(x, y, 40 * (1 - t) + 6, 4, Dim({30, 20, 40, 255}, .5f)); DrawEllipseLines(x, y, 48, 5, Dim({255, 90, 70, 255}, .9f));
            Cow({r.at.x, r.at.y - t * r.max * 300 - 14}, time_ * 5 + r.at.x, 1); return true;
        default: return false;
    }
}
// And when it is out.
void View::DrawMapStrike(const Strike& s) {
    const float t = 1 - s.life / s.max, up = std::min(1.0f, t * 7) * std::min(1.0f, (1 - t) * 3.5f); const Vector2 g = s.at;
    if (s.look == 7) {
        const float tall = 50 * up, lean = std::sin(time_ * 9 + s.seed) * 5, bite = std::fabs(std::sin(time_ * 11)) * 8; const Vector2 head{g.x + lean, g.y - tall};
        DrawLineEx({g.x, g.y}, {head.x, head.y + 8}, 7, kInk); DrawLineEx({g.x, g.y}, {head.x, head.y + 8}, 4.5f, {84, 176, 66, 255});
        for (int k = -1; k <= 1; k += 2) DrawEllipse(static_cast<int>(g.x + k * 9), static_cast<int>(g.y - 9 * up), 8, 3, {70, 150, 60, 255});
        for (int k = -1; k <= 1; k += 2) {  // two jaws
            const float y = head.y + k * (3 + bite * .5f);
            DrawCircleSector({head.x, y}, 14, k < 0 ? 180.0f : 0.0f, k < 0 ? 360.0f : 180.0f, 16, kInk); DrawCircleSector({head.x, y}, 12, k < 0 ? 180.0f : 0.0f, k < 0 ? 360.0f : 180.0f, 16, k < 0 ? Color{226, 60, 100, 255} : Color{190, 40, 84, 255});
            for (int i = 0; i < 5; ++i) DrawRectangleRec({head.x - 10 + i * 4.5f, k < 0 ? y : y - 4, 2.5f, 4}, WHITE);
        }
        for (int i = 0; i < 3; ++i) DrawCircleV({head.x - 6 + i * 6.0f, head.y - 9 - bite * .5f + (i == 1 ? -2 : 0)}, 1.8f, {255, 210, 220, 255});
    } else if (s.look == 8) {
        const float tall = 116 * up;
        DrawRectangleRec({g.x - 12, g.y - tall, 24, tall}, Dim({226, 62, 24, 255}, .9f * (1 - t * .6f))); DrawRectangleRec({g.x - 8, g.y - tall - 4, 16, tall + 4}, Dim({255, 140, 40, 255}, 1 - t * .5f)); DrawRectangleRec({g.x - 3, g.y - tall - 8, 6, tall + 8}, Dim({255, 236, 140, 255}, 1 - t * .5f));
        for (int k = 0; k < 9; ++k) { const float a = (Hash(s.seed + k) - .5f) * 90; DrawCircleV({g.x + a * t, g.y - tall + (Hash(s.seed + k + 9) - .7f) * 40 + 130 * t * t}, 2 + 3 * Hash(s.seed + k + 4), k % 2 ? Color{255, 150, 50, 255} : Color{255, 90, 30, 255}); }
    } else if (s.look == 9) {  // it comes out, turns and goes in again
        const float side = s.seed % 2 ? 1.0f : -1.0f; Vector2 head{};
        for (int pass = 0; pass < 2; ++pass) for (int k = 26; k >= 0; --k) {
            const float q = std::clamp(t * 1.9f - k * .034f, 0.0f, 1.0f); if (q <= 0 || q >= 1) continue;
            const Vector2 p{g.x + side * (q - .5f) * 76, g.y - std::sin(q * PI) * 128 + 16}; if (p.y > g.y + 2) continue;
            const float r = k < 3 ? 23.0f : 21 - k * .32f;
            if (!pass) { DrawCircleV(p, r + 2, kInk); continue; }
            DrawCircleV(p, r, k % 2 ? Color{206, 130, 84, 255} : Color{226, 156, 100, 255}); DrawCircleV({p.x - 6, p.y - 6}, r * .4f, {244, 190, 136, 255});
            if (k == 0) head = p;
        }
        if (head.y != 0) { DrawCircleV(head, 17, {70, 18, 34, 255}); DrawCircleV(head, 9, {28, 6, 18, 255}); for (int k = 0; k < 10; ++k) { const float a = k * PI / 5 + time_ * 2; const Vector2 o{std::cos(a), std::sin(a)}; DrawLineEx({head.x + o.x * 18, head.y + o.y * 18}, {head.x + o.x * 10, head.y + o.y * 10}, 3, {255, 244, 214, 255}); } }
    }
}

// The sounds and the sparks of those that come in turns.
void View::MoveMapEvent(const Match& m, float dt) {
    if (!m.hazard.Active() || !IsMapEvent(m.hazard.kind)) { beatSeen_ = -1; return; }
    const HazardKind kind = m.hazard.kind; const int hits = m.BeatHits();
    if (beatSeen_ < 0) beatSeen_ = hits;
    const bool strike = hits > beatSeen_; beatSeen_ = hits;
    auto at = [&](Vector2 p) { float pan = .5f; return std::pair<float, float>{Hear(p, pan), pan}; };
    if (strike) switch (kind) {
        case HazardKind::ShortCircuit: sfx_.Play(Snd::Zap, .8f, .7f); shake_ = std::max(shake_, 2.5f); break;
        case HazardKind::Pulse: { const auto [ear, pan] = at(m.hazard.at); sfx_.Play(Snd::Blast, .9f * ear, .6f, pan); sfx_.Play(Snd::Laser2, .8f * ear, .5f, pan); shake_ = std::max(shake_, 7 * ear); Burst(m.hazard.at, 40, {120, 220, 255, 255}, 340, .7f, 0, 3, true); break; }
        case HazardKind::SoulSwap: sfx_.Play(Snd::Portal, .8f, .8f); break;
        case HazardKind::MagicAct: sfx_.Play(Snd::Swap, .8f, 1.2f); sfx_.Play(Snd::Perk, .5f, 1.3f); break;
        case HazardKind::ArrowVolley: sfx_.Play(Snd::Throw, .9f, .6f); sfx_.Play(Snd::Crumble, .5f, 1.6f); shake_ = std::max(shake_, 2.0f); break;
        case HazardKind::GhostTrain: sfx_.Play(Snd::Roar, .7f, 1.5f); break;
        case HazardKind::TimeStop: sfx_.Play(Snd::Gong, .7f, .6f); break;
        default: break;
    }
    if (kind == HazardKind::TimeStop && !m.TimeStopped() && rng_.Chance(dt * 4)) sfx_.Play(Snd::Tick, .35f, .9f);
    if (kind == HazardKind::Avalanche) { const float near = std::clamp(1.2f - std::fabs(m.SnowX() - camera_.x) / 500, 0.0f, 1.0f); shake_ = std::max(shake_, 3.5f * near); if (near > 0 && rng_.Chance(dt * 7)) sfx_.Play(Snd::Crumble, .5f * near, .5f); }
    if (kind == HazardKind::GhostTrain && m.BeatTime() > m.Beat().warn) { const float back = std::fabs(m.TrainX() - m.hazard.dir * kTrainLong * .5f - camera_.x), near = std::clamp(1.4f - back / 600, 0.0f, 1.0f) * (std::fabs(m.hazard.at.y - camera_.y) < 260 ? 1.0f : .4f); shake_ = std::max(shake_, 4 * near); if (near > 0 && rng_.Chance(dt * 12)) sfx_.Play(Snd::Crumble, .4f * near, 1.3f); }
    if (kind == HazardKind::GhostTrain && m.BeatTime() < .1f && rng_.Chance(dt * 30)) sfx_.Play(Snd::Alarm, .35f, .7f);
    if (kind == HazardKind::Eruption && rng_.Chance(.04f)) shake_ = std::max(shake_, 1.6f);
    if (kind == HazardKind::Airlock) { const float near = std::clamp(1.2f - Vector2Distance(m.hazard.at, camera_) / 560, 0.0f, 1.0f); shake_ = std::max(shake_, 1.2f * near); if (rng_.Chance(dt * 2)) sfx_.Play(Snd::Wave, .25f * near, 1.6f); }
}

void View::DrawMapEvent(const Match& m, int me, Vector2 corner) {
    for (const Strike& s : strikes_) if (s.look >= 7 && Visible(s.at, 170)) DrawMapStrike(s);
    if (!m.hazard.Active() || !IsMapEvent(m.hazard.kind)) return;
    const float age = m.Past(), ease = std::clamp(std::min(age * 1.5f, m.hazard.left * 1.5f), 0.0f, 1.0f), throb = .5f + .5f * std::sin(time_ * 5);
    const float vw = static_cast<float>(vw_), vh = static_cast<float>(vh_), bottom = corner.y + vh, dir = static_cast<float>(m.hazard.dir);
    const MapBeat beat = m.Beat(); const float turn = m.BeatTime(), wait = beat.every > 0 ? std::clamp(turn / std::max(.01f, beat.warn), 0.0f, 1.0f) : 0, since = turn - beat.warn;
    auto tint = [&](Color c, float a) { DrawRectangleRec({corner.x, corner.y, vw, vh}, Dim(c, a * ease)); };
    auto edges = [&](Color c, float a) {
        const int x = static_cast<int>(corner.x), y = static_cast<int>(corner.y); const Color on = Dim(c, a * ease), off = Dim(c, 0);
        DrawRectangleGradientV(x, y, vw_, 34, on, off); DrawRectangleGradientV(x, y + vh_ - 34, vw_, 34, off, on); DrawRectangleGradientH(x, y, 44, vh_, on, off); DrawRectangleGradientH(x + vw_ - 44, y, 44, vh_, off, on);
    };
    auto falling = [&](int n, float vy, float sway, auto&& each) {
        for (int k = 0; k < Few(n); ++k) {
            const float x = Wrap(Hash(k + 30) * 900 - corner.x * .9f + sway * std::sin(time_ * 1.5f + k), vw + 40), y = Wrap(Hash(k + 230) * 700 - corner.y * .9f + time_ * vy * (.7f + .6f * Hash(k + 9)), vh + 40);
            each(k, Vector2{std::floor(corner.x + x - 20), std::floor(corner.y + y - 20)});
        }
    };
    const int x0 = static_cast<int>(corner.x / 16) - 1, y0 = static_cast<int>(corner.y / 16) - 1, x1 = x0 + vw_ / 16 + 3, y1 = y0 + vh_ / 16 + 3;
    auto floors = [&](auto&& each) {
        for (int y = std::max(1, y0); y < y1; ++y) for (int x = std::max(0, x0); x < x1; ++x)
            if ((world::IsSolid(m.map, x, y) && !world::IsSolid(m.map, x, y - 1)) || world::IsPlatform(m.map, x, y)) each(x * 16.0f, y * 16.0f, x);
    };
    auto people = [&](auto&& each) { for (int i = 0; i < kContestants; ++i) { const Fighter& f = m.fighters[i]; if (f.active && f.alive && !f.hidden && Visible(f.Center(), 40)) each(i, f); } };
    switch (m.hazard.kind) {
        case HazardKind::Favor:
            edges({255, 200, 80, 255}, .3f + .1f * throb);
            BeginBlendMode(BLEND_ADDITIVE);
            for (int k = 0; k < 3; ++k) { const float a = std::sin(time_ * .7f + k * 2.1f) * .5f, x = corner.x + vw * (.2f + .3f * k); DrawTriangle({x, corner.y - 20}, {x + std::tan(a) * vh - 46, bottom}, {x + std::tan(a) * vh + 46, bottom}, Dim({255, 226, 150, 255}, .13f * ease)); }
            EndBlendMode();
            falling(46, 62, 26, [&](int k, Vector2 p) { const bool flat = static_cast<int>(time_ * 4 + k) % 2; DrawRectangleRec({p.x, p.y, flat ? 4.0f : 2.0f, flat ? 2.0f : 3.0f}, Dim(k % 4 ? Color{226, 40, 70, 255} : Color{255, 214, 110, 255}, ease)); });
            break;
        case HazardKind::ShortCircuit: {
            tint({10, 6, 40, 255}, .2f);
            const bool hit = since > 0 && since < .28f; const Color c = hit ? WHITE : Mix({40, 220, 255, 255}, {255, 70, 200, 255}, wait);
            const float on = hit ? 1 : since > 0 ? .12f : wait * wait * (.6f + .4f * std::sin(time_ * (14 + 22 * wait)));
            floors([&](float x, float y, int n) {
                DrawRectangleRec({x, y, 16, hit ? 4.0f : 3.0f}, Dim(c, on * ease)); if (on > .2f) DrawRectangleGradientV(static_cast<int>(x), static_cast<int>(y) - 12, 16, 12, Dim(c, 0), Dim(c, .4f * on * ease));
                if (hit || (wait > .6f && since < 0 && static_cast<int>(time_ * 20 + n * 7) % 9 == 0)) { Vector2 p{x, y - 2}; for (int k = 1; k <= 4; ++k) { const Vector2 q{x + k * 4, y - 2 - 11 * Hash(n * 5 + k + static_cast<int>(time_ * 30))}; DrawLineEx(p, q, 1.5f, Dim({170, 250, 255, 255}, ease)); p = q; } }
            });
            break;
        }
        case HazardKind::Plants: tint({20, 90, 30, 255}, .14f); falling(26, 30, 30, [&](int k, Vector2 p) { Pixel(p, 2, Dim(k % 2 ? Color{190, 255, 120, 255} : Color{255, 150, 190, 255}, .8f * ease)); }); break;
        case HazardKind::Eruption:
            tint({120, 24, 0, 255}, .2f); edges({255, 80, 20, 255}, .34f + .12f * throb);
            falling(60, 46, 18, [&](int k, Vector2 p) { Pixel(p, k % 5 ? 2.0f : 3.0f, Dim(k % 4 ? Color{90, 80, 88, 255} : Color{255, 150, 60, 255}, .85f * ease)); });
            break;
        case HazardKind::Avalanche: {
            tint({190, 220, 250, 255}, .12f);
            falling(70, 130, 10, [&](int k, Vector2 p) { Pixel(p, k % 3 ? 2.0f : 3.0f, Dim(WHITE, .8f * ease)); });
            const float front = m.SnowX();
            for (int k = 0; k < 44; ++k) {  // the body, from its front back
                const float x = front - dir * k * 5, thin = std::min(1.0f, (44 - k) / 20.0f); if (x < corner.x - 12 || x > corner.x + vw + 12) continue;
                DrawRectangleRec({std::floor(x - 3), corner.y, 6, vh}, Dim(Mix({250, 253, 255, 255}, {170, 205, 240, 255}, k / 44.0f), .86f * thin));
            }
            for (int k = 0; k < 40; ++k) {
                const float y = corner.y + k * vh / 39, x = front + dir * (8 * std::sin(time_ * 6 + k * 1.3f)), r = 11 + 8 * Hash(k);
                if (x < corner.x - 30 || x > corner.x + vw + 30) break;
                DrawCircleV({x, y}, r + 1.5f, {150, 190, 232, 255}); DrawCircleV({x, y}, r, {236, 246, 255, 255}); DrawCircleV({x - 3, y - 4}, r * .5f, WHITE);
            }
            if (Visible({front, camera_.y}, 40) && particles_.size() < 750) for (int k = 0; k < 3; ++k) particles_.push_back({{front, corner.y + rng_.Unit() * vh}, {dir * (60 + 160 * rng_.Unit()), -60 * rng_.Unit()}, WHITE, .6f, .6f, 3, 160, false});
            break;
        }
        case HazardKind::Pulse: {
            const Vector2 c = m.hazard.at; tint({10, 30, 70, 255}, .16f);
            if (since <= 0) {
                DrawRing(c, kPulseReach - 2, kPulseReach, 0, 360, 72, Dim({110, 210, 255, 255}, (.25f + .4f * wait) * ease));
                for (int k = 0; k < 3; ++k) { const float q = Wrap(time_ * .9f + k / 3.0f, 1); DrawRing(c, 130 * (1 - q), 130 * (1 - q) + 3, 0, 360, 48, Dim({140, 230, 255, 255}, q * ease)); }
                BeginBlendMode(BLEND_ADDITIVE); art_.DrawGlow(c, 40 + 70 * wait, {90, 190, 255, 220}); EndBlendMode();
                DrawCircleV(c, 7 + 9 * wait, {16, 40, 90, 255}); DrawCircleV(c, 5 + 8 * wait, {130, 226, 255, 255}); DrawCircleV(c, 2 + 5 * wait, WHITE);
                people([&](int, const Fighter& f) { if (Vector2Distance(f.Center(), c) < kPulseReach && m.Sees(c, f.Center())) DrawLineEx(c, f.Center(), 1, Dim({255, 110, 110, 255}, .55f * wait * ease)); });
            } else if (since < .45f) {
                const float q = since / .45f, r = kPulseReach * std::sqrt(q); BeginBlendMode(BLEND_ADDITIVE); DrawCircleV(c, r, Dim({60, 150, 255, 255}, .35f * (1 - q))); DrawRing(c, std::max(0.0f, r - 16), r, 0, 360, 72, Dim({170, 236, 255, 255}, 1 - q)); EndBlendMode();
            }
            break;
        }
        case HazardKind::Sandworm: tint({230, 180, 90, 255}, .13f); falling(40, 20, 60, [&](int, Vector2 p) { DrawRectangleRec({p.x, p.y, 4, 1}, Dim({250, 220, 160, 255}, .6f * ease)); }); break;
        case HazardKind::Updraft:
            for (int k = std::max(0, static_cast<int>((corner.x - 260) / 330)); k < static_cast<int>((corner.x + vw) / 330) + 1; ++k) {
                const float x = m.UpdraftX(k); if (x > m.Across()) break;
                DrawRectangleGradientH(static_cast<int>(x - kUpdraftWide), static_cast<int>(corner.y), static_cast<int>(kUpdraftWide), vh_, Dim({190, 236, 255, 255}, .05f * ease), Dim({210, 244, 255, 255}, .26f * ease)); DrawRectangleGradientH(static_cast<int>(x), static_cast<int>(corner.y), static_cast<int>(kUpdraftWide), vh_, Dim({210, 244, 255, 255}, .26f * ease), Dim({190, 236, 255, 255}, .05f * ease));
                for (int j = 0; j < 16; ++j) { const float y = Wrap(Hash(j + k * 31) * 600 - corner.y - time_ * (260 + 160 * Hash(j + 4)), vh + 60) - 30, off = (Hash(j * 3 + k) - .5f) * kUpdraftWide * 1.8f + 5 * std::sin(time_ * 4 + j); DrawRectangleRec({std::floor(x + off), std::floor(corner.y + y), 2, 16 + 20 * Hash(j + 8)}, Dim(WHITE, .6f * ease)); }
                for (int j = 0; j < 4; ++j) { const float y = Wrap(Hash(j + k * 17 + 90) * 500 - corner.y - time_ * 190, vh + 20) - 10; Pixel({x + 30 * std::sin(time_ * 3 + j * 2), corner.y + y}, 3, Dim(j % 2 ? Color{250, 226, 120, 255} : Color{160, 220, 110, 255}, ease)); }
            }
            break;
        case HazardKind::SoulSwap:
            tint({50, 20, 90, 255}, .24f);
            for (int k = 0; k < 9; ++k) {  // loose souls
                const float x = Wrap(Hash(k) * 900 + time_ * (26 + 30 * Hash(k + 4)) - corner.x * .7f, vw + 60) - 30, y = Wrap(Hash(k + 60) * 500 - corner.y * .7f - time_ * 22, vh + 60) - 30 + 8 * std::sin(time_ * 2 + k); const Vector2 p{corner.x + x, corner.y + y}; const Color c = Dim({190, 236, 255, 255}, .5f * ease);
                DrawCircleV(p, 7, c); for (int j = 1; j < 6; ++j) DrawCircleV({p.x + 3 * std::sin(time_ * 6 - j + k), p.y + j * 4.0f}, 6.5f - j, c); Pixel({p.x - 2, p.y - 1}, 2, Dim(kInk, ease)); Pixel({p.x + 3, p.y - 1}, 2, Dim(kInk, ease));
            }
            if (since < 0) people([&](int i, const Fighter& f) { const float r = 44 * (1 - wait) + 10; DrawRing(f.Center(), r - 1.5f, r, time_ * 200 + i * 40, time_ * 200 + i * 40 + 260, 24, Dim(i == me ? Color{255, 230, 130, 255} : Color{200, 140, 255, 255}, wait * ease)); });
            break;
        case HazardKind::SugarRush:
            if (age < m.hazard.total * .62f) { edges({255, 110, 200, 255}, .34f + .14f * std::sin(time_ * 11)); falling(50, 120, 16, [&](int k, Vector2 p) { DrawRectangleRec({p.x, p.y, k % 2 ? 5.0f : 2.0f, k % 2 ? 2.0f : 5.0f}, Dim(ColorFromHSV(Hash(k) * 360, .55f, 1), ease)); }); }
            else { tint({70, 80, 130, 255}, .26f); people([&](int i, const Fighter& f) { const float q = Wrap(time_ * .7f + i * .37f, 1); Text("z", f.Center().x + 8 + 5 * q, f.Center().y - 20 - 16 * q, 10, Dim({210, 220, 255, 255}, (1 - q) * ease)); }); }
            break;
        case HazardKind::Airlock: {
            const Vector2 c = m.hazard.at; const float r = 40 * ease; tint({10, 14, 40, 255}, .18f);
            BeginBlendMode(BLEND_ADDITIVE);
            for (int k = 0; k < Few(80); ++k) { const float q = Wrap(Hash(k) + time_ * (.5f + .4f * Hash(k + 31)), 1), d = r + (kAirlockReach * .8f - r) * (1 - q) * (1 - q), a = Hash(k + 77) * 2 * PI; const Vector2 o{std::cos(a), std::sin(a)}; DrawLineEx({c.x + o.x * d, c.y + o.y * d}, {c.x + o.x * (d + 6 + 22 * q), c.y + o.y * (d + 6 + 22 * q)}, 1.5f, Dim({190, 226, 255, 255}, q * ease)); }
            EndBlendMode();
            DrawCircleV(c, r + 11, kInk); DrawCircleV(c, r + 9, {120, 128, 152, 255}); DrawCircleV(c, r + 4, {70, 76, 100, 255}); for (int k = 0; k < 12; ++k) { const float a = k * PI / 6; DrawCircleV({c.x + std::cos(a) * (r + 6.5f), c.y + std::sin(a) * (r + 6.5f)}, 2, {206, 212, 230, 255}); }
            DrawCircleV(c, r, {6, 6, 22, 255}); for (int k = 0; k < 26; ++k) { const float a = Hash(k + 5) * 2 * PI + time_ * .2f, d = Hash(k + 50) * (r - 3); Pixel({c.x + std::cos(a) * d, c.y + std::sin(a) * d}, k % 5 ? 1.0f : 2.0f, k % 4 ? WHITE : Color{150, 200, 255, 255}); }
            DrawRing(c, r + 12, r + 15, time_ * 120, time_ * 120 + 90, 16, {255, 190, 60, 255}); DrawRing(c, r + 12, r + 15, time_ * 120 + 180, time_ * 120 + 270, 16, {255, 190, 60, 255});
            break;
        }
        case HazardKind::SharkTide: {
            const float y = m.TideY(); if (y > bottom + 20) break; const float top = std::max(y, corner.y);
            DrawRectangleGradientV(static_cast<int>(corner.x), static_cast<int>(top), vw_, static_cast<int>(bottom - top) + 1, {40, 150, 210, 120}, {14, 50, 120, 205});
            if (y >= corner.y - 20) {
                for (int k = 0; k <= vw_ / 4; ++k) { const float x = std::floor(corner.x / 4) * 4 + k * 4, h = std::round(std::sin(time_ * 2.2f + x * .05f) * 2.6f); DrawRectangleRec({x, y - 1 + h, 4, 4}, {120, 214, 246, 220}); DrawRectangleRec({x, y - 2 + h, 4, 1}, WHITE); }
                for (int k = 0; k < 5; ++k) {  // fins that come and go
                    const float way = k % 2 ? 1.0f : -1.0f, x = corner.x + Wrap(Hash(k + 3) * 900 - corner.x + way * time_ * (60 + 26 * k), vw + 80) - 40, h = 3 * std::sin(time_ * 2 + k);
                    DrawTriangle({x - way * 8, y - 16 + h}, {x - 12, y + 3}, {x + 12, y + 3}, kInk); DrawTriangle({x - way * 7, y - 13 + h}, {x - 9, y + 3}, {x + 9, y + 3}, {96, 120, 150, 255}); DrawRectangleRec({x - way * 26 - 10, y, 20, 1}, Dim(WHITE, .7f));
                }
            }
            for (int k = 0; k < 3; ++k) {  // and the whole animal, lower
                const float way = k % 2 ? 1.0f : -1.0f, x = corner.x + Wrap(Hash(k + 23) * 900 - corner.x + way * time_ * (80 + 20 * k), vw + 140) - 70, py = y + 46 + k * 40; if (py > bottom + 20) continue; const Color c{50, 76, 112, 230};
                DrawEllipse(static_cast<int>(x), static_cast<int>(py), 30, 9, c); DrawEllipse(static_cast<int>(x), static_cast<int>(py) + 3, 24, 5, {150, 176, 196, 230}); const float wag = 6 * std::sin(time_ * 9 + k);
                for (int s = -1; s <= 1; s += 2) { const Vector2 a{x - way * 26, py}, b{x - way * 44, py + s * 11 + wag * .4f}, d{x - way * 34, py + s * 1.0f}; DrawTriangle(a, b, d, c); DrawTriangle(a, d, b, c); }
                DrawTriangle({x - way * 2, py - 20}, {x - 9, py - 6}, {x + 9, py - 6}, c); Pixel({x + way * 20, py - 2}, 2, WHITE);
            }
            break;
        }
        case HazardKind::TimeStop: {
            const bool still = m.TimeStopped(); const Vector2 c{corner.x + vw * .5f, corner.y + vh * .5f}; const float R = vh * .42f;
            if (still) tint({40, 90, 150, 255}, .3f); else tint({180, 140, 60, 255}, .07f);
            const Color k1 = still ? Color{170, 226, 255, 255} : Color{255, 222, 140, 255}; const float a = (still ? .5f : .2f) * ease, hand = still ? m.Beat().warn * 90 : turn * 90;
            DrawRing(c, R - 3, R, 0, 360, 72, Dim(k1, a)); for (int k = 0; k < 12; ++k) { const float q = k * PI / 6; DrawLineEx({c.x + std::cos(q) * (R - 14), c.y + std::sin(q) * (R - 14)}, {c.x + std::cos(q) * (R - 5), c.y + std::sin(q) * (R - 5)}, k % 3 ? 2.0f : 4.0f, Dim(k1, a)); }
            for (int k = 0; k < 2; ++k) { const float q = (hand * (k ? 1 : .2f) - 90) * DEG2RAD, len = R * (k ? .78f : .5f); DrawLineEx(c, {c.x + std::cos(q) * len, c.y + std::sin(q) * len}, k ? 3.0f : 5.0f, Dim(k1, a)); }
            if (still) for (const Shot& s : m.shots) if (Visible(s.pos, 20)) DrawRing(s.pos, s.radius + 4, s.radius + 5.5f, 0, 360, 16, Dim({190, 236, 255, 255}, .8f));
            break;
        }
        case HazardKind::CowRain: edges({130, 200, 90, 255}, .24f); falling(22, 50, 30, [&](int k, Vector2 p) { DrawRectangleRec({p.x, p.y, 5, 1}, Dim(k % 2 ? Color{240, 210, 110, 255} : Color{214, 176, 80, 255}, ease)); }); break;
        case HazardKind::GlassWalls:
            for (int y = std::max(0, y0); y < y1; ++y) for (int x = std::max(0, x0); x < x1; ++x) if (world::IsSolid(m.map, x, y)) {
                const float gx = x * 16.0f, gy = y * 16.0f, shine = Wrap((x + y) * .11f - time_ * .6f, 1);
                DrawRectangleRec({gx, gy, 16, 16}, Dim({150, 236, 255, 255}, (.34f + (shine < .1f ? .4f : 0)) * ease)); DrawLineEx({gx + 3, gy + 13}, {gx + 13, gy + 3}, 1, Dim(WHITE, .35f * ease));
                if (!world::IsSolid(m.map, x, y - 1)) DrawRectangleRec({gx, gy, 16, 2}, Dim(WHITE, .8f * ease));
            }
            break;
        case HazardKind::MagicAct:
            edges({170, 60, 220, 255}, .34f);
            falling(26, 54, 34, [&](int k, Vector2 p) {
                if (k % 2) { const float w = 6 * std::fabs(std::cos(time_ * 3 + k)) + 1; DrawRectangleRec({p.x - w * .5f, p.y, w, 9}, Dim(WHITE, ease)); if (w > 4) Pixel({p.x, p.y + 4.5f}, 3, Dim(k % 4 == 1 ? Color{226, 40, 70, 255} : kInk, ease)); }
                else { const float s = 2 + 3 * std::fabs(std::sin(time_ * 4 + k)); const Color c = Dim({255, 226, 120, 255}, ease); DrawRectangleRec({p.x - s, p.y, s * 2 + 1, 1}, c); DrawRectangleRec({p.x, p.y - s, 1, s * 2 + 1}, c); }
            });
            if (since > 0 && since < .4f) people([&](int i, const Fighter& f) { const float q = since / .4f; for (int k = 0; k < 8; ++k) { const float a = k * PI / 4 + i; Pixel({f.Center().x + std::cos(a) * 26 * q, f.Center().y + std::sin(a) * 26 * q}, 3, Dim(ColorFromHSV(k * 45.0f, .6f, 1), 1 - q)); } });
            break;
        case HazardKind::ArrowVolley: {
            tint({60, 30, 20, 255}, .14f); if (since < 0) edges({255, 70, 50, 255}, .5f * wait);
            const float fall = since * 1100;  // each column down to the first thing in its way
            if (since > -.3f && since < 1.3f) for (int k = 0; k <= vw_ / 13; ++k) {
                const float x = std::floor(corner.x / 13) * 13 + k * 13 + 5 * Hash(static_cast<int>(corner.x / 13) + k); const int tx = static_cast<int>(x / 16);
                float ground = bottom + 30; const int from = std::max(1, static_cast<int>(corner.y / 16)); if (m.Roofed({x, corner.y + 8})) continue;
                for (int y = from; y < y1; ++y) if (world::IsSolid(m.map, tx, y)) { ground = y * 16.0f; break; }
                const float tip = std::min(ground + 2, corner.y + 330 + fall - 120 * Hash(tx * 3 + k)); if (tip < corner.y) continue;
                const float a = tip >= ground ? std::clamp((1.3f - since) * 2, 0.0f, 1.0f) : 1.0f;
                DrawLineEx({x, tip - 18}, {x, tip}, 1.5f, Dim({150, 104, 66, 255}, a)); DrawRectangleRec({x - 2, tip - 20, 4, 5}, Dim({236, 232, 224, 255}, a)); if (tip < ground) DrawTriangle({x, tip + 3}, {x + 2.5f, tip - 3}, {x - 2.5f, tip - 3}, {206, 212, 226, 255});
            }
            if (since < 0) people([&](int i, const Fighter& f) { const Vector2 c = f.Center(); const bool safe = m.Roofed(c); if (i == me || !safe) Text(safe ? "a salvo" : "!", c.x, c.y - 34, 10, Dim(safe ? ink::Good : ink::Bad, wait * ease), Align::Center); });
            break;
        }
        case HazardKind::GhostTrain: {
            const float y = m.hazard.at.y; tint({16, 30, 50, 255}, .2f);
            for (float x = std::floor(corner.x / 20) * 20; x < corner.x + vw + 20; x += 20) { DrawRectangleRec({x, y - 1, 5, 5}, Dim({110, 80, 70, 255}, .8f * ease)); } DrawRectangleRec({corner.x, y - 2, vw, 2}, Dim({150, 220, 220, 255}, .9f * ease));
            if (since < 0) {
                DrawRectangleRec({corner.x, y - kTrainTall, vw, kTrainTall}, Dim({255, 70, 60, 255}, (.08f + .12f * wait * throb) * ease));
                for (int k = 0; k < 9; ++k) { const float x = corner.x + Wrap(k * 90.0f + dir * time_ * 260 - corner.x, vw + 90) - 45, cy = y - kTrainTall * .5f; for (int s = -1; s <= 1; s += 2) DrawLineEx({x, cy}, {x - dir * 14, cy + s * 12.0f}, 4, Dim({255, 110, 90, 255}, (.4f + .6f * wait) * ease)); }
            } else {
                const float nose = m.TrainX(); const Color ghost{126, 236, 214, 235}, dark{30, 74, 84, 245};
                for (int k = 3; k >= 0; --k) {
                    const float len = 146, back = nose - dir * (k * 156.0f + len), left = std::min(back, back + dir * len); if (left > corner.x + vw + 20 || left + len < corner.x - 20) continue;
                    DrawRectangleRec({left, y - 54, len, 46}, kInk); DrawRectangleRec({left + 2, y - 52, len - 4, 42}, dark); DrawRectangleRec({left + 2, y - 52, len - 4, 5}, ghost); DrawRectangleRec({left + 2, y - 20, len - 4, 3}, ghost);
                    for (int i = 0; i < (k ? 5 : 2); ++i) { const float wx = k ? left + 12 + i * 27 : (dir > 0 ? left + 12 + i * 27 : left + len - 30 - i * 27); DrawRectangleRec({wx, y - 42, 18, 15}, kInk); DrawRectangleRec({wx + 1, y - 41, 16, 13}, {255, 232, 150, 255}); if ((i + k) % 2) { DrawCircleV({wx + 9, y - 33}, 4, dark); DrawRectangleRec({wx + 4, y - 30, 10, 2}, dark); } }
                    for (int i = 0; i < 4; ++i) { const Vector2 w{left + 18 + i * 37, y - 8}; DrawCircleV(w, 9, kInk); DrawCircleV(w, 7, ghost); DrawCircleV(w, 3, dark); const float a = time_ * 22 + i; DrawLineEx(w, {w.x + std::cos(a) * 7, w.y + std::sin(a) * 7}, 2, dark); }
                    if (!k) {  // the engine: chimney, grille and its light
                        const float fx = nose - dir * 26; DrawRectangleRec({fx - 8, y - 72, 16, 20}, kInk); DrawRectangleRec({fx - 6, y - 70, 12, 18}, dark); DrawRectangleRec({fx - 10, y - 74, 20, 5}, ghost);
                        DrawTriangle({nose + dir * 20, y}, {nose, y - 24}, {nose, y}, ghost); DrawTriangle({nose + dir * 20, y}, {nose, y}, {nose, y - 24}, ghost); DrawCircleV({nose - dir * 6, y - 38}, 8, {255, 250, 200, 255});
                        BeginBlendMode(BLEND_ADDITIVE); DrawTriangle({nose, y - 38}, {nose + dir * 220, y + 14}, {nose + dir * 220, y - 92}, {255, 244, 170, 60}); DrawTriangle({nose, y - 38}, {nose + dir * 220, y - 92}, {nose + dir * 220, y + 14}, {255, 244, 170, 60}); EndBlendMode();
                        if (particles_.size() < 700) particles_.push_back({{fx, y - 76}, {-dir * 60, -50}, {190, 240, 232, 255}, 1, 1, 6, -30, false});
                    }
                }
            }
            break;
        }
        case HazardKind::Mutation:
            edges({120, 255, 80, 255}, .32f + .1f * throb);
            for (int k = 0; k < Few(34); ++k) { const float x = Wrap(Hash(k) * 900 - corner.x * .9f + 8 * std::sin(time_ * 2 + k), vw + 20) - 10, y = Wrap(Hash(k + 80) * 600 - corner.y * .9f - time_ * (40 + 50 * Hash(k + 3)), vh + 20) - 10, r = 2 + 4 * Hash(k + 7); DrawCircleLines(static_cast<int>(corner.x + x), static_cast<int>(corner.y + y), r, Dim({170, 255, 110, 255}, .8f * ease)); Pixel({corner.x + x - r * .4f, corner.y + y - r * .4f}, 1, Dim(WHITE, ease)); }
            people([&](int, const Fighter& f) { if (f.scale > 1) { BeginBlendMode(BLEND_ADDITIVE); art_.DrawGlow(f.Center(), 40, Dim({255, 90, 60, 255}, .5f * ease)); EndBlendMode(); } });
            break;
        case HazardKind::Jellyfish: {
            tint({20, 60, 130, 255}, .16f);
            const float up = m.Past() * 42; const int cx0 = static_cast<int>(std::floor(corner.x / kJellyCell.x)) - 1, cy0 = static_cast<int>(std::floor((corner.y + up) / kJellyCell.y)) - 1;
            for (int b = cy0; b < cy0 + static_cast<int>(vh / kJellyCell.y) + 4; ++b) for (int a = cx0; a < cx0 + static_cast<int>(vw / kJellyCell.x) + 4; ++a) {
                const Vector2 p = m.JellyIn(a, b); if (!Visible(p, 50)) continue;
                const float q = .5f + .5f * std::sin(time_ * 3 + a * 2 + b), w = 15 + 3 * q; const Color c = (a + b) % 2 ? Color{255, 120, 220, 255} : Color{110, 210, 255, 255};
                BeginBlendMode(BLEND_ADDITIVE); art_.DrawGlow(p, 46, Dim(c, .6f * ease)); EndBlendMode();
                for (int k = 0; k < 5; ++k) { Vector2 o{p.x + (k - 2) * 5.0f, p.y + 2}; for (int j = 1; j < 7; ++j) { const Vector2 n{p.x + (k - 2) * 5.0f + 3 * std::sin(time_ * 4 + j * .8f + k), p.y + 2 + j * 4.5f}; DrawLineEx(o, n, 2, Dim(c, (.9f - j * .1f) * ease)); o = n; } }
                DrawCircleSector(p, w + 1.5f, 180, 360, 20, Dim(kInk, .8f * ease)); DrawCircleSector(p, w, 180, 360, 20, Dim(c, .9f * ease)); DrawRectangleRec({p.x - w, p.y - 1, w * 2, 4}, Dim(Mix(c, WHITE, .5f), ease)); DrawEllipse(static_cast<int>(p.x - 4), static_cast<int>(p.y - 8), 4, 3, Dim(WHITE, .7f * ease));
                if (q > .8f) for (int k = 0; k < 3; ++k) { const float t = rng_.Unit() * 2 * PI; DrawLineEx({p.x + std::cos(t) * 14, p.y + std::sin(t) * 10}, {p.x + std::cos(t) * 24, p.y + std::sin(t) * 20}, 1.5f, Dim({255, 255, 190, 255}, ease)); }
            }
            break;
        }
        case HazardKind::Honor:
            tint({60, 0, 10, 255}, .12f); edges({190, 20, 40, 255}, .34f);
            falling(50, 40, 40, [&](int k, Vector2 p) { DrawRectangleRec({p.x, p.y, static_cast<int>(time_ * 3 + k) % 2 ? 4.0f : 2.0f, 2}, Dim(k % 3 ? Color{255, 170, 200, 255} : Color{255, 214, 228, 255}, ease)); });
            if (me >= 0 && m.fighters[me].alive) for (int k = 0; k < 12; ++k) DrawRing(m.fighters[me].Center(), kHonorReach - 1.5f, kHonorReach, time_ * 30 + k * 30, time_ * 30 + k * 30 + 16, 6, Dim({255, 210, 110, 255}, .7f * ease));
            break;
        default: break;
    }
}
}  // namespace ac::royale
