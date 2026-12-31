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
constexpr auto kRoomTimeout = std::chrono::milliseconds(30000);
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

std::string Why(uint32_t reason, bool connecting) {
    switch (reason) {
        case BYE_FULL: return "El servidor está lleno. Intenta en un momento";
        case BYE_MANY: return "Hay demasiadas conexiones desde tu red. Espera un minuto";
        case BYE_NO_ROOM: return "Ese código no existe o la sala ya se cerró. Pide uno nuevo";
        case BYE_KICKED: return "El servidor cerró tu conexión";
        case BYE_CLOSING: return "El servidor se está reiniciando. Vuelve en un minuto";
        case BYE_IDLE: return "La sala se cerró porque nadie jugaba";
        default: break;
    }
    if (reason > PROTOCOL_VERSION && reason < 1000) return "Tu juego es de una versión anterior. Vuelve al menú para actualizarlo";
    if (reason && reason < PROTOCOL_VERSION) return "La sala usa una versión anterior del juego. Pide que la actualicen";
    return connecting ? "No aceptaron la conexión" : "Se perdió la conexión con la sala";
}

}  // namespace

NetClient::~NetClient() {
    Disconnect(false);
}

void NetClient::DestroyTransport() {
    room_.End();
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

bool NetClient::Prepare() {
    if (client_ || initialized_) Disconnect(false);

    lastError_.clear();
    lobbyInfo_ = {};
    snapshots_.clear(); events_.clear(); starts_.clear();
    lobbyReceived_ = false;
    pendingChats_.clear();

    if (!detail::AcquireENet()) {
        lastError_ = "No se pudo inicializar ENet";
        return false;
    }
    initialized_ = true;
    return true;
}

bool NetClient::BeginConnect(const std::string& hostIP, uint16_t port) {
    if (hostIP.empty()) {
        lastError_ = "Escribe la dirección del anfitrión";
        return false;
    }
    if (!Prepare()) return false;

    hostName_ = hostIP;
    targetPort_ = port;
    connectDeadline_ = std::chrono::steady_clock::now() + kConnectTimeout;
    ENetAddress address{};
    if (enet_address_set_host_ip(&address, hostIP.c_str()) == 0) return StartHandshake(address.host);

    // Names (tunnels such as Playit use them) need DNS, which can take seconds:
    // a detached thread looks it up and Poll() continues when it is ready.
    std::promise<uint32_t> promise;
    resolving_ = promise.get_future();
    std::thread([hostIP](std::promise<uint32_t> result) {
        uint32_t found = 0;
        if (detail::AcquireENet()) {
            ENetAddress lookup{};
            if (enet_address_set_host(&lookup, hostIP.c_str()) == 0) found = lookup.host;
            detail::ReleaseENet();
        }
        result.set_value(found);
    }, std::move(promise)).detach();
    state_ = ClientState::Connecting;
    return true;
}

std::string NetClient::Route() const {
    char ip[64]{};
    if (!server_ || enet_address_get_host_ip(&server_->address, ip, sizeof(ip)) != 0) return {};
    return std::string(ip) + ":" + std::to_string(server_->address.port);
}

bool NetClient::BeginRoom(const std::string& code, const RendezvousServices& services) {
    if (!Prepare()) return false;
    // Bound to any free port: that port is what the other PC must learn.
    ENetAddress bound{}; bound.host = ENET_HOST_ANY; bound.port = 0;
    client_ = enet_host_create(&bound, 1, NUM_CHANNELS, 0, 0);
    if (client_) client_->mtu = MAX_DATAGRAM;
    if (!client_ || enet_socket_get_address(client_->socket, &bound) != 0) {
        lastError_ = "No se pudo crear el socket del cliente";
        DestroyTransport();
        return false;
    }
    hostName_ = code;
    connectDeadline_ = std::chrono::steady_clock::now() + kRoomTimeout;
    room_.Begin(client_, code, false, LocalEndpoints(bound.port, services), services);
    state_ = ClientState::Connecting;
    return true;
}

std::string NetClient::RoomProblem() const {
    if (room_.MailboxFailed()) return "No se pudo buscar la sala: revisa tu internet";
    if (room_.HeardFromPeer()) return "La sala existe, pero la conexión se cortó. Intenta de nuevo";
    if (room_.PeerKnown()) return "La sala existe, pero las dos redes no dejan pasar la conexión. Prueben que otro sea el anfitrión";
    if (!room_.PublicKnown()) return "Tu red bloquea el juego (UDP). Prueba otra red o Tailscale";
    return "Ese código no existe o la sala ya se cerró. Pide uno nuevo";
}

bool NetClient::StartHandshake(uint32_t host) {
    if (!client_) client_ = enet_host_create(nullptr, 1, NUM_CHANNELS, 0, 0);
    if (client_) client_->mtu = MAX_DATAGRAM;
    if (!client_) {
        lastError_ = "No se pudo crear el socket del cliente";
        DestroyTransport();
        state_ = ClientState::Disconnected;
        return false;
    }
    ENetAddress address{};
    address.host = host;
    address.port = targetPort_;
    server_ = enet_host_connect(client_, &address, NUM_CHANNELS, PROTOCOL_VERSION);
    if (!server_) {
        lastError_ = "No se pudo iniciar la conexión con " + hostName_;
        DestroyTransport();
        state_ = ClientState::Disconnected;
        return false;
    }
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
    snapshots_.clear(); events_.clear(); starts_.clear();
    resolving_ = {};
    lobbyReceived_ = false;
    pendingChats_.clear();
    targetPort_ = DEFAULT_PORT;
}

void NetClient::Poll() {
    room_.Poll();
    if (ENetAddress there{}; !server_ && state_ == ClientState::Connecting && room_.Found(there)) {
        targetPort_ = there.port; connectDeadline_ = std::chrono::steady_clock::now() + kConnectTimeout;
        StartHandshake(there.host);
    }
    if (resolving_.valid() && resolving_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        const uint32_t host = resolving_.get();
        if (host) StartHandshake(host);
        else { lastError_ = "No se encontró " + hostName_; state_ = ClientState::Disconnected; DestroyTransport(); }
    }
    if (state_ == ClientState::Connecting && resolving_.valid() && std::chrono::steady_clock::now() >= connectDeadline_) {
        lastError_ = "No se encontró " + hostName_; resolving_ = {}; state_ = ClientState::Disconnected; DestroyTransport();
    }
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
                room_.Quiet();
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
                lastError_ = Why(event.data, wasConnecting);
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
                        update.code[sizeof(update.code) - 1] = '\0';
                        lobbyInfo_ = update; lobbyAt_ = std::chrono::steady_clock::now();
                        lobbyReceived_ = true;
                        state_ = update.inMatch && state_ == ClientState::Playing ? ClientState::Playing : ClientState::InLobby;
                    }
                } else if (header.type == PacketType::GameStart) {
                    NetGameStart gameStart{};
                    if (DecodePacket(event.packet, PacketType::GameStart, gameStart)) {
                        starts_.push_back(gameStart);
                        snapshots_.clear(); events_.clear();
                        if (lobbyReceived_) state_ = ClientState::Playing;
                    }
                } else if (header.type == PacketType::Snapshot) {
                    if (snapshots_.size() >= 32) snapshots_.pop_front();
                    snapshots_.emplace_back(event.packet->data, event.packet->data + event.packet->dataLength);
                } else if (header.type == PacketType::ArenaData) {
                    if (event.packet->dataLength > 1 && event.packet->dataLength < 100 * 1024) arenaData_.assign(event.packet->data + 1, event.packet->data + event.packet->dataLength);
                } else if (header.type == PacketType::Events) {
                    events_.emplace_back(event.packet->data, event.packet->data + event.packet->dataLength);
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
        lastError_ = room_.Active() ? RoomProblem() : "Sin respuesta UDP " + std::to_string(targetPort_) +
                     ": revisa IP, red y firewall";
        state_ = ClientState::Disconnected;
        DestroyTransport();
    } else if (state_ == ClientState::AwaitingLobby && now >= connectDeadline_) {
        lastError_ = "Host incompatible o sin lobby; usa la misma version";
        state_ = ClientState::Disconnected;
        DestroyTransport();
    }
}

bool NetClient::TakeGameStart(NetGameStart& start) {
    if (starts_.empty()) return false;
    start = starts_.front(); starts_.pop_front();
    return true;
}
bool NetClient::TakeSnapshot(std::vector<uint8_t>& bytes) {
    if (snapshots_.empty()) return false;
    bytes = std::move(snapshots_.front()); snapshots_.pop_front();
    return true;
}
bool NetClient::TakeArenaData(std::string& text) {
    if (arenaData_.empty()) return false;
    text = std::move(arenaData_); arenaData_.clear();
    return true;
}

bool NetClient::TakeEvents(std::vector<uint8_t>& bytes) {
    if (events_.empty()) return false;
    bytes.swap(events_.front()); events_.pop_front();
    return true;
}

void NetClient::SendInput(const NetPlayerInput& input) {
    if (!server_ || !client_ || !IsConnected()) return;
    NetPlayerInput safeInput = input;
    safeInput.header.type = PacketType::PlayerInput;
    ENetPacket* packet = enet_packet_create(&safeInput, sizeof(safeInput), 0);
    if (!packet) return;
    if (enet_peer_send(server_, CHANNEL_UNRELIABLE, packet) < 0) {
        enet_packet_destroy(packet);
        lastError_ = "No se pudo enviar la entrada del jugador";
        return;
    }
    enet_host_flush(client_);
}

void NetClient::SendOrder(const NetOrder& order) {
    if (!server_ || !client_ || !IsConnected()) return;
    ENetPacket* packet = enet_packet_create(&order, sizeof(order), ENET_PACKET_FLAG_RELIABLE);
    if (packet && enet_peer_send(server_, CHANNEL_RELIABLE, packet) < 0) enet_packet_destroy(packet);
    enet_host_flush(client_);
}

void NetClient::SendJoinInfo(const std::string& name, uint8_t colorIdx, const NetOutfit& outfit, Want want, uint8_t mode, const std::string& code) {
    if (!server_ || !client_ || !IsConnected()) return;
    NetJoinInfo joinInfo{};
    CopyWireString(joinInfo.name, name.empty() ? std::string("Jugador") : name);
    joinInfo.colorIdx = static_cast<uint8_t>(colorIdx % 8);
    joinInfo.outfit = outfit;
    joinInfo.want = static_cast<uint8_t>(want); joinInfo.mode = mode; CopyWireString(joinInfo.code, code);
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
