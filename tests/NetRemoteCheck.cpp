// Two-PC network check using the game's real ENet host and client.
//   Host PC:   ArenaNetRemoteCheck --serve PORT SECONDS
//   Other PC:  ArenaNetRemoteCheck --play IPv4 PORT SECONDS
// It joins the lobby, identifies itself, starts a match, streams input and world
// and world snapshots (20 Hz) like a real match, exchanges chat and reports loss and round-trip time.
#include "net/NetClient.h"
#include "net/NetHost.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

namespace {
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

bool ParseNumber(const char* text, long low, long high, long& value) {
    char* end = nullptr;
    value = std::strtol(text, &end, 10);
    return end && end != text && *end == '\0' && value >= low && value <= high;
}

int Serve(uint16_t port, int seconds) {
    ac::net::NetHost host;
    host.SetHostName("PruebaHost");
    if (!host.Start(port)) {
        std::cerr << "ERROR: " << host.GetLastError() << '\n';
        return 1;
    }
    std::cout << "ESCUCHANDO UDP " << host.GetPort() << " casa=" << host.GetLocalIP()
              << " tailscale=" << host.GetTailscaleIP() << std::endl;

    const auto end = Clock::now() + std::chrono::seconds(seconds);
    auto nextTick = Clock::now();
    uint32_t tick = 0;
    size_t peers = 0;
    bool started = false, served = false;
    while (Clock::now() < end) {
        host.Poll();
        for (const auto& chat : host.GetPendingChats()) {
            std::cout << "CHAT " << chat.sender << ": " << chat.text << std::endl;
            host.BroadcastChat("PruebaHost", "recibido");
        }
        host.ClearPendingChats();
        const auto& players = host.GetPlayers();
        if (players.size() != peers) {
            peers = players.size();
            std::cout << "JUGADORES " << host.GetPlayerCount() << std::endl;
            if (peers == 0) started = false;
        }
        if (peers > 0 && !started && players[0].name == "PruebaRemota") {
            host.BroadcastGameStart(0, 1);
            started = served = true;
            std::cout << "PARTIDA INICIADA" << std::endl;
        }
        if (started && Clock::now() >= nextTick) {
            nextTick = Clock::now() + 50ms;
            ac::net::NetWorldSnapshot snapshot{};
            snapshot.serverTick = ++tick;
            snapshot.playerCount = static_cast<uint8_t>(host.GetPlayerCount());
            snapshot.activePlayerMask = 3;
            snapshot.players[0].alive = snapshot.players[1].alive = 1;
            // Echo the newest input so the client can measure the round trip.
            if (players[0].hasInput) {
                snapshot.players[1].posX = players[0].lastInput.posX;
                snapshot.players[1].hp = static_cast<int32_t>(players[0].lastInput.sequence);
            }
            host.BroadcastWorldSnapshot(snapshot);
        }
        std::this_thread::sleep_for(1ms);
    }
    std::cout << (served ? "OK: se atendio una partida remota" : "SIN JUGADORES") << std::endl;
    return served ? 0 : 1;
}

int Play(const std::string& ip, uint16_t port, int seconds) {
    ac::net::NetClient client;
    if (!client.BeginConnect(ip, port)) {
        std::cerr << "ERROR: " << client.GetLastError() << '\n';
        return 1;
    }
    const auto connectStart = Clock::now();
    while (!client.HasLobbyInfo()) {
        client.Poll();
        if (client.GetState() == ac::net::ClientState::Disconnected) {
            std::cerr << "ERROR: " << client.GetLastError() << '\n';
            return 1;
        }
        std::this_thread::sleep_for(1ms);
    }
    std::cout << "LOBBY en " << std::chrono::duration_cast<std::chrono::milliseconds>(
                     Clock::now() - connectStart).count() << " ms" << std::endl;
    client.SendJoinInfo("PruebaRemota", 1);
    client.SendChatMessage("hola");

    const auto end = Clock::now() + std::chrono::seconds(seconds);
    auto nextInput = Clock::now();
    auto lastSnapshot = Clock::now();
    std::vector<Clock::time_point> sentAt(1, Clock::now());
    std::vector<double> roundTrips;
    uint32_t firstTick = 0, lastTick = 0, received = 0, lastEcho = 0;
    double longestGapMs = 0;
    bool chatReply = false, echoMatches = true;
    while (Clock::now() < end) {
        client.Poll();
        const auto now = Clock::now();
        if (!client.IsConnected()) {
            std::cerr << "ERROR: " << client.GetLastError() << '\n';
            return 1;
        }
        if (now >= nextInput) {
            nextInput = now + 16ms;
            ac::net::NetPlayerInput input{};
            input.sequence = static_cast<uint32_t>(sentAt.size());
            input.posX = static_cast<float>(input.sequence % 1000);
            sentAt.push_back(now);
            client.SendInput(input);
        }
        for (const auto& chat : client.GetPendingChats())
            if (chat.text == "recibido") chatReply = true;
        client.ClearPendingChats();
        if (client.HasSnapshot()) {
            const auto& snapshot = client.GetLastSnapshot();
            if (snapshot.serverTick != lastTick) {
                if (received == 0) firstTick = snapshot.serverTick;
                else longestGapMs = std::max(longestGapMs,
                    std::chrono::duration<double, std::milli>(now - lastSnapshot).count());
                lastSnapshot = now;
                lastTick = snapshot.serverTick;
                ++received;
                const uint32_t echo = static_cast<uint32_t>(snapshot.players[1].hp);
                if (echo > lastEcho && echo < sentAt.size()) {
                    lastEcho = echo;
                    echoMatches = echoMatches &&
                        snapshot.players[1].posX == static_cast<float>(echo % 1000);
                    roundTrips.push_back(std::chrono::duration<double, std::milli>(
                        now - sentAt[echo]).count());
                }
            }
        }
        std::this_thread::sleep_for(1ms);
    }
    if (received == 0 || roundTrips.empty()) {
        std::cerr << "ERROR: hubo lobby pero no llegaron datos de partida\n";
        return 1;
    }
    std::sort(roundTrips.begin(), roundTrips.end());
    const uint32_t expected = lastTick - firstTick + 1;
    // Two snapshots handled by one Poll() count as skipped, so this is an upper bound.
    std::cout << "SNAPSHOTS " << received << '/' << expected << " (no vistos "
              << 100.0 * (expected - received) / expected << "%)\n"
              << "IDA Y VUELTA ms: mediana " << roundTrips[roundTrips.size() / 2]
              << ", p95 " << roundTrips[roundTrips.size() * 95 / 100]
              << ", max " << roundTrips.back() << '\n'
              << "MAYOR PAUSA ms: " << longestGapMs << '\n'
              << "PARTIDA " << (client.HasGameStarted() ? "si" : "no")
              << ", CHAT " << (chatReply ? "si" : "no")
              << ", DATOS CORRECTOS " << (echoMatches ? "si" : "no") << std::endl;
    const bool ok = client.HasGameStarted() && chatReply && echoMatches;
    client.Disconnect();
    std::cout << (ok ? "OK" : "FALLO") << std::endl;
    return ok ? 0 : 1;
}
}  // namespace

int main(int argc, char** argv) {
    long port = 0, seconds = 0;
    if (argc == 4 && std::strcmp(argv[1], "--serve") == 0 &&
        ParseNumber(argv[2], 1, 65535, port) && ParseNumber(argv[3], 1, 3600, seconds))
        return Serve(static_cast<uint16_t>(port), static_cast<int>(seconds));
    if (argc == 5 && std::strcmp(argv[1], "--play") == 0 &&
        ParseNumber(argv[3], 1, 65535, port) && ParseNumber(argv[4], 1, 3600, seconds))
        return Play(argv[2], static_cast<uint16_t>(port), static_cast<int>(seconds));
    std::cerr << "Uso: --serve PUERTO SEGUNDOS | --play IPv4 PUERTO SEGUNDOS\n";
    return 2;
}
