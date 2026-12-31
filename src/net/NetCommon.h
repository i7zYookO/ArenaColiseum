#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace ac::net {

static constexpr uint32_t PROTOCOL_VERSION = 11;
static constexpr int CUSTOM_ARENA = 255, RANDOM_ARENA = 254;
static constexpr uint16_t DEFAULT_PORT = 7777;
static constexpr int MAX_PLAYERS = 16;
static constexpr uint8_t CHANNEL_RELIABLE = 0;
static constexpr uint8_t CHANNEL_UNRELIABLE = 1;
static constexpr int NUM_CHANNELS = 2;
// Snapshots stay below one UDP datagram even inside a VPN tunnel.
static constexpr size_t MAX_SNAPSHOT_BYTES = 1180;
static constexpr uint32_t MAX_DATAGRAM = 1240;

// The answer to another version. Until 9 the game only recognised its own number.
inline uint32_t VersionReply(uint32_t theirs) { return theirs && theirs <= 9 ? theirs : PROTOCOL_VERSION; }

enum class PacketType : uint8_t {
    PlayerInput = 1,    // Client -> Host, unreliable
    Snapshot    = 2,    // Host -> Client, unreliable, variable length
    LobbyUpdate = 3,
    GameStart   = 4,
    ChatMessage = 5,    // Client -> Host -> broadcast
    JoinInfo    = 6,    // Client -> Host: identity right after connecting
    Events      = 7,    // Host -> Client, reliable, variable length
    ArenaData   = 8,    // Host -> Client, reliable: the arena text when it is not one of the game's
    Order       = 9,    // Client -> server: rules of a private room, start, report
};

// What somebody asks the public server for when they arrive. A friend's PC ignores it.
enum class Want : uint8_t { None, Find, Create, Code };
// Whose room it is: of a friend's PC, private on the server, or open to anybody.
enum class RoomKind : uint8_t { Friend, Private, Public };
enum class OrderKind : uint8_t { Options, Start, Lobby, Report };

// Why a connection was closed. Numbers below 1000 are the version of the other end.
enum Goodbye : uint32_t { BYE_FULL = 1001, BYE_MANY, BYE_NO_ROOM, BYE_KICKED, BYE_CLOSING, BYE_IDLE };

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
    uint16_t pick{0};    // what was chosen from the list of the ground
    uint8_t moves[6]{};  // jump, air jump, dash, land, pad, lava
};

// What a fighter wears. The drawing is only used by the parts set to 255.
struct NetOutfit { uint8_t head{16}, chest{16}, legs{16}, skin{0}, back{0}, trail{0}; char sprite[186]{}; };

struct NetLobbyUpdate {
    PacketHeader header{PacketType::LobbyUpdate};
    uint8_t playerCount{0}, yourSlot{0}, inMatch{0};
    uint16_t activePlayerMask{0};  // one bit for each slot
    uint8_t arena{0}, skill{1}, fighters{12}, mode{0};
    char names[MAX_PLAYERS][24]{};
    uint8_t colors[MAX_PLAYERS]{};
    NetOutfit outfits[MAX_PLAYERS]{};
    // Only the public server changes these.
    uint8_t kind{0}, leader{0};  // RoomKind; the slot that chooses the rules (255 = nobody)
    uint8_t wait{0};             // seconds until the match starts by itself
    char code[10]{};
};

struct NetOrder {
    PacketHeader header{PacketType::Order};
    uint8_t what{0}, slot{0};
    uint8_t arena{0}, skill{1}, fighters{12}, mode{0};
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
    uint8_t want{0}, mode{0};
    char code[10]{};
};
#pragma pack(pop)

static_assert(sizeof(PacketHeader) == 1, "Unexpected packet header layout");
static_assert(sizeof(NetPlayerInput) == 47, "Unexpected player input wire layout");
static_assert(sizeof(NetGameStart) == 9, "Unexpected game start wire layout");

struct ChatEntry { std::string sender; std::string text; };

}  // namespace ac::net
