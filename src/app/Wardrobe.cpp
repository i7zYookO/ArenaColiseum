// Everybody wears the same body: here the player changes, buys and draws the
// clothes. Coins only come from playing and nothing here gives an advantage.
#include "app/Coliseum.h"
#include <algorithm>
#include <cmath>
namespace ac::app {
using namespace royale;
namespace {
constexpr const char* kSlots[kSlotCount] = {"Cabeza", "Pecho", "Piernas", "Armas"};
Color Alpha(Color c, float a) { c.a = static_cast<unsigned char>(c.a * a); return c; }
void Coin(float x, float y) { DrawRectangleRec({x + 1, y, 6, 8}, {120, 66, 20, 255}); DrawRectangleRec({x, y + 1, 8, 6}, {120, 66, 20, 255}); DrawRectangleRec({x + 1, y + 1, 6, 6}, ink::Gold); DrawRectangleRec({x + 3, y + 2, 2, 4}, {196, 112, 38, 255}); }
const char* PartName(int id) { return id == kOwnPart ? "Tu dibujo" : id >= kBasePart ? "Básico" : kCharacterNames[id]; }
}

void Coliseum::Coins(float x, float y, Align align) {
    const std::string text = profile_.all ? "Admin: todo desbloqueado" : TextFormat("%d monedas", profile_.coins);
    const float w = TextWidth(text.c_str()) + 12, left = align == Align::Center ? x - w * .5f : align == Align::Right ? x - w : x;
    Coin(std::floor(left), y + 1); Text(text.c_str(), std::floor(left) + 12, y, 10, ink::Gold);
}

// After each match. Winning also unlocks one garment the player does not have.
void Coliseum::EarnCoins(const royale::Match& m, int me) {
    const Fighter& f = m.fighters[me];
    coinsWon_ = 20 + f.kills * 10 + bossKills_ * 40 + (m.winner == me ? 120 : f.place && f.place <= 3 ? 40 : 0);
    profile_.coins = std::min(9999999, profile_.coins + coinsWon_); profile_.bosses += bossKills_;
    if (m.winner != me) return;
    std::vector<std::pair<int, int>> missing;
    for (int s = 0; s < SlotSkin; ++s) for (int i = 0; i < kCharacterCount; ++i) if (!profile_.Owns(s, i)) missing.push_back({s, i});
    if (missing.empty()) return;
    const auto pick = missing[static_cast<size_t>(GetRandomValue(0, static_cast<int>(missing.size()) - 1))];
    giftSlot_ = pick.first; giftId_ = pick.second; profile_.owned[giftSlot_] |= 1 << giftId_;
}

void Coliseum::Wear(int slot, int id) {
    Profile::Part(trial_, slot) = static_cast<uint8_t>(id); trial_.sprite = profile_.drawing;
    if (profile_.Owns(slot, id)) { Profile::Part(profile_.me.outfit, slot) = static_cast<uint8_t>(id); profile_.me.outfit.sprite = profile_.drawing; profile_.me.outfit = CleanOutfit(profile_.me.outfit); }
}

void Coliseum::CharacterPage() {
    Header("TU LUCHADOR", characterBack_);
    Identity& me = profile_.me;
    Coins(618, 20, Align::Right);
    Panel({22, 54, 210, 284}, Alpha(ink::Panel, .92f));
    BeginBlendMode(BLEND_ADDITIVE); art_.DrawGlow({127, 160}, 90, Alpha(kTeamColors[me.color], .4f)); EndBlendMode();
    // Loops through every animation.
    const float t = std::fmod(time_, 6.0f); int pose = PoseIdle + (std::fmod(time_, .9f) > .45f); float lift = 0;
    if (t > 2 && t < 4.4f) pose = PoseRun + static_cast<int>(time_ * 13) % kRunFrames;
    else if (t >= 4.4f && t < 5.4f) { const float j = t - 4.4f; pose = j < .5f ? PoseJump : PoseFall; lift = std::sin(j * PI) * 26; }
    Hero(trial_, me.color, {127, 232 - lift}, 6, pose, t < 2 || slot_ == SlotSkin);

    const int worn = Profile::Part(trial_, slot_); const bool skin = slot_ == SlotSkin, own = profile_.Owns(slot_, worn);
    Text(skin ? SkinName(worn) : PartName(worn), 127, 246, 20, WHITE, Align::Center);
    if (own) { Text(worn == Profile::Part(me.outfit, slot_) ? "Puesto" : "Es tuyo", 127, 272, 10, ink::Good, Align::Center); Text("Solo cambia el aspecto", 127, 318, 10, {112, 104, 150, 255}, Align::Center); }
    else {
        const int price = Profile::Price(slot_, worn); const bool enough = profile_.coins >= price;
        if (ui_.Button(73, {47, 274, 160, 26}, TextFormat("Comprar: %d monedas", price), Look::Primary, false, enough)) { if (profile_.Buy(slot_, worn)) { Wear(slot_, worn); sfx_.Play(Snd::Coin); profile_.Save(); } }
        Text(enough ? "Te lo estás probando" : TextFormat("Te faltan %d. Gánalas jugando", price - profile_.coins), 127, 318, 10, enough ? ink::Dim : ink::Gold, Align::Center);
    }

    for (int i = 0; i < kSlotCount; ++i) if (ui_.Button(74 + i, {246 + i * 68.0f, 52, 64, 20}, kSlots[i], Look::Tab, slot_ == i)) { slot_ = i; trial_ = me.outfit; }
    if (ui_.Button(78, {522, 52, 96, 20}, "Dibujar", Look::Primary)) {
        Outfit from = trial_; from.sprite = profile_.drawing;
        sheet_ = profile_.drawing.empty() ? SpriteOf(from) : profile_.drawing; undo_.clear(); Go(Page::Draw); return;
    }
    const int count = skin ? kSkinCount : kCharacterCount + 2;
    const float cw = skin ? 124.0f : 41.0f, ch = skin ? 46.0f : 72.0f; const int cols = skin ? 3 : 9;
    for (int i = 0; i < count; ++i) {
        const int id = skin ? i : i == 0 ? kBasePart : i <= kCharacterCount ? i - 1 : kOwnPart;
        const Rectangle r{246 + (i % cols) * cw, 82 + (i / cols) * ch, cw - 4, ch - 4}; const bool has = profile_.Owns(slot_, id), sel = worn == id, over = ui_.Hover(r);
        Panel(r, sel ? ink::PanelLight : ink::Panel, sel ? ink::Gold : over ? ink::Sky : ink::Line);
        if (skin) { art_.DrawWeaponIcon(profile_.loadout[0], {r.x + 6, r.y + 4, 62, 34}, WHITE, id); Text(SkinName(id), r.x + 116, r.y + 6, 10, has ? WHITE : ink::Dim, Align::Right); }
        else if (id == kOwnPart && profile_.drawing.empty()) Text("+", r.x + r.width * .5f, r.y + 20, 20, ink::Gold, Align::Center);
        else {
            // Only this garment, on the basic body, so it is clear what is being bought.
            Outfit o; Profile::Part(o, slot_) = static_cast<uint8_t>(id); if (id == kOwnPart) o.sprite = profile_.drawing;
            art_.DrawCharacter(o, me.color, over || sel ? PoseRun + static_cast<int>(time_ * 13) % kRunFrames : 0, {r.x + r.width * .5f, r.y + 50}, false, WHITE, 1.8f);
        }
        const float py = r.y + r.height - 13;
        if (!has) { const char* price = TextFormat("%d", Profile::Price(slot_, id)); const float w = TextWidth(price) + 9, px = std::floor(skin ? r.x + 116 - w : r.x + (r.width - w) * .5f); Coin(px, py + 1); Text(price, px + 10, py, 10, profile_.coins >= Profile::Price(slot_, id) ? ink::Gold : ink::Dim); }
        else if (Profile::Part(me.outfit, slot_) == id) DrawRectangleRec({r.x + r.width * .5f - 6, r.y + r.height - 6, 12, 2}, ink::Good);
        if (over) ui_.hot = 60 + i;
        if (over && ui_.pressed) {
            ui_.Click();
            if (id == kOwnPart && profile_.drawing.empty()) { sheet_ = SpriteOf(trial_); undo_.clear(); Go(Page::Draw); return; }
            Wear(slot_, id);
        }
    }
    Text("Color", 246, 236, 10, ink::Dim);
    for (int i = 0; i < kColorCount; ++i) {
        const Rectangle r{246 + i * 46.0f, 249, 38, 20}; const bool sel = i == me.color;
        DrawRectangleRec({r.x - 2, r.y - 2, r.width + 4, r.height + 4}, sel ? WHITE : ui_.Hover(r) ? ink::Sky : Color{12, 9, 24, 255});
        DrawRectangleRec(r, kTeamColors[i]); DrawRectangleRec({r.x, r.y, r.width, 4}, Shade(kTeamColors[i], .35f)); DrawRectangleRec({r.x, r.y + 16, r.width, 4}, Shade(kTeamColors[i], -.35f));
        if (ui_.Hover(r) && ui_.pressed) { me.color = static_cast<uint8_t>(i); ui_.Click(); }
    }
    Text("Nombre", 246, 284, 10, ink::Dim);
    ui_.TextField(70, {246, 298, 180, 22}, me.name, 16, "Tu nombre");
    if (ui_.Button(71, {436, 297, 86, 24}, "Al azar")) {
        for (int s = 0; s < SlotSkin; ++s) { std::vector<int> mine{kBasePart}; for (int i = 0; i < kCharacterCount; ++i) if (profile_.Owns(s, i)) mine.push_back(i); Wear(s, mine[static_cast<size_t>(GetRandomValue(0, static_cast<int>(mine.size()) - 1))]); }
        me.color = static_cast<uint8_t>(GetRandomValue(0, 7));
    }
    if (ui_.Button(72, {530, 297, 88, 24}, "Listo", Look::Primary)) Go(characterBack_);
    if (page_ != Page::Character) {
        while (!me.name.empty() && me.name.back() == ' ') me.name.pop_back();
        while (!me.name.empty() && me.name.front() == ' ') me.name.erase(0, 1);
        if (me.name.empty()) me.name = "Jugador";
        profile_.Save();
    }
}

// A small pixel editor: 14 x 9 for the head, 14 x 4 for the chest, and one
// colour each for the trousers and the boots.
void Coliseum::DrawPage() {
    Title("DIBUJA TU LUCHADOR", 320, 12, 30);
    const bool back = ui_.Button(1, {14, 14, 76, 22}, "< Volver") || Escape();
    constexpr float cell = 20; const Vector2 at{116, 62};
    const Rectangle grid{at.x, at.y, kSpriteW * cell, kSpriteH * cell};
    Panel({at.x - 6, at.y - 6, grid.width + 12, grid.height + 12}, {28, 23, 50, 255});
    const int color = profile_.me.color;
    auto remember = [&] { if (undo_.empty() || undo_.back() != sheet_) undo_.push_back(sheet_); if (undo_.size() > 60) undo_.erase(undo_.begin()); };
    for (int y = 0; y < kSpriteH; ++y) for (int x = 0; x < kSpriteW; ++x) {
        const Rectangle c{at.x + x * cell, at.y + y * cell, cell, cell}; const char k = sheet_[y * kSpriteW + x];
        DrawRectangleRec(c, (x + y) % 2 ? Color{46, 40, 76, 255} : Color{40, 34, 68, 255});
        if (k != '.') { const Color ink = InkColor(k, color); DrawRectangleRec(c, ink); DrawRectangleRec({c.x, c.y, cell, 2}, Shade(ink, .2f)); }
    }
    DrawRectangleRec({at.x, at.y + kHeadRows * cell - 1, grid.width, 2}, Alpha(ink::Sky, .8f));
    Text("Cabeza", at.x + grid.width - 4, at.y + 4, 10, Alpha(ink::Sky, .8f), Align::Right); Text("Pecho", at.x + grid.width - 4, at.y + kHeadRows * cell + 4, 10, Alpha(ink::Sky, .8f), Align::Right);
    if (ui_.Hover(grid)) {
        const int x = std::clamp(static_cast<int>((ui_.mouse.x - at.x) / cell), 0, kSpriteW - 1), y = std::clamp(static_cast<int>((ui_.mouse.y - at.y) / cell), 0, kSpriteH - 1);
        DrawRectangleLinesEx({at.x + x * cell, at.y + y * cell, cell, cell}, 2, WHITE);
        if (mirror_) DrawRectangleLinesEx({at.x + (kSpriteW - 1 - x) * cell, at.y + y * cell, cell, cell}, 1, Alpha(WHITE, .6f));
        if (ui_.pressed) { remember(); stroke_ = true; }
        auto flood = [&](int fx, int fy) {
            const char old = sheet_[fy * kSpriteW + fx]; if (old == ink_) return;
            std::vector<std::pair<int, int>> todo{{fx, fy}};
            while (!todo.empty()) { const auto [a, b] = todo.back(); todo.pop_back(); if (a < 0 || b < 0 || a >= kSpriteW || b >= kSpriteH || sheet_[b * kSpriteW + a] != old) continue; sheet_[b * kSpriteW + a] = ink_; todo.insert(todo.end(), {{a + 1, b}, {a - 1, b}, {a, b + 1}, {a, b - 1}}); }
        };
        if (fill_ && ui_.pressed) { flood(x, y); if (mirror_) flood(kSpriteW - 1 - x, y); ui_.Click(); }
        else if (!fill_ && stroke_ && ui_.down) { sheet_[y * kSpriteW + x] = ink_; if (mirror_) sheet_[y * kSpriteW + kSpriteW - 1 - x] = ink_; }
    }
    if (!ui_.down) stroke_ = false;

    // Tools
    if (ui_.Button(61, {14, 56, 88, 20}, "Lápiz", Look::Tab, !fill_)) fill_ = false;
    if (ui_.Button(62, {14, 82, 88, 20}, "Rellenar", Look::Tab, fill_)) fill_ = true;
    if (ui_.Button(63, {14, 108, 88, 20}, "Espejo", Look::Tab, mirror_)) mirror_ = !mirror_;
    if ((ui_.Button(64, {14, 142, 88, 20}, "Deshacer", Look::Normal, false, !undo_.empty()) || (IsKeyDown(KEY_LEFT_CONTROL) && IsKeyPressed(KEY_Z))) && !undo_.empty()) { sheet_ = undo_.back(); undo_.pop_back(); }
    if (ui_.Button(65, {14, 168, 88, 20}, "Borrar todo")) { remember(); std::fill(sheet_.begin(), sheet_.begin() + kSpriteW * kSpriteH, '.'); }
    if (ui_.Button(66, {14, 202, 88, 20}, "Cuerpo básico")) { remember(); sheet_ = SpriteOf(Outfit{}); }
    if (ui_.Button(67, {14, 228, 88, 20}, "Copiar disfraz")) { remember(); sheet_ = SpriteOf(Outfit::Set(GetRandomValue(0, kCharacterCount - 1))); }

    // Inks. The first three follow the colour of the player.
    const float px = 412; Text("Colores", px, 56, 10, ink::Dim);
    const std::string inks = kSpriteInks;
    for (size_t i = 0; i < inks.size(); ++i) {
        const Rectangle c{px + (i % 5) * 20.0f, 70 + (i / 5) * 20.0f, 17, 17}; const bool sel = ink_ == inks[i];
        DrawRectangleRec({c.x - 1, c.y - 1, 19, 19}, sel ? WHITE : ui_.Hover(c) ? ink::Sky : Color{12, 9, 24, 255});
        if (inks[i] == '.') { DrawRectangleRec(c, {40, 34, 68, 255}); DrawLineEx({c.x + 3, c.y + 3}, {c.x + 14, c.y + 14}, 2, ink::Bad); DrawLineEx({c.x + 14, c.y + 3}, {c.x + 3, c.y + 14}, 2, ink::Bad); }
        else DrawRectangleRec(c, InkColor(inks[i], color));
        if (ui_.Hover(c) && ui_.pressed) { ink_ = inks[i]; ui_.Click(); }
    }
    Text("Toca para usar el color elegido", px, 180, 10, ink::Dim);
    constexpr const char* low[2] = {"Pantalón", "Botas"};
    for (int k = 0; k < 2; ++k) {
        const Rectangle c{px + k * 104.0f, 194, 98, 20}; char& now = sheet_[kSpriteW * kSpriteH + k];
        Panel(c, ink::Panel, ui_.Hover(c) ? ink::Gold : ink::Line); DrawRectangleRec({c.x + 4, c.y + 4, 14, 12}, InkColor(now, color)); Text(low[k], c.x + 24, c.y + 5, 10);
        if (ui_.Hover(c) && ui_.pressed && ink_ != '.') { remember(); now = ink_; ui_.Click(); }
    }
    Outfit o; o.head = o.chest = o.legs = kOwnPart; o.sprite = sheet_;
    BeginBlendMode(BLEND_ADDITIVE); art_.DrawGlow({572, 120}, 56, Alpha(kTeamColors[color], .4f)); EndBlendMode();
    Hero(o, color, {572, 160}, 4, std::fmod(time_, 4.0f) < 2 ? PoseIdle + (std::fmod(time_, .9f) > .45f) : PoseRun + static_cast<int>(time_ * 13) % kRunFrames);
    Wrapped("Los demás verán tu dibujo cuando jueguen en línea.", {px, 228, 206, 30}, 10, ink::Dim);
    const bool blank = std::all_of(sheet_.begin(), sheet_.begin() + kSpriteW * kSpriteH, [](char c) { return c == '.'; });
    if (ui_.Button(68, {px, 282, 206, 34}, "Guardar y usar", Look::Primary, false, !blank)) {
        profile_.drawing = sheet_; for (int s = 0; s < SlotSkin; ++s) Wear(s, kOwnPart);
        profile_.Save(); sfx_.Play(Snd::Perk); Go(Page::Character); return;
    }
    if (back) Go(Page::Character);
}
}  // namespace ac::app
