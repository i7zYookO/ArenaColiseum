// Ranked Chaos outside of the match: the badges, the table of the season and
// what each match gives or takes.
#include "app/Coliseum.h"
#include "royale/ArtKit.h"
#include <algorithm>
#include <array>
#include <cmath>
namespace ac::app {
using namespace royale;
namespace {
constexpr int kBadge = 56;
constexpr float kCharge = .8f;  // seconds the old shield holds before it breaks
struct Metal { Color dark, mid, light, gem; };
constexpr Metal kMetals[kTierCount] = {
    {{62, 64, 78, 255}, {112, 116, 134, 255}, {176, 182, 200, 255}, {206, 212, 226, 255}},
    {{112, 52, 26, 255}, {186, 100, 52, 255}, {240, 164, 104, 255}, {255, 206, 150, 255}},
    {{92, 106, 136, 255}, {164, 180, 206, 255}, {234, 242, 255, 255}, {140, 196, 255, 255}},
    {{150, 88, 16, 255}, {232, 168, 40, 255}, {255, 236, 138, 255}, {255, 96, 78, 255}},
    {{18, 92, 108, 255}, {52, 176, 184, 255}, {176, 250, 244, 255}, {90, 255, 214, 255}},
    {{56, 50, 158, 255}, {112, 124, 246, 255}, {206, 226, 255, 255}, {238, 132, 255, 255}},
    {{74, 10, 22, 255}, {176, 28, 38, 255}, {255, 110, 54, 255}, {255, 216, 84, 255}},
    {{176, 138, 62, 255}, {246, 226, 168, 255}, {255, 255, 246, 255}, {110, 206, 255, 255}}};
Color Alpha(Color c, float a) { c.a = static_cast<unsigned char>(std::clamp(c.a * a, 0.0f, 255.0f)); return c; }

// The shield, without corners: its half width at a height, both in units.
constexpr float kShieldTop = 9, kShieldTall = 38;
float ShieldHalf(float y) { const float t = (y - kShieldTop) / kShieldTall; return t < 0 || t > 1 ? -9.0f : t < .42f ? 16.5f + .5f * std::sin(t / .42f * PI) : 16.5f * std::sqrt(std::max(0.0f, 1 - std::pow((t - .42f) / .58f, 2.1f))); }
// How deep a point is inside of it.
float ShieldDepth(float x, float y) {
    float best = 99; x = std::fabs(x);
    const float top = kShieldTop + 1.5f * std::pow(x / 16.5f, 2.0f);  // the upper edge bends down at the sides
    if (y < top || x > ShieldHalf(y)) return -1;
    best = y - top; for (int k = -16; k <= 16; ++k) { const float b = y + k * .5f, h = ShieldHalf(b); if (h < 0) continue; best = std::min(best, std::hypot(h - x, k * .5f)); }
    return std::min(best, kShieldTop + kShieldTall - y);
}

Image PaintBadge(int tier, int step) {
    using x2::Ball; using x2::Disc; using x2::Round; using x2::Tube;
    Image img = x2::Sheet(kBadge, kBadge); const Metal& m = kMetals[tier]; constexpr float cx = kBadge * .5f - .5f;
    const bool hell = tier == 6, heaven = tier == 7; const auto dot = [&](int x, int y, Color c) { royale::Put(img, x, y, c); };
    // What is behind: a ribbon, laurels, and for the last two their own world.
    if (tier == 2) for (int s = -1; s <= 1; s += 2) { Tube(img, cx + s * 8, 42, cx + s * 15, 50, 3.4f, 3.2f, {70, 104, 186, 255}); Tube(img, cx + s * 8, 42, cx + s * 15, 50, .7f, .7f, {214, 226, 255, 255}, 0); }
    if (tier >= 3 && tier <= 5) for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 7; ++k) {  // round leaves that climb at each side
        const float w = .35f + k * .31f, x = cx + s * 23.5f * std::sin(w + .25f), y = 28 + 22 * std::cos(w), a = w + .5f; const Color leaf = tier == 3 ? Color{206, 146, 34, 255} : tier == 4 ? Color{44, 150, 132, 255} : Color{104, 116, 232, 255};
        Tube(img, x, y, x + s * 3.2f * std::cos(a), y - 3.2f * std::sin(a) - 1, 2.1f, 1.2f, k % 2 ? leaf : Shade(leaf, .22f), .3f); Tube(img, x - s * 1.5f, y + .5f, x - s * 3.4f, y - 2.6f, 1.5f, .9f, Shade(leaf, -.2f), .2f);
    }
    if (hell) {  // flames that lick it from below and rise over the sides
        constexpr Color fire[3] = {{158, 22, 22, 255}, {240, 88, 24, 255}, {255, 200, 74, 255}};
        constexpr std::array<float, 4> flames[] = {{-15.5f, 16, 15, 4.2f}, {-17.5f, 26, 18, 5}, {-15, 36, 17, 5.4f}, {-9, 44, 12, 5.6f}, {0, 47, 4, 6.4f}, {-9, 11, 9, 3.4f}, {-2.5f, 10, 6.5f, 3}};  // where it is born, how tall and how wide
        for (int layer = 0; layer < 3; ++layer) for (int s = -1; s <= 1; s += 2) for (const auto& [x, y, tall, wide] : flames) {
            const float k = 1 - layer * .24f; Vector2 a{cx + s * x, y}; constexpr int parts = 7;
            for (int p = 0; p < parts; ++p) {  // out, and then the tip comes back
                const float t = (p + 1.0f) / parts, w = wide * k * (1 - static_cast<float>(p) / parts), w2 = wide * k * (1 - t); const Vector2 b{cx + s * (x - (x < -3 ? 4.5f * std::sin(t * 2.6f) : .8f * t)), y + layer * 1.2f - tall * k * t}; Tube(img, a.x, a.y, b.x, b.y, w, std::max(.35f, w2), fire[layer], 0); a = b; }
        }
        for (const auto& [x, y] : {Vector2{-25, 10}, Vector2{24, 7}, Vector2{-21, 3}, Vector2{26, 19}}) Disc(img, cx + x, y, .8f, .8f, {255, 150, 50, 255});  // sparks
    }
    // The metal: a wide rounded border, a groove and the field.
    for (int y = 0; y < kBadge * 2; ++y) for (int x = 0; x < kBadge * 2; ++x) {
        const float X = x2::Unit(x) - cx, Y = x2::Unit(y), d = ShieldDepth(X, Y); if (d < 0) continue;
        const float dx = ShieldDepth(X + .7f, Y) - ShieldDepth(X - .7f, Y), dy = ShieldDepth(X, Y + .7f) - ShieldDepth(X, Y - .7f); const float round = d < 2.2f ? 1 : -.8f, slope = std::clamp((dx * .5f + dy * .85f) * round, -1.0f, 1.0f);
        Color c;
        if (d < 4) { const float tone = std::floor((.5f + slope * .55f) * 7) / 7; c = tone > .5f ? Mix(m.mid, m.light, (tone - .5f) * 2) : Mix(m.dark, m.mid, tone * 2); if (hell) c = Mix(c, {40, 24, 32, 255}, .35f); }
        else if (d < 5) c = Shade(m.dark, -.45f);
        else {
            const float v = (Y - 13) / 30; c = Mix(m.mid, m.dark, std::floor((.25f + .7f * v) * 10) / 10); if (X > 0) c = Shade(c, -.14f);
            if (tier == 0 && Noise(x / 2, y / 2, 4) > .9f) c = Shade(c, -.16f);
            if (tier == 1 && std::fabs(std::fmod(Y - std::fabs(X) * .7f + 40, 7.0f) - 3.5f) < .8f) c = Shade(c, .16f);
            if (tier == 2 && (std::fabs(X) < 2.2f)) c = Shade(c, .22f);
            if (tier == 3 && std::fmod(std::atan2(X, 27 - Y) + 7, PI / 6) < PI / 12) c = Shade(c, .15f);
            if (tier == 4 && (static_cast<int>(std::floor((X + Y) / 4)) + static_cast<int>(std::floor((X - Y + 80) / 4))) % 2 == 0) c = Shade(c, .1f);
            if (tier == 5) { const int facet = static_cast<int>((std::atan2(X, 27 - Y) + PI) / (PI / 5)); c = Shade(c, Noise(facet, 3, 8) * .42f - .18f); }
            if (hell) {  // black rock, open by the heat
                float one = 99, two = 99; for (int k = 0; k < 15; ++k) { const float px = -14 + (k % 4) * 9.0f + 5 * Noise(k, 1, 31), py = 12 + (k / 4) * 9.0f + 5 * Noise(k, 2, 31), e = std::hypot(X - px, Y - py); if (e < one) { two = one; one = e; } else two = std::min(two, e); }
                const float crack = two - one; c = crack < .55f ? Color{255, 232, 130, 255} : crack < 1.15f ? Color{255, 130, 34, 255} : crack < 1.9f ? Color{150, 30, 24, 255} : Shade({52, 36, 44, 255}, -.3f * v + (Noise(x / 2, y / 2, 6) - .5f) * .16f + (X + Y < 24 ? .12f : 0));
            }
            if (heaven) c = Mix({255, 255, 255, 255}, {170, 208, 250, 255}, std::floor(std::clamp(v + (X > 0 ? .15f : 0), 0.0f, 1.0f) * 9) / 9);
            if (tier > 1 && !hell && std::fabs(X * .9f + (Y - 20)) < (tier > 3 ? 1.6f : 1) && X < 0) c = Mix(c, WHITE, .35f);  // a shine
        }
        dot(x, y, c);
    }
    for (int s = -1; s <= 1; s += 2) { Ball(img, cx + s * 14.4f, 13.2f, 1.5f, 1.5f, hell ? Color{255, 150, 50, 255} : m.light); Ball(img, cx + s * 13.5f, 33.5f, 1.2f, 1.2f, hell ? Color{255, 150, 50, 255} : m.light); }
    // The emblem of each one.
    const float gy = 25; const auto gem = [&](float w, float h, int sides, Color c) {
        for (int y = x2::Px(gy - h); y <= x2::Px(gy + h) + 1; ++y) for (int x = x2::Px(cx - w); x <= x2::Px(cx + w) + 1; ++x) {
            const float X = (x2::Unit(x) - cx) / w, Y = (x2::Unit(y) - gy) / h, turn = 2 * PI / sides, a = std::atan2(X, -Y) + 4 * PI, part = std::fmod(a + turn * .5f, turn) - turn * .5f, r = std::hypot(X, Y) * std::cos(std::fabs(part) - turn * .5f) / std::cos(turn * .5f);
            if (r > 1) continue;
            const int facet = static_cast<int>((a + turn * .5f) / turn) % sides; const float light = std::cos((facet + .0f) * turn + .6f);
            dot(x, y, r > .86f ? Shade(c, -.55f) : r < .48f ? Mix(c, WHITE, Y < -X * .5f ? .62f : .3f) : Shade(c, .34f * light));
        }
    };
    if (tier == 0) { Disc(img, cx, gy, 6, 6, m.dark); Ball(img, cx, gy, 5, 5, {150, 154, 172, 255}); Disc(img, cx - 1.6f, gy - 1.8f, 1.1f, .9f, {232, 236, 248, 255}); }
    if (tier == 1) { Disc(img, cx, gy, 7, 7, m.dark); Ball(img, cx, gy, 6, 6, m.mid); for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 2; ++k) Tube(img, cx, gy - 2.6f + k * 3.6f, cx + s * 3.3f, gy + k * 3.6f, .8f, .8f, {255, 222, 176, 255}, 0); }
    if (tier == 2) for (int s = -1; s <= 1; s += 2) {  // two swords
        Tube(img, cx - s * 6.5f, gy - 7.5f, cx + s * 4.5f, gy + 5, 1.7f, 1.7f, {40, 50, 84, 255}, 0); Tube(img, cx - s * 6.5f, gy - 7.5f, cx + s * 4.5f, gy + 5, .9f, 1.0f, {240, 246, 255, 255}, .3f);
        Tube(img, cx + s * 1.7f, gy + 6, cx + s * 6.3f, gy + 2, .9f, .9f, {236, 182, 70, 255}); Tube(img, cx + s * 4.5f, gy + 5, cx + s * 6.5f, gy + 7.3f, .9f, .9f, {122, 74, 52, 255}); }
    if (tier == 3) {  // a crown of round points
        for (int pass = 0; pass < 2; ++pass) { const float g = pass ? 0 : 1; const Color c = pass ? Color{255, 240, 156, 255} : Color{122, 62, 12, 255}; for (int k = -1; k <= 1; ++k) { Tube(img, cx + k * 5.2f, gy - 4.5f - (k == 0) * 2, cx + k * 3.4f, gy + 3, .9f + g, 2.3f + g, c, pass ? .2f : 0); Ball(img, cx + k * 5.2f, gy - 5 - (k == 0) * 2, 1.4f + g, 1.4f + g, c); } Tube(img, cx - 5, gy + 4.6f, cx + 5, gy + 4.6f, 1.5f + g, 1.5f + g, pass ? Color{255, 206, 84, 255} : c, pass ? .2f : 0); }
        for (int k = -1; k <= 1; ++k) Ball(img, cx + k * 3.8f, gy + 4.6f, 1, 1, k ? Color{96, 190, 255, 255} : m.gem);
    }
    if (tier == 4) gem(7.5f, 7.5f, 6, {64, 232, 200, 255});
    if (tier == 5) { gem(8, 9.5f, 8, {150, 208, 255, 255}); for (const Vector2 s : {Vector2{-7.5f, -6.5f}, {8, 5}}) for (int k = -2; k <= 2; ++k) { dot(x2::Px(cx + s.x) + k, x2::Px(gy + s.y), WHITE); dot(x2::Px(cx + s.x), x2::Px(gy + s.y) + k, WHITE); } }
    if (hell) {  // a volcano that never sleeps
        Disc(img, cx, gy + 1, 9.5f, 9.5f, {26, 14, 22, 255}); Round(cx, gy + 1, 8.6f, 8.6f, [&](int x, int y, float, float v, float) { dot(x, y, Mix({84, 14, 26, 255}, {226, 66, 26, 255}, std::floor((v * .5f + .5f) * 7) / 7)); });
        Round(cx, gy + 1, 8.6f, 8.6f, [&](int x, int y, float u, float v, float) { const float w = .16f + (v + .12f) * .78f; if (v > -.12f && std::fabs(u) < w) dot(x, y, u < -w * .45f ? Color{96, 66, 72, 255} : u > w * .4f ? Color{34, 22, 30, 255} : Color{62, 42, 50, 255}); });
        for (const auto& [x, y, r] : {std::array<float, 3>{0, -2.2f, 1.7f}, {-.6f, -4.4f, 1.6f}, {.9f, -5.3f, 1.2f}, {-2.7f, -3.6f, .8f}, {3, -3.2f, .8f}}) { Disc(img, cx + x, gy + y + 1, r + .6f, r + .6f, {255, 112, 30, 255}); Disc(img, cx + x, gy + y + 1, r, r, {255, 222, 110, 255}); }
        Tube(img, cx, gy, cx - .8f, gy + 4, 1.1f, .8f, {255, 176, 52, 255}, 0); Tube(img, cx - .8f, gy + 4, cx + 1.2f, gy + 8, .8f, .9f, {255, 132, 36, 255}, 0);
        for (const auto& [x, h] : {std::array<float, 2>{-10, 3.5f}, {-2, 5}, {7, 4}}) { const float top = 36 + 7.5f - std::fabs(x) * .55f; Tube(img, cx + x, top, cx + x, top + h, 1.2f, 1.0f, {255, 124, 34, 255}, 0); Disc(img, cx + x, top + h, 1.5f, 1.6f, {255, 178, 60, 255}); }  // lava that drips from the border
    }
    if (heaven) {
        // A sun on the shield.
        for (int k = 0; k < 8; ++k) { const float a = k * PI / 4; Tube(img, cx + 5.4f * std::sin(a), gy - 1 - 5.4f * std::cos(a), cx + 8.2f * std::sin(a), gy - 1 - 8.2f * std::cos(a), 1.1f, .6f, {246, 190, 74, 255}, 0); }
        Disc(img, cx, gy - 1, 5, 5, {214, 146, 44, 255}); Ball(img, cx, gy - 1, 4.3f, 4.3f, {255, 224, 120, 255}); Disc(img, cx - 1.3f, gy - 2.5f, 1.2f, 1, WHITE);
        // The clouds it stands on.
        for (int pass = 0; pass < 3; ++pass) for (const auto& [x, y, r] : {std::array<float, 3>{-19, 42, 5.2f}, {19, 42, 5.2f}, {-12, 45, 6.2f}, {12, 45, 6.2f}, {-4, 47.5f, 5.6f}, {5, 47.5f, 5.6f}, {-23.5f, 45.5f, 3.2f}, {23.5f, 45.5f, 3.2f}}) {
            const float q = pass == 0 ? r + .8f : pass == 1 ? r : r - 1.5f; const Color c = pass == 0 ? Color{136, 168, 220, 255} : pass == 1 ? Color{208, 224, 250, 255} : WHITE; if (q > 0) Round(cx + x - (pass == 2 ? .7f : 0), y - (pass == 2 ? 1.1f : 0), q, q * .86f, [&](int X, int Y, float, float, float) { if (Y < 104) dot(X, Y, c); }); }
    }
    // One, two or three studs on a plate.
    if (step) { const float w = 2.6f * step + 1.4f, y = 38.5f; Tube(img, cx - w + 1.6f, y, cx + w - 1.6f, y, 3.0f, 3.0f, Shade(m.dark, -.5f), 0); Tube(img, cx - w + 1.6f, y, cx + w - 1.6f, y, 2.3f, 2.3f, m.dark, .1f); for (int k = 0; k < step; ++k) Ball(img, cx + (k - (step - 1) * .5f) * 5.0f, y, 1.7f, 1.7f, tier == 3 ? WHITE : m.gem); }
    Outline(img, 0, 0, img.width, img.height);
    if (heaven) for (int y = 0; y < kBadge * 2; ++y) for (int x = 0; x < kBadge * 2; ++x) if (!royale::Get(img, x, y).a) {  // rays behind everything
        const float X = x2::Unit(x) - cx, Y = x2::Unit(y) - 25, r = std::hypot(X, Y), a = std::atan2(X, -Y); if (r < 27.5f && std::fabs(std::fmod(a + 7 * PI + PI / 16, PI / 8) - PI / 16) < .085f && Y < 14) dot(x, y, {255, 226, 130, static_cast<unsigned char>(230 * std::min(1.0f, (27.5f - r) / 8))});
    }
    if (heaven) for (int k = 0; k < 720; ++k) {  // the halo floats over everything
        const float a = k * PI / 360, c = std::cos(a), s = std::sin(a); for (int q = 0; q < 6; ++q) { const float r = q * .33f - .8f; dot(x2::Px(cx + (11.5f + r) * c), x2::Px(4.6f + (2.7f + r * .7f) * s), q == 0 || q == 5 ? Color{178, 112, 26, 255} : s < 0 ? Color{236, 178, 66, 255} : q == 2 ? WHITE : Color{255, 228, 122, 255}); } }
    ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    return img;
}
}  // namespace

std::string RankName(const Rank& rank) { const std::string name = kTierNames[static_cast<int>(rank.tier)]; return rank.step ? name + " " + std::to_string(rank.step) : name; }
Color RankColor(const Rank& rank) { return kMetals[static_cast<int>(rank.tier)].light; }

Texture2D Coliseum::Badge(const Rank& rank) {
    Texture2D& t = badges_[static_cast<size_t>(static_cast<int>(rank.tier) * 4 + rank.step)];
    if (!t.id) { Image img = PaintBadge(static_cast<int>(rank.tier), rank.step); t = Upload(img); }
    return t;
}
void Coliseum::DrawBadge(const Rank& rank, Vector2 middle, float scale, float shine) {
    const Metal& m = kMetals[static_cast<int>(rank.tier)]; const float size = kBadge * scale;
    if (shine > 0) { BeginBlendMode(BLEND_ADDITIVE); art_.DrawGlow(middle, size * (.62f + .03f * std::sin(time_ * 2)), Alpha(m.mid, .42f * shine)); EndBlendMode(); }
    DrawTexturePro(Badge(rank), Art2(0, 0, kBadge, kBadge), {Snap(middle.x - size * .5f), Snap(middle.y - size * .5f), size, size}, {}, 0, WHITE);
}
void Coliseum::RankBar(const Rank& rank, Rectangle r) { Bar(r, rank.step ? static_cast<float>(rank.inside) / kStepPoints : 1.0f, kMetals[static_cast<int>(rank.tier)].light); }

// Once per match, when it is paid. Leaving counts as being the next one to fall.
void Coliseum::SettleRank(const Match& m, int me) {
    const Fighter& f = m.fighters[me]; const int people = m.config.totalFighters;
    rankBefore_ = profile_.Rank(); pointsBefore_ = profile_.points; placeWas_ = profile_.Place();
    const int place = m.over && m.winner == me ? 1 : f.place > 0 ? f.place : std::max(1, m.InPlay());
    pointsWhy_ = PointsFor(rankBefore_, place, people, f.kills, bossKills_, f.damageDone); pointsWon_ = pointsWhy_.total;
    profile_.points = std::max(0, profile_.points + pointsWon_); pointsWon_ = profile_.points - pointsBefore_;
    ++profile_.ranked; profile_.podium += place == 1; profile_.peak = std::max(profile_.peak, profile_.points);
    const Rank now = profile_.Rank();  // the two highest ones come with a trail
    if (now.tier >= Tier::Hell) profile_.owned[SlotTrail].set(kHellTrail);
    if (now.tier == Tier::Heaven) profile_.owned[SlotTrail].set(kHeavenTrail);
    rankT_ = 0; rankStep_ = 0;
}

// Going up: the old shield takes in light, shakes and breaks into pieces, and
// the new one comes down spinning. A new metal gets a bigger party, and the last
// two ranks open their own world.
void Coliseum::RankRise(const Rank& from, const Rank& to, float t, Vector2 at) {
    const bool tier = from.tier != to.tier, hell = to.tier == Tier::Hell && tier, heaven = to.tier == Tier::Heaven && tier; const Metal& m = kMetals[static_cast<int>(to.tier)];
    const float burst = t - kCharge, big = kBadge * 2.5f; const auto luck = [](int i, int k) { return Noise(i, k, 311); };
    if (burst < 0) {
        const float k = t / kCharge; const Vector2 shaken{at.x + std::sin(t * 83) * 5 * k * k, at.y + std::cos(t * 71) * 3 * k * k};
        BeginBlendMode(BLEND_ADDITIVE);
        for (int i = 0; i < (tier ? 60 : 30); ++i) { const float way = std::fmod(luck(i, 1) + t * 1.5f, 1.0f), a = luck(i, 2) * 2 * PI + way, r = (1 - way) * (110 + 90 * luck(i, 3)); DrawRectangleV({at.x + std::cos(a) * r, at.y + std::sin(a) * r * .8f}, {1.5f + 2 * way, 1.5f + 2 * way}, Alpha(m.light, way * k)); }
        EndBlendMode();
        DrawBadge(from, shaken, 2.5f * (1 - .08f * k), 1 + 2 * k);
        BeginBlendMode(BLEND_ADDITIVE); for (int i = 0; i < 2; ++i) DrawTexturePro(Badge(from), Art2(0, 0, kBadge, kBadge), {shaken.x - big * .46f, shaken.y - big * .46f, big * .92f, big * .92f}, {}, 0, Alpha(WHITE, k * k)); art_.DrawGlow(shaken, 40 + 90 * k * k, Alpha(m.light, k * k)); EndBlendMode();
        return;
    }
    const float calm = std::min(1.0f, burst * 2), land = std::min(1.0f, burst / .45f);
    if (hell) { const float glow = .5f + .12f * std::sin(time_ * 5); DrawRectangleGradientV(0, 170, kUiW, kUiH - 170, Alpha({200, 30, 16, 255}, 0), Alpha({230, 60, 20, 255}, glow * calm)); }
    if (heaven) { DrawRectangleGradientV(0, 0, kUiW, kUiH, Alpha({130, 190, 255, 255}, .55f * calm), Alpha({255, 246, 214, 255}, .35f * calm)); for (int i = 0; i < 9; ++i) { const float x = std::fmod(luck(i, 9) * 900 + time_ * (8 + 10 * luck(i, 8)), 840.0f) - 100, y = 296 + 16 * luck(i, 7) + 50 * (1 - calm), s = 30 + 26 * luck(i, 6); for (int k = -2; k <= 2; ++k) DrawCircleV({x + k * s * .62f, y + std::abs(k) * 7}, s * (1 - .2f * std::abs(k)), Alpha({238, 246, 255, 255}, calm)); } }
    BeginBlendMode(BLEND_ADDITIVE);
    for (int i = 0; i < 14; ++i) { const float w = i * PI / 7 + time_ * .25f, wide = i % 2 ? .07f : .13f, r = (i % 2 ? 190.0f : 250.0f) * calm; DrawTriangle(at, {at.x + std::cos(w + wide) * r, at.y + std::sin(w + wide) * r}, {at.x + std::cos(w - wide) * r, at.y + std::sin(w - wide) * r}, Alpha(m.light, (tier ? .2f : .12f) * calm)); }
    if (heaven) for (int i = 0; i < 3; ++i) { const float w = (34.0f + i * 22) * calm; DrawRectangleGradientV(static_cast<int>(at.x - w), 0, static_cast<int>(w * 2), 190, Alpha({255, 244, 190, 255}, .34f), Alpha({255, 244, 190, 255}, .05f)); }
    for (int i = 0; i < (tier ? 3 : 1); ++i) if (const float r = burst - i * .13f; r > 0 && r < .7f) DrawRing(at, 30 + r * 380, 30 + r * 380 + 10 * (1 - r / .7f), 0, 360, 60, Alpha(i % 2 ? WHITE : m.light, 1 - r / .7f));
    EndBlendMode();
    // The new one, from the front of the screen; it turns once around itself.
    const float ease = 1 - std::pow(1 - land, 3.0f), turn = std::cos((1 - ease) * 2 * PI), bounce = burst > .45f && burst < .8f ? .1f * std::sin((burst - .45f) / .35f * PI) : 0, size = big * (2.1f - 1.1f * ease + bounce), w = std::max(.06f, std::fabs(turn)) * size;
    const float float_ = burst > .8f ? 2 * std::sin((burst - .8f) * 2) : 0; const Vector2 c{at.x, at.y + float_};
    BeginBlendMode(BLEND_ADDITIVE); art_.DrawGlow(c, big * (.66f + .03f * std::sin(time_ * 2)), Alpha(m.mid, .8f)); EndBlendMode();
    DrawTexturePro(Badge(to), Art2(0, 0, kBadge, kBadge), {Snap(c.x - w * .5f), Snap(c.y - size * .5f), w, size}, {}, 0, WHITE);
    if (const float shine = std::fmod(burst, 2.6f) - .9f; shine > 0 && shine < .5f) {  // light that crosses it
        BeginBlendMode(BLEND_ADDITIVE); const float x = shine / .5f * 1.3f - .15f; for (int k = 0; k < 7; ++k) { const float from = (x + k * .02f) * kBadge; if (from >= 0 && from < kBadge - 2) DrawTexturePro(Badge(to), Art2(from, 0, 2, kBadge), {c.x - big * .5f + from * 2.5f, c.y - big * .5f, 5, big}, {}, 0, Alpha(WHITE, .5f - std::fabs(k - 3.0f) * .1f)); } EndBlendMode();
    }
    // The pieces of the old one.
    if (burst < 1.3f) for (int y = 0; y < 7; ++y) for (int x = 0; x < 7; ++x) {
        const float px = (x - 3.0f) * 20, py = (y - 3.0f) * 20, l = std::max(8.0f, std::hypot(px, py)), v = 190 + 190 * luck(x * 7 + y, 4);
        DrawTexturePro(Badge(from), Art2(x * 8.0f, y * 8.0f, 8, 8), {at.x + px + px / l * v * burst, at.y + py + (py / l * v - 90) * burst + 420 * burst * burst, 20, 20}, {10, 10}, burst * 500 * (luck(x, y + 20) - .5f), Alpha(WHITE, std::clamp((1.3f - burst) * 2, 0.0f, 1.0f)));
    }
    // Sparks and, with a new metal, confetti. Embers go up in Hell; feathers of light fall in Heaven.
    for (int i = 0; i < (tier ? 90 : 36); ++i) {
        const float a = luck(i, 11) * 2 * PI, v = 90 + 230 * luck(i, 12), life = .9f + 1.1f * luck(i, 13), age = burst / life; if (age > 1) continue;
        const Vector2 p{at.x + std::cos(a) * v * burst * (1 - .3f * age), at.y + std::sin(a) * v * burst * (1 - .3f * age) - 60 * burst + 150 * burst * burst}; const Color paint = i % 3 == 0 ? WHITE : i % 3 == 1 ? m.light : m.gem;
        DrawRectanglePro({p.x, p.y, tier ? 5.0f : 3.0f, 3}, {2.5f, 1.5f}, burst * 400 * (luck(i, 14) - .5f), Alpha(paint, 1 - age));
    }
    if (hell || heaven) for (int i = 0; i < 70; ++i) {
        const float speed = 40 + 70 * luck(i, 21), way = std::fmod(luck(i, 22) * 380 + burst * speed, 380.0f), x = luck(i, 23) * kUiW + 14 * std::sin(time_ * 2 + i), s = 1 + 2.5f * luck(i, 24);
        if (hell) DrawRectangleV({x, kUiH - way}, {s, s}, Alpha(i % 2 ? Color{255, 190, 80, 255} : Color{255, 96, 36, 255}, calm * (1 - way / 380)));
        else DrawEllipse(static_cast<int>(x), static_cast<int>(way - 10), 1 + s * std::fabs(std::sin(time_ * 1.5f + i)), s, Alpha(WHITE, calm * .9f));
    }
    if (burst < .3f) DrawRectangle(0, 0, kUiW, kUiH, Alpha(heaven ? WHITE : Mix(m.light, WHITE, .5f), (tier ? .9f : .45f) * (1 - burst / .3f)));
}

bool Coliseum::RankResult() {
    if (rankT_ < 0) return false;
    rankT_ += ui_.dt;
    DrawRectangle(0, 0, kUiW, kUiH, Alpha({10, 6, 22, 255}, .5f));
    // The points move one by one, and the badge changes when they cross a step.
    const float k = std::clamp((rankT_ - .7f) / 1.5f, 0.0f, 1.0f), ease = k * k * (3 - 2 * k);
    const int shown = pointsBefore_ + static_cast<int>(std::lround(pointsWon_ * ease)); const Rank last = profile_.Rank(), now = k >= 1 ? last : RankOf(shown, placeWas_);
    const bool changed = last.Level() != rankBefore_.Level(), up = last.Level() > rankBefore_.Level();
    const float since = rankT_ - 2.2f;
    if (k > 0 && k < 1 && static_cast<int>(rankT_ * 14) != static_cast<int>((rankT_ - ui_.dt) * 14) && pointsWon_) sfx_.Play(Snd::Tick, .5f, pointsWon_ > 0 ? 1 + ease * .6f : 1 - ease * .3f);
    const bool tier = last.tier != rankBefore_.tier; const float burst = since - kCharge;  // when the old shield breaks
    if (rankStep_ == 0 && since > 0) { rankStep_ = 1; if (changed) sfx_.Play(up ? Snd::Portal : Snd::Last, .8f); }
    if (rankStep_ == 1 && burst > 0) { rankStep_ = 2; if (up) { sfx_.Play(Snd::Win); sfx_.Play(Snd::Break, .8f, .8f); if (tier) { sfx_.Play(Snd::Blast, .7f, .7f); sfx_.Play(Snd::Cheer, .8f); } sfx_.Speak(last.tier == Tier::Heaven ? "rango_heaven" : last.tier == Tier::Hell ? "rango_hell" : "rango_sube", 5); } }
    if (up && since > 0) RankRise(rankBefore_, last, since, {320, 142});
    else {
        const float drop = changed && since > 0 ? std::min(1.0f, since / .5f) : 1, shake = changed && since > 0 && since < .6f ? std::sin(since * 70) * 5 * (1 - since / .6f) : 0;  // losing one: it shakes and comes down
        DrawBadge(now, {320 + shake, 142 - (1 - drop) * 14}, 2.5f);
    }
    Title("RANKED CHAOS", 320, 20, 30);
    const Rank& shownRank = up && burst < 0 && k >= 1 ? rankBefore_ : now; const float name = up && burst > 0 && burst < .35f ? 1 - burst / .35f : 0;
    Title(RankName(shownRank).c_str(), 320, 212 + name * 22, 30, Align::Center, WHITE, RankColor(shownRank));
    Panel({190, 241, 260, 64});
    RankBar(now, {204, 252, 232, 8});
    Text(now.step ? TextFormat("%d de %d puntos", now.inside, kStepPoints) : TextFormat("%d puntos  ·  lugar %d de la tabla", shown, profile_.Place()), 204, 266, 10, ink::Dim);
    Text(TextFormat("%+d", pointsWon_), 436, 263, 20, pointsWon_ >= 0 ? ink::Good : ink::Bad, Align::Right);
    // Where they come from, each with its sign.
    const struct { const char* name; int value; } why[] = {{"Lugar", pointsWhy_.place}, {"Kills", pointsWhy_.kills}, {"Jefes", pointsWhy_.bosses}, {"Daño", pointsWhy_.damage}, {"Rango", pointsWhy_.rank}};
    for (int i = 0; i < 5; ++i) { const float x = 216 + i * 52.0f; Text(why[i].name, x, 279, 10, ink::Dim, Align::Center); Text(why[i].value ? TextFormat("%+d", why[i].value) : "0", x, 291, 10, why[i].value > 0 ? ink::Good : why[i].value < 0 ? ink::Bad : ink::Dim, Align::Center); }
    if (changed && (up ? burst : since) > 0) Text(up ? "¡Subiste de rango!" : "Bajaste de rango", 320, 60, 10, up ? ink::Gold : ink::Bad, Align::Center);
    if (rankT_ > .8f && (ui_.Button(135, {230, 308, 180, 32}, "CONTINUAR", Look::Primary) || IsKeyPressed(KEY_ENTER))) { if (k < 1) rankT_ = 2.2f; else if (up && burst < .5f) rankT_ = 2.7f + kCharge; else rankT_ = -1; }
    return true;
}

// The season: who is above, who is below, and how the ranks go.
void Coliseum::RanksPage() {
    Header("RANKED CHAOS", ranksBack_);
    const Rank rank = profile_.Rank(); const int place = profile_.Place();
    Panel({22, 54, 190, 284}, Alpha(ink::Panel, .92f));
    DrawBadge(rank, {117, 124}, 2);
    Title(RankName(rank).c_str(), 117, 186, 20, Align::Center, WHITE, RankColor(rank));
    RankBar(rank, {42, 212, 150, 7});
    const int next = static_cast<int>(rank.tier) * 3 + rank.step;
    Text(rank.step ? TextFormat("%d de %d para %s", rank.inside, kStepPoints, next < kSteps ? RankName(RankOf(next * kStepPoints, kTableSize)).c_str() : "Hell") : TextFormat("%d puntos", profile_.points), 117, 224, 10, ink::Dim, Align::Center);
    float y = 246; for (const auto& [name, value] : {std::pair<const char*, int>{"Puntos", profile_.points}, {"Tu mejor marca", profile_.peak}, {"Partidas", profile_.ranked}, {"Victorias", profile_.podium}}) { Text(name, 36, y, 10, ink::Dim); Text(TextFormat("%d", value), 198, y, 10, WHITE, Align::Right); y += 15; }
    if (ui_.Button(140, {36, 310, 162, 22}, "JUGAR RANKED", Look::Primary)) { profile_.mode = static_cast<int>(GameMode::Ranked); setupPage_ = 0; Go(Page::Setup); setupStep_ = 1; return; }
    if (ui_.Button(141, {226, 54, 120, 20}, "Tabla", Look::Tab, rankPage_ == 0)) rankPage_ = 0;
    if (ui_.Button(142, {352, 54, 120, 20}, "Los rangos", Look::Tab, rankPage_ == 1)) rankPage_ = 1;
    const Rectangle box{226, 78, 392, 260}; Panel(box, Alpha(ink::Panel, .92f));
    if (rankPage_ == 1) {
        for (int t = 0; t < kTierCount; ++t) {
            const float x = box.x + 52 + (t % 4) * 96.0f, top = box.y + 10 + (t / 4) * 92.0f; const Rank one{static_cast<Tier>(t), t < 6 ? 3 : 0, 0};
            if (one.tier == rank.tier) DrawRectangleRec({x - 45, top - 4, 90, 88}, Alpha(ink::Gold, .14f));
            DrawBadge(one, {x, top + 30}, 1, .5f); Text(kTierNames[t], x, top + 60, 10, RankColor(one), Align::Center);
            Text(t == 7 ? TextFormat("Los %d primeros", kHeavenPlaces) : t == 6 ? TextFormat("Desde %d", kTop) : TextFormat("%d a %d", t * 300, t * 300 + 299), x, top + 71, 10, ink::Dim, Align::Center);
        }
        Wrapped("Cada rango tiene 1, 2 y 3. Ganas puntos por tu lugar, tus kills, los jefes y el daño; mientras más alto, más cuesta subir y mejores son los bots. Hell y Heaven no tienen números: ahí cuenta tu lugar en la tabla.", {box.x + 14, box.y + 202, box.width - 28, 50}, 10, ink::Dim);
        return;
    }
    Text("Práctica con bots: los rivales de esta tabla son simulados", box.x + box.width * .5f, box.y + 8, 10, ink::Gold, Align::Center);
    struct Line { std::string name; int points; bool mine; };
    std::vector<Line> table; for (int i = 0; i < kTableSize; ++i) table.push_back({BotName(i * 7 + 3), RivalPoints(i, profile_.ranked), false});
    table.push_back({profile_.me.name, profile_.points, true});
    std::stable_sort(table.begin(), table.end(), [](const Line& a, const Line& b) { return a.points != b.points ? a.points > b.points : b.mine < a.mine; });
    // The podium and the surroundings of the player; the rest with the wheel would only be noise.
    std::vector<int> rows; for (int i = 0; i < 6; ++i) rows.push_back(i);
    const int from = std::clamp(place - 1 - 4, 6, static_cast<int>(table.size()) - 8); for (int i = from; i < from + 8; ++i) rows.push_back(i);
    y = box.y + 24;
    for (size_t k = 0; k < rows.size(); ++k) {
        const int i = rows[k]; const Line& line = table[static_cast<size_t>(i)];
        if (k && i != rows[k - 1] + 1) { Text("...", box.x + box.width * .5f, y - 4, 10, ink::Dim, Align::Center); y += 7; }
        const Rank r = RankOf(line.points, i + 1);
        if (line.mine) DrawRectangleRec({box.x + 4, y - 2, box.width - 8, 16}, Alpha(ink::Gold, .25f));
        Text(TextFormat("%d", i + 1), box.x + 34, y + 1, 10, i < 3 ? ink::Gold : ink::Dim, Align::Right);
        DrawTexturePro(Badge(r), Art2(0, 0, kBadge, kBadge), {box.x + 42, y - 2, 16, 16}, {}, 0, WHITE);
        Named(line.name.c_str(), true, box.x + 66, y + 1, 10, line.mine ? WHITE : ink::Text); Text(RankName(r).c_str(), box.x + 210, y + 1, 10, RankColor(r)); Text(TextFormat("%d", line.points), box.x + box.width - 14, y + 1, 10, WHITE, Align::Right);
        y += 16;
    }
}
}  // namespace ac::app
