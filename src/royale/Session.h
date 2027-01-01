#pragma once
// One match seen from this PC: alone, as the host or as a guest. The rest of
// the game only reads `match` and `events`, whatever the mode is.
#include "royale/Match.h"
#include "net/NetHost.h"
#include "net/NetClient.h"
#include <set>
#include <memory>
#include <string>
#include <vector>
namespace ac::royale {

struct Identity { std::string name{"Jugador"}; Outfit outfit; uint8_t color{0}; };
net::NetOutfit ToWire(const Outfit& o);
Outfit FromWire(const net::NetOutfit& o);

// The mode of a match, and in the high bit whether the friends are shared out between the teams.
inline uint8_t ModeByte(const MatchConfig& c) { return static_cast<uint8_t>(static_cast<int>(c.mode) | (c.together ? 0 : 0x80)); }
inline uint8_t WireArena(int arena) { return static_cast<uint8_t>(arena < 0 ? net::RANDOM_ARENA : arena < kArenaCount ? arena : net::CUSTOM_ARENA); }
inline void ReadMode(uint8_t b, MatchConfig& c) { c.together = !(b & 0x80); c.mode = static_cast<GameMode>(std::min<int>(b & 0x7f, kModeCount - 1)); }

// What a person far away is pressing, for the match that runs here.
void ReadInput(const net::NetPlayerInput& n, FighterInput& f);

// Compact, bounds-checked encoding shared by both ends.
using Pings = std::array<int, net::MAX_PLAYERS>;  // milliseconds; the host has none
std::vector<uint8_t> WriteSnapshot(const Match& m, int viewer, uint32_t tick);
std::vector<uint8_t> WriteSnapshot(const Match& m, int viewer, uint32_t tick, Vector2 eye, const Pings& pings);
bool ReadSnapshot(Match& m, int me, const std::vector<uint8_t>& bytes, uint32_t& lastTick, Pings* pings = nullptr);
std::vector<uint8_t> WriteEvents(const std::vector<Event>& events, int viewer, Vector2 eye);
bool ReadEvents(const std::vector<uint8_t>& bytes, std::vector<Event>& out);

class Session {
public:
    enum class Mode { Offline, Host, Client };
    static constexpr float kStep = 1.0f / 60;

    explicit Session(const std::vector<Arena>& arenas) : arenas_(arenas) {}
    ~Session() { Leave(); }
    void StartOffline(const Arena& arena, const MatchConfig& config, const Identity& me);
    bool Open(const Identity& me, uint16_t port = net::DEFAULT_PORT);
    bool Join(const std::string& host, uint16_t port, const Identity& me);
    bool JoinRoom(const std::string& code, const Identity& me);
    // The public server: look for a match of a mode, open a private room or enter one.
    bool JoinServer(const std::string& host, uint16_t port, const Identity& me, net::Want want, GameMode mode, const std::string& code = {});
    // Who chooses the rules here: the host, or the leader of a private room of the server.
    bool Boss() const;
    net::RoomKind Kind() const { return client_ ? static_cast<net::RoomKind>(std::min<int>(client_->GetLobbyInfo().kind, 2)) : net::RoomKind::Friend; }
    float Wait() const;  // seconds until the match starts by itself, 0 = it does not
    void Report(int slot);
    void HostStart(const MatchConfig& config);
    // The host returns everybody to the lobby.
    void BackToLobby();
    void SetLobby(const MatchConfig& config);
    void Leave();

    // Services the network. Call every frame, also from menus.
    void Poll();
    // Advances the match by real time in fixed steps.
    void Update(const FighterInput& input, float dt);

    Mode mode() const { return mode_; }
    bool Online() const { return mode_ != Mode::Offline; }
    bool playing() const { return playing_; }
    bool Connecting() const;
    bool InLobby() const;
    int me() const { return me_; }
    net::NetLobbyUpdate Lobby() const;
    int Ping() const;
    int PingOf(int slot) const;
    int Quality(int slot) const;  // 0 = lost, 3 = good
    // Around everything that draws or follows the match with the camera.
    void BeginPicture();
    void EndPicture();
    int watch{-1};  // who an eliminated guest is looking at
    void Chat(const std::string& text);
    const std::string& error() const { return error_; }
    void ClearError() { error_.clear(); }
    net::NetHost* host() { return host_.get(); }

    // How rooms with a code are published; tests replace or remove it.
    bool useRooms{true};
    bool intro{false};  // Chaos begins with everybody taking their place
    void SkipIntro() { if (mode_ == Mode::Offline) match.intro = std::min(match.intro, kCountdown); }
    net::RendezvousServices services;
    net::NetClient* client() { return client_.get(); }
    // Guests: the arena the host made, once it has arrived.
    const Arena* HostArena() const { return hasCustom_ ? &custom_ : nullptr; }
    int hostArenaVersion{0};

    Match match;
    std::vector<Event> events;       // to present; the reader clears it
    std::vector<net::ChatEntry> chat;
    std::set<std::string> muted;  // names that do not reach the chat
    uint32_t reported{0};         // one bit for each slot told to the server
    bool started{false};             // set when a match begins; the reader clears it
    int snapshotsSeen{0};
private:
    void Step(const FighterInput& input);
    void StepClient(const FighterInput& input);
    const std::vector<Arena>& arenas_;
    std::unique_ptr<net::NetHost> host_;
    std::unique_ptr<net::NetClient> client_;
    Mode mode_{Mode::Offline};
    Identity identity_;
    MatchConfig lobby_{};
    bool playing_{false}, joined_{false};
    int me_{0};
    std::array<bool, net::MAX_PLAYERS> inMatch_{};
    void SendArena();
    Arena custom_; bool hasCustom_{false};
    int lastArena_{kAnyArena}, turn_{0};  // of the random arena, and of who plays when not everybody fits
    std::array<int, net::MAX_PLAYERS> arenaSent_{};  // last custom arena sent to each slot, plus one
    float accumulator_{0};
    uint32_t tick_{0}, lastSnapshot_{0}, sequence_{0};
    std::array<uint8_t, 6> moves_{};
    uint8_t epoch_{0};
    // Guests: this PC's clock, the host's clock being drawn, how far ahead the
    // host is, and how irregularly its packets arrive.
    double local_{0}, clock_{0}, ahead_{-1e9};
    float late_{0}, sinceSnapshot_{0};
    Pings pings_{};
    std::array<Vector2, kMaxFighters> before_{}, real_{};
    bool still_{true}, pictured_{false};
    void SendOrder(net::OrderKind what, const MatchConfig& c, int slot = 0);
    net::Want want_{net::Want::None}; GameMode wantMode_{GameMode::Chaos}; std::string wantCode_;
    std::string error_;
};
}  // namespace ac::royale
