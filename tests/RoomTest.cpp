// Room codes. Without arguments: everything against local fakes of the mailbox
// and the STUN servers. "--real": the public services, both ends on this PC.
// "--host SECONDS" / "--join CODE": two PCs, printing what happened.
#include "net/NetClient.h"
#include "net/NetHost.h"
#include "net/Crypto.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <bcrypt.h>
#include <atomic>
#include <chrono>
#include <cstring>
#include <iostream>
#include <map>
#include <mutex>
#include <string>
#include <thread>
using namespace ac::net;
using namespace std::chrono_literals;
namespace {
using Clock = std::chrono::steady_clock;
int failures = 0;
void Check(bool ok, const std::string& what) { std::cout << (ok ? "  ok  " : "  MAL ") << what << std::endl; failures += !ok; }

// Phones do not have BCrypt: their own cryptography must give the same bytes.
void PhoneCrypto() {
    auto hex = [](const auto& bytes) { std::string s; for (uint8_t b : bytes) { s += "0123456789abcdef"[b >> 4]; s += "0123456789abcdef"[b & 15]; } return s; };
    portable::Sha256 sha; sha.Add(reinterpret_cast<const uint8_t*>("abc"), 3); Check(hex(sha.End()) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "SHA-256 del celular");
    BCRYPT_ALG_HANDLE hash = nullptr, aes = nullptr; BCRYPT_KEY_HANDLE key = nullptr;
    BCryptOpenAlgorithmProvider(&hash, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG); std::vector<uint8_t> mine(64); std::string code = "K7QM-3XTA", salt = "ArenaColiseum/sala/1";
    BCryptDeriveKeyPBKDF2(hash, reinterpret_cast<PUCHAR>(code.data()), static_cast<ULONG>(code.size()), reinterpret_cast<PUCHAR>(salt.data()), static_cast<ULONG>(salt.size()), 200000, mine.data(), 64, 0); BCryptCloseAlgorithmProvider(hash, 0);
    const auto start = Clock::now(); const auto theirs = portable::Pbkdf2(code, salt, 200000, 64);
    Check(mine == theirs, "el celular saca la misma clave del codigo (" + std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count()) + " ms)");
    BCryptOpenAlgorithmProvider(&aes, BCRYPT_AES_ALGORITHM, nullptr, 0); BCryptSetProperty(aes, BCRYPT_CHAINING_MODE, reinterpret_cast<PUCHAR>(const_cast<wchar_t*>(BCRYPT_CHAIN_MODE_GCM)), sizeof(BCRYPT_CHAIN_MODE_GCM), 0);
    BCryptGenerateSymmetricKey(aes, &key, nullptr, 0, mine.data(), 32, 0); bool same = true, opens = true, rejects = true;
    for (size_t size = 0; size < 70; ++size) {
        std::vector<uint8_t> text(size), cipher(size + 1), back; for (size_t i = 0; i < size; ++i) text[i] = static_cast<uint8_t>(i * 37 + size);
        uint8_t nonce[12], tag[16]; for (int i = 0; i < 12; ++i) nonce[i] = static_cast<uint8_t>(size * 11 + i);
        BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info; BCRYPT_INIT_AUTH_MODE_INFO(info); info.pbNonce = nonce; info.cbNonce = 12; info.pbTag = tag; info.cbTag = 16; ULONG done = 0; uint8_t none = 0;
        BCryptEncrypt(key, size ? text.data() : &none, static_cast<ULONG>(size), &info, nullptr, 0, cipher.data(), static_cast<ULONG>(size), &done, 0); cipher.resize(size);
        std::vector<uint8_t> sealed(nonce, nonce + 12); sealed.insert(sealed.end(), cipher.begin(), cipher.end()); sealed.insert(sealed.end(), tag, tag + 16);
        same &= portable::Seal(mine.data(), nonce, text) == sealed; opens &= portable::Open(mine.data(), sealed, back) && back == text;
        sealed[size % sealed.size()] ^= 1; rejects &= !portable::Open(mine.data(), sealed, back);
    }
    BCryptDestroyKey(key); BCryptCloseAlgorithmProvider(aes, 0);
    Check(same, "el celular cifra igual que la PC"); Check(opens, "el celular abre lo que cifra la PC"); Check(rejects, "el celular rechaza mensajes alterados");
}

// Minimal ntfy: stores lines per topic; GET .../raw replays or streams them.
struct FakeMailbox {
    SOCKET listener; uint16_t port; std::atomic<bool> stop{false}; std::mutex lock; std::map<std::string, std::string> topics; std::thread loop; std::atomic<int> posts{0};
    FakeMailbox() {
        listener = socket(AF_INET, SOCK_STREAM, 0); sockaddr_in a{}; a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); int n = sizeof(a);
        bind(listener, reinterpret_cast<sockaddr*>(&a), n); listen(listener, 16); getsockname(listener, reinterpret_cast<sockaddr*>(&a), &n); port = ntohs(a.sin_port);
        loop = std::thread([this] { while (!stop) { SOCKET s = accept(listener, nullptr, nullptr); if (s != INVALID_SOCKET) std::thread([this, s] { Serve(s); }).detach(); } });
    }
    ~FakeMailbox() { stop = true; closesocket(listener); loop.join(); std::this_thread::sleep_for(200ms); }
    void Serve(SOCKET s) {
        std::string in; char b[4096]; size_t head, need = 0;
        for (;;) { int n = recv(s, b, sizeof(b), 0); if (n <= 0) { closesocket(s); return; } in.append(b, n); if ((head = in.find("\r\n\r\n")) == std::string::npos) continue; const size_t c = in.find("Content-Length: "); need = c == std::string::npos ? 0 : std::stoul(in.substr(c + 16)); if (in.size() >= head + 4 + need) break; }
        const size_t space = in.find(' '); std::string path = in.substr(space + 1, in.find(' ', space + 1) - space - 1);
        const bool post = in[0] == 'P', poll = path.find("poll=1") != std::string::npos; const std::string topic = path.substr(0, path.find('/', 1));
        std::string out = "HTTP/1.1 200 OK\r\nConnection: close\r\n\r\n"; size_t sent;
        { std::lock_guard<std::mutex> h(lock); if (post) { topics[topic] += in.substr(head + 4, need) + "\n"; ++posts; } sent = topics[topic].size(); if (poll) out += topics[topic]; }
        send(s, out.data(), static_cast<int>(out.size()), 0);
        while (!post && !poll && !stop) { std::string more; { std::lock_guard<std::mutex> h(lock); more = topics[topic].substr(sent); } sent += more.size(); if (more.empty()) more = ""; else if (send(s, more.data(), static_cast<int>(more.size()), 0) < 0) break; std::this_thread::sleep_for(20ms); }
        closesocket(s);
    }
};
// STUN server that can answer a different port, like a strict router would show.
struct FakeStun {
    SOCKET s; uint16_t port; std::atomic<bool> stop{false}; std::thread loop;
    std::atomic<uint32_t> fixedHost{0}; std::atomic<uint16_t> fixedPort{0};  // answer always this instead of the truth
    explicit FakeStun(int shift) {
        s = socket(AF_INET, SOCK_DGRAM, 0); sockaddr_in a{}; a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); int n = sizeof(a); bind(s, reinterpret_cast<sockaddr*>(&a), n); getsockname(s, reinterpret_cast<sockaddr*>(&a), &n); port = ntohs(a.sin_port);
        DWORD wait = 100; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<char*>(&wait), sizeof(wait));
        loop = std::thread([this, shift] { while (!stop) { uint8_t in[64], out[32]{}; sockaddr_in from{}; int size = sizeof(from); if (recvfrom(s, reinterpret_cast<char*>(in), 64, 0, reinterpret_cast<sockaddr*>(&from), &size) != 20) continue;
            std::memcpy(out, in, 20); out[0] = 1; out[1] = 1; out[3] = 12; out[21] = 0x20; out[23] = 8; out[25] = 1; const sockaddr_in asker = from; if (fixedPort) { from.sin_addr.s_addr = fixedHost; from.sin_port = htons(fixedPort); } const uint16_t p = static_cast<uint16_t>((ntohs(from.sin_port) + shift) ^ 0x2112); out[26] = p >> 8; out[27] = p & 255; std::memcpy(out + 28, &from.sin_addr, 4); for (int i = 0; i < 4; ++i) out[28 + i] ^= in[4 + i];
            sendto(s, reinterpret_cast<char*>(out), 32, 0, reinterpret_cast<const sockaddr*>(&asker), size); } });
    }
    ~FakeStun() { stop = true; loop.join(); closesocket(s); }
};
// A home router in front of the host and, in front of the guest, the network of
// a mobile operator: a new random port for every socket, closed to strangers.
struct FakeOperator {
    struct Door { SOCKET s; sockaddr_in guest; bool open; };
    static SOCKET Bind(const char* ip, uint16_t port) {
        SOCKET s = socket(AF_INET, SOCK_DGRAM, 0); sockaddr_in a{}; a.sin_family = AF_INET; inet_pton(AF_INET, ip, &a.sin_addr); a.sin_port = htons(port); u_long now = 1; ioctlsocket(s, FIONBIO, &now);
        BOOL off = FALSE; DWORD got = 0; WSAIoctl(s, _WSAIOW(IOC_VENDOR, 12), &off, sizeof(off), nullptr, 0, &got, nullptr, nullptr);
        if (bind(s, reinterpret_cast<sockaddr*>(&a), sizeof(a)) != 0) { closesocket(s); return INVALID_SOCKET; } return s;
    }
    SOCKET house; uint16_t housePort{0}; std::atomic<uint16_t> hostPort{0}; std::atomic<bool> stop{false}; std::vector<Door> doors; std::thread loop; std::atomic<int> tries{0};
    FakeOperator() {
        house = Bind("127.0.0.3", 0); sockaddr_in a{}; int n = sizeof(a); getsockname(house, reinterpret_cast<sockaddr*>(&a), &n); housePort = ntohs(a.sin_port);
        loop = std::thread([this] { while (!stop) { Turn(); std::this_thread::sleep_for(1ms); } });
    }
    ~FakeOperator() { stop = true; loop.join(); closesocket(house); for (auto& d : doors) closesocket(d.s); }
    void Turn() {
        char data[2048]; sockaddr_in from{}; int size = sizeof(from), n;
        for (int k = 0; k < 400 && (n = recvfrom(house, data, sizeof(data), 0, reinterpret_cast<sockaddr*>(&from), &size)) > 0; ++k) {  // guest -> host
            Door* door = nullptr; for (auto& d : doors) if (d.guest.sin_port == from.sin_port) door = &d;
            if (!door) { SOCKET s = INVALID_SOCKET; while (s == INVALID_SOCKET) s = Bind("127.0.0.2", static_cast<uint16_t>(1024 + (std::rand() * 32768u + std::rand()) % 64512)); doors.push_back({s, from, false}); door = &doors.back(); }
            sockaddr_in host{}; host.sin_family = AF_INET; host.sin_addr.s_addr = htonl(INADDR_LOOPBACK); host.sin_port = htons(hostPort); if (door->open) sendto(door->s, data, n, 0, reinterpret_cast<sockaddr*>(&host), sizeof(host));
        }
        for (auto& d : doors) while ((n = recvfrom(d.s, data, sizeof(data), 0, reinterpret_cast<sockaddr*>(&from), &size)) > 0) { d.open = true; sendto(house, data, n, 0, reinterpret_cast<sockaddr*>(&d.guest), sizeof(d.guest)); }  // host -> guest
    }
};
template <typename F> bool Until(std::chrono::milliseconds limit, NetHost* host, NetClient* client, F done) {
    const auto end = Clock::now() + limit;
    while (Clock::now() < end) { if (host) host->Poll(); if (client) client->Poll(); if (done()) return true; std::this_thread::sleep_for(3ms); }
    return false;
}
void Meet(const RendezvousServices& services, const std::string& label) {
    NetHost host; host.SetHostName("Anfitrion"); if (!host.Start(0)) { Check(false, "abrir"); return; }
    host.OpenRoom(services); const auto t = Clock::now();
    Check(Until(15s, &host, nullptr, [&] { return host.Room().Announced(); }), label + ": sala publicada con codigo " + host.RoomCode());
    std::cout << "       en " << std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - t).count() << " ms, direccion publica " << (host.Room().PublicKnown() ? "conocida" : "NO") << ", router " << (host.Room().StrictRouter() ? "estricto" : "normal") << std::endl;
    // The host must react to the notice itself, not to packets of the guest: at
    // home its firewall drops them until it has sent something first.
    { ENetAddress any{}; any.host = ENET_HOST_ANY; ENetHost* mute = enet_host_create(&any, 1, 1, 0, 0); Rendezvous note; note.Begin(mute, host.RoomCode(), false, {}, services);
      Check(Until(6s, &host, nullptr, [&] { note.Poll(); return host.Room().PeerKnown(); }), label + ": el anfitrion lee el aviso del invitado"); note.End(); enet_host_destroy(mute); }
    std::string code; std::string typed = host.RoomCode(); for (char& c : typed) c = static_cast<char>(std::tolower(c)); Rendezvous::ParseCode(typed, code);
    const auto j = Clock::now(); NetClient client; Check(client.BeginRoom(code, services), "empezar a entrar"); Check(Clock::now() - j < 100ms, "no congela la ventana");
    Check(Until(25s, &host, &client, [&] { return client.HasLobbyInfo(); }), label + ": entra con el codigo " + client.GetLastError());
    std::cout << "       en " << std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - j).count() << " ms" << std::endl;
    client.SendJoinInfo("Invitada", 3);
    Check(Until(5s, &host, &client, [&] { return !host.GetPlayers().empty() && host.GetPlayers()[0].name == "Invitada"; }), "nombre recibido");
    Until(2s, &host, &client, [] { return false; }); Check(client.IsConnected() && host.GetPlayers().size() == 1, "la conexion se mantiene");
}
}
int main(int argc, char** argv) {
    WSADATA data; WSAStartup(MAKEWORD(2, 2), &data);
    const std::string mode = argc > 1 ? argv[1] : "";
    RendezvousServices chosen;  // last argument: which roads may be used
    const std::string road = argc > 3 ? argv[argc - 1] : ""; if (road == "sin-vpn" || road == "solo-internet") { chosen.useVpn = false; chosen.useLan = road == "sin-vpn"; --argc; }
    if (mode == "--real") { Meet({}, "servicios reales"); return failures != 0; }
    if (mode == "--host" && argc > 2) {
        NetHost host; host.SetHostName("PruebaHost"); if (!host.Start(argc > 3 ? static_cast<uint16_t>(std::atoi(argv[3])) : 0)) return 1; host.OpenRoom(chosen); bool told = false, seen = false;
        Until(std::chrono::seconds(std::atoi(argv[2])), &host, nullptr, [&] { if (!told && host.Room().Announced()) { told = true; std::cout << "CODIGO " << host.RoomCode() << " router " << (host.Room().StrictRouter() ? "estricto" : "normal") << std::endl; } if (!seen && !host.GetPlayers().empty()) { seen = true; std::cout << "ENTRO " << host.GetPlayers()[0].name << " ping " << host.GetRtt(1) << std::endl; } return false; });
        std::cout << (seen ? "OK" : "NADIE ENTRO") << std::endl; return !seen;
    }
    if (mode == "--join" && argc > 2) {
        std::string code; if (!Rendezvous::ParseCode(argv[2], code)) return 2; NetClient client; client.BeginRoom(code, chosen); const auto t = Clock::now();
        const bool ok = Until(35s, nullptr, &client, [&] { return client.HasLobbyInfo() || client.GetState() == ClientState::Disconnected; }) && client.HasLobbyInfo();
        std::cout << (ok ? "OK: dentro de la sala en " : "ERROR: ") << (ok ? std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - t).count()) + " ms" : client.GetLastError()) << std::endl;
        if (ok) { client.SendJoinInfo("PruebaRemota", 3); Until(5s, nullptr, &client, [] { return false; }); std::cout << "PING " << client.GetRtt() << " ms, conectado " << client.IsConnected() << ", ruta " << client.Route() << std::endl; }
        return !ok;
    }
    PhoneCrypto();
    std::string code;
    Check(Rendezvous::ParseCode("k7qm 3xta", code) && code == "K7QM-3XTA", "codigo en minusculas y con espacio");
    for (const char* bad : {"", "K7QM", "K7QM-3XT0", "192.168.1.5", "K7QM-3XTAA", "sala.net"}) Check(!Rendezvous::ParseCode(bad, code), std::string("no es codigo: ") + bad);
    std::map<std::string, int> seen; for (int i = 0; i < 2000; ++i) ++seen[Rendezvous::NewCode()]; Check(seen.size() == 2000, "codigos distintos");
    FakeMailbox mail; FakeStun one(0), two(0), odd(1);
    RendezvousServices local; local.mailbox = "http://127.0.0.1:" + std::to_string(mail.port); local.stun = {{"127.0.0.1", one.port}, {"127.0.0.1", two.port}};
    Meet(local, "red normal"); std::cout << "       mensajes en el buzon: " << mail.posts << std::endl;
    RendezvousServices strict = local; strict.stun[1].second = odd.port; Meet(strict, "router estricto");
    {   // A phone on mobile data joining a PC at home.
        FakeOperator net; FakeStun h1(0), h2(0), g1(0), g2(0); auto ip = [](const char* text) { in_addr a{}; inet_pton(AF_INET, text, &a); return a.s_addr; };
        for (FakeStun* s : {&h1, &h2}) { s->fixedHost = ip("127.0.0.3"); s->fixedPort = net.housePort; }
        g1.fixedHost = g2.fixedHost = ip("127.0.0.2"); g1.fixedPort = 20011; g2.fixedPort = 41277;
        RendezvousServices home = local, mobile = local; home.useLan = home.useVpn = mobile.useLan = mobile.useVpn = false; home.stun = {{"127.0.0.1", h1.port}, {"127.0.0.1", h2.port}}; mobile.stun = {{"127.0.0.1", g1.port}, {"127.0.0.1", g2.port}};
        NetHost host; host.SetHostName("Casa"); host.Start(0); net.hostPort = host.GetPort(); host.OpenRoom(home); Until(10s, &host, nullptr, [&] { return host.Room().Announced(); });
        const auto t = Clock::now(); NetClient phone; phone.BeginRoom(host.RoomCode(), mobile);
        const bool inside = Until(32s, &host, &phone, [&] { return phone.HasLobbyInfo() || phone.GetState() == ClientState::Disconnected; }) && phone.HasLobbyInfo();
        Check(inside, "datos moviles: el celular entra a la PC de casa " + phone.GetLastError());
        std::cout << "       en " << std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - t).count() << " ms, puertas " << net.doors.size() << std::endl;
        Until(3s, &host, &phone, [] { return false; }); Check(phone.IsConnected(), "datos moviles: la conexion se mantiene");
    }
    if (argc > 1 && mode == "datos") return failures != 0;
    RendezvousServices noStun = local; noStun.stun.clear(); Meet(noStun, "sin STUN, misma casa");
    { NetClient lost; lost.BeginRoom("AAAA-AAAA", local); Check(Until(35s, nullptr, &lost, [&] { return lost.GetState() == ClientState::Disconnected; }), "codigo equivocado avisa: " ); std::cout << "       " << lost.GetLastError() << std::endl; }
    { NetClient gone; gone.BeginRoom("AAAA-AAAB", local); Until(300ms, nullptr, &gone, [] { return false; }); const auto t = Clock::now(); gone.Disconnect(false); Check(Clock::now() - t < 100ms, "cancelar es inmediato"); }
    std::cout << (failures ? "FALLO" : "OK") << std::endl; return failures != 0;
}
