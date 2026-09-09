#include "net/NetClient.h"
#include "net/NetHost.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <functional>
#include <iostream>
#include <thread>

namespace {

using namespace std::chrono_literals;

struct SharedState {
    std::atomic<int> port{0};
    std::atomic<bool> ready{false};
    std::atomic<bool> stop{false};
    std::atomic<bool> hostFailed{false};
    std::atomic<bool> joinSeen{false};
    std::atomic<bool> inputSeen{false};
};

bool AlmostEqual(float a, float b) {
    return std::fabs(a - b) < 0.0001f;
}

template <typename Predicate, typename Tick>
bool WaitUntil(std::chrono::milliseconds timeout, Predicate predicate, Tick tick) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (std::chrono::steady_clock::now() < deadline) {
        tick();
        if (predicate()) return true;
        std::this_thread::sleep_for(2ms);
    }
    tick();
    return predicate();
}

void RunHost(SharedState& shared) {
    ac::net::NetHost host;
    host.SetHostName("LoopbackHost");
    host.SetHostColor(2);

    // Try a short deterministic range so a developer can run the test even if
    // another local service happens to own one of the ports.
    for (uint16_t port = 41777; port < 41800; ++port) {
        if (host.Start(port)) {
            shared.port.store(host.GetPort());
            break;
        }
    }
    if (shared.port.load() == 0) {
        shared.hostFailed.store(true);
        shared.ready.store(true);
        return;
    }
    shared.ready.store(true);

    bool gameStartSent = false;
    auto lastSnapshot = std::chrono::steady_clock::time_point{};
    const auto hardDeadline = std::chrono::steady_clock::now() + 10s;
    while (!shared.stop.load() && std::chrono::steady_clock::now() < hardDeadline) {
        host.Poll();
        const auto& players = host.GetPlayers();
        if (!players.empty() && players[0].name == "LoopbackClient" &&
            players[0].colorIdx == 5) {
            shared.joinSeen.store(true);
            if (!gameStartSent) {
                host.BroadcastGameStart(2, 1);
                gameStartSent = true;
            }

            const auto& input = players[0].lastInput;
            if (AlmostEqual(input.wishX, 0.625f) && input.jump && input.shoot &&
                !input.shield && input.dash && AlmostEqual(input.aimX, 123.5f) &&
                AlmostEqual(input.aimY, -44.25f) && input.weaponSlot == 2 &&
                input.sequence == 42 && AlmostEqual(input.posX, 88.0f) &&
                AlmostEqual(input.posY, 52.0f) && AlmostEqual(input.velX, 16.0f) &&
                AlmostEqual(input.velY, -9.0f)) {
                shared.inputSeen.store(true);
            }
        }

        // Repeat an unreliable snapshot briefly after receiving input. That
        // mirrors the real game's periodic snapshot stream and avoids making
        // the smoke test depend on one UDP datagram.
        const auto now = std::chrono::steady_clock::now();
        if (shared.inputSeen.load() && now - lastSnapshot >= 10ms) {
            ac::net::NetWorldSnapshot snapshot{};
            snapshot.playerCount = 2;
            snapshot.activePlayerMask = 0b0011;
            snapshot.players[0].posX = 321.25f;
            snapshot.players[0].posY = 45.5f;
            snapshot.players[0].velX = -12.0f;
            snapshot.players[0].velY = 8.0f;
            snapshot.players[0].hp = 73;
            snapshot.players[0].alive = true;
            snapshot.players[0].shieldActive = true;
            snapshot.players[0].shieldHp = 37; snapshot.players[0].shieldCooldown = 0;
            snapshot.players[1].shieldHp = 0; snapshot.players[1].shieldCooldown = 21.5f;
            snapshot.players[0].weaponSlot = 3;
            snapshot.players[1].posX = 99.0f;
            snapshot.players[1].hp = 61;
            snapshot.players[1].alive = true;
            snapshot.botCount = 1;
            snapshot.bots[0].posX = 222.0f;
            snapshot.bots[0].hp = 45;
            snapshot.bots[0].alive = true;
            snapshot.projectileCount = 1;
            snapshot.projectiles[0].posX = 77.0f;
            snapshot.projectiles[0].velY = -30.0f;
            snapshot.projectiles[0].life = 1.25f;
            snapshot.projectiles[0].fromPlayer = true;
            host.BroadcastWorldSnapshot(snapshot);
            lastSnapshot = now;
        }
        std::this_thread::sleep_for(1ms);
    }

    if (!shared.stop.load()) shared.hostFailed.store(true);
    host.Stop();
}

}  // namespace

int main() {
    SharedState shared;
    std::thread hostThread(RunHost, std::ref(shared));

    int exitCode = 0;
    std::string failure;
    ac::net::NetClient client;

    do {
        // Starting and cancelling a pending connection must stay suitable for
        // the render thread, even when no host is available on that port.
        ac::net::NetClient pendingClient;
        const auto pendingStarted = std::chrono::steady_clock::now();
        if (!pendingClient.BeginConnect("127.0.0.1", 41999)) {
            failure = "no se pudo iniciar la prueba de cancelacion";
            exitCode = 1;
            break;
        }
        if (pendingClient.GetState() != ac::net::ClientState::Connecting) {
            failure = "BeginConnect no dejo el cliente en Connecting";
            exitCode = 1;
            break;
        }
        pendingClient.Disconnect(false);
        const auto pendingElapsed = std::chrono::steady_clock::now() - pendingStarted;
        if (pendingElapsed > 250ms ||
            pendingClient.GetState() != ac::net::ClientState::Disconnected) {
            failure = "cancelar una conexion pendiente bloqueo el hilo llamador";
            exitCode = 1;
            break;
        }

        if (!WaitUntil(2s, [&] { return shared.ready.load(); }, [] {})) {
            failure = "el host no termino de iniciar";
            exitCode = 1;
            break;
        }
        if (shared.hostFailed.load()) {
            failure = "no se pudo abrir ningun puerto de prueba";
            exitCode = 1;
            break;
        }

        std::cout << "[1/5] Host escuchando en 127.0.0.1:" << shared.port.load() << '\n';
        const auto beginStarted = std::chrono::steady_clock::now();
        if (!client.BeginConnect("127.0.0.1", static_cast<uint16_t>(shared.port.load()))) {
            failure = "conexion: " + client.GetLastError();
            exitCode = 1;
            break;
        }
        const auto beginElapsed = std::chrono::steady_clock::now() - beginStarted;
        if (beginElapsed > 250ms) {
            failure = "BeginConnect bloqueo el hilo llamador";
            exitCode = 1;
            break;
        }
        if (client.GetState() != ac::net::ClientState::Connecting) {
            failure = "BeginConnect no dejo el cliente real en Connecting";
            exitCode = 1;
            break;
        }
        if (!WaitUntil(3s, [&] {
                return client.GetState() == ac::net::ClientState::InLobby;
            }, [&] { client.Poll(); })) {
            failure = "handshake/lobby asincrono: " + client.GetLastError();
            exitCode = 1;
            break;
        }
        std::cout << "[2/5] Cliente conectado y lobby inicial recibido\n";
        client.SendJoinInfo("LoopbackClient", 5);

        const bool lobbyOk = WaitUntil(3s, [&] {
            if (!client.HasLobbyInfo()) return false;
            const auto& lobby = client.GetLobbyInfo();
            return lobby.playerCount == 2 && lobby.yourSlot == 1 &&
                   lobby.activePlayerMask == 0b0011 &&
                   std::strcmp(lobby.names[0], "LoopbackHost") == 0 &&
                   std::strcmp(lobby.names[1], "LoopbackClient") == 0 &&
                   lobby.colors[1] == 5 && shared.joinSeen.load();
        }, [&] { client.Poll(); });
        if (!lobbyOk) {
            failure = "JoinInfo/LobbyUpdate no completaron";
            exitCode = 1;
            break;
        }
        std::cout << "[3/5] JoinInfo y LobbyUpdate verificados\n";

        if (!WaitUntil(3s, [&] {
                return client.HasGameStarted() &&
                       client.GetState() == ac::net::ClientState::Playing &&
                       client.GetGameStartInfo().mapIndex == 2 &&
                       client.GetGameStartInfo().difficulty == 1;
            }, [&] { client.Poll(); })) {
            failure = "GameStart no llego al cliente";
            exitCode = 1;
            break;
        }
        std::cout << "[4/5] GameStart verificado\n";

        ac::net::NetPlayerInput input{};
        input.wishX = 0.625f;
        input.jump = true;
        input.shoot = true;
        input.shield = false;
        input.dash = true;
        input.aimX = 123.5f;
        input.aimY = -44.25f;
        input.weaponSlot = 2;
        input.sequence = 42;
        input.posX = 88.0f;
        input.posY = 52.0f;
        input.velX = 16.0f;
        input.velY = -9.0f;

        const bool snapshotOk = WaitUntil(3s, [&] {
            if (!shared.inputSeen.load() || !client.HasSnapshot()) return false;
            const auto& snapshot = client.GetLastSnapshot();
            return snapshot.playerCount == 2 &&
                   snapshot.activePlayerMask == 0b0011 &&
                   AlmostEqual(snapshot.players[0].posX, 321.25f) &&
                   AlmostEqual(snapshot.players[0].posY, 45.5f) &&
                   snapshot.players[0].hp == 73 && snapshot.players[0].alive &&
                   snapshot.players[0].shieldActive &&
                   AlmostEqual(snapshot.players[0].shieldHp,37) && AlmostEqual(snapshot.players[1].shieldCooldown,21.5f) &&
                   snapshot.players[0].weaponSlot == 3 &&
                   AlmostEqual(snapshot.players[1].posX, 99.0f) &&
                   snapshot.players[1].hp == 61 &&
                   snapshot.botCount == 1 &&
                   AlmostEqual(snapshot.bots[0].posX, 222.0f) &&
                   snapshot.bots[0].hp == 45 && snapshot.bots[0].alive &&
                   snapshot.projectileCount == 1 &&
                   AlmostEqual(snapshot.projectiles[0].posX, 77.0f) &&
                   AlmostEqual(snapshot.projectiles[0].velY, -30.0f) &&
                   AlmostEqual(snapshot.projectiles[0].life, 1.25f) &&
                   snapshot.projectiles[0].fromPlayer;
        }, [&] {
            client.SendInput(input);
            client.Poll();
        });
        if (!snapshotOk) {
            failure = "PlayerInput/WorldSnapshot no completaron";
            exitCode = 1;
            break;
        }
        std::cout << "[5/5] PlayerInput y WorldSnapshot verificados\n";
    } while (false);

    client.Disconnect();
    shared.stop.store(true);
    hostThread.join();

    if (exitCode != 0) {
        std::cerr << "FALLO: " << failure << '\n';
        return exitCode;
    }
    if (shared.hostFailed.load()) {
        std::cerr << "FALLO: el hilo host excedio su tiempo limite\n";
        return 1;
    }
    std::cout << "OK: recorrido LAN loopback completo\n";
    return 0;
}
