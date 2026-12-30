#pragma once
#include "net/NetCommon.h"
#include "enet/enet.h"
#include <chrono>
#include <deque>
#include <future>
#include <string>
#include <vector>

namespace ac::net {

enum class ClientState { Disconnected, Connecting, AwaitingLobby, InLobby, Playing };

class NetClient {
public:
    NetClient() = default;
    ~NetClient();
    NetClient(const NetClient&) = delete;
    NetClient& operator=(const NetClient&) = delete;

    // Starts a connection to an IPv4 or host name without blocking the caller. Poll() completes
    // the handshake or reports a timeout through GetLastError().
    bool BeginConnect(const std::string& hostIP, uint16_t port = DEFAULT_PORT);

    // Blocking compatibility wrapper used by headless tools/tests. The game UI
    // uses BeginConnect() so rendering and input keep running while it connects.
    bool Connect(const std::string& hostIP, uint16_t port = DEFAULT_PORT);
    void Disconnect(bool waitForAcknowledgement = true);
    void Poll();
    void SendInput(const NetPlayerInput& input);
    void SendJoinInfo(const std::string& name, uint8_t colorIdx, uint8_t character = 0);
    void SendChatMessage(const std::string& text);

    ClientState GetState() const { return state_; }
    bool IsConnected() const {
        return state_ == ClientState::AwaitingLobby ||
               state_ == ClientState::InLobby || state_ == ClientState::Playing;
    }
    const NetLobbyUpdate& GetLobbyInfo() const { return lobbyInfo_; }
    // Each returns true once per message; snapshots keep only the newest.
    bool TakeGameStart(NetGameStart& start);
    bool TakeSnapshot(std::vector<uint8_t>& bytes);
    bool TakeEvents(std::vector<uint8_t>& bytes);
    int GetRtt() const { return server_ ? static_cast<int>(server_->roundTripTime) : 0; }
    bool HasLobbyInfo() const { return lobbyReceived_; }
    uint8_t GetMySlot() const { return lobbyInfo_.yourSlot; }
    const std::string& GetLastError() const { return lastError_; }

    std::vector<ChatEntry>& GetPendingChats() { return pendingChats_; }
    void ClearPendingChats() { pendingChats_.clear(); }

private:
    void DestroyTransport();
    bool StartHandshake(uint32_t address);

    ENetHost* client_{nullptr};
    ENetPeer* server_{nullptr};
    ClientState state_{ClientState::Disconnected};
    NetLobbyUpdate lobbyInfo_{};
    std::vector<uint8_t> snapshot_;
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
