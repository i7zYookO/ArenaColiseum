// The bosses of the events, put together from their pieces every frame: hands,
// wings, legs, tentacles and the long body of the dragon.
#include "royale/View.h"

#include "raymath.h"

#include <algorithm>
#include <cmath>

namespace ac::royale {
namespace {
Color Dim(Color c, float a) { c.a = static_cast<unsigned char>(c.a * std::clamp(a, 0.0f, 1.0f)); return c; }
constexpr Color kInk{20, 14, 30, 255};
struct Mood { Color glow, spark; float spread; };  // light behind it, what falls from it, how far apart
Mood MoodOf(int kind) {
    switch (kind) {
        case K_Skull: return {{90, 255, 150, 60}, {150, 255, 180, 255}, 50};
        case K_Dragon: return {{80, 255, 170, 46}, {255, 190, 90, 255}, 26};
        case K_Eye: return {{170, 90, 255, 70}, {190, 120, 255, 255}, 55};
        case K_Phoenix: return {{255, 140, 40, 90}, {255, 190, 70, 255}, 44};
        case K_Sun: return {{255, 180, 60, 120}, {255, 200, 90, 255}, 66};
        case K_Moon: return {{150, 180, 255, 80}, {210, 224, 255, 255}, 60};
        case K_Ufo: return {{90, 255, 190, 60}, {140, 255, 210, 255}, 70};
        case K_Kraken: return {{190, 80, 220, 50}, {130, 190, 255, 255}, 56};
        case K_Spider: return {{255, 60, 70, 40}, {200, 200, 220, 255}, 40};
        case K_Jelly: return {{110, 255, 130, 60}, {150, 255, 160, 255}, 60};
        case K_Reaper: return {{80, 200, 255, 60}, {130, 236, 255, 255}, 50};
        case K_Hydra: return {{140, 255, 70, 50}, {170, 255, 90, 255}, 60};
        case K_Mecha: return {{255, 90, 70, 56}, {255, 210, 90, 255}, 56};
        case K_Whale: return {{110, 150, 255, 70}, {220, 230, 255, 255}, 84};
        default: return {{255, 110, 40, 60}, {255, 170, 70, 255}, 60};
    }
}
// A thick line with an outline and a lit side.
void Limb(Vector2 a, Vector2 b, float ra, float rb, Color c) {
    const int n = std::max(2, static_cast<int>(Vector2Distance(a, b) / 3));
    for (int k = 0; k <= n; ++k) DrawCircleV(Vector2Lerp(a, b, k / static_cast<float>(n)), Lerp(ra, rb, k / static_cast<float>(n)) + 1.2f, kInk);
    for (int k = 0; k <= n; ++k) DrawCircleV(Vector2Lerp(a, b, k / static_cast<float>(n)), Lerp(ra, rb, k / static_cast<float>(n)), c);
    for (int k = 0; k <= n; ++k) { const Vector2 p = Vector2Lerp(a, b, k / static_cast<float>(n)); const float r = Lerp(ra, rb, k / static_cast<float>(n)); DrawCircleV({p.x - r * .25f, p.y - r * .35f}, r * .45f, Shade(c, .2f)); }
}
}  // namespace

void View::MoveGiant(const Match& m, int i, float dt) {
    const Fighter& f = m.fighters[i]; Anim& a = anim_[i];
    const Vector2 c = f.Heart(); const float beat = time_ * 1.7f;
    const bool hands = f.kind == K_Colossus || f.kind == K_Skull || f.kind == K_Mecha;
    a.idle += dt; a.last = c;
    if (f.kind == K_Reaper) { a.slam = std::max(0.0f, a.slam - dt); for (const Warning& w : warnings_) if (w.slot == i && w.kind == S_Slash && w.time < .06f) a.slam = .5f; }
    a.wing += dt * (f.going == S_Dive ? 16.0f : 6.0f + std::min(4.0f, Vector2Length(f.body.vel) * .02f));
    if (hands) {
        const float wide = f.kind == K_Skull ? 112.0f : 98.0f;
        Vector2 goal[2] = {{c.x - wide, c.y + 26 + 9 * std::sin(beat)}, {c.x + wide, c.y + 26 - 9 * std::sin(beat)}};
        float quick = 6;
        for (const Warning& w : warnings_) if (w.slot == i) {
            const int side = w.aim.x > c.x;
            if (w.kind == S_Fist) { if (w.time > .14f) goal[side] = {w.aim.x, w.aim.y - 165}; else { goal[side] = w.aim; quick = 34; a.slam = .5f; } }
            else if (w.kind == S_Clap) { const bool now = w.time < .14f; for (int h = 0; h < 2; ++h) goal[h] = {w.aim.x + (h ? 1 : -1) * (now ? 24.0f : 150.0f), w.aim.y}; if (now) { quick = 34; a.slam = .5f; } }
            else if (w.kind == S_Roar || w.kind == S_Hail || w.kind == S_Skulls || w.kind == S_Summon) { goal[0] = {c.x - 90, c.y - 108}; goal[1] = {c.x + 90, c.y - 108}; }
            else if (w.kind == S_Laser || w.kind == S_Breath) { goal[0] = {c.x - 62, c.y + 8}; goal[1] = {c.x + 62, c.y + 8}; }
        }
        if ((a.slam -= dt) > 0 && quick < 10) quick = .8f;  // stays on the ground after the blow
        for (int h = 0; h < 2; ++h) a.hands[h] = Vector2Distance(a.hands[h], c) > 700 ? c : Vector2Lerp(a.hands[h], goal[h], 1 - std::exp(-quick * dt));
    }
    if (Vector2Distance(c, camera_) < 420 && f.kind == K_Colossus) shake_ = std::max(shake_, 1.1f);
    if (!Visible(c, 140) || particles_.size() > 700) return;
    const Mood mood = MoodOf(f.kind);
    const bool falls = f.kind == K_Moon || f.kind == K_Kraken || f.kind == K_Jelly;
    if (rng_.Chance(.5f)) particles_.push_back({{c.x + rng_.Signed() * mood.spread, c.y + rng_.Signed() * mood.spread}, {rng_.Signed() * 12, falls ? 26.0f : -34.0f}, mood.spark, .8f, .8f, 3, falls ? 60.0f : -30.0f, true});
}

void View::DrawGiant(const Match& m, int slot) {
    const Fighter& f = m.fighters[slot]; const Anim& a = anim_[slot];
    const Texture2D body = art_.Giant(f.kind, false), part = art_.Giant(f.kind, true);
    const Mood mood = MoodOf(f.kind);
    const float sway = std::sin(time_ * 1.7f) * 3;
    const Vector2 c{std::floor(f.Heart().x), std::floor(f.Heart().y + (f.kind == K_Dragon ? 0 : sway))};
    float w = static_cast<float>(body.width), h = static_cast<float>(body.height);
    const bool left = f.body.facing < 0;
    const float side = left ? -1.0f : 1.0f, beat = .5f + .5f * std::sin(time_ * 5);
    Color tint = f.frozen > 0 ? Color{170, 220, 255, 255} : WHITE;
    for (const Warning& x : warnings_) if (x.slot == slot && std::fmod(x.time, .16f) < .06f) tint = {255, 170, 150, 255};
    auto glow = [&](Vector2 at, float r, Color k) { BeginBlendMode(BLEND_ADDITIVE); art_.DrawGlow(at, r, k); EndBlendMode(); };
    auto paint = [&](const Texture2D& t, Vector2 at, float angle, bool flip, float sx = 1, float sy = 1) {  // centred and turned
        const float tw = t.width * sx, th = t.height * sy;
        auto once = [&](Color k) { DrawTexturePro(t, {0, 0, flip ? -static_cast<float>(t.width) : static_cast<float>(t.width), static_cast<float>(t.height)}, {at.x, at.y, tw, th}, {tw * .5f, th * .5f}, angle, k); };
        once(tint);
        if (f.hurt > .06f) { BeginBlendMode(BLEND_ADDITIVE); once({255, 180, 160, 120}); EndBlendMode(); }
    };
    glow(c, std::max(w, h) * .8f, mood.glow);
    float top = c.y - h * .5f;
    switch (f.kind) {
        case K_Colossus:
            paint(body, c, 0, left);
            glow(c, 34 + 10 * beat, {255, 190, 90, 200});
            for (int s = -1; s <= 1; s += 2) glow({c.x + s * 14, c.y - 65}, 20 + 5 * beat, {255, 170, 60, 200});
            break;
        case K_Skull: {  // the jaw drops when it roars or breathes
            const float jaw = f.going == S_Breath || f.windup > 0 ? 9.0f : 2 + 2 * std::sin(time_ * 2.3f), cut = 98;
            const Rectangle head{0, 0, left ? -w : w, cut}, chin{0, cut, left ? -w : w, h - cut};
            DrawRectangleRec({c.x - 28, c.y - h * .5f + cut - 4, 56, jaw + 8}, {40, 14, 26, 255});
            DrawTexturePro(body, chin, {c.x - w * .5f, c.y - h * .5f + cut + jaw, w, h - cut}, {}, 0, tint);
            DrawTexturePro(body, head, {c.x - w * .5f, c.y - h * .5f, w, cut}, {}, 0, f.hurt > .06f ? Color{255, 150, 150, 255} : tint);
            for (int s = -1; s <= 1; s += 2) glow({c.x + s * 28, c.y - 10}, 24 + 8 * beat, {90, 255, 150, 220});
            break;
        }
        case K_Dragon: {
            // From the tail to the neck, each piece turned towards the next one.
            const Vector2 way = Vector2Length(f.body.vel) > 5 ? Vector2Normalize(f.body.vel) : Vector2{side, 0};
            for (int k = Match::kDragonPieces - 1; k >= 1; --k) {
                const Vector2 p = m.DragonPiece(k), q = k > 1 ? m.DragonPiece(k - 1) : c;
                if (p.x < -9000 || !Visible(p, 60)) continue;
                const float s = k == Match::kDragonPieces - 1 ? .5f : k > 19 ? 1 - (k - 19) * .08f : 1, angle = std::atan2(q.y - p.y, q.x - p.x);
                const bool back = q.x < p.x;
                if (k == 5 || k == 15) for (int leg = 0; leg < 2; ++leg) {  // short legs that swim in the air
                    const float t = time_ * 5 + k + leg * 2; const Vector2 knee{p.x + (leg ? 7.0f : -7.0f), p.y + 17}, foot{knee.x + 7 * std::sin(t), knee.y + 9};
                    Limb({p.x, p.y + 8}, knee, 5, 4, {24, 128, 96, 255}); Limb(knee, foot, 3.5f, 2.5f, {236, 190, 90, 255});
                }
                const float tw = part.width * s, th = part.height * s;
                DrawTexturePro(part, {0, 0, static_cast<float>(part.width), back ? -static_cast<float>(part.height) : static_cast<float>(part.height)}, {p.x, p.y, tw, th}, {tw * .5f, th * .5f}, angle * RAD2DEG, f.hurt > .06f ? Color{255, 160, 160, 255} : tint);
                if (k == Match::kDragonPieces - 1) for (int s2 = -2; s2 <= 2; ++s2) { const float t = angle + PI + s2 * .32f + .2f * std::sin(time_ * 6); Limb(p, {p.x + std::cos(t) * 26, p.y + std::sin(t) * 26}, 3.5f, 1, {232, 96, 60, 255}); }
            }
            float turn = std::atan2(way.y, way.x) * RAD2DEG; const bool flip = way.x < 0; if (flip) turn += 180;
            for (int s2 = 0; s2 < 2; ++s2) {  // whiskers
                Vector2 p{c.x + way.x * 32, c.y + way.y * 32 + 3};
                for (int k = 0; k < 9; ++k) { const Vector2 q{p.x - way.x * 6 + std::sin(time_ * 5 + k * .7f + s2) * 1.6f, p.y - way.y * 6 + (s2 ? 2.2f : -2.2f) + std::cos(time_ * 4 + k * .6f) * 1.4f}; DrawLineEx(p, q, 2, {244, 208, 110, 255}); p = q; }
            }
            paint(body, c, turn, flip);
            top = c.y - 40;
            break;
        }
        case K_Eye: {
            paint(body, c, 3 * std::sin(time_), false);
            const Vector2 to = Vector2Subtract(f.aim, c); const float far = Vector2Length(to), r = std::min(20.0f, far * .12f);
            const Vector2 iris{c.x + (far > 1 ? to.x / far * r : 0), c.y + (far > 1 ? to.y / far * r : 0)};
            const float pupil = f.going == S_Gaze || f.windup > 0 ? .78f + .1f * beat : 1;
            paint(part, iris, 0, false, pupil, pupil);
            if (std::fmod(time_ + slot, 5.0f) < .22f) for (int s = -1; s <= 1; s += 2) DrawRectangleRec({c.x - 44, c.y + (s < 0 ? -44.0f : 2.0f), 88, 42}, {92, 44, 150, 255});
            if (f.going == S_Gaze) glow(iris, 60, {120, 190, 255, 230});
            break;
        }
        case K_Phoenix: {
            const float flap = std::sin(a.wing) * 34;
            for (int s = 0; s < 2; ++s) {  // the far wing first, darker
                const float dir = s ? side : -side; const Vector2 joint{c.x - side * 4, c.y - 22};
                const bool flip = dir > 0; const float pw = static_cast<float>(part.width), ph = static_cast<float>(part.height);
                const Vector2 pivot = flip ? Vector2{6, 14} : Vector2{pw - 6, 14};
                DrawTexturePro(part, {0, 0, flip ? -pw : pw, ph}, {joint.x, joint.y, pw, ph}, pivot, flip ? -flap - 8 : flap + 8, s ? tint : Color{214, 150, 140, 255});
                if (!s) paint(body, c, std::clamp(f.body.vel.y * .06f, -18.0f, 18.0f) * side, left);
            }
            glow(c, 60 + 12 * beat, {255, 170, 60, 90});
            break;
        }
        case K_Sun:
            for (int k = 0; k < 12; ++k) {
                const float t = k * PI / 6 + time_ * .35f, r = 66 + 5 * std::sin(time_ * 6 + k * 1.7f), s = k % 2 ? .8f : 1.05f + .12f * beat;
                const float pw = part.width * s, ph = part.height * s;
                DrawTexturePro(part, {0, 0, static_cast<float>(part.width), static_cast<float>(part.height)}, {c.x + std::cos(t) * r, c.y + std::sin(t) * r, pw, ph}, {pw * .5f, ph * .72f}, t * RAD2DEG + 90, tint);
            }
            paint(body, c, 0, left);
            glow(c, 120 + 14 * beat, {255, 160, 40, 60});
            top -= 34;
            break;
        case K_Moon:
            for (int k = 0; k < 7; ++k) {  // stones that turn around it, some behind
                const float t = time_ * .8f + k * .9f, z = std::sin(t); if (z > 0) continue;
                DrawPoly({c.x + std::cos(t) * 96, c.y + z * 22 + 6}, 6, 7, t * 60, kInk); DrawPoly({c.x + std::cos(t) * 96, c.y + z * 22 + 6}, 6, 5.5f, t * 60, {140, 150, 190, 255});
            }
            paint(body, c, 0, left);
            for (int k = 0; k < 7; ++k) {
                const float t = time_ * .8f + k * .9f, z = std::sin(t); if (z <= 0) continue;
                DrawPoly({c.x + std::cos(t) * 96, c.y + z * 22 + 6}, 6, 8.5f, t * 60, kInk); DrawPoly({c.x + std::cos(t) * 96, c.y + z * 22 + 6}, 6, 7, t * 60, {190, 200, 236, 255});
            }
            break;
        case K_Ufo:
            if (f.going == S_Abduct) {
                BeginBlendMode(BLEND_ADDITIVE);
                for (int k = 0; k < 60; ++k) { const float y = c.y + 38 + k * 7, half = 26 + k * .62f; DrawRectangleRec({c.x - half, y, half * 2, 7}, Dim({110, 255, 190, 255}, (.34f - k * .0045f) * (.8f + .2f * std::sin(time_ * 12 - k * .8f)))); }
                EndBlendMode();
            }
            paint(body, c, std::clamp(f.body.vel.x * .09f, -12.0f, 12.0f), false);
            for (int k = 0; k < 9; ++k) if (static_cast<int>(time_ * 8 + k) % 3 == 0) glow({c.x + (k - 4) * 18.0f, c.y + 8 + std::fabs(k - 4.0f) * -.8f}, 12, {255, 240, 150, 220});
            glow({c.x, c.y + 36}, 34 + 10 * beat, {110, 255, 170, 160});
            break;
        case K_Kraken: {
            for (int k = 0; k < 8; ++k) {
                const float s = (k - 3.5f) / 3.5f; Vector2 p{c.x + s * 46, c.y + 48}; float angle = PI * .5f - s * .75f;
                const bool strike = f.windup > 0 && (k == 0 || k == 7);
                for (int j = 0; j < 15; ++j) {
                    const float r = 11 - j * .62f; DrawCircleV(p, r + 1.2f, kInk);
                    angle += .17f * std::sin(time_ * 2.6f + k * 1.3f - j * .42f) - (strike ? s * .13f : s * .025f * j * .3f); p = Vector2Add(p, {std::cos(angle) * 6.5f, std::sin(angle) * 6.5f});
                }
                p = {c.x + s * 46, c.y + 48}; angle = PI * .5f - s * .75f;
                for (int j = 0; j < 15; ++j) {
                    const float r = 11 - j * .62f; DrawCircleV(p, r, f.hurt > .06f ? Color{255, 150, 170, 255} : k % 2 ? Color{150, 62, 158, 255} : Color{128, 48, 142, 255}); DrawCircleV({p.x - r * .3f, p.y - r * .3f}, r * .4f, {190, 104, 196, 255});
                    if (j % 2 && r > 4) DrawCircleV({p.x + r * .35f, p.y + r * .3f}, r * .26f, {240, 180, 210, 255});
                    angle += .17f * std::sin(time_ * 2.6f + k * 1.3f - j * .42f) - (strike ? s * .13f : s * .025f * j * .3f); p = Vector2Add(p, {std::cos(angle) * 6.5f, std::sin(angle) * 6.5f});
                }
            }
            paint(body, c, 0, false, 1 + .02f * std::sin(time_ * 2), 1 - .02f * std::sin(time_ * 2));
            break;
        }
        case K_Spider: {
            DrawLineEx({c.x - side * 20, c.y - 400}, {c.x - side * 20, c.y - 20}, 1.5f, Dim({235, 235, 245, 255}, .6f));
            for (int k = 0; k < 8; ++k) {
                const int row = k % 4; const float s = k < 4 ? -1.0f : 1.0f, t = time_ * 5 + row * 1.6f + (k < 4 ? 0 : PI);
                const Vector2 hip{c.x + s * 14 + (row - 1.5f) * 9, c.y + 14}, foot{c.x + s * (56 + row * 20) + 9 * std::sin(t), c.y + 64 - row * 7 - std::max(0.0f, 10 * std::cos(t))};
                const Vector2 knee{(hip.x + foot.x) * .5f + s * 10, std::min(hip.y, foot.y) - 34 - row * 5};
                Limb(hip, knee, 5.5f, 4.5f, {58, 52, 72, 255}); Limb(knee, foot, 4.5f, 1.8f, {74, 66, 90, 255}); DrawCircleV(knee, 3, {220, 60, 70, 255});
            }
            paint(body, c, 0, left);
            for (int k = 0; k < 2; ++k) glow({c.x + side * (30 + k * 12.0f), c.y}, 16 + 4 * beat, {255, 50, 60, 170});
            break;
        }
        case K_Jelly: {
            const float wob = std::sin(time_ * 4) * .05f + (f.going == S_Slam ? .08f : 0);
            for (int k = 0; k < 7; ++k) { const float x = c.x + (k - 3) * 19.0f, len = 10 + 6 * std::sin(time_ * 3 + k * 1.4f); DrawCircleV({x, c.y + 60 + len}, 7, kInk); DrawRectangleRec({x - 7, c.y + 44, 14, 16 + len}, kInk); DrawCircleV({x, c.y + 60 + len}, 5.6f, {74, 186, 96, 255}); DrawRectangleRec({x - 5.6f, c.y + 44, 11.2f, 16 + len}, {74, 186, 96, 255}); }
            paint(body, c, 0, left, 1 + wob, 1 - wob);
            break;
        }
        case K_Reaper: {
            const bool cut = f.going == S_Drain || f.windup > 0; float swing = -18 + 8 * std::sin(time_ * 1.8f);
            for (const Warning& x : warnings_) if (x.slot == slot && x.kind == S_Slash) swing = Lerp(-18, -95, std::min(1.0f, (x.max - x.time) * 2.2f));
            if (a.slam > 0) swing = Lerp(110, -95, a.slam / .5f);
            const Vector2 hold{c.x + side * 50, c.y + 8};
            paint(body, c, 0, left); paint(part, hold, swing * side, !left);
            for (int s = -1; s <= 1; s += 2) { const Vector2 h = s > 0 ? hold : Vector2{c.x - side * 36, c.y + 24}; DrawCircleV(h, 8, kInk); DrawCircleV(h, 6.5f, {232, 222, 192, 255}); for (int k = 0; k < 3; ++k) DrawRectangleRec({h.x - 5 + k * 4, h.y + 4, 2.5f, 6}, {232, 222, 192, 255}); }
            for (int s = -1; s <= 1; s += 2) glow({c.x + s * 7, c.y - 33}, cut ? 22.0f : 13 + 4 * beat, {90, 230, 255, 200});
            break;
        }
        case K_Hydra: {
            paint(body, c, 0, left);
            for (int k = 2; k >= 0; --k) {  // each neck on its own
                const float t = time_ * 1.9f + k * 2.1f; const Vector2 root{c.x + side * (18 + k * 9.0f), c.y - 22};
                Vector2 to = Vector2Normalize(Vector2Subtract(f.aim, root)); if (Vector2Length(to) < .5f) to = {side, 0};
                const Vector2 head{root.x + side * (30 + k * 20.0f) + 9 * std::sin(t) + to.x * 10, root.y - 74 + k * 38 + 8 * std::cos(t * 1.3f) + to.y * 12}, bend{root.x + side * (-8 + k * 6.0f) + 8 * std::sin(t + 1), (root.y + head.y) * .5f - 8};
                Vector2 last = root;
                for (int pass = 0; pass < 2; ++pass) { last = root; for (int i = 0; i <= 16; ++i) { const float q = i / 16.0f; const Vector2 p{(1 - q) * (1 - q) * root.x + 2 * q * (1 - q) * bend.x + q * q * head.x, (1 - q) * (1 - q) * root.y + 2 * q * (1 - q) * bend.y + q * q * head.y}; const float r = 12 - q * 4; DrawCircleV(p, r + (pass ? 0.0f : 1.4f), pass ? f.hurt > .06f ? Color{255, 160, 150, 255} : i % 2 ? Color{70, 158, 84, 255} : Color{88, 178, 98, 255} : kInk); if (pass) DrawCircleV({p.x + side * r * .4f, p.y + 2}, r * .4f, {214, 214, 130, 255}); } }
                const bool flip = to.x < 0; float turn = std::atan2(to.y, to.x) * RAD2DEG; if (flip) turn += 180; turn = turn > 180 ? turn - 360 : turn;
                paint(part, head, std::clamp(turn, -50.0f, 50.0f), flip);
                if (f.going == S_Breath || f.windup > 0) glow({head.x + to.x * 24, head.y + to.y * 24}, 26 + 8 * beat, {150, 255, 80, 210});
            }
            top -= 62;
            break;
        }
        case K_Mecha:
            glow({c.x, c.y + 62}, 60 + 14 * beat, {255, 170, 60, 200}); paint(body, c, std::clamp(f.body.vel.x * .07f, -8.0f, 8.0f), false);
            glow({c.x, c.y - 1}, 26 + 12 * beat, {255, 226, 110, 220}); for (int s = -1; s <= 1; s += 2) glow({c.x + s * 10, c.y - 39}, 13 + 3 * beat, {255, 70, 70, 220});
            break;
        case K_Whale: {
            const float roll = f.going == S_Slam ? 0.0f : std::clamp(f.body.vel.y * .18f, -16.0f, 16.0f) * side;
            for (int k = 0; k < 9; ++k) { const float q = std::fmod(time_ * .5f + k / 9.0f, 1.0f); glow({c.x - side * (90 + 70 * q), c.y + 16 * std::sin(k * 2.0f + time_)}, 12 * (1 - q) + 3, {170, 200, 255, 200}); }
            paint(body, c, roll + 2 * std::sin(time_ * 1.4f), left, 1, 1 + .02f * std::sin(time_ * 2));
            if (std::fmod(time_, 3.4f) < .9f) { const float q = std::fmod(time_, 3.4f) / .9f; for (int k = 0; k < 9; ++k) DrawCircleV({c.x + side * 42 + (k - 4) * 4.4f * q, c.y - 46 - 42 * std::sin(q * PI) + std::abs(k - 4) * 5.0f * q}, 3, Color{190, 224, 255, static_cast<unsigned char>(230 * (1 - q))}); }
            break;
        }
        default: paint(body, c, 0, left); break;
    }
    if (f.kind == K_Colossus || f.kind == K_Skull || f.kind == K_Mecha) for (int k = 0; k < 2; ++k) {
        const Vector2 p{std::floor(a.hands[k].x), std::floor(a.hands[k].y)};
        if (f.kind == K_Colossus) {
            const Vector2 shoulder{c.x + (k ? 53.0f : -53.0f), c.y - 22};
            for (int i = 1; i < 5; ++i) {  // stones that hold the hand
                const Vector2 link = Vector2Lerp(shoulder, p, i / 5.0f); const float r = 6 + 2 * std::sin(i * 2.0f);
                DrawCircleV(link, r + 1, kInk); DrawCircleV(link, r, {92, 86, 116, 255}); DrawCircleV({link.x - 1.5f, link.y - 2}, r * .55f, {134, 128, 156, 255});
            }
        } else if (f.kind == K_Mecha) {  // flies on its own flame
            const Vector2 back = Vector2Normalize(Vector2Subtract(c, p)); glow({p.x + back.x * 24, p.y + back.y * 24}, 34, {255, 160, 60, 170});
            for (int i = 0; i < 4; ++i) DrawCircleV({p.x + back.x * (26 + i * 6), p.y - 6 + back.y * (20 + i * 6)}, 8 - i * 1.6f + beat, i < 2 ? Color{255, 240, 160, 255} : Color{255, 140, 50, 255});
        } else glow(p, 46, {90, 255, 150, 60});
        const float slam = a.slam > 0 && f.kind == K_Skull ? 90.0f * (k ? -1 : 1) : 0;
        paint(part, p, slam, k == 0);
    }
    const float hp = std::clamp(f.hp / f.stats.maxHp, 0.0f, 1.0f);
    DrawRectangleRec({c.x - 51, top - 12, 102, 6}, {14, 10, 26, 230}); DrawRectangleRec({c.x - 50, top - 11, std::ceil(100 * hp), 4}, Mix(mood.spark, {255, 90, 60, 255}, .5f));
}
}  // namespace ac::royale
