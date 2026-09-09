#pragma once
#include "net/NetCommon.h"
#include "enet/enet.h"
#include <chrono>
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

    // Starts an IPv4 connection without blocking the caller. Poll() completes
    // the handshake or reports a timeout through GetLastError().
    bool BeginConnect(const std::string& hostIP, uint16_t port = DEFAULT_PORT);

    // Blocking compatibility wrapper used by headless tools/tests. The game UI
    // uses BeginConnect() so rendering and input keep running while it connects.
    bool Connect(const std::string& hostIP, uint16_t port = DEFAULT_PORT);
    void Disconnect(bool waitForAcknowledgement = true);
    void Poll();
    void SendInput(const NetPlayerInput& input);
    void SendJoinInfo(const std::string& name, uint8_t colorIdx);
    void SendChatMessage(const std::string& text);

    ClientState GetState() const { return state_; }
    bool IsConnected() const {
        return state_ == ClientState::AwaitingLobby ||
               state_ == ClientState::InLobby || state_ == ClientState::Playing;
    }
    const NetLobbyUpdate& GetLobbyInfo() const { return lobbyInfo_; }
    const NetWorldSnapshot& GetLastSnapshot() const { return lastSnapshot_; }
    bool HasGameStarted() const { return gameStarted_; }
    bool HasLobbyInfo() const { return lobbyReceived_; }
    bool HasSnapshot() const { return snapshotReceived_; }
    const NetGameStart& GetGameStartInfo() const { return gameStartInfo_; }
    uint8_t GetMySlot() const { return lobbyInfo_.yourSlot; }
    const std::string& GetLastError() const { return lastError_; }

    std::vector<ChatEntry>& GetPendingChats() { return pendingChats_; }
    void ClearPendingChats() { pendingChats_.clear(); }

private:
    void DestroyTransport();

    ENetHost* client_{nullptr};
    ENetPeer* server_{nullptr};
    ClientState state_{ClientState::Disconnected};
    NetLobbyUpdate lobbyInfo_{};
    NetWorldSnapshot lastSnapshot_{};
    NetGameStart gameStartInfo_{};
    std::vector<ChatEntry> pendingChats_;
    bool gameStarted_{false};
    bool lobbyReceived_{false};
    bool snapshotReceived_{false};
    bool initialized_{false};
    std::chrono::steady_clock::time_point connectDeadline_{};
    uint16_t targetPort_{DEFAULT_PORT};
    std::string lastError_;
};

}  // namespace ac::net
