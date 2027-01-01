#include "server/Server.h"
#include "net/NetRuntime.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <random>
namespace ac::server {
using namespace royale;
using net::MAX_PLAYERS;
namespace {
constexpr double kStep = 1.0 / 60;
constexpr double kPatience = 8;  // seconds to say what one came for

template <typename T> bool Decode(const ENetPacket& packet, T& out) {
    if (packet.dataLength != sizeof(T)) return false;
    std::memcpy(&out, packet.data, sizeof(T)); return true;
}
template <size_t N> std::string Clean(const char (&text)[N]) {
    std::string out;
    for (size_t i = 0; i + 1 < N && text[i]; ++i) if (const auto c = static_cast<unsigned char>(text[i]); c >= 32 && c != 127) out += static_cast<char>(c);
    return out;
}
template <size_t N> void Copy(char (&to)[N], const std::string& from) { std::memset(to, 0, N); std::strncpy(to, from.c_str(), N - 1); }

// An IPv4 as text, for the log of reports.
std::string Text(const ENetAddress& a) { char ip[64]{}; return enet_address_get_host_ip(&a, ip, sizeof(ip)) == 0 ? ip : "?"; }

MatchConfig Rules(GameMode mode, int arena) {
    MatchConfig c; c.mode = mode; c.arena = arena; c.skill = BotSkill::Medium; c.together = false;
    c.totalFighters = IsChaos(mode) ? kCrowd : std::min(12, MostFighters(mode));
    return c;
}
// How many people an open room waits for.
int Places(GameMode mode) { return std::min(MAX_PLAYERS, MostFighters(mode)); }
}  // namespace

Server::Server(Settings settings) : settings_(settings), arenas_(BuildArenas()), rng_(std::random_device{}()) {}
Server::~Server() { Stop(); }

double Server::Now() const { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
int Server::Matches() const { return static_cast<int>(std::count_if(rooms_.begin(), rooms_.end(), [](const auto& r) { return r->playing; })); }

bool Server::Start() {
    if (host_) return true;
    if (!ready_ && !net::detail::AcquireENet()) { error_ = "no se pudo iniciar la red"; return false; }
    ready_ = true;
    ENetAddress at{}; at.host = ENET_HOST_ANY; at.port = settings_.port;
    // A few seats more than people, to answer "it is full" to the others.
    host_ = enet_host_create(&at, static_cast<size_t>(settings_.people) + 16, net::NUM_CHANNELS, 0, 0);
    if (!host_) { error_ = "el puerto UDP " + std::to_string(settings_.port) + " está ocupado"; return false; }
    host_->mtu = net::MAX_DATAGRAM;
    host_->maximumPacketSize = 64 * 1024; host_->maximumWaitingData = 128 * 1024;
    enet_socket_set_option(host_->socket, ENET_SOCKOPT_RCVBUF, 1 << 20); enet_socket_set_option(host_->socket, ENET_SOCKOPT_SNDBUF, 1 << 20);
    port_ = at.port; if (!port_ && enet_socket_get_address(host_->socket, &at) == 0) port_ = at.port;
    clock_ = stepped_ = Now();
    return true;
}

void Server::Stop() {
    if (host_) {
        for (size_t i = 0; i < host_->peerCount; ++i) if (host_->peers[i].state == ENET_PEER_STATE_CONNECTED) enet_peer_disconnect_now(&host_->peers[i], net::BYE_CLOSING);
        enet_host_flush(host_); enet_host_destroy(host_); host_ = nullptr;
    }
    rooms_.clear(); guests_.clear();
    if (ready_) { net::detail::ReleaseENet(); ready_ = false; }
}

Server::Load Server::TakeLoad() {
    Load l = load_; load_ = {};
    if (host_) { l.sent = host_->totalSentData; l.received = host_->totalReceivedData; host_->totalSentData = host_->totalReceivedData = 0; }
    return l;
}

void Server::Tick(uint32_t rest) {
    if (!host_) return;
    ENetEvent e{};
    // Never so long that the matches fall behind.
    for (int k = 0; k < 2048 && enet_host_service(host_, &e, k ? 0 : rest) > 0; ++k) {
        if (e.type == ENET_EVENT_TYPE_CONNECT) Connected(e.peer, e.data);
        else if (e.type == ENET_EVENT_TYPE_DISCONNECT) Gone(e.peer);
        else if (e.type == ENET_EVENT_TYPE_RECEIVE) {
            if (e.peer->data) Received(*static_cast<Guest*>(e.peer->data), *e.packet);
            enet_packet_destroy(e.packet);
        }
    }
    const double now = Now();
    load_.worst = std::max(load_.worst, static_cast<float>(now - clock_)); clock_ = now;
    if (now - stepped_ > .25) stepped_ = now - .25;  // too late to recover: go on from here
    while (now - stepped_ >= kStep) {
        stepped_ += kStep;
        for (auto& room : rooms_) if (room->playing) Step(*room);
        enet_host_flush(host_);
    }
    for (auto& room : rooms_) Watch(*room);
    for (auto& g : guests_) if (!g->room && g->peer && now - g->since > kPatience) Close(*g, net::BYE_KICKED);
    rooms_.erase(std::remove_if(rooms_.begin(), rooms_.end(), [this](const auto& r) { if (r->Count()) return false; Log("sala " + std::to_string(r->id) + " cerrada"); return true; }), rooms_.end());
    guests_.erase(std::remove_if(guests_.begin(), guests_.end(), [](const auto& g) { return !g->peer; }), guests_.end());
    load_.busy += static_cast<float>(Now() - now);
}

void Server::Connected(ENetPeer* peer, uint32_t version) {
    peer->data = nullptr;
    auto refuse = [&](uint32_t why) { enet_peer_disconnect(peer, why); };
    if (version != net::PROTOCOL_VERSION) return refuse(net::VersionReply(version));
    const Address from = peer->address.host; const double now = Now();
    if (visits_.size() > 20000) visits_.clear();
    Visits& v = visits_[from]; if (now - v.at > 60) v = {now, 0};
    const auto here = std::count_if(guests_.begin(), guests_.end(), [&](const auto& g) { return g->peer && g->peer->address.host == from; });
    if (++v.count > settings_.perAddress * 6 || here >= settings_.perAddress) return refuse(net::BYE_MANY);
    if (People() >= settings_.people) return refuse(net::BYE_FULL);
    enet_peer_throttle_configure(peer, ENET_PEER_PACKET_THROTTLE_INTERVAL, ENET_PEER_PACKET_THROTTLE_SCALE, 0);
    auto g = std::make_unique<Guest>(); g->peer = peer; g->since = g->refilled = now;
    peer->data = g.get(); guests_.push_back(std::move(g));  // and now it says what it wants
}

// Out of the room at once; the peer stays until the reason has been delivered.
void Server::Close(Guest& g, uint32_t reason) {
    ENetPeer* peer = g.peer; if (!peer) return;
    Leave(g); g.peer = nullptr; peer->data = nullptr; enet_peer_disconnect_later(peer, reason);
}
void Server::Gone(ENetPeer* peer) {
    if (auto* g = static_cast<Guest*>(peer->data)) { Leave(*g); g->peer = nullptr; }
    peer->data = nullptr;
}

void Server::Received(Guest& g, const ENetPacket& packet) {
    const double now = Now(), passed = now - g.refilled; g.refilled = now;
    g.packets = std::min(300.0, g.packets + passed * 150); g.words = std::min(4.0, g.words + passed * .7); g.orders = std::min(10.0, g.orders + passed * 4);
    if (--g.packets < 0) { Log("expulsado por mandar demasiado: " + Text(g.peer->address)); return Close(g, net::BYE_KICKED); }
    if (!packet.dataLength) return;
    switch (static_cast<net::PacketType>(packet.data[0])) {
        case net::PacketType::PlayerInput: {
            net::NetPlayerInput in; if (!g.room || !Decode(packet, in)) return;
            if (g.heard && static_cast<int32_t>(in.sequence - g.input.sequence) <= 0) return;
            for (float* v : {&in.aimX, &in.aimY, &in.posX, &in.posY, &in.velX, &in.velY}) *v = std::isfinite(*v) ? std::clamp(*v, -20000.0f, 20000.0f) : 0.0f;
            in.move = std::clamp<int8_t>(in.move, -100, 100);
            g.input = in; g.heard = true; return;
        }
        case net::PacketType::JoinInfo: { net::NetJoinInfo in; if (!g.room && Decode(packet, in)) Join(g, in); return; }
        case net::PacketType::ChatMessage: {
            net::NetChatMessage in; if (!g.room || !Decode(packet, in)) return;
            const std::string text = Clean(in.text); if (text.empty() || g.words < 1) return;
            --g.words; Say(*g.room, g.name, text, &g); return;
        }
        case net::PacketType::Order: { net::NetOrder in; if (g.room && g.orders >= 1 && Decode(packet, in)) { --g.orders; Order(g, in); } return; }
        default: return;
    }
}

Server::Room* Server::NewRoom(net::RoomKind kind, GameMode mode) {
    if (Rooms() >= settings_.rooms) return nullptr;
    auto room = std::make_unique<Room>(); room->id = nextId_++; room->kind = kind; room->used = Now();
    room->config = Rules(mode, AnyArena(mode, rng_));
    if (kind == net::RoomKind::Public) room->startsAt = Now() + settings_.gather;
    else do {  // the S says the room is here and not in the PC of a friend
        room->code = net::Rendezvous::NewCode(); room->code[0] = 'S';
    } while (std::any_of(rooms_.begin(), rooms_.end(), [&](const auto& r) { return r->code == room->code; }));
    rooms_.push_back(std::move(room));
    Log("sala " + std::to_string(rooms_.back()->id) + (kind == net::RoomKind::Public ? " abierta, " : " privada, ") + ModeName(mode));
    return rooms_.back().get();
}

void Server::Join(Guest& g, const net::NetJoinInfo& info) {
    g.name = Clean(info.name); if (g.name.empty()) g.name = "Jugador";
    g.color = info.colorIdx % 8; g.outfit = info.outfit; g.outfit.sprite[sizeof(g.outfit.sprite) - 1] = 0;
    const GameMode mode = static_cast<GameMode>(std::min<int>(info.mode, kModeCount - 1));
    Room* room = nullptr;
    switch (static_cast<net::Want>(info.want)) {
        case net::Want::Find:
            // The fullest room that still has a place and time to load.
            for (auto& r : rooms_) if (r->kind == net::RoomKind::Public && !r->playing && r->config.mode == mode && r->Count() < Places(mode) && r->startsAt - Now() > 1.5 && (!room || r->Count() > room->Count())) room = r.get();
            if (!room) room = NewRoom(net::RoomKind::Public, mode);
            break;
        case net::Want::Create: room = NewRoom(net::RoomKind::Private, mode); if (room) room->config.together = true; break;
        case net::Want::Code: {
            std::string code;
            if (net::Rendezvous::ParseCode(Clean(info.code), code)) for (auto& r : rooms_) if (r->kind == net::RoomKind::Private && r->code == code) room = r.get();
            if (!room) return Close(g, net::BYE_NO_ROOM);
            break;
        }
        default: return Close(g, net::BYE_NO_ROOM);
    }
    if (!room || room->Count() >= MAX_PLAYERS) return Close(g, net::BYE_FULL);
    Seat(g, *room);
}

void Server::Seat(Guest& g, Room& room) {
    // Two equal names would make it impossible to silence one of them, and the messages of the game are signed "Coliseo".
    const std::string name = g.name;
    for (int n = 2; g.name == "Coliseo" || std::any_of(room.seats.begin(), room.seats.end(), [&](const Guest* o) { return o && o->name == g.name; }); ++n) g.name = name.substr(0, 19) + " " + std::to_string(n);
    int slot = 0; while (room.seats[static_cast<size_t>(slot)]) ++slot;
    room.seats[static_cast<size_t>(slot)] = &g; room.inMatch[static_cast<size_t>(slot)] = false;
    g.room = &room; g.slot = slot; g.reports = 0; g.heard = false; room.used = Now();
    if (room.kind == net::RoomKind::Private && room.leader == 255) room.leader = slot;
    if (room.Count() == Places(room.config.mode) && room.startsAt > 0) room.startsAt = std::min(room.startsAt, Now() + 4);
    for (Guest* other : room.seats) if (other) other->reports &= ~(1u << slot);
    Tell(room);
}

void Server::Leave(Guest& g) {
    Room* room = g.room; if (!room) return;
    const size_t slot = static_cast<size_t>(g.slot);
    room->seats[slot] = nullptr; g.room = nullptr; g.slot = -1;
    if (room->playing && room->inMatch[slot]) { room->match->Retire(static_cast<int>(slot)); Say(*room, "Coliseo", g.name + " se desconectó"); }
    room->inMatch[slot] = false;
    if (room->leader == static_cast<int>(slot)) { room->leader = 255; for (int s = MAX_PLAYERS - 1; s >= 0; --s) if (room->seats[static_cast<size_t>(s)]) room->leader = s; }
    Tell(*room);
}

void Server::Order(Guest& g, const net::NetOrder& o) {
    Room& room = *g.room;
    if (static_cast<net::OrderKind>(o.what) == net::OrderKind::Report) {
        if (o.slot >= MAX_PLAYERS || o.slot == g.slot || !room.seats[o.slot]) return;
        Guest& bad = *room.seats[o.slot]; const uint32_t mine = 1u << g.slot; if (bad.reports & mine) return;
        bad.reports |= mine;
        Log("reporte en sala " + std::to_string(room.id) + ": " + g.name + " reporta a " + bad.name + " (" + Text(bad.peer->address) + ")");
        int votes = 0; for (int s = 0; s < MAX_PLAYERS; ++s) votes += bad.reports >> s & 1;
        // Most of the others agree, and they are at least three.
        if (room.kind == net::RoomKind::Public && votes >= 3 && votes * 2 > room.Count() - 1) Close(bad, net::BYE_KICKED);
        return;
    }
    if (room.kind != net::RoomKind::Private || room.leader != g.slot) return;
    room.used = Now();
    if (static_cast<net::OrderKind>(o.what) == net::OrderKind::Lobby) { if (room.playing) BackToLobby(room); return; }
    if (room.playing || o.what > static_cast<uint8_t>(net::OrderKind::Start)) return;
    MatchConfig c; ReadMode(o.mode, c);
    c.arena = o.arena >= kArenaCount || IsChaos(c.mode) || !Fits(c.mode, o.arena) ? kAnyArena : o.arena; c.skill = static_cast<BotSkill>(std::min<int>(o.skill, 2));
    c.totalFighters = std::clamp<int>(o.fighters, std::min(4, MostFighters(c.mode)), MostFighters(c.mode)); if (c.mode == GameMode::Teams) c.totalFighters += c.totalFighters % 2;
    room.config = c;
    if (static_cast<net::OrderKind>(o.what) == net::OrderKind::Start) Begin(room); else Tell(room);
}

void Server::Begin(Room& room) {
    room.config.seed = static_cast<uint32_t>(rng_.Range(1, 2000000000));
    std::vector<PlayerEntry> people(MAX_PLAYERS);
    for (size_t s = 0; s < people.size(); ++s) {
        Guest* g = room.seats[s]; room.inMatch[s] = g != nullptr; if (!g) continue;
        people[s] = {g->name, FromWire(g->outfit), g->color, true}; g->heard = false;
    }
    if (!room.match) room.match = std::make_unique<Match>();
    MatchConfig play = room.config; if (play.arena < 0) play.arena = AnyArena(play.mode, rng_);
    play.intro = true;  // everybody takes their place first, in the modes with a crowd
    room.match->Start(arenas_[static_cast<size_t>(play.arena)], play, people);
    room.playing = true; room.over = room.quiet = room.startsAt = 0; room.pings = {};
    Tell(room);  // names and seats arrive before the start
    net::NetGameStart start; start.arena = WireArena(play.arena); start.skill = static_cast<uint8_t>(room.config.skill);
    start.fighters = static_cast<uint8_t>(room.config.totalFighters); start.mode = ModeByte(room.config); start.seed = room.config.seed;
    for (Guest* g : room.seats) if (g) Send(*g, &start, sizeof(start), true);
    Log("sala " + std::to_string(room.id) + " empieza " + ModeName(room.config.mode) + " con " + std::to_string(room.Count()) + " personas");
}

void Server::BackToLobby(Room& room) {
    room.playing = false; room.inMatch = {}; room.match.reset(); room.used = Now();
    if (room.kind == net::RoomKind::Public) {
        room.config.arena = AnyArena(room.config.mode, rng_, room.config.arena);
        room.startsAt = Now() + settings_.gather;
    }
    Tell(room);
}

void Server::Step(Room& room) {
    Match& m = *room.match;
    std::array<FighterInput, kMaxFighters> in{};
    for (size_t s = 0; s < MAX_PLAYERS; ++s) {
        const Guest* g = room.seats[s]; if (!g || !room.inMatch[s]) continue;
        if (g->heard) ReadInput(g->input, in[s]);
        else { in[s].remote = true; in[s].epoch = static_cast<uint8_t>(m.fighters[s].epoch + 1); in[s].aim = m.fighters[s].aim; }
    }
    m.Step(in, static_cast<float>(kStep));
    const uint32_t tick = ++room.tick;
    for (size_t s = 0; s < MAX_PLAYERS; ++s) {
        const Guest* g = room.seats[s]; if (!g || !room.inMatch[s]) continue;
        if (tick % 30 == 0) { room.pings[s] = static_cast<int>(g->peer->roundTripTime); m.lag[s] = std::min(.2f, .07f + room.pings[s] / 2000.0f); }
        const Fighter& f = m.fighters[s]; const Vector2 told = in[s].pos;
        const Vector2 eye = !f.alive && (told.x != 0 || told.y != 0) ? told : f.Center();
        if (!m.events.empty()) if (const auto bytes = WriteEvents(m.events, static_cast<int>(s), eye); !bytes.empty()) Send(*g, bytes.data(), bytes.size(), true);
        // The rooms take turns, so they do not all write in the same step.
        if ((tick + static_cast<uint32_t>(room.id)) % 2 == 0) { const auto bytes = WriteSnapshot(m, static_cast<int>(s), tick, eye, room.pings); Send(*g, bytes.data(), bytes.size(), false); }
    }
    m.ClearEvents();
}

// What happens in a room by itself.
void Server::Watch(Room& room) {
    const double now = Now();
    if (!room.Count()) return;
    if (!room.playing) {
        if (room.startsAt > 0 && now >= room.startsAt) Begin(room);
        else if (room.kind == net::RoomKind::Private && now - room.used > settings_.idle) for (Guest* g : room.seats) if (g) Close(*g, net::BYE_IDLE);
        return;
    }
    if (room.match->over) {
        if (!room.over) room.over = now;
        // In a private room the leader decides, but not forever.
        if (now - room.over > (room.kind == net::RoomKind::Public ? settings_.results : 90)) BackToLobby(room);
        return;
    }
    // Everybody is out: an open room goes on with the next match instead of watching the bots.
    bool alive = false, anybody = false;
    for (int s = 0; s < MAX_PLAYERS; ++s) if (room.seats[static_cast<size_t>(s)] && room.inMatch[static_cast<size_t>(s)]) { anybody = true; alive |= room.match->fighters[static_cast<size_t>(s)].alive || room.match->CanReturn(s); }
    if (alive) room.quiet = 0; else if (!room.quiet) room.quiet = now;
    if (room.quiet && (!anybody || (room.kind == net::RoomKind::Public && now - room.quiet > settings_.results))) BackToLobby(room);
}

void Server::Tell(const Room& room) {
    net::NetLobbyUpdate u; u.kind = static_cast<uint8_t>(room.kind); u.leader = static_cast<uint8_t>(room.leader); u.inMatch = room.playing;
    u.arena = WireArena(room.config.arena); u.skill = static_cast<uint8_t>(room.config.skill); u.fighters = static_cast<uint8_t>(room.config.totalFighters); u.mode = ModeByte(room.config);
    u.wait = room.startsAt > 0 ? static_cast<uint8_t>(std::clamp(std::ceil(room.startsAt - Now()), 1.0, 250.0)) : 0;
    Copy(u.code, room.code);
    for (size_t s = 0; s < MAX_PLAYERS; ++s) if (const Guest* g = room.seats[s]) {
        ++u.playerCount; u.activePlayerMask |= static_cast<uint16_t>(1u << s); Copy(u.names[s], g->name); u.colors[s] = g->color; u.outfits[s] = g->outfit;
    }
    for (size_t s = 0; s < MAX_PLAYERS; ++s) if (const Guest* g = room.seats[s]) { u.yourSlot = static_cast<uint8_t>(s); Send(*g, &u, sizeof(u), true); }
}

void Server::Say(const Room& room, const std::string& who, const std::string& text, const Guest* but) {
    net::NetChatMessage m; Copy(m.sender, who); Copy(m.text, text);
    for (const Guest* g : room.seats) if (g && g != but) Send(*g, &m, sizeof(m), true);
}

void Server::Send(const Guest& g, const void* data, size_t size, bool reliable) {
    if (!g.peer) return;
    ENetPacket* p = enet_packet_create(data, size, reliable ? ENET_PACKET_FLAG_RELIABLE : 0);
    if (p && enet_peer_send(g.peer, reliable ? net::CHANNEL_RELIABLE : net::CHANNEL_UNRELIABLE, p) < 0) enet_packet_destroy(p);
}
}  // namespace ac::server
