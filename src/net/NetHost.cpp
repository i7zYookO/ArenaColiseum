// NetHost.cpp - ENet server implementation
#include "net/NetHost.h"
#include "net/NetRuntime.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <utility>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#ifdef _MSC_VER
#pragma comment(lib, "ws2_32.lib")
#endif
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace ac::net {
namespace {

constexpr int kMaxEventsPerPoll = 256;

template <typename T>
bool DecodePacket(const ENetPacket* packet, PacketType expected, T& decoded) {
    if (!packet || packet->dataLength != sizeof(T)) return false;
    std::memcpy(&decoded, packet->data, sizeof(T));
    return decoded.header.type == expected;
}

std::string SanitizeText(const char* text, size_t capacity) {
    std::string result;
    if (!text || capacity == 0) return result;
    result.reserve(capacity - 1);
    for (size_t i = 0; i + 1 < capacity && text[i] != '\0'; ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c >= 32 && c != 127) result.push_back(static_cast<char>(c));
    }
    return result;
}

template <size_t N>
void CopyWireString(char (&dest)[N], const std::string& source) {
    static_assert(N > 0, "Wire strings need room for a terminator");
    std::memset(dest, 0, N);
    std::strncpy(dest, source.c_str(), N - 1);
}

int AddressPriority(const char* ip) {
    unsigned int a = 0, b = 0, c = 0, d = 0;
    if (!ip || std::sscanf(ip, "%u.%u.%u.%u", &a, &b, &c, &d) != 4 ||
        a > 255 || b > 255 || c > 255 || d > 255) return -1;
    if (a == 127 || a == 0) return -1;
    if (a == 192 && b == 168) return 50;
    if (a == 10) return 50;
    if (a == 172 && b >= 16 && b <= 31) return 50;
    if (a == 25) return 30;                 // Hamachi-style virtual LAN
    if (a == 169 && b == 254) return 10;    // Link-local fallback
    return 20;
}

std::string FindDefaultRouteIPv4() {
#ifdef _WIN32
    const SOCKET routeSocket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (routeSocket == INVALID_SOCKET) return {};
#else
    const int routeSocket = socket(AF_INET, SOCK_DGRAM, 0);
    if (routeSocket < 0) return {};
#endif

    // UDP connect does not send a packet. It only asks the OS routing table
    // which local interface would reach this numeric destination.
    sockaddr_in destination{};
    destination.sin_family = AF_INET;
    destination.sin_port = htons(53);
    inet_pton(AF_INET, "1.1.1.1", &destination.sin_addr);

    std::string result;
    if (connect(routeSocket, reinterpret_cast<const sockaddr*>(&destination),
                sizeof(destination)) == 0) {
        sockaddr_in local{};
#ifdef _WIN32
        int localSize = sizeof(local);
#else
        socklen_t localSize = sizeof(local);
#endif
        if (getsockname(routeSocket, reinterpret_cast<sockaddr*>(&local),
                        &localSize) == 0) {
            char ip[INET_ADDRSTRLEN]{};
            if (inet_ntop(AF_INET, &local.sin_addr, ip, sizeof(ip)) &&
                AddressPriority(ip) >= 0)
                result = ip;
        }
    }

#ifdef _WIN32
    closesocket(routeSocket);
#else
    close(routeSocket);
#endif
    return result;
}

std::string FindBestLocalIPv4() {
    const std::string routed = FindDefaultRouteIPv4();
    if (!routed.empty()) return routed;

    char hostname[256]{};
    if (gethostname(hostname, sizeof(hostname)) != 0) return "127.0.0.1";

    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    addrinfo* info = nullptr;
    if (getaddrinfo(hostname, nullptr, &hints, &info) != 0) return "127.0.0.1";

    int bestPriority = -1;
    std::string best;
    for (addrinfo* current = info; current; current = current->ai_next) {
        if (current->ai_family != AF_INET || !current->ai_addr) continue;
        const auto* address = reinterpret_cast<const sockaddr_in*>(current->ai_addr);
        char ip[INET_ADDRSTRLEN]{};
        if (!inet_ntop(AF_INET, &address->sin_addr, ip, sizeof(ip))) continue;
        const int priority = AddressPriority(ip);
        if (priority > bestPriority) {
            bestPriority = priority;
            best = ip;
        }
    }
    freeaddrinfo(info);
    return best.empty() ? "127.0.0.1" : best;
}

// Tailscale gives every device an address in 100.64.0.0/10. Friends outside
// this LAN need that address, not the one on the default route.
std::string FindTailscaleIPv4() {
    char hostname[256]{};
    if (gethostname(hostname, sizeof(hostname)) != 0) return {};

    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    addrinfo* info = nullptr;
    if (getaddrinfo(hostname, nullptr, &hints, &info) != 0) return {};

    std::string result;
    for (addrinfo* current = info; current && result.empty(); current = current->ai_next) {
        if (current->ai_family != AF_INET || !current->ai_addr) continue;
        const auto* address = reinterpret_cast<const sockaddr_in*>(current->ai_addr);
        if ((ntohl(address->sin_addr.s_addr) & 0xFFC00000u) != 0x64400000u) continue;
        char ip[INET_ADDRSTRLEN]{};
        if (inet_ntop(AF_INET, &address->sin_addr, ip, sizeof(ip))) result = ip;
    }
    freeaddrinfo(info);
    return result;
}

}  // namespace

NetHost::~NetHost() {
    Stop();
}

bool NetHost::Start(uint16_t port) {
    if (host_) {
        lastError_ = "El servidor ya esta iniciado";
        return false;
    }

    lastError_.clear();
    if (!initialized_) {
        if (!detail::AcquireENet()) {
            lastError_ = "No se pudo inicializar ENet";
            return false;
        }
        initialized_ = true;
    }

    ENetAddress address{};
    address.host = ENET_HOST_ANY;
    address.port = port;
    host_ = enet_host_create(&address, MAX_PLAYERS + 2, NUM_CHANNELS, 0, 0);  // room to tell somebody that it is full
    if (!host_) {
        lastError_ = "No se pudo abrir el puerto UDP " + std::to_string(port);
        detail::ReleaseENet();
        initialized_ = false;
        return false;
    }

    host_->mtu = MAX_DATAGRAM;
    port_ = host_->address.port;
    if (port_ == 0) port_ = port;
    localIP_ = FindBestLocalIPv4();
    tailscaleIP_ = FindTailscaleIPv4();
    players_.clear();
    pendingChats_.clear();
    return true;
}

std::vector<ENetAddress> LocalEndpoints(uint16_t port, const RendezvousServices& services) {
    std::vector<ENetAddress> found;
    for (const std::string& ip : {services.useLan ? FindBestLocalIPv4() : std::string{}, services.useVpn ? FindTailscaleIPv4() : std::string{}}) {
        ENetAddress a{};
        if (!ip.empty() && enet_address_set_host_ip(&a, ip.c_str()) == 0) { a.port = port; found.push_back(a); }
    }
    return found;
}

void NetHost::OpenRoom(const RendezvousServices& services) {
    if (!host_) return;
    roomCode_ = Rendezvous::NewCode();
    room_.Begin(host_, roomCode_, true, LocalEndpoints(port_, services), services);
}

void NetHost::Stop() {
    room_.End(); roomCode_.clear();
    if (host_) {
        for (auto& player : players_) {
            if (player.peer) {
                player.peer->data = nullptr;
                enet_peer_disconnect_now(player.peer, 0);
            }
        }
        enet_host_destroy(host_);
        host_ = nullptr;
    }
    players_.clear();
    pendingChats_.clear();
    port_ = 0;
    if (initialized_) {
        detail::ReleaseENet();
        initialized_ = false;
    }
}

void NetHost::Poll() {
    if (!host_) return;
    room_.Poll();
    ENetEvent event{};
    int serviceResult = 0;
    int processedEvents = 0;
    while (processedEvents < kMaxEventsPerPoll &&
           (serviceResult = enet_host_service(host_, &event, 0)) > 0) {
        ++processedEvents;
        switch (event.type) {
        case ENET_EVENT_TYPE_CONNECT: {
            if (event.data != PROTOCOL_VERSION) { enet_peer_disconnect_now(event.peer, VersionReply(event.data)); break; }
            if (static_cast<int>(players_.size()) >= MAX_PLAYERS - 1) {
                enet_peer_disconnect_now(event.peer, BYE_FULL);
                break;
            }
            ConnectedPlayer player;
            player.peer = event.peer;
            player.slot = 1;
            while (player.slot < MAX_PLAYERS && std::any_of(players_.begin(), players_.end(),
                   [&player](const ConnectedPlayer& existing) { return existing.slot == player.slot; }))
                ++player.slot;
            if (player.slot >= MAX_PLAYERS) {
                enet_peer_disconnect_now(event.peer, BYE_FULL);
                break;
            }
            player.name = "Jugador " + std::to_string(player.slot + 1);
            event.peer->data = reinterpret_cast<void*>(static_cast<intptr_t>(player.slot));
            players_.push_back(player);
            // ENet drops unreliable packets on purpose when latency varies. That
            // discards snapshots and inputs on Wi-Fi or Internet links whose
            // bandwidth is ample, so keep the throttle fully open on both ends.
            enet_peer_throttle_configure(event.peer, ENET_PEER_PACKET_THROTTLE_INTERVAL,
                                         ENET_PEER_PACKET_THROTTLE_SCALE, 0);
            BroadcastLobbyUpdate();
            break;
        }
        case ENET_EVENT_TYPE_DISCONNECT: {
            const auto oldSize = players_.size();
            players_.erase(std::remove_if(players_.begin(), players_.end(),
                [&event](const ConnectedPlayer& player) { return player.peer == event.peer; }),
                players_.end());
            event.peer->data = nullptr;
            if (players_.size() != oldSize) BroadcastLobbyUpdate();
            break;
        }
        case ENET_EVENT_TYPE_RECEIVE: {
            auto playerIt = std::find_if(players_.begin(), players_.end(),
                [&event](const ConnectedPlayer& player) { return player.peer == event.peer; });
            if (playerIt == players_.end()) {
                enet_packet_destroy(event.packet);
                break;
            }

            PacketHeader header{};
            if (event.packet && event.packet->dataLength >= sizeof(header)) {
                std::memcpy(&header, event.packet->data, sizeof(header));
                if (header.type == PacketType::PlayerInput) {
                    NetPlayerInput input{};
                    if (DecodePacket(event.packet, PacketType::PlayerInput, input) &&
                        (!playerIt->hasInput || static_cast<int32_t>(input.sequence - playerIt->lastInput.sequence) > 0)) {
                        for (float* v : {&input.aimX, &input.aimY, &input.posX, &input.posY, &input.velX, &input.velY})
                            *v = std::isfinite(*v) ? std::clamp(*v, -20000.0f, 20000.0f) : 0.0f;
                        input.move = std::clamp<int8_t>(input.move, -100, 100);

                        playerIt->lastInput = input;
                        playerIt->hasInput = true;
                    }
                } else if (header.type == PacketType::JoinInfo) {
                    NetJoinInfo joinInfo{};
                    if (DecodePacket(event.packet, PacketType::JoinInfo, joinInfo)) {
                        std::string name = SanitizeText(joinInfo.name, sizeof(joinInfo.name));
                        if (!name.empty()) playerIt->name = std::move(name);
                        playerIt->colorIdx = static_cast<uint8_t>(joinInfo.colorIdx % 8);
                        playerIt->outfit = joinInfo.outfit; playerIt->outfit.sprite[sizeof(joinInfo.outfit.sprite) - 1] = 0;
                        BroadcastLobbyUpdate();
                    }
                } else if (header.type == PacketType::ChatMessage) {
                    NetChatMessage incoming{};
                    if (DecodePacket(event.packet, PacketType::ChatMessage, incoming)) {
                        const std::string text = SanitizeText(incoming.text, sizeof(incoming.text));
                        if (!text.empty()) {
                            NetChatMessage relay{};
                            CopyWireString(relay.sender, playerIt->name);
                            CopyWireString(relay.text, text);
                            pendingChats_.push_back({playerIt->name, text});

                            // The sender already displays a local echo in GameApp. Send a
                            // separate ENet-owned packet to every other peer.
                            for (auto& player : players_) {
                                if (player.peer == event.peer) continue;
                                ENetPacket* packet = enet_packet_create(
                                    &relay, sizeof(relay), ENET_PACKET_FLAG_RELIABLE);
                                if (!packet) continue;
                                if (enet_peer_send(player.peer, CHANNEL_RELIABLE, packet) < 0)
                                    enet_packet_destroy(packet);
                            }
                            enet_host_flush(host_);
                        }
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
    if (serviceResult < 0) lastError_ = "Error al atender el socket del servidor";
}

void NetHost::BroadcastLobbyUpdate() {
    if (!host_) return;
    NetLobbyUpdate update{};
    update.playerCount = static_cast<uint8_t>(GetPlayerCount());
    update.activePlayerMask = 1;
    CopyWireString(update.names[0], hostName_);
    update.colors[0] = static_cast<uint8_t>(hostColorIdx_ % 8);
    update.outfits[0] = hostOutfit_;
    update.arena = arena_; update.skill = skill_; update.fighters = fighters_; update.mode = mode_; update.inMatch = inMatch_;
    for (const auto& connected : players_) {
        if (connected.slot <= 0 || connected.slot >= MAX_PLAYERS) continue;
        update.activePlayerMask |= static_cast<uint16_t>(1u << connected.slot);
        CopyWireString(update.names[connected.slot], connected.name);
        update.colors[connected.slot] = static_cast<uint8_t>(connected.colorIdx % 8);
        update.outfits[connected.slot] = connected.outfit;
    }
    for (auto& player : players_) {
        update.yourSlot = static_cast<uint8_t>(player.slot);
        ENetPacket* packet = enet_packet_create(
            &update, sizeof(update), ENET_PACKET_FLAG_RELIABLE);
        if (!packet) continue;
        if (enet_peer_send(player.peer, CHANNEL_RELIABLE, packet) < 0)
            enet_packet_destroy(packet);
    }
    enet_host_flush(host_);
}

void NetHost::BroadcastGameStart(const NetGameStart& start) {
    if (!host_) return;
    NetGameStart gameStart = start;
    gameStart.header.type = PacketType::GameStart;
    for (auto& player : players_) player.hasInput = false;  // what they pressed in the last match is over
    ENetPacket* packet = enet_packet_create(
        &gameStart, sizeof(gameStart), ENET_PACKET_FLAG_RELIABLE);
    if (!packet) return;
    enet_host_broadcast(host_, CHANNEL_RELIABLE, packet);
    enet_host_flush(host_);
}

void NetHost::SendTo(int slot, const std::vector<uint8_t>& bytes, bool reliable) {
    if (!host_ || bytes.empty()) return;
    for (auto& player : players_) {
        if (player.slot != slot) continue;
        ENetPacket* packet = enet_packet_create(bytes.data(), bytes.size(), reliable ? ENET_PACKET_FLAG_RELIABLE : 0);
        if (packet && enet_peer_send(player.peer, reliable ? CHANNEL_RELIABLE : CHANNEL_UNRELIABLE, packet) < 0)
            enet_packet_destroy(packet);
        return;
    }
}

void NetHost::Flush() { if (host_) enet_host_flush(host_); }

int NetHost::GetRtt(int slot) const {
    for (const auto& player : players_) if (player.slot == slot) return static_cast<int>(player.peer->roundTripTime);
    return 0;
}

int NetHost::GetJitter(int slot) const {
    for (const auto& player : players_) if (player.slot == slot) return static_cast<int>(player.peer->roundTripTimeVariance);
    return 0;
}

void NetHost::BroadcastChat(const std::string& sender, const std::string& text) {
    if (!host_ || text.empty()) return;
    NetChatMessage message{};
    CopyWireString(message.sender, sender);
    CopyWireString(message.text, text);
    ENetPacket* packet = enet_packet_create(
        &message, sizeof(message), ENET_PACKET_FLAG_RELIABLE);
    if (!packet) return;
    enet_host_broadcast(host_, CHANNEL_RELIABLE, packet);
    enet_host_flush(host_);
}

std::string NetHost::GetLocalIP() const {
    return localIP_;
}

std::string NetHost::GetLanIP() const {
    return localIP_;
}

}  // namespace ac::net
