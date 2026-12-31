// Plays real matches over the real network code, with bots at the controls.
//   ArenaSessionTest                                automatic checks on this PC
//   ArenaSessionTest --serve PORT SECONDS [ARENA]   hosts a match for another PC
//   ArenaSessionTest --play HOST PORT SECONDS       joins it and measures the connection
#include "royale/Session.h"
#include "raymath.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>
#include <iostream>
#include <thread>
using namespace ac;
using namespace ac::royale;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

namespace {
int failures = 0;
void Check(bool ok, const std::string& what) { std::cout << (ok ? "  ok     " : "  FALLO  ") << what << std::endl; failures += !ok; }
float Seconds(Clock::duration d) { return std::chrono::duration<float>(d).count(); }

// A bot playing through a Session exactly as a person would.
struct Player {
    explicit Player(const std::vector<Arena>& arenas) : session(arenas) { session.useRooms = false; }
    Session session;
    BotBrain brain;
    int shots{0}, mine{0}, kills{0}, chests{0}, perks{0}, bodies{0};
    void Tick(float dt) {
        session.Poll();
        if (session.started) { session.started = false; brain.Reset(); }
        if (!session.playing()) return;
        session.Update(brain.Think(session.match, session.me(), dt), dt);
        for (const Event& e : session.events) {
            shots += e.type == EventType::ShotSpawn; mine += e.type == EventType::ShotSpawn && e.a == session.me();
            kills += e.type == EventType::Kill; chests += e.type == EventType::ChestOpen; perks += e.type == EventType::PerkTaken; bodies += e.type == EventType::Body;
        }
        session.events.clear();
    }
};

// UDP forwarder that delays and drops datagrams like a bad Wi-Fi.
class BadNetwork {
public:
    BadNetwork(uint16_t hostPort, float delay, float jitter, float loss) : delay_(delay), jitter_(jitter), loss_(loss) {
        socket_ = enet_socket_create(ENET_SOCKET_TYPE_DATAGRAM);
        ENetAddress a{}; enet_address_set_host_ip(&a, "127.0.0.1"); host_ = a; host_.port = hostPort;
        enet_socket_bind(socket_, &a); enet_socket_get_address(socket_, &a); port = a.port;
        enet_socket_set_option(socket_, ENET_SOCKOPT_NONBLOCK, 1);
    }
    ~BadNetwork() { enet_socket_destroy(socket_); }
    void Pump() {
        const auto now = Clock::now();
        for (int i = 0; i < 200; ++i) {
            char bytes[4096]; ENetBuffer b{}; b.data = bytes; b.dataLength = sizeof(bytes); ENetAddress from{};
            const int n = enet_socket_receive(socket_, &from, &b, 1);
            if (n <= 0) break;
            const bool toGuest = from.port == host_.port;
            if (!toGuest) guest_ = from;
            largest = std::max(largest, n); if (toGuest) down += n; else up += n;
            if (rng_.Chance(loss_)) { ++lost; continue; }
            queue_.push_back({now + std::chrono::microseconds(static_cast<int>((delay_ + rng_.Signed() * jitter_) * 1e6f)), std::string(bytes, n), toGuest});
        }
        for (auto it = queue_.begin(); it != queue_.end();) {
            if (it->due > now) { ++it; continue; }
            ENetBuffer b{}; b.data = it->data.data(); b.dataLength = it->data.size(); const ENetAddress to = it->toGuest ? guest_ : host_;
            if (to.port) enet_socket_send(socket_, &to, &b, 1);
            it = queue_.erase(it);
        }
    }
    uint16_t port{0}; int lost{0}, largest{0}; long up{0}, down{0};
private:
    struct Packet { Clock::time_point due; std::string data; bool toGuest; };
    ENetSocket socket_; ENetAddress host_{}, guest_{}; std::deque<Packet> queue_;
    float delay_, jitter_, loss_; Rng rng_{5};
};

// Runs everybody in real time, or several times faster, until `done`.
bool Run(std::vector<Player*> all, BadNetwork* net, float seconds, float speed, const std::function<bool()>& done, const std::function<void()>& each = {}) {
    const auto start = Clock::now(); auto last = start;
    while (Seconds(Clock::now() - start) < seconds) {
        const auto now = Clock::now(); const float dt = std::min(.1f, Seconds(now - last)) * speed; last = now;
        for (Player* p : all) { if (net) net->Pump(); p->Tick(dt); }
        if (net) net->Pump();
        if (each) each();
        if (done && done()) return true;
        std::this_thread::sleep_for(2ms);
    }
    return !done;
}

void BadConnection(const std::vector<Arena>& arenas) {
    MatchConfig config;
    std::cout << "Conexion mala simulada: 45 ms por lado, 20 ms de variacion, 5% de paquetes perdidos\n";
    Player host(arenas), guest(arenas);
    if (!host.session.Open({"Anfitrion", Outfit::Set(1), 2}, 0)) { Check(false, "abrir sala: " + host.session.error()); return; }
    BadNetwork net(host.session.host()->GetPort(), .045f, .020f, .05f);
    Outfit mixed = Outfit::Set(6); mixed.head = kOwnPart; mixed.back = 5; mixed.trail = 7; mixed.sprite = std::string(kSpriteLetters, 'R');
    Check(guest.session.Join("127.0.0.1", net.port, {"Invitada", mixed, 5}), "empezar a conectar");
    Check(Run({&host, &guest}, &net, 10, 1, [&] { return guest.session.InLobby() && std::string(host.session.Lobby().names[1]) == "Invitada" && std::string(guest.session.Lobby().names[1]) == "Invitada"; }), "entrar a la sala");
    const auto lobby = guest.session.Lobby();
    Check(lobby.yourSlot == 1 && FromWire(lobby.outfits[1]) == mixed && lobby.colors[1] == 5 && FromWire(lobby.outfits[0]) == Outfit::Set(1), "nombres, ropa, dibujo propio y colores");
    guest.session.Chat("hola");
    Check(Run({&host, &guest}, &net, 5, 1, [&] { return !host.session.chat.empty() && host.session.chat.back().text == "hola"; }), "chat");

    config.arena = 1; config.seed = 77; config.totalFighters = 12;
    host.session.HostStart(config);
    Check(Run({&host, &guest}, &net, 5, 1, [&] { return guest.session.playing() && guest.session.snapshotsSeen > 2; }), "la partida empieza en las dos PCs");
    std::vector<float> gap, others; int resets = 0, falls = 0, creatures = 0; uint8_t epoch = host.session.match.fighters[1].epoch; const long upBefore = net.up, downBefore = net.down; const int seenBefore = guest.session.snapshotsSeen;
    // How even the movement of the rivals looks: of the pictures where somebody
    // near is running, how many show them stopped or jumping ahead.
    std::array<int, 2> running{}, uneven{}; std::array<std::array<Vector2, kMaxFighters>, 2> was{}, pace{}; auto picture = Clock::now();
    const auto measure = Clock::now();
    Run({&host, &guest}, &net, 25, 1, {}, [&] {
        const Match &h = host.session.match, &g = guest.session.match;
        if (Clock::now() >= picture) {
            picture += std::chrono::microseconds(33333);
            for (int side = 0; side < 2; ++side) for (int i = 2; i < kMaxFighters; ++i) {
                const Fighter& f = (side ? g : h).fighters[i]; const float went = std::fabs(f.body.pos.x - was[side][i].x), due = std::fabs(f.body.vel.x) / 30;
                                const float before = pace[side][i].x;
                if (f.alive && due > 2.6f && before > 2.6f && went < 60 && Vector2Distance(f.body.pos, g.fighters[1].body.pos) < 220) { ++running[side]; uneven[side] += went < std::min(due, before) * .5f || went > std::max(due, before) * 1.7f; }
                was[side][i] = f.body.pos; pace[side][i].x = due;
            }
        }
        if (h.fighters[1].epoch != epoch) { ++resets; epoch = h.fighters[1].epoch; }
        falls = std::max(falls, static_cast<int>(h.fighters[1].deaths));
        if (h.fighters[1].alive && g.fighters[1].alive) gap.push_back(Vector2Distance(h.fighters[1].body.pos, g.fighters[1].body.pos));
        creatures = std::max(creatures, static_cast<int>(std::count_if(g.fighters.begin() + kContestants, g.fighters.end(), [](const Fighter& f) { return f.active && f.kind && f.scale >= 1 && !f.name.empty(); })));
        for (int i = 2; i < kMaxFighters; ++i) if (h.fighters[i].alive && g.fighters[i].alive && Vector2Distance(h.fighters[i].body.pos, h.fighters[1].body.pos) < 300) others.push_back(Vector2Distance(h.fighters[i].body.pos, g.fighters[i].body.pos));
    });
    const float took = Seconds(Clock::now() - measure);
    auto at = [](std::vector<float>& v, float q) { if (v.empty()) return 9999.0f; std::sort(v.begin(), v.end()); return v[static_cast<size_t>((v.size() - 1) * q)]; };
    const float choppy[2] = {100.0f * uneven[0] / std::max(1, running[0]), 100.0f * uneven[1] / std::max(1, running[1])};
    std::cout << "  imagenes a saltos: anfitrion " << choppy[0] << "% de " << running[0] << ", invitada " << choppy[1] << "% de " << running[1] << "\n";
    std::cout << "  invitada: diferencia de posicion mediana " << at(gap, .5f) << " px, p95 " << at(gap, .95f) << "; rivales mediana " << at(others, .5f) << " px, p95 " << at(others, .95f)
              << "\n  estados recibidos " << (guest.session.snapshotsSeen - seenBefore) / took << "/s, disparos vistos " << guest.shots << " de " << host.shots << ", bajada " << (net.down - downBefore) / took / 1024 << " KB/s, subida " << (net.up - upBefore) / took / 1024
              << " KB/s, paquete mayor " << net.largest << " bytes, perdidos " << net.lost << ", ping " << guest.session.Ping() << " ms\n  reubicaciones " << resets << ", caidas " << falls << std::endl;
    Check(at(gap, .5f) < 30 && at(gap, .95f) < 80, "la invitada se ve donde cree que esta");
    Check(at(others, .5f) < 30 && at(others, .95f) < 90, "los rivales se ven cerca de su lugar real");
    Check(creatures >= 5, "la invitada ve jefes y guardias (" + std::to_string(creatures) + ")");
    Check(guest.session.snapshotsSeen - seenBefore > took * 20, "llegan suficientes estados");
    Check(guest.mine > 5, "la invitada dispara y lo ve (" + std::to_string(guest.mine) + ")");
    Check(net.largest <= 1250, "los paquetes caben en una red normal");
    Check(resets <= falls + 1, "el anfitrion no corrige movimientos validos");
    // An upgrade chosen this very moment is still on its way, so give it a little time.
    const auto same = [&] { return host.session.match.fighters[1].perks == guest.session.match.fighters[1].perks; };
    Run({&host, &guest}, &net, 1, 1, {});
    for (int k = 0; k < 8 && !same(); ++k) Run({&host, &guest}, &net, 1, .25f, {});
    Check(same(), "mismas mejoras en las dos PCs");
    host.session.match.StartHazard(HazardKind::Quake, .2f); host.session.match.Dig(Vector2Add(host.session.match.fighters[0].Center(), {0, 14}), 30);
    Run({&host, &guest}, &net, 4, 1, {});
    host.session.match.StartHazard(HazardKind::Lava, 5);
    Check(Run({&host, &guest}, &net, 3, 1, [&] { return guest.session.match.hazard.kind == HazardKind::Lava; }), "la invitada ve el evento de la arena");
    Run({&host, &guest}, &net, 1.5f, 1, {});
    { int broken = 0, different = 0; const auto &a = host.session.match.map.rows, &b = guest.session.match.map.rows, &c = arenas[1].map.rows; for (size_t y = 0; y < a.size(); ++y) for (size_t x = 0; x < a[y].size(); ++x) { broken += a[y][x] != c[y][x]; different += a[y][x] != b[y][x]; }
      Check(broken > 0 && different <= 6, "los mismos bloques rotos en las dos PCs (" + std::to_string(broken) + " rotos, " + std::to_string(different) + " en camino)"); }
    guest.session.Leave();
    Check(Run({&host}, &net, 25, 1, [&] { return host.session.Lobby().playerCount == 1; }), "si la invitada se va, la partida sigue");
    Check(host.session.playing(), "el anfitrion sigue jugando");
    host.session.Leave();
}

void FullMatch(const std::vector<Arena>& arenas, int round) {
    MatchConfig config;
    std::cout << "Partida completa con cuatro personas\n";
    Player h(arenas); std::deque<Player> guests; for (int i = 0; i < 3; ++i) guests.emplace_back(arenas);
    if (!h.session.Open({"Uno", Outfit::Set(0), 0}, 0)) { Check(false, "abrir otra sala"); return; }
    std::vector<Player*> all{&h}; for (int i = 0; i < 3; ++i) { guests[i].session.Join("127.0.0.1", h.session.host()->GetPort(), {"Invitado " + std::to_string(i + 1), Outfit::Set(i + 2), static_cast<uint8_t>(i + 2)}); all.push_back(&guests[i]); }
    Check(Run(all, nullptr, 5, 1, [&] { return h.session.Lobby().playerCount == 4 && std::string(guests[2].session.Lobby().names[3]).size() > 0; }), "cuatro en la sala");
    {
        config.arena = round ? 4 : 2; config.seed = 300 + round; config.totalFighters = 12; config.mode = static_cast<GameMode>(round);
        std::cout << "  modo " << ModeName(config.mode) << "\n";
        h.session.HostStart(config);
        Check(Run(all, nullptr, 5, 1, [&] { return std::all_of(guests.begin(), guests.end(), [](Player& p) { return p.session.playing(); }); }), "ronda " + std::to_string(round + 1) + " iniciada");
        const bool ended = Run(all, nullptr, round ? 125 : 90, 4, [&] { return h.session.match.over && std::all_of(guests.begin(), guests.end(), [](Player& p) { return p.session.match.over; }); });
        bool same = ended; for (Player& p : guests) { same &= p.session.match.winner == h.session.match.winner; for (int i = 0; i < kMaxFighters; ++i) same &= p.session.match.fighters[i].kills == h.session.match.fighters[i].kills; }
        for (Player& p : guests) same &= p.session.match.config.mode == config.mode;
        Check(ended, "la partida termina en todas las PCs (" + std::to_string(static_cast<int>(h.session.match.time)) + " s)");
        Check(same, "mismo ganador y mismos kills en todas");
        h.session.BackToLobby();
        Check(Run(all, nullptr, 5, 1, [&] { return std::all_of(guests.begin(), guests.end(), [](Player& p) { return !p.session.playing() && p.session.InLobby(); }); }), "todos regresan a la sala");
        // The second match of a room: the host has to listen to the guests from its first second.
        config.seed += 50; h.session.HostStart(config);
        Run(all, nullptr, 5, 1, [&] { return std::all_of(guests.begin(), guests.end(), [](Player& p) { return p.session.playing(); }); });
        std::vector<Vector2> from; for (int s = 1; s <= 3; ++s) from.push_back(h.session.match.fighters[s].body.pos);
        std::array<float, 3> gone{};
        Run(all, nullptr, 6, 1, {}, [&] { for (size_t s = 0; s < 3; ++s) gone[s] = std::max(gone[s], Vector2Distance(from[s], h.session.match.fighters[s + 1].body.pos)); });
        float apart = 0; for (size_t s = 1; s <= 3; ++s) if (h.session.match.fighters[s].alive && guests[s - 1].session.match.fighters[s].alive) apart = std::max(apart, Vector2Distance(h.session.match.fighters[s].body.pos, guests[s - 1].session.match.fighters[s].body.pos));
        const float least = *std::min_element(gone.begin(), gone.end());
        Check(least > 10 && apart < 60, "en la segunda partida los invitados se mueven (" + std::to_string(static_cast<int>(least)) + " px) y el anfitrion los ve donde estan (a " + std::to_string(static_cast<int>(apart)) + " px)");
        h.session.BackToLobby();
    }
    h.session.Leave();
    Check(Run(all, nullptr, 20, 1, [&] { return std::all_of(guests.begin(), guests.end(), [](Player& p) { return !p.session.Online() && !p.session.error().empty(); }); }), "si el anfitrion cierra, todos reciben aviso");
}

void Errors(const std::vector<Arena>& arenas) {
    MatchConfig config; config.seed = 301;
    std::cout << "Errores\n";
    Player lost(arenas); const auto t = Clock::now(); lost.session.Join("nombre-que-no-existe.invalid", 7777, {});
    Check(Seconds(Clock::now() - t) < .25f, "buscar un nombre no congela el juego");
    Check(Run({&lost}, nullptr, 20, 1, [&] { return !lost.session.Online(); }) && !lost.session.error().empty(), "nombre inexistente: " + lost.session.error());
    Match m; config.arena = 0; m.Start(arenas[0], config, {}); Rng rng{8};
    std::vector<uint8_t> good = WriteSnapshot(m, 0, 5);
    for (int i = 0; i < 20000; ++i) {
        std::vector<uint8_t> bad = good; bad.resize(1 + static_cast<size_t>(rng.Unit() * (bad.size() - 1)));
        if (rng.Chance(.5f)) bad = good;
        for (int k = 0; k < 6; ++k) bad[1 + static_cast<size_t>(rng.Unit() * .999f * std::max<size_t>(1, bad.size() - 1)) % std::max<size_t>(1, bad.size() - 1)] = static_cast<uint8_t>(rng.Unit() * 255);
        Match r; if (i % 500 == 0) r.Start(arenas[0], config, {}, true); uint32_t tick = 0; ReadSnapshot(r, i % 4, bad, tick);
        bad[0] = static_cast<uint8_t>(net::PacketType::Events); std::vector<Event> out; ReadEvents(bad, out);
        for (const Event& e : out) if (e.type == EventType::ShotSpawn) r.SpawnReplicaShot(e);
    }
    Check(true, "20000 paquetes dañados sin fallar");
}

int Serve(const std::vector<Arena>& arenas, uint16_t port, int seconds, int arena, bool room = false) {
    Player host(arenas); host.session.useRooms = room; bool told = !room;
    if (!host.session.Open({"PruebaHost", Outfit::Set(0), 0}, port)) { std::cerr << "ERROR: " << host.session.error() << '\n'; return 1; }
    std::cout << "ESCUCHANDO UDP " << port << " casa=" << host.session.host()->GetLanIP() << " tailscale=" << host.session.host()->GetTailscaleIP() << std::endl;
    bool served = false; float worst = 0; auto lastMove = Clock::now(); Vector2 last{}; size_t chats = 0; int resets = 0; uint8_t epoch = 0;
    Run({&host}, nullptr, static_cast<float>(seconds), 1, {}, [&] {
        Session& s = host.session;
        if (!told && s.host()->Room().Announced()) { told = true; std::cout << "CODIGO " << s.host()->RoomCode() << std::endl; }
        for (; chats < s.chat.size(); ++chats) { std::cout << "CHAT " << s.chat[chats].sender << ": " << s.chat[chats].text << std::endl; if (s.chat[chats].text == "hola") s.host()->BroadcastChat("PruebaHost", "recibido"); }
        if (!s.playing() && s.Lobby().playerCount > 1 && (room || std::string(s.Lobby().names[1]) == "PruebaRemota")) { std::cout << "ENTRA " << s.Lobby().names[1] << std::endl; MatchConfig c; c.arena = arena; c.seed = 11; s.HostStart(c); lastMove = Clock::now(); served = true; epoch = s.match.fighters[1].epoch; std::cout << "PARTIDA INICIADA" << std::endl; }
        else if (s.playing() && (s.match.over || s.Lobby().playerCount == 1)) { std::cout << "PARTIDA TERMINADA" << std::endl; s.BackToLobby(); }
        else if (s.playing() && s.match.fighters[1].alive) {
            const Fighter& f = s.match.fighters[1]; if (f.epoch != epoch) { ++resets; epoch = f.epoch; }
            if (Vector2Distance(f.body.pos, last) > .01f || Vector2Length(f.body.vel) < 1) { lastMove = Clock::now(); last = f.body.pos; } else worst = std::max(worst, Seconds(Clock::now() - lastMove));
        }
    });
    std::cout << (served ? "OK: se jugo con otra PC; mayor pausa de sus controles " + std::to_string(static_cast<int>(worst * 1000)) + " ms, reubicaciones " + std::to_string(resets) : "SIN JUGADORES") << std::endl;
    return served ? 0 : 1;
}

int Play(const std::vector<Arena>& arenas, const std::string& address, uint16_t port, int seconds) {
    Player p(arenas);
    const auto start = Clock::now();
    if (!p.session.Join(address, port, {"PruebaRemota", Outfit::Set(7), 3}) || !Run({&p}, nullptr, 20, 1, [&] { return p.session.InLobby() || !p.session.Online(); }) || !p.session.InLobby()) { std::cerr << "ERROR: " << p.session.error() << '\n'; return 1; }
    std::cout << "SALA en " << static_cast<int>(Seconds(Clock::now() - start) * 1000) << " ms" << std::endl;
    p.session.Chat("hola");
    std::vector<int> pings; int seen = 0; float worst = 0; auto lastSeen = Clock::now(); bool began = false; float played = 0; auto last = Clock::now(); std::vector<float> jumps;
    Run({&p}, nullptr, static_cast<float>(seconds), 1, [&] { return !p.session.Online(); }, [&] {
        const auto now = Clock::now(); const float dt = Seconds(now - last); last = now;
        if (!p.session.playing()) { seen = 0; return; }
        if (!began) { began = true; std::cout << "PARTIDA RECIBIDA" << std::endl; }
        played += dt;
        if (p.session.snapshotsSeen != seen) {
            if (seen) worst = std::max(worst, Seconds(now - lastSeen));
            seen = p.session.snapshotsSeen; lastSeen = now; pings.push_back(p.session.Ping());
            for (int i = 0; i < kMaxFighters; ++i) if (i != p.session.me() && p.session.match.fighters[i].alive) jumps.push_back(Vector2Distance(p.session.match.fighters[i].net, p.session.match.fighters[i].body.pos));
        }
    });
    if (!p.session.Online()) { std::cerr << "ERROR: " << p.session.error() << '\n'; return 1; }
    const bool chat = std::any_of(p.session.chat.begin(), p.session.chat.end(), [](const net::ChatEntry& c) { return c.text == "recibido"; });
    if (pings.empty()) { std::cerr << "ERROR: hubo sala pero no llego la partida\n"; return 1; }
    std::sort(pings.begin(), pings.end()); std::sort(jumps.begin(), jumps.end());
    std::cout << "ESTADOS " << pings.size() / played << "/s de 30, MAYOR PAUSA " << static_cast<int>(worst * 1000) << " ms\nPING ms: mediana " << pings[pings.size() / 2] << ", p95 " << pings[pings.size() * 95 / 100] << ", max " << pings.back()
              << "\nCORRECCION DE RIVALES px: mediana " << jumps[jumps.size() / 2] << ", p95 " << jumps[jumps.size() * 95 / 100]
              << "\nDISPAROS " << p.shots << " (propios " << p.mine << "), KILLS " << p.kills << ", COFRES " << p.chests << ", MEJORAS " << p.perks << ", CHAT " << (chat ? "si" : "no") << std::endl;
    const bool ok = chat && p.shots > 0 && pings.size() / played > 20;
    std::cout << (ok ? "OK" : "FALLO") << std::endl;
    return ok ? 0 : 1;
}
bool Number(const char* text, long low, long high, long& v) { char* end = nullptr; v = std::strtol(text, &end, 10); return end != text && !*end && v >= low && v <= high; }
}  // namespace

int main(int argc, char** argv) {
    const auto arenas = BuildArenas();
    long port = 0, seconds = 0, arena = 1;
    if (argc <= 2) {  // no argument: every part in a row
        const std::string part = argc == 2 ? argv[1] : "";
        if (part.empty() || part == "red") BadConnection(arenas);
        if (part.empty() || part == "partida1") FullMatch(arenas, 0);
        if (part.empty() || part == "partida2") FullMatch(arenas, 1);
        if (part.empty() || part == "partida3") FullMatch(arenas, 2);
        if (part.empty() || part == "errores") Errors(arenas);
        std::cout << (failures ? "FALLO" : "OK") << std::endl; return failures ? 1 : 0; }
    if (argc >= 4 && !std::strcmp(argv[1], "--serve") && Number(argv[2], 1, 65535, port) && Number(argv[3], 1, 3600, seconds) && (argc == 4 || Number(argv[4], 0, static_cast<long>(arenas.size()) - 1, arena))) return Serve(arenas, static_cast<uint16_t>(port), static_cast<int>(seconds), static_cast<int>(arena));
    // A room with a code for whoever joins, such as a phone.
    if (argc == 3 && !std::strcmp(argv[1], "--sala") && Number(argv[2], 1, 3600, seconds)) return Serve(arenas, 0, static_cast<int>(seconds), 1, true);
    if (argc == 5 && !std::strcmp(argv[1], "--play") && Number(argv[3], 1, 65535, port) && Number(argv[4], 1, 3600, seconds)) return Play(arenas, argv[2], static_cast<uint16_t>(port), static_cast<int>(seconds));
    std::cerr << "Uso: (sin argumentos) | --serve PUERTO SEGUNDOS [ARENA] | --play DIRECCION PUERTO SEGUNDOS\n";
    return 2;
}
