#include "royale/Session.h"
#include "royale/ArenaFile.h"
#include "raymath.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace ac::royale {
namespace {
class Writer {
public:
    std::vector<uint8_t> bytes;
    template <typename T> void Raw(T v) { const size_t at = bytes.size(); bytes.resize(at + sizeof(T)); std::memcpy(bytes.data() + at, &v, sizeof(T)); }
    void U8(int v) { Raw(static_cast<uint8_t>(std::clamp(v, 0, 255))); }
    void U16(float v) { Raw(static_cast<uint16_t>(std::clamp(v, 0.0f, 65535.0f))); }
    void Pos(Vector2 p) { Fixed(p.x); Fixed(p.y); }
    void Fixed(float v) { Raw(static_cast<int16_t>(std::clamp(std::round(v * 8), -32767.0f, 32767.0f))); }
};
class Reader {
public:
    explicit Reader(const std::vector<uint8_t>& b) : bytes_(b) {}
    bool ok{true};
    template <typename T> T Raw() { T v{}; if (at_ + sizeof(T) > bytes_.size()) { ok = false; return v; } std::memcpy(&v, bytes_.data() + at_, sizeof(T)); at_ += sizeof(T); return v; }
    int U8() { return Raw<uint8_t>(); }
    float U16() { return Raw<uint16_t>(); }
    float Fixed() { return Raw<int16_t>() / 8.0f; }
    Vector2 Pos() { const float x = Fixed(); return {x, Fixed()}; }
    float Real() { const float v = Raw<float>(); if (!std::isfinite(v)) ok = false; return std::isfinite(v) ? v : 0; }
    bool Done() const { return at_ >= bytes_.size(); }
private:
    const std::vector<uint8_t>& bytes_;
    size_t at_{0};
};
constexpr size_t kEventBytes = 1 + 3 + 2 + 2 + 4 + 4 + 4;
}  // namespace

net::NetOutfit ToWire(const Outfit& o) {
    net::NetOutfit w; w.head = o.head; w.chest = o.chest; w.legs = o.legs; w.skin = o.skin;
    static_assert(sizeof(w.sprite) > kSpriteLetters, "a drawing must fit");
    std::strncpy(w.sprite, o.sprite.c_str(), sizeof(w.sprite) - 1);
    return w;
}
Outfit FromWire(const net::NetOutfit& w) {
    Outfit o; o.head = w.head; o.chest = w.chest; o.legs = w.legs; o.skin = w.skin;
    o.sprite.assign(w.sprite, strnlen(w.sprite, sizeof(w.sprite)));
    return CleanOutfit(o);
}

std::vector<uint8_t> WriteSnapshot(const Match& m, int viewer, uint32_t tick) {
    Writer w;
    w.U8(static_cast<int>(net::PacketType::Snapshot));
    w.Raw(tick); w.Raw(m.time);
    w.U8((m.over ? 1 : 0) | (m.zone.shrinking ? 2 : 0) | (m.zone.phase << 2)); w.U8(m.winner < 0 ? 255 : m.winner);
    w.Raw(m.zone.radius); w.Raw(m.zone.fromRadius); w.Raw(m.zone.nextRadius); w.Raw(m.zone.timer); w.Raw(m.zone.duration);
    w.Pos(m.zone.center); w.Pos(m.zone.fromCenter); w.Pos(m.zone.nextCenter);
    w.U8(static_cast<int>(m.hazard.kind) | (m.hazard.dir > 0 ? 128 : 0));
    if (m.hazard.kind != HazardKind::None) { w.U16(std::max(0.0f, m.hazard.warn) * 100); w.U16(m.hazard.left * 100); w.U16(m.hazard.total * 100); }
    for (int i = 0; i < kMaxFighters; ++i) {
        const Fighter& f = m.fighters[i];
        if (i >= kContestants) {  // creatures: only the ones that exist, and less about them
            w.U8(!f.active || !f.alive ? 0 : f.kind | (f.body.onGround ? 8 : 0) | (f.burn > 0 ? 16 : 0) | (f.body.facing > 0 ? 32 : 0) | (f.frozen > 0 ? 64 : 0) | (f.poison > 0 ? 128 : 0));
            if (!f.active || !f.alive) continue;
            w.Pos(f.body.pos); w.Pos(f.body.vel);
            const Vector2 a = Vector2Subtract(f.aim, f.Center()); w.Raw(static_cast<int16_t>(std::atan2(a.y, a.x) * 10000));
            w.U16(f.hp * 10); w.U8(f.WeaponId());
            continue;
        }
        w.U8((f.active ? 1 : 0) | (f.alive ? 2 : 0) | (f.shieldUp ? 4 : 0) | (f.body.onGround ? 8 : 0) | (f.body.climbing ? 16 : 0) | (f.body.facing > 0 ? 32 : 0) | (f.respawn > 0 ? 64 : 0) | (f.body.dashTime > 0 ? 128 : 0));
        w.U8(f.kills); w.U8(f.place); w.U16(f.damageDone);
        if (!f.active || !f.alive) continue;
        w.U8((f.burn > 0 ? 1 : 0) | (f.poison > 0 ? 2 : 0) | (f.frozen > 0 ? 4 : 0) | (f.invulnerable > 0 ? 8 : 0) | (f.adrenaline > 0 ? 16 : 0) | (f.reloadTime > 0 ? 32 : 0) | (f.stats.shieldSpikes > 0 ? 64 : 0) | (f.stats.dashFire ? 128 : 0));
        w.Pos(f.body.pos); w.Pos(f.body.vel);
        const Vector2 d = Vector2Subtract(f.aim, f.Center());
        w.Raw(static_cast<int16_t>(std::atan2(d.y, d.x) * 10000));
        w.U16(f.hp * 10); w.U16(f.stats.maxHp); w.U16(f.shield * 10); w.U16(f.stats.shieldMax);
        w.U8(f.WeaponId()); w.U8(static_cast<int>(f.stats.shieldSize * 40)); w.U8(f.stats.drones);
    }
    // Private part: what only this player needs to know.
    const Fighter& v = m.fighters[std::clamp(viewer, 0, kMaxFighters - 1)];
    for (int p = 0; p < P_COUNT; p += 2) w.U8(v.perks[p] | ((p + 1 < P_COUNT ? v.perks[p + 1] : 0) << 4));
    w.U8(v.epoch); w.U8(static_cast<int>(v.respawn * 20));
    w.Raw(static_cast<int8_t>(v.weapons[0])); w.Raw(static_cast<int8_t>(v.weapons[1])); w.U8(v.hand);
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
    w.U8(static_cast<int>(m.drops.size()));
    for (const Drop& d : m.drops) {
        if (w.bytes.size() + 8 > net::MAX_SNAPSHOT_BYTES) { w.Raw(uint16_t{0}); w.U8(0); w.Pos({}); continue; }
        w.Raw(d.id); w.U8(d.weapon == -1 ? 255 : d.weapon == -2 ? 254 : d.weapon); w.Pos(d.pos);
    }
    return w.bytes;
}

bool ReadSnapshot(Match& m, int me, const std::vector<uint8_t>& bytes, uint32_t& lastTick) {
    Reader r(bytes);
    if (r.U8() != static_cast<int>(net::PacketType::Snapshot)) return false;
    const uint32_t tick = r.Raw<uint32_t>();
    if (!r.ok || (lastTick && static_cast<int32_t>(tick - lastTick) <= 0)) return false;
    m.time = r.Real();
    const int flags = r.U8(), winner = r.U8();
    m.over = flags & 1; m.zone.shrinking = (flags & 2) != 0; m.zone.phase = flags >> 2; m.winner = winner < kContestants ? winner : -1;
    m.zone.radius = r.Real(); m.zone.fromRadius = r.Real(); m.zone.nextRadius = r.Real(); m.zone.timer = r.Real(); m.zone.duration = std::max(.01f, r.Real());
    m.zone.center = r.Pos(); m.zone.fromCenter = r.Pos(); m.zone.nextCenter = r.Pos();
    const int hazard = r.U8(); m.hazard = {}; m.hazard.dir = hazard & 128 ? 1 : -1;
    if (hazard & 127) {
        m.hazard.kind = static_cast<HazardKind>(std::min(hazard & 127, static_cast<int>(HazardKind::Count) - 1));
        m.hazard.warn = r.U16() / 100; m.hazard.left = r.U16() / 100; m.hazard.total = std::max(.1f, r.U16() / 100);
    }
    for (int i = 0; i < kMaxFighters && r.ok; ++i) {
        Fighter& f = m.fighters[i];
        if (i >= kContestants) {
            const int bits = r.U8(), kind = std::min(bits & 7, static_cast<int>(K_COUNT) - 1);
            if (!kind) { f.active = f.alive = false; continue; }
            const bool fresh = !f.active || f.kind != kind;
            if (fresh) { f = Fighter{}; f.active = f.alive = true; m.MakeCreature(f, kind); }
            const Vector2 pos = r.Pos(), vel = r.Pos(); const float angle = r.Raw<int16_t>() / 10000.0f;
            f.hp = r.U16() / 10; f.hand = 0; f.weapons[0] = static_cast<int8_t>(std::min(r.U8(), kWeaponCount - 1));
            f.body.onGround = (bits & 8) != 0; f.burn = bits & 16 ? .2f : 0; f.body.facing = bits & 32 ? 1 : -1; f.frozen = bits & 64 ? .2f : 0; f.poison = bits & 128 ? .2f : 0;
            f.net = pos; f.body.vel = vel;
            if (fresh || Vector2Distance(f.body.pos, pos) > 70) f.body.pos = pos;
            f.aim = {pos.x + kBodySize.x * .5f + std::cos(angle) * 60, pos.y + kBodySize.y * .5f + std::sin(angle) * 60};
            continue;
        }
        const int s = r.U8();
        const bool wasAlive = f.alive;
        f.active = s & 1; f.alive = (s & 2) != 0; f.shieldUp = (s & 4) != 0; f.respawn = (s & 64) ? std::max(f.respawn, .1f) : 0;
        f.kills = r.U8(); f.place = r.U8(); f.damageDone = r.U16();
        if (!f.active || !f.alive) continue;
        const int e = r.U8();
        f.burn = e & 1 ? .2f : 0; f.poison = e & 2 ? .2f : 0; f.frozen = e & 4 ? .2f : 0; f.invulnerable = e & 8 ? .2f : 0; f.adrenaline = e & 16 ? .2f : 0;
        const Vector2 pos = r.Pos(), vel = r.Pos();
        const float angle = r.Raw<int16_t>() / 10000.0f;
        f.hp = r.U16() / 10; const float maxHp = r.U16(); f.shield = r.U16() / 10; const float shieldMax = r.U16();
        const int weapon = std::min(r.U8(), kWeaponCount - 1); const float shieldSize = r.U8() / 40.0f; const int drones = r.U8();
        f.net = pos;  // for ourselves it is only used when the host moves us
        if (i == me) continue;
        f.body.onGround = (s & 8) != 0; f.body.climbing = (s & 16) != 0; f.body.facing = s & 32 ? 1 : -1; f.body.dashTime = s & 128 ? .1f : 0;
        f.stats.maxHp = std::max(1.0f, maxHp); f.stats.shieldMax = std::max(1.0f, shieldMax); f.stats.shieldSize = shieldSize; f.stats.drones = drones;
        f.stats.shieldSpikes = e & 64 ? 1.0f : 0; f.stats.dashFire = (e & 128) != 0;
        f.reloadTime = e & 32 ? .3f : 0; f.reloadTotal = .6f;
        f.hand = 0; f.weapons[0] = static_cast<int8_t>(weapon);
        // Glide towards what the host says instead of jumping there.
        f.body.vel = vel;
        if (!wasAlive || Vector2Distance(f.body.pos, pos) > 70) f.body.pos = pos;
        f.aim = {pos.x + kBodySize.x * .5f + std::cos(angle) * 60, pos.y + kBodySize.y * .5f + std::sin(angle) * 60};
    }
    Fighter& v = m.fighters[std::clamp(me, 0, kContestants - 1)];
    PerkStacks perks{};
    for (int p = 0; p < P_COUNT; p += 2) { const int b = r.U8(); perks[p] = b & 15; if (p + 1 < P_COUNT) perks[p + 1] = b >> 4; }
    if (perks != v.perks) { v.perks = perks; v.stats = ComputeStats(perks); }
    v.epoch = static_cast<uint8_t>(r.U8()); const float respawn = r.U8() / 20.0f; v.respawn = respawn;
    for (int h = 0; h < 2; ++h) v.weapons[h] = static_cast<int8_t>(std::min<int>(r.Raw<int8_t>(), kWeaponCount - 1));
    v.weapons[0] = std::max<int8_t>(v.weapons[0], 0);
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
    for (size_t i = 0; i < std::min(chests, m.chests.size()); ++i) m.chests[i].open = open[i];
    const int drops = r.U8(); std::vector<Drop> next;
    for (int i = 0; i < drops && r.ok; ++i) {
        Drop d; d.id = r.Raw<uint16_t>(); const int weapon = r.U8(); d.weapon = weapon < kWeaponCount ? static_cast<int8_t>(weapon) : weapon == 254 ? int8_t{-2} : int8_t{-1}; d.pos = r.Pos();
        for (const Drop& old : m.drops) if (old.id == d.id) d.age = old.age;
        if (d.id) next.push_back(d);
    }
    if (!r.ok) return false;
    m.drops = std::move(next);
    lastTick = tick;
    return true;
}

std::vector<uint8_t> WriteEvents(const std::vector<Event>& events, int viewer) {
    Writer w; w.U8(static_cast<int>(net::PacketType::Events));
    for (const Event& e : events) {
        if (e.type == EventType::Body && e.a == viewer) continue;       // already seen locally
        if (e.type == EventType::Impulse && e.a != viewer) continue;    // only its target needs it
        w.U8(static_cast<int>(e.type)); w.U8(e.a); w.U8(e.b); w.U8(e.c); w.Raw(e.id); w.Raw(e.extra); w.Pos(e.pos); w.Pos(e.vel); w.Raw(e.value);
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
        e.id = r.Raw<uint16_t>(); e.extra = r.Raw<uint16_t>(); e.pos = r.Pos(); e.vel = r.Pos(); e.value = r.Real();
        // Reject anything that later code would use as an index.
        if (!r.ok || type > static_cast<int>(EventType::Step)) return false;
        e.type = static_cast<EventType>(type);
        if (e.type != EventType::ZonePhase && e.a >= kMaxFighters && !(e.type == EventType::Blast && e.a == 255)) return false;
        if (e.type == EventType::Hazard && e.a >= static_cast<int>(HazardKind::Count)) return false;
        if (e.type == EventType::Step && e.b >= kWeaponCount) return false;
        if ((e.type == EventType::ShotSpawn || e.type == EventType::Pickup) && e.b >= kWeaponCount) return false;
        if (e.type == EventType::PerkTaken && e.b >= P_COUNT) return false;
        if (e.type == EventType::ComboUnlocked && e.b >= C_COUNT) return false;
        if (e.type == EventType::Kill && ((e.b != 255 && e.b >= kMaxFighters) || (e.c != 255 && e.c >= kWeaponCount))) return false;
        if (e.type == EventType::Hit && e.b != 255 && e.b >= kMaxFighters) return false;
        if (e.type == EventType::ShotSpawn && ((e.c >> 2) & 7) > static_cast<int>(Element::Poison)) return false;
        out.push_back(e);
    }
    return true;
}

void Session::StartOffline(const Arena& arena, const MatchConfig& config, const Identity& me) {
    Leave();
    match.Start(arena, config, {PlayerEntry{me.name, me.outfit, me.color, true}});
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

void Session::Leave() {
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
    if (!host_) return;
    SendArena();
    host_->SetLobbyOptions(static_cast<uint8_t>(c.arena < kArenaCount ? c.arena : net::CUSTOM_ARENA), static_cast<uint8_t>(c.skill), static_cast<uint8_t>(c.totalFighters), static_cast<uint8_t>(c.mode), playing_);
    host_->BroadcastLobbyUpdate();
}

void Session::HostStart(const MatchConfig& config) {
    if (!host_ || config.arena < 0 || config.arena >= static_cast<int>(arenas_.size())) return;
    lobby_ = config;
    std::vector<PlayerEntry> people(net::MAX_PLAYERS);
    people[0] = {identity_.name, identity_.outfit, identity_.color, true};
    inMatch_ = {}; inMatch_[0] = true;
    for (const auto& p : host_->GetPlayers()) { people[p.slot] = {p.name, FromWire(p.outfit), p.colorIdx, true}; inMatch_[p.slot] = true; }
    match.Start(arenas_[config.arena], config, people);
    net::NetGameStart start;
    start.arena = static_cast<uint8_t>(config.arena < kArenaCount ? config.arena : net::CUSTOM_ARENA); start.skill = static_cast<uint8_t>(config.skill); start.fighters = static_cast<uint8_t>(config.totalFighters); start.mode = static_cast<uint8_t>(config.mode); start.seed = config.seed;
    me_ = 0; playing_ = started = true; accumulator_ = 0; events.clear();
    SetLobby(config);  // names and slots arrive before the start
    host_->BroadcastGameStart(start);
}

void Session::BackToLobby() {
    playing_ = false; inMatch_ = {};
    if (host_) SetLobby(lobby_);
}

bool Session::Connecting() const { return client_ && (client_->GetState() == net::ClientState::Connecting || client_->GetState() == net::ClientState::AwaitingLobby); }
bool Session::InLobby() const { return host_ != nullptr || (client_ && client_->HasLobbyInfo() && !Connecting()); }
int Session::Ping() const { return client_ ? client_->GetRtt() : 0; }

net::NetLobbyUpdate Session::Lobby() const {
    if (client_) return client_->GetLobbyInfo();
    net::NetLobbyUpdate u;
    if (!host_) return u;
    auto copy = [](char (&dest)[24], const std::string& s) { std::memset(dest, 0, sizeof(dest)); std::strncpy(dest, s.c_str(), sizeof(dest) - 1); };
    u.playerCount = static_cast<uint8_t>(host_->GetPlayerCount()); u.activePlayerMask = 1; u.inMatch = playing_;
    u.arena = static_cast<uint8_t>(lobby_.arena); u.skill = static_cast<uint8_t>(lobby_.skill); u.fighters = static_cast<uint8_t>(lobby_.totalFighters); u.mode = static_cast<uint8_t>(lobby_.mode);
    copy(u.names[0], identity_.name); u.colors[0] = identity_.color; u.outfits[0] = ToWire(identity_.outfit);
    for (const auto& p : host_->GetPlayers()) { u.activePlayerMask |= static_cast<uint8_t>(1u << p.slot); copy(u.names[p.slot], p.name); u.colors[p.slot] = p.colorIdx; u.outfits[p.slot] = p.outfit; }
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
    if (client_->GetState() == net::ClientState::AwaitingLobby && !joined_) { client_->SendJoinInfo(identity_.name, identity_.color, ToWire(identity_.outfit)); joined_ = true; }
    chat.insert(chat.end(), client_->GetPendingChats().begin(), client_->GetPendingChats().end()); client_->ClearPendingChats();
    std::string text;
    if (client_->TakeArenaData(text) && DecodeArena(text, custom_)) { hasCustom_ = true; ++hostArenaVersion; }
    net::NetGameStart start;
    while (client_->TakeGameStart(start)) {
        const auto& lobby = client_->GetLobbyInfo();
        const bool own = start.arena == net::CUSTOM_ARENA;
        if (own ? !hasCustom_ : start.arena >= kArenaCount) { error_ = "No llegó el mapa del anfitrión. Vuelve a entrar"; Leave(); return; }
        const Arena& arena = own ? custom_ : arenas_[start.arena];
        MatchConfig config; config.arena = start.arena; config.seed = start.seed; config.skill = static_cast<BotSkill>(std::min<int>(start.skill, 2)); config.totalFighters = std::clamp<int>(start.fighters, 2, kContestants); config.mode = static_cast<GameMode>(std::min<int>(start.mode, kModeCount - 1));
        std::vector<PlayerEntry> people(net::MAX_PLAYERS);
        for (int i = 0; i < net::MAX_PLAYERS; ++i) if ((lobby.activePlayerMask >> i) & 1) people[i] = {lobby.names[i], FromWire(lobby.outfits[i]), lobby.colors[i], true};
        match.Start(arena, config, people, true);
        me_ = lobby.yourSlot; playing_ = started = true; accumulator_ = 0; lastSnapshot_ = 0; snapshotsSeen = 0; sequence_ = 0; moves_ = {}; epoch_ = 0; events.clear();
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
            else if (e.type == EventType::Dig) match.BreakTiles(e.pos, e.id | (static_cast<uint32_t>(e.extra) << 16));
            else if (e.type == EventType::Hit) match.fighters[e.a].hurt = .16f;
            else if (e.type == EventType::Impulse) { if (e.b == 1) mine.vel.y = e.vel.y; else mine.vel = Vector2Add(mine.vel, e.vel); }
            else if (e.type == EventType::ChestOpen && e.b < match.chests.size()) match.chests[e.b].openTime = 0;
        }
    }
    if (client_->TakeSnapshot(bytes)) {
        if (ReadSnapshot(match, me_, bytes, lastSnapshot_)) ++snapshotsSeen;
    }
}

void Session::Update(const FighterInput& input, float dt) {
    if (!playing_) return;
    accumulator_ = std::min(accumulator_ + dt, .25f);
    while (accumulator_ >= kStep && playing_) {
        accumulator_ -= kStep;
        if (mode_ == Mode::Client) StepClient(input); else Step(input);
    }
}

void Session::Step(const FighterInput& mine) {
    std::array<FighterInput, kMaxFighters> in{};
    in[0] = mine;
    if (host_) for (const auto& p : host_->GetPlayers()) {
        if (!inMatch_[p.slot]) continue;
        const net::NetPlayerInput& n = p.lastInput; FighterInput& f = in[p.slot];
        f.remote = true;
        if (!p.hasInput) { f.epoch = static_cast<uint8_t>(match.fighters[p.slot].epoch + 1); f.aim = match.fighters[p.slot].aim; continue; }
        f.move = n.move / 100.0f; f.jump = n.flags & net::IN_JUMP; f.down = (n.flags & net::IN_DOWN) != 0; f.dash = (n.flags & net::IN_DASH) != 0;
        f.fire = (n.flags & net::IN_FIRE) != 0; f.shield = (n.flags & net::IN_SHIELD) != 0; f.ground = (n.flags & net::IN_GROUND) != 0; f.dashing = (n.flags & net::IN_DASHING) != 0; f.climbing = (n.flags & net::IN_CLIMB) != 0;
        f.aim = {n.aimX, n.aimY}; f.interact = n.interact; f.swap = n.swap; f.reload = n.reload; f.choose = n.choose; f.choice = n.choice;
        f.epoch = n.epoch; f.pos = {n.posX, n.posY}; f.vel = {n.velX, n.velY};
        std::copy(std::begin(n.moves), std::end(n.moves), f.moves.begin());
    }
    match.Step(in, kStep);
    ++tick_;
    if (host_) {
        for (int s = 1; s < net::MAX_PLAYERS; ++s) {
            if (!inMatch_[s]) continue;
            if (!match.events.empty()) host_->SendTo(s, WriteEvents(match.events, s), true);
            if (tick_ % 2 == 0) host_->SendTo(s, WriteSnapshot(match, s, tick_), false);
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
    if (f.alive && !match.over) {
        const Stats moving = match.MovingStats(me_);
        const float slow = (f.frozen > 0 ? .5f : 1.0f) * (f.shieldUp ? .72f : 1.0f);
        const uint32_t ev = MoveBody(match.map, f.body, mine, moving, slow, kStep);
        constexpr uint32_t bits[6] = {BE_Jump | BE_WallJump, BE_AirJump, BE_Dash, BE_Land, BE_Pad, BE_Lava};
        for (int i = 0; i < 6; ++i) if (ev & bits[i]) ++moves_[i];
        if (ev) events.push_back({EventType::Body, static_cast<uint8_t>(me_), static_cast<uint8_t>(ev), 0, 0, f.Center(), {}, 0, 0});
    }
    for (int i = 0; i < kMaxFighters; ++i) {
        Fighter& o = match.fighters[i];
        if (i == me_ || !o.active || !o.alive) continue;
        o.net = Vector2Add(o.net, Vector2Scale(o.body.vel, kStep));
        o.body.pos = Vector2Lerp(Vector2Add(o.body.pos, Vector2Scale(o.body.vel, kStep)), o.net, .22f);
    }
    net::NetPlayerInput n;
    n.sequence = ++sequence_; n.move = static_cast<int8_t>(std::clamp(mine.move, -1.0f, 1.0f) * 100);
    n.flags = static_cast<uint8_t>((mine.jump ? net::IN_JUMP : 0) | (mine.down ? net::IN_DOWN : 0) | (mine.dash ? net::IN_DASH : 0) | (mine.fire ? net::IN_FIRE : 0) | (mine.shield ? net::IN_SHIELD : 0) |
        (f.body.onGround ? net::IN_GROUND : 0) | (f.body.dashTime > 0 ? net::IN_DASHING : 0) | (f.body.climbing ? net::IN_CLIMB : 0));
    n.aimX = mine.aim.x; n.aimY = mine.aim.y; n.interact = mine.interact; n.swap = mine.swap; n.reload = mine.reload; n.choose = mine.choose; n.choice = mine.choice;
    n.epoch = epoch_; n.posX = f.body.pos.x; n.posY = f.body.pos.y; n.velX = f.body.vel.x; n.velY = f.body.vel.y;
    std::copy(moves_.begin(), moves_.end(), n.moves);
    client_->SendInput(n);
}
}  // namespace ac::royale
