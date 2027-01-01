// The event that only one arena has: what each of the twenty one does.
#include "royale/Match.h"

#include "core/Config.h"
#include "raymath.h"
#include "world/Collision.h"

#include <algorithm>
#include <cmath>

namespace ac::royale {
namespace {
constexpr float kTile = static_cast<float>(cfg::TILE);
constexpr float kTrainSpeed = 1500, kSnowSpeed = 300;
float Dice(int a, int b) { uint32_t h = static_cast<uint32_t>(a) * 2654435761u + static_cast<uint32_t>(b) * 668265263u; h = (h ^ (h >> 15)) * 2246822519u; return ((h ^ (h >> 13)) & 4095) / 4096.0f; }
}  // namespace

float Match::Across() const { return world::MapWidth(map) * kTile; }

// Some of them hit again and again: how long they warn and how often they come.
MapBeat Match::Beat() const {
    switch (hazard.kind) {
        case HazardKind::ShortCircuit: return {1.2f, 2.8f};
        case HazardKind::Pulse: return {1.9f, 3.9f};
        case HazardKind::SoulSwap: return {1.6f, 4.6f};
        case HazardKind::MagicAct: return {.2f, 4.2f};
        case HazardKind::ArrowVolley: return {1.7f, 3.7f};
        case HazardKind::GhostTrain: return {1.9f, 1.9f + (Across() + kTrainLong * 2) / kTrainSpeed};
        case HazardKind::TimeStop: return {2.6f, 4.8f};
        default: return {};
    }
}
// Seconds since this turn began, and how many times it has hit already.
float Match::BeatTime() const { const MapBeat b = Beat(); return b.every > 0 ? std::fmod(Past(), b.every) : 0; }
int Match::BeatHits() const { const MapBeat b = Beat(); return b.every <= 0 || Past() < b.warn ? 0 : 1 + static_cast<int>((Past() - b.warn) / b.every); }

bool Match::TimeStopped() const { return During(HazardKind::TimeStop) && BeatTime() > Beat().warn; }
float Match::TideY() const {
    const float h = world::MapHeight(map) * kTile;
    return During(HazardKind::SharkTide) ? h - h * .35f * std::min({1.0f, Past() / 6, hazard.left / 3}) : h + 400;
}
float Match::SnowX() const { const float at = Past() * kSnowSpeed - 60; return hazard.dir > 0 ? at : Across() - at; }
float Match::TrainX() const {  // its nose
    const float run = (BeatTime() - Beat().warn) * kTrainSpeed - 40;
    return hazard.dir > 0 ? run : Across() - run;
}
float Match::UpdraftX(int k) const { return 150.0f + k * 330 + 40 * std::sin(Past() * .5f + k * 1.9f); }
float Match::EventScale(int slot) const {
    if (During(HazardKind::Tiny)) return .6f;
    if (!During(HazardKind::Mutation)) return 1;
    return Dice(slot + 3, static_cast<int>(Past() / 5)) < .5f ? .6f : 1.55f;
}
// They float up in rows, each one a little to its side.
Vector2 Match::JellyIn(int cx, int cy) const {
    const float sway = std::sin(time * 1.3f + cx * 2.1f + cy) * 26;
    return {(cx + .25f + .5f * Dice(cx, cy)) * kJellyCell.x + sway, (cy + .5f) * kJellyCell.y - Past() * 42};
}
Vector2 Match::JellyNear(Vector2 p) const {
    Vector2 best{-9999, -9999}; float far = 1e9f;
    const int x = static_cast<int>(std::floor(p.x / kJellyCell.x)), y = static_cast<int>(std::floor((p.y + Past() * 42) / kJellyCell.y));
    for (int b = y - 1; b <= y + 1; ++b) for (int a = x - 1; a <= x + 1; ++a) { const Vector2 q = JellyIn(a, b); const float d = Vector2Distance(p, q); if (d < far) { far = d; best = q; } }
    return best;
}

// How they change the way somebody moves.
void Match::MoveInMapEvent(const Fighter& f, Stats& s) const {
    const Vector2 c = f.Center(); const float past = Past();
    switch (hazard.kind) {
        case HazardKind::Updraft: {
            if (IsBoss(f.kind)) break;
            const float x = UpdraftX(static_cast<int>(std::round((c.x - 150) / 330)));
            if (std::fabs(c.x - x) < kUpdraftWide) { s.carry = {f.body.vel.x * .96f, c.y > 90 ? -310.0f : 20.0f}; s.carryRate = 6; } else if (s.gravity > 0) s.gravity *= .8f;
            break;
        }
        case HazardKind::SugarRush: if (!f.kind) s.speed *= past < hazard.total * .62f ? 1.6f : .58f; break;
        case HazardKind::Airlock: {
            if (IsBoss(f.kind)) break;
            const Vector2 d = Vector2Subtract(hazard.at, c); const float far = Vector2Length(d);
            if (s.gravity > 0) s.gravity *= .55f;
            if (far < 1 || far > kAirlockReach) break;
            const float t = 1 - far / kAirlockReach;
            s.carry = {f.body.vel.x * .6f + d.x / far * (110 + 260 * t), f.body.vel.y * .6f + d.y / far * (90 + 260 * t)}; s.carryRate = 1.4f + 5 * t * t;
            break;
        }
        case HazardKind::SharkTide:
            if (f.kind || c.y < TideY()) break;
            s.gravity = .3f; s.speed *= .72f; s.carry = {f.body.vel.x, -75}; s.carryRate = 1.6f;  // the water holds them up
            break;
        case HazardKind::Mutation: if (!f.kind) { if (f.scale < 1) { s.speed *= 1.25f; s.jump *= 1.08f; } else s.speed *= .88f; } break;
        default: break;
    }
}

void Match::GiveBack() {  // the weapons that the magician borrowed
    for (size_t i = 0; i < borrowed_.size(); ++i) {
        Fighter& f = fighters[i];
        for (size_t h = 0; h < 2; ++h) {
            const Borrowed b = borrowed_[i][h];
            if (b.given < 0 || !f.alive || f.weapons[h] != b.given) continue;  // whoever took another one keeps it
            f.weapons[h] = b.weapon; f.ammo[h] = b.ammo; f.reserve[h] = b.reserve;
            if (f.hand == h) { f.reloadTime = 0; f.burstLeft = 0; }
        }
        borrowed_[i] = {};
    }
}

void Match::StartMapEvent() {
    beatHits_ = beatTurns_ = 0; mapTick_ = 0; touchedAt_.fill(-9);
    if (hazard.kind == HazardKind::Avalanche) hazard.total = hazard.left = (Across() + 320) / kSnowSpeed;
    if (hazard.kind == HazardKind::GhostTrain) hazard.total = hazard.left = std::ceil(14 / Beat().every) * Beat().every - .05f;  // whole trains
    if (hazard.kind == HazardKind::Airlock) hazard.at = IsChaos(config.mode) ? zone.center : Middle();
    if (hazard.kind == HazardKind::Airlock) hazard.at.y = std::clamp(hazard.at.y - 40, 100.0f, world::MapHeight(map) * kTile - 100);
}

void Match::StepMapEvent(const std::vector<int>& people, float dt) {
    if (people.empty()) return;
    const auto anyone = [&] {  // now and then somebody who is really playing, so that they see it
        if (rng.Chance(.35f)) { std::vector<int> real; for (int i : people) if (fighters[i].human) real.push_back(i); if (!real.empty()) return real[static_cast<size_t>(rng.Range(0, static_cast<int>(real.size()) - 1))]; }
        return people[static_cast<size_t>(rng.Range(0, static_cast<int>(people.size()) - 1))];
    };
    const auto below = [&](float x, float from) {
        const int tx = std::clamp(static_cast<int>(x / kTile), 2, world::MapWidth(map) - 3), rows = world::MapHeight(map); int y = std::clamp(static_cast<int>(from / kTile) - 2, 1, rows - 2);
        for (int k = 0; k < 16 && y < rows - 1 && (world::IsSolid(map, tx, y - 1) || (!world::IsSolid(map, tx, y) && !world::IsPlatform(map, tx, y))); ++k) ++y;
        return Vector2{tx * kTile + 8, y * kTile};
    };
    const auto rise = [&](int look, float spread, float wait, float radius, float damage) {
        const Vector2 c = fighters[anyone()].Center(), at = below(std::clamp(c.x + rng.Signed() * spread, 40.0f, Across() - 40), c.y);
        meteors_.push_back({at, wait, false, -1, look, radius, damage}); Emit(EventType::Meteor, 0, look, at, {}, wait);
    };
    const float crowd = 12 / std::clamp(static_cast<float>(people.size()), 12.0f, 48.0f);
    mapTick_ -= dt; const bool tick = mapTick_ <= 0;
    const MapBeat beat = Beat();
    bool strike = false, turn = false;
    if (beat.every > 0) {
        if (const int n = 1 + static_cast<int>(Past() / beat.every); n > beatTurns_) { beatTurns_ = n; turn = true; }
        if (const int n = BeatHits(); n > beatHits_) { beatHits_ = n; strike = true; }
    }
    switch (hazard.kind) {
        case HazardKind::ShortCircuit:
            if (strike) for (int i : people) if (fighters[i].body.onGround) { Hurt(i, 13, -1, fighters[i].Center(), 0, -1); fighters[i].shocked = .35f; Push(i, {0, -150}); }
            break;
        case HazardKind::Plants: if (tick) { mapTick_ = .4f * crowd; rise(7, 130, 1.1f, 34, 24); } break;
        case HazardKind::Eruption: if (tick) { mapTick_ = .42f * crowd; rise(8, 150, 1.15f, 34, 20); } break;
        case HazardKind::Avalanche: {
            const float x = SnowX();
            for (int i : people) {
                Fighter& f = fighters[i]; const float back = (x - f.Center().x) * hazard.dir;
                if (back < 0 || back > 90 || touchedAt_[static_cast<size_t>(i)] >= 0) continue;
                touchedAt_[static_cast<size_t>(i)] = Past();
                if (Roofed(f.Center())) continue;
                Push(i, {hazard.dir * 260.0f, -120}); Hurt(i, 16, -1, f.Center(), 0, -1); f.frozen = std::max(f.frozen, 1.5f);
            }
            break;
        }
        case HazardKind::Pulse:
            if (turn) { hazard.at = fighters[anyone()].Center(); hazard.at.x += rng.Signed() * 120; hazard.at.y = std::max(70.0f, hazard.at.y - 40); }
            if (strike) for (int i : people) { const Vector2 c = fighters[i].Center(); if (Vector2Distance(c, hazard.at) < kPulseReach && Sees(hazard.at, c)) { Hurt(i, 26, -1, hazard.at, 260, -1); fighters[i].shocked = .3f; } }
            break;
        case HazardKind::Sandworm: if (tick) { mapTick_ = 1.3f * crowd; rise(9, 60, 1.5f, 96, 42); } break;
        case HazardKind::SoulSwap:
            if (strike) {
                std::vector<int> left = people;
                for (size_t i = left.size(); i > 1; --i) std::swap(left[i - 1], left[static_cast<size_t>(rng.Range(0, static_cast<int>(i) - 1))]);
                while (left.size() > 1) {  // with somebody not too far, so that nobody ends outside of the zone
                    const int a = left.back(); left.pop_back(); const Vector2 from = fighters[a].Center();
                    for (size_t k = 0; k < left.size(); ++k) {
                        const int b = left[k]; const Vector2 to = fighters[b].Center();
                        if (Vector2Distance(from, to) > 900) continue;
                        left.erase(left.begin() + static_cast<std::ptrdiff_t>(k)); Teleport(a, to); Teleport(b, from); break;
                    }
                }
            }
            break;
        case HazardKind::SugarRush: if (tick) { mapTick_ = .5f; if (Past() < hazard.total * .62f) for (int i : people) Heal(i, 3); } break;
        case HazardKind::Airlock:
            if (tick) {
                mapTick_ = .1f;
                for (int i : people) if (Vector2Distance(fighters[i].Center(), hazard.at) < kAirlockDoor) {  // out through one door and back through another
                    Hurt(i, 24, -1, hazard.at, 0, -1); if (!fighters[i].alive) continue;
                    const auto& area = nav.MainArea();
                    for (int t = 0; t < 40 && !area.empty(); ++t) {
                        const auto cell = nav.Cell(area[static_cast<size_t>(rng.Range(0, static_cast<int>(area.size()) - 1))]); const Vector2 p{cell.x * kTile + 8, cell.y * kTile + 8}; const float far = Vector2Distance(p, hazard.at);
                        if (far < kAirlockReach * .6f && t < 30) continue;
                        if (IsChaos(config.mode) && Vector2Distance(p, zone.center) > zone.radius * .9f && t < 39) continue;
                        Teleport(i, p); break;
                    }
                }
            }
            break;
        case HazardKind::SharkTide: if (tick) { mapTick_ = .6f; const float y = TideY(); for (int i : people) if (fighters[i].Center().y > y + 6) Hurt(i, 7, -1, fighters[i].Center(), 0, -1); } break;
        case HazardKind::CowRain: if (tick) { mapTick_ = .5f * crowd; rise(10, 150, 1.5f, 52, 30); } break;
        case HazardKind::MagicAct:
            if (strike && Past() < hazard.total - 1.5f) for (int i : people) {
                Fighter& f = fighters[i]; const size_t h = f.hand; Borrowed& b = borrowed_[static_cast<size_t>(i)][h];
                if (b.given < 0 || b.given != f.weapons[h]) b = {f.weapons[h], f.ammo[h], f.reserve[h], -1};
                SetWeapon(i, static_cast<int>(h), RollWeapon(Rarity::Epic, 1)); b.given = f.weapons[h];
            }
            break;
        case HazardKind::ArrowVolley:
            if (strike) for (int i : people) {
                Fighter& f = fighters[i]; const Vector2 c = f.Center();
                if (Roofed(c)) continue;
                if (Blocks(f, {c.x, c.y - 20}, 4)) { Emit(EventType::Block, i, 255, {c.x, c.y - 16}); continue; }
                Hurt(i, 15, -1, {c.x, c.y - 60}, 60, -1);
            }
            break;
        case HazardKind::GhostTrain:
            if (turn) { const Vector2 c = fighters[anyone()].Center(); hazard.at = below(c.x, c.y); hazard.dir = -hazard.dir; }
            if (BeatTime() > beat.warn) {
                const float nose = TrainX();
                for (int i : people) {
                    const Vector2 c = fighters[i].Center(); const float back = (nose - c.x) * hazard.dir;
                    if (back < -10 || back > kTrainLong || c.y > hazard.at.y + 4 || c.y < hazard.at.y - kTrainTall || Past() - touchedAt_[static_cast<size_t>(i)] < 1) continue;
                    touchedAt_[static_cast<size_t>(i)] = Past(); Push(i, {hazard.dir * 420.0f, -330}); Hurt(i, 36, -1, c, 0, -1);
                }
            }
            break;
        case HazardKind::Jellyfish:
            if (tick) {
                mapTick_ = .08f;
                for (int i : people) {
                    const Vector2 c = fighters[i].Center(), j = JellyNear(c);
                    if (Vector2Distance(c, j) > 25 || Past() - touchedAt_[static_cast<size_t>(i)] < .9f) continue;
                    touchedAt_[static_cast<size_t>(i)] = Past(); Hurt(i, 15, -1, j, 240, -1); fighters[i].shocked = .5f;
                }
            }
            break;
        default: break;
    }
}
}  // namespace ac::royale
