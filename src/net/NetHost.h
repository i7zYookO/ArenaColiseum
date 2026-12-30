#pragma once
#include "net/NetCommon.h"
#include "enet/enet.h"
#include <string>
#include <vector>

namespace ac::net {

struct ConnectedPlayer {
    ENetPeer* peer{nullptr};
    std::string name;
    int slot{-1};
    bool ready{false};
    bool hasInput{false};
    NetPlayerInput lastInput{};
    uint8_t colorIdx{0};
};

class NetHost {
public:
    NetHost() = default;
    ~NetHost();
    NetHost(const NetHost&) = delete;
    NetHost& operator=(const NetHost&) = delete;

    bool Start(uint16_t port = DEFAULT_PORT);
    void Stop();
    void Poll();
    void BroadcastLobbyUpdate();
    void BroadcastGameStart(uint8_t mapIndex, uint8_t difficulty);
    void BroadcastWorldSnapshot(const NetWorldSnapshot& snap);
    void BroadcastChat(const std::string& sender, const std::string& text);

    int GetPlayerCount() const { return (int)players_.size() + 1; }
    const std::vector<ConnectedPlayer>& GetPlayers() const { return players_; }
    bool IsRunning() const { return host_ != nullptr; }
    uint16_t GetPort() const { return port_; }
    const std::string& GetLastError() const { return lastError_; }
    std::string GetLocalIP() const;
    std::string GetLanIP() const;
    // IPv4 of the Tailscale adapter (100.64.0.0/10); empty when not connected.
    std::string GetTailscaleIP() const { return tailscaleIP_; }

    // Chat messages received from clients and ready for the host UI.
    std::vector<ChatEntry>& GetPendingChats() { return pendingChats_; }
    void ClearPendingChats() { pendingChats_.clear(); }

    // Host identity shown in lobby
    void SetHostName(const std::string& n) { hostName_ = n; }
    void SetHostColor(uint8_t c) { hostColorIdx_ = c; }
    uint8_t GetHostColor() const { return hostColorIdx_; }

private:
    ENetHost* host_{nullptr};
    std::vector<ConnectedPlayer> players_;
    std::vector<ChatEntry> pendingChats_;
    std::string hostName_{"Host"};
    uint8_t hostColorIdx_{0};
    uint16_t port_{0};
    std::string localIP_{"127.0.0.1"};
    std::string tailscaleIP_;
    std::string lastError_;
    bool initialized_{false};
};

}  // namespace ac::net
