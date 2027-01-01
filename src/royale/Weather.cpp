// What the events of the arena look like: tornado, storm, snow, night, fog,
// the black hole, and the giant boss.
#include "royale/View.h"
#include "royale/Lang.h"

#include "raymath.h"
#include "world/Collision.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace ac::royale {
namespace {
Color Dim(Color c, float a) { c.a = static_cast<unsigned char>(c.a * std::clamp(a, 0.0f, 1.0f)); return c; }
float Hash(int n) { uint32_t h = static_cast<uint32_t>(n) * 2654435761u; h = (h ^ (h >> 15)) * 2246822519u; return ((h ^ (h >> 13)) & 4095) / 4095.0f; }
float Wrap(float v, float size) { v = std::fmod(v, size); return v < 0 ? v + size : v; }
void Pixel(Vector2 p, float s, Color c) { DrawRectangleRec({std::floor(p.x - s * .5f), std::floor(p.y - s * .5f), std::ceil(s), std::ceil(s)}, c); }
constexpr int kVeilW = kMaxViewW / 4 + 1, kVeilH = kMaxViewH / 4 + 2;
}  // namespace

void View::DrawWeather(const Match& m, Vector2 corner) {
    const HazardKind kind = m.hazard.Active() ? m.hazard.kind : HazardKind::None;
    const float age = m.hazard.total - m.hazard.left, ease = std::clamp(std::min(age * 1.5f, m.hazard.left * 1.5f), 0.0f, 1.0f);
    if (kind == HazardKind::Tornado) {
        const Vector2 foot = m.TornadoAt();
        for (float y = std::min(foot.y, std::floor(corner.y / 4) * 4 + vh_ + 4); y > corner.y - 6; y -= 4) {
            const float up = foot.y - y, half = 16 + (kTornadoRadius - 10) * (1 - std::exp(-up / 210)), bend = std::sin(time_ * 1.9f + up * .013f) * (8 + up * .03f);
            const float x = foot.x + bend; if (x + half < corner.x || x - half > corner.x + vw_) continue;
            const int row = static_cast<int>(y / 4);
            DrawRectangleRec({x - half, y, half * 2, 4}, Dim({150, 146, 166, 255}, .34f * ease)); DrawRectangleRec({x - half * .62f, y, half * 1.24f, 4}, Dim({104, 98, 124, 255}, .3f * ease));
            for (int k = 0; k < 3; ++k) {  // bands that turn around it
                const float turn = time_ * (9 - up * .004f) + row * .55f + k * 2.1f, side = std::sin(turn), front = std::cos(turn);
                const float len = half * (.35f + .4f * std::fabs(front));
                DrawRectangleRec({std::floor(x + side * half * .75f - len * .5f), y, std::floor(len), front > 0 ? 3.0f : 2.0f}, Dim(front > 0 ? Color{232, 230, 242, 255} : Color{84, 78, 104, 255}, (front > 0 ? .55f : .4f) * ease));
            }
        }
        for (int k = 0; k < 40; ++k) {  // what it carries
            const float up = Wrap(Hash(k) * 700 + time_ * (120 + 90 * Hash(k + 50)), 700), turn = time_ * 7 + k * 1.7f, half = 24 + kTornadoRadius * (1 - std::exp(-up / 210));
            Pixel({foot.x + std::sin(turn) * half, foot.y - up}, 2 + 3 * Hash(k + 9), Mix(art_.Theme(m.theme).dust, {96, 74, 60, 255}, Hash(k + 7)));
        }
    }
    if (kind == HazardKind::BlackHole) {
        const Vector2 c = m.hazard.at; const float r = 36 * ease + 2 * std::sin(time_ * 9);
        BeginBlendMode(BLEND_ADDITIVE);
        art_.DrawGlow(c, 150 * ease, {150, 70, 255, 170});
        for (int k = 0; k < Few(90); ++k) {  // light falling in spirals
            const float t = Wrap(Hash(k) + time_ * (.32f + .2f * Hash(k + 31)), 1), d = r + (kHoleRadius * .85f - r) * (1 - t) * (1 - t), a = Hash(k + 77) * 2 * PI + t * 7;
            const Vector2 p{c.x + std::cos(a) * d, c.y + std::sin(a) * d * .8f}, q{c.x + std::cos(a - .09f) * (d + 5), c.y + std::sin(a - .09f) * (d + 5) * .8f};
            DrawLineEx(q, p, 1.6f, Dim(k % 3 ? Color{190, 120, 255, 255} : Color{255, 190, 120, 255}, t * ease));
        }
        EndBlendMode();
        for (int k = 0; k < 5; ++k) DrawRing(c, r + 3 + k * 5, r + 6 + k * 5, time_ * (240 - k * 30) + k * 60, time_ * (240 - k * 30) + k * 60 + 250, 40, Dim(k % 2 ? Color{255, 176, 96, 255} : Color{214, 140, 255, 255}, (.95f - k * .16f) * ease));
        DrawCircleV(c, r + 2, {255, 230, 200, 255}); DrawCircleV(c, r, {6, 3, 14, 255});
    }
    if (kind == HazardKind::Storm) {
        DrawRectangleRec({corner.x, corner.y, static_cast<float>(vw_), static_cast<float>(vh_)}, Dim({10, 14, 40, 255}, .36f * ease));
        for (int k = 0; k < Few(110); ++k) {
            const float x = Wrap(Hash(k) * 700 - corner.x * 1.0f + time_ * -170, vw_ + 40.0f), y = Wrap(Hash(k + 200) * 500 - corner.y + time_ * (560 + 160 * Hash(k + 5)), vh_ + 30.0f);
            DrawLineEx({corner.x + x, corner.y + y - 20}, {corner.x + x - 4, corner.y + y - 6}, 1, Dim({170, 200, 255, 255}, .5f * ease));
        }
    }
    if (kind == HazardKind::Blizzard) {
        DrawRectangleRec({corner.x, corner.y, static_cast<float>(vw_), static_cast<float>(vh_)}, Dim({206, 226, 250, 255}, .2f * ease));
        for (int k = 0; k < Few(210); ++k) {
            const float depth = .5f + Hash(k + 11), x = Wrap(Hash(k) * 900 - corner.x * depth + time_ * -250 * depth + 14 * std::sin(time_ * 2 + k), vw_ + 20.0f), y = Wrap(Hash(k + 400) * 600 - corner.y * depth + time_ * (70 + 70 * Hash(k + 3)), vh_ + 20.0f);
            const float s = depth > 1.1f ? 3.0f : depth > .75f ? 2.0f : 1.0f;
            DrawRectangleRec({std::floor(corner.x + x - 10), std::floor(corner.y + y - 10), s + 1, s}, Dim(WHITE, (.45f + .5f * Hash(k + 8)) * ease));
        }
        for (int k = 0; k < 7; ++k) { const float y = Wrap(Hash(k + 60) * 270 + time_ * 14, vh_), x = Wrap(Hash(k + 70) * 900 - time_ * (420 + 60 * k), 1100) - 300; DrawRectangleGradientH(static_cast<int>(corner.x + x), static_cast<int>(corner.y + y), 220, 5, Dim(WHITE, .3f * ease), Dim(WHITE, 0)); }
    }
    // The events of 4.0. Small helpers first: a tint, bright borders, rain and things that fall.
    auto tint = [&](Color c, float a) { DrawRectangleRec({corner.x, corner.y, static_cast<float>(vw_), static_cast<float>(vh_)}, Dim(c, a * ease)); };
    auto edges = [&](Color c, float a) {
        const int x = static_cast<int>(corner.x), y = static_cast<int>(corner.y); const Color on = Dim(c, a * ease), off = Dim(c, 0);
        DrawRectangleGradientV(x, y, vw_, 34, on, off); DrawRectangleGradientV(x, y + vh_ - 34, vw_, 34, off, on); DrawRectangleGradientH(x, y, 44, vh_, on, off); DrawRectangleGradientH(x + vw_ - 44, y, 44, vh_, off, on);
    };
    auto rain = [&](int n, Color c, float vx, float vy, float len, float a) {
        const Vector2 way = Vector2Normalize({vx, vy});
        for (int k = 0; k < Few(n); ++k) {
            const float x = Wrap(Hash(k) * 900 - corner.x + time_ * vx, vw_ + 40.0f), y = Wrap(Hash(k + 200) * 700 - corner.y + time_ * vy * (.8f + .4f * Hash(k + 5)), vh_ + 40.0f);
            const Vector2 p{corner.x + x - 20, corner.y + y - 20}; DrawLineEx(p, {p.x - way.x * len, p.y - way.y * len}, 1, Dim(c, a * ease));
        }
    };
    auto falling = [&](int n, float vy, auto&& each) {
        for (int k = 0; k < Few(n); ++k) {
            const float x = Wrap(Hash(k + 30) * 900 - corner.x * .9f + 10 * std::sin(time_ * 1.5f + k), vw_ + 40.0f), y = Wrap(Hash(k + 230) * 700 - corner.y * .9f + time_ * vy * (.7f + .6f * Hash(k + 9)), vh_ + 40.0f);
            each(k, Vector2{std::floor(corner.x + x - 20), std::floor(corner.y + y - 20)});
        }
    };
    // Every floor in sight, for the events that change it.
    auto floors = [&](auto&& each) {
        const int x0 = static_cast<int>(corner.x / 16) - 1, y0 = static_cast<int>(corner.y / 16) - 1;
        for (int y = std::max(1, y0); y < y0 + vh_ / 16 + 3; ++y) for (int x = std::max(0, x0); x < x0 + vw_ / 16 + 3; ++x)
            if ((world::IsSolid(m.map, x, y) && !world::IsSolid(m.map, x, y - 1)) || world::IsPlatform(m.map, x, y)) each(x * 16.0f, y * 16.0f, x);
    };
    const float throb = .5f + .5f * std::sin(time_ * 5);
    switch (kind) {
        case HazardKind::AcidRain: tint({70, 120, 30, 255}, .22f); rain(110, {190, 255, 90, 255}, -40, 430, 11, .75f); break;
        case HazardKind::HeatWave:
            tint({255, 120, 30, 255}, .17f); edges({255, 90, 20, 255}, .35f + .1f * throb);
            for (int k = 0; k < 16; ++k) { const float y = Wrap(Hash(k) * 300 - time_ * 26, vh_ + 10.0f), x = Wrap(Hash(k + 40) * 800 - corner.x, vw_ + 80.0f) - 40; for (int j = 0; j < 9; ++j) DrawRectangleRec({corner.x + x + j * 5, std::floor(corner.y + y + 2.4f * std::sin(time_ * 5 + j * .8f + k)), 5, 1}, Dim({255, 230, 170, 255}, .4f * ease)); }
            break;
        case HazardKind::Wind:
            for (int k = 0; k < 26; ++k) { const float x = Wrap(Hash(k) * 1000 + time_ * m.hazard.dir * (420 + 200 * Hash(k + 3)) - corner.x, vw_ + 160.0f) - 80, y = Wrap(Hash(k + 90) * 500 - corner.y, static_cast<float>(vh_)) + 6 * std::sin(time_ * 3 + k); DrawRectangleRec({std::floor(corner.x + x), std::floor(corner.y + y), 30 + 40 * Hash(k + 6), 1}, Dim(WHITE, .5f * ease)); }
            for (int k = 0; k < 18; ++k) { const float x = Wrap(Hash(k + 8) * 1000 + time_ * m.hazard.dir * (300 + 120 * Hash(k)) - corner.x, vw_ + 30.0f) - 15, y = Wrap(Hash(k + 120) * 500 - corner.y + 24 * std::sin(time_ * 2 + k), static_cast<float>(vh_)); Pixel({corner.x + x, corner.y + y}, 3, Mix(art_.Theme(m.theme).dust, {120, 190, 90, 255}, Hash(k + 2))); }
            break;
        case HazardKind::HeavyGravity: tint({60, 20, 90, 255}, .2f); rain(60, {200, 150, 255, 255}, 0, 520, 20, .35f); break;
        case HazardKind::Ice:
            tint({150, 210, 255, 255}, .1f);
            floors([&](float x, float y, int n) { DrawRectangleRec({x, y, 16, 3}, Dim({196, 238, 255, 255}, .95f * ease)); DrawRectangleRec({x, y, 16, 1}, Dim(WHITE, ease)); if (n % 3 == 0) DrawRectangleRec({x + 4, y + 3, 2, 4}, Dim({196, 238, 255, 255}, .8f * ease)); if (std::fmod(time_ + n * .7f, 3.0f) < .2f) Pixel({x + 9, y - 1}, 2, WHITE); });
            break;
        case HazardKind::Geysers: tint({220, 240, 255, 255}, .06f); break;
        case HazardKind::DoubleDamage: edges({255, 60, 40, 255}, .4f + .2f * throb); break;
        case HazardKind::HealRain: tint({80, 255, 140, 255}, .06f); falling(34, 60, [&](int, Vector2 p) { const Color c = Dim({130, 255, 160, 255}, .85f * ease); DrawRectangleRec({p.x - 2, p.y, 5, 1}, c); DrawRectangleRec({p.x, p.y - 2, 1, 5}, c); }); break;
        case HazardKind::EndlessAmmo: edges({255, 190, 60, 255}, .24f); falling(20, 90, [&](int k, Vector2 p) { const Color c = Dim(ink::Gold, .8f * ease); if (static_cast<int>(time_ * 6 + k) % 2) DrawRectangleRec({p.x, p.y, 2, 5}, c); else DrawRectangleRec({p.x, p.y, 5, 2}, c); }); break;
        case HazardKind::GoldShields: edges({255, 206, 80, 255}, .32f + .1f * throb); break;
        case HazardKind::Vampires:
            tint({90, 0, 20, 255}, .2f); edges({160, 0, 30, 255}, .4f);
            for (int k = 0; k < 9; ++k) { const float x = Wrap(Hash(k) * 900 + time_ * (60 + 50 * Hash(k + 4)) - corner.x * .5f, vw_ + 40.0f) - 20, y = 20 + Hash(k + 60) * vh_ * .6f + 12 * std::sin(time_ * 2 + k), flap = std::sin(time_ * 18 + k) * 3; const Vector2 p{corner.x + x, corner.y + y}; for (int s = -1; s <= 1; s += 2) DrawLineEx(p, {p.x + s * 6.0f, p.y - flap}, 2, Dim({40, 8, 24, 255}, .9f * ease)); }
            break;
        case HazardKind::DashFever: edges({80, 220, 255, 255}, .3f + .1f * throb); break;
        case HazardKind::Bouncy: edges(ColorFromHSV(std::fmod(time_ * 60, 360.0f), .7f, 1), .34f); break;
        case HazardKind::Criticals: edges({255, 230, 80, 255}, .34f); falling(16, 50, [&](int k, Vector2 p) { const float s = 2 + 2 * std::fabs(std::sin(time_ * 5 + k)); DrawRectangleRec({p.x - s, p.y, s * 2 + 1, 1}, Dim({255, 236, 120, 255}, ease)); DrawRectangleRec({p.x, p.y - s, 1, s * 2 + 1}, Dim({255, 236, 120, 255}, ease)); }); break;
        case HazardKind::PowerRain: case HazardKind::ChestFever: edges({255, 210, 90, 255}, .4f); break;
        case HazardKind::Pinata: falling(60, 110, [&](int k, Vector2 p) { DrawRectangleRec({p.x, p.y, static_cast<int>(time_ * 8 + k) % 2 ? 3.0f : 1.0f, 3}, Dim(ColorFromHSV(Hash(k) * 360, .75f, 1), ease)); }); break;
        case HazardKind::Trampoline: floors([&](float x, float y, int n) { DrawRectangleRec({x, y, 16, 3}, Dim(n % 2 ? Color{255, 110, 180, 255} : Color{255, 216, 90, 255}, .95f * ease)); DrawRectangleRec({x, y, 16, 1}, Dim(WHITE, .7f * ease)); }); break;
        case HazardKind::Airstrike:
            tint({70, 20, 20, 255}, .14f);
            for (int k = 0; k < 3; ++k) { const float x = Wrap(time_ * m.hazard.dir * 210 + k * 330.0f, vw_ + 200.0f) - 100; const Vector2 p{corner.x + x, corner.y + 24 + k * 13.0f}; const float d = static_cast<float>(m.hazard.dir); const Color c = Dim({26, 24, 40, 255}, .9f * ease); DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y), 22, 4, c); DrawTriangle({p.x - d * 8, p.y - 1}, {p.x - d * 8 + 14 * (d > 0 ? 1 : -1) * 0, p.y + 9}, {p.x + d * 8, p.y}, c); DrawRectangleRec({p.x - d * 21 - 3, p.y - 9, 6, 9}, c); }
            break;
        case HazardKind::Invasion: { const bool blue = std::fmod(time_, .8f) < .4f; edges(blue ? Color{60, 90, 255, 255} : Color{255, 50, 60, 255}, .38f); break; }
        case HazardKind::SkyLasers: tint({80, 0, 20, 255}, .16f); break;
        case HazardKind::HotPotato: edges({255, 80, 40, 255}, .16f + .2f * throb * (1 - m.hazard.left / std::max(1.0f, m.hazard.total))); break;
        case HazardKind::Bounty: {
            BeginBlendMode(BLEND_ADDITIVE);
            const Vector2 p = m.hazard.at; const float top = corner.y - 10;
            if (p.y > top) for (int k = 0; k < 10; ++k) DrawTriangle({p.x, top}, {p.x - 6 - k * 3.0f, p.y + 10}, {p.x + 6 + k * 3.0f, p.y + 10}, Dim({255, 220, 120, 255}, .05f * ease));
            EndBlendMode(); break;
        }
        case HazardKind::Graveyard:
            tint({20, 50, 40, 255}, .28f);
            floors([&](float x, float y, int n) { DrawEllipse(static_cast<int>(x + 8 + 5 * std::sin(time_ + n)), static_cast<int>(y - 2), 15, 5, Dim({130, 220, 170, 255}, .12f * ease)); if (n % 11 == 4) { DrawRectangleRec({x + 4, y - 11, 9, 11}, Dim({96, 104, 118, 255}, ease)); DrawRectangleRec({x + 5, y - 12, 7, 1}, Dim({120, 130, 144, 255}, ease)); DrawRectangleRec({x + 8, y - 9, 1, 5}, Dim({50, 56, 70, 255}, ease)); DrawRectangleRec({x + 6, y - 8, 5, 1}, Dim({50, 56, 70, 255}, ease)); } });
            break;
        case HazardKind::NoShields: edges({130, 130, 160, 255}, .4f); break;
        default: break;
    }
    // What comes out of the ground.
    for (const Strike& s : strikes_) {
        if (s.look == 1 || !Visible(s.at, 120)) continue;
        const float t = 1 - s.life / s.max, up = std::min(1.0f, t * 6) * std::min(1.0f, (1 - t) * 3);
        if (s.look == 2) for (int k = -1; k <= 1; ++k) { const float x = s.at.x + k * 7.0f, tall = (k ? 17.0f : 26.0f) * up; DrawTriangle({x, s.at.y - tall - 2}, {x - 6, s.at.y + 1}, {x + 6, s.at.y + 1}, {20, 14, 30, 255}); DrawTriangle({x, s.at.y - tall}, {x - 4.5f, s.at.y + 1}, {x + 4.5f, s.at.y + 1}, art_.Theme(m.theme).dust); DrawTriangle({x, s.at.y - tall}, {x - 4.5f, s.at.y + 1}, {x - 1, s.at.y + 1}, Mix(art_.Theme(m.theme).dust, WHITE, .4f)); }
        if (s.look == 3) {
            const float tall = 74 * up;
            for (int pass = 0; pass < 2; ++pass) for (int k = 0; k < 20; ++k) { const float q = k / 19.0f, r = 9 - q * 6.4f, x = s.at.x + std::sin(q * 4 + time_ * 7 + s.seed) * 9 * q, y = s.at.y - q * tall; DrawCircleV({x, y}, r + (pass ? 0.0f : 1.4f), pass ? Color{150, 62, 158, 255} : Color{20, 14, 30, 255}); if (pass && k % 3 == 1) DrawCircleV({x + r * .4f, y}, r * .3f, {240, 180, 210, 255}); }
        }
        if (s.look == 4) {
            const float tall = 120 * up;
            DrawRectangleRec({s.at.x - 9, s.at.y - tall, 18, tall}, Dim({150, 210, 250, 255}, .55f * (1 - t))); DrawRectangleRec({s.at.x - 5, s.at.y - tall - 4, 10, tall + 4}, Dim(WHITE, .7f * (1 - t)));
            for (int k = 0; k < 7; ++k) DrawCircleV({s.at.x + (Hash(s.seed + k) - .5f) * 40 * (.3f + t), s.at.y - tall + (Hash(s.seed + k + 9) - .5f) * 26 + t * 26}, 3 + 3 * Hash(s.seed + k + 4), Dim({230, 246, 255, 255}, .7f * (1 - t)));
        }
    }
    // Lightning: three jagged passes, wide and blue to thin and white.
    BeginBlendMode(BLEND_ADDITIVE);
    for (const Strike& s : strikes_) {
        if (s.look != 1 || std::fabs(s.at.x - camera_.x) > vw_ * .5f + 90) continue;
        const float t = s.life / .34f, top = corner.y - 20;
        Vector2 p = s.at; const int steps = std::max(1, static_cast<int>((s.at.y - top) / 18));
        for (int k = 1; k <= steps; ++k) {
            const Vector2 q{s.at.x + (Hash(s.seed + k) - .5f) * (k == 1 ? 6 : 38), s.at.y - 18 * k};
            DrawLineEx(p, q, 13, Dim({70, 110, 255, 255}, .35f * t)); DrawLineEx(p, q, 6, Dim({150, 190, 255, 255}, .8f * t)); DrawLineEx(p, q, 2.5f, Dim(WHITE, t));
            if (Hash(s.seed + k * 7) > .72f) { const Vector2 b{q.x + (Hash(s.seed + k * 3) - .5f) * 90, q.y + 26}; DrawLineEx(q, b, 3, Dim({150, 190, 255, 255}, .6f * t)); }
            p = q;
        }
        art_.DrawGlow(s.at, 110, Dim({170, 200, 255, 255}, t));
    }
    EndBlendMode();
}

// Night and fog: a small picture of how much is hidden, stretched over the
// arena. At night whatever burns opens a hole in it.
void View::DrawVeil(const Match& m, int me, Vector2 corner) {
    const HazardKind now = m.hazard.Active() ? m.hazard.kind : HazardKind::None;
    const bool wants = now == HazardKind::Night || now == HazardKind::Fog;
    if (wants) veilKind_ = now;
    veilT_ = std::clamp(veilT_ + (wants ? .02f : -.03f), 0.0f, 1.0f);
    if (veilT_ <= 0) return;
    static std::vector<Color> pixels(kVeilW * kVeilH);
    static std::vector<float> seen(kVeilW * kVeilH);
    const bool night = veilKind_ == HazardKind::Night;
    std::fill(seen.begin(), seen.end(), 0.0f);
    auto light = [&](Vector2 at, float radius, float power) {
        const float cx = (at.x - corner.x) / 4, cy = (at.y - corner.y) / 4, r = radius / 4;
        const int x0 = std::max(0, static_cast<int>(cx - r)), x1 = std::min(kVeilW - 1, static_cast<int>(cx + r)), y0 = std::max(0, static_cast<int>(cy - r)), y1 = std::min(kVeilH - 1, static_cast<int>(cy + r));
        for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) {
            const float d = ((x + .5f - cx) * (x + .5f - cx) + (y + .5f - cy) * (y + .5f - cy)) / (r * r);
            if (d < 1) seen[y * kVeilW + x] += power * (1 - d) * (1 - d * .4f);
        }
    };
    const int eye = me >= 0 && m.fighters[me].active && m.fighters[me].alive ? me : watching;
    const Vector2 c = eye >= 0 ? m.fighters[eye].Center() : camera_;
    if (night) {
        light(c, 82, .75f);
        int budget = 90;
        for (const Shot& s : m.shots) if (Visible(s.pos, 60) && budget-- > 0) light(s.pos, 46 + s.radius * 5, .9f);
        for (const Flash& f : flashes_) if (Visible(f.pos, 160)) light(f.pos, 34 + f.radius * 2.2f, 1.2f * f.life / f.max);
        for (const Beam& b : beams_) for (int k = 0; k <= 16; ++k) light(Vector2Lerp(b.a, b.b, k / 16.0f), 70, .6f * b.life / .3f);
        for (const Rock& r : rocks_) { const float t = r.time / r.max; light({r.at.x + t * 120, r.at.y - t * 330}, 80, 1); light(r.at, 50, .5f); }
        for (const Strike& s : strikes_) light(s.at, s.look == 1 ? 300.0f : 70.0f, 1.4f * s.life / s.max);
        for (const Chest& x : m.chests) if (!x.open && Visible(x.pos, 40)) light(x.pos, 34, .5f);
        for (const Fighter& f : m.fighters) if (f.active && f.alive && !f.hidden) {
            if (IsGiant(f.kind)) { light(f.Heart(), 150, 1); if (f.kind == K_Dragon) for (int k = 2; k < Match::kDragonPieces; k += 3) light(m.DragonPiece(k), 46, .8f); }
            else if ((f.burn > 0 || f.muzzle > 0) && Visible(f.Center(), 60)) light(f.Center(), 60, .8f);
            else if (Visible(f.Center())) light(f.Center(), 17, .3f);
        }
        const int x0 = static_cast<int>(corner.x / 16), y0 = static_cast<int>(corner.y / 16);
        for (int y = y0; y <= y0 + vh_ / 16 + 1; ++y) for (int x = x0; x <= x0 + vw_ / 16 + 1; x += 2) if (world::TileAt(m.map, x, y) == '~' && world::TileAt(m.map, x, y - 1) != '~') light({x * 16.0f + 8, y * 16.0f}, 44, .4f);
    } else light(c, 185, 1.25f);
    const Color dark = night ? Color{5, 5, 20, 255} : Color{188, 194, 208, 255};
    // The waves of the fog, split by column and by row: thousands of sines less.
    static std::array<float, kVeilW> bankX, driftS, driftC; static std::array<float, kVeilH> bankY, sway, swayC;
    if (!night) {
        for (int x = 0; x < kVeilW; ++x) { const float wx = corner.x + x * 4; bankX[x] = std::sin(wx * .021f + time_ * .5f); driftS[x] = std::sin(wx * .053f - time_ * .8f); driftC[x] = std::cos(wx * .053f - time_ * .8f); }
        for (int y = 0; y < kVeilH; ++y) { const float wy = corner.y + y * 4; bankY[y] = std::sin(wy * .034f - time_ * .23f); sway[y] = std::sin(wy * .02f); swayC[y] = std::cos(wy * .02f); }
    }
    for (int y = 0; y < kVeilH; ++y) for (int x = 0; x < kVeilW; ++x) {
        float hide = night ? .97f : .93f;
        if (!night) hide += .10f * (bankX[x] * bankY[y] + .5f * (driftS[x] * swayC[y] + driftC[x] * sway[y])) - .06f;  // banks that drift
        const float a = std::clamp(hide - seen[y * kVeilW + x], 0.0f, .97f) * veilT_;
        Color p = dark; p.a = static_cast<unsigned char>(std::floor(a * 14 + ((x + y) & 1) * .5f) / 14 * 255);
        pixels[y * kVeilW + x] = p;
    }
    if (!veil_.id) { Image img = GenImageColor(kVeilW, kVeilH, BLANK); veil_ = LoadTextureFromImage(img); UnloadImage(img); SetTextureFilter(veil_, TEXTURE_FILTER_POINT); }
    UpdateTexture(veil_, pixels.data());
    DrawTextureEx(veil_, corner, 0, 4, WHITE);
}

// Three bars and the milliseconds, under the health panel's corner of the screen.
void View::DrawLinks() {
    if (links.empty()) return;
    float width = 0; for (const Link& l : links) width = std::max(width, TextWidth(Own(l.name).c_str()));
    const float w = width + 62, h = 6 + 12.0f * links.size(), x = kUiW - 6 - (touch ? 112 : 0) - w, y = 73;
    linksBottom_ = y + h + 4;
    DrawRectangleRec({x, y, w, h}, Dim(ink::Night, .7f));
    for (size_t i = 0; i < links.size(); ++i) {
        const Link& l = links[i]; const float ry = y + 3 + i * 12.0f;
        const Color c = l.quality >= 3 ? ink::Good : l.quality == 2 ? ink::Gold : ink::Bad;
        Text(Own(l.name).c_str(), x + 5, ry - 1, 10, ink::Text);
        for (int b = 0; b < 3; ++b) { const float bh = 3 + b * 2.5f; DrawRectangleRec({x + w - 51 + b * 4, ry + 9 - bh, 3, bh}, b < l.quality ? c : Color{74, 66, 104, 255}); }
        Text(l.ping >= 0 ? TextFormat("%d ms", l.ping) : "--", x + w - 4, ry - 1, 10, c, Align::Right);
    }
}
}  // namespace ac::royale
