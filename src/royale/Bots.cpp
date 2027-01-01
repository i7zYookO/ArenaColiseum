#include "royale/Match.h"

#include "core/Config.h"
#include "raymath.h"
#include "world/Collision.h"

#include <algorithm>
#include <cmath>

namespace ac::royale {

void BotBrain::Reset() { states_ = {}; known_.clear(); for (size_t i = 0; i < states_.size(); ++i) { states_[i].look = static_cast<float>(i % 7) * .02f; states_[i].replan = static_cast<float>(i % 24) * .02f; states_[i].lootAfter = -1; } }

std::shared_ptr<const BotBrain::Route> BotBrain::RouteFor(const Match& m, int goal) {
    known_.erase(std::remove_if(known_.begin(), known_.end(), [&](const Known& k) { return m.time - k.time > 2; }), known_.end());
    for (const Known& k : known_) if (k.goal == goal) return k.route;
    auto route = std::make_shared<Route>();
    m.nav.RouteTo(goal, *route);
    known_.push_back({goal, m.time, route});
    return route;
}

void BotBrain::Replan() { known_.clear(); for (size_t i = 0; i < states_.size(); ++i) { State& s = states_[i]; s.route.reset(); s.goalNode = s.fromNode = s.toNode = -1; s.replan = static_cast<float>(i) * .02f; } }

namespace {
// How long to hold the key so that the jump arrives just above its floor, and
// far enough: a higher one ends on some other platform.
float HoldFor(float rise, float away) {
    constexpr float v = 412, g = 740, cut = 2.3f, fall = 1.3f, run = 158;
    if (rise < 0 && std::sqrt(-2 * rise / (g * fall)) * 135 >= away) return 0;  // walking off the edge is enough
    for (float t = .02f; t < .56f; t += .03f) {
        const float left = v - g * t, peak = v * t - .5f * g * t * t + left * left / (2 * g * cut);
        if (peak < rise + 9) continue;
        if ((t + left / (g * cut) + std::sqrt(2 * (peak - rise) / (g * fall))) * run >= away) return t;
    }
    return .6f;
}
}  // namespace

void FollowLink(const world::Map& map, const NavGraph& nav, const Body& body, int from, int to, NavGraph::Move move, float& jumpRelease, FighterInput& in) {
    const Vector2 c = body.Center();
    const auto cell = nav.Cell(to), start = nav.Cell(from);
    const Vector2 dest{cell.x * 16.0f + 8, cell.y * 16.0f + 8};
    const float dx = dest.x - c.x;
    if (std::fabs(dx) > 2.5f) in.move = dx > 0 ? 1.0f : -1.0f;
    const bool higher = dest.y < c.y - 6;
    if (move == NavGraph::Move::Drop) { in.down = body.onGround && std::fabs(c.x - (start.x * 16.0f + 8)) < 5; in.move = 0; if (!in.down && body.onGround) in.move = start.x * 16.0f + 8 > c.x ? 1.0f : -1.0f; }
    else if (move == NavGraph::Move::Climb) { in.jump = higher; in.down = !higher; }
    else if (move == NavGraph::Move::Jump) {
        // When something solid covers the way, it goes straight up first and then across.
        bool covered = false;
        if (higher && cell.x != start.x) for (int y = cell.y + 1; y <= start.y && !covered; ++y) covered = world::IsSolid(map, cell.x, y) || world::IsSolid(map, start.x + (cell.x > start.x ? 1 : -1), y);
        const float column = start.x * 16.0f + 8 - c.x;
        if (covered && c.y > dest.y + 3) {
            in.move = std::fabs(column) > 2 ? std::clamp(column * .12f, -1.0f, 1.0f) : 0.0f;
            if (body.onGround && std::fabs(column) > 4) { in.move = column > 0 ? 1.0f : -1.0f; jumpRelease = 0; return; }
        }
        if (body.onGround) jumpRelease = covered ? HoldFor(c.y - dest.y + 10, std::fabs(dx) + 28) : HoldFor(c.y - dest.y, std::fabs(dx) + 12);
        in.jump = jumpRelease > 0 && !(body.onGround && body.jumpHeld);

        if (!body.onGround && body.vel.y > 0 && higher && body.airJumps > 0) in.jump = !body.jumpHeld;
        if (body.vel.y >= 0 && world::IsLadder(map, cell.x, cell.y) && std::fabs(dx) < 9 && std::fabs(dest.y - c.y) < 26) in.jump = true;  // hold on to the ladder
    } else if (move == NavGraph::Move::Pad) {
        if (body.onGround || c.y > dest.y + 24) in.move *= .35f;

    }
}

FighterInput BotBrain::Think(Match& m, int slot, float dt) {
    // duty: part of the time that they remember to pull the trigger.
    struct Skill { float aimError, react, range, shieldChance, duty, lootAfter; };
    constexpr Skill skills[] = {{.52f, 1.5f, 165, .01f, .3f, 32}, {.40f, 1.15f, 190, .02f, .42f, 26}, {.22f, .62f, 235, .12f, .72f, 18}, {.115f, .36f, 280, .25f, 1, 12}, {.062f, .2f, 330, .42f, 1, 7}};
    // In a ranked match not everybody is equally good.
    const float level = std::clamp(m.config.level < 0 ? BotLevel(m.config.skill) : m.config.level + static_cast<float>(slot * 37 % 11 - 5) * .022f, 0.0f, 1.0f) * 4;
    const int step = std::min(3, static_cast<int>(level)); const float part = level - step;
    const Skill &low = skills[step], &high = skills[step + 1];
    const Skill skill{Lerp(low.aimError, high.aimError, part), Lerp(low.react, high.react, part), Lerp(low.range, high.range, part), Lerp(low.shieldChance, high.shieldChance, part), Lerp(low.duty, high.duty, part), Lerp(low.lootAfter, high.lootAfter, part)};
    State& s = states_[slot];
    Fighter& f = m.fighters[slot];
    FighterInput& in = s.in;
    const Vector2 c = f.Center();
    in.move = 0; in.jump = in.down = in.dash = in.fire = false;
    if (f.kind && (f.windup > 0 || (f.going != 255 && f.going != S_Guard && f.going != S_Storm))) return in;
    if (s.lootAfter < 0) s.lootAfter = skill.lootAfter * (.35f + m.rng.Unit());  // nobody has a good weapon at the first second
    const bool chaos = IsChaos(m.config.mode) || m.config.mode == GameMode::Test;
    s.calmT -= dt; s.holdT -= dt; s.keepT -= dt; s.stepT += dt;
    // Up and down several times without going anywhere: leave this place, whatever the reason was.
    if (!f.kind) {
        if (s.watchT <= 0) { s.watchT = 5; s.x0 = s.x1 = c.x; s.turnY = c.y; s.turns = s.way = 0; }
        s.watchT -= dt; s.x0 = std::min(s.x0, c.x); s.x1 = std::max(s.x1, c.x);
        if (std::fabs(c.y - s.turnY) > 30) { const int way = c.y > s.turnY ? 1 : -1; if (way != s.way) { ++s.turns; s.way = way; } s.turnY = c.y; }
        else if (s.way * (c.y - s.turnY) > 0) s.turnY = c.y;
        if (s.turns >= 3 && s.x1 - s.x0 < 90 && s.calmT <= 0) {
            const auto& area = m.nav.MainArea(); float best = 1e9f;
            for (int t = 0; t < 12 && !area.empty(); ++t) {  // somewhere else, to one side and about as high
                const auto cell = m.nav.Cell(area[m.rng.Range(0, static_cast<int>(area.size()) - 1)]); const Vector2 p{cell.x * 16.0f + 8, cell.y * 16.0f + 8};
                const float side = std::fabs(p.x - c.x), score = std::fabs(side - 420) + std::fabs(p.y - c.y) * .8f + (Vector2Distance(p, m.zone.center) > m.zone.radius * .8f && IsChaos(m.config.mode) ? 2000.0f : 0.0f);
                if (score < best) { best = score; s.roam = p; }
            }
            s.calmT = 4 + m.rng.Unit() * 3; s.roamT = 9; s.replan = 0; s.watchT = 0; s.fromNode = s.toNode = -1; s.stepWay = 0;
        }
    }
    s.replan -= dt; s.wobbleT -= dt; s.jumpRelease -= dt; s.strafeT -= dt; s.linkTime += dt; s.shieldT -= dt; s.roamT -= dt; s.itemT -= dt;

    // Perks: prefer whatever completes or feeds a combo.
    if (!f.offers.empty() && in.choose == f.last.choose && !m.PickWeapons()) {
        int best = 0; float bestScore = -1;
        for (int i = 0; i < 3; ++i) {
            const int p = f.offers.front().perks[i];
            if (p >= P_COUNT) continue;
            float score = 1 + static_cast<float>(PerkInfo(p).rarity) + m.rng.Unit() * 2;
            for (int k = 0; k < C_COUNT; ++k) {
                const ComboDef& combo = ComboInfo(k);
                if ((combo.a == p && f.perks[combo.b]) || (combo.b == p && f.perks[combo.a])) score += 3;
            }
            if (score > bestScore) { bestScore = score; best = i; }
        }
        in.choice = static_cast<uint8_t>(best); ++in.choose;
    }

    // Take chests and better weapons on the way.
    if (!f.kind && chaos && in.interact == f.last.interact) {
        const int drop = m.NearDrop(slot);
        int worst = f.weapons[1] < 0 ? -1 : 9;
        for (int8_t w : f.weapons) if (w >= 0) worst = std::min(worst, static_cast<int>(Weapon(w).rarity));
        const bool curious = !IsChaos(m.config.mode) || m.time > s.lootAfter;
        const bool pocket = f.items[0] == 0 || f.items[1] == 0 || f.items[2] == 0;
        if (curious && m.NearChest(slot) >= 0) ++in.interact;
        else if (drop >= 0 && m.drops[drop].Extra()) { if (pocket) ++in.interact; }
        else if (drop >= 0 && static_cast<int>(Weapon(m.drops[drop].weapon).rarity) > worst) {
            if (f.weapons[1] >= 0 && Weapon(f.weapons[f.hand]).rarity > Weapon(f.weapons[1 - f.hand]).rarity) ++in.swap;
            else ++in.interact;
        }
    }

    // Extras: heal when it is needed, throw when somebody is at the right distance.
    if (!f.kind && s.itemT <= 0 && in.use == f.last.use && !m.Crossfire()) {
        s.itemT = .5f;
        const float away = s.target >= 0 ? Vector2Distance(c, m.fighters[s.target].Center()) : 1e9f;
        for (int k = 0; k < kPockets; ++k) {
            const int item = f.items[k]; if (!item) continue;
            const ItemGroup group = ItemInfo(item).group;
            bool want = false;
            if (item == I_Bandage || item == I_Medkit) want = f.hp < f.stats.maxHp * (item == I_Medkit ? .4f : .6f);
            else if (item == I_Battery) want = f.shieldBroken > 0;
            else if (item == I_Bubble) want = f.hp < f.stats.maxHp * .35f && s.target >= 0;
            else if (group == ItemGroup::Grenade) want = away > 70 && away < 230 && m.rng.Chance(.35f);
            else if (group == ItemGroup::Support) want = s.target >= 0;
            else want = m.rng.Chance(.04f);
            if (!want) continue;
            in.pocket = static_cast<uint8_t>(k); ++in.use; s.itemT = 4 + m.rng.Unit() * 6;
            break;
        }
    }

    // Target: looks around several times per second, not at every step.
    const HazardKind event = m.hazard.Active() ? m.hazard.kind : HazardKind::None;
    const float sight = event == HazardKind::Night ? .6f : event == HazardKind::Fog ? .45f : 1.0f;
    if ((s.look -= dt) <= 0 || (s.target >= 0 && !(m.fighters[s.target].active && m.fighters[s.target].alive))) {
        s.look = .1f + m.rng.Unit() * .04f;
        int seen = m.NearestEnemy(f.kind ? f.Heart() : c, slot, (f.kind == K_Guard ? 210 : skill.range) * sight, true);
        // Every boss has its own corner: it does not chase anybody all the way to another one.
        const bool settled = IsBoss(f.kind) && !IsGiant(f.kind) && IsChaos(m.config.mode);
        if (settled && seen >= 0 && Vector2Distance(m.fighters[seen].Center(), f.nest) > 420) seen = -1;
        if (settled && seen < 0) f.home = f.nest;
        if (seen != s.target) { s.target = seen; s.react = skill.react; }
    }
    s.react -= dt;
    const WeaponDef& w = Weapon(f.WeaponId());
    const float reach = std::min(w.speed * w.life * .9f, skill.range);
    bool fighting = false;
    if (s.target >= 0) {
        const Fighter& t = m.fighters[s.target];
        const Vector2 tc = t.kind ? t.Heart() : t.Center();
        const float d = Vector2Distance(c, tc);
        if (s.wobbleT <= 0) { s.wobbleT = .28f; s.wobble = {m.rng.Signed() * skill.aimError, m.rng.Signed() * skill.aimError}; }
        const float flight = std::min(.6f, d / std::max(120.0f, w.speed));
        Vector2 aim{tc.x + t.body.vel.x * flight * .8f + s.wobble.x * d, tc.y + (t.body.onGround ? 0 : t.body.vel.y * flight * .4f) + s.wobble.y * d};
        aim.y -= .5f * w.gravity * flight * flight;
        in.aim = aim;
        fighting = d < reach;
        in.fire = s.react <= 0 && fighting && (f.kind || std::fmod(m.time + slot * .37f, 1.7f) < 1.7f * skill.duty);
        // Raise the shield while reloading or against incoming fire.
        if (s.shieldT <= 0 && f.shield > 15) {
            s.shieldT = .5f;
            in.shield = f.reloadTime > .3f ? m.rng.Chance(.6f) : m.rng.Chance(skill.shieldChance * .35f);
        }
    } else {
        in.shield = false;
        in.aim = {c.x + f.body.facing * 60.0f, c.y};
        if (f.ammo[f.hand] * 2 < w.mag && f.reloadTime <= 0 && in.reload == f.last.reload) ++in.reload;
    }
    if (!f.kind && event == HazardKind::ArrowVolley && m.Beat().warn - m.BeatTime() < .25f && m.Beat().warn - m.BeatTime() > -.1f && !m.Roofed(c) && (slot * 7 + m.BeatHits()) % 10 < 6) { in.shield = true; in.fire = false; in.aim = {c.x, c.y - 90}; }
    if (f.shield <= 5) in.shield = false;

    // Where to go: safety first, then loot, then people.
    const int here = m.nav.NodeAt(m.map, c);
    if (s.replan <= 0) {
        s.replan = .45f + m.rng.Unit() * .25f;
        const Vector2 safeCenter = m.zone.shrinking ? m.zone.nextCenter : m.zone.center;
        const float safeRadius = (m.zone.shrinking ? m.zone.nextRadius : m.zone.radius) * .85f;
        const bool outside = Vector2Distance(c, safeCenter) > safeRadius;
        Vector2 goal = c; float best = 1e9f; bool found = false;
        float lava = 1e9f;
        if ((m.hazard.kind == HazardKind::Lava || m.hazard.kind == HazardKind::SharkTide) && !f.kind) lava = world::MapHeight(m.map) * 16.0f * .64f - 24;
        if (f.kind) {  // guards stay around their place; bosses roam a little
            if (s.target >= 0) { goal = m.fighters[s.target].Center(); found = true; }
            else if ((f.kind == K_Guard || (IsBoss(f.kind) && IsChaos(m.config.mode))) && Vector2Distance(c, f.home) > 90) { goal = f.home; found = true; }
        } else if (c.y > lava) {
            for (int n = 0; n < m.nav.NodeCount(); n += 3) { const auto cell = m.nav.Cell(n); const Vector2 p{cell.x * 16.0f + 8, cell.y * 16.0f + 8}; const float d = Vector2Distance(p, c); if (p.y < lava && d < best) { best = d; goal = p; found = true; } }
        } else if (outside) { goal = safeCenter; found = true; }
        else if (s.calmT > 0) { goal = s.roam; found = true; }
        else if (s.keepT > 0 && s.target < 0 && s.after == State::Aim::Chest && !m.chests[static_cast<size_t>(s.afterId)].open) { goal = m.chests[static_cast<size_t>(s.afterId)].pos; found = true; }
        else if (s.keepT > 0 && s.after == State::Aim::Enemy && m.fighters[s.afterId].active && m.fighters[s.afterId].alive) { goal = m.fighters[s.afterId].Center(); found = true; }
        else if (s.keepT > 0 && s.target < 0 && s.after == State::Aim::Roam && Vector2Distance(c, s.roam) > 60) { goal = s.roam; found = true; }
        else {
            s.after = State::Aim::None; s.keepT = 2.2f + m.rng.Unit() * 1.6f;
            for (size_t k = 0; k < m.chests.size(); ++k) {
                const Chest& chest = m.chests[k];
                if (chest.open || (IsChaos(m.config.mode) && m.time < s.lootAfter) || Vector2Distance(chest.pos, safeCenter) > safeRadius) continue;
                const float d = Vector2Distance(chest.pos, c) / (1 + .5f * static_cast<float>(chest.rarity));
                if (d < best && d < 520) { best = d; goal = chest.pos; found = true; s.after = State::Aim::Chest; s.afterId = static_cast<int>(k); }
            }
            for (const Drop& drop : m.drops) {
                const bool wantsHeal = (drop.weapon == -1 && f.hp < f.stats.maxHp * .7f) || (drop.weapon == -2 && f.weapons[f.hand] > 0 && f.reserve[f.hand] < w.mag);
                const float d = Vector2Distance(drop.pos, c);
                if (wantsHeal && d < 240 && d < best) { best = d * .6f; goal = drop.pos; found = true; s.after = State::Aim::Drop; }
            }
            // People close by are a fight; the rest of the time each one takes its
            // own way, so that the arena does not become one single crowd.
            const bool roams = IsChaos(m.config.mode) && m.InPlay() > 8;
            const int enemy = m.NearestEnemy(c, slot, roams ? 300.0f : 9000.0f, false);
            int around = 0;
            if (roams) for (int i = 0; i < kContestants; ++i) if (i != slot && m.fighters[i].active && m.fighters[i].alive && std::fabs(m.fighters[i].Center().x - c.x) < 230 && std::fabs(m.fighters[i].Center().y - c.y) < 130) ++around;
            if (enemy >= 0 && around < 3 && (!found || (s.target >= 0 && best > 130))) { goal = m.fighters[enemy].Center(); found = true; s.after = State::Aim::Enemy; s.afterId = enemy; }
            else if (roams && (!found || around >= 3)) {
                if (s.roamT <= 0 || Vector2Distance(c, s.roam) < 60 || Vector2Distance(s.roam, safeCenter) > safeRadius) {
                    const auto& area = m.nav.MainArea(); float quiet = -1e9f;
                    for (int t = 0; t < 7 && !area.empty(); ++t) {
                        const auto cell = m.nav.Cell(area[m.rng.Range(0, static_cast<int>(area.size()) - 1)]); const Vector2 p{cell.x * 16.0f + 8, cell.y * 16.0f + 8};
                        if (Vector2Distance(p, safeCenter) > safeRadius) continue;
                        const int close = m.NearestEnemy(p, slot, 420, false);
                        const float score = (close < 0 ? 420.0f : Vector2Distance(p, m.fighters[close].Center())) - Vector2Distance(p, c) * .25f;
                        if (score > quiet) { quiet = score; s.roam = p; }
                    }
                    s.roamT = 9 + m.rng.Unit() * 8;
                }
                goal = s.roam; found = true; s.after = State::Aim::Roam;
            }
        }
        if (found) { s.goalNode = m.nav.NodeAt(m.map, goal); s.route = RouteFor(m, s.goalNode); s.heading = goal; }
    }
    if ((event == HazardKind::ZeroGravity && !f.body.onGround) || (f.kind && Creature(f.kind).flies)) {  // swim straight to the goal
        const Vector2 to = s.target >= 0 ? m.fighters[s.target].Center() : s.heading;
        const float gap = s.target >= 0 ? (f.kind == K_Bat ? 20.0f : 90.0f) : 10.0f;
        in.move = std::fabs(to.x - c.x) < gap ? 0.0f : to.x > c.x ? 1.0f : -1.0f;
        in.jump = to.y < c.y - 24; in.down = to.y > c.y + 24;
        s.fromNode = -1;
        return in;
    }

    const bool needsZone = !f.kind && IsChaos(m.config.mode) && Vector2Distance(c, m.zone.center) > m.zone.radius * .9f;
    const float targetDistance = s.target >= 0 ? Vector2Distance(c, m.fighters[s.target].Center()) : 1e9f;
    const float comfort = std::min(reach * .6f, 150.0f);
    if (fighting && !needsZone && targetDistance < comfort * 1.3f && s.calmT <= 0) {
        // In range: keep moving sideways, hop and dodge instead of standing still.
        if (s.strafeT <= 0) {
            s.strafeT = .35f + m.rng.Unit() * .6f;
            const float dx = m.fighters[s.target].Center().x - c.x;
            s.strafe = targetDistance < comfort * .55f ? (dx > 0 ? -1 : 1) : (m.rng.Chance(.5f) ? 1 : -1);
            if (m.rng.Chance(.4f)) s.jumpRelease = .25f;
            if (level > 1 && m.rng.Chance(.16f)) in.dash = true;
        }
        in.move = static_cast<float>(s.strafe);
        const int tx = static_cast<int>((c.x + s.strafe * 14) / cfg::TILE), ty = static_cast<int>(c.y / cfg::TILE);
        if (world::IsSolid(m.map, tx, ty) || world::TileAt(m.map, tx, ty + 1) == '~') s.strafe = -s.strafe;
        in.jump = s.jumpRelease > 0;
        s.fromNode = -1;
        return in;
    }

    if (f.kind && s.target < 0 && Vector2Distance(c, f.home) < 90) { in.move = 0; return in; }
    if (s.holdT > 0 && !needsZone) {  // waits a moment on this floor: whoever it was after may be the one who comes
        const int way = s.strafe >= 0 ? 1 : -1, tx = static_cast<int>((c.x + way * 12) / cfg::TILE), ty = static_cast<int>((c.y + 10) / cfg::TILE);
        const bool floor = world::IsSolid(m.map, tx, ty) || world::IsPlatform(m.map, tx, ty);
        if (!floor || world::IsSolid(m.map, tx, ty - 1)) s.strafe = -way; else in.move = static_cast<float>(way) * .7f;
        return in;
    }
    if (here < 0 || !s.route || here >= static_cast<int>(s.route->size())) { in.move = m.rng.Chance(.5f) ? 1.0f : -1.0f; return in; }
    // Pick the next link when standing on a node; keep it while in the air.
    // A pad never lets anybody stand on it: touching it is having arrived.
    const bool bounced = here == s.toNode && world::TileAt(m.map, m.nav.Cell(here).x, m.nav.Cell(here).y) == 'J' && std::fabs(c.y - (m.nav.Cell(here).y * 16.0f + 8)) < 20;
    if (f.body.onGround || f.body.climbing || s.toNode < 0 || bounced) {
        if (here != s.fromNode || s.linkTime > 1.4f) {
            const int next = (*s.route)[static_cast<size_t>(here)];
            s.fromNode = here; s.toNode = next; s.linkTime = 0; s.move = NavGraph::Move::Walk;
            for (const auto& link : m.nav.Links(here)) if (link.to == next) s.move = link.move;
            const int rise = next < 0 ? 0 : m.nav.Cell(next).y - m.nav.Cell(here).y;
            if (std::abs(rise) >= 2 && f.body.onGround) {
                const int way = rise > 0 ? 1 : -1;
                if (!f.kind && !needsZone && s.stepWay == -way && s.stepT < 4 && std::fabs(c.x - s.stepX) < 80) {  // it has just come from there
                    s.holdT = .5f + m.rng.Unit() * 1.5f; s.stepWay = 0; s.fromNode = s.toNode = -1;
                    return in;
                }
                s.stepWay = way; s.stepT = 0; s.stepX = c.x;
            }
        }
    }
    if (s.toNode < 0 || s.toNode == s.fromNode) { s.toNode = -1; return in; }
    FollowLink(m.map, m.nav, f.body, s.fromNode, s.toNode, s.move, s.jumpRelease, in);
    const float dx = m.nav.Cell(s.toNode).x * 16.0f + 8 - c.x;

    // Unstick: hop somewhere else and think again.
    if (Vector2Distance(s.lastPos, c) < 1.0f * 60 * dt * .3f) s.stuck += dt; else s.stuck = std::max(0.0f, s.stuck - dt * 2);
    s.lastPos = c;
    if (s.stuck > .9f) { s.stuck = 0; s.fromNode = -1; s.jumpRelease = .3f; in.jump = true; in.move = m.rng.Chance(.5f) ? 1.0f : -1.0f; s.replan = 0; }
    if (needsZone && f.body.dashes > 0 && std::fabs(dx) > 40 && m.rng.Chance(.03f)) in.dash = true;
    return in;
}

}  // namespace ac::royale
