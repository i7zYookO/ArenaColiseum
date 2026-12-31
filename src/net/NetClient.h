#pragma once
#include "net/NetCommon.h"
#include "net/Rendezvous.h"
#include "enet/enet.h"
#include <chrono>
#include <deque>
#include <future>
#include <string>
#include <vector>

namespace ac::net {

enum class ClientState { Disconnected, Connecting, AwaitingLobby, InLobby, Playing };

// Addresses of this PC for a socket on that port (LAN and Tailscale).
std::vector<ENetAddress> LocalEndpoints(uint16_t port, const RendezvousServices& services);

class NetClient {
public:
    NetClient() = default;
    ~NetClient();
    NetClient(const NetClient&) = delete;
    NetClient& operator=(const NetClient&) = delete;

    // Starts a connection to an IPv4 or host name without blocking the caller. Poll() completes
    // the handshake or reports a timeout through GetLastError().
    bool BeginConnect(const std::string& hostIP, uint16_t port = DEFAULT_PORT);

    // Joins the room of a code, wherever the host is.
    bool BeginRoom(const std::string& code, const RendezvousServices& services = {});
    const Rendezvous& Room() const { return room_; }

    // Blocking compatibility wrapper used by headless tools/tests. The game UI
    // uses BeginConnect() so rendering and input keep running while it connects.
    bool Connect(const std::string& hostIP, uint16_t port = DEFAULT_PORT);
    void Disconnect(bool waitForAcknowledgement = true);
    void Poll();
    void SendInput(const NetPlayerInput& input);
    void SendJoinInfo(const std::string& name, uint8_t colorIdx, const NetOutfit& outfit = {}, Want want = Want::None, uint8_t mode = 0, const std::string& code = {});
    void SendOrder(const NetOrder& order);
    float LobbyAge() const { return std::chrono::duration<float>(std::chrono::steady_clock::now() - lobbyAt_).count(); }
    void SendChatMessage(const std::string& text);

    ClientState GetState() const { return state_; }
    bool IsConnected() const {
        return state_ == ClientState::AwaitingLobby ||
               state_ == ClientState::InLobby || state_ == ClientState::Playing;
    }
    const NetLobbyUpdate& GetLobbyInfo() const { return lobbyInfo_; }
    // Each returns true once per message, in order.
    bool TakeGameStart(NetGameStart& start);
    bool TakeSnapshot(std::vector<uint8_t>& bytes);
    bool TakeEvents(std::vector<uint8_t>& bytes);
    bool TakeArenaData(std::string& text);
    std::string Route() const;  // address of the host as this PC reaches it
    int GetRtt() const { return server_ ? static_cast<int>(server_->roundTripTime) : 0; }
    int GetJitter() const { return server_ ? static_cast<int>(server_->roundTripTimeVariance) : 0; }
    bool HasLobbyInfo() const { return lobbyReceived_; }
    uint8_t GetMySlot() const { return lobbyInfo_.yourSlot; }
    const std::string& GetLastError() const { return lastError_; }

    std::vector<ChatEntry>& GetPendingChats() { return pendingChats_; }
    void ClearPendingChats() { pendingChats_.clear(); }

private:
    void DestroyTransport();
    bool Prepare();
    bool StartHandshake(uint32_t address);
    std::string RoomProblem() const;

    ENetHost* client_{nullptr};
    Rendezvous room_;
    ENetPeer* server_{nullptr};
    ClientState state_{ClientState::Disconnected};
    NetLobbyUpdate lobbyInfo_{};
    std::chrono::steady_clock::time_point lobbyAt_{};
    std::deque<std::vector<uint8_t>> snapshots_;
    std::string arenaData_;
    std::deque<std::vector<uint8_t>> events_;
    std::deque<NetGameStart> starts_;
    std::future<uint32_t> resolving_;  // name lookup running in the background
    std::string hostName_;
    std::vector<ChatEntry> pendingChats_;
    bool lobbyReceived_{false};
    bool initialized_{false};
    std::chrono::steady_clock::time_point connectDeadline_{};
    uint16_t targetPort_{DEFAULT_PORT};
    std::string lastError_;
};

}  // namespace ac::net
