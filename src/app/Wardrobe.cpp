// Everybody wears the same body: here the player changes, buys and draws the
// clothes. Coins only come from playing and nothing here gives an advantage.
#include "app/Coliseum.h"
#include <algorithm>
#include <cmath>
#include <iterator>
namespace ac::app {
using namespace royale;
namespace {
constexpr const char* kSlots[kSlotCount] = {"Cabeza", "Pecho", "Piernas", "Espalda", "Estela"};
constexpr const char* kPieces[] = {"Caballero", "Vampiro", "Zombi", "Momia", "Esqueleto", "Payaso", "Chef", "Bombero", "Policía", "Doctora", "Científico", "Detective", "Buzo", "Piloto", "Motociclista", "Punk", "Rockero",
    "Rey", "Faraón", "Elfo", "Enano", "Orco", "Hada", "Ángel", "Dragón", "Dinosaurio", "Tiburón", "Pulpo", "Gato", "Perro", "Oso", "Conejo", "León", "Pingüino", "Pollo", "Unicornio", "Vaca", "Abeja", "Calabaza", "Cactus",
    "Hongo", "Piña", "Taco", "Dona", "Muñeco de nieve", "Fantasma", "Alien", "Cíborg", "Slime", "Tele"};
static_assert(static_cast<int>(std::size(kPieces)) == kPartCount - kBasePart - 1);
constexpr const char* kBacks[kBackCount] = {"Nada", "Capa roja", "Capa real", "Alas de ángel", "Alas de murciélago", "Mochila", "Jetpack", "Caparazón", "Cola de zorro", "Espada", "Globo", "Alas de mariposa", "Banderín", "Cola de dino", "Cohete", "Carcaj", "Osito"};
constexpr const char* kTrails[kTrailCount] = {"Nada", "Chispas", "Fuego", "Hielo", "Arcoíris", "Burbujas", "Corazones", "Estrellas", "Hojas", "Notas musicales", "Humo", "Rayos", "Confeti", "Pétalos", "Monedas", "Píxeles", "Sombra",
    "Galaxia", "Neón", "Lava", "Mariposas", "Fuegos artificiales", "Tinta", "Nieve", "Pócima", "Infierno", "Cielo"};
Color Alpha(Color c, float a) { c.a = static_cast<unsigned char>(c.a * a); return c; }
void Coin(float x, float y) { DrawRectangleRec({x + 1, y, 6, 8}, {120, 66, 20, 255}); DrawRectangleRec({x, y + 1, 8, 6}, {120, 66, 20, 255}); DrawRectangleRec({x + 1, y + 1, 6, 6}, ink::Gold); DrawRectangleRec({x + 3, y + 2, 2, 4}, {196, 112, 38, 255}); }
const char* PartName(int slot, int id) {
    if (slot == SlotBack) return kBacks[std::clamp(id, 0, kBackCount - 1)];
    if (slot == SlotTrail) return kTrails[std::clamp(id, 0, kTrailCount - 1)];
    return id == kOwnPart ? "Tu dibujo" : id == kBasePart || id >= kPartCount ? "Básico" : id > kBasePart ? kPieces[id - kBasePart - 1] : kCharacterNames[id];
}
}

void Coliseum::Coins(float x, float y, Align align) {
    const std::string text = TextFormat(profile_.all ? "%d monedas  (admin: todo es tuyo)" : "%d monedas", profile_.coins);
    const float w = TextWidth(text.c_str()) + 12, left = align == Align::Center ? x - w * .5f : align == Align::Right ? x - w : x;
    Coin(std::floor(left), y + 1); Text(text.c_str(), std::floor(left) + 12, y, 10, ink::Gold);
}

// Paid once per match, as soon as it is over for the player: at the end, on being
// eliminated for good, or on leaving (then only what was fought for). Winning
// also unlocks one garment the player does not have.
void Coliseum::Collect(const royale::Match& m, int me, bool played) {
    if (recorded_) return;
    recorded_ = true; coinLines_.clear();
    if (testing_ || m.config.mode == GameMode::Test) return;
    const Fighter& f = m.fighters[me]; if (!f.active && !f.place) { coinsWon_ = 0; return; }  // only watched
    if (m.config.mode == GameMode::Ranked && session_.mode() == Session::Mode::Offline) SettleRank(m, me);
    const bool won = m.over && m.Won(me);
    auto pay = [&](int n, const std::string& why) { if (n > 0) { coinLines_.push_back({why, n}); coinsWon_ += n; } };
    coinsWon_ = 0;
    if (played) pay(kPay.play, "Por jugar");
    pay(f.kills * kPay.kill, TextFormat(f.kills == 1 ? "%d kill" : "%d kills", f.kills));
    pay(bossKills_ * kPay.boss, TextFormat(bossKills_ == 1 ? "%d jefe" : "%d jefes", bossKills_));
    if (won) pay(kPay.win, "¡Victoria!");
    else if (played && f.place > 0) { if (f.place <= 3) pay(kPay.top3, "Entre los 3 primeros"); else if (f.place <= 10 && m.config.totalFighters > 20) pay(kPay.top10, "Entre los 10 primeros"); }
    if (const int times = CoinEvent(); times > 1) pay(coinsWon_ * (times - 1), TextFormat("Evento: monedas x%d", times));
    if (played || f.kills) ++profile_.matches;
    profile_.kills += f.kills; profile_.wins += won; newRecord_ = f.kills > profile_.best && f.kills > 0; profile_.best = std::max(profile_.best, f.kills);
    profile_.coins = std::min(9999999, profile_.coins + coinsWon_); profile_.bosses += bossKills_;
    if (won) Gift();
    profile_.Save();
}

void Coliseum::Gift() {
    std::vector<std::pair<int, int>> missing;
    for (int s = 0; s < kSlotCount; ++s) for (int i = 0; i < Profile::Count(s); ++i) if (!profile_.Owns(s, i) && !Profile::Earned(s, i)) missing.push_back({s, i});
    if (missing.empty()) return;
    const auto pick = missing[static_cast<size_t>(GetRandomValue(0, static_cast<int>(missing.size()) - 1))];
    giftSlot_ = pick.first; giftId_ = pick.second; profile_.owned[giftSlot_].set(static_cast<size_t>(giftId_));
}
std::string Coliseum::GiftText() const { return std::string("¡Desbloqueaste ") + kSlots[giftSlot_] + ": " + PartName(giftSlot_, giftId_) + "!"; }

void Coliseum::Wear(int slot, int id) {
    Profile::Part(trial_, slot) = static_cast<uint8_t>(id); trial_.sprite = profile_.drawing;
    if (profile_.Owns(slot, id)) { Profile::Part(profile_.me.outfit, slot) = static_cast<uint8_t>(id); profile_.me.outfit.sprite = profile_.drawing; profile_.me.outfit = CleanOutfit(profile_.me.outfit); }
}

void Coliseum::CharacterPage() {
    if (studio_) { StudioOffer(); return; }
    Header("TU LUCHADOR", characterBack_);
    Identity& me = profile_.me;
    Coins(618, 20, Align::Right);
    Panel({22, 54, 210, 284}, Alpha(ink::Panel, .92f));
    BeginBlendMode(BLEND_ADDITIVE); art_.DrawGlow({127, 160}, 90, Alpha({150, 130, 230, 255}, .4f)); EndBlendMode();
    // Loops through every animation. A trail only shows while running.
    const float t = slot_ == SlotTrail ? 3 : std::fmod(time_, 6.0f); int pose = PoseIdle + (std::fmod(time_, 3.4f) < .13f); float lift = 0;
    if (t > 2 && t < 4.4f) pose = PoseRun + static_cast<int>(time_ * 13) % kRunFrames;
    else if (t >= 4.4f && t < 5.4f) { const float j = t - 4.4f; pose = j < .5f ? PoseJump : PoseFall; lift = std::sin(j * PI) * 26; }
    if (t > 2 && t < 5.4f) View::SampleTrail(trial_.trail, {118, 222 - lift}, time_, 5, kTeamColors[me.color]);
    Hero(trial_, me.color, {127, 232 - lift}, 6, pose, t < 2);
    OutlinedText(Own(me.name).c_str(), 127, 62, 10, Mix(kTeamColors[me.color], WHITE, .35f), Align::Center);

    const int worn = Profile::Part(trial_, slot_); const bool own = profile_.Owns(slot_, worn);
    Text(PartName(slot_, worn), 127, 246, 20, WHITE, Align::Center);
    if (!own && Profile::Earned(slot_, worn)) { Text("No se vende", 127, 274, 10, ink::Gold, Align::Center); Wrapped(worn == kHellTrail ? "Se gana al llegar a Hell en Ranked Chaos." : "Se gana al llegar a Heaven en Ranked Chaos.", {40, 290, 174, 30}, 10, ink::Dim, Align::Center); }
    else if (own) { Text(worn == Profile::Part(me.outfit, slot_) ? "Puesto" : "Es tuyo", 127, 272, 10, ink::Good, Align::Center); Text("Solo cambia el aspecto", 127, 318, 10, {112, 104, 150, 255}, Align::Center); }
    else {
        const int price = Profile::Price(slot_, worn); const bool enough = profile_.coins >= price;
        if (ui_.Button(73, {47, 274, 160, 26}, TextFormat("Comprar: %d monedas", price), Look::Primary, false, enough)) { if (profile_.Buy(slot_, worn)) { Wear(slot_, worn); sfx_.Play(Snd::Coin); profile_.Save(); } }
        Text(enough ? "Te lo estás probando" : TextFormat("Te faltan %d. Se ganan jugando", price - profile_.coins), 127, 318, 10, enough ? ink::Dim : ink::Gold, Align::Center);
    }

    for (int i = 0; i < kSlotCount; ++i) if (ui_.Button(74 + i, {246 + i * 60.0f, 52, 57, 20}, kSlots[i], Look::Tab, slot_ == i)) { slot_ = i; wardrobePage_ = 0; trial_ = me.outfit; }
    const auto draw = [&] {  // the most expensive thing in the shop, except in the admin edition
        if (!profile_.CanDraw()) { studio_ = true; return; }
        Outfit from = trial_; from.sprite = profile_.drawing;
        sheet_ = profile_.drawing.empty() ? SpriteOf(from) : profile_.drawing; undo_.clear(); Go(Page::Draw);
    };
    if (ui_.Button(79, {550, 52, 68, 20}, "Dibujar", Look::Primary)) { draw(); return; }
    std::vector<int> ids; const bool garment = IsGarment(slot_);
    ids.push_back(Profile::Plain(slot_)); if (garment) ids.push_back(kOwnPart);
    for (int i = 0; i < Profile::Count(slot_); ++i) if (i != Profile::Plain(slot_) && (!mineOnly_ || profile_.Owns(slot_, i))) ids.push_back(i);
    constexpr float cw = 41.4f, ch = 51; constexpr int cols = 9, size = cols * 3; const int pages = (static_cast<int>(ids.size()) + size - 1) / size;
    if (const float wheel = GetMouseWheelMove(); wheel != 0) wardrobePage_ += wheel < 0 ? 1 : -1;
    wardrobePage_ = std::clamp(wardrobePage_, 0, pages - 1);
    for (int k = 0; k < size && wardrobePage_ * size + k < static_cast<int>(ids.size()); ++k) {
        const int id = ids[static_cast<size_t>(wardrobePage_ * size + k)];
        const Rectangle r{246 + (k % cols) * cw, 78 + (k / cols) * ch, cw - 3, ch - 3}; const bool has = profile_.Owns(slot_, id), sel = worn == id, over = ui_.Hover(r);
        Panel(r, sel ? ink::PanelLight : ink::Panel, sel ? ink::Gold : over ? ink::Sky : ink::Line);
        const Vector2 feet{std::floor(r.x + r.width * .5f), r.y + 36}; const int step = over || sel ? PoseRun + static_cast<int>(time_ * 13) % kRunFrames : 0;
        if (id == kOwnPart && profile_.drawing.empty()) Text("+", r.x + r.width * .5f, r.y + 12, 20, ink::Gold, Align::Center);
        else {
            // Only this piece, on the basic body, so it is clear what is being bought.
            Outfit o; Profile::Part(o, slot_) = static_cast<uint8_t>(id); if (id == kOwnPart) o.sprite = profile_.drawing;
            if (slot_ == SlotTrail) { View::SampleTrail(id, {feet.x + 2, feet.y - 1}, time_ + k * .13f, 1.2f, kTeamColors[me.color]); if (id) art_.DrawCharacter(o, me.color, PoseRun + static_cast<int>(time_ * 13) % kRunFrames, {feet.x + 8, feet.y}, false, WHITE, 1); else Text("Nada", feet.x, r.y + 18, 10, ink::Dim, Align::Center); }
            else art_.DrawCharacter(o, me.color, step, feet, false, WHITE, 1.35f);
        }
        const float py = r.y + r.height - 12;
        if (!has && Profile::Earned(slot_, id)) Text("Ranked", r.x + r.width * .5f, py, 10, {255, 150, 90, 255}, Align::Center);
        else if (!has) { const int cost = id == kOwnPart ? kStudioPrice : Profile::Price(slot_, id); const char* price = TextFormat("%d", cost); const float w = TextWidth(price) + 9, px = std::floor(r.x + (r.width - w) * .5f); Coin(px, py + 1); Text(price, px + 10, py, 10, profile_.coins >= cost ? ink::Gold : ink::Dim); }
        else if (Profile::Part(me.outfit, slot_) == id) DrawRectangleRec({r.x + r.width * .5f - 6, r.y + r.height - 6, 12, 2}, ink::Good);
        if (over) ui_.hot = 60;
        if (over && ui_.pressed) {
            ui_.Click();
            if (id == kOwnPart && profile_.drawing.empty()) { draw(); return; }
            Wear(slot_, id);
        }
    }
    if (ui_.Button(80, {246, 233, 108, 16}, mineOnly_ ? "Ver todo" : "Ver solo lo mío", Look::Tab, mineOnly_)) { mineOnly_ = !mineOnly_; wardrobePage_ = 0; }
    if (pages > 1) {
        if (ui_.Button(81, {398, 233, 26, 16}, "<", Look::Normal, false, wardrobePage_ > 0)) --wardrobePage_;
        Text(TextFormat("Hoja %d de %d", wardrobePage_ + 1, pages), 467, 236, 10, ink::Dim, Align::Center);
        if (ui_.Button(82, {510, 233, 26, 16}, ">", Look::Normal, false, wardrobePage_ + 1 < pages)) ++wardrobePage_;
    }
    Text("Color de tu nombre", 246, 256, 10, ink::Dim);
    Coin(376, 257); Text(TextFormat("Jugar +%d, kill +%d, jefe +%d, ganar +%d", kPay.play, kPay.kill, kPay.boss, kPay.win), 387, 256, 10, ink::Gold);
    for (int i = 0; i < kColorCount; ++i) {
        const Rectangle r{246 + i * 46.0f, 270, 38, 14}; const bool sel = i == me.color;
        DrawRectangleRec({r.x - 2, r.y - 2, r.width + 4, r.height + 4}, sel ? WHITE : ui_.Hover(r) ? ink::Sky : Color{12, 9, 24, 255});
        DrawRectangleRec(r, kTeamColors[i]); DrawRectangleRec({r.x, r.y, r.width, 3}, Shade(kTeamColors[i], .35f)); DrawRectangleRec({r.x, r.y + 11, r.width, 3}, Shade(kTeamColors[i], -.35f));
        if (ui_.Hover(r) && ui_.pressed) { me.color = static_cast<uint8_t>(i); ui_.Click(); }
    }
    Text("Nombre", 246, 294, 10, ink::Dim);
    ui_.TextField(70, {246, 307, 180, 22}, me.name, 16, "Tu nombre");
    if (ui_.Button(71, {436, 306, 86, 24}, "Al azar")) {
        for (int s = 0; s < kSlotCount; ++s) { std::vector<int> mine; for (int i = 0; i < Profile::Count(s); ++i) if (profile_.Owns(s, i)) mine.push_back(i); Wear(s, mine[static_cast<size_t>(GetRandomValue(0, static_cast<int>(mine.size()) - 1))]); }
        me.color = static_cast<uint8_t>(GetRandomValue(0, 7));
    }
    if (ui_.Button(72, {530, 306, 88, 24}, "Listo", Look::Primary)) Go(characterBack_);
    if (page_ != Page::Character) {
        while (!me.name.empty() && me.name.back() == ' ') me.name.pop_back();
        while (!me.name.empty() && me.name.front() == ' ') me.name.erase(0, 1);
        if (me.name.empty()) me.name = "Jugador";
        profile_.Save();
    }
}

// Drawing is not free: it is what the coins are saved for.
void Coliseum::StudioOffer() {
    Title("TALLER DE DIBUJO", 320, 40, 30);
    Panel({130, 88, 380, 200}, ink::Panel, ink::Gold);
    static const std::string samples[3] = {SpriteOf(Outfit::Set(3)), SpriteOf(Outfit::Set(9)), SpriteOf(Outfit::Set(14))};
    BeginBlendMode(BLEND_ADDITIVE); art_.DrawGlow({320, 140}, 80, Alpha(ink::Gold, .3f)); EndBlendMode();
    for (int k = 0; k < 3; ++k) {  // paints itself, row by row
        Outfit o; o.head = o.chest = o.legs = kOwnPart; o.sprite = samples[k];
        const int shown = static_cast<int>(std::fmod(time_ * 26 + k * 40, kSpriteW * kSpriteH + 90.0f)); for (int i = shown; i < kSpriteW * kSpriteH; ++i) o.sprite[static_cast<size_t>(i)] = '.';
        if (shown < kSpriteW * kSpriteH) o = Outfit{}; Hero(o, k * 2 + 1, {240 + k * 80.0f, 176}, 3, PoseIdle);
    }
    Wrapped("Dibuja tu propio luchador, píxel por píxel, y úsalo en todas tus partidas. Lo compras una sola vez y es tuyo para siempre.", {156, 192, 328, 40}, 10, WHITE, Align::Center);
    const bool enough = profile_.coins >= kStudioPrice;
    if (ui_.Button(83, {170, 234, 180, 30}, TextFormat("Comprar: %d monedas", kStudioPrice), Look::Primary, false, enough) && profile_.BuyStudio()) {
        profile_.Save(); sfx_.Play(Snd::Coin); studio_ = false; Outfit from = profile_.me.outfit; from.sprite = profile_.drawing; sheet_ = profile_.drawing.empty() ? SpriteOf(from) : profile_.drawing; undo_.clear(); Go(Page::Draw); return;
    }
    if (ui_.Button(84, {362, 234, 108, 30}, "Ahora no") || Escape()) studio_ = false;
    Text(enough ? "Es lo más caro de la tienda, y solo cambia el aspecto" : TextFormat("Te faltan %d. Se ganan jugando", kStudioPrice - profile_.coins), 320, 270, 10, enough ? ink::Dim : ink::Gold, Align::Center);
    Coins(320, 300, Align::Center);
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
    if (ui_.Button(67, {14, 228, 88, 20}, "Copiar disfraz")) { remember(); sheet_ = SpriteOf(Outfit::Set(GetRandomValue(0, kPartCount - 1))); }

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
        profile_.drawing = sheet_; for (int s = 0; s < SlotBack; ++s) Wear(s, kOwnPart);
        profile_.Save(); sfx_.Play(Snd::Perk); Go(Page::Character); return;
    }
    if (back) Go(Page::Character);
}
}  // namespace ac::app
