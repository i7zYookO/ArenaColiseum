#include "net/NetClient.h"
#include "net/NetHost.h"
#include <chrono>
#include <cstring>
#include <cstdlib>
#include <iostream>
#include <thread>

// Exercise real ENet packets through a transparent UDP forwarder whose public
// port differs from the host port. This models a tunnel, not the Playit service.
int main(int argc, char** argv) {
    using namespace std::chrono_literals;
    if (argc == 4 && std::strcmp(argv[1], "--probe") == 0) {
        char* end = nullptr;
        const long port = std::strtol(argv[3], &end, 10);
        if (!end || *end || port < 1 || port > 65535) return 2;
        ac::net::NetClient client;
        if (!client.BeginConnect(argv[2], static_cast<uint16_t>(port))) {
            std::cerr << client.GetLastError() << '\n'; return 1;
        }
        const auto deadline = std::chrono::steady_clock::now() + 30s;
        while (std::chrono::steady_clock::now() < deadline &&
               client.GetState() != ac::net::ClientState::Disconnected) {
            client.Poll();
            if (client.HasLobbyInfo()) {
                std::cout << "OK: lobby real recibido por UDP " << argv[2] << ':' << port << '\n';
                return 0;
            }
            std::this_thread::sleep_for(2ms);
        }
        std::cerr << "ERROR: " << client.GetLastError() << '\n'; return 1;
    }
    ac::net::NetHost host;
    if (!host.Start(0)) return 1;
    struct Socket {
        ENetSocket value = enet_socket_create(ENET_SOCKET_TYPE_DATAGRAM);
        ~Socket() { if (value != ENET_SOCKET_NULL) enet_socket_destroy(value); }
    } relay;
    ENetAddress front{}, backend{}, remote{};
    enet_address_set_host_ip(&front, "127.0.0.1");
    if (relay.value == ENET_SOCKET_NULL || enet_socket_bind(relay.value, &front) != 0 ||
        enet_socket_get_address(relay.value, &front) != 0 ||
        enet_socket_set_option(relay.value, ENET_SOCKOPT_NONBLOCK, 1) != 0) return 1;
    backend.host = front.host; backend.port = host.GetPort();
    ac::net::NetClient client;
    if (!client.BeginConnect("127.0.0.1", front.port)) return 1;
    bool identified = false;
    unsigned forwarded = 0;
    const auto deadline = std::chrono::steady_clock::now() + 8s;
    while (std::chrono::steady_clock::now() < deadline) {
        char bytes[65536]; ENetBuffer buffer{}; buffer.data = bytes; ENetAddress from{};
        for (int i = 0; i < 128; ++i) {
            buffer.dataLength = sizeof(bytes);
            int count = enet_socket_receive(relay.value, &from, &buffer, 1);
            if (count <= 0) break;
            ENetAddress destination{};
            if (from.host == backend.host && from.port == backend.port) {
                if (!remote.port) return 1;
                destination = remote;
            } else { remote = from; destination = backend; }
            buffer.dataLength = count;
            if (enet_socket_send(relay.value, &destination, &buffer, 1) < 0) return 1;
            ++forwarded;
        }
        host.Poll(); client.Poll();
        if (client.HasLobbyInfo() && !identified) {
            client.SendJoinInfo("TunnelClient", 1); identified = true;
        }
        if (!host.GetPlayers().empty() && host.GetPlayers()[0].name == "TunnelClient") {
            ac::net::NetWorldSnapshot snapshot{};
            snapshot.playerCount = 2; snapshot.activePlayerMask = 3;
            snapshot.players[0].hp = 73;
            host.BroadcastWorldSnapshot(snapshot);
        }
        if (client.HasSnapshot() && client.GetLastSnapshot().players[0].hp == 73 && forwarded > 0) {
            std::cout << "OK: lobby, identidad y snapshot via UDP " << front.port << " -> " << backend.port << '\n';
            return 0;
        }
        std::this_thread::sleep_for(2ms);
    }
    std::cerr << "Fallo UDP relay: " << client.GetLastError() << '\n'; return 1;
}
