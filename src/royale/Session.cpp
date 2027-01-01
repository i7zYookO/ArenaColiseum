#include "royale/Session.h"
#include "royale/ArenaFile.h"
#include "raymath.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

namespace ac::royale {
namespace {
class Writer {
public:
    std::vector<uint8_t> bytes;
    template <typename T> void Raw(T v) { const size_t at = bytes.size(); bytes.resize(at + sizeof(T)); std::memcpy(bytes.data() + at, &v, sizeof(T)); }
    void U8(int v) { Raw(static_cast<uint8_t>(std::clamp(v, 0, 255))); }
    void U16(float v) { Raw(static_cast<uint16_t>(std::clamp(v, 0.0f, 65535.0f))); }
    // Places reach 10400 px, with a margin outside of the map; ways are signed and coarser.
    void Pos(Vector2 p) { Place(p.x); Place(p.y); }
    void Place(float v) { Raw(static_cast<uint16_t>(std::clamp(std::round((v + 512) * 6), 0.0f, 65535.0f))); }
    void Way(Vector2 p) { for (float v : {p.x, p.y}) Raw(static_cast<int16_t>(std::clamp(std::round(v * 4), -32767.0f, 32767.0f))); }
};
class Reader {
public:
    explicit Reader(const std::vector<uint8_t>& b) : bytes_(b) {}
    bool ok{true};
    template <typename T> T Raw() { T v{}; if (at_ + sizeof(T) > bytes_.size()) { ok = false; return v; } std::memcpy(&v, bytes_.data() + at_, sizeof(T)); at_ += sizeof(T); return v; }
    int U8() { return Raw<uint8_t>(); }
    float U16() { return Raw<uint16_t>(); }
    float Place() { return Raw<uint16_t>() / 6.0f - 512; }
    Vector2 Pos() { const float x = Place(); return {x, Place()}; }
    Vector2 Way() { const float x = Raw<int16_t>() / 4.0f; return {x, Raw<int16_t>() / 4.0f}; }
    float Real() { const float v = Raw<float>(); if (!std::isfinite(v)) ok = false; return std::isfinite(v) ? v : 0; }
    bool Done() const { return at_ >= bytes_.size(); }
private:
    const std::vector<uint8_t>& bytes_;
    size_t at_{0};
};
constexpr size_t kEventBytes = 1 + 3 + 2 + 2 + 1 + 4 + 4 + 4;
}  // namespace

net::NetOutfit ToWire(const Outfit& o) {
    net::NetOutfit w; w.head = o.head; w.chest = o.chest; w.legs = o.legs; w.skin = o.skin; w.back = o.back; w.trail = o.trail;
    static_assert(sizeof(w.sprite) > kSpriteLetters, "a drawing must fit");
    std::strncpy(w.sprite, o.sprite.c_str(), sizeof(w.sprite) - 1);
    return w;
}
Outfit FromWire(const net::NetOutfit& w) {
    Outfit o; o.head = w.head; o.chest = w.chest; o.legs = w.legs; o.skin = w.skin; o.back = w.back; o.trail = w.trail;
    o.sprite.assign(w.sprite, strnlen(w.sprite, sizeof(w.sprite)));
    return CleanOutfit(o);
}

// A snapshot tells everything about the viewer, a lot about whoever is close to
// what they are looking at, and a little about everybody else, taking turns.
namespace {
constexpr float kNearX = 350, kNearY = 250;
constexpr size_t kNearBytes = 14, kCreatureBytes = 2;
constexpr int kItemDrop = 230;  // drops: weapons below, extras from here, 254 ammunition, 255 healing
constexpr size_t kChestsTold = 6;
int Turn(float angle) { return static_cast<int>(std::lround(angle / (2 * PI) * 256)) & 255; }
bool Around(Vector2 p, Vector2 eye, float margin = 0) { return std::fabs(p.x - eye.x) < kNearX + margin && std::fabs(p.y - eye.y) < kNearY + margin; }
}  // namespace

std::vector<uint8_t> WriteSnapshot(const Match& m, int viewer, uint32_t tick) { return WriteSnapshot(m, viewer, tick, m.fighters[std::clamp(viewer, 0, kMaxFighters - 1)].Center(), {}); }

std::vector<uint8_t> WriteSnapshot(const Match& m, int viewer, uint32_t tick, Vector2 eye, const Pings& pings) {
    Writer w;
    w.U8(static_cast<int>(net::PacketType::Snapshot));
    w.Raw(tick); w.Raw(m.time); w.U8(static_cast<int>(std::ceil(m.intro * 30)));
    w.U8((m.over ? 1 : 0) | (m.zone.shrinking ? 2 : 0) | (m.zone.phase << 2)); w.U8(m.winner < 0 ? 255 : m.winner);
    w.Raw(m.zone.radius); w.Raw(m.zone.fromRadius); w.Raw(m.zone.nextRadius); w.Raw(m.zone.timer); w.Raw(m.zone.duration);
    w.Pos(m.zone.center); w.Pos(m.zone.fromCenter); w.Pos(m.zone.nextCenter);
    for (const int ping : pings) w.U8(std::clamp(ping / 4, 0, 255));
    w.U8(static_cast<int>(m.hazard.kind) | (m.hazard.dir > 0 ? 128 : 0));
    if (m.hazard.kind != HazardKind::None) { w.U16(std::max(0.0f, m.hazard.warn) * 100); w.U16(m.hazard.left * 100); w.U16(m.hazard.total * 100); w.Pos(m.hazard.at); w.U8(m.hazard.who < 0 ? 255 : m.hazard.who); }
    // Everybody: out, alive, about to return or eliminated. Creatures: what they are.
    for (int i = 0; i < kContestants; i += 4) {
        int bits = 0;
        for (int k = 0; k < 4 && i + k < kContestants; ++k) { const Fighter& f = m.fighters[i + k]; bits |= (!f.active ? 0 : f.alive ? 1 : f.respawn > 0 ? 2 : 3) << (k * 2); }
        w.U8(bits);
    }
    for (int i = kContestants; i < kMaxFighters; i += 8) {  // which places are taken, and by what
        int bits = 0; for (int k = i; k < std::min(i + 8, kMaxFighters); ++k) if (m.fighters[k].active && m.fighters[k].alive) bits |= 1 << (k - i);
        w.U8(bits);
        for (int k = i; k < std::min(i + 8, kMaxFighters); ++k) if (bits >> (k - i) & 1) w.U8(m.fighters[k].kind);
    }
    // Private part: what only this player needs to know.
    const Fighter& v = m.fighters[std::clamp(viewer, 0, kMaxFighters - 1)];
    for (int p = 0; p < P_COUNT; p += 8) { int bits = 0; for (int k = p; k < std::min(p + 8, static_cast<int>(P_COUNT)); ++k) if (v.perks[k]) bits |= 1 << (k - p); w.U8(bits); }
    { int half = -1; for (int p = 0; p < P_COUNT; ++p) if (v.perks[p]) { if (half < 0) half = v.perks[p]; else { w.U8(half | (v.perks[p] << 4)); half = -1; } } if (half >= 0) w.U8(half); }
    w.U16(v.extraHp * 4); w.U8(static_cast<int>(v.view * 4)); w.U8(static_cast<int>(v.supportDrones * 4)); w.U8(static_cast<int>(v.rage * 10));
    for (int k = 0; k < kPockets; ++k) w.U8(v.items[k] | (std::min<int>(v.itemCount[k], 7) << 5));
    w.U8((v.burn > 0 ? 1 : 0) | (v.poison > 0 ? 2 : 0) | (v.invulnerable > 0 ? 4 : 0) | (v.adrenaline > 0 ? 8 : 0) | (v.shieldUp ? 16 : 0));
    w.Pos(v.body.pos); w.U16(v.hp * 10); w.U16(v.shield * 10);
    w.U8(v.epoch); w.U8(static_cast<int>(v.respawn * 20));
    for (int h = 0; h < 2; ++h) w.U8(v.weapons[h] < 0 ? 255 : v.weapons[h]);
    w.U8(v.hand);
    w.Raw(v.ammo[0]); w.Raw(v.ammo[1]); w.Raw(v.reserve[0]); w.Raw(v.reserve[1]); w.U8(v.lives);
    w.U16(v.reloadTime * 1000); w.U16(v.reloadTotal * 1000); w.U16(v.shieldBroken * 1000); w.U16(v.frozen * 1000);
    w.U8(static_cast<int>(v.offers.size()));
    if (!v.offers.empty()) for (uint8_t p : v.offers.front().perks) w.U8(p);
    // Chests known from the seed only need a bit; later ones travel whole.
    w.U8(static_cast<int>(m.chests.size()));
    for (size_t i = 0; i < m.chests.size(); i += 8) { int bits = 0; for (size_t k = i; k < std::min(i + 8, m.chests.size()); ++k) if (m.chests[k].open) bits |= 1 << (k - i); w.U8(bits); }
    size_t late = 0; for (const Chest& c : m.chests) late += c.late;
    w.U8(static_cast<int>(late));
    for (size_t i = m.chests.size() - late; i < m.chests.size(); ++i) w.Pos(m.chests[i].pos);
    // What waits inside the closest ones: it can be seen before opening them.
    std::vector<std::pair<float, int>> shut;
    for (size_t i = 0; i < m.chests.size(); ++i) if (!m.chests[i].open && Around(m.chests[i].pos, eye)) shut.push_back({Vector2Distance(m.chests[i].pos, eye), static_cast<int>(i)});
    std::sort(shut.begin(), shut.end()); shut.resize(std::min(shut.size(), kChestsTold));
    w.U8(static_cast<int>(shut.size()));
    for (const auto& [away, i] : shut) { w.U8(i); w.U8(m.chests[static_cast<size_t>(i)].perk); }
    std::vector<const Drop*> drops;
    for (const Drop& d : m.drops) if (Around(d.pos, eye) && drops.size() < 26) drops.push_back(&d);
    w.U8(static_cast<int>(drops.size()));
    for (const Drop* d : drops) { w.Raw(d->id); w.U8(d->weapon == -1 ? 255 : d->weapon == -2 ? 254 : d->Extra() ? kItemDrop + d->Extra() : d->weapon); w.Pos(d->pos); }
    // Score: a few fighters each time; everybody when the match is over.
    std::vector<int> turn; int people = 0;
    for (int i = 0; i < kContestants; ++i) people += m.fighters[i].active;
    const int round = static_cast<int>(tick / 2 * 6);
    if (m.over) { for (int i = 0; i < kContestants; ++i) if (m.fighters[i].active) turn.push_back(i); }
    else if (people) { turn.push_back(std::clamp(viewer, 0, kContestants - 1)); for (int k = 0; k < std::min(6, people); ++k) { int n = (round + k) % people, i = 0; for (;; ++i) if (m.fighters[i].active && n-- == 0) break; if (i != viewer) turn.push_back(i); } }
    w.U8(static_cast<int>(turn.size()));
    for (int i : turn) { const Fighter& f = m.fighters[i]; w.U8(i); w.U8(f.kills); w.U8(f.place); w.U16(f.damageDone); w.Pos(f.body.pos); }
    // And the ones on screen, closest first.
    std::vector<std::pair<float, int>> close;
    for (int i = 0; i < kMaxFighters; ++i) {
        const Fighter& f = m.fighters[i];
        if (i == viewer || !f.active || !f.alive) continue;
        if (IsGiant(f.kind)) close.push_back({-1.0f, i}); else if (Around(f.Center(), eye)) close.push_back({Vector2Distance(f.Center(), eye), i});
    }
    std::sort(close.begin(), close.end());
    const size_t room = w.bytes.size() + 1 < net::MAX_SNAPSHOT_BYTES ? (net::MAX_SNAPSHOT_BYTES - w.bytes.size() - 1) : 0;
    { size_t used = 0, n = 0; while (n < close.size() && used + kNearBytes + kCreatureBytes <= room) { used += kNearBytes + (close[n].second >= kContestants ? kCreatureBytes : 0); ++n; } close.resize(n); }
    w.U8(static_cast<int>(close.size()));
    for (const auto& [distance, i] : close) {
        const Fighter& f = m.fighters[i];
        w.U8(i);
        w.U8((f.shieldUp ? 4 : 0) | (f.body.onGround ? 8 : 0) | (f.body.climbing ? 16 : 0) | (f.body.facing > 0 ? 32 : 0) | (f.body.dashTime > 0 ? 128 : 0));
        w.U8((f.burn > 0 ? 1 : 0) | (f.poison > 0 ? 2 : 0) | (f.frozen > 0 ? 4 : 0) | (f.invulnerable > 0 ? 8 : 0) | (f.adrenaline > 0 ? 16 : 0) | (f.reloadTime > 0 ? 32 : 0) | (f.stats.shieldSpikes > 0 ? 64 : 0) | (f.stats.dashFire ? 128 : 0));
        w.Pos(f.body.pos);
        w.Raw(static_cast<int8_t>(std::clamp(f.body.vel.x / 8, -127.0f, 127.0f))); w.Raw(static_cast<int8_t>(std::clamp(f.body.vel.y / 8, -127.0f, 127.0f)));
        const Vector2 from = IsGiant(f.kind) ? f.Heart() : f.Center();
        w.Raw(static_cast<uint8_t>(Turn(std::atan2(f.aim.y - from.y, f.aim.x - from.x))));
        w.U8(static_cast<int>(std::ceil(f.hp / std::max(1.0f, f.stats.maxHp) * 255))); w.U8(static_cast<int>(f.shield / std::max(1.0f, f.stats.shieldMax) * 255));
        w.U8(f.WeaponId()); w.U8(std::min(63, static_cast<int>(f.stats.shieldSize * 16 + .5f)) | (std::min(3, f.stats.drones + (f.supportDrones > 0 ? 2 : 0)) << 6));
        if (i >= kContestants) { w.U8(f.going); w.U8(static_cast<int>(std::lround(f.scale * 16))); }
    }
    return w.bytes;
}

bool ReadSnapshot(Match& m, int me, const std::vector<uint8_t>& bytes, uint32_t& lastTick, Pings* pings) {
    Reader r(bytes);
    if (r.U8() != static_cast<int>(net::PacketType::Snapshot)) return false;
    const uint32_t tick = r.Raw<uint32_t>();
    if (!r.ok || (lastTick && static_cast<int32_t>(tick - lastTick) <= 0)) return false;
    m.tracks.resize(kMaxFighters);
    const double now = tick / 60.0;
    m.time = r.Real(); m.intro = r.U8() / 30.0f;
    const int flags = r.U8(), winner = r.U8();
    m.over = flags & 1; m.zone.shrinking = (flags & 2) != 0; m.zone.phase = flags >> 2; m.winner = winner < kContestants ? winner : -1;
    m.zone.radius = r.Real(); m.zone.fromRadius = r.Real(); m.zone.nextRadius = r.Real(); m.zone.timer = r.Real(); m.zone.duration = std::max(.01f, r.Real());
    m.zone.center = r.Pos(); m.zone.fromCenter = r.Pos(); m.zone.nextCenter = r.Pos();
    for (size_t s = 0; s < Pings{}.size(); ++s) { const int ping = r.U8() * 4; if (pings) (*pings)[s] = ping; }
    const int hazard = r.U8(); m.hazard = {}; m.hazard.dir = hazard & 128 ? 1 : -1;
    if (hazard & 127) {
        m.hazard.kind = static_cast<HazardKind>(std::min(hazard & 127, static_cast<int>(HazardKind::Count) - 1));
        m.hazard.warn = r.U16() / 100; m.hazard.left = r.U16() / 100; m.hazard.total = std::max(.1f, r.U16() / 100); m.hazard.at = r.Pos();
        const int who = r.U8(); m.hazard.who = who < kContestants ? who : -1;
    }
    for (int i = 0; i < kContestants && r.ok; i += 4) {
        const int bits = r.U8();
        for (int k = 0; k < 4 && i + k < kContestants; ++k) {
            Fighter& f = m.fighters[i + k]; const int state = (bits >> (k * 2)) & 3; const bool alive = state == 1;
            if (alive != f.alive) { m.tracks[static_cast<size_t>(i + k)].count = 0; if (i + k != me) f.hidden = true; }
            f.active = state != 0; f.alive = alive; f.respawn = state == 2 ? std::max(f.respawn, .1f) : 0;
        }
    }
    for (int i = kContestants; i < kMaxFighters && r.ok; i += 8) {
        const int bits = r.U8();
        for (int k = 0; k < 8 && i + k < kMaxFighters; ++k) {
            Fighter& f = m.fighters[i + k]; const int kind = bits >> k & 1 ? std::min(r.U8(), static_cast<int>(K_COUNT) - 1) : 0;
            if (!kind) { f.active = f.alive = false; continue; }
            if (f.active && f.kind == kind) continue;
            f = Fighter{}; f.active = f.alive = true; f.hidden = true; m.MakeCreature(f, kind); m.tracks[static_cast<size_t>(i + k)].count = 0;
        }
    }
    if (!r.ok) return false;
    Fighter& v = m.fighters[std::clamp(me, 0, kContestants - 1)];
    PerkStacks perks{};
    { std::vector<int> owned; for (int p = 0; p < P_COUNT; p += 8) { const int bits = r.U8(); for (int k = p; k < std::min(p + 8, static_cast<int>(P_COUNT)); ++k) if (bits >> (k - p) & 1) owned.push_back(k); }
      for (size_t k = 0; k < owned.size(); k += 2) { const int b = r.U8(); perks[static_cast<size_t>(owned[k])] = b & 15; if (k + 1 < owned.size()) perks[static_cast<size_t>(owned[k + 1])] = b >> 4; } }
    const float extraHp = r.U16() / 4;
    if (perks != v.perks || extraHp != v.extraHp || v.stats.maxHp <= 0) { v.perks = perks; v.extraHp = extraHp; m.SetStats(std::clamp(me, 0, kContestants - 1)); }
    v.view = r.U8() / 4.0f; v.supportDrones = r.U8() / 4.0f; v.rage = r.U8() / 10.0f;
    for (int k = 0; k < kPockets; ++k) { const int b = r.U8(); v.items[k] = static_cast<uint8_t>((b & 31) < I_COUNT ? b & 31 : 0); v.itemCount[k] = static_cast<uint8_t>(b >> 5); }
    const int state = r.U8();
    v.burn = state & 1 ? .2f : 0; v.poison = state & 2 ? .2f : 0; v.invulnerable = state & 4 ? .2f : 0; v.adrenaline = state & 8 ? .2f : 0; v.shieldUp = (state & 16) != 0;
    v.net = r.Pos();  // only used when the host moves us
    v.hp = r.U16() / 10; v.shield = r.U16() / 10; v.hidden = false;
    v.epoch = static_cast<uint8_t>(r.U8()); const float respawn = r.U8() / 20.0f; v.respawn = respawn;
    for (int h = 0; h < 2; ++h) { const int id = r.U8(); v.weapons[h] = static_cast<int16_t>(id < kWeaponCount ? id : -1); }
    v.weapons[0] = std::max<int16_t>(v.weapons[0], 0);
    v.hand = static_cast<uint8_t>(r.U8() & 1); if (v.weapons[v.hand] < 0) v.hand = 0;
    v.ammo[0] = r.Raw<int16_t>(); v.ammo[1] = r.Raw<int16_t>(); v.reserve[0] = r.Raw<int16_t>(); v.reserve[1] = r.Raw<int16_t>(); v.lives = static_cast<uint8_t>(r.U8());
    v.reloadTime = r.U16() / 1000; v.reloadTotal = std::max(.01f, r.U16() / 1000); v.shieldBroken = r.U16() / 1000; v.frozen = r.U16() / 1000;
    const int offers = std::min(r.U8(), 8);
    v.offers.assign(static_cast<size_t>(offers), Offer{{P_COUNT, P_COUNT, P_COUNT}});
    if (offers) for (uint8_t& p : v.offers.front().perks) p = static_cast<uint8_t>(std::min<int>(r.U8(), P_COUNT));
    const size_t chests = static_cast<size_t>(r.U8());
    std::vector<bool> open(chests);
    for (size_t i = 0; i < chests; i += 8) { const int bits = r.U8(); for (size_t k = i; k < std::min(i + 8, chests); ++k) open[k] = (bits >> (k - i)) & 1; }
    const size_t late = std::min(static_cast<size_t>(r.U8()), chests);
    for (size_t i = 0; i < late && r.ok; ++i) { const Vector2 p = r.Pos(); if (chests - late + i == m.chests.size()) m.chests.push_back({p, Rarity::Legendary, false, 0, true}); }
    for (size_t i = 0; i < std::min(chests, m.chests.size()); ++i) { if (!open[i]) m.chests[i].openTime = 0; m.chests[i].open = open[i]; m.chests[i].perk = P_COUNT; }
    const int shut = r.U8();
    for (int k = 0; k < shut && r.ok; ++k) { const size_t i = static_cast<size_t>(r.U8()); const int perk = r.U8(); if (i < m.chests.size() && perk < P_COUNT) m.chests[i].perk = static_cast<uint8_t>(perk); }
    const int drops = r.U8(); std::vector<Drop> next;
    for (int i = 0; i < drops && r.ok; ++i) {
        Drop d; d.id = r.Raw<uint16_t>(); const int weapon = r.U8(); d.weapon = weapon < kWeaponCount ? static_cast<int16_t>(weapon) : weapon == 254 ? int16_t{-2} : weapon > kItemDrop && weapon < kItemDrop + I_COUNT ? Drop::OfItem(weapon - kItemDrop) : int16_t{-1}; d.pos = r.Pos();
        for (const Drop& old : m.drops) if (old.id == d.id) d.age = old.age;
        next.push_back(d);
    }
    const int scores = r.U8();
    for (int k = 0; k < scores && r.ok; ++k) {
        const int i = r.U8(); if (i >= kContestants) return false;
        Fighter& f = m.fighters[i]; f.kills = r.U8(); f.place = r.U8(); f.damageDone = r.U16(); const Vector2 pos = r.Pos();
        if (i != me && f.hidden) f.body.pos = f.net = pos;
    }
    const int close = r.U8(); Mask seen;
    for (int k = 0; k < close && r.ok; ++k) {
        const int i = r.U8(), s = r.U8(), e = r.U8(); if (i >= kMaxFighters) return false;
        Track::Point p; p.time = now; p.flags = static_cast<uint8_t>(s); p.pos = r.Pos();
        p.vel.x = r.Raw<int8_t>() * 8.0f; p.vel.y = r.Raw<int8_t>() * 8.0f; p.angle = r.U8() * 2 * PI / 256;
        const float hp = r.U8() / 255.0f, shield = r.U8() / 255.0f; const int weapon = std::min(r.U8(), kWeaponCount - 1), extra = r.U8();
        const int going = i >= kContestants ? r.U8() : 255; const float scale = i >= kContestants ? r.U8() / 16.0f : 1;
        Fighter& f = m.fighters[i];
        if (!r.ok || i == me || !f.active || !f.alive) continue;
        seen.set(static_cast<size_t>(i));
        Track& track = m.tracks[static_cast<size_t>(i)];
        if (f.hidden) { track.count = 0; f.body.pos = p.pos; f.hidden = false; }
        track.Add(p); f.net = p.pos;
        f.hp = hp * f.stats.maxHp; f.shield = shield * f.stats.shieldMax; f.shieldUp = (s & 4) != 0;
        f.burn = e & 1 ? .2f : 0; f.poison = e & 2 ? .2f : 0; f.frozen = e & 4 ? .2f : 0; f.invulnerable = e & 8 ? .2f : 0; f.adrenaline = e & 16 ? .2f : 0;
        f.stats.shieldSpikes = e & 64 ? 1.0f : 0; f.stats.dashFire = (e & 128) != 0; f.stats.shieldSize = (extra & 63) / 16.0f; f.stats.drones = extra >> 6;
        f.reloadTime = e & 32 ? .3f : 0; f.reloadTotal = .6f;
        f.hand = 0; f.weapons[0] = static_cast<int16_t>(weapon);
        if (i >= kContestants) { f.going = static_cast<uint8_t>(going); f.scale = std::max(.4f, scale); }
    }
    if (!r.ok) return false;
    for (int i = 0; i < kMaxFighters; ++i) if (i != me && !seen[static_cast<size_t>(i)]) m.fighters[i].hidden = true;
    m.drops = std::move(next);
    lastTick = tick;
    return true;
}

// Distant noise stays at home: with a hundred fighters it would fill the line.
static bool Matters(const Event& e, int viewer, Vector2 eye) {
    if (e.a == viewer) return e.type != EventType::Body;  // our own steps were already seen here
    switch (e.type) {
        case EventType::Impulse: return false;    // only its target needs it
        case EventType::Kill: case EventType::ChestOpen: case EventType::ZonePhase: case EventType::Hazard: case EventType::Dig: case EventType::Warn: case EventType::Attack: case EventType::Announce: case EventType::Step: return true;
        case EventType::Respawn: return e.a >= kContestants || Around(e.pos, eye);
        case EventType::Hit: case EventType::Block: return e.b == viewer || Around(e.pos, eye);
        case EventType::Blast: return Around(e.pos, eye, 60 + e.value);
        case EventType::Meteor: case EventType::ShotEnd: return Around(e.pos, eye, 260);
        case EventType::Beam: { const Vector2 middle = Vector2Lerp(e.pos, e.vel, .5f); return Around(middle, eye, Vector2Distance(e.pos, e.vel) * .5f); }
        case EventType::ShotSpawn: {  // will it pass near what they see?
            const Vector2 way = Vector2Scale(e.vel, e.value); const float len = std::max(1.0f, Vector2LengthSqr(way));
            const float t = std::clamp(Vector2DotProduct(Vector2Subtract(eye, e.pos), way) / len, 0.0f, 1.0f);
            return Around(e.pos, eye) || Around(Vector2Add(e.pos, Vector2Scale(way, t)), eye);
        }
        default: return Around(e.pos, eye);
    }
}

std::vector<uint8_t> WriteEvents(const std::vector<Event>& events, int viewer, Vector2 eye) {
    Writer w; w.U8(static_cast<int>(net::PacketType::Events));
    for (const Event& e : events) {
        if (!Matters(e, viewer, eye)) continue;
        w.U8(static_cast<int>(e.type)); w.U8(e.a); w.U8(e.b); w.U8(e.c); w.Raw(e.id); w.Raw(e.extra); w.U8(e.d); w.Pos(e.pos); w.Way(e.vel); w.Raw(e.value);
    }
    if (w.bytes.size() == 1) w.bytes.clear();
    return w.bytes;
}

bool ReadEvents(const std::vector<uint8_t>& bytes, std::vector<Event>& out) {
    if (bytes.empty() || (bytes.size() - 1) % kEventBytes) return false;
    Reader r(bytes);
    if (r.U8() != static_cast<int>(net::PacketType::Events)) return false;
    while (!r.Done()) {
        Event e; const int type = r.U8();
        e.a = static_cast<uint8_t>(r.U8()); e.b = static_cast<uint8_t>(r.U8()); e.c = static_cast<uint8_t>(r.U8());
        e.id = r.Raw<uint16_t>(); e.extra = r.Raw<uint16_t>(); e.d = static_cast<uint8_t>(r.U8()); e.pos = r.Pos(); e.vel = r.Way(); e.value = r.Real();
        // Reject anything that later code would use as an index.
        if (!r.ok || type > static_cast<int>(EventType::Step)) return false;
        e.type = static_cast<EventType>(type);
        if (e.type == EventType::Meteor && e.b > 6 && e.b != 255) return false;
        if (e.type != EventType::ZonePhase && e.a >= kMaxFighters && !((e.type == EventType::Blast || e.type == EventType::Beam) && e.a == 255)) return false;
        if (e.type == EventType::Announce && e.a >= static_cast<int>(News::Count)) return false;
        if (e.type == EventType::Announce && (e.a == static_cast<int>(News::BossDown) || e.a == static_cast<int>(News::EventBoss)) && e.c >= K_COUNT) return false;
        if (e.type == EventType::UseItem && e.b >= I_COUNT) return false;
        if ((e.type == EventType::Attack || e.type == EventType::Warn) && e.b >= S_COUNT) return false;
        if (e.type == EventType::Beam && e.b != 255 && e.b >= kShotKinds) return false;
        if (e.type == EventType::Hazard && e.a >= static_cast<int>(HazardKind::Count)) return false;
        if (e.type == EventType::Step && e.b >= kWeaponCount) return false;
        if (e.type == EventType::ShotSpawn && e.b >= kShotKinds) return false;
        if (e.type == EventType::Pickup && e.b >= (e.c == 1 ? static_cast<int>(I_COUNT) : kWeaponCount) && e.b < 254) return false;
        if (e.type == EventType::PerkTaken && e.b >= P_COUNT) return false;
        if (e.type == EventType::ComboUnlocked && e.b >= C_COUNT) return false;
        if (e.type == EventType::Kill && ((e.b != 255 && e.b >= kMaxFighters) || (e.c != 255 && e.c >= kShotKinds) || (e.a >= kContestants && e.id >= K_COUNT))) return false;
        if (e.type == EventType::Hit && e.b != 255 && e.b >= kMaxFighters) return false;
        if (e.type == EventType::ShotSpawn && ((e.c >> 2) & 7) > static_cast<int>(Element::Poison)) return false;
        out.push_back(e);
    }
    return true;
}

void Session::StartOffline(const Arena& arena, const MatchConfig& config, const Identity& me) {
    Leave();
    MatchConfig play = config; play.intro = intro;
    match.Start(arena, play, {PlayerEntry{me.name, me.outfit, me.color, true}});
    me_ = 0; playing_ = started = true; accumulator_ = 0;
}

bool Session::Open(const Identity& me, uint16_t port) {
    Leave();
    identity_ = me;
    auto host = std::make_unique<net::NetHost>();
    host->SetHostName(me.name); host->SetHostColor(me.color); host->SetHostOutfit(ToWire(me.outfit));
    bool open = host->Start(port);
    // With a room code the exact port does not matter: use the next free one.
    for (uint16_t next = 1; !open && port && next < 8; ++next) open = host->Start(static_cast<uint16_t>(port + next));
    if (!open) { error_ = host->GetLastError(); return false; }
    if (useRooms) host->OpenRoom(services);
    host_ = std::move(host); mode_ = Mode::Host; me_ = 0;
    SetLobby(lobby_);
    return true;
}

bool Session::Join(const std::string& address, uint16_t port, const Identity& me) {
    Leave();
    identity_ = me;
    auto client = std::make_unique<net::NetClient>();
    if (!client->BeginConnect(address, port)) { error_ = client->GetLastError(); return false; }
    client_ = std::move(client); mode_ = Mode::Client; joined_ = false;
    return true;
}

bool Session::JoinRoom(const std::string& code, const Identity& me) {
    Leave();
    identity_ = me;
    auto client = std::make_unique<net::NetClient>();
    if (!client->BeginRoom(code, services)) { error_ = client->GetLastError(); return false; }
    client_ = std::move(client); mode_ = Mode::Client; joined_ = false;
    return true;
}

bool Session::JoinServer(const std::string& address, uint16_t port, const Identity& me, net::Want want, GameMode mode, const std::string& code) {
    if (!Join(address, port, me)) return false;
    want_ = want; wantMode_ = mode; wantCode_ = code;
    return true;
}

bool Session::Boss() const {
    if (host_) return true;
    if (!client_ || Kind() != net::RoomKind::Private) return false;
    return client_->GetLobbyInfo().leader == client_->GetLobbyInfo().yourSlot;
}

float Session::Wait() const {
    if (!client_ || !client_->GetLobbyInfo().wait) return 0;
    return std::max(.01f, client_->GetLobbyInfo().wait - client_->LobbyAge());
}

void Session::SendOrder(net::OrderKind what, const MatchConfig& c, int slot) {
    net::NetOrder o; o.what = static_cast<uint8_t>(what); o.slot = static_cast<uint8_t>(slot);
    o.arena = WireArena(c.arena); o.skill = static_cast<uint8_t>(c.skill); o.fighters = static_cast<uint8_t>(c.totalFighters); o.mode = ModeByte(c);
    client_->SendOrder(o);
}
void Session::Report(int slot) { if (client_ && Kind() != net::RoomKind::Friend) { SendOrder(net::OrderKind::Report, lobby_, slot); reported |= 1u << slot; } }

void Session::Leave() {
    want_ = net::Want::None; wantCode_.clear(); muted.clear(); reported = 0;
    if (host_) host_->Stop();
    if (client_) client_->Disconnect(false);
    host_.reset(); client_.reset();
    mode_ = Mode::Offline; playing_ = started = false; inMatch_ = {}; events.clear(); chat.clear();
    hasCustom_ = false; arenaSent_ = {};
}

// Arenas from the editor only exist on the host: send them to whoever lacks them.
void Session::SendArena() {
    if (!host_ || lobby_.arena < kArenaCount || lobby_.arena >= static_cast<int>(arenas_.size())) return;
    std::array<bool, net::MAX_PLAYERS> here{};
    for (const auto& p : host_->GetPlayers()) {
        here[p.slot] = true;
        if (arenaSent_[p.slot] == lobby_.arena + 1) continue;
        arenaSent_[p.slot] = lobby_.arena + 1;
        const std::string text = EncodeArena(arenas_[lobby_.arena]);
        std::vector<uint8_t> bytes{static_cast<uint8_t>(net::PacketType::ArenaData)};
        bytes.insert(bytes.end(), text.begin(), text.end());
        host_->SendTo(p.slot, bytes, true);
    }
    for (int s = 0; s < net::MAX_PLAYERS; ++s) if (!here[s]) arenaSent_[s] = 0;
}

void Session::SetLobby(const MatchConfig& c) {
    lobby_ = c;
    if (client_ && Boss()) SendOrder(net::OrderKind::Options, c);
    if (!host_) return;
    SendArena();
    host_->SetLobbyOptions(WireArena(c.arena), static_cast<uint8_t>(c.skill), static_cast<uint8_t>(c.totalFighters), ModeByte(c), playing_);
    host_->BroadcastLobbyUpdate();
}

void Session::HostStart(const MatchConfig& config) {
    if (client_ && Boss()) { SendOrder(net::OrderKind::Start, config); return; }
    if (!host_ || config.arena >= static_cast<int>(arenas_.size())) return;
    lobby_ = config;
    MatchConfig play = config; Rng rng(config.seed); play.intro = intro;
    if (play.arena < 0) play.arena = AnyArena(play.mode, rng, lastArena_);
    lastArena_ = play.arena;
    if (const int n = host_->GetPlayerCount(), places = MostFighters(play.mode); IsSmall(play.mode) && n > places) {  // take turns
        play.seed = std::max(play.seed, 1000u); play.seed += static_cast<uint32_t>((turn_ % n - static_cast<int>(play.seed % static_cast<uint32_t>(n)) + n) % n); turn_ = (turn_ + places) % n;
    }
    std::vector<PlayerEntry> people(net::MAX_PLAYERS);
    people[0] = {identity_.name, identity_.outfit, identity_.color, true};
    inMatch_ = {}; inMatch_[0] = true;
    for (const auto& p : host_->GetPlayers()) { people[p.slot] = {p.name, FromWire(p.outfit), p.colorIdx, true}; inMatch_[p.slot] = true; }
    match.Start(arenas_[play.arena], play, people);
    net::NetGameStart start;
    start.arena = WireArena(play.arena); start.skill = static_cast<uint8_t>(config.skill); start.fighters = static_cast<uint8_t>(config.totalFighters); start.mode = ModeByte(config); start.seed = play.seed;
    me_ = 0; playing_ = started = true; accumulator_ = 0; events.clear();
    SetLobby(config);  // names and slots arrive before the start
    host_->BroadcastGameStart(start);
}

void Session::BackToLobby() {
    if (client_) { if (Boss()) SendOrder(net::OrderKind::Lobby, lobby_); return; }
    playing_ = false; inMatch_ = {};
    if (host_) SetLobby(lobby_);
}

bool Session::Connecting() const { return client_ && (client_->GetState() == net::ClientState::Connecting || client_->GetState() == net::ClientState::AwaitingLobby); }
bool Session::InLobby() const { return host_ != nullptr || (client_ && client_->HasLobbyInfo() && !Connecting()); }
int Session::Ping() const { return client_ ? client_->GetRtt() : 0; }
int Session::PingOf(int slot) const {
    if (slot < 0 || slot >= net::MAX_PLAYERS) return 0;
    if (host_) return slot ? host_->GetRtt(slot) : 0;
    return slot == me_ ? Ping() : pings_[static_cast<size_t>(slot)];
}
int Session::Quality(int slot) const {
    const float rough = host_ ? static_cast<float>(host_->GetJitter(slot)) : slot == me_ ? std::max(client_ ? static_cast<float>(client_->GetJitter()) : 0.0f, late_ * 1000) : 0;
    const float bad = static_cast<float>(PingOf(slot)) + rough * 2;
    return client_ && playing_ && slot == me_ && sinceSnapshot_ > .6f ? 0 : bad < 90 ? 3 : bad < 190 ? 2 : 1;
}

net::NetLobbyUpdate Session::Lobby() const {
    if (client_) return client_->GetLobbyInfo();
    net::NetLobbyUpdate u;
    if (!host_) return u;
    auto copy = [](char (&dest)[24], const std::string& s) { std::memset(dest, 0, sizeof(dest)); std::strncpy(dest, s.c_str(), sizeof(dest) - 1); };
    u.playerCount = static_cast<uint8_t>(host_->GetPlayerCount()); u.activePlayerMask = 1; u.inMatch = playing_;
    u.arena = lobby_.arena < 0 ? static_cast<uint8_t>(net::RANDOM_ARENA) : static_cast<uint8_t>(lobby_.arena); u.skill = static_cast<uint8_t>(lobby_.skill); u.fighters = static_cast<uint8_t>(lobby_.totalFighters); u.mode = ModeByte(lobby_);
    copy(u.names[0], identity_.name); u.colors[0] = identity_.color; u.outfits[0] = ToWire(identity_.outfit);
    for (const auto& p : host_->GetPlayers()) { u.activePlayerMask |= static_cast<uint16_t>(1u << p.slot); copy(u.names[p.slot], p.name); u.colors[p.slot] = p.colorIdx; u.outfits[p.slot] = p.outfit; }
    return u;
}

void Session::Chat(const std::string& text) {
    if (text.empty()) return;
    chat.push_back({identity_.name, text});
    if (host_) host_->BroadcastChat(identity_.name, text);
    if (client_) client_->SendChatMessage(text);
}

void Session::Poll() {
    if (host_) {
        host_->Poll();
        SendArena();
        chat.insert(chat.end(), host_->GetPendingChats().begin(), host_->GetPendingChats().end()); host_->ClearPendingChats();
        for (int s = 1; s < net::MAX_PLAYERS; ++s) {
            if (!playing_ || !inMatch_[s]) continue;
            const auto& people = host_->GetPlayers();
            if (std::none_of(people.begin(), people.end(), [s](const net::ConnectedPlayer& p) { return p.slot == s; })) {
                inMatch_[s] = false;
                chat.push_back({"Coliseo", match.fighters[s].name + " se desconectó"});
                match.Retire(s);
            }
        }
    }
    if (!client_) return;
    client_->Poll();
    if (client_->GetState() == net::ClientState::AwaitingLobby && !joined_) { client_->SendJoinInfo(identity_.name, identity_.color, ToWire(identity_.outfit), want_, static_cast<uint8_t>(wantMode_), wantCode_); joined_ = true; }
    for (const auto& line : client_->GetPendingChats()) if (!muted.count(line.sender)) chat.push_back(line);
    client_->ClearPendingChats();
    if (InLobby() && !playing_) me_ = client_->GetLobbyInfo().yourSlot;
    std::string text;
    if (client_->TakeArenaData(text) && DecodeArena(text, custom_)) { hasCustom_ = true; ++hostArenaVersion; }
    net::NetGameStart start;
    while (client_->TakeGameStart(start)) {
        const auto& lobby = client_->GetLobbyInfo();
        const bool own = start.arena == net::CUSTOM_ARENA;
        if (own ? !hasCustom_ : start.arena >= kArenaCount) { error_ = "No llegó el mapa del anfitrión. Vuelve a entrar"; Leave(); return; }
        const Arena& arena = own ? custom_ : arenas_[start.arena];
        MatchConfig config; config.arena = start.arena; config.seed = start.seed; config.skill = static_cast<BotSkill>(std::min<int>(start.skill, 2)); config.totalFighters = start.fighters; ReadMode(start.mode, config);
        config.intro = true;  // the first news of the host says how much is left
        std::vector<PlayerEntry> people(net::MAX_PLAYERS);
        for (int i = 0; i < net::MAX_PLAYERS; ++i) if ((lobby.activePlayerMask >> i) & 1) people[i] = {lobby.names[i], FromWire(lobby.outfits[i]), lobby.colors[i], true};
        match.Start(arena, config, people, true);
        me_ = lobby.yourSlot; playing_ = started = true; accumulator_ = 0; lastSnapshot_ = 0; snapshotsSeen = 0; moves_ = {}; epoch_ = 0; events.clear();
        local_ = clock_ = 0; ahead_ = -1e9; late_ = 0; sinceSnapshot_ = 0; pings_ = {}; watch = -1; still_ = true;
        for (int i = 0; i < kMaxFighters; ++i) match.fighters[i].net = match.fighters[i].body.pos;
    }
    if (client_->GetState() == net::ClientState::Disconnected) { error_ = client_->GetLastError(); Leave(); return; }
    if (playing_ && !client_->GetLobbyInfo().inMatch) playing_ = false;  // the host closed the results
    if (!playing_) return;

    std::vector<uint8_t> bytes;
    while (client_->TakeEvents(bytes)) {
        const size_t first = events.size();
        if (!ReadEvents(bytes, events)) { events.resize(first); continue; }
        for (size_t i = first; i < events.size(); ++i) {
            const Event& e = events[i]; Body& mine = match.fighters[me_].body;
            if (e.type == EventType::ShotSpawn) { match.SpawnReplicaShot(e); match.fighters[e.a].muzzle = (e.c & 3) ? 0 : .06f; }
            else if (e.type == EventType::ShotEnd) match.EndReplicaShot(e.id);
            else if (e.type == EventType::Dig) match.BreakTiles(e.pos, e.id | (static_cast<uint32_t>(e.extra) << 16), e.a != 0);
            else if (e.type == EventType::Hit) match.fighters[e.a].hurt = .16f;
            else if (e.type == EventType::Impulse) { if (e.b == 1) mine.vel.y = e.vel.y; else mine.vel = Vector2Add(mine.vel, e.vel); }
            else if (e.type == EventType::ChestOpen && e.b < match.chests.size()) match.chests[e.b].openTime = 0;
        }
    }
    while (client_->TakeSnapshot(bytes)) {
        if (!ReadSnapshot(match, me_, bytes, lastSnapshot_, &pings_)) continue;
        ++snapshotsSeen; sinceSnapshot_ = 0;
        // The packet that travelled fastest says what time it is at the host;
        // the slower ones, how long to wait before drawing so none is missed.
        const double ahead = lastSnapshot_ / 60.0 - local_;
        ahead_ = std::max(ahead_ - .0004, ahead);
        const float late = static_cast<float>(ahead_ - ahead);
        late_ = late > late_ ? late_ + (late - late_) * .35f : late_ + (late - late_) * .012f;
    }
}

// What is on screen: between the last two steps, however fast the display is.
void Session::BeginPicture() {
    const float t = std::clamp(accumulator_ / kStep, 0.0f, 1.0f);
    if (still_ || !playing_) return;
    pictured_ = true;
    for (int i = 0; i < kMaxFighters; ++i) {
        Vector2& p = match.fighters[i].body.pos; real_[static_cast<size_t>(i)] = p;
        const Vector2 from = before_[static_cast<size_t>(i)];
        if (Vector2DistanceSqr(from, p) < 40 * 40) p = Vector2Lerp(from, p, t);
    }
    for (Shot& s : match.shots) if (!s.stuck) s.pos = Vector2Subtract(s.pos, Vector2Scale(s.vel, kStep * (1 - t)));
}
void Session::EndPicture() {
    if (!pictured_) return;
    pictured_ = false;
    const float t = std::clamp(accumulator_ / kStep, 0.0f, 1.0f);
    for (int i = 0; i < kMaxFighters; ++i) match.fighters[i].body.pos = real_[static_cast<size_t>(i)];
    for (Shot& s : match.shots) if (!s.stuck) s.pos = Vector2Add(s.pos, Vector2Scale(s.vel, kStep * (1 - t)));
}

void Session::Update(const FighterInput& input, float dt) {
    if (!playing_) return;
    accumulator_ = std::min(accumulator_ + dt, .25f); local_ += dt; sinceSnapshot_ += dt;
    while (accumulator_ >= kStep && playing_) {
        accumulator_ -= kStep;
        for (int i = 0; i < kMaxFighters; ++i) before_[static_cast<size_t>(i)] = match.fighters[i].body.pos;
        still_ = false;
        if (mode_ == Mode::Client) StepClient(input); else Step(input);
    }
}

void ReadInput(const net::NetPlayerInput& n, FighterInput& f) {
    f.remote = true;
    f.move = n.move / 100.0f; f.jump = n.flags & net::IN_JUMP; f.down = (n.flags & net::IN_DOWN) != 0; f.dash = (n.flags & net::IN_DASH) != 0;
    f.fire = (n.flags & net::IN_FIRE) != 0; f.shield = (n.flags & net::IN_SHIELD) != 0; f.ground = (n.flags & net::IN_GROUND) != 0; f.dashing = (n.flags & net::IN_DASHING) != 0; f.climbing = (n.flags & net::IN_CLIMB) != 0;
    f.aim = {n.aimX, n.aimY}; f.interact = n.interact; f.pick = n.pick; f.swap = n.swap; f.reload = n.reload; f.choose = n.choose; f.choice = n.choice; f.use = n.use; f.pocket = n.extra & 3; f.choiceHand = n.extra >> 2 & 1;
    f.sequence = n.sequence; f.epoch = n.epoch; f.pos = {n.posX, n.posY}; f.vel = {n.velX, n.velY};
    std::copy(std::begin(n.moves), std::end(n.moves), f.moves.begin());
}

void Session::Step(const FighterInput& mine) {
    std::array<FighterInput, kMaxFighters> in{};
    in[0] = mine;
    if (host_) for (const auto& p : host_->GetPlayers()) {
        if (!inMatch_[p.slot]) continue;
        FighterInput& f = in[p.slot];
        f.remote = true;
        if (!p.hasInput) { f.epoch = static_cast<uint8_t>(match.fighters[p.slot].epoch + 1); f.aim = match.fighters[p.slot].aim; continue; }
        ReadInput(p.lastInput, f);
    }
    match.Step(in, kStep);
    ++tick_;
    if (host_) {
        if (tick_ % 30 == 0) for (int s = 1; s < net::MAX_PLAYERS; ++s) { pings_[static_cast<size_t>(s)] = host_->GetRtt(s); match.lag[static_cast<size_t>(s)] = inMatch_[s] ? std::min(.2f, .07f + host_->GetRtt(s) / 2000.0f) : 0; }
        for (int s = 1; s < net::MAX_PLAYERS; ++s) {
            if (!inMatch_[s]) continue;
            // Eliminated people report the place they are watching.
            const Fighter& f = match.fighters[s]; const Vector2 told = in[static_cast<size_t>(s)].pos;
            const Vector2 eye = !f.alive && std::isfinite(told.x) && std::isfinite(told.y) && Vector2LengthSqr(told) > 1 ? told : f.Center();
            if (!match.events.empty()) host_->SendTo(s, WriteEvents(match.events, s, eye), true);
            if (tick_ % 2 == 0) host_->SendTo(s, WriteSnapshot(match, s, tick_, eye, pings_), false);
        }
        host_->Flush();
    }
    events.insert(events.end(), match.events.begin(), match.events.end());
    match.ClearEvents();
}

void Session::StepClient(const FighterInput& mine) {
    match.StepReplica(kStep);
    Fighter& f = match.fighters[me_];
    if (f.epoch != epoch_) { epoch_ = f.epoch; f.body = {}; f.body.pos = f.net; }
    f.aim = mine.aim;
    if (f.alive && !match.over && match.intro <= 0) {
        const Stats moving = match.MovingStats(me_);
        const float slow = (f.frozen > 0 ? .5f : 1.0f) * (f.shieldUp ? .72f : 1.0f);
        const uint32_t ev = MoveBody(match.map, f.body, mine, moving, slow, kStep);
        constexpr uint32_t bits[6] = {BE_Jump | BE_WallJump, BE_AirJump, BE_Dash, BE_Land, BE_Pad, BE_Lava};
        for (int i = 0; i < 6; ++i) if (ev & bits[i]) ++moves_[i];
        if (ev) events.push_back({EventType::Body, static_cast<uint8_t>(me_), static_cast<uint8_t>(ev), 0, 0, f.Center(), {}, 0, 0});
    }
    // The others: where they were a moment ago, which is already known. The
    // moment is as short as the connection allows and changes little by little.
    const double target = local_ - accumulator_ + ahead_ - std::clamp(.038f + late_ * 1.15f, .045f, .3f), off = target - clock_;
    if (std::fabs(off) > .4) clock_ = target; else clock_ += kStep * std::clamp(1 + off * 2.5, .85, 1.15);
    for (int i = 0; i < kMaxFighters; ++i) {
        Fighter& o = match.fighters[i]; Track::Point p;
        if (i == me_ || !o.active || !o.alive || o.hidden || static_cast<size_t>(i) >= match.tracks.size() || !match.tracks[static_cast<size_t>(i)].At(clock_, p)) continue;
        o.body.pos = p.pos; o.body.vel = p.vel;
        o.body.onGround = (p.flags & 8) != 0; o.body.climbing = (p.flags & 16) != 0; o.body.facing = p.flags & 32 ? 1 : -1; o.body.dashTime = p.flags & 128 ? .1f : 0;
        const Vector2 c = IsGiant(o.kind) ? o.Heart() : o.Center();
        o.aim = {c.x + std::cos(p.angle) * 60, c.y + std::sin(p.angle) * 60};
    }
    net::NetPlayerInput n;
    n.sequence = ++sequence_; n.move = static_cast<int8_t>(std::clamp(mine.move, -1.0f, 1.0f) * 100);
    n.flags = static_cast<uint8_t>((mine.jump ? net::IN_JUMP : 0) | (mine.down ? net::IN_DOWN : 0) | (mine.dash ? net::IN_DASH : 0) | (mine.fire ? net::IN_FIRE : 0) | (mine.shield ? net::IN_SHIELD : 0) |
        (f.body.onGround ? net::IN_GROUND : 0) | (f.body.dashTime > 0 ? net::IN_DASHING : 0) | (f.body.climbing ? net::IN_CLIMB : 0));
    n.aimX = mine.aim.x; n.aimY = mine.aim.y; n.interact = mine.interact; n.pick = mine.pick; n.swap = mine.swap; n.reload = mine.reload; n.choose = mine.choose; n.choice = mine.choice; n.use = mine.use; n.extra = static_cast<uint8_t>((mine.pocket & 3) | ((mine.choiceHand & 1) << 2));
    const Vector2 at = !f.alive && watch >= 0 && watch < kMaxFighters ? match.fighters[watch].Center() : f.body.pos;
    n.epoch = epoch_; n.posX = at.x; n.posY = at.y; n.velX = f.body.vel.x; n.velY = f.body.vel.y;
    std::copy(moves_.begin(), moves_.end(), n.moves);
    client_->SendInput(n);
}
}  // namespace ac::royale
