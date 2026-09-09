#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace ac::net {

static constexpr uint32_t PROTOCOL_VERSION = 2;
static constexpr uint16_t DEFAULT_PORT = 7777;
static constexpr int MAX_PLAYERS = 4;
static constexpr int MAX_NET_BOTS = 8;
static constexpr int MAX_NET_PROJECTILES = 20;
static constexpr int MAX_NET_GRENADES = 4;
static constexpr int MAX_NET_EXPLOSIONS = 4;
static constexpr int MAX_NET_PICKUPS = 8;
static constexpr uint8_t CHANNEL_RELIABLE = 0;
static constexpr uint8_t CHANNEL_UNRELIABLE = 1;
static constexpr int NUM_CHANNELS = 2;

enum class PacketType : uint8_t {
    PlayerInput  = 1,
    WorldSnapshot= 2,
    LobbyUpdate  = 3,
    GameStart    = 4,
    ChatMessage  = 5,   // Client -> Host -> broadcast
    JoinInfo     = 6,   // Client -> Host: name + color right after connect
};

#pragma pack(push, 1)
struct PacketHeader { PacketType type; };

struct NetPlayerInput {
    PacketHeader header{PacketType::PlayerInput};
    float wishX{0.0f};
    // Fixed-width flags keep the wire representation well-defined and avoid
    // creating invalid C++ bool values from untrusted packet bytes.
    uint8_t jump{0}, shoot{0}, shield{0}, dash{0};
    float aimX{0.0f}, aimY{0.0f};
    uint8_t weaponSlot{0};
    uint32_t sequence{0};
    // The first LAN prototype lets the owning client predict and report its
    // movement. Combat and the rest of the world remain host-authoritative.
    float posX{0.0f}, posY{0.0f}, velX{0.0f}, velY{0.0f};
};

struct NetPlayerState {
    float shieldHp{100}, shieldCooldown{0};
    float posX{0.0f}, posY{0.0f}, velX{0.0f}, velY{0.0f};
    int32_t hp{0};
    uint8_t alive{0}, shieldActive{0};
    uint8_t weaponSlot{0};
    float aimX{0.0f}, aimY{0.0f};
};

struct NetActorState {
    float posX{0.0f}, posY{0.0f}, velX{0.0f}, velY{0.0f};
    int32_t hp{0};
    uint8_t alive{0};
};

struct NetProjectileState {
    float posX{0.0f}, posY{0.0f}, velX{0.0f}, velY{0.0f};
    float radius{0.0f}, life{0.0f};
    int32_t damage{0};
    uint8_t fromPlayer{0};
};

struct NetGrenadeState {
    float posX{0.0f}, posY{0.0f}, velX{0.0f}, velY{0.0f};
    float radius{0.0f}, life{0.0f};
    int32_t damage{0};
    uint8_t active{0};
};

struct NetExplosionState {
    float posX{0.0f}, posY{0.0f};
    float radius{0.0f}, life{0.0f}, maxLife{0.0f};
    uint8_t active{0};
};

struct NetPickupState {
    float posX{0.0f}, posY{0.0f};
    float radius{0.0f}, floatT{0.0f};
    int32_t hpAmount{0};
    uint8_t active{0};
};

struct NetWorldSnapshot {
    PacketHeader header{PacketType::WorldSnapshot};
    uint32_t serverTick{0};
    uint8_t playerCount{0};
    uint8_t activePlayerMask{0};
    uint8_t botCount{0};
    uint8_t projectileCount{0};
    uint8_t grenadeCount{0};
    uint8_t explosionCount{0};
    uint8_t pickupCount{0};
    uint8_t gameOver{0};
    uint8_t victory{0};
    NetPlayerState players[MAX_PLAYERS]{};
    NetActorState bots[MAX_NET_BOTS]{};
    NetProjectileState projectiles[MAX_NET_PROJECTILES]{};
    NetGrenadeState grenades[MAX_NET_GRENADES]{};
    NetExplosionState explosions[MAX_NET_EXPLOSIONS]{};
    NetPickupState pickups[MAX_NET_PICKUPS]{};
};

struct NetLobbyUpdate {
    PacketHeader header{PacketType::LobbyUpdate};
    uint8_t playerCount{0};
    uint8_t activePlayerMask{0};
    uint8_t yourSlot{0};
    char names[MAX_PLAYERS][16]{};
    uint8_t colors[MAX_PLAYERS]{}; // index into preset color palette
};

struct NetGameStart {
    PacketHeader header{PacketType::GameStart};
    uint8_t mapIndex{0};
    uint8_t difficulty{0};
};

struct NetChatMessage {
    PacketHeader header{PacketType::ChatMessage};
    char sender[16]{};
    char text[48]{};
};

struct NetJoinInfo {
    PacketHeader header{PacketType::JoinInfo};
    char name[16]{};
    uint8_t colorIdx{0};
};
#pragma pack(pop)

static_assert(sizeof(PacketHeader) == 1, "Unexpected packet header layout");
static_assert(sizeof(NetPlayerInput) == 38, "Unexpected player input wire layout");
static_assert(sizeof(NetPlayerState) == 39, "Unexpected player state wire layout");
static_assert(sizeof(NetWorldSnapshot) <= 1300, "Snapshot must stay below a LAN-safe UDP payload");

// Decoded chat entry used by GameApp
struct ChatEntry { std::string sender; std::string text; };

}  // namespace ac::net
