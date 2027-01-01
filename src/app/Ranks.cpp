// Ranked Chaos outside of the match: the badges, the table of the season and
// what each match gives or takes.
#include "app/Coliseum.h"
#include "royale/ArtKit.h"
#include <algorithm>
#include <cmath>
namespace ac::app {
using namespace royale;
namespace {
constexpr int kBadge = 56;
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

// A feather of a wing, from the root outwards.
void Feather(Image& img, float x, float y, float dx, float dy, Color c) { Stroke(img, x, y, x + dx, y + dy, 2.4f, .7f, Shade(c, -.28f)); Stroke(img, x, y - .8f, x + dx * .92f, y + dy * .92f - .8f, 1.5f, .5f, c); }

Image PaintBadge(int tier, int step) {
    Image img = GenImageColor(kBadge, kBadge, BLANK); const Metal& m = kMetals[tier]; constexpr float cx = kBadge * .5f - .5f;
    const bool hell = tier == 6, heaven = tier == 7;
    // Behind the shield: nothing, laurels, wings... more with every rank.
    for (int s = -1; s <= 1; s += 2) {
        if (tier == 2 || tier == 3) for (int k = 0; k < 6; ++k) { const float w = 2.5f - k * .42f, x = cx + s * (17.5f + 2 * std::sin(k * .6f)), y = 42 - k * 5.4f; Stroke(img, x, y, x + s * 3.6f * std::cos(w * .4f), y - 4, 1.9f, .6f, k % 2 ? m.mid : m.light); }
        if (tier == 4 || tier == 5) for (int k = 0; k < 2 + tier - 3; ++k) Feather(img, cx + s * 13, 20 + k * 6.5f, s * (13.0f - k * 2.4f), -9 + k * 2.6f, k % 2 ? m.mid : m.light);
        if (heaven) for (int k = 0; k < 5; ++k) Feather(img, cx + s * 11, 18 + k * 5.2f, s * (16.0f - k * 2), -12 + k * 3.4f, k % 2 ? m.mid : m.light);
        if (hell) {  // wings of a bat
            for (int k = 0; k < 4; ++k) { const float tx = cx + s * (26.0f - k * 2.6f), ty = 9 + k * 9.0f; Stroke(img, cx + s * 11, 24, tx, ty, 1.6f, .8f, m.mid); for (float t = .3f; t < 1; t += .06f) { const float ux = cx + s * 11 + (tx - cx - s * 11) * t, uy = 24 + (ty - 24) * t; for (int d = 0; d < 7 * t * (k < 3); ++d) if (!Get(img, static_cast<int>(ux), static_cast<int>(uy) + d + 1).a) Put(img, static_cast<int>(ux), static_cast<int>(uy) + d + 1, m.dark); } }
            Stroke(img, cx + s * 8, 12, cx + s * 14, 2, 2.6f, .6f, {54, 40, 48, 255}); Stroke(img, cx + s * 8, 11, cx + s * 13.4f, 3, 1.2f, .5f, {150, 124, 120, 255});
        }
    }
    if (heaven) for (int k = 0; k < 64; ++k) { const float w = k * PI / 32; Put(img, static_cast<int>(std::lround(cx + 9 * std::cos(w))), static_cast<int>(std::lround(4 + 2.4f * std::sin(w))), k < 32 ? Color{255, 220, 110, 255} : Color{214, 158, 50, 255}); }
    // The shield, lit from the left.
    const auto half = [&](int y) { const float t = (y - 10) / 36.0f; return t < 0 || t > 1 ? 0.0f : t < .5f ? 14.5f : 14.5f * std::sqrt(std::max(0.0f, 1 - std::pow((t - .5f) / .5f, 2.0f))); };
    for (int y = 10; y <= 46; ++y) for (int x = 0; x < kBadge; ++x) {
        const float d = half(y) - std::fabs(x - cx); if (d < 0) continue;
        const bool crest = y < 13 && std::fabs(std::fmod(std::fabs(x - cx), 10.0f) - 5) > 3.4f + (y - 10) * .5f && tier > 0; if (crest && y < 12) continue;
        const float below = half(y + 3) - std::fabs(x - cx);
        Color c = d < 3 || y < 13 || below < 0 ? (x < cx ? m.light : m.mid) : Mix(m.mid, m.dark, .35f + .5f * (y - 13) / 33.0f);
        if (d >= 3 && d < 4) c = m.dark;
        if (d >= 4 && y > 14 && x < cx && std::fabs(x - cx + y * .5f - 4) < 2.2f && tier > 1) c = Mix(c, m.light, .5f);
        Put(img, x, y, c);
    }
    if (hell) {  // a face that looks back
        for (int s = -1; s <= 1; s += 2) { Stroke(img, cx + s * 3, 26, cx + s * 9, 22, 1.8f, .8f, m.gem); Put(img, static_cast<int>(cx + s * 5), 25, {120, 10, 20, 255}); }
        for (int k = -4; k <= 4; ++k) { const int top = 33 + (k & 1) * 2; Box(img, static_cast<int>(cx) + k * 2, 32, 2, top - 30, k & 1 ? m.gem : m.light); }
    } else {  // the gem, with more sides in each rank
        const float r = tier == 0 ? 4.6f : 5.6f + .25f * tier, gy = 25; const int sides = tier == 0 ? 4 : std::min(8, 3 + tier);
        for (int y = -9; y <= 9; ++y) for (int x = -9; x <= 9; ++x) {
            const float a = std::atan2(static_cast<float>(x), static_cast<float>(-y)), w = 2 * PI / sides, in = std::cos(std::fmod(a + 4 * PI + (sides % 2 ? 0 : 0), w) - w * .5f);
            const float away = std::sqrt(static_cast<float>(x * x + y * y)) * in / std::cos(w * .5f); if (away > r) continue;
            Put(img, static_cast<int>(cx) + x + (x > 0 ? 0 : 0), static_cast<int>(gy) + y, away > r - 1.2f ? m.dark : y < -x * .4f - 1 ? Mix(m.gem, WHITE, .55f) : y > 2 ? Shade(m.gem, -.3f) : m.gem);
        }
        if (heaven) for (int k = -3; k <= 3; ++k) { Put(img, static_cast<int>(cx) + k, 25, WHITE); Put(img, static_cast<int>(cx), 25 + k, WHITE); }
    }
    // One, two or three bars.
    for (int k = 0; k < step; ++k) { const int w = 4, x = static_cast<int>(cx + .5f) - (step * (w + 2) - 2) / 2 + k * (w + 2); Box(img, x, 35, w, 5, m.dark); Box(img, x, 35, w, 4, WHITE); Box(img, x, 35, w, 1, m.gem); }
    Outline(img, 0, 0, kBadge, kBadge); ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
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
    DrawTexturePro(Badge(rank), {0, 0, kBadge, kBadge}, {std::floor(middle.x - size * .5f), std::floor(middle.y - size * .5f), size, size}, {}, 0, WHITE);
}
void Coliseum::RankBar(const Rank& rank, Rectangle r) { Bar(r, rank.step ? static_cast<float>(rank.inside) / kStepPoints : 1.0f, kMetals[static_cast<int>(rank.tier)].light); }

// Once per match, when it is paid. Leaving counts as being the next one to fall.
void Coliseum::SettleRank(const Match& m, int me) {
    const Fighter& f = m.fighters[me]; const int people = m.config.totalFighters;
    rankBefore_ = profile_.Rank(); pointsBefore_ = profile_.points; placeWas_ = profile_.Place();
    const int place = m.over && m.winner == me ? 1 : f.place > 0 ? f.place : std::max(1, m.InPlay());
    pointsWon_ = PointsFor(rankBefore_, place, people, f.kills, bossKills_);
    profile_.points = std::max(0, profile_.points + pointsWon_); pointsWon_ = profile_.points - pointsBefore_;
    ++profile_.ranked; profile_.podium += place == 1; profile_.peak = std::max(profile_.peak, profile_.points);
    const Rank now = profile_.Rank();  // the two highest ones come with a trail
    if (now.tier >= Tier::Hell) profile_.owned[SlotTrail].set(kHellTrail);
    if (now.tier == Tier::Heaven) profile_.owned[SlotTrail].set(kHeavenTrail);
    rankT_ = 0; rankStep_ = 0;
}

bool Coliseum::RankResult() {
    if (rankT_ < 0) return false;
    rankT_ += ui_.dt;
    DrawRectangle(0, 0, kUiW, kUiH, Alpha({10, 6, 22, 255}, .5f));
    // The points move one by one, and the badge changes when they cross a step.
    const float k = std::clamp((rankT_ - .7f) / 1.5f, 0.0f, 1.0f), ease = k * k * (3 - 2 * k);
    const int shown = pointsBefore_ + static_cast<int>(std::lround(pointsWon_ * ease)); const Rank last = profile_.Rank(), now = k >= 1 ? last : RankOf(shown, placeWas_);
    const bool changed = last.Level() != rankBefore_.Level(), up = last.Level() > rankBefore_.Level();
    const float since = rankT_ - 2.2f, pop = changed && since > 0 && since < .5f ? 1 + .35f * std::sin(since / .5f * PI) : 1;
    if (k > 0 && k < 1 && static_cast<int>(rankT_ * 14) != static_cast<int>((rankT_ - ui_.dt) * 14) && pointsWon_) sfx_.Play(Snd::Tick, .5f, pointsWon_ > 0 ? 1 + ease * .6f : 1 - ease * .3f);
    if (rankStep_ == 0 && since > 0) { rankStep_ = 1; if (changed) { sfx_.Play(up ? Snd::Win : Snd::Last); if (up) sfx_.Speak(last.tier == Tier::Heaven ? "rango_heaven" : last.tier == Tier::Hell ? "rango_hell" : "rango_sube", 5); } }
    Title("RANKED CHAOS", 320, 20, 30);
    if (changed && since > 0 && up) { BeginBlendMode(BLEND_ADDITIVE); for (int i = 0; i < 14; ++i) { const float w = i * PI / 7 + time_ * .25f; DrawTriangle({320, 142}, {320 + std::cos(w + .1f) * 230, 142 + std::sin(w + .1f) * 230}, {320 + std::cos(w - .1f) * 230, 142 + std::sin(w - .1f) * 230}, Alpha(RankColor(last), .11f * std::min(1.0f, since * 2))); } EndBlendMode(); }
    DrawBadge(now, {320, 142}, 2.5f * pop, changed && since > 0 && up ? 2.0f : 1.0f);
    Title(RankName(now).c_str(), 320, 212, 30, Align::Center, WHITE, RankColor(now));
    Panel({190, 250, 260, 46});
    RankBar(now, {204, 262, 232, 8});
    Text(now.step ? TextFormat("%d de %d puntos", now.inside, kStepPoints) : TextFormat("%d puntos  ·  lugar %d de la tabla", shown, profile_.Place()), 204, 278, 10, ink::Dim);
    Text(TextFormat("%+d", pointsWon_), 436, 275, 20, pointsWon_ >= 0 ? ink::Good : ink::Bad, Align::Right);
    if (changed && since > 0) Text(up ? "¡Subiste de rango!" : "Bajaste de rango", 320, 60, 10, up ? ink::Gold : ink::Bad, Align::Center);
    if (rankT_ > .8f && (ui_.Button(135, {230, 308, 180, 32}, "CONTINUAR", Look::Primary) || IsKeyPressed(KEY_ENTER))) { if (k < 1) rankT_ = 2.2f; else rankT_ = -1; }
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
    if (ui_.Button(140, {36, 310, 162, 22}, "JUGAR RANKED", Look::Primary)) { profile_.mode = static_cast<int>(GameMode::Ranked); setupPage_ = 0; Go(Page::Setup); return; }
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
        Wrapped("Cada rango tiene 1, 2 y 3. Ganas puntos por tu lugar, tus kills y los jefes; mientras más alto, más cuesta subir y mejores son los bots. Hell y Heaven no tienen números: ahí cuenta tu lugar en la tabla.", {box.x + 14, box.y + 202, box.width - 28, 50}, 10, ink::Dim);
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
        DrawTexturePro(Badge(r), {0, 0, kBadge, kBadge}, {box.x + 42, y - 2, 16, 16}, {}, 0, WHITE);
        Named(line.name.c_str(), true, box.x + 66, y + 1, 10, line.mine ? WHITE : ink::Text); Text(RankName(r).c_str(), box.x + 210, y + 1, 10, RankColor(r)); Text(TextFormat("%d", line.points), box.x + box.width - 14, y + 1, 10, WHITE, Align::Right);
        y += 16;
    }
}
}  // namespace ac::app
