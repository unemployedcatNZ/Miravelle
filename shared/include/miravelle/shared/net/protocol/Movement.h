#pragma once

// Moving about, and the other characters in view.

#include "miravelle/shared/game/Accounts.h"
#include "miravelle/shared/game/Chopping.h"
#include "miravelle/shared/game/Content.h"
#include "miravelle/shared/game/Cooking.h"
#include "miravelle/shared/game/Fishing.h"
#include "miravelle/shared/game/Gear.h"
#include "miravelle/shared/game/Spells.h"
#include "miravelle/shared/world/CharacterMotor.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace mv::net {

// What a character is doing, for others to see.
enum class Action : std::uint8_t { None = 0, Chopping = 1, Fighting = 2, Mining = 3, Fishing = 4, Cooking = 5 };

// Bit flags in Hello::appearance and EntityEnter::appearance.
inline constexpr std::uint8_t kAppearanceFemale = 1;

// One frame of movement, exactly as the client simulated it. The server runs the same commands, in the same order,
// through the same code, so both end up in the same place unless something (lag, cheating) gets in the way.
struct MoveCommand {
    std::uint32_t sequence = 0;
    float deltaSeconds = 0.0f;
    glm::vec2 direction{0.0f}; // world XZ, length 0..1
    float speed = 0.0f;
    bool jump = false;
    float yaw = 0.0f; // which way the character faces (cosmetic)
    Action action = Action::None;
};

struct Input {
    std::vector<MoveCommand> commands; // oldest first; the newest few are repeated each time in case packets are lost
};

struct PlayerState {
    std::uint32_t serverTick = 0;
    std::uint32_t lastSequence = 0; // the newest of your commands the server has run (0: none yet)
    CharacterState state;
    bool respawned = false; // the server moved you (fell in the sea): don't smooth the jump
};

struct EntityState {
    std::uint32_t id = 0;
    glm::vec3 position{0.0f};
    float yaw = 0.0f;
    float speed = 0.0f; // horizontal, m/s, for the walk animation
    bool grounded = true;
    Action action = Action::None;
    game::PackedGear gear = 0; // what they're wearing and holding, for others to see (game::PackGear)
};

struct Snapshot {
    std::uint32_t serverTick = 0;
    std::vector<EntityState> entities;
};

struct EntityEnter {
    std::string name;
    std::uint8_t appearance = 0;
    game::Role role = game::Role::Player;
    EntityState state;
};

struct EntityLeave {
    std::uint32_t id = 0;
};

std::vector<std::uint8_t> Encode(const Input& m);
std::vector<std::uint8_t> Encode(const PlayerState& m);
std::vector<std::uint8_t> Encode(const Snapshot& m);
std::vector<std::uint8_t> Encode(const EntityEnter& m);
std::vector<std::uint8_t> Encode(const EntityLeave& m);
bool Decode(std::span<const std::uint8_t> data, Input& m);
bool Decode(std::span<const std::uint8_t> data, PlayerState& m);
bool Decode(std::span<const std::uint8_t> data, Snapshot& m);
bool Decode(std::span<const std::uint8_t> data, EntityEnter& m);
bool Decode(std::span<const std::uint8_t> data, EntityLeave& m);

} // namespace mv::net
