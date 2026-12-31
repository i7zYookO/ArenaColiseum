#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace ac::net {

static constexpr uint32_t PROTOCOL_VERSION = 9;
static constexpr int CUSTOM_ARENA = 255;
static constexpr uint16_t DEFAULT_PORT = 7777;
static constexpr int MAX_PLAYERS = 8;
static constexpr uint8_t CHANNEL_RELIABLE = 0;
static constexpr uint8_t CHANNEL_UNRELIABLE = 1;
static constexpr int NUM_CHANNELS = 2;
// Snapshots stay below one UDP datagram even inside a VPN tunnel.
static constexpr size_t MAX_SNAPSHOT_BYTES = 1180;
static constexpr uint32_t MAX_DATAGRAM = 1240;

enum class PacketType : uint8_t {
    PlayerInput = 1,    // Client -> Host, unreliable
    Snapshot    = 2,    // Host -> Client, unreliable, variable length
    LobbyUpdate = 3,
    GameStart   = 4,
    ChatMessage = 5,    // Client -> Host -> broadcast
    JoinInfo    = 6,    // Client -> Host: identity right after connecting
    Events      = 7,    // Host -> Client, reliable, variable length
    ArenaData   = 8,    // Host -> Client, reliable: the arena text when it is not one of the game's
};

#pragma pack(push, 1)
struct PacketHeader { PacketType type; };

enum InputFlag : uint8_t { IN_JUMP = 1, IN_DOWN = 2, IN_DASH = 4, IN_FIRE = 8, IN_SHIELD = 16, IN_GROUND = 32, IN_DASHING = 64, IN_CLIMB = 128 };

struct NetPlayerInput {
    PacketHeader header{PacketType::PlayerInput};
    uint32_t sequence{0};
    int8_t move{0};
    uint8_t flags{0};
    float aimX{0}, aimY{0};
    // Presses are counters, so a lost datagram never swallows one.
    uint8_t interact{0}, swap{0}, reload{0}, choose{0}, choice{0}, use{0};
    uint8_t extra{0};  // bits 0-1: which pocket, bit 2: for which hand
    // Each PC moves its own fighter; the host checks and decides everything else.
    uint8_t epoch{0};
    float posX{0}, posY{0}, velX{0}, velY{0};
    uint8_t moves[6]{};  // jump, air jump, dash, land, pad, lava
};

// What a fighter wears. The drawing is only used by the parts set to 255.
struct NetOutfit { uint8_t head{16}, chest{16}, legs{16}, skin{0}, back{0}, trail{0}; char sprite[186]{}; };

struct NetLobbyUpdate {
    PacketHeader header{PacketType::LobbyUpdate};
    uint8_t playerCount{0}, activePlayerMask{0}, yourSlot{0}, inMatch{0};
    uint8_t arena{0}, skill{1}, fighters{12}, mode{0};
    char names[MAX_PLAYERS][24]{};
    uint8_t colors[MAX_PLAYERS]{};
    NetOutfit outfits[MAX_PLAYERS]{};
};

struct NetGameStart {
    PacketHeader header{PacketType::GameStart};
    uint8_t arena{0}, skill{1}, fighters{12}, mode{0};
    uint32_t seed{1};
};

struct NetChatMessage {
    PacketHeader header{PacketType::ChatMessage};
    char sender[24]{};
    char text[96]{};
};

struct NetJoinInfo {
    PacketHeader header{PacketType::JoinInfo};
    char name[24]{};
    uint8_t colorIdx{0};
    NetOutfit outfit;
};
#pragma pack(pop)

static_assert(sizeof(PacketHeader) == 1, "Unexpected packet header layout");
static_assert(sizeof(NetPlayerInput) == 45, "Unexpected player input wire layout");
static_assert(sizeof(NetGameStart) == 9, "Unexpected game start wire layout");

struct ChatEntry { std::string sender; std::string text; };

}  // namespace ac::net
