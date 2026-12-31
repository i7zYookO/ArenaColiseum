// Panels over a running match: the test mode of the admin edition, where
// anything can be given, removed or summoned, and the weapons of Deathmatch.
#include "app/Coliseum.h"
#include "world/Collision.h"
#include <algorithm>
namespace ac::app {
using namespace royale;
namespace { constexpr float kCell = 32; }

Rectangle Coliseum::PanelRect() const { return session_.match.config.mode == GameMode::Test ? Rectangle{6, 48, 336, 262} : Rectangle{152, 88, 336, 186}; }

int Coliseum::WeaponGrid(Rectangle r, int selected) {
    int clicked = -1;
    for (int i = 0; i < kWeaponCount; ++i) {
        const Rectangle c{r.x + (i % 10) * kCell, r.y + (i / 10) * 23.0f, kCell - 2, 21};
        const bool over = ui_.Hover(c); const Color rc = RarityColor(Weapon(i).rarity);
        DrawRectangleRec(c, i == selected ? ink::Gold : over ? WHITE : Mix({12, 9, 24, 255}, rc, .55f));
        DrawRectangleRec({c.x + 1, c.y + 1, c.width - 2, c.height - 2}, Mix(ink::Night, rc, over ? .4f : .16f));
        art_.DrawWeaponIcon(i, {c.x + 2, c.y + 2, c.width - 4, c.height - 4}, WHITE, profile_.me.outfit.skin);
        if (over) { panelTip_ = i; if (ui_.pressed) { ui_.Click(); clicked = i; } }
    }
    return clicked;
}

void Coliseum::ChooseWeapon(int hand, int weapon) { profile_.loadout[hand] = weapon; resend_ = 0; profile_.Save(); }

void Coliseum::WeaponPicker() {
    const Rectangle r = PanelRect();
    Panel(r, ink::Panel, ink::Gold);
    Text("Elige tus armas", r.x + 10, r.y + 9, 10, ink::Gold);
    for (int h = 0; h < 2; ++h) if (ui_.Button(140 + h, {r.x + 110 + h * 66.0f, r.y + 5, 60, 18}, h ? "Arma 2" : "Arma 1", Look::Tab, panelHand_ == h)) panelHand_ = h;
    if (ui_.Button(142, {r.x + 262, r.y + 5, 66, 18}, "Listo (B)", Look::Primary)) panel_ = false;
    panelTip_ = profile_.loadout[panelHand_];
    if (const int w = WeaponGrid({r.x + 9, r.y + 30, 0, 0}, profile_.loadout[panelHand_]); w >= 0) { ChooseWeapon(panelHand_, w); panelHand_ = 1 - panelHand_; }
    const WeaponDef& w = Weapon(panelTip_);
    Text(TextFormat("%s  ·  %s", w.name, RarityName(w.rarity)), r.x + 10, r.y + 151, 10, RarityColor(w.rarity));
    Text(w.blurb, r.x + 10, r.y + 166, 10, ink::Dim);
}

void Coliseum::SortTabs(int id, float x, float y) {
    constexpr const char* names[3] = {"Tipo", "Nombre", "Rareza"};
    Text("Orden", x, y + 3, 10, ink::Dim);
    for (int i = 0; i < 3; ++i) if (ui_.Button(id + i, {x + 38 + i * 56.0f, y, 53, 16}, names[i], Look::Tab, static_cast<int>(perkSort_) == i)) perkSort_ = static_cast<royale::PerkSort>(i);
}

void Coliseum::TestPanel() {
    royale::Match& m = session_.match; const int me = session_.me(); Fighter& f = m.fighters[me];
    const Rectangle r = PanelRect();
    Panel(r, Mix(ink::Panel, BLACK, .1f), ink::Gold);
    constexpr const char* tabs[4] = {"Armas", "Poderes", "Enemigos", "Eventos"};
    for (int i = 0; i < 4; ++i) if (ui_.Button(140 + i, {r.x + 8 + i * 72.0f, r.y + 6, 68, 18}, tabs[i], Look::Tab, panelTab_ == i)) panelTab_ = i;
    if (ui_.Button(144, {r.x + 298, r.y + 6, 30, 18}, "F1")) { panel_ = false; return; }
    const float x = r.x + 9, y = r.y + 32;
    auto toggle = [&](int id, Rectangle b, const char* text, bool& value) { if (ui_.Button(id, b, text, Look::Tab, value)) value = !value; };
    if (panelTab_ == 0) {
        for (int h = 0; h < 2; ++h) if (ui_.Button(145 + h, {x + h * 82.0f, y, 78, 18}, h ? "Mano 2" : "Mano 1", Look::Tab, panelHand_ == h)) panelHand_ = h;
        if (ui_.Button(147, {x + 164, y, 74, 18}, "Quitar", Look::Danger)) m.SetWeapon(me, panelHand_, -1);
        toggle(148, {x + 242, y, 76, 18}, "Sin gastar", m.endlessAmmo);
        panelTip_ = std::max<int>(0, f.weapons[panelHand_]);
        if (const int w = WeaponGrid({x, y + 28, 0, 0}, f.weapons[panelHand_]); w >= 0) m.SetWeapon(me, panelHand_, w);
        const WeaponDef& w = Weapon(panelTip_); const Color rc = RarityColor(w.rarity);
        Text(TextFormat("%s  ·  %s  ·  %s", w.name, RarityName(w.rarity), WeaponClassName(w.cls)), x, y + 150, 10, rc);
        Wrapped(w.blurb, {x, y + 165, 316, 30}, 10, ink::Dim);
        Text(TextFormat("Daño %d x %d   Cargador %d", static_cast<int>(w.damage), w.pellets, w.mag), x, y + 196, 10, WHITE);
    } else if (panelTab_ == 1) {
        if (ui_.Button(145, {x, y, 68, 18}, "Agregar", Look::Tab, !panelRemove_)) panelRemove_ = false;
        if (ui_.Button(146, {x + 72, y, 68, 18}, "Quitar", Look::Tab, panelRemove_)) panelRemove_ = true;
        if (ui_.Button(147, {x + 158, y, 76, 18}, "Quitar todos", Look::Danger)) { for (int p = 0; p < P_COUNT; ++p) m.SetPerk(me, static_cast<Perk>(p), 0); f.offers.clear(); }
        if (ui_.Button(148, {x + 238, y, 80, 18}, "5 al azar")) for (int k = 0; k < 5; ++k) { const int p = GetRandomValue(0, P_COUNT - 1); m.SetPerk(me, static_cast<Perk>(p), f.perks[p] + 1); }
        SortTabs(149, x, y + 22);
        int tip = -1;
        const auto& order = PerkOrder(perkSort_);
        for (int k = 0; k < P_COUNT; ++k) {
            const int p = order[k];
            const Rectangle c{x + (k % 10) * kCell, y + 42 + (k / 10) * 29.0f, kCell - 2, 27}; const bool over = ui_.Hover(c); const Color rc = RarityColor(PerkInfo(p).rarity);
            DrawRectangleRec(c, f.perks[p] ? ink::Gold : over ? WHITE : Mix({12, 9, 24, 255}, rc, .5f)); DrawRectangleRec({c.x + 1, c.y + 1, c.width - 2, c.height - 2}, Mix(ink::Night, rc, over ? .4f : .16f));
            art_.DrawPerkIcon(p, {c.x + 3, c.y + 2}, 2, WHITE, rc);
            if (f.perks[p]) OutlinedText(TextFormat("%d", f.perks[p]), c.x + c.width - 1, c.y + 16, 10, ink::Gold, Align::Right);
            if (over) { tip = p; if (ui_.pressed) { ui_.Click(); m.SetPerk(me, static_cast<Perk>(p), f.perks[p] + (panelRemove_ ? -1 : 1)); } }
        }
        if (tip >= 0) {
            const PerkDef& p = PerkInfo(tip);
            Text(TextFormat("%s  ·  %s  ·  hasta %d", p.name, RarityName(p.rarity), p.maxStacks), x, y + 190, 10, RarityColor(p.rarity)); Wrapped(p.effect, {x, y + 204, 316, 24}, 10, ink::Dim);
        } else Text("Pasa el mouse para ver qué hace cada uno", x, y + 190, 10, ink::Dim);
    } else if (panelTab_ == 2) {
        Text("Aparecen junto a ti, del lado al que apuntas", x, y + 2, 10, ink::Dim);
        for (int k = 0; k < K_COUNT; ++k) {
            int count = 0; for (int i = 1; i < kMaxFighters; ++i) count += m.fighters[i].active && m.fighters[i].alive && m.fighters[i].kind == k;
            const Rectangle c{x, y + 16 + k * 27.0f, 316, 24}; DrawRectangleRec(c, Mix(ink::Night, RarityColor(Creature(k).reward), k ? .22f : .08f));
            Text(k ? Creature(k).name : "Rival (bot)", c.x + 10, c.y + 7, 10, k ? RarityColor(Creature(k).reward) : WHITE);
            Text(TextFormat("Hay %d", count), c.x + 180, c.y + 7, 10, ink::Dim, Align::Right);
            if (ui_.Button(145 + k, {c.x + 196, c.y + 3, 56, 17}, "Poner", Look::Primary)) {
                Vector2 at = f.Center(); const float dir = f.aim.x < at.x ? -1.0f : 1.0f;
                for (float d = 0; d < 110; d += 8) { const Vector2 next{at.x + dir * 8, at.y}; if (world::IsSolid(m.map, static_cast<int>(next.x / 16), static_cast<int>(next.y / 16)) || world::IsSolid(m.map, static_cast<int>((next.x + dir * 6) / 16), static_cast<int>(next.y / 16))) break; at = next; }
                if ((k == K_Colossus ? m.SummonColossus({at.x + dir * 60, at.y}) : m.Spawn(k, at)) < 0) view_.Say("Ya no caben más", "Quita algunos primero", ink::Bad, 1.6f);
            }
            if (ui_.Button(151 + k, {c.x + 256, c.y + 3, 54, 17}, "Quitar", Look::Danger, false, count > 0)) for (int i = kMaxFighters - 1; i > 0; --i) if (m.fighters[i].active && m.fighters[i].kind == k && i != me) m.Remove(i);
        }
        toggle(157, {x, y + 186, 154, 20}, "Enemigos dormidos", m.sleepers);
        toggle(158, {x + 162, y + 186, 154, 20}, "Soy invencible", m.god);
    } else {
        constexpr const char* names[] = {"", "Meteoritos", "Lava", "Tsunami", "Gravedad baja", "Lluvia de botín", "Terremoto", "Tornado", "Rayos", "Nevada", "Noche", "Neblina", "Gravedad cero", "Cabezones", "Agujero negro", "Turbo"};
        static_assert(std::size(names) == static_cast<size_t>(HazardKind::Count));
        Text("Eventos del mapa (empiezan en 2 segundos)", x, y + 2, 10, ink::Dim);
        for (int k = 1; k < static_cast<int>(HazardKind::Count); ++k) if (ui_.Button(60 + k, {x + ((k - 1) % 3) * 107.0f, y + 18 + ((k - 1) / 3) * 25.0f, 102, 20}, names[k])) m.StartHazard(static_cast<HazardKind>(k), 2);
        Text("Tú y la arena", x, y + 146, 10, ink::Dim);
        if (ui_.Button(151, {x, y + 160, 154, 22}, "Curarme")) { f.hp = f.stats.maxHp; f.shield = f.stats.shieldMax; f.shieldBroken = 0; }
        if (ui_.Button(152, {x + 162, y + 160, 154, 22}, "Cerrar todos los cofres")) for (Chest& c : m.chests) c.open = false;
        toggle(153, {x, y + 188, 154, 22}, "Soy invencible", m.god);
        toggle(154, {x + 162, y + 188, 154, 22}, "Balas sin gastar", m.endlessAmmo);
    }
}
}  // namespace ac::app
