#pragma once

#include "miravelle/shared/game/Game.h"
#include "miravelle/shared/net/Protocol.h"

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <unordered_set>

namespace mv::replication {

struct Profile {
    double visibility = 0, assembly = 0, delivery = 0; // milliseconds
};

// The only state carried between ticks. Reset when a new connection takes over.
struct View {
    std::unordered_set<std::uint32_t> known;
    bool respawned = false;
};

// Borrowed for one synchronous publication. Disconnected characters remain visible.
struct Participant {
    std::uint32_t id;
    std::uint32_t peer;
    const std::string& name;
    std::uint8_t appearance;
    game::Role role;
    const CharacterState& state;
    float yaw;
    net::Action action;
    std::uint32_t lastRun;
    const game::Character& character;
    const game::Fighter& fighter;
    View& view;
};

struct Output {
    std::function<void(std::uint32_t, net::Channel, std::span<const std::uint8_t>)> send;
    std::function<void()> flush;
};

// Publish in participant order. Only the connection views and optional timings change.
void Publish(std::uint32_t tick, std::span<const Participant> players, const game::CreatureWorld& creatures,
    const Output& output, Profile* profile = nullptr);

} // namespace mv::replication
