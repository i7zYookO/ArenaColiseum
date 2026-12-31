#pragma once
// Room codes: lets two PCs behind home routers reach each other directly.
//  1. Each PC asks a public STUN server how its game socket looks from outside.
//  2. Both leave their addresses, encrypted with a key derived from the room
//     code, in a public mailbox (ntfy.sh). Only someone with the code can read them.
//  3. Both send packets to each other at once, so both routers let replies in.
// The match itself travels directly between the PCs, never through the mailbox.
#include "enet/enet.h"
#include <array>
#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace ac::net {

struct RendezvousServices {
    std::string mailbox{"https://ntfy.sh"};
    std::vector<std::pair<std::string, uint16_t>> stun{{"stun.l.google.com", 19302}, {"stun.cloudflare.com", 3478}};
    bool useLan{true}, useVpn{true};  // own addresses worth telling the other PC
};

class Rendezvous {
public:
    Rendezvous();
    ~Rendezvous();
    Rendezvous(const Rendezvous&) = delete;
    Rendezvous& operator=(const Rendezvous&) = delete;

    static std::string NewCode();  // "K7QM-3XTA"
    // Accepts lower case, spaces and missing dashes. False when it is not a code.
    static bool ParseCode(const std::string& text, std::string& code);

    // Uses the socket of an existing ENet host, which must outlive this object
    // or be followed by End(). `local` are addresses of this PC (LAN, VPN).
    void Begin(ENetHost* host, const std::string& code, bool hosting, const std::vector<ENetAddress>& local, const RendezvousServices& services = {});
    void Poll();
    void End();
    // Connected: stop talking to the mailbox but keep absorbing late punches.
    void Quiet();
    bool Active() const { return host_ != nullptr; }

    // Guest: true once, with an address that answered in both directions.
    bool Found(ENetAddress& address);
    // Host: friends can already use the code.
    bool Announced() const;
    bool MailboxFailed() const;
    bool PublicKnown() const { return mapped_[0].port != 0 || mapped_[1].port != 0; }
    // The router gives a different port to every destination: harder to cross.
    bool StrictRouter() const { return mapped_[0].port && mapped_[1].port && mapped_[0].port != mapped_[1].port; }
    bool HeardFromPeer() const { return heard_; }
    // The mailbox gave us the addresses of the other PC.
    bool PeerKnown() const { return known_; }

private:
    using Clock = std::chrono::steady_clock;
    struct Shared;
    struct Target { ENetAddress address{}; Clock::time_point until{}; };
    static int ENET_CALLBACK Intercept(ENetHost* host, ENetEvent* event);
    bool Receive(const uint8_t* data, size_t size, const ENetAddress& from);
    void Aim(const ENetAddress& address);
    void Send(const void* data, size_t size, const ENetAddress& to);
    void SendPunch(uint8_t kind, const ENetAddress& to);
    void Publish();
    // Mobile data often gives every destination a different, unpredictable port.
    // The guest then knocks from many sockets at once while the host tries many
    // ports; soon one pair matches, and that socket becomes the one of the game.
    void Scatter(Clock::time_point now);
    void CloseExtra();
    struct Guess { uint32_t host{0}; std::array<uint16_t, 2> seen{}; int sent{0}; Clock::time_point until{}; };

    ENetHost* host_{nullptr};
    bool hosting_{false}, heard_{false}, known_{false}, found_{false}, quiet_{false};
    ENetAddress foundAddress_{};
    std::vector<ENetAddress> local_;
    std::array<ENetAddress, 2> mapped_{}, stun_{};
    std::array<uint8_t, 12> transaction_{};
    std::vector<Target> targets_;
    std::vector<ENetSocket> extra_;
    std::vector<Guess> guesses_;
    Clock::time_point nextExtra_{}, lastGuess_{};
    Clock::time_point begun_{}, nextStun_{}, nextPunch_{}, nextPublish_{};
    int published_{0};
    bool dirty_{false};
    std::shared_ptr<Shared> shared_;
};

}  // namespace ac::net
