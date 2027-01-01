// The public server with people made of bots, over the real network code.
//   ArenaServidorPrueba                                     automatic checks
//   ArenaServidorPrueba --carga HOST PUERTO PERSONAS SEGUNDOS   that many play Chaos in a running server
#include "server/Server.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <iostream>
#include <thread>
using namespace ac;
using namespace ac::royale;
using Clock = std::chrono::steady_clock;
namespace {
int failures = 0;
void Check(bool ok, const std::string& what) { std::cout << (ok ? "  ok     " : "  FALLO  ") << what << std::endl; failures += !ok; }
float Seconds(Clock::duration d) { return std::chrono::duration<float>(d).count(); }
struct Person {
    explicit Person(const std::vector<Arena>& arenas) : session(arenas) { session.useRooms = false; }
    Session session; BotBrain brain; int matches{0}, corrected{0}, falls{0}; uint8_t epoch{0}; float walked{0}; Vector2 was{};
    void Tick(float dt) {
        session.Poll();
        if (session.started) { session.started = false; brain.Reset(); ++matches; epoch = 0; was = {}; }
        if (!session.playing()) return;
        session.Update(brain.Think(session.match, session.me(), dt), dt);
        const Fighter& f = session.match.fighters[session.me()];
        if (f.epoch != epoch) { epoch = f.epoch; ++corrected; }
        for (const Event& e : session.events) falls += e.type == EventType::Kill && e.a == session.me();
        session.events.clear();
    }
};
std::string Name(int i) { return "Persona " + std::to_string(i + 1); }

template <typename Done> bool Run(server::Server& s, std::vector<Person*> people, float seconds, Done done) {
    const auto begun = Clock::now(); auto last = begun;
    while (Seconds(Clock::now() - begun) < seconds) {
        const auto now = Clock::now(); const float dt = Seconds(now - last); last = now;
        s.Tick(1); for (Person* p : people) p->Tick(dt);
        if (done()) return true;
    }
    return false;
}
const auto kNever = [] { return false; };

void Public(const std::vector<Arena>& arenas) {
    std::cout << "Buscar partida\n";
    server::Settings o; o.port = 0; o.gather = 3; o.results = 2; o.perAddress = 20;
    server::Server s(o); Check(s.Start(), "el servidor abre");
    std::deque<Person> p; for (int i = 0; i < 4; ++i) p.emplace_back(arenas);
    for (int i = 0; i < 3; ++i) p[static_cast<size_t>(i)].session.JoinServer("127.0.0.1", s.port(), {Name(i), Outfit::Set(i), static_cast<uint8_t>(i)}, net::Want::Find, GameMode::Deathmatch);
    p[3].session.JoinServer("127.0.0.1", s.port(), {Name(3), Outfit::Set(3), 3}, net::Want::Find, GameMode::Teams);
    std::vector<Person*> all; for (Person& x : p) all.push_back(&x);
    Check(Run(s, all, 5, [&] { return std::all_of(p.begin(), p.end(), [](Person& x) { return x.session.InLobby(); }) && p[0].session.Lobby().playerCount == 3; }), "tres que buscan lo mismo caen en la misma sala");
    Check(s.Rooms() == 2 && p[3].session.Lobby().playerCount == 1, "otro modo, otra sala");
    Check(p[0].session.Kind() == net::RoomKind::Public && !p[0].session.Boss() && p[0].session.Wait() > 0, "nadie manda y hay cuenta regresiva");
    Check(Run(s, all, 8, [&] { return std::all_of(p.begin(), p.end(), [](Person& x) { return x.session.playing() && x.session.snapshotsSeen > 3; }); }), "las dos partidas empiezan solas, tambien la de una persona");
    const Match& m = p[0].session.match; int fighters = 0; for (int i = 0; i < kContestants; ++i) fighters += m.fighters[static_cast<size_t>(i)].active;
    Check(p[0].session.me() == 0 && m.fighters[1].name == Name(1) && fighters == 12, "hay una persona en el lugar 1 y los bots completan 12");
    std::array<Vector2, 3> from; for (int i = 0; i < 3; ++i) from[static_cast<size_t>(i)] = p[1].session.match.fighters[static_cast<size_t>(i)].body.pos;
    std::array<float, 3> gone{};
    for (Person& x : p) x.corrected = x.falls = 0;
    Run(s, all, 12, [&] { for (size_t i = 0; i < 3; ++i) gone[i] = std::max(gone[i], Vector2{p[1].session.match.fighters[i].body.pos.x - from[i].x, 0}.x * (p[1].session.match.fighters[i].body.pos.x > from[i].x ? 1.0f : 0.0f) + std::max(0.0f, from[i].x - p[1].session.match.fighters[i].body.pos.x)); return false; });
    Check(*std::min_element(gone.begin(), gone.end()) > 30, "se ven moverse entre ellos");
    int corrected = 0, falls = 0; for (Person& x : p) { corrected += x.corrected; falls += x.falls; }
    Check(corrected <= falls + 2, "el servidor no corrige movimientos validos (" + std::to_string(corrected) + " en " + std::to_string(falls) + " caidas)");
    p[0].session.Chat("hola"); Check(Run(s, all, 3, [&] { return !p[1].session.chat.empty() && p[1].session.chat.back().text == "hola" && p[1].session.chat.back().sender == Name(0); }), "chat");
    // Somebody who says to be gone away is sent back.
    { Person& cheat = p[2]; cheat.corrected = 0; auto& f = cheat.session.match.fighters[static_cast<size_t>(cheat.session.me())];
      auto next = Clock::now(); Run(s, all, 12, [&] { if (f.alive && Clock::now() > next) { next = Clock::now() + std::chrono::milliseconds(700); f.body.pos.x += f.body.pos.x > 1500 ? -500.0f : 500.0f; } return cheat.corrected > 2; }); Check(cheat.corrected > 2, "volar por el mapa no funciona"); }
    p[3].session.Leave(); all.pop_back();
    Check(Run(s, all, 5, [&] { return s.Rooms() == 1; }), "la sala vacia se cierra");
    p[0].session.Leave(); all.erase(all.begin());
    Check(Run(s, all, 5, [&] { return p[1].session.Lobby().playerCount == 2; }) && p[1].session.playing(), "si alguien se va la partida sigue");
    s.Stop(); const bool told = Run(s, all, 5, [&] { return !p[1].session.Online() && !p[2].session.Online(); }); Check(told && p[1].session.error().find("reiniciando") != std::string::npos, "al cerrar el servidor avisa: " + p[1].session.error());
}

void Next(const std::vector<Arena>& arenas) {
    std::cout << "Una partida tras otra\n";
    server::Settings o; o.port = 0; o.gather = 1; o.results = 2; o.perAddress = 20; server::Server s(o); s.Start();
    Person a(arenas), b(arenas); a.session.JoinServer("127.0.0.1", s.port(), {"Ana", Outfit::Set(1), 1}, net::Want::Find, GameMode::Chaos);
    b.session.JoinServer("127.0.0.1", s.port(), {"Beto", Outfit::Set(2), 2}, net::Want::Find, GameMode::Chaos);
    // Two bots in the middle of a crowd do not last: when both are out, the room goes on.
    Check(Run(s, {&a, &b}, 230, [&] { return a.matches >= 2 && b.matches >= 2; }), "cuando ya no queda ninguna persona empieza otra, en la misma sala");
    Vector2 from{}; bool set = false; float moved = 0;  // everybody takes their place first
    Run(s, {&a, &b}, 13, [&] { const Vector2 at = b.session.match.fighters[static_cast<size_t>(a.session.me())].body.pos; if (!set && b.session.snapshotsSeen > 5) { from = at; set = true; } if (set) moved = std::max(moved, std::hypot(at.x - from.x, at.y - from.y)); return false; });
    Check(moved > 20, "y en la segunda se siguen moviendo");
}

void Private(const std::vector<Arena>& arenas) {
    std::cout << "Sala con codigo\n";
    server::Settings o; o.port = 0; o.perAddress = 20; server::Server s(o); s.Start();
    Person boss(arenas), guest(arenas), lost(arenas);
    boss.session.JoinServer("127.0.0.1", s.port(), {"Jefa", Outfit::Set(1), 1}, net::Want::Create, GameMode::Chaos);
    Check(Run(s, {&boss}, 5, [&] { return boss.session.InLobby(); }) && boss.session.Boss(), "quien crea la sala manda");
    const std::string code = boss.session.Lobby().code; Check(code.size() == 9 && code[0] == 'S', "codigo " + code);
    guest.session.JoinServer("127.0.0.1", s.port(), {"Invitado", Outfit::Set(2), 2}, net::Want::Code, GameMode::Chaos, code);
    lost.session.JoinServer("127.0.0.1", s.port(), {"Perdido", Outfit::Set(3), 3}, net::Want::Code, GameMode::Chaos, "SAAA-AAAA");
    Check(Run(s, {&boss, &guest, &lost}, 5, [&] { return guest.session.InLobby() && boss.session.Lobby().playerCount == 2 && !lost.session.Online(); }) && !guest.session.Boss(), "el invitado entra con el codigo");
    Check(lost.session.error().find("no existe") != std::string::npos, "codigo equivocado: " + lost.session.error());
    MatchConfig c; c.mode = GameMode::Teams; c.totalFighters = 9; c.arena = 7; c.skill = BotSkill::Easy; boss.session.SetLobby(c);
    Check(Run(s, {&boss, &guest}, 5, [&] { const auto l = guest.session.Lobby(); return l.arena == 7 && l.fighters == 10 && (l.mode & 0x7f) == 2; }), "las reglas llegan a todos, con equipos parejos");
    guest.session.SetLobby(MatchConfig{}); guest.session.HostStart(MatchConfig{}); Run(s, {&boss, &guest}, 1, kNever);
    Check(!boss.session.playing() && guest.session.Lobby().arena == 7, "el invitado no puede cambiarlas ni empezar");
    boss.session.HostStart(c); Check(Run(s, {&boss, &guest}, 5, [&] { return boss.session.playing() && guest.session.playing() && guest.session.snapshotsSeen > 3; }), "empieza cuando ella dice");
    const Match& m = boss.session.match; Check(m.config.arena == 7 && m.fighters[0].team == m.fighters[1].team, "misma arena y los amigos en el mismo equipo");
    boss.session.BackToLobby(); Check(Run(s, {&boss, &guest}, 5, [&] { return !boss.session.playing() && !guest.session.playing(); }), "todos vuelven a la sala");
    boss.session.Leave(); Check(Run(s, {&guest}, 5, [&] { return guest.session.Boss(); }), "si se va, manda el siguiente");
}

struct Raw {  // a client that does what it wants
    ENetHost* host{enet_host_create(nullptr, 1, net::NUM_CHANNELS, 0, 0)}; ENetPeer* peer{nullptr}; bool in{false}, out{false}; uint32_t why{0};
    Raw(uint16_t port, uint32_t version) { ENetAddress a{}; enet_address_set_host_ip(&a, "127.0.0.1"); a.port = port; peer = enet_host_connect(host, &a, net::NUM_CHANNELS, version); }
    ~Raw() { enet_host_destroy(host); }
    void Tick() { ENetEvent e{}; while (enet_host_service(host, &e, 0) > 0) { in |= e.type == ENET_EVENT_TYPE_CONNECT; if (e.type == ENET_EVENT_TYPE_DISCONNECT) { out = true; why = e.data; } if (e.type == ENET_EVENT_TYPE_RECEIVE) enet_packet_destroy(e.packet); } }
    void Send(const void* d, size_t n) { enet_peer_send(peer, 0, enet_packet_create(d, n, ENET_PACKET_FLAG_RELIABLE)); }
};
void Limits(const std::vector<Arena>& arenas) {
    std::cout << "Limites\n";
    server::Settings o; o.port = 0; o.perAddress = 3; server::Server s(o); s.Start();
    auto wait = [&](std::vector<Raw*> raw, float seconds, auto done) { return Run(s, {}, seconds, [&] { for (Raw* r : raw) r->Tick(); return done(); }); };
    { Raw old(s.port(), 9), older(s.port(), 8), newer(s.port(), 999);
      Check(wait({&old, &older, &newer}, 5, [&] { return old.out && older.out && newer.out; }) && old.why == 9 && older.why == 8 && newer.why == net::PROTOCOL_VERSION, "a cada version vieja se le avisa en su idioma"); }
    { Raw mute(s.port(), net::PROTOCOL_VERSION); Check(wait({&mute}, 12, [&] { return mute.out; }) && mute.why == net::BYE_KICKED, "quien no dice a que viene se va"); }
    { Raw junk(s.port(), net::PROTOCOL_VERSION); Rng rng{5}; int sent = 0; wait({&junk}, 2, [&] { return junk.in; });
      net::NetJoinInfo hi; hi.want = static_cast<uint8_t>(net::Want::Find); std::memset(hi.name, 'x', sizeof(hi.name)); junk.Send(&hi, sizeof(hi));
      wait({&junk}, 1, [&] { if (++sent % 8 == 0 && !junk.out) { std::vector<uint8_t> b(1 + rng.Next() % 300); for (uint8_t& v : b) v = static_cast<uint8_t>(rng.Next()); b[0] %= 12; junk.Send(b.data(), b.size()); } return false; });
      Check(s.Rooms() == 1 || junk.out, "la basura no tira el servidor");
      wait({&junk}, 5, [&] { if (!junk.out) for (int i = 0; i < 40; ++i) junk.Send("\x05", 1); return junk.out; }); Check(junk.out && junk.why == net::BYE_KICKED, "quien inunda se va"); }
    wait({}, .5f, kNever);
    std::deque<Person> p; std::vector<Person*> all; for (int i = 0; i < 4; ++i) { p.emplace_back(arenas); }
    for (int i = 0; i < 4; ++i) { all.push_back(&p[static_cast<size_t>(i)]); p[static_cast<size_t>(i)].session.JoinServer("127.0.0.1", s.port(), {Name(i), {}, 0}, net::Want::Find, GameMode::GunGame); }
    Check(Run(s, all, 5, [&] { return std::count_if(p.begin(), p.end(), [](Person& x) { return x.session.InLobby(); }) == 3 && std::count_if(p.begin(), p.end(), [](Person& x) { return !x.session.Online(); }) == 1; }), "tres por red y la cuarta recibe el motivo");
    for (Person& x : p) if (!x.session.Online()) std::cout << "         " << x.session.error() << "\n";
}

int Crowd(const std::vector<Arena>& arenas, const std::string& host, uint16_t port, int people, int seconds) {
    std::deque<Person> p; for (int i = 0; i < people; ++i) { p.emplace_back(arenas); p.back().session.JoinServer(host, port, {Name(i), Outfit::Set(i), static_cast<uint8_t>(i % 8)}, net::Want::Find, i % 4 ? GameMode::Chaos : GameMode::Teams); std::this_thread::sleep_for(std::chrono::milliseconds(20)); for (Person& x : p) x.Tick(0); }
    const auto begun = Clock::now(); auto last = begun; std::vector<int> seen(p.size()); std::vector<Clock::time_point> when(p.size(), begun); std::vector<float> gaps; float played = 0; long states = 0;
    while (Seconds(Clock::now() - begun) < seconds) {
        const auto now = Clock::now(); const float dt = Seconds(now - last); last = now;
        for (size_t i = 0; i < p.size(); ++i) {
            p[i].Tick(dt); const Session& s = p[i].session; if (!s.playing()) { seen[i] = 0; continue; }
            played += dt; if (s.snapshotsSeen == seen[i]) continue;
            if (seen[i]) { gaps.push_back(Seconds(now - when[i])); states += s.snapshotsSeen - seen[i]; } seen[i] = s.snapshotsSeen; when[i] = now;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    int inside = 0, corrected = 0, falls = 0; for (Person& x : p) { inside += x.session.Online(); corrected += x.corrected; falls += x.falls; if (!x.session.Online()) std::cout << "fuera: " << x.session.error() << "\n"; }
    std::sort(gaps.begin(), gaps.end()); if (gaps.empty()) { std::cout << "FALLO: nadie jugo\n"; return 1; }
    const float rate = states / std::max(1.0f, played), late = gaps[gaps.size() * 99 / 100];
    std::cout << "dentro " << inside << " de " << people << ", estados " << rate << "/s de 30, pausa p99 " << late * 1000 << " ms, mayor " << gaps.back() * 1000 << " ms, correcciones " << corrected << " en " << falls << " caidas" << std::endl;
    const bool ok = inside == people && rate > 27 && late < .1f; std::cout << (ok ? "OK" : "FALLO") << std::endl; return ok ? 0 : 1;
}
}  // namespace
int main(int argc, char** argv) {
    const auto arenas = BuildArenas();
    if (argc == 6 && !std::strcmp(argv[1], "--carga")) return Crowd(arenas, argv[2], static_cast<uint16_t>(std::atoi(argv[3])), std::atoi(argv[4]), std::atoi(argv[5]));
    const std::string part = argc > 1 ? argv[1] : "";
    enet_initialize();
    if (part.empty() || part == "buscar") Public(arenas);
    if (part.empty() || part == "seguir") Next(arenas);
    if (part.empty() || part == "codigo") Private(arenas);
    if (part.empty() || part == "limites") Limits(arenas);
    std::cout << (failures ? "FALLO" : "OK") << std::endl; return failures ? 1 : 0;
}
