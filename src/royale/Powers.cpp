// What powers and extras do during a match, and what comes out of a chest.
#include "royale/Match.h"

#include "core/Config.h"
#include "raymath.h"
#include "world/Collision.h"

#include <algorithm>
#include <cmath>

namespace ac::royale {
namespace {
constexpr float kTile = static_cast<float>(cfg::TILE);
Vector2 Direction(Vector2 v) { return Vector2LengthSqr(v) < .0001f ? Vector2{1, 0} : Vector2Normalize(v); }
}  // namespace

void Match::Heal(int slot, float amount) {
    Fighter& f = fighters[slot];
    if (f.alive) f.hp = std::min(f.stats.maxHp, f.hp + amount * f.stats.healing);
}

void Match::React(int slot, When when, Vector2 at, int other, float amount) {
    Fighter& f = fighters[slot];
    if (f.kind || !f.active) return;
    (void)amount;
    for (int i = 0; i < kReactions; ++i) {
        const Reaction& r = kReactionTable[static_cast<size_t>(i)];
        const int stacks = f.perks[r.perk];
        if (r.when != when || !stacks) continue;
        if (when == When::Shot) { if (f.shotCount % std::max(2, static_cast<int>(r.every))) continue; }
        else if (f.clocks[static_cast<size_t>(i)] > 0 || (r.every < 1 && !rng.Chance(r.every * (1 + .5f * (stacks - 1))))) continue;
        f.clocks[static_cast<size_t>(i)] = r.rest;
        Do(slot, r.act, r.power * (1 + .6f * (stacks - 1)), at, other, stacks);
        if (!f.alive || over) return;
    }
}

void Match::Do(int slot, Act act, float power, Vector2 at, int other, int stacks) {
    Fighter& f = fighters[slot];
    const Vector2 c = f.Center();
    auto around = [&](float radius, auto&& each) {
        for (int i = 0; i < kMaxFighters; ++i)
            if (fighters[i].active && fighters[i].alive && Foes(slot, i) && Vector2Distance(fighters[i].Heart(), c) < radius + 5 * fighters[i].scale) each(i);
    };
    auto scaled = [&](int weapon) { return power / Weapon(weapon).damage; };
    switch (act) {
        case Act::Ring: for (int i = 0; i < 8; ++i) SpawnShot(slot, W_Shard, c, Vector2Rotate({0, -1}, i * PI / 4 + time), scaled(W_Shard), true, true); break;
        case Act::Missile: {  // straight, never after anybody: to the one who shot, to the closest or where it is aimed
            const int t = other >= 0 ? other : stacks < 0 ? NearestEnemy(c, slot, 260, true) : -1;
            SpawnShot(slot, W_Missile, {c.x, c.y - 4}, Direction(Vector2Subtract(t >= 0 ? fighters[t].Heart() : f.aim, {c.x, c.y - 4})), scaled(W_Missile), true, true);
            break;
        }
        case Act::Back: if (f.WeaponId() >= 0) SpawnShot(slot, f.WeaponId(), c, Direction(Vector2Subtract(c, f.aim)), .8f * power, false, true); break;
        case Act::Blast: Explode(at, 44 + 6.0f * stacks, power, slot, 200, -1); break;
        case Act::Burn: around(power, [&](int i) { if (fighters[i].burn < 1.5f) { ApplyElement(i, Element::Fire, slot, 0); Hurt(i, 4, slot, c, 0, -1); } }); break;
        case Act::Freeze: {
            const float reach = power * (f.stats.Has(C_Avalanche) ? 1.6f : 1.0f); bool any = false;
            around(reach, [&](int i) { ApplyElement(i, Element::Ice, slot, 0); any = true; });
            if (any) Emit(EventType::Spikes, slot, 1, c, {}, reach);
            break;
        }
        case Act::Bolt: {
            Mask done; done.set(static_cast<size_t>(slot));
            Vector2 from{c.x, c.y - 20};
            for (int k = 0; k < stacks; ++k) {
                const int t = NearestEnemy(c, slot, 260, false, done);
                if (t < 0) break;
                done.set(static_cast<size_t>(t));
                const Vector2 to = fighters[t].Heart();
                Emit(EventType::Chain, slot, t, {to.x + rng.Signed() * 20, to.y - 90}, to);
                Hurt(t, power * f.stats.elementPower, slot, from, 40, -1);
                fighters[t].shocked = .3f;
            }
            break;
        }
        case Act::Embers: {
            const int n = static_cast<int>(3 + stacks * 2) * (f.stats.Has(C_Volcano) ? 2 : 1);
            for (int i = 0; i < n; ++i) SpawnShot(slot, W_Ember, {at.x, at.y - 4}, Vector2Rotate({0, -1}, rng.Signed() * 1.6f), 4 + rng.Unit() * 2, true, true);
            break;
        }
        case Act::Toxic: for (int i = 0; i < 2 + stacks; ++i) SpawnShot(slot, W_Toxic, {c.x, c.y}, Vector2Rotate({0, -1}, rng.Signed() * 1.4f), 1, true, true); break;
        case Act::Meteor: {
            const int t = NearestEnemy(c, slot, 320, false);
            if (t < 0) break;
            const Vector2 to = fighters[t].Heart();
            SpawnShot(slot, W_Meteor, {to.x - 60, to.y - 190}, Direction({60, 190}), power, true, true, WF_Ghost);
            break;
        }
        case Act::Heal: Heal(slot, power); break;
        case Act::HealPart: Heal(slot, power * f.stats.maxHp); break;
        case Act::Shield: f.shield = std::min(f.stats.shieldMax, f.shield + power); if (f.shield > 0) f.shieldBroken = 0; break;
        case Act::Untouchable: f.invulnerable = std::max(f.invulnerable, power); Emit(EventType::Revive, slot, 1, c); break;
        case Act::Speed: f.adrenaline = std::max(f.adrenaline, power); break;
        case Act::Rage: f.rage = std::max(f.rage, power); break;
        case Act::Ammo: if (const int w = f.WeaponId(); w >= 0) { const int mag = MagSize(f, w); f.ammo[f.hand] = static_cast<int16_t>(std::min(mag, f.ammo[f.hand] + std::max(1, static_cast<int>(mag * power)))); if (f.reloadTime > 0 && power >= 1) f.reloadTime = 0; } break;
        case Act::Reserve: AddReserve(slot, power); break;
        case Act::Mine: SpawnShot(slot, W_Mine, c, {0, 1}, 1 + .3f * (stacks - 1), false, true); break;
        case Act::Dashes: f.body.dashes = f.stats.dashCharges; if (f.human) Emit(EventType::Impulse, slot, 2, c, {}); break;
        case Act::Item: GiveItem(slot, RollItem(0)); break;
        case Act::Orbit: for (int i = 0; i < 2 + stacks; ++i) SpawnShot(slot, W_Shard, c, Vector2Rotate({1, 0}, i * 2.1f), 1.1f, false, true, WF_Orbit); break;
        case Act::FreezeThem: if (other >= 0) ApplyElement(other, Element::Ice, slot, 0); break;
        case Act::BurnThem: if (other >= 0) ApplyElement(other, Element::Fire, slot, 0); break;
    }
}

void Match::StepPowers(int slot, float dt) {
    Fighter& f = fighters[slot];
    if (f.kind) return;
    for (float* t : {&f.rage, &f.view, &f.itemLock, &f.supportDrones, &f.sevenT}) *t = std::max(0.0f, *t - dt);
    const float missing = 1 - f.hp / f.stats.maxHp;
    if (f.stats.lowRegen > 0 && missing > .65f) Heal(slot, f.stats.lowRegen * dt);
    if (f.stats.quietRegen > 0 && f.shieldQuiet > 4) Heal(slot, f.stats.quietRegen * dt);
    const bool low = missing > .7f;
    if (low && !f.lowSeen) React(slot, When::LowHp, f.Center());
    f.lowSeen = low;
    if (f.stats.Has(C_Arsenal) && (f.goingT -= dt) <= 0) { f.goingT = 20; GiveItem(slot, RollItem(0)); }
    for (int i = 0; i < kReactions; ++i) {
        float& clock = f.clocks[static_cast<size_t>(i)];
        const Reaction& r = kReactionTable[static_cast<size_t>(i)];
        if (clock > 0) clock -= dt * (r.when == When::Timer && f.stats.Has(C_PerfectStorm) && (r.perk == P_Storm || r.perk == P_Meteor) ? 2.0f : 1.0f);
        if (r.when != When::Timer || clock > 0 || !f.perks[r.perk]) continue;
        clock = r.every;
        const int stacks = f.perks[r.perk];
        // Only when there is somebody around to notice.
        const bool aimed = r.act == Act::Missile || r.act == Act::Orbit || r.act == Act::Mine;
        if (aimed && NearestEnemy(f.Center(), slot, 260, false) < 0) { clock = .5f; continue; }
        Do(slot, r.act, r.act == Act::Burn || r.act == Act::Freeze ? r.power + 20 * (stacks - 1) : r.power * (1 + .6f * (stacks - 1)), f.Center(), -1, r.act == Act::Missile ? -1 : stacks);
        if (!f.alive) return;
    }
}

float Match::Scaled(int attacker, int victim, float damage, Vector2 from) const {
    const Fighter &a = fighters[attacker], &v = fighters[victim];
    const Stats& s = a.stats;
    if (a.kind) return damage;
    const float far = Vector2Distance(from, v.Center());
    float k = 1;
    if (s.farDamage > 0) k += s.farDamage * std::clamp((far - 90) / 130, 0.0f, 1.0f);
    if (s.nearDamage > 0) k += s.nearDamage * std::clamp((130 - far) / 50, 0.0f, 1.0f);
    if (s.airDamage > 0 && !a.body.onGround) k += s.airDamage;
    const float moving = std::fabs(a.body.vel.x);
    if (moving < 12 && a.body.onGround) k += s.stillDamage;
    if (moving > 90) k += s.runDamage;
    if (v.hp < v.stats.maxHp * .35f) k += s.execute;
    if (v.kind) k += s.bossDamage;
    if (v.burn > 0 || v.poison > 0 || v.frozen > 0 || v.shocked > 0) k += s.opportunist;
    if (s.fullShield > 0 && a.shield >= s.shieldMax - 1) k += s.fullShield;
    if (s.muscle > 0) k += s.muscle * std::max(0.0f, s.maxHp - 100);
    k += s.streak * std::min(10, a.streakKills);
    if (a.rage > 0) k += .25f * std::max<int>(1, a.perks[P_HurtRage]);
    if (s.lastStand > 0 && InPlay() <= 10) k += s.lastStand;
    if (During(HazardKind::DoubleDamage)) k *= 2;
    if (During(HazardKind::Mutation) && !a.kind) k *= a.scale > 1 ? 1.5f : .85f;
    return damage * k;
}

void Match::Teleport(int slot, Vector2 at) {
    Fighter& f = fighters[slot];
    // The closest spot around where a body fits.
    for (int ring = 0; ring < 5; ++ring) for (int k = 0; k < (ring ? 8 : 1); ++k) {
        const Vector2 p = Vector2Add(at, Vector2Rotate({0, -ring * 8.0f}, k * PI / 4));
        const Rectangle box{p.x - 6, p.y - 9, 12, 18};
        bool free = p.x > 24 && p.y > 24 && p.x < world::MapWidth(map) * kTile - 24 && p.y < world::MapHeight(map) * kTile - 24;
        for (float x : {box.x, p.x, box.x + box.width}) for (float y : {box.y, p.y, box.y + box.height}) free = free && !world::IsSolid(map, static_cast<int>(x / kTile), static_cast<int>(y / kTile));
        if (!free) continue;
        Emit(EventType::Attack, slot, S_Blink, f.Center(), p);
        f.body.pos = {p.x - kBodySize.x * .5f, p.y - kBodySize.y * .5f}; f.body.vel = {f.body.vel.x * .3f, -40};
        ++f.epoch; f.leash = kLeash;
        return;
    }
}

// ---- Extras ----

int Match::RollItem(int quality) {
    float weights[I_COUNT] = {}, total = 0;
    constexpr float base[] = {34, 22, 9, 3, 1};
    for (int i = 1; i < I_COUNT; ++i) { const int r = static_cast<int>(ItemInfo(i).rarity); weights[i] = base[r] * (1 + .4f * r * quality) * (i == I_Bandage ? 2.6f : 1.0f); total += weights[i]; }
    float roll = rng.Unit() * total; int i = 1;
    while (i < I_COUNT - 1 && roll >= weights[i]) roll -= weights[i++];
    return i;
}

void Match::GiveItem(int slot, int item, int count) {
    Fighter& f = fighters[slot];
    if (item <= 0 || item >= I_COUNT || f.kind) return;
    int at = -1;
    for (int k = 0; k < kPockets; ++k) if (f.items[k] == item) at = k;
    for (int k = 0; k < kPockets && at < 0; ++k) if (!f.items[k] || !f.itemCount[k]) at = k;
    if (at < 0) { DropItem(f.Center(), item); return; }
    f.items[at] = static_cast<uint8_t>(item);
    f.itemCount[at] = static_cast<uint8_t>(std::min(f.stats.pocket, f.itemCount[at] + count));
}

void Match::SetItem(int slot, int pocket, int item, int count) {
    Fighter& f = fighters[slot];
    if (pocket < 0 || pocket >= kPockets || item < 0 || item >= I_COUNT) return;
    f.items[pocket] = static_cast<uint8_t>(item); f.itemCount[pocket] = static_cast<uint8_t>(item ? std::max(1, count) : 0);
}

void Match::DropItem(Vector2 at, int item) {
    if (drops.size() >= 120) drops.erase(drops.begin());
    drops.push_back({nextId_++, Drop::OfItem(item), 0, 0, at, {rng.Signed() * 60, -140}, 0});
}

void Match::UseItem(int slot, int pocket) {
    Fighter& f = fighters[slot];
    if (pocket < 0 || pocket >= kPockets || f.itemLock > 0 || !f.alive) return;
    const int item = f.items[pocket];
    if (!item || !f.itemCount[pocket]) return;
    const Vector2 c = f.Center(), dir = Direction(Vector2Subtract(f.aim, c));
    const float power = f.stats.itemPower;
    if ((item == I_Bandage || item == I_Medkit) && f.hp >= f.stats.maxHp - 1) return;  // not wasted by mistake
    if (item == I_Battery && f.shield >= f.stats.shieldMax - 1) return;
    f.itemLock = item == I_Hook ? .9f : .45f;
    const bool endless = (Crossfire() && item == I_Hook) || (endlessAmmo && slot == 0);
    if (!endless && --f.itemCount[pocket] == 0) f.items[pocket] = I_None;
    Emit(EventType::UseItem, slot, item, c);
    const ItemDef& info = ItemInfo(item);
    if (info.shot >= 0) {
        const bool lob = Weapon(info.shot).gravity > 0;
        const Vector2 throwDir = lob ? Direction({dir.x, dir.y - .22f}) : dir;
        SpawnShot(slot, info.shot, Vector2Add(c, Vector2Scale(dir, 8)), throwDir, power / std::max(.1f, f.stats.damage), false, true);
        return;
    }
    switch (item) {
        case I_Bandage: Heal(slot, 60 * power); break;
        case I_Medkit: Heal(slot, 150 * power); f.burn = f.poison = f.frozen = 0; f.poisonStacks = 0; break;
        case I_Battery: f.shield = f.stats.shieldMax; f.shieldBroken = 0; break;
        case I_Spring: Push(slot, {f.body.facing * 60.0f, -620 - f.body.vel.y}); break;
        case I_Adrenaline: f.adrenaline = std::max(f.adrenaline, 8 * power); break;
        case I_Bubble: f.invulnerable = std::max(f.invulnerable, 3 * power); break;
        case I_Drones: f.supportDrones = 15 * power; break;
        case I_Scope: f.view = 20 * power; break;
        case I_Flare:
            for (int k = 0; k < 6; ++k) {
                const Vector2 at{f.aim.x + (k - 2.5f) * 34 + rng.Signed() * 12, f.aim.y};
                SpawnShot(slot, W_Meteor, {at.x - 70, at.y - 230 - k * 60.0f}, Direction({70, 230}), power, true, true, WF_Ghost);
            }
            break;
        default: break;
    }
}

// ---- Chests ----

void Match::RollChest(Chest& chest) {
    constexpr float odds[5][5] = {{62, 30, 7, 1, 0}, {40, 40, 16, 4, 0}, {16, 42, 32, 9, 1}, {0, 24, 46, 26, 4}, {0, 0, 36, 48, 16}};
    float roll = rng.Unit() * 100; int rarity = 0;
    const float* row = odds[static_cast<int>(chest.rarity)];
    while (rarity < 4 && roll >= row[rarity]) roll -= row[rarity++];
    std::array<uint8_t, P_COUNT> options; int n = 0;
    for (int p = 0; p < P_COUNT; ++p) if (static_cast<int>(PerkInfo(p).rarity) == rarity) options[static_cast<size_t>(n++)] = static_cast<uint8_t>(p);
    chest.perk = options[static_cast<size_t>(rng.Range(0, n - 1))];
}

void Match::CloseChests() {
    for (Chest& c : chests) { if (c.open) { c.open = false; c.openTime = 0; } RollChest(c); }
}

void Match::OpenChest(int slot, int index) {
    Chest& chest = chests[static_cast<size_t>(index)];
    Fighter& f = fighters[slot];
    const Vector2 at{chest.pos.x, chest.pos.y - 6};
    chest.open = true; chest.openTime = 0;
    Emit(EventType::ChestOpen, slot, index, chest.pos, {}, 0, static_cast<int>(chest.rarity));
    const int quality = static_cast<int>(chest.rarity) / 2;
    const int weapon = RollWeapon(chest.rarity, f.stats.luck);
    DropWeapon(at, weapon, Weapon(weapon).mag);
    if (rng.Chance(.6f)) DropAmmo(at);
    if (rng.Chance(.3f)) drops.push_back({nextId_++, -1, 0, 0, at, {rng.Signed() * 70, -150}, 0});
    if (f.stats.chestItem || rng.Chance(.45f + .12f * quality)) DropItem(at, RollItem(quality));
    // One power, the one everybody could see. No choosing.
    int perk = chest.perk;
    if (perk >= P_COUNT || f.perks[static_cast<size_t>(perk)] >= PerkInfo(perk).maxStacks) perk = RollPerk(slot, quality);
    if (perk < P_COUNT) GivePerk(slot, static_cast<Perk>(perk));
    if (rng.Chance(f.stats.chestPerk) || chest.rarity == Rarity::Legendary) { const int extra = RollPerk(slot, quality + 1); if (extra < P_COUNT) GivePerk(slot, static_cast<Perk>(extra)); }
    if (f.stats.looter) { Heal(slot, 25); f.shield = f.stats.shieldMax; f.shieldBroken = 0; }
}

int Match::RollPerk(int slot, int quality, Rarity least, const bool* used) {
    const Fighter& f = fighters[slot];
    float weights[P_COUNT]; float total = 0;
    for (int p = 0; p < P_COUNT; ++p) {
        weights[p] = 0;
        if ((used && used[p]) || PerkInfo(p).rarity < least || f.perks[static_cast<size_t>(p)] >= PerkInfo(p).maxStacks) continue;
        constexpr float base[] = {40, 26, 13, 6, 3};
        const int r = static_cast<int>(PerkInfo(p).rarity);
        float w = base[r] * (1 + .28f * r * (quality + f.stats.luck));
        // Favour what completes a combo: synergies are the point of the mode.
        for (int c = 0; c < C_COUNT; ++c) {
            const ComboDef& combo = ComboInfo(c);
            if (f.stats.Has(static_cast<Combo>(c))) continue;
            if ((combo.a == p && f.perks[combo.b] >= combo.needB) || (combo.b == p && f.perks[combo.a] >= combo.needA)) { w *= 9; break; }
        }
        weights[p] = w; total += w;
    }
    if (total <= 0) return P_COUNT;
    float roll = rng.Unit() * total; int p = 0;
    while (p < P_COUNT - 1 && (weights[p] <= 0 || roll >= weights[p])) roll -= weights[p++];
    while (weights[p] <= 0) --p;
    return p;
}

void Match::MakeOffer(int slot, int quality, Rarity least) {
    Fighter& f = fighters[slot];
    if (f.offers.size() >= 6 || f.kind) return;
    Offer offer; bool used[P_COUNT] = {}; int found = 0;
    while (found < 3) {
        int p = RollPerk(slot, quality, least, used);
        if (p >= P_COUNT && least > Rarity::Common) p = RollPerk(slot, quality, Rarity::Common, used);
        if (p >= P_COUNT) break;
        used[p] = true; offer.perks[static_cast<size_t>(found++)] = static_cast<uint8_t>(p);
    }
    if (!found) return;
    while (found < 3) offer.perks[static_cast<size_t>(found++)] = P_COUNT;  // nothing left to improve
    f.offers.push_back(offer);
}

}  // namespace ac::royale
