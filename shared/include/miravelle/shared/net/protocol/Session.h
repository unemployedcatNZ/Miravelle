#pragma once

// Joining and leaving the world.

#include "miravelle/shared/game/Accounts.h"
#include "miravelle/shared/net/protocol/Common.h"
#include "miravelle/shared/world/CharacterMotor.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace mv::net {

enum class RejectReason : std::uint8_t { VersionMismatch = 1, ServerFull, BadRequest, LoginRequired, ContentMismatch };

struct Hello {
    std::uint32_t protocolVersion = kProtocolVersion;
    std::string gameVersion;
    std::string name;
    std::uint64_t resumeToken = 0; // from an earlier Welcome, to pick up the same character after a dropped connection
    std::optional<glm::vec2> spawn; // developer servers only: where to start
    std::uint8_t appearance = 0;
    std::string ticket; // from the login server; empty for a guest (developer servers only)
    std::uint64_t compatibility = 0; // world exports and gameplay definitions
};

struct Welcome {
    std::uint32_t playerId = 0;
    std::uint64_t resumeToken = 0;
    std::uint16_t tickRate = kTickRate;
    std::uint64_t worldHash = 0; // CollisionWorld::ShapesHash() of the server's world
    bool resumed = false;        // true: the character was kept from an earlier connection
    std::uint32_t lastSequence = 0; // number your movement commands on from here
    std::string name;
    CharacterState state;
    float yaw = 0.0f;
    game::Role role = game::Role::Player;
};

struct Reject {
    RejectReason reason = RejectReason::BadRequest;
    std::string message; // shown to the player
};

struct Goodbye {
    std::string reason;
};

std::vector<std::uint8_t> Encode(const Hello& m);
std::vector<std::uint8_t> Encode(const Welcome& m);
std::vector<std::uint8_t> Encode(const Reject& m);
std::vector<std::uint8_t> Encode(const Goodbye& m);

// Each returns false if the data is not a well-formed message of that type.
bool Decode(std::span<const std::uint8_t> data, Hello& m);
bool Decode(std::span<const std::uint8_t> data, Welcome& m);
bool Decode(std::span<const std::uint8_t> data, Reject& m);
bool Decode(std::span<const std::uint8_t> data, Goodbye& m);

} // namespace mv::net
