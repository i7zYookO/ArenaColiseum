// Panels over a running match: the test mode of the admin edition, where
// anything can be given, removed or summoned, and the weapons of Deathmatch.
#include "app/Coliseum.h"
#include "world/Collision.h"
#include <algorithm>
namespace ac::app {
using namespace royale;

Rectangle Coliseum::PanelRect() const { return session_.match.config.mode == GameMode::Test ? Rectangle{6, 48, 336, 266} : Rectangle{120, 54, 400, 246}; }

void Coliseum::ChooseWeapon(int hand, int weapon) { profile_.loadout[hand] = weapon; resend_ = 0; profile_.Save(); }

void Coliseum::WeaponPicker() {
    const Rectangle r = PanelRect(); Shelf& shelf = panelShelves_[0];
    Panel(r, ink::Panel, ink::Gold);
    Text("Elige tus armas", r.x + 10, r.y + 10, 10, ink::Gold);
    for (int h = 0; h < 2; ++h) if (ui_.Button(140 + h, {r.x + 118 + h * 70.0f, r.y + 6, 64, 18}, h ? "Arma 2" : "Arma 1", Look::Tab, panelHand_ == h)) panelHand_ = h;
    if (ui_.Button(142, {r.x + 320, r.y + 6, 70, 18}, touch_ ? "Listo" : "Listo (B)", Look::Primary)) panel_ = false;
    Sections({r.x + 8, r.y + 30, 96, 210}, Ware::Weapons, shelf);
    int tip = profile_.loadout[panelHand_]; const int mine = tip;
    const int w = Drawers({r.x + 110, r.y + 30, 282, 100}, Stock(Ware::Weapons, shelf.section), shelf, {47, 25}, [&](int id, Rectangle c, bool over) { Drawer(Ware::Weapons, id, c, over, id == mine); }, &tip);
    if (w >= 0) { ChooseWeapon(panelHand_, w); panelHand_ = 1 - panelHand_; }
    const WeaponDef& d = Weapon(tip);
    Text(TextFormat("%s  ·  %s", d.name, RarityName(d.rarity)), r.x + 112, r.y + 150, 10, RarityColor(d.rarity));
    WeaponNumbers(tip, r.x + 112, r.y + 165, 276, 2);
}

void Coliseum::SortTabs(int id, float x, float y) {
    constexpr const char* names[3] = {"Tipo", "Nombre", "Rareza"};
    Text("Orden", x, y + 3, 10, ink::Dim);
    for (int i = 0; i < 3; ++i) if (ui_.Button(id + i, {x + 38 + i * 56.0f, y, 53, 15}, names[i], Look::Tab, static_cast<int>(perkSort_) == i)) perkSort_ = static_cast<royale::PerkSort>(i);
}

void Coliseum::TestPanel() {
    royale::Match& m = session_.match; const int me = session_.me(); Fighter& f = m.fighters[me];
    const Rectangle r = PanelRect();
    Panel(r, Mix(ink::Panel, BLACK, .1f), ink::Gold);
    constexpr const char* tabs[5] = {"Armas", "Poderes", "Extras", "Jefes", "Eventos"};
    for (int i = 0; i < 5; ++i) if (ui_.Button(140 + i, {r.x + 8 + i * 58.0f, r.y + 6, 55, 18}, tabs[i], Look::Tab, panelTab_ == i)) panelTab_ = i;
    if (ui_.Button(145, {r.x + 300, r.y + 6, 28, 18}, "F1")) { panel_ = false; return; }
    const float x = r.x + 8, y = r.y + 30, gx = x + 82, gw = 240;
    const Ware ware = static_cast<Ware>(panelTab_); Shelf& shelf = panelShelves_[static_cast<size_t>(panelTab_)]; int tip = -1;
    auto toggle = [&](int id, Rectangle b, const char* text, bool& value) { if (ui_.Button(id, b, text, Look::Tab, value)) value = !value; };
    const auto ids = Stock(ware, shelf.section);
    if (ware == Ware::Weapons) {
        for (int h = 0; h < 2; ++h) if (ui_.Button(146 + h, {x + h * 74.0f, y, 70, 17}, h ? "Mano 2" : "Mano 1", Look::Tab, panelHand_ == h)) panelHand_ = h;
        if (ui_.Button(148, {x + 160, y, 70, 17}, "Quitar", Look::Danger)) m.SetWeapon(me, panelHand_, -1);
        toggle(149, {x + 236, y, 84, 17}, "Sin gastar", m.endlessAmmo);
        Sections({x, y + 22, 78, 208}, ware, shelf);
        tip = std::max<int>(0, f.weapons[panelHand_]); const int mine = f.weapons[panelHand_];
        if (const int w = Drawers({gx, y + 22, gw, 100}, ids, shelf, {48, 25}, [&](int id, Rectangle c, bool over) { Drawer(ware, id, c, over, id == mine); }, &tip); w >= 0) m.SetWeapon(me, panelHand_, w);
        const WeaponDef& w = Weapon(tip); Text(TextFormat("%s  ·  %s", w.name, RarityName(w.rarity)), gx, y + 140, 10, RarityColor(w.rarity));
        WeaponNumbers(tip, gx, y + 154, gw - 4, 2);
    } else if (ware == Ware::Perks) {
        if (ui_.Button(146, {x, y, 62, 17}, "Agregar", Look::Tab, !panelRemove_)) panelRemove_ = false;
        if (ui_.Button(147, {x + 66, y, 62, 17}, "Quitar", Look::Tab, panelRemove_)) panelRemove_ = true;
        if (ui_.Button(148, {x + 146, y, 84, 17}, "Quitar todos", Look::Danger)) { for (int p = 0; p < P_COUNT; ++p) if (f.perks[p]) m.SetPerk(me, static_cast<Perk>(p), 0); f.offers.clear(); }
        if (ui_.Button(149, {x + 236, y, 84, 17}, "10 al azar")) for (int k = 0; k < 10; ++k) { const int p = GetRandomValue(0, P_COUNT - 1); m.SetPerk(me, static_cast<Perk>(p), f.perks[p] + 1); }
        Sections({x, y + 22, 78, 150}, ware, shelf);
        if (const int p = Drawers({gx, y + 22, gw, 150}, ids, shelf, {30, 30}, [&](int id, Rectangle c, bool over) { Drawer(ware, id, c, over, f.perks[id] > 0); if (f.perks[id]) OutlinedText(TextFormat("%d", f.perks[id]), c.x + c.width - 1, c.y + c.height - 11, 10, ink::Gold, Align::Right); }, &tip); p >= 0) m.SetPerk(me, static_cast<Perk>(p), f.perks[p] + (panelRemove_ ? -1 : 1));
        if (tip >= 0) {
            const PerkDef& p = PerkInfo(tip);
            Text(TextFormat("%s  ·  %s  ·  hasta %d", p.name, RarityName(p.rarity), p.maxStacks), x, y + 194, 10, RarityColor(p.rarity)); Wrapped(p.effect, {x, y + 207, 318, 24}, 10, ink::Dim);
        } else SortTabs(150, x, y + 198);
    } else if (ware == Ware::Items) {
        Text("Un toque lo guarda en tus bolsillos", x, y + 3, 10, ink::Dim); Sections({x, y + 22, 78, 150}, ware, shelf);
        if (const int id = Drawers({gx, y + 22, gw, 160}, ids, shelf, {48, 40}, [&](int k, Rectangle c, bool over) { Drawer(ware, k, c, over, std::find(f.items.begin(), f.items.end(), k) != f.items.end()); }, &tip); id > 0) m.GiveItem(me, id);
        if (ui_.Button(146, {x + 236, y, 84, 17}, "Vaciar", Look::Danger)) for (int k = 0; k < kPockets; ++k) m.SetItem(me, k, 0, 0);
        if (tip > 0) { const ItemDef& d = ItemInfo(tip); Text(TextFormat("%s  ·  %s", d.name, RarityName(d.rarity)), x, y + 194, 10, RarityColor(d.rarity)); Wrapped(d.effect, {x, y + 207, 318, 24}, 10, ink::Dim); }
        else Text("Se usan con Z, X y C", x, y + 194, 10, ink::Dim);
    } else if (ware == Ware::Bosses) {
        if (ui_.Button(146, {x, y, 76, 17}, "Poner", Look::Tab, !panelRemove_)) panelRemove_ = false;
        if (ui_.Button(147, {x + 80, y, 76, 17}, "Quitar", Look::Tab, panelRemove_)) panelRemove_ = true;
        if (ui_.Button(148, {x + 160, y, 76, 17}, "Rival (bot)", Look::Primary)) { panelRemove_ = false; Summon(0); }
        if (ui_.Button(149, {x + 240, y, 80, 17}, "Quitar todos", Look::Danger)) for (int i = kMaxFighters - 1; i > 0; --i) if (m.fighters[i].active && i != me) m.Remove(i);
        Sections({x, y + 22, 78, 150}, ware, shelf);
        const int k = Drawers({gx, y + 22, gw, 144}, ids, shelf, {48, 48}, [&](int id, Rectangle c, bool over) {
            Drawer(ware, id, c, over, false); int n = 0; for (int i = 1; i < kMaxFighters; ++i) n += m.fighters[i].active && m.fighters[i].alive && m.fighters[i].kind == id;
            if (n) OutlinedText(TextFormat("%d", n), c.x + c.width - 2, c.y + c.height - 11, 10, ink::Gold, Align::Right);
        }, &tip);
        if (k > 0) { if (!panelRemove_) Summon(k); else for (int i = kMaxFighters - 1; i > 0; --i) if (m.fighters[i].active && m.fighters[i].kind == k) m.Remove(i); }
        if (tip > 0) { const CreatureDef& c = Creature(tip); Text(TextFormat("%s  ·  vida %.0f", c.name, c.hp), x, y + 188, 10, RarityColor(c.reward)); BeginScissorMode(static_cast<int>(x), static_cast<int>(y) + 198, 320, 12); Text(c.hint, x, y + 200, 10, ink::Dim); EndScissorMode(); }
        else Text("Aparecen junto a ti, del lado al que apuntas", x, y + 188, 10, ink::Dim);
        toggle(150, {x, y + 214, 156, 18}, "Enemigos dormidos", m.sleepers); toggle(151, {x + 164, y + 214, 156, 18}, "Soy invencible", m.god);
    } else {
        Text("Empiezan en 2 segundos", x, y + 3, 10, ink::Dim);
        if (ui_.Button(146, {x + 236, y, 84, 17}, "Terminar", Look::Danger, false, m.hazard.kind != HazardKind::None)) { m.hazard.warn = 0; m.hazard.left = .05f; }
        Sections({x, y + 22, 78, 150}, ware, shelf);
        if (const int k = Drawers({gx, y + 22, gw, 140}, ids, shelf, {120, 20}, [&](int id, Rectangle c, bool over) {
            constexpr Color colors[4] = {{120, 190, 255, 255}, {110, 226, 140, 255}, {255, 110, 100, 255}, {190, 130, 255, 255}}; const HazardKind h = static_cast<HazardKind>(id); const Color gc = colors[static_cast<int>(HazardGroupOf(h))];
            DrawRectangleRec(c, m.hazard.kind == h ? ink::GoldDark : Mix(ink::Night, gc, over ? .45f : .16f)); DrawRectangleRec({c.x, c.y, 2, c.height}, gc); Text(HazardName(h), c.x + 7, c.y + 4, 10, WHITE);
        }, &tip); k > 0) m.StartHazard(static_cast<HazardKind>(k), 2);
        if (tip > 0) Wrapped(HazardHint(static_cast<HazardKind>(tip)), {gx, y + 180, gw - 4, 14}, 10, ink::Dim);
        if (ui_.Button(147, {x, y + 194, 156, 18}, "Curarme")) { f.hp = f.stats.maxHp; f.shield = f.stats.shieldMax; f.shieldBroken = 0; }
        if (ui_.Button(148, {x + 164, y + 194, 156, 18}, "Cerrar todos los cofres")) m.CloseChests();
        toggle(149, {x, y + 214, 156, 18}, "Soy invencible", m.god); toggle(150, {x + 164, y + 214, 156, 18}, "Balas sin gastar", m.endlessAmmo);
    }
}

// Something new next to the player, on the side they aim at.
void Coliseum::Summon(int kind) {
    royale::Match& m = session_.match; const Fighter& f = m.fighters[session_.me()];
    Vector2 at = f.Center(); const float dir = f.aim.x < at.x ? -1.0f : 1.0f;
    for (float d = 0; d < 110; d += 8) {
        const Vector2 next{at.x + dir * 8, at.y};
        if (world::IsSolid(m.map, static_cast<int>(next.x / 16), static_cast<int>(next.y / 16)) || world::IsSolid(m.map, static_cast<int>((next.x + dir * 6) / 16), static_cast<int>(next.y / 16))) break;
        at = next;
    }
    if ((IsGiant(kind) ? m.SummonGiant({at.x + dir * 60, at.y}, kind) : m.Spawn(kind, at)) < 0) view_.Say("Ya no caben más", "Quita algunos primero", ink::Bad, 1.6f);
}
}  // namespace ac::app
