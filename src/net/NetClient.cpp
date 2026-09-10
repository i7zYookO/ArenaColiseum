// NetClient.cpp - ENet client implementation
#include "net/NetClient.h"
#include "net/NetRuntime.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <thread>
#include <utility>

namespace ac::net {
namespace {

// Allow initial UDP retransmissions over Internet tunnels; Poll stays nonblocking.
constexpr auto kConnectTimeout = std::chrono::milliseconds(15000);
constexpr auto kLobbyTimeout = std::chrono::milliseconds(10000);
constexpr auto kDisconnectTimeout = std::chrono::milliseconds(750);
constexpr int kMaxEventsPerPoll = 256;

template <typename T>
bool DecodePacket(const ENetPacket* packet, PacketType expected, T& decoded) {
    if (!packet || packet->dataLength != sizeof(T)) return false;
    std::memcpy(&decoded, packet->data, sizeof(T));
    return decoded.header.type == expected;
}

template <size_t N>
void CopyWireString(char (&dest)[N], const std::string& source) {
    static_assert(N > 0, "Wire strings need room for a terminator");
    std::memset(dest, 0, N);
    std::strncpy(dest, source.c_str(), N - 1);
}

std::string SanitizeWireString(char* text, size_t capacity) {
    if (!text || capacity == 0) return {};
    text[capacity - 1] = '\0';
    std::string clean;
    clean.reserve(capacity - 1);
    for (size_t i = 0; i + 1 < capacity && text[i] != '\0'; ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c >= 32 && c != 127) clean.push_back(static_cast<char>(c));
    }
    return clean;
}

}  // namespace

NetClient::~NetClient() {
    Disconnect(false);
}

void NetClient::DestroyTransport() {
    if (server_ && client_) enet_peer_reset(server_);
    server_ = nullptr;
    if (client_) {
        enet_host_destroy(client_);
        client_ = nullptr;
    }
    if (initialized_) {
        detail::ReleaseENet();
        initialized_ = false;
    }
}

bool NetClient::BeginConnect(const std::string& hostIP, uint16_t port) {
    if (client_ || initialized_) Disconnect(false);

    lastError_.clear();
    lobbyInfo_ = {};
    lastSnapshot_ = {};
    gameStartInfo_ = {};
    gameStarted_ = false;
    lobbyReceived_ = false;
    snapshotReceived_ = false;
    pendingChats_.clear();

    if (hostIP.empty()) {
        lastError_ = "Escribe la IPv4 del host";
        return false;
    }
    if (!detail::AcquireENet()) {
        lastError_ = "No se pudo inicializar ENet";
        return false;
    }
    initialized_ = true;

    client_ = enet_host_create(nullptr, 1, NUM_CHANNELS, 0, 0);
    if (!client_) {
        lastError_ = "No se pudo crear el socket del cliente";
        DestroyTransport();
        return false;
    }

    ENetAddress address{};
    // The LAN screen intentionally accepts a numeric IPv4. This parser does
    // not perform DNS and therefore cannot stall the render thread.
    if (enet_address_set_host_ip(&address, hostIP.c_str()) != 0) {
        lastError_ = "IPv4 invalida: " + hostIP;
        DestroyTransport();
        return false;
    }
    address.port = port;

    server_ = enet_host_connect(client_, &address, NUM_CHANNELS, PROTOCOL_VERSION);
    if (!server_) {
        lastError_ = "No se pudo iniciar la conexion con " + hostIP;
        DestroyTransport();
        return false;
    }

    targetPort_ = port;
    connectDeadline_ = std::chrono::steady_clock::now() + kConnectTimeout;
    state_ = ClientState::Connecting;
    return true;
}

bool NetClient::Connect(const std::string& hostIP, uint16_t port) {
    if (!BeginConnect(hostIP, port)) return false;
    while (state_ == ClientState::Connecting ||
           state_ == ClientState::AwaitingLobby) {
        Poll();
        if (state_ == ClientState::Connecting ||
            state_ == ClientState::AwaitingLobby)
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return IsConnected();
}

void NetClient::Disconnect(bool waitForAcknowledgement) {
    // A half-open peer has nothing useful to acknowledge. Resetting it avoids
    // a second visible pause when the player cancels a connection attempt.
    if (server_ && client_ && state_ != ClientState::Connecting &&
        waitForAcknowledgement) {
        ENetPeer* disconnectingPeer = server_;
        enet_peer_disconnect(disconnectingPeer, 0);
        const auto deadline = std::chrono::steady_clock::now() + kDisconnectTimeout;
        bool acknowledged = false;
        ENetEvent event{};
        while (std::chrono::steady_clock::now() < deadline) {
            const int result = enet_host_service(client_, &event, 25);
            if (result < 0) break;
            if (result == 0) continue;
            if (event.type == ENET_EVENT_TYPE_RECEIVE) {
                enet_packet_destroy(event.packet);
            } else if (event.type == ENET_EVENT_TYPE_DISCONNECT &&
                       event.peer == disconnectingPeer) {
                acknowledged = true;
                break;
            }
        }
        if (!acknowledged) enet_peer_reset(disconnectingPeer);
        server_ = nullptr;
    } else if (server_ && client_ && state_ != ClientState::Connecting) {
        // Queue and flush the polite disconnect packet, but do not wait for an
        // acknowledgement on the render thread.
        enet_peer_disconnect(server_, 0);
        enet_host_flush(client_);
        server_ = nullptr;
    }
    DestroyTransport();
    state_ = ClientState::Disconnected;
    gameStarted_ = false;
    lobbyReceived_ = false;
    snapshotReceived_ = false;
    pendingChats_.clear();
    targetPort_ = DEFAULT_PORT;
}

void NetClient::Poll() {
    if (!client_) return;
    ENetEvent event{};
    int serviceResult = 0;
    int processedEvents = 0;
    while (processedEvents < kMaxEventsPerPoll &&
           (serviceResult = enet_host_service(client_, &event, 0)) > 0) {
        ++processedEvents;
        switch (event.type) {
        case ENET_EVENT_TYPE_CONNECT:
            if (event.peer == server_ && state_ == ClientState::Connecting) {
                state_ = ClientState::AwaitingLobby;
                connectDeadline_ = std::chrono::steady_clock::now() + kLobbyTimeout;
                lastError_.clear();
            }
            break;
        case ENET_EVENT_TYPE_DISCONNECT:
            if (event.peer == server_) {
                const bool wasConnecting = state_ == ClientState::Connecting ||
                                           state_ == ClientState::AwaitingLobby;
                state_ = ClientState::Disconnected;
                server_ = nullptr;
                lastError_ = event.data == PROTOCOL_VERSION ? "Version incompatible: actualiza el juego" : wasConnecting ? "El host rechazo la conexion"
                                           : "Se perdio la conexion con el host";
            }
            break;
        case ENET_EVENT_TYPE_RECEIVE: {
            PacketHeader header{};
            if (event.packet && event.packet->dataLength >= sizeof(header)) {
                std::memcpy(&header, event.packet->data, sizeof(header));
                if (header.type == PacketType::LobbyUpdate) {
                    NetLobbyUpdate update{};
                    if (DecodePacket(event.packet, PacketType::LobbyUpdate, update)) {
                        update.playerCount = std::min<uint8_t>(update.playerCount, MAX_PLAYERS);
                        update.activePlayerMask &= static_cast<uint8_t>((1u << MAX_PLAYERS) - 1u);
                        update.yourSlot = std::min<uint8_t>(update.yourSlot, MAX_PLAYERS - 1);
                        for (int i = 0; i < MAX_PLAYERS; ++i)
                            update.names[i][sizeof(update.names[i]) - 1] = '\0';
                        lobbyInfo_ = update;
                        lobbyReceived_ = true;
                        state_ = gameStarted_ ? ClientState::Playing
                                             : ClientState::InLobby;
                    }
                } else if (header.type == PacketType::GameStart) {
                    NetGameStart gameStart{};
                    if (DecodePacket(event.packet, PacketType::GameStart, gameStart)) {
                        gameStartInfo_ = gameStart;
                        gameStarted_ = true;
                        // Do not finish the join until the host has also sent
                        // a valid LobbyUpdate. This keeps incompatible hosts
                        // under the lobby/protocol timeout.
                        if (lobbyReceived_) state_ = ClientState::Playing;
                    }
                } else if (header.type == PacketType::WorldSnapshot) {
                    NetWorldSnapshot snapshot{};
                    if (DecodePacket(event.packet, PacketType::WorldSnapshot, snapshot)) {
                        snapshot.playerCount = std::min<uint8_t>(snapshot.playerCount, MAX_PLAYERS);
                        snapshot.activePlayerMask &= static_cast<uint8_t>((1u << MAX_PLAYERS) - 1u);
                        snapshot.botCount = std::min<uint8_t>(snapshot.botCount, MAX_NET_BOTS);
                        snapshot.projectileCount = std::min<uint8_t>(snapshot.projectileCount, MAX_NET_PROJECTILES);
                        snapshot.grenadeCount = std::min<uint8_t>(snapshot.grenadeCount, MAX_NET_GRENADES);
                        snapshot.explosionCount = std::min<uint8_t>(snapshot.explosionCount, MAX_NET_EXPLOSIONS);
                        snapshot.pickupCount = std::min<uint8_t>(snapshot.pickupCount, MAX_NET_PICKUPS);
                        lastSnapshot_ = snapshot;
                        snapshotReceived_ = true;
                    }
                } else if (header.type == PacketType::ChatMessage) {
                    NetChatMessage message{};
                    if (DecodePacket(event.packet, PacketType::ChatMessage, message)) {
                        std::string sender = SanitizeWireString(message.sender, sizeof(message.sender));
                        std::string text = SanitizeWireString(message.text, sizeof(message.text));
                        if (!text.empty()) pendingChats_.push_back({std::move(sender), std::move(text)});
                    }
                }
            }
            enet_packet_destroy(event.packet);
            break;
        }
        default:
            break;
        }
    }
    if (serviceResult < 0) {
        lastError_ = "Error al atender el socket del cliente";
        state_ = ClientState::Disconnected;
        DestroyTransport();
        return;
    }

    const auto now = std::chrono::steady_clock::now();
    if (state_ == ClientState::Connecting && now >= connectDeadline_) {
        lastError_ = "Sin respuesta UDP " + std::to_string(targetPort_) +
                     ": revisa IP, red y firewall";
        state_ = ClientState::Disconnected;
        DestroyTransport();
    } else if (state_ == ClientState::AwaitingLobby && now >= connectDeadline_) {
        lastError_ = "Host incompatible o sin lobby; usa la misma version";
        state_ = ClientState::Disconnected;
        DestroyTransport();
    }
}

void NetClient::SendInput(const NetPlayerInput& input) {
    if (!server_ || !client_ || !IsConnected()) return;
    NetPlayerInput safeInput = input;
    safeInput.header.type = PacketType::PlayerInput;
    if (!std::isfinite(safeInput.wishX)) safeInput.wishX = 0.0f;
    if (!std::isfinite(safeInput.aimX)) safeInput.aimX = 0.0f;
    if (!std::isfinite(safeInput.aimY)) safeInput.aimY = 0.0f;
    if (!std::isfinite(safeInput.posX)) safeInput.posX = 0.0f;
    if (!std::isfinite(safeInput.posY)) safeInput.posY = 0.0f;
    if (!std::isfinite(safeInput.velX)) safeInput.velX = 0.0f;
    if (!std::isfinite(safeInput.velY)) safeInput.velY = 0.0f;
    safeInput.wishX = std::clamp(safeInput.wishX, -1.0f, 1.0f);
    safeInput.aimX = std::clamp(safeInput.aimX, -100000.0f, 100000.0f);
    safeInput.aimY = std::clamp(safeInput.aimY, -100000.0f, 100000.0f);
    safeInput.posX = std::clamp(safeInput.posX, -100000.0f, 100000.0f);
    safeInput.posY = std::clamp(safeInput.posY, -100000.0f, 100000.0f);
    safeInput.velX = std::clamp(safeInput.velX, -2000.0f, 2000.0f);
    safeInput.velY = std::clamp(safeInput.velY, -2000.0f, 2000.0f);
    safeInput.jump = !!safeInput.jump;
    safeInput.shoot = !!safeInput.shoot;
    safeInput.shield = !!safeInput.shield;
    safeInput.dash = !!safeInput.dash;
    safeInput.weaponSlot = std::min<uint8_t>(safeInput.weaponSlot, 3);
    ENetPacket* packet = enet_packet_create(&safeInput, sizeof(safeInput), 0);
    if (!packet) return;
    if (enet_peer_send(server_, CHANNEL_UNRELIABLE, packet) < 0) {
        enet_packet_destroy(packet);
        lastError_ = "No se pudo enviar la entrada del jugador";
        return;
    }
    enet_host_flush(client_);
}

void NetClient::SendJoinInfo(const std::string& name, uint8_t colorIdx) {
    if (!server_ || !client_ || !IsConnected()) return;
    NetJoinInfo joinInfo{};
    CopyWireString(joinInfo.name, name.empty() ? std::string("Jugador") : name);
    joinInfo.colorIdx = static_cast<uint8_t>(colorIdx % 8);
    ENetPacket* packet = enet_packet_create(
        &joinInfo, sizeof(joinInfo), ENET_PACKET_FLAG_RELIABLE);
    if (!packet) return;
    if (enet_peer_send(server_, CHANNEL_RELIABLE, packet) < 0) {
        enet_packet_destroy(packet);
        lastError_ = "No se pudo enviar la identidad del jugador";
        return;
    }
    enet_host_flush(client_);
}

void NetClient::SendChatMessage(const std::string& text) {
    if (!server_ || !client_ || !IsConnected() || text.empty()) return;
    NetChatMessage message{};
    CopyWireString(message.text, text);
    ENetPacket* packet = enet_packet_create(
        &message, sizeof(message), ENET_PACKET_FLAG_RELIABLE);
    if (!packet) return;
    if (enet_peer_send(server_, CHANNEL_RELIABLE, packet) < 0) {
        enet_packet_destroy(packet);
        lastError_ = "No se pudo enviar el mensaje";
        return;
    }
    enet_host_flush(client_);
}

}  // namespace ac::net
