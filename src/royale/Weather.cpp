// What the events of the arena look like: tornado, storm, snow, night, fog,
// the black hole, and the giant boss.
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
constexpr int kVeilW = kViewW / 4, kVeilH = kViewH / 4 + 1;
}  // namespace

void View::DrawGiant(const Fighter& f) {
    const Texture2D body = art_.GiantBody(), fist = art_.GiantFist();
    const Vector2 c = f.Heart();
    const float sway = std::sin(time_ * 1.7f) * 3, w = static_cast<float>(body.width), h = static_cast<float>(body.height);
    const bool left = f.body.facing < 0;
    Color tint = WHITE;
    for (const Warning& x : warnings_) if (x.giant && std::fmod(x.time, .16f) < .06f) tint = {255, 170, 150, 255};
    const Rectangle at{std::floor(c.x - w * .5f), std::floor(c.y - h * .5f + sway), w, h};
    BeginBlendMode(BLEND_ADDITIVE); art_.DrawGlow(c, 190, {255, 110, 40, 60}); EndBlendMode();
    DrawTexturePro(body, {0, 0, left ? -w : w, h}, at, {}, 0, tint);
    if (f.hurt > .06f) { BeginBlendMode(BLEND_ADDITIVE); DrawTexturePro(body, {0, 0, left ? -w : w, h}, at, {}, 0, {255, 180, 160, 120}); EndBlendMode(); }
    const float beat = .5f + .5f * std::sin(time_ * 5);
    BeginBlendMode(BLEND_ADDITIVE);
    art_.DrawGlow({c.x, c.y + sway}, 34 + 10 * beat, {255, 190, 90, 200});
    for (int s = -1; s <= 1; s += 2) art_.DrawGlow({c.x + s * 14, c.y - 65 + sway}, 20 + 5 * beat, {255, 170, 60, 200});
    EndBlendMode();
    for (int k = 0; k < 2; ++k) {
        const Vector2 p{std::floor(fists_[k].x), std::floor(fists_[k].y)}, shoulder{c.x + (k ? 53.0f : -53.0f), c.y - 22 + sway};
        for (int i = 1; i < 5; ++i) {  // stones that hold the hand
            const Vector2 link = Vector2Lerp(shoulder, p, i / 5.0f); const float r = 6 + 2 * std::sin(i * 2.0f);
            DrawCircleV(link, r + 1, {20, 14, 30, 255}); DrawCircleV(link, r, {92, 86, 116, 255}); DrawCircleV({link.x - 1.5f, link.y - 2}, r * .55f, {134, 128, 156, 255});
        }
        DrawTexturePro(fist, {0, 0, k ? 64.0f : -64.0f, 60}, {p.x - 32, p.y - 30, 64, 60}, {}, 0, tint);
    }
    const float hp = std::clamp(f.hp / f.stats.maxHp, 0.0f, 1.0f);
    DrawRectangleRec({c.x - 51, at.y - 9, 102, 6}, {14, 10, 26, 230}); DrawRectangleRec({c.x - 50, at.y - 8, std::ceil(100 * hp), 4}, {255, 110, 50, 255});
}

void View::DrawWeather(const Match& m, Vector2 corner) {
    const HazardKind kind = m.hazard.Active() ? m.hazard.kind : HazardKind::None;
    const float age = m.hazard.total - m.hazard.left, ease = std::clamp(std::min(age * 1.5f, m.hazard.left * 1.5f), 0.0f, 1.0f);
    if (kind == HazardKind::Tornado) {
        const Vector2 foot = m.TornadoAt();
        for (float y = std::min(foot.y, std::floor(corner.y / 4) * 4 + kViewH + 4); y > corner.y - 6; y -= 4) {
            const float up = foot.y - y, half = 16 + (kTornadoRadius - 10) * (1 - std::exp(-up / 210)), bend = std::sin(time_ * 1.9f + up * .013f) * (8 + up * .03f);
            const float x = foot.x + bend; if (x + half < corner.x || x - half > corner.x + kViewW) continue;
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
        for (int k = 0; k < 90; ++k) {  // light falling in spirals
            const float t = Wrap(Hash(k) + time_ * (.32f + .2f * Hash(k + 31)), 1), d = r + (kHoleRadius * .85f - r) * (1 - t) * (1 - t), a = Hash(k + 77) * 2 * PI + t * 7;
            const Vector2 p{c.x + std::cos(a) * d, c.y + std::sin(a) * d * .8f}, q{c.x + std::cos(a - .09f) * (d + 5), c.y + std::sin(a - .09f) * (d + 5) * .8f};
            DrawLineEx(q, p, 1.6f, Dim(k % 3 ? Color{190, 120, 255, 255} : Color{255, 190, 120, 255}, t * ease));
        }
        EndBlendMode();
        for (int k = 0; k < 5; ++k) DrawRing(c, r + 3 + k * 5, r + 6 + k * 5, time_ * (240 - k * 30) + k * 60, time_ * (240 - k * 30) + k * 60 + 250, 40, Dim(k % 2 ? Color{255, 176, 96, 255} : Color{214, 140, 255, 255}, (.95f - k * .16f) * ease));
        DrawCircleV(c, r + 2, {255, 230, 200, 255}); DrawCircleV(c, r, {6, 3, 14, 255});
    }
    if (kind == HazardKind::Storm) {
        DrawRectangleRec({corner.x, corner.y, kViewW, kViewH}, Dim({10, 14, 40, 255}, .36f * ease));
        for (int k = 0; k < 110; ++k) {
            const float x = Wrap(Hash(k) * 700 - corner.x * 1.0f + time_ * -170, kViewW + 40.0f), y = Wrap(Hash(k + 200) * 500 - corner.y + time_ * (560 + 160 * Hash(k + 5)), kViewH + 30.0f);
            DrawLineEx({corner.x + x, corner.y + y - 20}, {corner.x + x - 4, corner.y + y - 6}, 1, Dim({170, 200, 255, 255}, .5f * ease));
        }
    }
    if (kind == HazardKind::Blizzard) {
        DrawRectangleRec({corner.x, corner.y, kViewW, kViewH}, Dim({206, 226, 250, 255}, .2f * ease));
        for (int k = 0; k < 210; ++k) {
            const float depth = .5f + Hash(k + 11), x = Wrap(Hash(k) * 900 - corner.x * depth + time_ * -250 * depth + 14 * std::sin(time_ * 2 + k), kViewW + 20.0f), y = Wrap(Hash(k + 400) * 600 - corner.y * depth + time_ * (70 + 70 * Hash(k + 3)), kViewH + 20.0f);
            const float s = depth > 1.1f ? 3.0f : depth > .75f ? 2.0f : 1.0f;
            DrawRectangleRec({std::floor(corner.x + x - 10), std::floor(corner.y + y - 10), s + 1, s}, Dim(WHITE, (.45f + .5f * Hash(k + 8)) * ease));
        }
        for (int k = 0; k < 7; ++k) { const float y = Wrap(Hash(k + 60) * 270 + time_ * 14, kViewH), x = Wrap(Hash(k + 70) * 900 - time_ * (420 + 60 * k), 1100) - 300; DrawRectangleGradientH(static_cast<int>(corner.x + x), static_cast<int>(corner.y + y), 220, 5, Dim(WHITE, .3f * ease), Dim(WHITE, 0)); }
    }
    // Lightning: three jagged passes, wide and blue to thin and white.
    BeginBlendMode(BLEND_ADDITIVE);
    for (const Strike& s : strikes_) {
        if (std::fabs(s.at.x - camera_.x) > kViewW * .5f + 90) continue;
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
        for (const Strike& s : strikes_) light(s.at, 300, 1.4f * s.life / .34f);
        for (const Chest& x : m.chests) if (!x.open && Visible(x.pos, 40)) light(x.pos, 34, .5f);
        for (const Fighter& f : m.fighters) if (f.active && f.alive && !f.hidden) {
            if (f.kind == K_Colossus) { light({f.Heart().x, f.Heart().y - 65}, 90, .9f); light(f.Heart(), 80, .8f); }
            else if ((f.burn > 0 || f.muzzle > 0) && Visible(f.Center(), 60)) light(f.Center(), 60, .8f);
            else if (Visible(f.Center())) light(f.Center(), 17, .3f);
        }
        const int x0 = static_cast<int>(corner.x / 16), y0 = static_cast<int>(corner.y / 16);
        for (int y = y0; y <= y0 + kViewH / 16 + 1; ++y) for (int x = x0; x <= x0 + kViewW / 16 + 1; x += 2) if (world::TileAt(m.map, x, y) == '~' && world::TileAt(m.map, x, y - 1) != '~') light({x * 16.0f + 8, y * 16.0f}, 44, .4f);
    } else light(c, 185, 1.25f);
    const Color dark = night ? Color{5, 5, 20, 255} : Color{188, 194, 208, 255};
    for (int y = 0; y < kVeilH; ++y) for (int x = 0; x < kVeilW; ++x) {
        float hide = night ? .97f : .93f;
        if (!night) {  // banks that drift
            const float wx = corner.x + x * 4, wy = corner.y + y * 4;
            hide += .10f * (std::sin(wx * .021f + time_ * .5f) * std::sin(wy * .034f - time_ * .23f) + .5f * std::sin(wx * .053f - time_ * .8f + wy * .02f)) - .06f;
        }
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
    float width = 0; for (const Link& l : links) width = std::max(width, TextWidth(l.name.c_str()));
    const float w = width + 62, h = 6 + 12.0f * links.size(), x = kUiW - 6 - (touch ? 112 : 0) - w, y = 73;
    if (!touch) linksBottom_ = y + h + 4;
    DrawRectangleRec({x, y, w, h}, Dim(ink::Night, .7f));
    for (size_t i = 0; i < links.size(); ++i) {
        const Link& l = links[i]; const float ry = y + 3 + i * 12.0f;
        const Color c = l.quality >= 3 ? ink::Good : l.quality == 2 ? ink::Gold : ink::Bad;
        Text(l.name.c_str(), x + 5, ry - 1, 10, ink::Text);
        for (int b = 0; b < 3; ++b) { const float bh = 3 + b * 2.5f; DrawRectangleRec({x + w - 51 + b * 4, ry + 9 - bh, 3, bh}, b < l.quality ? c : Color{74, 66, 104, 255}); }
        Text(l.ping >= 0 ? TextFormat("%d ms", l.ping) : "--", x + w - 4, ry - 1, 10, c, Align::Right);
    }
}
}  // namespace ac::royale
