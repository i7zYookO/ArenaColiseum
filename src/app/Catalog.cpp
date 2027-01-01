// Everything the game has, in order: the arsenal of the menu and the shelves
// that the panels over a match share with it.
#include "app/Coliseum.h"
#include <algorithm>
#include <cmath>
#include <numeric>
namespace ac::app {
using namespace royale;
namespace {
Color Alpha(Color c, float a) { c.a = static_cast<unsigned char>(c.a * std::clamp(a, 0.0f, 1.0f)); return c; }
const Color kGroupColors[4] = {{120, 190, 255, 255}, {110, 226, 140, 255}, {255, 110, 100, 255}, {190, 130, 255, 255}};
}  // namespace

// What there is of each kind. Section 0 is everything.
std::vector<int> Coliseum::Stock(Ware ware, int section) const {
    std::vector<int> ids; const int want = section - 1;
    switch (ware) {
        case Ware::Weapons: for (int i : WeaponOrder()) if (want < 0 || static_cast<int>(Weapon(i).cls) == want) ids.push_back(i); break;
        case Ware::Perks: for (int i : PerkOrder(perkSort_)) if (want < 0 || static_cast<int>(PerkInfo(i).group) == want) ids.push_back(i); break;
        case Ware::Items: for (int g = 0; g < static_cast<int>(ItemGroup::Count); ++g) for (int i = 1; i < I_COUNT; ++i) if (static_cast<int>(ItemInfo(i).group) == g && (want < 0 || want == g)) ids.push_back(i); break;
        case Ware::Bosses: for (int i = want == 1 ? K_Brute : want == 0 ? K_Colossus : want == 2 ? K_Guard : K_Guard; i < K_COUNT; ++i) if (want < 0 || (want == 0 && IsGiant(i)) || (want == 1 && IsBoss(i) && !IsGiant(i)) || (want == 2 && !IsBoss(i))) ids.push_back(i); break;
        case Ware::Events: for (int g = 0; g < static_cast<int>(HazardGroup::Count); ++g) for (int i = 1; i < static_cast<int>(HazardKind::Count); ++i) if (static_cast<int>(HazardGroupOf(static_cast<HazardKind>(i))) == g && (want < 0 || want == g)) ids.push_back(i); break;
        default: ids.resize(C_COUNT); std::iota(ids.begin(), ids.end(), 0);
    }
    return ids;
}
const char* Coliseum::SectionName(Ware ware, int section) {
    if (!section) return ware == Ware::Weapons ? "Todas" : "Todos";
    switch (ware) {
        case Ware::Weapons: return WeaponClassPlural(static_cast<WeaponClass>(section - 1));
        case Ware::Perks: return PerkGroupName(static_cast<PerkGroup>(section - 1));
        case Ware::Items: return ItemGroupName(static_cast<ItemGroup>(section - 1));
        case Ware::Bosses: return section == 1 ? "De evento" : section == 2 ? "Jefes" : "Guardias";
        case Ware::Events: return HazardGroupName(static_cast<HazardGroup>(section - 1));
        default: return "";
    }
}
int Coliseum::SectionCount(Ware ware) {
    switch (ware) {
        case Ware::Weapons: return static_cast<int>(WeaponClass::Count) + 1;
        case Ware::Perks: return static_cast<int>(PerkGroup::Count) + 1;
        case Ware::Items: return static_cast<int>(ItemGroup::Count) + 1;
        case Ware::Bosses: return 4;
        case Ware::Events: return static_cast<int>(HazardGroup::Count) + 1;
        default: return 1;
    }
}

// The list of kinds on the left. Buttons 160 to 179.
void Coliseum::Sections(Rectangle r, Ware ware, Shelf& shelf) {
    const int n = SectionCount(ware); const float h = std::min(20.0f, r.height / n);
    for (int s = 0; s < n; ++s) {
        const Rectangle b{r.x, r.y + s * h, r.width, h - 2}; const bool on = shelf.section == s, over = ui_.Hover(b);
        const Color c = ware == Ware::Perks && s ? PerkGroupColor(static_cast<PerkGroup>(s - 1)) : ware == Ware::Events && s ? kGroupColors[s - 1] : ink::Gold;
        DrawRectangleRec(b, on ? Mix(ink::PanelLight, c, .35f) : over ? ink::PanelLight : Alpha(ink::Night, .75f)); DrawRectangleRec({b.x, b.y, 2, b.height}, on || over ? c : Mix(ink::Night, c, .5f));
        const float y = std::floor(b.y + (b.height - 9) * .5f); std::string name = SectionName(ware, s); if (TextWidth(name.c_str()) > r.width - 9) { while (TextWidth(name.c_str()) > r.width - 12 && name.size() > 3) name.pop_back(); name += '.'; }
        Text(name.c_str(), b.x + 7, y, 10, on ? WHITE : ink::Dim);
        const char* many = TextFormat("%d", static_cast<int>(Stock(ware, s).size()));  // only where the name leaves room
        if (TextWidth(SectionName(ware, s)) + TextWidth(many) + 18 <= r.width) Text(many, b.x + b.width - 5, y, 10, on ? c : Color{112, 104, 150, 255}, Align::Right);
        if (over && ui_.lastHot != 160 + s) sfx_.Play(Snd::Hover);
        if (over) { ui_.hot = 160 + s; if (ui_.pressed) { ui_.Click(); shelf = {s, 0}; } }
    }
}

// One page of drawers. Tells which one was touched, and which is under the mouse.
int Coliseum::Drawers(Rectangle r, const std::vector<int>& ids, Shelf& shelf, Vector2 cell, const std::function<void(int, Rectangle, bool)>& paint, int* over) {
    const int cols = std::max(1, static_cast<int>(r.width / cell.x)), rows = std::max(1, static_cast<int>(r.height / cell.y)), size = cols * rows, pages = std::max(1, (static_cast<int>(ids.size()) + size - 1) / size);
    if (const float wheel = GetMouseWheelMove(); wheel != 0 && ui_.Hover(r)) shelf.page += wheel < 0 ? 1 : -1;
    shelf.page = std::clamp(shelf.page, 0, pages - 1);
    int clicked = -1;
    for (int k = 0; k < size && shelf.page * size + k < static_cast<int>(ids.size()); ++k) {
        const int id = ids[static_cast<size_t>(shelf.page * size + k)]; const Rectangle c{r.x + (k % cols) * cell.x, r.y + (k / cols) * cell.y, cell.x - 3, cell.y - 3}; const bool on = ui_.Hover(c);
        paint(id, c, on);
        if (on) { if (over) *over = id; ui_.hot = 60; if (ui_.pressed) { ui_.Click(); clicked = id; } }
    }
    if (pages > 1) {
        const float y = r.y + rows * cell.y, x = r.x + r.width * .5f;
        if (ui_.Button(180, {x - 62, y, 30, 15}, "<", Look::Normal, false, shelf.page > 0)) --shelf.page;
        Text(TextFormat("%d de %d", shelf.page + 1, pages), x, y + 3, 10, ink::Dim, Align::Center);
        if (ui_.Button(181, {x + 32, y, 30, 15}, ">", Look::Normal, false, shelf.page + 1 < pages)) ++shelf.page;
    }
    return clicked;
}

void Coliseum::Drawer(Ware ware, int id, Rectangle c, bool over, bool chosen) {
    const Rarity rarity = ware == Ware::Weapons ? Weapon(id).rarity : ware == Ware::Perks ? PerkInfo(id).rarity : ware == Ware::Items ? ItemInfo(id).rarity : Creature(id).reward;
    const Color rc = RarityColor(rarity);
    DrawRectangleRec(c, chosen ? ink::Gold : over ? WHITE : Mix({12, 9, 24, 255}, rc, .55f)); DrawRectangleRec({c.x + 1, c.y + 1, c.width - 2, c.height - 2}, Mix(ink::Night, rc, over || chosen ? .34f : .15f));
    switch (ware) {
        case Ware::Weapons: art_.DrawWeaponIcon(id, {c.x + 2, c.y + 2, c.width - 4, c.height - 4}); break;
        case Ware::Perks: art_.DrawPerkIcon(id, {c.x + (c.width - 24) * .5f, c.y + (c.height - 24) * .5f}, 2, WHITE, PerkGroupColor(PerkInfo(id).group)); break;
        case Ware::Items: art_.DrawItem(id, {c.x + (c.width - 22) * .5f, c.y + (c.height - 22) * .5f}, 2); break;
        default: Portrait(id, {c.x + 2, c.y + 2, c.width - 4, c.height - 4}); break;
    }
}

void Coliseum::Portrait(int kind, Rectangle box) {
    if (IsGiant(kind)) {
        const Texture2D t = art_.Giant(kind, false); const float s = std::min(box.width / t.width, box.height / t.height), w = t.width * s, h = t.height * s;
        DrawTexturePro(t, {0, 0, static_cast<float>(t.width), static_cast<float>(t.height)}, {box.x + (box.width - w) * .5f, box.y + (box.height - h) * .5f, w, h}, {}, 0, WHITE);
        return;
    }
    const CreatureDef& c = Creature(kind);
    art_.DrawCharacter(kind ? Outfit::Set(kFirstCreatureLook + c.look) : Outfit{}, c.color, PoseIdle, {box.x + box.width * .5f, box.y + box.height - 1}, false, WHITE, box.height / 25);
}

// The numbers of a weapon, as bars: what each bullet is like.
void Coliseum::WeaponNumbers(int id, float x, float y, float w, int columns) {
    const WeaponDef& d = Weapon(id); const Color rc = RarityColor(d.rarity);
    const float rate = d.burst / std::max(.02f, d.cooldown), range = WeaponRange(d);
    struct Row { const char* name; std::string value; float part; };
    const Row rows[] = {{"Daño", d.pellets > 1 ? TextFormat("%.0f x %d", d.damage, d.pellets) : TextFormat("%.0f", d.damage), d.damage * d.pellets / 110}, {"Cadencia", TextFormat("%.1f /s", rate), rate / 16},
        {"Velocidad", d.flags & WF_Beam ? "al instante" : TextFormat("%.0f", d.speed), d.flags & WF_Beam ? 1 : d.speed / 1300}, {"Alcance", TextFormat("%.0f", range), range / 1300}, {"Tamaño", TextFormat("%.1f", d.radius), d.radius / 10},
        {"Cargador", TextFormat("%d", d.mag), d.mag / 90.0f}, {"Recarga", TextFormat("%.1f s", d.reload), d.reload / 3.5f}, {"Daño por segundo", TextFormat("%.0f", WeaponDps(d)), WeaponDps(d) / 170}};
    const float cw = (w - (columns - 1) * 14) / columns;
    for (int k = 0; k < static_cast<int>(std::size(rows)); ++k) {
        const float cx = x + (k % columns) * (cw + 14), cy = y + (k / columns) * 19;
        Text(rows[k].name, cx, cy, 10, ink::Dim); Text(rows[k].value.c_str(), cx + cw, cy, 10, WHITE, Align::Right); Bar({cx, cy + 12, cw, 3}, std::clamp(rows[k].part, .02f, 1.0f), rc);
    }
}

void Coliseum::ArsenalPage() {
    Header("ARSENAL", Page::Home);
    const std::string tabs[] = {std::to_string(kWeaponCount) + " armas", std::to_string(P_COUNT) + " poderes", std::to_string(I_COUNT - 1) + " extras", std::to_string(K_COUNT - K_Brute) + " jefes", std::to_string(static_cast<int>(HazardKind::Count) - 1) + " eventos", std::to_string(C_COUNT) + " combos"};
    for (int i = 0; i < 6; ++i) if (ui_.Button(80 + i, {22 + i * 100.0f, 48, 96, 20}, tabs[i].c_str(), Look::Tab, tab_ == i)) tab_ = i;
    static int picked[6] = {0, 0, 1, K_Colossus, 1, 0};
    const Ware ware = static_cast<Ware>(tab_); Shelf& shelf = shelves_[static_cast<size_t>(tab_)]; int& now = picked[tab_];
    const Rectangle side{446, 76, 172, 272}, list{22, 76, 104, 272}; Rectangle grid{134, 76, 306, 254};
    if (ware != Ware::Combos) Sections(list, ware, shelf);
    if (ware == Ware::Perks) { SortTabs(90, 134, 334); grid.height = 238; }
    const auto ids = Stock(ware, shelf.section); int over = -1;
    if (ware == Ware::Events) {
        Drawers(grid, ids, shelf, {153, 24}, [&](int id, Rectangle c, bool on) {
            const HazardKind k = static_cast<HazardKind>(id); const Color gc = kGroupColors[static_cast<int>(HazardGroupOf(k))]; const bool sel = id == now;
            DrawRectangleRec(c, Mix(ink::Night, gc, on || sel ? .4f : .16f)); DrawRectangleRec({c.x, c.y, 2, c.height}, gc); Text(HazardName(k), c.x + 8, c.y + 6, 10, on || sel ? WHITE : ink::Text);
        }, &over);
    } else if (ware == Ware::Combos) {
        Drawers({22, 76, 596, 256}, ids, shelf, {298, 32}, [&](int c, Rectangle r, bool on) {
            const ComboDef& k = ComboInfo(c); DrawRectangleRec(r, on ? Color{96, 40, 92, 255} : Alpha(ink::Panel, .95f)); DrawRectangleRec({r.x, r.y, 2, r.height}, {255, 120, 220, 255});
            float x = r.x + 8; for (const auto& [perk, need] : {std::pair<int, int>{k.a, k.needA}, {k.b, k.needB}}) { art_.DrawPerkIcon(perk, {x, r.y + 6}, 1.5f, WHITE, RarityColor(PerkInfo(perk).rarity)); if (need > 1) OutlinedText(TextFormat("x%d", need), x + 20, r.y + 17, 10, ink::Gold, Align::Right); x += 26; }
            Text(k.name, r.x + 64, r.y + 4, 10, {255, 170, 236, 255});
            if (on) Text((std::string(PerkInfo(k.a).name) + " + " + PerkInfo(k.b).name).c_str(), r.x + 64, r.y + 16, 10, WHITE);
            else { BeginScissorMode(static_cast<int>(r.x) + 64, static_cast<int>(r.y), 228, 28); Text(k.effect, r.x + 64, r.y + 16, 10, ink::Dim); EndScissorMode(); }
        }, &over);
        return;
    } else Drawers(grid, ids, shelf, ware == Ware::Weapons ? Vector2{61, 34} : ware == Ware::Perks ? Vector2{34, 34} : Vector2{51, 51}, [&](int id, Rectangle c, bool on) { Drawer(ware, id, c, on, id == now); }, &over);
    if (over >= 0 && over != now) { now = over; sfx_.Play(Snd::Hover); }
    Panel(side); const float x = side.x + 10, mid = side.x + 86, w = 152;
    if (ware == Ware::Weapons) {
        const WeaponDef& d = Weapon(now); const Color rc = RarityColor(d.rarity);
        DrawRectangleRec({side.x + 8, side.y + 8, 156, 50}, Mix(ink::Night, rc, .16f)); art_.DrawWeaponIcon(now, {side.x + 22, side.y + 10, 128, 46});
        Text(d.name, x, side.y + 63, 10, WHITE); Text(TextFormat("%s · %s", RarityName(d.rarity), WeaponClassName(d.cls)), x, side.y + 76, 10, rc);
        Wrapped(d.blurb, {x, side.y + 90, w, 24}, 10, ink::Dim); WeaponNumbers(now, x, side.y + 116, w, 1);
    } else if (ware == Ware::Perks) {
        const PerkDef& p = PerkInfo(now); const Color rc = RarityColor(p.rarity);
        art_.DrawPerkIcon(now, {side.x + 62, side.y + 12}, 4, WHITE, PerkGroupColor(p.group));
        Text(p.name, mid, side.y + 70, 10, WHITE, Align::Center); Text(TextFormat("%s · %s", RarityName(p.rarity), PerkGroupName(p.group)), mid, side.y + 84, 10, rc, Align::Center);
        const float used = Wrapped(p.effect, {side.x + 12, side.y + 104, 148, 40}, 10, {226, 220, 244, 255}, Align::Center);
        Text(p.maxStacks > 1 ? TextFormat("Se acumula hasta %d", p.maxStacks) : "No se acumula", mid, side.y + 110 + used, 10, ink::Dim, Align::Center);
        float y = side.y + 132 + used; bool any = false;
        for (int c = 0; c < C_COUNT && y < side.y + 250; ++c) {
            const ComboDef& k = ComboInfo(c); if (k.a != now && k.b != now) continue;
            if (!any) { Text("Hace combo con", side.x + 12, y, 10, ink::Gold); y += 15; any = true; }
            const int other = k.a == now ? k.b : k.a; art_.DrawPerkIcon(other, {side.x + 12, y}, 1, WHITE, RarityColor(PerkInfo(other).rarity)); Text(PerkInfo(other).name, side.x + 30, y + 1, 10, WHITE); Text(k.name, side.x + 30, y + 13, 10, {255, 150, 230, 255}); y += 28;
        }
    } else if (ware == Ware::Items) {
        const ItemDef& d = ItemInfo(now); const Color rc = RarityColor(d.rarity); art_.DrawItem(now, {side.x + 53, side.y + 18}, 6);
        Text(d.name, mid, side.y + 96, 10, WHITE, Align::Center); Text(TextFormat("%s · %s", RarityName(d.rarity), ItemGroupName(d.group)), mid, side.y + 110, 10, rc, Align::Center);
        Wrapped(d.effect, {side.x + 12, side.y + 132, 148, 60}, 10, {226, 220, 244, 255}, Align::Center);
        Wrapped(touch_ ? "Llevas hasta 3 distintos. Toca su botón para usarlo." : "Llevas hasta 3 distintos. Se usan con Z, X y C.", {side.x + 12, side.y + 224, 148, 40}, 10, ink::Dim, Align::Center);
    } else if (ware == Ware::Bosses) {
        const CreatureDef& c = Creature(now); const Color rc = RarityColor(c.reward);
        DrawRectangleRec({side.x + 8, side.y + 8, 156, 104}, Mix(ink::Night, rc, .16f)); Portrait(now, {side.x + 12, side.y + 12, 148, 96});
        Text(c.name, mid, side.y + 120, 10, WHITE, Align::Center); Text(IsGiant(now) ? "Jefe de evento" : IsBoss(now) ? "Jefe" : "Guardia de la arena", mid, side.y + 134, 10, rc, Align::Center);
        const float used = Wrapped(c.hint, {side.x + 12, side.y + 152, 148, 60}, 10, {226, 220, 244, 255}, Align::Center);
        Text(TextFormat("Vida: %.0f", c.hp), mid, side.y + 160 + used, 10, ink::Bad, Align::Center);
        Wrapped(IsGiant(now) ? "Al caer eliges un poder épico o legendario." : IsBoss(now) ? "Al caer eliges un poder entre tres." : "Suelta munición y curación.", {side.x + 12, side.y + 228, 148, 36}, 10, ink::Gold, Align::Center);
    } else {
        const HazardKind k = static_cast<HazardKind>(now); const int g = static_cast<int>(HazardGroupOf(k));
        BeginBlendMode(BLEND_ADDITIVE); art_.DrawGlow({mid, side.y + 60}, 54, Alpha(kGroupColors[g], .5f)); EndBlendMode();
        Title(HazardName(k), mid, side.y + 50, TextWidth(HazardName(k), 20) > 150 ? 10 : 20, Align::Center, WHITE, kGroupColors[g]);
        Text(HazardGroupName(static_cast<HazardGroup>(g)), mid, side.y + 110, 10, kGroupColors[g], Align::Center);
        Wrapped(HazardHint(k), {side.x + 12, side.y + 132, 148, 60}, 10, {226, 220, 244, 255}, Align::Center);
        std::string home; for (int a = 0; a < kBigArenas && home.empty(); ++a) if (MapEvent(arenas_[static_cast<size_t>(a)].theme) == k) home = arenas_[static_cast<size_t>(a)].map.name;
        Wrapped(home.empty() ? "Los eventos salen al azar en el modo Chaos y los locutores avisan antes." : ("Solo pasa en " + home + ".").c_str(), {side.x + 12, side.y + 216, 148, 48}, 10, ink::Dim, Align::Center);
    }
}
}  // namespace ac::app
