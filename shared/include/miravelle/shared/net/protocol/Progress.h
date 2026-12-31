#pragma once

// A character's progress, and what just happened to them.

#include "miravelle/shared/game/Character.h"
#include "miravelle/shared/game/DevSetup.h"
#include "miravelle/shared/game/Events.h"

#include <cstdint>
#include <span>
#include <vector>

namespace mv::net {

struct DevSetupMessage {
    game::DevSetup setup;
};

struct Progress {
    game::Character character;
};

struct GameEvents {
    game::Events events;
};

std::vector<std::uint8_t> Encode(const DevSetupMessage& m);
std::vector<std::uint8_t> Encode(const Progress& m);
std::vector<std::uint8_t> Encode(const GameEvents& m);
bool Decode(std::span<const std::uint8_t> data, DevSetupMessage& m);
// Fills in a new character (quest texts and so on) with the progress in the message.
bool Decode(std::span<const std::uint8_t> data, Progress& m);
bool Decode(std::span<const std::uint8_t> data, GameEvents& m);

} // namespace mv::net
