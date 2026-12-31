#include "royale/Match.h"

#include "core/Config.h"
#include "raymath.h"
#include "world/Collision.h"

#include <algorithm>
#include <cmath>

namespace ac::royale {

void BotBrain::Reset() { states_ = {}; known_.clear(); for (size_t i = 0; i < states_.size(); ++i) { states_[i].look = static_cast<float>(i % 7) * .02f; states_[i].replan = static_cast<float>(i % 24) * .02f; } }

std::shared_ptr<const BotBrain::Route> BotBrain::RouteFor(const Match& m, int goal) {
    known_.erase(std::remove_if(known_.begin(), known_.end(), [&](const Known& k) { return m.time - k.time > 2; }), known_.end());
    for (const Known& k : known_) if (k.goal == goal) return k.route;
    auto route = std::make_shared<Route>();
    m.nav.RouteTo(goal, *route);
    known_.push_back({goal, m.time, route});
    return route;
}

void BotBrain::Replan() { known_.clear(); for (size_t i = 0; i < states_.size(); ++i) { State& s = states_[i]; s.route.reset(); s.goalNode = s.fromNode = s.toNode = -1; s.replan = static_cast<float>(i) * .02f; } }

FighterInput BotBrain::Think(Match& m, int slot, float dt) {
    struct Skill { float aimError, react, range, shieldChance; };
    constexpr Skill skills[] = {{.21f, .60f, 230, .05f}, {.115f, .36f, 280, .25f}, {.055f, .18f, 340, .55f}};
    const Skill skill = skills[static_cast<int>(m.config.skill)];
    State& s = states_[slot];
    Fighter& f = m.fighters[slot];
    FighterInput& in = s.in;
    const Vector2 c = f.Center();
    in.move = 0; in.jump = in.down = in.dash = in.fire = false;
    if (f.kind && f.windup > 0) return in;
    const bool chaos = m.config.mode == GameMode::Chaos || m.config.mode == GameMode::Test;
    s.replan -= dt; s.wobbleT -= dt; s.jumpRelease -= dt; s.strafeT -= dt; s.linkTime += dt; s.shieldT -= dt;

    // Perks: prefer whatever completes or feeds a combo.
    if (!f.offers.empty() && in.choose == f.last.choose && m.config.mode != GameMode::Deathmatch) {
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
        if (m.NearChest(slot) >= 0) ++in.interact;
        else if (drop >= 0 && static_cast<int>(Weapon(m.drops[drop].weapon).rarity) > worst) {
            if (f.weapons[1] >= 0 && Weapon(f.weapons[f.hand]).rarity > Weapon(f.weapons[1 - f.hand]).rarity) ++in.swap;
            else ++in.interact;
        }
    }

    // Target: looks around several times per second, not at every step.
    const HazardKind event = m.hazard.Active() ? m.hazard.kind : HazardKind::None;
    const float sight = event == HazardKind::Night ? .6f : event == HazardKind::Fog ? .45f : 1.0f;
    if ((s.look -= dt) <= 0 || (s.target >= 0 && !(m.fighters[s.target].active && m.fighters[s.target].alive))) {
        s.look = .1f + m.rng.Unit() * .04f;
        const int seen = m.NearestEnemy(f.kind ? f.Heart() : c, slot, (f.kind == K_Guard ? 210 : skill.range) * sight, true);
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
        in.fire = s.react <= 0 && fighting;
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
        if (m.hazard.kind == HazardKind::Lava && !f.kind) lava = world::MapHeight(m.map) * 16.0f * .64f - 24;
        if (f.kind) {  // guards stay around their place; bosses roam a little
            if (s.target >= 0) { goal = m.fighters[s.target].Center(); found = true; }
            else if (f.kind == K_Guard && Vector2Distance(c, f.home) > 90) { goal = f.home; found = true; }
        } else if (c.y > lava) {
            for (int n = 0; n < m.nav.NodeCount(); n += 3) { const auto cell = m.nav.Cell(n); const Vector2 p{cell.x * 16.0f + 8, cell.y * 16.0f + 8}; const float d = Vector2Distance(p, c); if (p.y < lava && d < best) { best = d; goal = p; found = true; } }
        } else if (outside) { goal = safeCenter; found = true; }
        else {
            for (const Chest& chest : m.chests) {
                if (chest.open || Vector2Distance(chest.pos, safeCenter) > safeRadius) continue;
                const float d = Vector2Distance(chest.pos, c) / (1 + .5f * static_cast<float>(chest.rarity));
                if (d < best && d < 520) { best = d; goal = chest.pos; found = true; }
            }
            for (const Drop& drop : m.drops) {
                const bool wantsHeal = (drop.weapon == -1 && f.hp < f.stats.maxHp * .7f) || (drop.weapon == -2 && f.weapons[f.hand] > 0 && f.reserve[f.hand] < w.mag);
                const float d = Vector2Distance(drop.pos, c);
                if (wantsHeal && d < 240 && d < best) { best = d * .6f; goal = drop.pos; found = true; }
            }
            const int enemy = m.NearestEnemy(c, slot, 5000, false);
            if (enemy >= 0 && (!found || (s.target >= 0 && best > 130))) { goal = m.fighters[enemy].Center(); found = true; }
        }
        if (found) { s.goalNode = m.nav.NodeAt(m.map, goal); s.route = RouteFor(m, s.goalNode); s.heading = goal; }
    }
    if (event == HazardKind::ZeroGravity && !f.body.onGround) {  // swim straight to the goal
        const Vector2 to = s.target >= 0 ? m.fighters[s.target].Center() : s.heading;
        const float gap = s.target >= 0 ? 90.0f : 10.0f;
        in.move = std::fabs(to.x - c.x) < gap ? 0.0f : to.x > c.x ? 1.0f : -1.0f;
        in.jump = to.y < c.y - 24; in.down = to.y > c.y + 24;
        s.fromNode = -1;
        return in;
    }

    const bool needsZone = !f.kind && m.config.mode == GameMode::Chaos && Vector2Distance(c, m.zone.center) > m.zone.radius * .9f;
    const float targetDistance = s.target >= 0 ? Vector2Distance(c, m.fighters[s.target].Center()) : 1e9f;
    const float comfort = std::min(reach * .6f, 150.0f);
    if (fighting && !needsZone && targetDistance < comfort * 1.3f) {
        // In range: keep moving sideways, hop and dodge instead of standing still.
        if (s.strafeT <= 0) {
            s.strafeT = .35f + m.rng.Unit() * .6f;
            const float dx = m.fighters[s.target].Center().x - c.x;
            s.strafe = targetDistance < comfort * .55f ? (dx > 0 ? -1 : 1) : (m.rng.Chance(.5f) ? 1 : -1);
            if (m.rng.Chance(.4f)) s.jumpRelease = .25f;
            if (m.config.skill != BotSkill::Easy && m.rng.Chance(.16f)) in.dash = true;
        }
        in.move = static_cast<float>(s.strafe);
        const int tx = static_cast<int>((c.x + s.strafe * 14) / cfg::TILE), ty = static_cast<int>(c.y / cfg::TILE);
        if (world::IsSolid(m.map, tx, ty) || world::TileAt(m.map, tx, ty + 1) == '~') s.strafe = -s.strafe;
        in.jump = s.jumpRelease > 0;
        s.fromNode = -1;
        return in;
    }

    if (f.kind && s.target < 0 && Vector2Distance(c, f.home) < 90) { in.move = 0; return in; }
    if (here < 0 || !s.route || here >= static_cast<int>(s.route->size())) { in.move = m.rng.Chance(.5f) ? 1.0f : -1.0f; return in; }
    // Pick the next link when standing on a node; keep it while in the air.
    if (f.body.onGround || f.body.climbing || s.toNode < 0) {
        if (here != s.fromNode || s.linkTime > 1.4f) {
            const int next = (*s.route)[static_cast<size_t>(here)];
            s.fromNode = here; s.toNode = next; s.linkTime = 0; s.move = NavGraph::Move::Walk;
            for (const auto& link : m.nav.Links(here)) if (link.to == next) s.move = link.move;
        }
    }
    if (s.toNode < 0 || s.toNode == s.fromNode) { s.toNode = -1; return in; }
    const auto to = m.nav.Cell(s.toNode);
    const Vector2 dest{to.x * 16.0f + 8, to.y * 16.0f + 8};
    const float dx = dest.x - c.x;
    if (std::fabs(dx) > 2.5f) in.move = dx > 0 ? 1.0f : -1.0f;
    const bool higher = dest.y < c.y - 6;
    if (s.move == NavGraph::Move::Drop) { in.down = f.body.onGround && std::fabs(c.x - (m.nav.Cell(s.fromNode).x * 16.0f + 8)) < 5; in.move = 0; if (!in.down && f.body.onGround) in.move = m.nav.Cell(s.fromNode).x * 16.0f + 8 > c.x ? 1.0f : -1.0f; }
    else if (s.move == NavGraph::Move::Climb) { in.jump = higher; in.down = !higher; }
    else if (s.move == NavGraph::Move::Jump) {
        if (f.body.onGround) s.jumpRelease = dest.y < c.y - 56 ? .6f : dest.y < c.y - 24 ? .4f : .2f;
        in.jump = s.jumpRelease > 0 && !(f.body.onGround && f.body.jumpHeld);
        // Rise next to a wall or ledge before crossing over it.
        if (higher && c.y > dest.y + 10 && std::fabs(dx) > 12 && world::IsSolid(m.map, static_cast<int>((c.x + (dx > 0 ? 10 : -10)) / 16), static_cast<int>(c.y / 16))) in.move *= .2f;
        if (!f.body.onGround && f.body.vel.y > 0 && higher && f.body.airJumps > 0) in.jump = !f.body.jumpHeld;
    } else if (s.move == NavGraph::Move::Pad) {
        if (f.body.onGround || c.y > dest.y + 24) in.move *= .35f;
    }

    // Unstick: hop somewhere else and think again.
    if (Vector2Distance(s.lastPos, c) < 1.0f * 60 * dt * .3f) s.stuck += dt; else s.stuck = std::max(0.0f, s.stuck - dt * 2);
    s.lastPos = c;
    if (s.stuck > .9f) { s.stuck = 0; s.fromNode = -1; s.jumpRelease = .3f; in.jump = true; in.move = m.rng.Chance(.5f) ? 1.0f : -1.0f; s.replan = 0; }
    if (needsZone && f.body.dashes > 0 && std::fabs(dx) > 40 && m.rng.Chance(.03f)) in.dash = true;
    return in;
}

}  // namespace ac::royale
