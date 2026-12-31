#pragma once
// The public server: many rooms behind one UDP port, without a window. Nobody
// is the host here; the matches run on this machine and end by themselves.
#include "royale/Session.h"
#include <array>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>
namespace ac::server {

struct Settings {
    uint16_t port{net::DEFAULT_PORT};
    int people{128}, rooms{16}, perAddress{4};
    float gather{15};   // seconds an open room waits for more people
    float results{14};  // seconds the table stays before the next match
    float idle{1800};   // a private room where nothing happens
};

class Server {
public:
    explicit Server(Settings settings);
    ~Server();
    Server(const Server&) = delete;
    Server& operator=(const Server&) = delete;
    bool Start();
    void Stop();
    // Answers the network and moves every match; waits up to `rest` ms for packets.
    void Tick(uint32_t rest = 1);

    std::function<void(const std::string&)> log;
    const std::string& error() const { return error_; }
    uint16_t port() const { return port_; }
    int People() const { return static_cast<int>(guests_.size()); }
    int Rooms() const { return static_cast<int>(rooms_.size()); }
    int Matches() const;
    // Since the last call: the longest pause between steps, and the bytes sent.
    struct Load { float worst{0}, busy{0}; uint64_t sent{0}, received{0}; };
    Load TakeLoad();

private:
    struct Room;
    struct Guest {
        ENetPeer* peer{nullptr}; Room* room{nullptr}; int slot{-1};
        std::string name; uint8_t color{0}; net::NetOutfit outfit;
        net::NetPlayerInput input{}; bool heard{false};
        double since{0}, words{3}, orders{10}, packets{300}; double refilled{0};
        uint32_t reports{0};  // one bit for each slot that complained
    };
    struct Room {
        int id{0}; net::RoomKind kind{net::RoomKind::Public}; std::string code;
        royale::MatchConfig config; std::unique_ptr<royale::Match> match;
        bool playing{false}; std::array<Guest*, net::MAX_PLAYERS> seats{}; std::array<bool, net::MAX_PLAYERS> inMatch{};
        royale::Pings pings{}; uint32_t tick{0};
        double startsAt{0}, over{0}, quiet{0}, used{0};
        int leader{255};
        int Count() const { int n = 0; for (const Guest* g : seats) n += g != nullptr; return n; }
    };
    using Address = uint32_t;
    struct Visits { double at{0}; int count{0}; };

    void Connected(ENetPeer* peer, uint32_t version);
    void Received(Guest& g, const ENetPacket& packet);
    void Gone(ENetPeer* peer);
    void Join(Guest& g, const net::NetJoinInfo& info);
    void Order(Guest& g, const net::NetOrder& order);
    void Leave(Guest& g);
    void Close(Guest& g, uint32_t reason);
    Room* NewRoom(net::RoomKind kind, royale::GameMode mode);
    void Seat(Guest& g, Room& room);
    void Begin(Room& room);
    void BackToLobby(Room& room);
    void Step(Room& room);
    void Watch(Room& room);
    void Tell(const Room& room);
    void Say(const Room& room, const std::string& who, const std::string& text, const Guest* but = nullptr);
    void Send(const Guest& g, const void* data, size_t size, bool reliable);
    void Log(const std::string& text) const { if (log) log(text); }
    double Now() const;

    Settings settings_;
    std::vector<royale::Arena> arenas_;
    ENetHost* host_{nullptr};
    bool ready_{false};
    uint16_t port_{0};
    std::vector<std::unique_ptr<Guest>> guests_;
    std::vector<std::unique_ptr<Room>> rooms_;
    std::map<Address, Visits> visits_;
    double clock_{0}, stepped_{0};
    int nextId_{1};
    Load load_;
    royale::Rng rng_{1};
    std::string error_;
};
}  // namespace ac::server
